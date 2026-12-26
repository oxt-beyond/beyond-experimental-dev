# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
# FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
# details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""tools/ci/clipboard_exchange_check.py, windows_exchange_check.py and
mac_exchange_check.py, without an engine: how they find what is wrong, with a
stand-in for the engine, and the forms that they make. The checks themselves copy,
paste and drag between a built engine and another program in build-linux.yml,
build-windows.yml and build-macos.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import struct
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import clipboard_exchange as ce  # noqa: E402
import clipboard_exchange_check as cec  # noqa: E402
import mac_exchange_check as mec  # noqa: E402
import windows_exchange_check as wec  # noqa: E402

WORKFLOWS = os.path.join(REPO, '.github', 'workflows')

# Does what the script does with the lines that a check writes: "say" and its
# word is said, "quit" ends it
ENGINE = '''
import os, sys, time
folder = os.environ['OXT_EXCHANGE']
n = 1
while True:
    step = os.path.join(folder, 'step%d' % n)
    if not os.path.exists(step):
        time.sleep(0.005)
        continue
    lines = open(step).read().splitlines()
    if 'quit' in lines:
        sys.exit(3 if 'badly' in lines else 0)
    if 'crash' in lines:
        os._exit(9)
    said = os.path.join(folder, 'said%d' % n)
    with open(said + '.new', 'w', newline=chr(10)) as f:
        f.write(''.join(line[4:] + chr(10) for line in lines if line.startswith('say ')))
    os.rename(said + '.new', said)
    n += 1
'''


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


class StandIn(ce.Test):
    """A test whose engine is the script above, with no screen"""
    def __init__(self):
        super().__init__('engine', {'words': b'some words'})
        self.write('engine.py', ENGINE.encode())

    def open_screen(self):
        self.closed = False

    def close_screen(self):
        self.closed = True

    def engine_command(self):
        return [sys.executable, self.path('engine.py')]


class Runs(unittest.TestCase):
    def results(self, *functions):
        checks = []
        for function in functions:
            ce.checks_of(checks)(function.__name__)(function)
        test = StandIn()
        results = list(ce.run(test, checks))
        self.assertTrue(test.closed)
        self.assertFalse(os.path.exists(test.work))
        return results

    def test_a_check_that_holds(self):
        def says_it(t):
            ce.same(t.do('say this'), b'this')
        self.assertEqual(self.results(says_it), [(True, 'PASS says_it'), (True, 'PASS the engine quits')])

    def test_one_that_does_not(self):
        def says_it(t):
            ce.same(t.do('say that'), b'this', 'what is said')
        self.assertEqual(self.results(says_it)[0], (False, "FAIL says_it: what is said is 'that', not 'this'"))

    def test_a_script_error(self):
        def goes_wrong(t):
            t.do('say ERROR 573,2,3')
        self.assertEqual(self.results(goes_wrong)[0], (False, "FAIL goes_wrong: a script error: 'ERROR 573,2,3\\n'"))

    def test_an_engine_that_crashes(self):
        # The next check has a new one
        def crashes(t):
            t.do('crash')

        def says_it(t):
            ce.same(t.do('say this'), b'this')
        self.assertEqual(self.results(crashes, says_it),
                         [(False, 'FAIL crashes: the engine ended with 9'), (True, 'PASS says_it'),
                          (True, 'PASS the engine quits')])

    def test_an_engine_that_says_nothing_for_too_long(self):
        def waits(t):
            t.engine.do('say this', seconds=0)
        self.assertEqual(self.results(waits)[0], (False, 'FAIL waits: the script did not end'))

    def test_a_file_that_something_else_has_open(self):
        refused = [PermissionError(), PermissionError()]

        def read():
            if refused:
                raise refused.pop()
            return b'this'
        self.assertEqual(ce.once_it_may(read), b'this')
        refused = [PermissionError()]
        self.assertRaises(PermissionError, ce.once_it_may, read, seconds=-1)

    def test_only_some(self):
        test = StandIn()
        checks = [('one', lambda t: None), ('another', lambda t: None)]
        self.assertEqual([line for _, line in ce.run(test, checks, 'other')], ['PASS another', 'PASS the engine quits'])

    def test_what_is_said_at_the_end(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()) as out:
            log = os.path.join(folder, 'logs', 'check.log')
            self.assertEqual(ce.report([(True, 'PASS a'), (True, 'PASS b')], log), 0)
            self.assertEqual(read(log), 'PASS a\nPASS b\n2 of 2 checks passed\n')
            self.assertEqual(ce.report([(True, 'PASS a'), (False, 'FAIL b: no')]), 1)
        self.assertEqual(out.getvalue().splitlines()[-1], '1 of 2 checks passed')

    def test_what_is_wrong_can_be_written_anywhere(self):
        # (a console of Windows has not every letter)
        with self.assertRaises(ce.Wrong) as raised:
            ce.same('\u20ac'.encode(), 'words')
        self.assertTrue(str(raised.exception).isascii())


class Forms(unittest.TestCase):
    def test_a_web_page_says_where_its_part_is(self):
        for data in (wec.page(b'<b>bold</b>'), wec.page('<i>\u00fc</i>'.encode(), (b'', b''), False)):
            at = {key: int(value) for key, value in re.findall(r'(\w+):(-?\d+)\r\n', data.decode())}
            part = data[at['StartFragment']:at['EndFragment']]
            self.assertIn(part, (b'<b>bold</b>', '<i>\u00fc</i>'.encode()))
            self.assertTrue(data[:at['StartFragment']].endswith(b'<!--StartFragment-->'))
            if at['StartHTML'] >= 0:
                self.assertTrue(data[at['StartHTML']:].startswith(b'<html>'))
                self.assertEqual(at['EndHTML'], len(data))

    def test_a_list_of_files(self):
        data = wec.files('C:\\one', 'C:\\two')
        self.assertEqual(struct.unpack('<I', data[:4])[0], 20)
        self.assertEqual(data[20:].decode('utf-16-le'), 'C:\\one\0C:\\two\0\0')

    def test_a_bitmap(self):
        data = wec.bitmap(3, 2, (1, 2, 3))
        self.assertEqual(struct.unpack('<Iii', data[:12]), (40, 3, 2))
        # each row is as long as a multiple of four bytes
        self.assertEqual(data[40:], (bytes((3, 2, 1)) * 3 + b'\0\0\0') * 2)


    def test_a_tiff(self):
        data = mec.tiff(3, 2, (1, 2, 3))
        self.assertEqual(struct.unpack('<2sHIH', data[:10]), (b'II', 42, 8, 10))
        tags = {}
        for n in range(10):
            tag, kind, count, value = struct.unpack('<HHII', data[10 + 12 * n:22 + 12 * n])
            tags[tag] = value
        self.assertEqual((tags[256], tags[257], tags[277]), (3, 2, 3))
        self.assertEqual(data[tags[258]:tags[258] + 6], struct.pack('<HHH', 8, 8, 8))
        self.assertEqual(data[tags[273]:], bytes((1, 2, 3)) * 6)
        self.assertEqual(tags[279], 18)


class Files(unittest.TestCase):
    def test_every_check_says_what_it_is_about(self):
        for checks in (cec.CHECKS, wec.CHECKS, mec.CHECKS):
            names = [what for what, _ in checks]
            self.assertGreater(len(names), 20)
            self.assertEqual(len(set(names)), len(names))
            self.assertEqual(len(set(function.__name__ for _, function in checks)), len(names))

    def test_the_script_has_what_the_checks_set(self):
        script = read(ce.SCRIPT)
        for text in (read(module.__file__) for module in (ce, cec, wec, mec)):
            for name in re.findall(r'the (u[A-Z]\w+) of stack "Exchange"', text):
                self.assertIn('the %s of stack "Exchange"' % name, script)
        self.assertIn('"%s"' % ce.WINDOW, script)

    def test_the_other_program_knows_what_it_is_asked(self):
        for module, command_line in ((cec, "'%s'"), (wec, 't_command == L"%s"'),
                                     (mec, '[t_command isEqualToString:@"%s"]')):
            peer = read(module.PEER)
            text = read(module.__file__)
            commands = set(re.findall(r"(?:ask|other|drags)\('([\w-]+)'", text))
            self.assertGreater(len(commands), 3)
            for command in commands:
                self.assertIn(command_line % command, peer)
            for how in set(re.findall(r"'[\w/ -]+=\w+:(\w+)'", text)):
                self.assertRegex(peer, '[\'"]%s[\'"]' % how)

    def test_run_in_the_builds(self):
        linux = read(os.path.join(WORKFLOWS, 'build-linux.yml'))
        self.assertIn('python3 tools/ci/clipboard_exchange_check.py --engine', linux)
        windows = read(os.path.join(WORKFLOWS, 'build-windows.yml'))
        for folder in ('win-x86_64-bin', 'win-x86-bin'):
            self.assertIn('python tools/ci/windows_exchange_check.py --engine %s\\standalone-community.exe' % folder, windows)
        mac = read(os.path.join(WORKFLOWS, 'build-macos.yml'))
        self.assertIn('python3 tools/ci/mac_exchange_check.py --engine', mac)


if __name__ == '__main__':
    unittest.main()
