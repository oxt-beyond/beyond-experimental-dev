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

"""Which suspends the browser window manager check (tools/ci/browser_wm_check.py)
takes for a fault: every one but those that come as a stack closes, which the
window manager makes (see its step 2). And that it looks at both browsers, the
widget and revBrowser, with a script that makes the one it is told to.

    python3 -m unittest test_browser_wm_check     (in tools/ci/tests)
"""

import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
sys.path.insert(0, CI)
import browser_wm_check as check  # noqa: E402

RUN = ['READY 1', 'PAGE WMCheckA xyz', 'FIELD 1 abcdef', 'CLOSE WMCheckA', 'CLOSED WMCheckA', 'READY 2', 'READY 3',
       'FIELD 3 ghi', 'READY 4', 'DONE']
PAIR = ['EVENT suspend: WMCheckA ', 'EVENT resume: WMCheckA ']


def with_pair_after(line):
    i = RUN.index(line) + 1
    return RUN[:i] + PAIR + RUN[i:]


class TheSuspends(unittest.TestCase):

    def test_a_run_without_one(self):
        self.assertEqual(check.suspends(RUN), [])

    def test_one_that_comes_as_the_stack_closes_does_not_count(self):
        self.assertEqual(check.suspends(with_pair_after('CLOSE WMCheckA')), [])

    def test_every_other_one_counts(self):
        for line in RUN:
            if line not in ('CLOSE WMCheckA', 'DONE'):
                with self.subTest(after=line):
                    lines = with_pair_after(line)
                    self.assertEqual(check.suspends(lines), [RUN.index(line) + 1])
                    self.assertIn('>> EVENT suspend', check.around(lines, RUN.index(line) + 1))

    def test_the_script_marks_each_close(self):
        with open(check.SCRIPT, encoding='utf-8') as f:
            lines = [v.strip() for v in f]
        closes = [i for i, v in enumerate(lines) if v.startswith('close stack ')]
        self.assertTrue(closes)
        for i in closes:
            name = lines[i].split('"')[1]
            self.assertEqual(lines[i - 1], 'logLine "CLOSE %s"' % name)
            self.assertEqual(lines[i + 1:i + 3], ['wait 1 second with messages', 'logLine "CLOSED %s"' % name])


class TheBrowsers(unittest.TestCase):

    def test_revbrowser_runs_at_a_scale_of_1_only(self):
        self.assertEqual(check.runs_of('widget,revbrowser', 'xfwm4,openbox, mutter,mutter@2'),
                         [('widget', 'xfwm4'), ('widget', 'openbox'), ('widget', 'mutter'), ('widget', 'mutter@2'),
                          ('revbrowser', 'xfwm4'), ('revbrowser', 'openbox'), ('revbrowser', 'mutter')])
        self.assertEqual(check.runs_of('revbrowser', 'mutter'), [('revbrowser', 'mutter')])

    def test_both_run_unless_one_is_named(self):
        with open(check.__file__, encoding='utf-8') as f:
            text = f.read()
        self.assertIn("ap.add_argument('--browser', default='widget,revbrowser',", text)
        root = os.path.dirname(os.path.dirname(CI))
        for name in ('build-linux.yml', 'linux-gtk3.yml'):
            with open(os.path.join(root, '.github', 'workflows', name), encoding='utf-8') as f:
                step = f.read().split('python3 tools/ci/browser_wm_check.py ')[1].split('\n\n')[0]
            self.assertNotIn('--browser', step)

    def test_the_script_makes_the_one_it_is_told_to(self):
        with open(check.SCRIPT, encoding='utf-8') as f:
            text = f.read()
        self.assertIn('$OXT_WM_BROWSER', text)
        self.assertIn('$OXT_WM_REVBROWSER', text)
        self.assertIn('revBrowserOpenCef(', text)
        self.assertIn('create widget ', text)


class WhereASuspendCame(unittest.TestCase):
    """A suspend is shown with where in the run it came (the step before it
    and the line after it), so that a failure says when the application lost
    the keyboard."""

    def test_the_step_before_and_the_line_after(self):
        lines = ['INFO platform=Linux', 'READY 1', 'FIELD 1 abcdef', 'RECT WMCheckA 1,2,3,4',
                 'EVENT suspend: WMCheckA', 'EVENT resume: WMCheckA', 'READY 2', 'DONE']
        self.assertEqual(check.around(lines, 4),
                         'FIELD 1 abcdef / >> EVENT suspend: WMCheckA / EVENT resume: WMCheckA')

    def test_one_at_the_start_or_the_end(self):
        lines = ['INFO platform=Linux', 'EVENT suspend: WMKeeper']
        self.assertEqual(check.around(lines, 1),
                         'INFO platform=Linux / >> EVENT suspend: WMKeeper')
        self.assertEqual(check.around(['EVENT suspend: WMCheckB'], 0), '>> EVENT suspend: WMCheckB')


if __name__ == '__main__':
    unittest.main()
