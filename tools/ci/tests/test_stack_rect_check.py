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

"""tools/ci/stack_rect_check.py: how it reads the script's lines and judges
them, that the script does what the check waits for, that both Linux
workflows run it with its window managers installed, and that the engine
keeps to what it asked a window manager for.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import stack_rect_check as src  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
WANTED = '220,140,700,520'


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8', errors='replace') as f:
        return f.read()


def good_lines():
    """What the script writes when every stack is where it should be."""
    lines = ['INFO platform=Linux version=9.7.1']
    for case, times in src.CASES.items():
        for _ in range(times):
            if case in src.OPEN_CASES:
                lines.append('OPEN %s %s %s' % (case, WANTED, WANTED))
            lines.append('RECT %s %s %s %s' % (case, WANTED, WANTED, WANTED))
    return lines + ['MAXIMIZED true', 'DONE']


def failed(lines):
    return [what for ok, what, _ in src.judge(lines) if not ok]


class Judging(unittest.TestCase):
    def test_all_well(self):
        self.assertEqual(failed(good_lines()), [])

    def test_a_stack_that_lost_its_size(self):
        lines = good_lines()
        at = max(i for i, line in enumerate(lines) if line.startswith('RECT made-went '))
        lines[at] = 'RECT made-went %s 220,140,476,396 220,140,476,396' % WANTED
        self.assertEqual(failed(lines), ['made-went: the stack and its window are where they should be'])

    def test_a_window_that_is_not_where_the_stack_says(self):
        lines = good_lines()
        at = lines.index('RECT settled %s %s %s' % (WANTED, WANTED, WANTED))
        lines[at] = 'RECT settled %s %s 220,103,700,483' % (WANTED, WANTED)
        self.assertEqual(failed(lines), ['settled: the stack and its window are where they should be'])

    def test_a_case_that_is_missing(self):
        lines = [line for line in good_lines() if not line.startswith('RECT larger ')]
        self.assertEqual(failed(lines), ['larger: the stack and its window are where they should be'])

    def test_open_stack_with_an_old_rect(self):
        lines = good_lines()
        at = lines.index('OPEN made-closed-went %s %s' % (WANTED, WANTED))
        lines[at] = 'OPEN made-closed-went %s 32,32,288,288' % WANTED
        self.assertEqual(failed(lines), ['made-closed-went: the stack has its rect in its openStack'])

    def test_no_open_stack(self):
        lines = [line for line in good_lines() if not line.startswith('OPEN ')]
        self.assertEqual(failed(lines), ['made-closed-went: the stack has its rect in its openStack'])

    def test_a_window_that_was_not_maximized(self):
        lines = [line.replace('MAXIMIZED true', 'MAXIMIZED false') for line in good_lines()]
        self.assertEqual(failed(lines), ['two clicks on the title bar maximize a window'])
        self.assertEqual([what for ok, what, _ in src.judge(lines, False) if not ok], [])

    def test_an_error_and_an_early_end(self):
        self.assertIn('the script ran to its end', failed(good_lines()[:-1]))
        self.assertIn('the script ran to its end', failed(good_lines() + ['ERROR 1,2,3']))
        self.assertEqual(len(failed([])), len(src.judge([])))

    def test_free_displays_are_different(self):
        self.assertEqual(len(set(src.free_displays(5))), 5)


class ScriptAgrees(unittest.TestCase):
    """The script does with its stacks what the check waits for, as often."""

    def test_cases(self):
        text = read('tools', 'ci', 'stack-rect-check.livecodescript')
        times = int(re.search(r'^constant kTimes = (\d+)$', text, re.M).group(1))
        done = dict.fromkeys(re.findall(r'^\s*makeAndOpen "([\w-]+)"$', text, re.M), times)
        changes = re.search(r'^\s*repeat for each item tCase in "([\w,-]+)"$', text, re.M).group(1).split(',')
        changes += re.findall(r'^\s*change "([\w-]+)", tName$', text, re.M)
        for case in changes:
            done[case] = done.get(case, 0) + 1
        for case in re.findall(r'^\s*get isThere\("([\w-]+)", tName, \w+\)$', text, re.M):
            done[case] = done.get(case, 0) + 1
        moves = re.search(r'^command moveOffTheScreen pName$.*?^\s*repeat (\d+) times$.*?"RECT off-the-screen"', text, re.M | re.S)
        self.assertRegex(text, r'(?m)^\s*moveOffTheScreen tName$')
        done['off-the-screen'] = int(moves.group(1))
        self.assertEqual(done, src.CASES)
        # each change is one that the script knows
        known = re.findall(r'^\s*case "([\w-]+)"$', text, re.M)
        self.assertEqual(sorted(set(changes) - set(known)), [])
        self.assertIn('constant kRect = "%s"' % WANTED, text)


class Workflows(unittest.TestCase):
    """The Linux builds, with GTK 2 and with GTK 3, run the check, and install
    each window manager it needs."""

    def check(self, name):
        text = read('.github', 'workflows', name)
        self.assertIn('tools/ci/stack_rect_check.py --engine', text)
        lists = [l for l in re.findall(r'pkgs=\((.*?)\)', text, re.S) if 'xdotool' in l.split()]
        self.assertTrue(lists, 'no list of packages with xdotool')
        for packages in lists:
            for command in src.WMS.values():
                if command:
                    self.assertIn(command[0], packages.split())
            self.assertIn('x11-utils', packages.split())

    def test_gtk2(self):
        self.check('build-linux.yml')

    def test_gtk3(self):
        self.check('linux-gtk3.yml')


class EngineFix(unittest.TestCase):
    """engine/src/lnx-window.cpp and lnx-events.cpp: a request is skipped only when
    the window has the rect and was asked for no other, a window that is shown
    again is asked for its rect, and a size that comes back is not taken over."""

    def test_no_request_is_skipped_for_what_the_window_only_seems_to_have(self):
        text = read('engine', 'src', 'lnx-window.cpp')
        start = text.index('void OXTLinuxWindowRequests::ask(')
        body = text[start:text.index('\n}\n', start)]
        self.assertIn('t_last = p_now < m_asked_until ? m_asked : p_has;', body)
        for part in ('!is_same_place(p_has, p_wanted) || !is_same_place(t_last, p_wanted)',
                     '!is_same_size(p_has, p_wanted) || !is_same_size(t_last, p_wanted)'):
            self.assertIn(part, body)

    def test_a_window_shown_again_is_asked_before_it_is_mapped(self):
        text = read('engine', 'src', 'lnx-window.cpp')
        start = text.index('void OXTLinuxStackWindow::DoOpen')
        body = text[start:text.index('\n}\n', start)]
        asked = body.index('if (t_requests.returns_to_screen())')
        self.assertLess(asked, body.index('SetRect(m_stack.view_getrect());'))
        self.assertLess(asked, body.index('gdk_window_show(m_handle);'))

    def test_configure_asks_again_before_the_stack_takes_the_size(self):
        text = read('engine', 'src', 'lnx-events.cpp')
        start = text.index('void OXTScreenDC::HandleConfigure')
        body = text[start:text.index('\n}\n', start)]
        self.assertLess(body.index('OXTLinuxWindowConfigured('), body.index('wreshape'))


if __name__ == '__main__':
    unittest.main()
