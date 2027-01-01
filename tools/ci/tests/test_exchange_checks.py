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
# word is said, "quit" ends it. It tries again as the script does when Windows
# refuses a file for a moment, because something else has it open
ENGINE = '''
import os, sys, time
folder = os.environ['OXT_EXCHANGE']
n = 1


def once_it_may(do):
    while True:
        try:
            return do()
        except PermissionError:
            time.sleep(0.005)


def lines_of(path):
    with open(path) as f:
        return f.read().splitlines()


while True:
    step = os.path.join(folder, 'step%d' % n)
    if not os.path.exists(step):
        time.sleep(0.005)
        continue
    lines = once_it_may(lambda: lines_of(step))
    if 'quit' in lines:
        sys.exit(3 if 'badly' in lines else 0)
    if 'crash' in lines:
        os._exit(9)
    said = os.path.join(folder, 'said%d' % n)
    with open(said + '.new', 'w', newline=chr(10)) as f:
        f.write(''.join(line[4:] + chr(10) for line in lines if line.startswith('say ')))
    once_it_may(lambda: os.rename(said + '.new', said))
    n += 1
'''

# Windows, where each file is refused once
REFUSES = '''
import builtins, os
refused = set()


def once_refused(do):
    def refuses(path, *more, **named):
        if (do, path) not in refused:
            refused.add((do, path))
            raise PermissionError(13, 'Permission denied', path)
        return do(path, *more, **named)
    return refuses


opens = builtins.open
refuses = once_refused(opens)
builtins.open = lambda path, *more, **named: (refuses if 'step' in str(path) else opens)(path, *more, **named)
os.rename = once_refused(os.rename)
'''


# Another program that has dragged something to its place after a while. It lets go when
# it is told so, and says how many scripts the engine had done by then
PEER = '''
import glob, os, sys, time
print('READY', flush=True)
time.sleep(0.2)
print('THERE', flush=True)
if sys.argv[1] == 'drag':
    sys.stdin.readline()
print('FINISHED %d' % len(glob.glob(os.path.join(os.path.dirname(sys.argv[0]), 'engine*', 'said?'))))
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

        def says_it(t):
            ce.same(t.do('say this'), b'this')
        passed, said = self.results(waits)[0]
        self.assertFalse(passed)
        self.assertEqual(said.partition('. What it is doing:\n')[0], 'FAIL waits: the script did not end')
        self.assertEqual('. What it is doing:' in said, sys.platform == 'darwin', said)
        # The one that comes after it quits as it should
        self.assertEqual(self.results(waits, says_it)[1:], [(True, 'PASS says_it'), (True, 'PASS the engine quits')])

    def test_a_line_of_the_other_program_counts_when_it_is_whole(self):
        test = StandIn()
        self.addCleanup(test.close)
        test.other_command = lambda: [sys.executable, '-c',
                                      'import sys; sys.stdout.write("READY\\nDO"); sys.stdout.flush(); '
                                      'sys.stdin.readline(); sys.stdout.write("NE 5\\n"); sys.stdout.flush(); '
                                      'sys.stdin.read()']
        with test.other() as other:
            other.wait_for('READY')
            self.assertEqual(other.lines(), ['READY'])
            other.proc.stdin.write(b'\n')
            other.proc.stdin.flush()
            self.assertEqual(other.wait_for('DONE'), 'DONE 5')
            self.assertEqual(other.lines(), ['READY', 'DONE 5'])

    def hangs(self, times, after_a_hang):
        """The results of a check whose other program says nothing when it is started the first
        times, and what is written beside them"""
        def waits(t):
            with t.other() as other:
                other.wait_for('READY', 20 if t.others > times else 0.3)

        test = StandIn()
        # (this one ends as soon as nobody listens any more)
        test.other_command = lambda: [sys.executable, '-c', 'import sys; %s; sys.stdin.read()'
                                      % ('print("READY", flush=True)' if test.others > times else 'pass')]
        test.after_a_hang = after_a_hang
        with contextlib.redirect_stdout(io.StringIO()) as out:
            results = list(ce.run(test, [('waits', waits)]))
        return results[0], out.getvalue()

    def test_another_program_that_hangs_before_its_first_word(self):
        done = []
        said = 'waits: the other program hangs: it has said nothing in 0.3 seconds'
        note = 'NOTE ' + said + '. It is made once more.\n'
        self.assertEqual(self.hangs(1, lambda: done.append('this')), ((True, 'PASS waits'), note))
        self.assertEqual(done, ['this'])
        # Once is enough, and only where the engine is never the reason
        self.assertEqual(self.hangs(2, lambda: done.append('that')), ((False, 'FAIL ' + said), note))
        self.assertEqual(done, ['this', 'that'])
        self.assertEqual(self.hangs(1, None), ((False, 'FAIL ' + said), ''))

    def test_one_that_has_ended_or_has_said_something_does_not_hang(self):
        test = StandIn()
        self.addCleanup(test.close)
        for does, word, seconds in (('pass', None, 20), ('print("FAILED", flush=True); sys.stdin.read()', 'FAILED', 0.1)):
            test.other_command = lambda: [sys.executable, '-c', 'import sys; ' + does]
            with test.other() as other:
                if word:
                    other.wait_for(word)
                with self.assertRaisesRegex(ce.Wrong, 'never said READY but') as raised:
                    other.wait_for('READY', seconds)
            self.assertNotIsInstance(raised.exception, ce.Silent)

    def test_a_file_that_something_else_has_open(self):
        refused = [PermissionError(), PermissionError()]

        def read():
            if refused:
                raise refused.pop()
            return b'this'
        self.assertEqual(ce.once_it_may(read), b'this')
        refused = [PermissionError()]
        self.assertRaises(PermissionError, ce.once_it_may, read, seconds=-1)

    def test_a_stand_in_that_is_refused_its_files_for_a_moment(self):
        test = StandIn()
        self.addCleanup(test.close)
        test.write('engine.py', (REFUSES + ENGINE).encode())
        self.assertEqual([test.do('say this'), test.do('say that')], [b'this', b'that'])
        self.assertEqual(test.engine.quit(), 0)

    def test_only_some(self):
        checks = [(name, lambda t: None) for name in ('one', 'another', 'a third')]
        for only, names in ((['other'], ['another']), (['other', 'third'], ['another', 'a third'])):
            self.assertEqual([line for _, line in ce.run(StandIn(), checks, only)],
                             ['PASS ' + name for name in names + ['the engine quits']])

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


class MacStandIn(mec.MacTest):
    """The Mac's test, with the scripts above for the engine and the other program"""
    def __init__(self):
        super().__init__('engine', 'peer')
        self.write('engine.py', ENGINE.encode())
        self.write('peer.py', PEER.encode())

    def engine_command(self):
        return [sys.executable, self.path('engine.py')]

    def other_command(self):
        return [sys.executable, self.path('peer.py')]


class DragsOnAMac(unittest.TestCase):
    def setUp(self):
        self.test = MacStandIn()
        self.addCleanup(self.test.close)

    def script(self, number):
        return self.test.read(os.path.join(self.test.engine.folder, 'step%d' % number)).decode()

    def test_the_other_program_lets_go_once_the_script_has_answered(self):
        lines = self.test.drags_to('drag', (10, 20), 'copy', mec.UTF8 + '=other')
        self.assertEqual(lines, ['READY', 'THERE', 'FINISHED 2'])
        self.assertEqual(self.script(1), 'set the uOver of stack "Exchange" to empty')
        self.assertIn('if the uOver of stack "Exchange" is not empty then exit repeat\n', self.script(2))

    def test_a_window_that_is_gone_answers_nothing(self):
        lines = self.test.drags_to('drag', (10, 20), 'copy', mec.UTF8 + '=other', waits=False)
        self.assertEqual(lines, ['READY', 'THERE', 'FINISHED 1'])

    def test_what_is_only_dragged_across(self):
        lines = self.test.drags_to('over', (10, 20), 'copy', mec.UTF8 + '=other')
        self.assertEqual(lines, ['READY', 'THERE', 'FINISHED 1'])

    def test_the_mouse_is_let_go_after_a_hang(self):
        self.test.write('peer.py', b'import sys\nprint(" ".join(sys.argv[1:]))')
        self.test.after_a_hang()
        self.assertEqual(self.test.read('other1').split(), [b'mouse', b'700,300:up'])

    def test_a_program_that_never_gets_there(self):
        self.test.write('peer.py', b'print("READY")\nprint("FAILED dragging")')
        with self.assertRaisesRegex(ce.Wrong, "never said THERE but 'READY; FAILED dragging'"):
            self.test.drags_to('drag', (10, 20), 'copy', mec.UTF8 + '=other')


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
            commands = set(re.findall(r"(?:ask|other|drags|drags_to)\('([\w-]+)'", text))
            self.assertGreater(len(commands), 3)
            for command in commands:
                self.assertIn(command_line % command, peer)
            for how in set(re.findall(r"'[\w/ -]+=\w+:(\w+)'", text)):
                self.assertRegex(peer, '[\'"]%s[\'"]' % how)
            for word in set(re.findall(r"wait_for\('(\w+)'", text)):
                self.assertRegex(peer, '[\'"]%s[ \'"]' % word)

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
