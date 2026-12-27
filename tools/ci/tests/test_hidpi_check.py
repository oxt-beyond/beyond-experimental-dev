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

"""
Tests of what tools/ci/hidpi_check.py works out from the screen, from the
engine's lines and from the settings of GTK 3's dialogs. (The check itself
needs an engine; Build (Linux) runs it with both.)
"""

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import hidpi_check  # noqa: E402

WHITE, MAGENTA = bytes((255, 255, 255)), bytes((255, 0, 255))


def screen(width, height, box=None):
    """A white screen of that many pixels with a magenta box in it"""
    left, top, right, bottom = box or (0, 0, 0, 0)
    return (width, height, [b''.join(MAGENTA if left <= x < right and top <= y < bottom else WHITE
                                     for x in range(width)) for y in range(height)])


class TheCorner(unittest.TestCase):
    """A small stack at 80,60,96,76 on a screen of 100 by 80 points"""

    RECT, POINTS = (80, 60, 96, 76), (100, 80)

    def test_it_is_there(self):
        self.assertTrue(hidpi_check.is_corner(screen(100, 80, self.RECT), self.RECT, self.POINTS))

    def test_it_is_there_at_twice_the_size(self):
        self.assertTrue(hidpi_check.is_corner(screen(200, 160, (160, 120, 192, 152)), self.RECT, self.POINTS))

    def test_a_picture_that_is_smaller_than_the_screen_has_it_in_its_own_place(self):
        # (the engine's picture of a screen may be in points)
        self.assertTrue(hidpi_check.is_corner(screen(50, 40, (40, 30, 48, 38)), self.RECT, self.POINTS))

    def test_it_is_not_there(self):
        self.assertFalse(hidpi_check.is_corner(screen(200, 160), self.RECT, self.POINTS))

    def test_black_is_not_its_color(self):
        black = (200, 160, [bytes(600)] * 160)
        self.assertFalse(hidpi_check.is_corner(black, self.RECT, self.POINTS))

    def test_the_engine_says_where_it_is(self):
        info = hidpi_check.parse(['SCREEN before 0,0,100,80', 'CORNER 80,60,96,76'])
        self.assertEqual(info['corner'], [80, 60, 96, 76])
        self.assertEqual(info['SCREEN before'], '0,0,100,80')


class TheSizeThatGtkKeeps(unittest.TestCase):
    def setUp(self):
        self.home = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.home)

    def write(self, text):
        path = hidpi_check.settings_file(self.home)
        os.makedirs(os.path.dirname(path))
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)

    def test_nothing_is_kept(self):
        self.assertIsNone(hidpi_check.kept_size(self.home))

    def test_what_another_program_left(self):
        hidpi_check.leave_size(self.home, (900, 700), 210)
        self.assertEqual(hidpi_check.kept_size(self.home), (900, 700, 210))

    def test_as_gtk_writes_it(self):
        self.write('[org/gtk/settings/file-chooser]\ndate-format=\'regular\'\nlocation-mode=\'path-bar\'\n'
                   'sidebar-width=148\nsort-column=\'name\'\nwindow-position=(12, 40)\nwindow-size=(1096, 822)\n')
        self.assertEqual(hidpi_check.kept_size(self.home), (1096, 822, 148))

    def test_other_settings_alone(self):
        self.write('[org/gtk/settings/file-chooser]\nsort-column=\'name\'\n')
        self.assertIsNone(hidpi_check.kept_size(self.home))


class TheSizeOfADialog(unittest.TestCase):
    def test_within_a_row(self):
        self.assertTrue(hidpi_check.is_size((2192, 1644), (2200, 1650)))
        self.assertTrue(hidpi_check.is_size((2200, 1600), (2200, 1644)))

    def test_too_large_in_one_direction(self):
        self.assertFalse(hidpi_check.is_size((2192, 1800), (2192, 1644)))
        self.assertFalse(hidpi_check.is_size((4296, 1644), (2192, 1644)))

    def test_there_was_none(self):
        self.assertFalse(hidpi_check.is_size(None, (2192, 1644)))


class TheDialogs(unittest.TestCase):
    """measure_dialogs with an engine and an xdotool that are small scripts"""

    def setUp(self):
        self.work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.work)

    def script(self, name, text):
        path = os.path.join(self.work, name)
        with open(path, 'w', encoding='utf-8') as f:
            f.write('#!/bin/sh\n' + text)
        os.chmod(path, 0o755)
        return path

    def test_both_are_measured_and_cancelled(self):
        # (a window is "open" while there is a file with its number)
        state = os.path.join(self.work, 'state')
        os.mkdir(state)
        engine = self.script('engine', '''
for i in 1 2; do
   : > "%(state)s/$i"
   while [ -e "%(state)s/$i" ]; do sleep 0.05; done
   echo "ANSWERED $i [] Cancel" >> "$OXT_HIDPI_LOG"
done
echo QUIT >> "$OXT_HIDPI_LOG"
''' % {'state': state})
        self.script('xdotool', '''
case "$1" in
   search) for i in 1 2; do case "$4" in *" $i") [ -e "%(state)s/$i" ] && echo $i;; esac; done;;
   getwindowgeometry) echo "Window $2"; echo "  Geometry: ${2}00x50 (screen: 0)";;
   windowfocus) echo $3 > "%(state)s/focus";;
   key) rm "%(state)s/$(cat "%(state)s/focus")";;
esac
exit 0
''' % {'state': state})
        with mock.patch.dict(os.environ, {'PATH': self.work + os.pathsep + os.environ['PATH']}):
            sizes, kept, lines = hidpi_check.measure_dialogs(engine, ':none', self.work, 30)
        self.assertEqual(sizes, [(100, 50), (200, 50)])
        self.assertIsNone(kept)
        self.assertEqual(lines, ['ANSWERED 1 [] Cancel', 'ANSWERED 2 [] Cancel', 'QUIT'])

    def test_an_engine_that_opens_none(self):
        engine = self.script('engine', 'echo "ERROR it" >> "$OXT_HIDPI_LOG"\n')
        self.script('xdotool', 'exit 1\n')
        with mock.patch.dict(os.environ, {'PATH': self.work + os.pathsep + os.environ['PATH']}):
            sizes, kept, lines = hidpi_check.measure_dialogs(engine, ':none', self.work, 30, ((900, 700), 210))
        self.assertEqual((sizes, kept, lines), ([], (900, 700, 210), ['ERROR it']))


class TheScripts(unittest.TestCase):
    def test_they_are_there(self):
        for path in (hidpi_check.SCRIPT, hidpi_check.DIALOG_SCRIPT):
            with open(path, encoding='utf-8') as f:
                self.assertTrue(f.readline().startswith('script "'), path)

    def test_the_help(self):
        done = subprocess.run([sys.executable, hidpi_check.__file__, '--help'], stdout=subprocess.PIPE, check=True)
        self.assertIn(b'--engine', done.stdout)


if __name__ == '__main__':
    unittest.main()
