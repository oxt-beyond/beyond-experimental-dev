# Copyright (C) 2026 OXT-Beyond contributors.
#
# This file is part of OXT-Beyond.
#
# OXT-Beyond is free software; you can redistribute it and/or modify it under
# the terms of the GNU General Public License v3 as published by the Free
# Software Foundation.
#
# OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or
# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
# for more details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.

"""tools/ci/snapshot_check.py, without an engine and without a screen: what a user does who
draws an area, how the stacks are painted, what the desktop of a Wayland session is asked,
and the files with what comes."""

import os
import re
import sys
import tempfile
import threading
import time
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
import input_check as ic  # noqa: E402
import snapshot_check as sn  # noqa: E402
import window_check as wc  # noqa: E402

WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
KINDS = ('linux-none', 'linux-openbox', 'linux-wayland', 'windows', 'mac', 'mac-not-allowed', 'mac-27',
         'mac-27-not-allowed')


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


class StandIn(sn.Pictures):
    """What the engine and the other program do, without either"""
    PATIENCE = 0.05

    def __init__(self, waits=False):
        self.happened = []
        self.goes_on = threading.Event()
        if not waits:
            self.goes_on.set()

    def do(self, script):
        self.happened.append(script)
        if not self.goes_on.wait(10):
            raise AssertionError('the script did not end')
        return {'say windowCheckGot()': 'a picture of 1x1\nopenStack of Main', 'say windowCheckWindows()': '0'}.get(script, '')

    def tell(self, lines):
        self.happened += lines
        self.goes_on.set()


class WhatAUserDoes(unittest.TestCase):
    def test_an_area_is_drawn(self):
        self.assertEqual(StandIn().lines_of('draw 220,170 320,250'), [
            'move 220 170', 'press 1', 'move 245 190', 'move 270 210', 'move 295 230', 'move 320 250', 'wait 100',
            'release 1'])

    def test_from_the_other_end(self):
        lines = StandIn().lines_of('draw 320,250 220,170')
        self.assertEqual((lines[0], lines[-3]), ('move 320 250', 'move 220 170'))

    def test_a_click(self):
        self.assertEqual(StandIn().lines_of('draw 260,200 260,200'), ['move 260 200', 'press 1', 'wait 100', 'release 1'])

    def test_the_rest_is_as_in_the_check_of_the_windows(self):
        self.assertEqual(StandIn().lines_of('outside 900,650')[1:4], ['move 900 650', 'press 1', 'release 1'])

    def test_a_script_that_still_waits_ends_with_escape(self):
        stand_in = StandIn(waits=True)
        stand_in.act('give up')
        self.assertEqual(stand_in.happened, ['get empty'] + stand_in.lines_of('key escape') +
                         ['windowCheckSay "the user had to press Escape"'])

    def test_no_escape_when_it_has_ended(self):
        stand_in = StandIn()
        stand_in.act('give up')
        time.sleep(2 * stand_in.PATIENCE)
        self.assertEqual(stand_in.happened, ['get empty'])

    def test_what_came(self):
        stand_in = StandIn()
        self.assertEqual(stand_in.look(), ['a picture of 1x1', 'openStack of Main'])
        self.assertEqual(stand_in.happened[0], 'windowCheckSettle')


class Painting(unittest.TestCase):
    """As many pixels in a row as the script looks at tell where they are"""
    def setUp(self):
        self.script = read(sn.SCRIPT)
        self.enough = int(re.search(r'(?m)^constant kEnough = (\d+)$', self.script).group(1))
        bits = re.search(r'put "([01]+)" into sBits', self.script).group(1)
        times = int(re.search(r'repeat (\d+) times\n +put \(char -\d', self.script).group(1))
        back = [int(n) for n in re.search(r'\(char (-\d+) of sBits \+ char (-\d+) of sBits\) mod 2 after sBits',
                                          self.script).group(1, 2)]
        for _ in range(times):
            bits += str(sum(int(bits[n]) for n in back) % 2)
        self.bits = bits

    def test_no_others_are_the_same(self):
        seen = [self.bits[n:n + self.enough] for n in range(len(self.bits) - self.enough + 1)]
        self.assertEqual(len(set(seen)), len(seen))
        # nor is anything that has only one colour
        self.assertFalse({'0' * self.enough, '1' * self.enough} & set(seen))
        # and there are as many as the widest stack has pixels
        self.assertGreater(len(self.bits), max(int(n) for _, places, *_ in self.places() for n in places))

    @staticmethod
    def places():
        """Where the stacks of the scenarios are"""
        out = []
        for _, actions in sn.scenarios('linux-none'):
            for action in actions:
                made = re.match(r'do makeStack "(\w+)", "([\d,]+)"', action)
                if made:
                    out.append((made.group(1), made.group(2).split(',')))
        return out

    def test_whose_pixel_it_is(self):
        owners = re.search(r'constant kOwners = "([\w,]+)"', self.script).group(1).split(',')
        blues = [int(n) for n in re.search(r'constant kBlues = "([\d,]+)"', self.script).group(1).split(',')]
        table = re.search(r'char \(tBlue div 64 \+ 1\) of "(....)"', self.script).group(1)
        for owner, blue in zip(owners, blues):
            # (a Mac's screen alters a colour a little)
            for near in range(blue - 20, min(blue + 20, 255) + 1):
                self.assertEqual(table[near // 64], owner[0], near)
        # the black, white and grey of the desktop and of a window's frame that are not one's
        self.assertEqual(table[0], '-')
        painted = {name for _, actions in sn.scenarios('linux-none') for action in actions
                   for name in re.findall(r'^do snapshotCheckPaint "(\w+)"', action)}
        self.assertEqual(painted | {'Desktop'}, set(owners))
        self.assertIn('painted("Desktop", ', self.script)
        # (the letters that the script has for them)
        self.assertEqual(set(re.findall(r'\(tOwner, "(\w+)"\)|\(pName, kOwners\) of "(\w+)"', self.script)),
                         {(''.join(name[0] for name in owners), ''), ('', ''.join(name[0] for name in owners))})


class Scenarios(unittest.TestCase):
    def test_each_has_a_name_of_its_own(self):
        for kind in KINDS:
            names = [name for name, _ in sn.scenarios(kind)]
            self.assertEqual(len(set(names)), len(names))
            self.assertGreater(len(names), 9 if kind.endswith('-not-allowed') else 30)

    def test_the_stacks_of_the_scenarios_are_there(self):
        for name, actions in sn.scenarios('linux-none'):
            made = {stack for action in actions for stack in re.findall(r'^do makeStack "(\w+)"', action)}
            used = {stack for action in actions for stack in re.findall(r'stack "(?:" & quote & ")?(\w+)"', action)}
            self.assertLessEqual(used, made, name)

    def test_a_picture_is_taken_in_each(self):
        for name, actions in sn.scenarios('linux-none'):
            self.assertRegex(' '.join(actions), 'snapshotCheck(Take|Export)', name)
            self.assertIn('look', actions, name)

    def test_nothing_is_left_on_the_screen_after_the_user(self):
        for name, actions in sn.scenarios('linux-none'):
            if name.startswith('a user '):
                self.assertRegex(actions[-2], r'^do snapshotCheckTake "from rect 200,150,500,350( at size 150,100)?"$', name)
                self.assertEqual(actions[-1], 'look')

    def test_the_scripts_have_what_the_check_calls(self):
        actions = ' '.join(action for _, actions in sn.scenarios('linux-none') for action in actions)
        called = set(re.findall(r'snapshotCheck[A-Z]\w+', read(sn.__file__) + actions))
        self.assertGreater(len(called), 3)
        for handler in called:
            self.assertRegex(read(sn.SCRIPT), r'(?m)^(on|function|command) %s\b' % handler)
        for handler in set(re.findall(r'\bwindowCheck\w+', read(sn.SCRIPT) + actions)):
            self.assertRegex(read(wc.SCRIPT), r'(?m)^( +put ")?(on|function|command) %s\b' % handler)


class Desktop:
    """What desktop_stand_in.py is told, and what it says of the programs"""
    def __init__(self):
        self.told = []
        self.news = []

    def tell(self, lines):
        self.told += lines

    def heard(self):
        news, self.news = self.news, []
        return news


class ADesktop(unittest.TestCase):
    """What the scenarios of a Wayland session are about: who has been asked what"""
    def setUp(self):
        self.stand_in = StandIn()
        self.stand_in.desktop = self.desktop = Desktop()

    def test_what_it_does(self):
        for does in ('refuses', 'fails', 'waits', 'ends'):
            self.stand_in.act('desktop ' + does)
        self.assertEqual(self.desktop.told, ['refuses', 'fails', 'waits', 'ends'])

    def test_what_the_user_does_with_its_mouse(self):
        self.stand_in.act('desktop draws 100,600 100,600')
        self.assertEqual(self.desktop.told, self.stand_in.lines_of('draw 100,600 100,600'))

    def test_the_picture_is_made_once(self):
        with tempfile.TemporaryDirectory() as folder:
            self.stand_in.test = mock.Mock(path=lambda name: os.path.join(folder, name))
            self.stand_in.act('desktop allows 2')
            path = os.path.join(folder, 'desktop2.png')
            self.assertEqual(self.stand_in.happened, ['snapshotCheckDesktop "%s", 2' % path])
            with open(path, 'w', encoding='utf-8'):
                pass
            self.stand_in.act('desktop allows 2')
            self.assertEqual(len(self.stand_in.happened), 1)
            self.assertEqual(self.desktop.told, ['allows ' + path] * 2)

    def test_what_came(self):
        self.desktop.news = ['ASKED x11:1a', 'CLOSED', 'LEFT A picture 1.png']
        self.stand_in.do = lambda script: {'say snapshotCheckStackOf("x11:1a")': 'Main\n',
                                           'say windowCheckGot()': 'a picture of 1x1'}.get(script, '')
        self.assertEqual(self.stand_in.look(), [
            'a picture of 1x1', 'the desktop has asked the user, in front of Main', 'the question has been taken back',
            'the picture of the desktop is still there'])
        self.assertEqual(self.desktop.told, ['left'])

    def test_the_scenarios_know_what_it_does(self):
        words = set(re.findall(r"'(\w+)'", read(sn.DESKTOP).partition('def do(self, line)')[2]))
        for name, actions in sn.of_the_desktop():
            does = [action.split(' ')[1] for action in actions if action.startswith('desktop ')]
            self.assertTrue(does, name)
            self.assertLessEqual(set(does) - {'is', 'draws'}, words, name)
            self.assertIn('look', actions, name)


class AMac(unittest.TestCase):
    """What is in a picture there besides the engine's windows, and whether the user lets it be"""
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = os.path.join(folder.name, 'desktop1.png')
        self.stand_in = StandIn()
        self.stand_in.test = mock.Mock(path=lambda name: os.path.join(folder.name, name))

    def test_another_program_shows_the_desktop(self):
        self.stand_in.act('desktop is shown')
        self.assertEqual(self.stand_in.happened, [
            'snapshotCheckDesktop "%s", 1' % self.path, 'desktop ' + self.path, 'wait 300'])
        self.assertIsNone(self.stand_in.desktop)

    def test_until_the_scenario_ends(self):
        with mock.patch.object(sn.Windows, 'clear'):
            self.stand_in.clear()
            self.assertEqual(self.stand_in.happened, [])
            self.stand_in.act('desktop is shown')
            for _ in range(2):
                self.stand_in.clear()
        self.assertEqual(self.stand_in.happened[3:], ['no desktop'])

    def later(self, platform, *windows):
        """How often the windows are looked at, when they come as in this list"""
        self.stand_in.platform = platform
        with mock.patch.object(self.stand_in, 'windows', side_effect=windows) as seen, mock.patch.object(time, 'sleep'):
            self.stand_in.later('snapshotCheckTake ""')
        self.assertEqual(self.stand_in.happened, ['windowCheckLater "snapshotCheckTake " & quote & "" & quote & ""'])
        return seen.call_count

    def test_the_user_begins_once_the_engine_waits_for_them(self):
        self.assertEqual(self.later('mac', ['Main'], ['Main'], ['Main'], ['', 'Main']), 4)

    def test_elsewhere_there_is_no_window_to_wait_for(self):
        self.assertEqual(self.later('linux'), 0)

    def test_an_engine_that_does_not_wait_for_the_user(self):
        with self.assertRaises(sn.Wrong):
            self.later('mac', *[['Main']] * 101)

    def test_the_other_program_knows_what_it_is_told(self):
        peer = read(os.path.join(CI, 'mac_peer.mm'))
        for _, actions in sn.of_a_mac(False):
            for action in actions:
                if action.startswith(('panel ', 'no ')):
                    self.assertIn('p_word isEqualToString:@"%s"' % action.split(' ')[0], peer)
        self.assertIn('p_word isEqualToString:@"desktop"', peer)
        self.assertIn('p_rest isEqualToString:@"desktop"', peer)

    def test_a_picture_of_its_own_windows_comes_before_any_that_macos_asks_about(self):
        # (it asks once, so what comes later says nothing about it)
        names = [name for name, actions in sn.of_a_mac(False) if 'is macOS asking' in actions]
        self.assertEqual(names, [name for name, _ in sn.of_a_mac(False)][:len(names)])
        self.assertEqual(names[-1], 'macOS asks the user')
        self.assertGreater(len(names), 2)
        self.assertNotIn('is macOS asking', str(sn.of_a_mac(True)))

    def test_whether_macos_asks(self):
        for codes, said in (([1, 1, 0], 'macOS asks the user'), ([1] * 100, 'macOS does not ask')):
            clock = iter(range(1000))
            with mock.patch('subprocess.run', side_effect=[mock.Mock(returncode=code) for code in codes]) as run, \
                    mock.patch('time.sleep'), mock.patch('time.time', side_effect=lambda: next(clock) * 0.1):
                self.stand_in.act('is macOS asking')
            self.assertEqual(self.stand_in.happened.pop(), 'windowCheckSay "%s"' % said)
            self.assertEqual(run.call_args.args[0], ['killall', 'universalAccessAuthWarn'])

    def test_what_each_mac_is_checked_as(self):
        for version, name in (('15.7.3', 'mac'), ('26.2', 'mac'), ('27.0', 'mac-27'), ('28', 'mac-27'), ('', 'mac')):
            with mock.patch('platform.mac_ver', return_value=(version, ('', '', ''), 'arm64')):
                self.assertEqual(sn.kinds_of('mac'), [name, name + '-not-allowed'], version)
        self.assertEqual(sn.kinds_of('windows'), ['windows'])
        self.assertEqual({kind for kind in KINDS if not kind.startswith('linux')},
                         {'windows', 'mac', 'mac-not-allowed', 'mac-27', 'mac-27-not-allowed'})


class Files(unittest.TestCase):
    def test_each_scenario_is_written_down(self):
        for kind in KINDS:
            self.assertEqual(list(ic.read_expected(kind, sn.FOLDER)), [name for name, _ in sn.scenarios(kind)], kind)

    def test_what_a_picture_shows_is_written_down(self):
        for kind in KINDS:
            for name, lines in ic.read_expected(kind, sn.FOLDER).items():
                if name in ('the color under the mouse', 'the color under the mouse in its own window',
                            'what a script hears is about the last picture'):
                    continue
                self.assertRegex('\n'.join(lines), r'(?m)^(\? )?(a picture of \d+x\d+, across |an error: \d+|no picture)', name)

    def test_run_in_the_builds(self):
        for name, times in (('build-linux.yml', 1), ('linux-gtk3.yml', 1), ('build-macos.yml', 2),
                            ('build-windows.yml', 2)):
            workflow = read(os.path.join(WORKFLOWS, name))
            self.assertEqual(len(re.findall(r'python3? tools/ci/snapshot_check\.py --engine', workflow)), times, name)
        # (one of the two has a Mac that asks its user)
        self.assertRegex(read(os.path.join(WORKFLOWS, 'build-macos.yml')),
                         r'(?s)\n  snapshots-macos-27:\n((?!\n  \S).)*snapshot_check\.py --engine')


if __name__ == '__main__':
    unittest.main()
