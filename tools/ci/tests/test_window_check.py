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

"""tools/ci/window_check.py without an engine: what is written about a window, what a
user does with it, how what is seen is compared with what was seen before, and that the
scenarios, the other programs and the files with what was seen fit together. The check
itself moves, sizes and closes windows in build-linux.yml, linux-gtk3.yml,
build-windows.yml and build-macos.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import unittest
import xml.etree.ElementTree
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import input_check as ic  # noqa: E402
import window_check as wc  # noqa: E402
from clipboard_exchange import Wrong  # noqa: E402

WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
PLATFORMS = ('linux', 'windows', 'mac')
PEERS = {'linux': 'x11_peer.py', 'windows': 'windows_peer.cpp', 'mac': 'mac_peer.mm'}
KINDS = ['linux-' + name for name in wc.MANAGERS] + ['windows', 'mac']


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def window(name='Main', **more):
    """One as the other program describes it"""
    return dict({'name': name, 'at': [200, 150], 'size': [300, 200], 'is': ['normal'],
                 'looks': list(wc.STACKS.get(name, (0, (1, 2, 3)))[1])}, **more)


class Lines(unittest.TestCase):
    def test_what_is_written_about_a_window(self):
        self.assertEqual(wc.about(window()), '300x200 at 200,150, normal')
        self.assertEqual(wc.about(window(frame=[1, 20, 1, 5], limits=[32, 32, 400, 300], owner='Other')),
                         '300x200 at 200,150, frame 1,20,1,5, normal, from 32x32 to 400x300, belongs to Other')
        self.assertIn('belongs to another', wc.about(window(owner='')))

    def test_what_its_middle_looks_like(self):
        red = wc.STACKS['Main'][1]
        self.assertEqual(wc.about(window(looks=[red[0] - 20, red[1] + 20, red[2]])), '300x200 at 200,150, normal')
        self.assertIn('its middle is that of Other', wc.about(window(looks=list(wc.STACKS['Other'][1]))))
        self.assertIn('its middle is 0,0,0', wc.about(window(looks=[0, 0, 0])))
        self.assertIn('its middle is not on the screen', wc.about(window(looks=None)))
        # a minimized one is not on the screen
        self.assertEqual(wc.about(window(looks=[0, 0, 0], **{'is': ['minimized']})), '300x200 at 200,150, minimized')
        # and a palette's place is the next free one
        self.assertEqual(wc.about(window(size=[0, 0], at=[160, 700], **{'is': ['minimized', 'tool window']})),
                         '0x0 at the bottom of the screen, minimized, tool window')

    def test_no_two_stacks_look_the_same(self):
        for name, (_, colour) in wc.STACKS.items():
            self.assertIsNone(wc.colour_of(name, colour))
            for other in set(wc.STACKS) - {name}:
                self.assertEqual(wc.colour_of(other, colour), 'its middle is that of ' + name)


class Compared(unittest.TestCase):
    def test_a_line_that_does_not_come_every_time(self):
        self.assertEqual(wc.joined(['a', 'b', 'c'], ['a', 'c']), ['a', '? b', 'c'])
        self.assertEqual(wc.joined(['a', '? b', 'c'], ['a', 'b', 'c', 'd']), ['a', '? b', 'c', '? d'])
        self.assertEqual(wc.joined(['a', 'b'], ['a', 'x']), ['a', '? b', '? x'])
        self.assertEqual(wc.joined(['a', 'b'], ['a', 'b']), ['a', 'b'])

    def test_either_is_as_it_was(self):
        wanted = ['a', '? b', 'c']
        self.assertTrue(wc.is_as(wanted, ['a', 'c']))
        self.assertTrue(wc.is_as(wanted, ['a', 'b', 'c']))
        for got in (['a', 'b'], ['b', 'a', 'c'], ['a', 'b', 'b', 'c'], ['a', 'c', 'd'], []):
            self.assertFalse(wc.is_as(wanted, got), got)
        # what a line has in it is no pattern
        self.assertFalse(wc.is_as(['a.c'], ['abc']))

    def test_what_differs_is_said(self):
        with mock.patch.object(wc, 'TRIES', 1), self.assertRaises(Wrong) as raised:
            wc.compared(['a', '? b', '? c', 'd'], lambda: ['a', 'b', 'x'])
        # a line that need not come is no difference
        self.assertNotIn('c', str(raised.exception).replace('comes', '').replace('came', ''))
        self.assertIn('    -d\n    +x', str(raised.exception))

    MENU = ('the window of standalone-community: %dx%d at %d,%d, without the window manager, dropdown_menu, border, '
            'can be moved, from %dx%d to %dx%d')

    def test_a_menu_may_be_as_large_as_the_text_of_other_fonts(self):
        wanted = ['openStack of Main', self.MENU % (63, 172, 1170, 812, 63, 172, 63, 172) + ', its middle is 205,205,205']
        for menu in ((66, 172, 1170, 812, 66, 172, 66, 172), (60, 160, 1173, 824, 60, 160, 60, 160)):
            got = ['openStack of Main', self.MENU % menu + ', its middle is that of Main']
            self.assertEqual(wc.as_wanted(wanted, got), wanted)
            self.assertIsNone(wc.compared(wanted, lambda: got))
        for menu in ((66, 172, 1290, 812, 66, 172, 66, 172), (66, 172, 1170, 640, 66, 172, 66, 172)):
            got = ['openStack of Main', self.MENU % menu]
            self.assertEqual(wc.as_wanted(wanted, got), got)
        # what kind of window it is stays the same
        other = [line.replace('dropdown_menu', 'popup_menu') for line in wanted]
        self.assertEqual(wc.as_wanted(wanted, other), other)

    def test_a_line_that_need_not_come_can_be_about_a_menu(self):
        menu = self.MENU % (63, 172, 1170, 812, 63, 172, 63, 172)
        other = menu.replace('63x', '66x')
        self.assertEqual(wc.as_wanted(['? ' + menu], [other]), [menu])
        # of two that are near it is the nearest
        self.assertEqual(wc.as_wanted([menu.replace('1170', '1190'), menu], [other]), [menu])

    def test_the_place_of_no_other_window_is_near(self):
        for line in ('the window of Main: 300x200 at 200,150, frame 1,20,1,5, normal, can be moved',
                     'moveStack(200,150) of Main', 'a script sees Main: 300x200 at 200,150, mode 1',
                     'the window of standalone-community: 1024x768 at 0,0, skip taskbar, its middle is 0,0,255'):
            other = re.sub(r'(at |\()\d+', r'\g<1>201', line)
            self.assertNotEqual(line, other)
            self.assertEqual(wc.as_wanted([line], [other]), [other])

    def test_a_window_that_a_user_has_moved_may_be_a_pixel_off(self):
        wanted = ['moveStack(431,127) of Palette', 'a script sees Palette: 120x100 at 461,150, frame 0,37,0,0, mode 4',
                  'the window of Palette: 120x100 at 461,150, frame 0,37,0,0, utility']
        got = [line.replace('431', '430').replace('461', '460') for line in wanted]
        self.assertEqual(wc.as_wanted(wanted, got, dragged=True), wanted)
        self.assertEqual(wc.as_wanted(wanted, got), got)
        # but no other size, and no two pixels
        for line in (wanted[1].replace('120x100', '121x100'), wanted[1].replace('461', '459'),
                     wanted[1].replace('mode 4', 'mode 5')):
            self.assertEqual(wc.as_wanted(wanted, [line], dragged=True), [line])

    def test_what_is_seen_through_a_window_may_be_rounded_in_another_way(self):
        line = 'the window of Main: 450x300 at 300,225, frame 8,31,8,8, title, opacity 50%, active, its middle is 111,106,152'
        self.assertEqual(wc.as_wanted([line], [line.replace('106,152', '107,153')]), [line])
        for other in (line.replace('106', '109'), line.replace('450x300', '451x300'), line.replace('50%', '49%')):
            self.assertEqual(wc.as_wanted([line], [other]), [other])
        # nothing shows through this one
        line = line.replace('opacity 50%, ', '')
        other = line.replace('152', '153')
        self.assertEqual(wc.as_wanted([line], [other]), [other])

    def test_the_colour_of_a_backdrop(self):
        line = 'the window of : 1024x768 at 0,0, no shadow, its middle is 0,0,252'
        self.assertEqual(wc.as_wanted([line], [line.replace('252', '248')]), [line])
        for other in (line.replace('252', '240'), line.replace('1024', '1023')):
            self.assertEqual(wc.as_wanted([line], [other]), [other])
        # and it is written down once
        comes = [[line.replace('252', shade)] for shade in ('252', '249', '251', '252')]
        self.assertEqual(wc.recorded(lambda: comes.pop(0)), [line])

    def test_a_window_without_a_colour_is_as_the_theme_of_gtk_2_or_3(self):
        self.assertEqual(wc.colour_of('Main', [246, 245, 244]), 'its middle is 220,218,213')
        self.assertEqual(wc.colour_of('Main', [220, 218, 213]), 'its middle is 220,218,213')
        self.assertEqual(wc.colour_of('Main', [246, 245, 243]), 'its middle is 246,245,243')

    def test_only_what_a_user_moves(self):
        given = []
        with mock.patch.object(wc, 'compared', lambda wanted, once, dragged: given.append(dragged)), \
                mock.patch.object(wc.input_check, 'read_expected', return_value={'a': [], 'b': []}):
            what = [('a', ['do beep', 'drag Main 60,40', 'look']), ('b', ['do beep', 'look'])]
            for _, check in wc.checks('linux', 'linux-none', None, what=lambda kind: what)[:2]:
                check(None)
        self.assertEqual(given, [True, False])

    def test_it_is_tried_again(self):
        comes = iter((['x'], ['a']))
        self.assertEqual(wc.compared(['a'], lambda: next(comes)), 'after 2 tries')
        self.assertIsNone(wc.compared(['a'], lambda: ['a']))
        times = []
        with self.assertRaises(Wrong):
            wc.compared(['a'], lambda: times.append(1) or ['x'])
        self.assertEqual(len(times), wc.TRIES)

    def test_it_is_recorded(self):
        comes = [['a', 'b'], ['a']] + [['a', 'b']] * (wc.TIMES - 2)
        self.assertEqual(wc.recorded(lambda: comes.pop(0)), ['a', '? b'])
        self.assertEqual(comes, [])


class StandIn(wc.Windows):
    """What the engine and the other program do, without either"""
    def __init__(self, *windows, script=(), platform='linux'):
        self.platform = platform
        self.shown = list(windows)
        self.script = list(script)
        self.told = []
        self.did = []
        # How many windows a script knows of
        self.known = 0
        self.seen, self.order = {}, None

    def do(self, script):
        self.did.append(script)
        if script == 'say windowCheckWindows()':
            return '%d\n' % self.known
        return '\n'.join(self.script) if script == 'say windowCheckGot()' else ''

    def tell(self, lines, meanwhile=lambda: None):
        self.told += lines
        meanwhile()
        return []

    def windows(self):
        return self.shown


class Looks(unittest.TestCase):
    def look(self, stand_in):
        with mock.patch.object(wc.time, 'sleep'):
            return stand_in.look()

    def test_only_what_is_different(self):
        stand_in = StandIn(window(), window('Other'), script=['openStack of Main'])
        self.assertEqual(self.look(stand_in), [
            'openStack of Main', 'the window of Main: 300x200 at 200,150, normal',
            'the window of Other: 300x200 at 200,150, normal', 'on the screen, from the front: Main, Other'])
        stand_in.script = []
        self.assertEqual(self.look(stand_in), [])
        stand_in.shown = [window('Other', at=[1, 2]), window()]
        self.assertEqual(self.look(stand_in), ['the window of Other: 300x200 at 1,2, normal',
                                               'on the screen, from the front: Other, Main'])
        stand_in.shown = []
        self.assertEqual(self.look(stand_in), ['the window of Main: is gone', 'the window of Other: is gone',
                                               'on the screen, from the front: nothing'])

    def test_a_window_that_comes_back_slowly(self):
        class Slow(StandIn):
            """It is there when this has been asked as often"""
            after = 5

            def windows(self):
                self.after -= 1
                return self.shown if self.after < 0 else []
        stand_in = Slow(window())
        stand_in.known = 1
        self.assertEqual(self.look(stand_in)[-1], 'on the screen, from the front: Main')
        # (settled again, with it)
        self.assertGreater(stand_in.did.count('windowCheckSettle'), 1)
        # one that the program itself has hidden never comes
        stand_in = StandIn(window())
        stand_in.known = 2
        self.assertEqual(self.look(stand_in)[-1], 'on the screen, from the front: Main')
        self.assertEqual(stand_in.did.count('windowCheckSettle'), 10)

    def test_windows_that_never_rest(self):
        class Moves(StandIn):
            def windows(self):
                self.shown[0]['at'] = [self.shown[0]['at'][0] + 1, 0]
                return [dict(one) for one in self.shown]
        with self.assertRaisesRegex(Wrong, 'do not come to rest'):
            self.look(Moves(window()))

    def test_a_scenario(self):
        stand_in = StandIn()
        shown = [window()]
        does = stand_in.do
        stand_in.do = lambda script: stand_in.shown.extend(shown) if script == 'go' else does(script)
        with mock.patch.object(wc.time, 'sleep'):
            self.assertEqual(stand_in.scenario(['do go', 'look', 'look']), [
                'the window of Main: 300x200 at 200,150, normal', 'on the screen, from the front: Main', '--',
                'nothing is different'])

    def test_what_comes_by_luck_on_linux(self):
        news = ['suspendStack of Main', 'suspend of Main', 'resume of Main']
        for platform, actions, comes in (('linux', ['look'], news[:1]), ('linux', ['leave', 'look'], news),
                                         ('windows', ['look'], news), ('mac', ['look'], news)):
            stand_in = StandIn(window(), script=news, platform=platform)
            with mock.patch.object(wc.time, 'sleep'):
                got = stand_in.scenario(actions)
            self.assertEqual([line for line in got if line in news], comes, (platform, actions))

    def test_what_is_heard_when_the_app_quits(self):
        class Quits(StandIn):
            def tell(self, lines, meanwhile=lambda: None):
                super().tell(lines, meanwhile)
                self.told.append('and then')
                return ['OWNER taken', 'ASKED', 'GONE', 'ANSWERED', 'GROUPS GONE', 'DONE 0'] if lines == ['watched'] else []

            def do(self, script):
                self.told.append(script)
                if script.endswith('quit'):
                    self.engine.wait.return_value = 3
                    raise Wrong('the engine ended with 3')
        for action, does in (('quit', '\nquit'), ('quit set the backdrop to "none"', 'set the backdrop to "none"\nquit')):
            stand_in = Quits()
            stand_in.engine, stand_in.test = mock.Mock(), mock.Mock()
            with mock.patch.object(wc.time, 'sleep'):
                self.assertEqual(stand_in.scenario([action]), [
                    'the app ends with 3', 'the window of Main belongs to no other any more',
                    'the window manager is asked if it is done', 'the window of Main is gone', 'the app waits until it is',
                    'all of the app is gone'])
            # the other program looks before the app quits, and until it has
            self.assertEqual(stand_in.told[-5:], ['watch Main', 'and then', 'watched', does, 'and then'])
            # what comes next begins an engine of its own
            self.assertIsNone(stand_in.test.engine.proc)

    def test_a_window_that_comes_a_moment_later(self):
        class Slow(StandIn):
            def windows(self):
                return self.shown if len(self.told) > 2 else self.told.append('windows') or []
        with mock.patch.object(wc.time, 'sleep'):
            self.assertEqual(Slow(window()).named('Main'), window())
            with self.assertRaisesRegex(Wrong, 'there is no window "Other"'):
                Slow(window()).named('Other')


class Begins(unittest.TestCase):
    def test_what_is_done_first(self):
        class Started(StandIn):
            def __init__(self, platform):
                super().__init__(window(), platform=platform)
                wc.Windows.__init__(self, mock.MagicMock(), platform, [])
        for platform in PLATFORMS:
            with mock.patch.object(wc.time, 'sleep'):
                started = Started(platform)
            # A Mac has a screen of the size that the others have
            before = ['screens 1024,768,0,0'] if platform == 'mac' else []
            self.assertEqual(started.told[:len(before) + 1], before + ['program Exchange'])
            # A user has done something in the program, whatever comes after it
            self.assertEqual([line for line in started.told if line.startswith('press')], ['press 1'])
            self.assertIn('move 250 200', started.told)
            self.assertEqual(started.did[-2:], ['windowCheckEnd', 'windowCheckSettle\nget windowCheckGot()'])
            self.assertIsNone(started.order)


class Ends(unittest.TestCase):
    """Which engine a scenario has"""
    def went(self, *scenarios):
        """What happened with the engines while these were gone through, each what it does"""
        happened = []

        class OfOneEngine:
            def __init__(self, test, platform, words):
                happened.append('begins')

            def works(self):
                return True

            def scenario(self, actions):
                happened.append(actions[0])
                if actions[0] == 'hangs':
                    raise Wrong('there is no window "Main"')
                return ['nothing is different']

            def close(self):
                happened.append('ends')
        engine = mock.Mock()
        engine.stop.side_effect = lambda: happened.append('is stopped')
        engine.quit.side_effect = lambda: happened.append('quits')
        with mock.patch.object(ic, 'read_expected', lambda kind, folder: {}):
            checks = wc.checks('linux', 'linux-none', lambda test: [], {}, windows=OfOneEngine,
                               what=lambda kind: [(actions[0], actions) for actions in scenarios])
        for _, check in checks:
            try:
                check(mock.Mock(engine=engine))
            except Wrong:
                happened.append('fails')
        return happened

    def test_all_have_the_same(self):
        self.assertEqual(self.went(['one'], ['two']), ['begins'] + ['one'] * wc.TIMES + ['two'] * wc.TIMES + ['ends'])

    def test_what_one_leaves_behind_is_not_in_the_way(self):
        self.assertEqual(self.went(['hangs'], ['two']),
                         ['begins', 'hangs', 'ends', 'is stopped', 'fails', 'begins'] + ['two'] * wc.TIMES + ['ends'])

    def test_after_the_backdrop(self):
        self.assertEqual(self.went(['do set the backdrop to "blue"'], ['two']),
                         ['begins', 'do set the backdrop to "blue"', 'ends', 'quits'] * wc.TIMES +
                         ['begins'] + ['two'] * wc.TIMES + ['ends'])


@unittest.skipIf(os.name == 'nt', 'there is no such session on Windows')
class AWaylandSession(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        # (the window manager of the session is there a moment later than the session)
        self.stands_in('xprop', '[ "$2" != -spy ] || exec sleep 60\n'
                                '[ -e "$XDG_RUNTIME_DIR/asked" ] && echo "$2(WINDOW): window id # 0x200006"\n'
                                'touch "$XDG_RUNTIME_DIR/asked"')
        path = mock.patch.dict(os.environ, PATH=self.folder + os.pathsep + os.environ['PATH'], DISPLAY=':99')
        path.start()
        self.addCleanup(path.stop)

    def stands_in(self, program, does):
        path = os.path.join(self.folder, program)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write('#!/bin/sh\n%s\n' % does)
        os.chmod(path, 0o755)

    def start(self):
        return wc.start_wayland(os.path.join(self.folder, 'runtime'))

    def test_what_a_program_in_it_has(self):
        self.stands_in('dbus-run-session', 'cp "${1#--config-file=}" "$XDG_RUNTIME_DIR/config" || exit 1\n'
                                           '[ "$2 $3" = "-- mutter" ] || exit 1\n'
                                           'while [ "$2" != sh ]; do shift; done; shift\n'
                                           'export DISPLAY=:7 XAUTHORITY=/x/auth WAYLAND_DISPLAY=wayland-0\n'
                                           'export DBUS_SESSION_BUS_ADDRESS=unix:path=/x/bus; exec "$@"')
        session, env = self.start()
        self.assertIsNone(session.poll())
        self.assertEqual([env[name] for name in ('DISPLAY', 'XAUTHORITY', 'WAYLAND_DISPLAY', 'XDG_SESSION_TYPE',
                                                 'DBUS_SESSION_BUS_ADDRESS')],
                         [':7', '/x/auth', 'wayland-0', 'wayland', 'unix:path=/x/bus'])
        # the bus starts nothing that this computer has for others to ask
        with open(os.path.join(self.folder, 'runtime', 'config'), encoding='utf-8') as f:
            config = xml.etree.ElementTree.fromstring(f.read())
        self.assertEqual({child.tag for child in config}, {'type', 'listen', 'policy'})
        self.assertEqual(env['XDG_RUNTIME_DIR'], os.path.join(self.folder, 'runtime'))
        wc.end_wayland(session)
        self.assertIsNotNone(session.poll())

    def test_one_that_does_not_start(self):
        self.stands_in('dbus-run-session', 'exit 1')
        with self.assertRaisesRegex(RuntimeError, 'the Wayland session did not start'):
            self.start()


class WhatAUserDoes(unittest.TestCase):
    def setUp(self):
        self.stand_in = StandIn(window(frame=[1, 20, 1, 5]), window('Palette', at=[420, 120], size=[120, 100]))

    def test_a_window_is_dragged_by_its_title_bar(self):
        lines = self.stand_in.lines_of('drag Main 40,20')
        self.assertEqual(lines[:2], ['move 350 140', 'press 1'])
        self.assertEqual(lines[-3:], ['move 390 160', 'wait 100', 'release 1'])
        with self.assertRaisesRegex(Wrong, '"Palette" has no title bar'):
            self.stand_in.lines_of('drag Palette 1,1')

    def test_a_window_is_sized_by_its_corner(self):
        lines = self.stand_in.lines_of('size Main -40,20')
        # (within the frame, below the content and right of it)
        self.assertEqual(lines[:2], ['move 499 353', 'press 1'])
        self.assertEqual(lines[-3:], ['move 459 373', 'wait 100', 'release 1'])

    def test_a_click(self):
        self.assertEqual(self.stand_in.lines_of('click Palette 10,20')[1:4], ['move 430 140', 'press 1', 'release 1'])
        self.assertEqual(self.stand_in.lines_of('outside 900,650')[1:4], ['move 900 650', 'press 1', 'release 1'])
        with self.assertRaisesRegex(Wrong, 'there is no window "Other"'):
            self.stand_in.lines_of('click Other 1,1')

    def test_the_taskbar(self):
        self.assertEqual(self.stand_in.lines_of('minimize Main'), ['taskbar minimize Main'])
        self.assertEqual(self.stand_in.lines_of('leave'), ['leave'])


class Files(unittest.TestCase):
    def test_what_is_written_is_read(self):
        got = {'a stack': ['openStack of Main', '--', '? moveStack(1,2) of Main'], 'another': []}
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch.object(ic, 'expected_file', lambda kind, _: os.path.join(folder, kind + '.txt')):
            ic.write_expected('linux-none', got, wc.FOLDER)
            self.assertEqual(ic.read_expected('linux-none', wc.FOLDER), got)

    def test_each_scenario_is_written_down(self):
        for kind in KINDS:
            names = [name for name, _ in wc.scenarios(kind)]
            self.assertGreater(len(names), 90)
            self.assertEqual(len(set(names)), len(names))
            self.assertEqual(list(ic.read_expected(kind, wc.FOLDER)), names)

    def test_what_comes_otherwise_with_gtk_3(self):
        with tempfile.TemporaryDirectory() as folder:
            for name, words, other in (('two', b'libgtk-x11-2.0.so.0', None), ('three', b'libgtk-3.so.0', 'linux-gtk3-xfwm4')):
                engine = os.path.join(folder, name)
                with open(engine, 'wb') as f:
                    f.write(b'\0' + words + b'\0')
                self.assertEqual(wc.also('linux-xfwm4', engine), other)
                self.assertIsNone(wc.also('windows', engine))
        self.assertEqual(wc.known_of('linux-gtk3-none', wc.FOLDER), {})
        for kind in ('linux-openbox', 'linux-xfwm4'):
            usual, other = ic.read_expected(kind, wc.FOLDER), wc.known_of(kind.replace('-', '-gtk3-'), wc.FOLDER)
            self.assertIn('a user resizes it', other)
            self.assertLessEqual(set(other), set(usual))
            for name in other:
                # (the same at the end)
                self.assertNotEqual(other[name], usual[name])
                self.assertEqual([line for line in other[name] if line.startswith('a script sees')],
                                 [line for line in usual[name] if line.startswith('a script sees')])
            given = []
            what = [(name, ['do beep']) for name in ('a user resizes it', 'a user maximizes it')]
            with mock.patch.object(wc, 'compared', lambda wanted, once, dragged: given.append(wanted)):
                for _, check in wc.checks('linux', kind, None, what=lambda _: what,
                                          other=kind.replace('-', '-gtk3-'))[:2]:
                    check(None)
            self.assertEqual(given, [other['a user resizes it'], usual['a user maximizes it']])

    def test_the_stacks_of_the_scenarios(self):
        for platform in PLATFORMS:
            for name, actions in wc.scenarios(platform):
                made = {stack for action in actions for stack in re.findall(r'^do makeStack "(\w+)"', action)}
                for action in actions:
                    used = set(re.findall(r'stack "(\w+)"', action))
                    if action.split(' ')[0] in ('click', 'drag', 'size') + wc.TASKBAR:
                        used.add(action.split(' ')[1])
                    # (one is made by "create stack")
                    self.assertLessEqual(used, made | {'Main'} if name == 'a stack is made' else made, name)

    def test_the_other_program_knows_what_it_is_told(self):
        written = {'linux': "word == '%s'", 'windows': 'p_word == "%s"', 'mac': 'p_word isEqualToString:@"%s"'}
        for platform in PLATFORMS:
            peer = read(os.path.join(CI, PEERS[platform]))
            first = [line.split(' ')[0] for line in wc.Windows.BEFORE.get(platform, [])]
            more = ['watch', 'watched', 'manage'] if platform == 'linux' else []
            for word in ['windows', 'taskbar', 'program'] + first + more:
                self.assertIn(written[platform] % word, peer)
        where = {'linux': 'x11_peer.py', 'windows': 'windows_peer.cpp', 'mac': 'mac_insert.mm'}
        for name in where.values():
            peer = read(os.path.join(CI, name))
            for what in ('minimize', 'show', 'close'):
                self.assertRegex(peer, '[\'"]%s[\'"]' % what)

    def test_the_part_in_the_engine_hears_the_other_program(self):
        asked = re.findall(r'AskEngine\((@"\w+")', read(os.path.join(CI, PEERS['mac'])))
        self.assertEqual(len(asked), 3)
        heard = re.findall(r'Listen\((@"\w+")', read(ic.INSERT))
        self.assertEqual(sorted(asked), sorted(heard))

    def test_the_script_has_what_the_check_calls(self):
        script = read(wc.SCRIPT)
        called = set(re.findall(r'\bwindowCheck\w+', read(wc.__file__))) | {'makeStack', 'makeShape'}
        for handler in called:
            # (or in the script that it gives to the card of a stack)
            self.assertRegex(script, r'(?m)^( +put ")?(on|function|command) %s\b' % handler)

    def test_run_in_the_builds(self):
        for name, times in (('build-linux.yml', 1), ('linux-gtk3.yml', 1), ('build-macos.yml', 1),
                            ('build-windows.yml', 2)):
            workflow = read(os.path.join(WORKFLOWS, name))
            self.assertEqual(len(re.findall(r'python3? tools/ci/window_check\.py --engine', workflow)), times, name)


if __name__ == '__main__':
    unittest.main()
