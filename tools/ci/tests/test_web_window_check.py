#!/usr/bin/env python3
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

"""Tests for tools/ci/web_window_check.py: which scenarios a page has, that each is written
down, and what the browser is told for them. (The check itself needs a browser.)

  python3 -m unittest discover -s tools/ci/tests
"""

import json
import os
import re
import sys
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import input_check  # noqa: E402
import web_window_check as wwc  # noqa: E402
import window_check  # noqa: E402
from clipboard_exchange import Wrong  # noqa: E402

KINDS = ('web', 'web-page')


class Scenarios(unittest.TestCase):
    def test_each_is_written_down(self):
        for kind, least in (('web', 100), ('web-page', 35)):
            names = [name for name, _ in wwc.scenarios(kind)]
            self.assertGreaterEqual(len(names), least)
            written = input_check.read_expected(kind, wwc.FOLDER)
            self.assertEqual(list(written), names)
            # (one that is only errors would be as it was for ever)
            for name, lines in written.items():
                self.assertFalse([line for line in lines if 'ERROR' in line], name)
                self.assertTrue([line for line in lines if line.startswith('the window of')] or 'many stacks' in name, name)

    def test_a_page_has_all_that_they_need(self):
        for kind in KINDS:
            for name, actions in wwc.scenarios(kind):
                for action in actions:
                    self.assertIn(action.split(' ')[0], ('do', 'say', 'look', 'later', 'wait', 'move', 'press', 'release',
                                                         'click', 'outside', 'key', 'drag', 'size', 'close'), name)

    def test_each_name_of_the_page_is_one(self):
        names = [name for name, _ in window_check.scenarios('web')]
        for start in wwc.PAGE:
            self.assertTrue(any(name.startswith(start) for name in names), start)

    def test_the_canvas_of_the_page_has_no_title_bar(self):
        for _, actions in wwc.scenarios('web-page'):
            self.assertFalse([a for a in actions if re.match('(drag|size|close) Main', a)])


class Told(unittest.TestCase):
    """What the browser is told"""
    def setUp(self):
        self.page = mock.Mock()
        self.windows = [
            {'name': 'Main', 'at': [200, 150], 'size': [300, 200], 'frame': [0, 30, 0, 0], 'is': ['title bar with a close box']},
            {'name': 'Plain', 'at': [0, 0], 'size': [10, 10], 'is': ['no title bar']},
            {'name': 'the page', 'at': [0, 0], 'size': [1280, 1024], 'is': ["the page's canvas"]}]
        self.page.evaluate.side_effect = lambda *_: json.loads(json.dumps(self.windows))
        self.one = wwc.WebWindows.__new__(wwc.WebWindows)
        self.one.platform = 'web'
        self.one.test = mock.Mock()
        self.one.test.engine.page = self.page

    def told(self):
        return [(call[0].split('.')[-1],) + tuple(call[1]) + tuple(call[2].values()) for call in self.page.mock_calls
                if call[0].startswith(('mouse.', 'keyboard.'))]

    def test_the_mouse_and_the_keys(self):
        self.one.tell(['move 3 4', 'press 1', 'release 1', 'press 3', 'down a', 'up a'])
        self.assertEqual(self.told(), [('move', 3, 4), ('down', 'left'), ('up', 'left'), ('down', 'right'),
                                       ('down', 'a'), ('up', 'a')])
        with self.assertRaises(Wrong):
            self.one.tell(['leave'])

    def test_a_close_box(self):
        self.one.tell(['taskbar close Main'])
        self.assertEqual(self.told()[0], ('move', 486, 135))
        with self.assertRaises(Wrong):
            self.one.tell(['taskbar close Plain'])

    def test_which_windows_there_are(self):
        self.assertEqual([window['name'] for window in self.one.windows()], ['Main', 'Plain'])
        self.one.platform = 'web-page'
        self.assertEqual([window['name'] for window in self.one.windows()], ['Main', 'Plain', 'the page'])
        self.assertIsNone(self.one.windows()[0]['looks'])


class Ended(unittest.TestCase):
    def test_an_error_of_the_page_is_the_end(self):
        engine = wwc.Engine(None, '')
        self.assertEqual(engine.poll(), 1)
        engine.page = mock.Mock()
        self.assertIsNone(engine.poll())
        engine.errors.append('RuntimeError: unreachable')
        self.assertEqual(engine.poll(), 1)
        with self.assertRaises(Wrong):
            engine.quit()
        self.assertIsNone(engine.page)


if __name__ == '__main__':
    unittest.main()
