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

"""tools/ci/wait_check.py's verdicts, with made-up lines, without an engine.
The check itself opens a socket and presses the mouse in a built engine in
build-linux.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import wait_check as wc  # noqa: E402

WORKFLOWS = os.path.join(REPO, '.github', 'workflows')

GOOD = ['3 OPENED', '4 ANSWERED fine', '5001 WAITED', '0 READY',
        '1020 PRESSED', '1021 AFTER', '3522 RELEASED', '5000 WAITED']


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def failed(lines):
    return [what for ok, what, _ in wc.verdicts(lines) if not ok]


class Verdicts(unittest.TestCase):
    def test_all_at_once(self):
        self.assertEqual(failed(GOOD), [])
        self.assertEqual(len(wc.verdicts(GOOD)), 6)

    def test_messages_that_do_not_come(self):
        # as a socket's up to 0.2.9
        self.assertEqual(failed(GOOD[2:]), ['a socket says at once that it is open', 'and that it was answered'])

    def test_a_message_that_comes_when_the_mouse_is_let_go(self):
        # as a click's up to 0.2.9
        lines = GOOD[:5] + ['3521 AFTER'] + GOOD[6:]
        results = [r for r in wc.verdicts(lines) if not r[0]]
        self.assertEqual([(what, detail) for _, what, detail in results],
                         [('a message that a click sends comes at once', 'it came after 2501 milliseconds')])

    def test_a_click_that_does_not_come(self):
        self.assertEqual(failed(GOOD[:4] + GOOD[-1:]), ['a click comes'])

    def test_a_mouse_let_go_too_soon_shows_nothing(self):
        self.assertEqual(failed(GOOD[:6] + ['1100 RELEASED'] + GOOD[-1:]), ['while the mouse is still down'])

    def test_a_wait_that_ends_early_or_late(self):
        self.assertEqual(failed(GOOD[:-1] + ['4000 WAITED']), ['the second wait is as long as it was'])
        self.assertEqual(failed(GOOD[:2] + ['9000 WAITED'] + GOOD[3:]), ['the first wait is as long as it was'])

    def test_nothing_at_all(self):
        self.assertEqual(len(failed([])), 5)


class Files(unittest.TestCase):
    def test_the_script_and_the_check_agree(self):
        script = read(wc.SCRIPT)
        self.assertEqual(int(re.search(r'constant kWait = (\d+)', script).group(1)), wc.WAIT)
        for line in GOOD:
            self.assertIn('logLine "%s"' % line.split()[1], script)
        self.assertLess(wc.SOON, wc.HOLD)
        # the mouse is let go before the wait is over
        self.assertLess(wc.HOLD + wc.SOON, wc.WAIT)

    def test_runs_in_the_linux_build(self):
        self.assertIn('python3 tools/ci/wait_check.py --engine', read(os.path.join(WORKFLOWS, 'build-linux.yml')))


if __name__ == '__main__':
    unittest.main()
