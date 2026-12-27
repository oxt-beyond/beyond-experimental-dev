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

"""tools/ci/window_script_size_check.py: how it reads the script's lines, that
the script and the check agree on the stacks, that both workflows that build
for Linux run it, and the engine's repairs that the check was written for
(engine/src/lnxstack.cpp, lnxdcs.cpp and lnxdclnx.cpp): a window that is raised
before the window manager has put it on the screen is asked for its size once
more, and a change is compared with what was asked for last.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import window_script_size_check as wss  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8', errors='replace') as f:
        return f.read()


def body(text, signature):
    """The function that starts with signature, up to its closing brace at the
    start of a line."""
    start = text.index(signature)
    return text[start:text.index('\n}', start)]


class Reading(unittest.TestCase):
    def test_lines(self):
        ready, errors = wss.parse([
            'INFO platform=Linux version=9.7.1',
            'READY WSSMade 6291460 200,150,500,350 200,150,500,350',
            'READY WSSGone 6291461 220,150,476,406 220,150,520,350',
            'READY WSSParts 6291462 220,150,476,406',
            'ERROR no go-WSSGone',
            'DONE'])
        self.assertEqual(ready, {'WSSMade': ('6291460', '200,150,500,350', '200,150,500,350'),
                                 'WSSGone': ('6291461', '220,150,476,406', '220,150,520,350')})
        self.assertEqual(errors, ['no go-WSSGone'])


class ScriptAgrees(unittest.TestCase):
    def setUp(self):
        self.text = read('tools', 'ci', 'window-script-size-check.livecodescript')

    def test_cases_in_their_order(self):
        self.assertEqual(re.findall(r'^\s*showCase "(\w+)", ', self.text, re.M), [name for name, _ in wss.CASES])

    def test_no_wanted_size_is_a_new_stacks(self):
        # 256 by 256 is what a window has when the fault is there
        for rect in re.findall(r'^\s*showCase "\w+", "([\d,]+)"', self.text, re.M):
            width, height = wss.rect_size(rect)
            self.assertNotEqual(width, 256)
            self.assertNotEqual(height, 256)

    def test_changes_back_follow_at_once(self):
        # nothing that waits, or that sends another request, between a change
        # and the one that takes it back
        for name in ('WSSBack', 'WSSPixel', 'WSSMoved'):
            self.assertRegex(self.text, r'settle\n'
                             r'   set the (\w+) of stack "%s" to [^\n]+\n'
                             r'   set the \1 of stack "%s" to [^\n]+\n'
                             r'   put the rect of stack "%s" into tRect\n' % (name, name, name))


class Workflows(unittest.TestCase):
    def test_both_linux_builds_run_it(self):
        for name in ('build-linux.yml', 'linux-gtk3.yml'):
            self.assertIn('python3 tools/ci/window_script_size_check.py --engine', read('.github', 'workflows', name))


class EngineFix(unittest.TestCase):
    def test_a_raised_window_is_asked_for_its_size_again(self):
        raise_window = body(read('engine', 'src', 'lnxdcs.cpp'), 'void MCScreenDC::raisewindow(Window window)')
        self.assertLess(raise_window.index('gdk_window_raise(window);'), raise_window.index('view_device_raised();'))

        raised = body(read('engine', 'src', 'lnxstack.cpp'), 'void MCStack::view_device_raised(void)')
        ask = raised.index('view_device_askgeometry(m_asked_geometry, true, true);')
        self.assertLess(raised.index('if (!m_geometry_is_asked'), ask)
        # only a window that is not on the screen yet
        self.assertLess(raised.index('map_state != IsUnmapped'), ask)

    def test_a_change_is_compared_with_the_last_request(self):
        text = read('engine', 'src', 'lnxstack.cpp')
        set_geometry = body(text, 'MCRectangle MCStack::view_device_setgeom(')
        ask = set_geometry.index('view_device_askgeometry(p_rect, t_move, t_resize);')
        for name in ('x', 'y', 'width', 'height'):
            self.assertLess(set_geometry.index('m_asked_geometry.%s != p_rect.%s' % (name, name)), ask)
        # the only place that asks: what was asked for is kept there
        for call in ('gdk_window_move_resize(window', 'gdk_window_move(window', 'gdk_window_resize(window'):
            self.assertEqual(len(re.findall('^\\s*' + re.escape(call), text, re.M)), 1, call)
        asks = body(text, 'void MCStack::view_device_askgeometry(')
        self.assertIn('m_asked_geometry = p_rect;', asks)
        self.assertIn('m_geometry_is_asked = true;', asks)

    def test_until_the_window_manager_answers(self):
        text = read('engine', 'src', 'lnxdclnx.cpp')
        start = text.index('case GDK_CONFIGURE:')
        configure = text[start:text.index('case GDK_CLIENT_EVENT:', start)]
        self.assertLess(configure.index('view_device_geometryanswered();'), configure.index('F_RESIZABLE'))
        # and a new window has not been asked for anything
        realize = body(read('engine', 'src', 'lnxstack.cpp'), 'void MCStack::realize()')
        self.assertLess(realize.index('window = gdk_window_new('), realize.index('view_device_geometryanswered();'))


if __name__ == '__main__':
    unittest.main()
