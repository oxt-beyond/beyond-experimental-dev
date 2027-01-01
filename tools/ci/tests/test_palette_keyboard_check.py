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

"""tools/ci/palette_keyboard_check.py: how it reads its stack's report and the
window manager's list, that the Linux build runs it, and that its stack
reports on the stacks it asks for; and that an open Inspector that only
follows the selection says so (ide/Toolset/palettes/inspector/revinspector
.livecodescript). Read as text, without an engine; the check itself runs the
IDE under two window managers in build-linux.yml, and
tests/lcs/menubar/raise-windows.livecodescript tests the menu bar's part.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import palette_keyboard_check as pkc  # noqa: E402

REPORT = '''TEXT one+2
FIELD 1990,560
SHOWS 1500,200,2200,640 6292196 PaletteKeyboardCheck
SHOWS 0,75,200,971 6292218 revTools
SHOWS 237,128,515,570 6292305 revPropertyInspector 1
END
'''


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8') as f:
        return f.read()


class TheReport(unittest.TestCase):
    def test_a_whole_one(self):
        state = pkc.parse_state(REPORT)
        self.assertEqual(state['text'], 'one+2')
        self.assertEqual(state['field'], (1990, 560))
        self.assertEqual(state['shows'][pkc.TOOLS], (0, 75, 200, 971))
        # a name with a space in it
        self.assertEqual(state['windows'][pkc.INSPECTOR], 6292305)
        self.assertNotIn(pkc.MENUBAR, state['shows'])
        self.assertFalse(state['full'])

    def test_a_stack_that_is_full_screen(self):
        self.assertTrue(pkc.parse_state(REPORT.replace('SHOWS', 'FULL\nSHOWS', 1))['full'])

    def test_an_empty_field(self):
        self.assertEqual(pkc.parse_state('TEXT \nFIELD 1,2\nEND\n')['text'], '')

    def test_one_that_is_being_written(self):
        self.assertIsNone(pkc.parse_state(''))
        self.assertIsNone(pkc.parse_state(REPORT[:60]))
        self.assertIsNone(pkc.parse_state(REPORT[:-5]))


class TheOrder(unittest.TestCase):
    def test_xprops_list(self):
        self.assertEqual(pkc.stacking('_NET_CLIENT_LIST_STACKING(WINDOW): window id # 0x600167, 0x6001c7'),
                         [0x600167, 0x6001c7])
        self.assertEqual(pkc.stacking('_NET_CLIENT_LIST_STACKING:  not found.'), [])

    def test_above(self):
        self.assertTrue(pkc.above([1, 2, 3], [3], 2))
        self.assertTrue(pkc.above([1, 2, 3], [2, 3], 1))
        self.assertFalse(pkc.above([1, 2, 3], [1, 3], 2))
        # a window that is not in the list is not above, nor is anything above one
        self.assertFalse(pkc.above([1, 2], [3], 1))
        self.assertFalse(pkc.above([1, 2], [2], 3))


class TheCheck(unittest.TestCase):
    def test_the_linux_build_runs_it(self):
        self.assertIn('tools/ci/palette_keyboard_check.py --install', read('.github', 'workflows', 'build-linux.yml'))

    def test_its_stack_reports_on_the_stacks_it_asks_for(self):
        script = read('tools', 'ci', 'palette-keyboard-check.livecodescript')
        stacks = re.search(r'^constant kStacks = "(.*)"$', script, re.M).group(1).split(',')
        for stack in (pkc.STACK_NAME, pkc.MENUBAR, pkc.TOOLS) + tuple(pkc.BUTTONS):
            self.assertIn(stack, stacks)
        self.assertIn('script "%s"' % pkc.STACK_NAME, script)

    def test_every_run_is_known(self):
        for name in pkc.EVERY_TIME:
            self.assertIn(name, pkc.RUNS)
        # one session of each kind: that says it is Xfce's, that does not, and Ubuntu's
        self.assertEqual(pkc.RUNS['xfce'][0], pkc.RUNS['xfwm4'][0])
        self.assertNotIn('xfce', ' '.join(pkc.RUNS['xfwm4'][1:]).lower())


class TheInspector(unittest.TestCase):
    def setUp(self):
        self.text = read('ide', 'Toolset', 'palettes', 'inspector', 'revinspector.livecodescript')

    def test_following_the_selection_says_so(self):
        changed = re.search(r'^on ideSelectedObjectChanged$.*?^end ideSelectedObjectChanged$', self.text, re.M | re.S)
        self.assertIn('ideInspectObjects tObjects, true', changed.group(0))

    def test_an_inspector_that_was_asked_for_is_raised(self):
        inspect = re.search(r'^on ideInspectObjects pObjects, pFollowing$.*?^end ideInspectObjects$',
                            self.text, re.M | re.S).group(0)
        raised = re.search(r'if (pFollowing is not true or .*?) then\n\s*palette stack tTargetInspector\n', inspect, re.S)
        self.assertIsNotNone(raised)
        self.assertIn('not oxtIDERaisedWindowTakesKeyboard()', raised.group(1))
        self.assertEqual(inspect.count('palette stack tTargetInspector'), 1)


if __name__ == '__main__':
    unittest.main()
