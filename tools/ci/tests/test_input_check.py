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

"""tools/ci/input_check.py without an engine: how what comes is compared with what
came before, and that the scenarios, the other programs and the files with what came
fit together. The check itself types and clicks in build-linux.yml, linux-gtk3.yml,
build-windows.yml and build-macos.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import shutil
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import input_check as ic  # noqa: E402
from clipboard_exchange import Wrong  # noqa: E402

WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
PLATFORMS = ('linux', 'windows', 'mac')
PEERS = {'linux': 'x11_peer.py', 'windows': 'windows_peer.cpp', 'mac': 'mac_peer.mm'}
# The keys that not every keyboard of input_check.py has
MORE_KEYS = {'linux': ['deadAcute', 'meaningless'], 'windows': ['altGr'], 'mac': []}


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


class Actions(unittest.TestCase):
    def test_the_events_of_a_key(self):
        self.assertEqual(ic.events('key a'), ['down a', 'up a'])
        self.assertEqual(ic.events('key control+shift+a'),
                         ['down control', 'down shift', 'down a', 'up a', 'up shift', 'up control'])
        self.assertEqual(ic.events('down a'), ['down a'])

    def test_the_events_of_a_click(self):
        self.assertEqual(ic.events('click 3'), ['press 3', 'release 3'])
        self.assertEqual(ic.events('move 1,2'), ['move 1,2'])

    def test_the_script_and_the_other_program_take_turns(self):
        self.assertEqual(ic.steps(['key a', 'click 1', 'do beep', 'say 1', 'key b']),
                         [('input', ['key a', 'click 1']), ('script', ['do beep', 'say 1']), ('input', ['key b'])])


class WhatCame(unittest.TestCase):
    def test_a_key_that_is_held_comes_once(self):
        key = ['rawKeyDown(97)', 'keyDown(a)', 'textChanged()']
        self.assertEqual(ic.folded(key * 7 + ['rawKeyUp(97)']), key + ['rawKeyUp(97)'])

    def test_what_comes_again_later_stays(self):
        lines = ['down', 'up', 'other', 'down', 'up']
        self.assertEqual(ic.folded(lines), lines)

    def test_what_is_written_is_read(self):
        got = {'a key': ['rawKeyDown(97) one', '  two spaces'], 'another': []}
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch.object(ic, 'expected_file', lambda kind, _: os.path.join(folder, kind + '.txt')):
            ic.write_expected('linux', got)
            self.assertEqual(ic.read_expected('linux'), got)
            # with GTK 3 only what is something else
            ic.write_expected(ic.ALSO, dict(got, another=['keyUp(a)']))
            self.assertEqual(ic.read_expected(ic.ALSO), {'another': ['keyUp(a)']})
            self.assertEqual(ic.read_expected('linux'), got)


class StandIn(ic.Input):
    """What the engine and the other program do, without either: what comes at each
    try, the last one for all after it"""
    def __init__(self, *comes, takes=0):
        self.comes = list(comes)
        self.takes = takes
        self.at_most = ic.AT_MOST['linux']
        self.clicked = 0
        self.tries = 0

    def works(self):
        return True

    def do(self, script):
        if script != 'say inputCheckGot()':
            return ''
        return self.comes.pop(0) if len(self.comes) > 1 else self.comes[0]

    def begin(self, in_field, place):
        self.tries += 1

    def act(self, actions):
        return self.takes


class Compared(unittest.TestCase):
    def check(self, stand_in, wanted, record=None, instead=None):
        scenarios = [('a click', ic.CARD, ['click 1', 'click 1'])]
        files = {'linux': wanted, ic.ALSO: instead}
        with mock.patch.object(ic, 'scenarios', lambda platform: scenarios), \
                mock.patch.object(ic, 'read_expected', files.get), \
                mock.patch.object(ic, 'Input', lambda *args: stand_in), \
                mock.patch.object(ic.time, 'sleep'):
            return ic.checks('linux', lambda test: [], record, also=None if instead is None else ic.ALSO)[0][1](None)

    def test_the_same(self):
        stand_in = StandIn('mouseDown(1)\nmouseUp(1)')
        self.assertIsNone(self.check(stand_in, {'a click': ['mouseDown(1)', 'mouseUp(1)']}))
        self.assertEqual(stand_in.tries, 1)

    def test_something_else(self):
        stand_in = StandIn('mouseDown(1)\nmouseUp(1)')
        with self.assertRaises(Wrong) as raised:
            self.check(stand_in, {'a click': ['mouseDown(1)', 'mouseDoubleUp(1)']})
        self.assertIn('    -mouseDoubleUp(1)\n    +mouseUp(1)', str(raised.exception))
        self.assertEqual(stand_in.tries, ic.TRIES)

    def test_something_else_only_once(self):
        # It is said that it was so
        stand_in = StandIn('mouseDown(1), down', 'mouseDown(1)')
        self.assertEqual(self.check(stand_in, {'a click': ['mouseDown(1)']}), 'after 2 tries')

    def test_either_with_gtk3(self):
        # GTK's input method decides, and which one it has is up to the computer
        wanted, instead = {'a click': ['keyUp(e)', 'keyDown(x)', 'text:x']}, {'a click': ['keyDown(x)', 'text:x']}
        for came in (wanted, instead):
            stand_in = StandIn('\n'.join(came['a click']))
            self.assertIsNone(self.check(stand_in, wanted, instead=instead))
            self.assertEqual(stand_in.tries, 1)
        # what is as in neither is compared with the one that it is more like
        with self.assertRaises(Wrong) as raised:
            self.check(StandIn('keyDown(x)\ntext:y'), wanted, instead=instead)
        self.assertNotIn('keyUp(e)', str(raised.exception))
        self.assertIn('    -text:x\n    +text:y', str(raised.exception))
        # and what the second file does not have is as in the first
        self.assertIsNone(self.check(StandIn('\n'.join(wanted['a click'])), wanted, instead={}))
        with self.assertRaises(Wrong):
            self.check(StandIn('\n'.join(instead['a click'])), wanted, instead={})

    def test_not_with_gtk2(self):
        with self.assertRaises(Wrong):
            self.check(StandIn('keyDown(x)'), {'a click': ['keyUp(e)', 'keyDown(x)']})

    def test_an_engine_of_the_gtk3_build(self):
        with tempfile.TemporaryDirectory() as folder:
            for has, name in ((True, b'libgtk-3.so.0'), (False, b'libgtk-x11-2.0.so.0')):
                engine = os.path.join(folder, 'engine')
                with open(engine, 'wb') as f:
                    f.write(b'\x7fELF\0' + name + b'\0')
                self.assertEqual(ic.uses_gtk3(engine), has)

    def test_a_click_before_the_next_try(self):
        # Another program may have the keyboard
        class Clicks(StandIn):
            clicked_at = ic.NOWHERE
            clicks = 0

            def begin(self, in_field, place):
                super().begin(in_field, place)
                self.clicks += self.clicked_at != ic.NOWHERE
                self.clicked_at = ic.NOWHERE
        stand_in = Clicks('', '', 'keyDown(a)')
        self.assertEqual(self.check(stand_in, {'a click': ['keyDown(a)']}), 'after 3 tries')
        self.assertEqual(stand_in.clicks, 2)
        self.assertEqual(stand_in.clicked_at, ic.NOWHERE)

    def test_what_may_come_or_not(self):
        with mock.patch.dict(ic.MAYBE, {('linux', 'a click'): ['mouseEnter()']}):
            self.assertIsNone(self.check(StandIn('mouseDown(1)\nmouseEnter()'), {'a click': ['mouseDown(1)']}))
            self.assertIsNone(self.check(StandIn('mouseDown(1)'), {'a click': ['mouseDown(1)']}))

    def test_nothing_is_known_about_it(self):
        with self.assertRaisesRegex(Wrong, 'linux.txt has nothing about it'):
            self.check(StandIn(''), {})

    def test_it_is_recorded(self):
        record = {}
        self.check(StandIn('mouseDown(1)'), {}, record)
        self.assertEqual(record, {'a click': ['mouseDown(1)']})

    def test_only_what_comes_twice_in_a_row_is_recorded(self):
        record = {}
        self.check(StandIn('mouseDown(1), down', 'mouseDown(1)', 'mouseDown(1)'), {}, record)
        self.assertEqual(record, {'a click': ['mouseDown(1)']})
        with self.assertRaisesRegex(Wrong, 'something else comes each time'):
            self.check(StandIn(*map(str, range(20))), {}, record)

    def test_a_computer_that_is_too_busy_to_click_twice(self):
        # It is not compared, and it is tried again
        at_most = ic.AT_MOST['linux']
        stand_in = StandIn('mouseDown(1)', takes=at_most + 1)
        with self.assertRaisesRegex(Wrong, 'too busy'):
            self.check(stand_in, {'a click': ['mouseDoubleDown(1)']})
        self.assertEqual(stand_in.tries, 5)
        self.check(StandIn('mouseDown(1)', takes=at_most), {'a click': ['mouseDown(1)']})

    def test_an_engine_that_is_gone(self):
        # The next scenario has a new one
        started = []

        class Gone(StandIn):
            def __init__(self, *args):
                super().__init__('mouseDown(1)')
                started.append(self)
                self.is_closed = False

            def works(self):
                return len(started) > 1

            def close(self):
                self.is_closed = True
        scenarios = [(name, ic.CARD, ['click 1']) for name in ('one', 'two', 'three')]
        with mock.patch.object(ic, 'scenarios', lambda platform: scenarios), \
                mock.patch.object(ic, 'Input', Gone):
            for _, check in ic.checks('linux', lambda test: [], {})[:3]:
                check(None)
        self.assertEqual([one.is_closed for one in started], [True, False])

    def test_an_engine_that_ends_meanwhile(self):
        # It is said, and no other engine is asked
        one = ic.Input.__new__(ic.Input)
        one.test = mock.Mock()
        one.test.do.return_value = b'1'
        one.engine = mock.Mock(returncode=-11)
        one.engine.poll.side_effect = [None, -11]
        self.assertEqual(one.do('say 1'), '1')
        with self.assertRaisesRegex(Wrong, 'the engine has ended, with -11'):
            one.do('say 1')
        self.assertEqual(one.test.do.call_count, 1)


class OtherProgram:
    """The other program, as far as it is told something and says that it has done it"""
    def __init__(self, notes):
        self.notes = notes
        self.told, self.said = [], []
        self.proc = self.stdin = self

    def __enter__(self):
        return self

    def write(self, data):
        self.told += data.decode().splitlines()
        self.said += self.notes + ['DONE 0']
        self.notes = []

    def flush(self):
        pass

    def poll(self):
        return None

    def lines(self):
        return list(self.said)


class Told(unittest.TestCase):
    def start(self, platform, *notes):
        """What the other program is told before the first scenario, and what is printed"""
        other, test, out = OtherProgram(list(notes)), mock.Mock(), io.StringIO()
        test.named = lambda path: path
        test.do = lambda script: b'100 50'
        test.other.return_value = other
        test.engine.proc.poll.return_value = None
        with contextlib.redirect_stdout(out):
            ic.Input(test, platform, [])
        return other.told, out.getvalue()

    def test_the_windows_of_others_are_put_away_first(self):
        self.assertEqual(self.start('windows')[0][:3], ['program Input', 'end', 'focus Input'])
        for platform in ('linux', 'mac'):
            self.assertNotIn('program Input', self.start(platform)[0])

    def test_what_it_has_to_say_is_printed(self):
        self.assertEqual(self.start('windows')[1], '')
        self.assertEqual(self.start('windows', 'NOTE it may be otherwise', 'WINDOW {}')[1], 'NOTE it may be otherwise\n')


class Files(unittest.TestCase):
    def words(self, platform):
        """The actions of the scenarios of a platform, as the other program gets them"""
        for _, (_, place), actions in ic.scenarios(platform):
            for action in ['move ' + place] + actions:
                if action.split(' ')[0] not in ('do', 'say'):
                    for event in ic.events(action):
                        yield event.partition(' ')[::2]

    def test_each_scenario_is_written_down(self):
        for platform in PLATFORMS:
            names = [name for name, _, _ in ic.scenarios(platform)]
            self.assertGreater(len(names), 40)
            self.assertEqual(len(set(names)), len(names))
            self.assertEqual(list(ic.read_expected(platform)), names)

    def test_what_may_come_with_gtk3(self):
        known, instead = ic.read_expected('linux'), ic.read_expected(ic.ALSO)
        self.assertTrue(instead)
        self.assertEqual(list(instead), [name for name in known if name in instead])
        for name, lines in instead.items():
            self.assertNotEqual(lines, known[name])
            # only where GTK's input method decides
            self.assertRegex(name, 'accent|by its number|takes the focus away')

    def test_the_keys_are_there(self):
        for platform in PLATFORMS:
            used = {rest for word, rest in self.words(platform) if word in ('down', 'up', 'hold')}
            self.assertLessEqual(used, set(ic.KEYS + MORE_KEYS[platform]))

    def test_the_other_program_has_the_keys(self):
        x11 = read(os.path.join(CI, PEERS['linux']))
        for key in ic.KEYS + MORE_KEYS['linux']:
            # (X has a name for each letter, digit and F key)
            if len(key) > 1 and not re.fullmatch(r'f\d+|keypad\d|space|comma|period|minus', key):
                self.assertIn("'%s':" % key, x11)
        windows = read(os.path.join(CI, PEERS['windows']))
        rows = [before + key for before, keys in re.findall(r'\{ "(\w*)", "(\w+)", 0x', windows) for key in keys]
        for key in ic.KEYS + MORE_KEYS['windows']:
            self.assertTrue(key in rows or '{ "%s", 0x' % key in windows, key)
        mac = read(os.path.join(CI, PEERS['mac']))
        for key in ic.KEYS + MORE_KEYS['mac']:
            # (a Mac's keyboard has no NumLock)
            if key != 'numLock':
                self.assertRegex(mac, r'\{ "%s", \d+[ ,]' % key)

    def test_the_other_program_knows_what_it_is_told(self):
        written = {'linux': "word == '%s'", 'windows': 'p_word == "%s"', 'mac': 'p_word isEqualToString:@"%s"'}
        for platform in PLATFORMS:
            peer = read(os.path.join(CI, PEERS[platform]))
            for word in {word for word, _ in self.words(platform)}:
                if word in ('down', 'up', 'press', 'release'):
                    self.assertIn("'%s'" % word if platform == 'linux' else '"%s"' % word, peer)
                elif word != 'wait':
                    self.assertIn(written[platform] % word, peer)

    def test_the_part_in_the_engine_hears_the_other_program(self):
        asked = re.findall(r'\bAskEngine\((@"\w+")', read(os.path.join(CI, PEERS['mac'])))
        self.assertTrue(asked)
        for name in asked:
            self.assertIn('Listen(%s,' % name, read(ic.INSERT))

    def test_only_the_engine_has_that_part(self):
        with mock.patch('mac_exchange_check.build_peer', return_value='/built/mac_insert') as built:
            test, words = ic.make_test('mac', 'an engine', 'the other program')
        self.addCleanup(shutil.rmtree, test.work)
        self.assertEqual(built.call_args.args[:2], (test.work, ic.INSERT))
        self.assertEqual(test.engine_env()['DYLD_INSERT_LIBRARIES'], '/built/mac_insert')
        self.assertNotIn('DYLD_INSERT_LIBRARIES', test.env)
        self.assertEqual((test.other_command(), words(test)), (['the other program'], []))
        self.assertEqual(test.engine_command()[0], 'an engine')

    def test_an_engine_on_its_own(self):
        with mock.patch('mac_exchange_check.build_peer', return_value='/built/mac_insert'):
            with_it, _ = ic.make_test('mac', 'an engine', 'the other program')
            alone, _ = ic.make_test('mac', 'an engine', 'the other program', alone=True)
        for test in (with_it, alone):
            self.addCleanup(shutil.rmtree, test.work)
        self.assertEqual(alone.engine_command()[:3], ['the other program', 'alone', with_it.engine_command()[0]])
        self.assertEqual(alone.engine_command()[4:], with_it.engine_command()[2:])
        self.assertIn('strcmp(argv[1], "alone") == 0', read(os.path.join(CI, PEERS['mac'])))

    def test_the_script_has_what_the_scenarios_call(self):
        script = read(ic.SCRIPT)
        for platform in PLATFORMS:
            for _, _, actions in ic.scenarios(platform):
                for handler in re.findall(r'inputCheck\w+', ' '.join(actions)):
                    self.assertRegex(script, r'(?m)^on %s\b' % handler)

    def test_run_in_the_builds(self):
        for name, times in (('build-linux.yml', 1), ('linux-gtk3.yml', 1), ('build-macos.yml', 1),
                            ('build-windows.yml', 2)):
            workflow = read(os.path.join(WORKFLOWS, name))
            self.assertEqual(len(re.findall(r'python3? tools/ci/input_check\.py --engine', workflow)), times, name)


if __name__ == '__main__':
    unittest.main()
