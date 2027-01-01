# Copyright (C) 2027 OXT-Beyond contributors.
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

"""Tests of the check of input methods (tools/ci/input_method_check.py) that need none: how it
reads what is typed, when what comes of it is right, and that the workflows run it for both
builds with what it needs.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import input_method_check as imc  # noqa: E402

INSTALL, STEP = 'Install GNOME for its check', 'Input method check'
GNOME, FCITX = 'GNOME check', 'Install Fcitx for the input method check'
FETCH, NEWER = "Font file check with Ubuntu 26.04's Pango", "Input method check with Ubuntu 26.04's libX11"
WORKFLOWS = ('build-linux.yml', 'linux-gtk3.yml')


def package_steps(name):
    with open(os.path.join(REPO, '.github', 'workflows', name), encoding='utf-8') as f:
        return {step['name']: step for step in yaml.safe_load(f)['jobs']['package']['steps']}


def words(script):
    return set(re.split(r'[\s()\\]+', script))


class Typed:
    """What is in the fields each time"""
    def __init__(self, *texts):
        self.texts = list(texts)
        self.was_typed = []

    def typed(self, name, keys):
        self.was_typed.append((name, keys))

    def becomes(self, wanted):
        return self.texts.pop(0)


class Windows:
    """An app that answers so often, and that quits with these exit codes"""
    def __init__(self, answers=None, codes=()):
        self.answers = answers
        self.codes = list(codes)
        self.clicked = []
        self.engine = self

    def start_input_method(self):
        pass

    def start_engine(self):
        pass

    def has_keyboard(self, window):
        pass

    def window(self):
        return 'one'

    def click(self, window, place):
        self.clicked.append(window)

    def do(self, script, seconds=60):
        if script == imc.SECOND:
            return b'two'
        if len(self.clicked) - 1 == self.answers:
            raise imc.Wrong('the script did not end')

    def quit(self):
        code = self.codes.pop(0)
        if isinstance(code, Exception):
            raise code
        return code


class Lists:
    """An app whose cursor is at 170,160, and what xwininfo says each time"""
    IBUS = '''
xwininfo: Window id: 0x51b (the root window) (has no name)

     13 children:
     0x60000f "ibus-ui-gtk3": ("ibus-ui-gtk3" "Ibus-ui-gtk3")  195x298+%d+%d  +%d+%d
     0x400002 "Exchange": ("standalone2" "Exchange")  400x300+1+20  +101+120
'''
    FCITX = '     0x400002 "Fcitx5 Input Window": ("fcitx" "fcitx")  256x31+%d+%d  +%d+%d\n'

    def __init__(self, *trees):
        self.trees = list(trees)
        self.keys = []

    def start_input_method(self):
        pass

    def start_lists(self):
        pass

    def start_engine(self):
        pass

    def typed(self, name, keys):
        self.keys.append(keys)

    def xdotool(self, *args):
        self.keys.append(args[-1])

    def do(self, script):
        return b'170,160'

    def tool(self, *command):
        return self.trees.pop(0) if len(self.trees) > 1 else self.trees[0]


class TheCheck(unittest.TestCase):
    def test_what_is_typed(self):
        self.assertEqual(imc.parts('<Hangul>gks<field two>rmf '),
                         [(True, 'Hangul'), (False, 'gks'), (True, 'field two'), (False, 'rmf ')])
        self.assertEqual(imc.parts('abc DEF'), [(False, 'abc DEF')])

    def test_each_is_known_and_has_words_of_its_own(self):
        # (what is no name of a key of X11's is done by the check)
        done = {part for _, _, keys, _ in imc.CASES for is_named, part in imc.parts(keys) if is_named and not part.isalpha()}
        self.assertEqual(done, {'field two', 'start of field one'} | set(imc.DOES))
        self.assertLessEqual(done, set(imc.CLICKS) | set(imc.DOES))
        names = [what for way in imc.WAYS for what, _ in imc.checks(*way)]
        self.assertEqual(len(set(names)), len(names))
        # (every input method is used, and the text of both fields is looked at)
        self.assertEqual({name for _, name, _, _ in imc.CASES}, {imc.PLAIN, imc.KOREAN, imc.HINDI, imc.ETHIOPIC})
        for what, _, _, wanted in imc.CASES:
            self.assertEqual(wanted.count('|'), 1, what)

    def test_the_handler_of_a_key_takes_longer_than_the_next_key(self):
        self.assertGreater(imc.LONGER, 0)
        self.assertIn('put the milliseconds + %d into tEnd' % (imc.DELAY + imc.LONGER), imc.START)

    def test_right_at_once_or_later(self):
        check = imc.types(imc.KOREAN, 'gksrmf ', '한글 |')
        t = Typed('한글 |')
        self.assertIsNone(check(t))
        self.assertEqual(t.was_typed, [(imc.KOREAN, 'gksrmf ')])
        self.assertEqual(check(Typed('|', '한글 |')), 'after 2 tries')

    def test_letters_that_change_places(self):
        check = imc.types(imc.KOREAN, 'gks<Return>rmf ', '한\n글 |')
        t = Typed(*['ㄱ한\nㄹㅡ |'] * imc.TRIES)
        with self.assertRaises(imc.Wrong) as e:
            check(t)
        self.assertEqual(str(e.exception), '"ㄱ한\\nㄹㅡ |" comes of gks<Return>rmf , not "한\\n글 |"')
        self.assertEqual(t.texts, [])

    def test_what_fcitx_forgets_over_the_display(self):
        def of(way):
            return {what.partition(': ')[2] for what, _ in imc.checks(*way)}
        ibus, _, _, fcitx = imc.WAYS
        names = {what for what, name, keys, _ in imc.CASES if name != imc.PLAIN and '<field two>' in keys}
        self.assertEqual(of(ibus) - of(fcitx), names | {'a Korean word, and the text before it is clicked'})
        # (and more is checked where the engine waits for it)
        self.assertEqual(of(fcitx) - of(ibus), {'two windows are clicked in turn', 'the app is quit'})

    def test_an_app_that_stands_still_between_two_windows(self):
        t = Windows(answers=7)
        with self.assertRaises(imc.Wrong) as e:
            imc.goes_to_and_fro(t)
        self.assertEqual(str(e.exception), 'after 7 of %d changes: the script did not end' % imc.CHANGES)
        self.assertEqual(t.clicked, ['one', 'two'] * 4)
        t = Windows()
        imc.goes_to_and_fro(t)
        self.assertEqual(t.clicked, ['one', 'two'] * (imc.CHANGES // 2))

    def test_an_app_that_does_not_quit(self):
        stands_still = subprocess.TimeoutExpired('engine', 20)
        for codes, said in (([0, stands_still], 'it has not ended after 1 that have'),
                            ([imc.Wrong('the script did not end')], 'it has not ended after 0 that have'),
                            ([0, 0, 1], 'exit code 1 after 2 that have quit')):
            with self.subTest(said=said), self.assertRaises(imc.Wrong) as e:
                imc.is_quit(Windows(codes=codes))
            self.assertEqual(str(e.exception), said)
        t = Windows(codes=[0] * imc.QUITS)
        imc.is_quit(t)
        self.assertEqual(t.codes, [])

    def test_where_the_letters_are_listed(self):
        none, far, here = 'no window', Lists.IBUS % ((99, 119) * 2), Lists.IBUS % ((170, 159) * 2)
        with mock.patch.object(imc.time, 'sleep'):
            for trees, said in (([none], 'the cursor is at 170,160, and there is no list'),
                                ([far], 'the cursor is at 170,160, and the list at 99,119'),
                                ([here], None), ([none, far, here], None), ([Lists.FCITX % ((160, 170) * 2)], None)):
                with self.subTest(said=said):
                    t = Lists(*trees)
                    if said is None:
                        imc.lists_at_the_cursor(t)
                        # (each is taken away before the next one)
                        self.assertEqual(t.keys[1::2], ['Escape'] * 3)
                    else:
                        with self.assertRaises(imc.Wrong) as e:
                            imc.lists_at_the_cursor(t)
                        self.assertEqual(str(e.exception), said)
                        self.assertEqual(len(t.keys), 2 * imc.TRIES)

    def test_a_machine_without_it(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.dict(os.environ, {'PATH': folder}), \
                mock.patch.object(imc, 'NEEDED', ('xdotool', 'ibus')), contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(imc.main(['--engine', '/engine']), 1)
        self.assertEqual(out.getvalue(), 'Not here: xdotool, ibus\n')


class TheWorkflows(unittest.TestCase):
    def test_both_builds_run_it_with_what_it_needs(self):
        for workflow in WORKFLOWS:
            with self.subTest(workflow=workflow):
                steps = package_steps(workflow)
                self.assertIn('tools/ci/input_method_check.py --engine "$OXT_ROOT/', steps[STEP]['run'])
                self.assertEqual(steps[STEP]['if'], steps[INSTALL]['if'])
                self.assertEqual(steps[STEP]['if'], steps[FCITX]['if'])
                gtk = '3' if workflow == 'linux-gtk3.yml' else ''
                self.assertLessEqual({'ibus', 'ibus-gtk' + gtk, 'ibus-hangul', 'ibus-m17n', 'm17n-db'},
                                     words(steps[INSTALL]['run']))
                self.assertLessEqual({'fcitx5', 'fcitx5-frontend-gtk' + (gtk or '2'), 'fcitx5-hangul', 'fcitx5-m17n'},
                                     words(steps[FCITX]['run']))
                # (GNOME's check is of a desktop that has IBus alone)
                order = [list(steps).index(name) for name in (INSTALL, GNOME, FCITX, STEP)]
                self.assertEqual(order, sorted(order))

    def test_the_display_once_more_with_a_newer_libx11(self):
        for workflow in WORKFLOWS:
            with self.subTest(workflow=workflow):
                steps = package_steps(workflow)
                self.assertLess(list(steps).index(FETCH), list(steps).index(NEWER))
                self.assertEqual(steps[NEWER]['if'], steps[FETCH]['if'])
                folder = re.search(r'ubuntu_pango\.py --out "([^"]+)"', steps[FETCH]['run'])[1]
                self.assertIn('"%s"/libX11.so*' % folder, steps[NEWER]['run'])
                only = re.search(r'--only "([^"]+)"', steps[NEWER]['run'])[1]
                self.assertEqual([way for _, way, how in imc.WAYS if only in how], ['xim', 'xim'])


if __name__ == '__main__':
    unittest.main()
