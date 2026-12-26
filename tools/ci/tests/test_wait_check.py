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
The check itself opens a socket, and presses the mouse and Control-period, in a
built engine in build-linux.yml.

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
        '1020 PRESSED', '1021 AFTER', '3522 RELEASED', '5000 WAITED',
        '0 BEGIN wait', '620 STOPPED wait', '0 BEGIN loop', '610 STOPPED loop',
        '0 BEGIN shell', '630 STOPPED shell', '0 BEGIN read', '640 ENDED read interrupted',
        '0 BEGIN protected', '5000 ENDED protected true', '5003 KEY .']
CLICKS = GOOD[:8]
KEYS = GOOD[8:]
KEYS_WHAT = ['Control-period stops a wait', 'and a script that waits for a short time again and again',
             'and one that waits for a shell command',
             'it ends a read from a socket, which says so in the result',
             'one that must not be stopped goes on, and finds it in the interrupt',
             'and the stack gets the key when it has ended']


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def failed(lines):
    return [what for ok, what, _ in wc.verdicts(lines) if not ok]


class Verdicts(unittest.TestCase):
    def test_all_at_once(self):
        self.assertEqual(failed(GOOD), [])
        self.assertEqual(len(wc.verdicts(GOOD)), 12)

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
        self.assertEqual(failed(GOOD[:4] + GOOD[7:]), ['a click comes'])

    def test_a_mouse_let_go_too_soon_shows_nothing(self):
        self.assertEqual(failed(GOOD[:6] + ['1100 RELEASED'] + GOOD[7:]), ['while the mouse is still down'])

    def test_a_wait_that_ends_early_or_late(self):
        self.assertEqual(failed(CLICKS[:-1] + ['4000 WAITED'] + KEYS), ['the second wait is as long as it was'])
        self.assertEqual(failed(GOOD[:2] + ['9000 WAITED'] + GOOD[3:]), ['the first wait is as long as it was'])

    def test_scripts_that_go_on(self):
        # as all did up to 0.2.9: each to the end of its wait, and nothing tells
        # the last that the key was pressed
        lines = CLICKS + ['0 BEGIN wait', '5000 ENDED wait false', '5002 KEY .', '0 BEGIN loop',
                          '5030 ENDED loop false', '5032 KEY .', '0 BEGIN shell', '5010 ENDED shell false',
                          '5012 KEY .', '0 BEGIN read', '10010 ENDED read timeout', '10012 KEY .',
                          '0 BEGIN protected', '5000 ENDED protected false', '5002 KEY .']
        results = [r for r in wc.verdicts(lines) if not r[0]]
        self.assertEqual([what for _, what, _ in results], KEYS_WHAT[:5])
        self.assertEqual([detail for _, _, detail in results],
                         ['it went on'] * 3 + ['ENDED read timeout after 10010 milliseconds',
                                               'ENDED protected false after 5000 milliseconds'])

    def test_a_script_that_is_stopped_too_late(self):
        self.assertEqual(failed(CLICKS + ['5001 STOPPED wait'] + KEYS[2:]), KEYS_WHAT[:1])

    def test_a_script_that_must_not_be_stopped(self):
        self.assertEqual(failed(GOOD[:-2] + ['600 STOPPED protected']), KEYS_WHAT[4:])
        self.assertEqual(failed(GOOD[:-2] + ['600 ENDED protected true', '603 KEY .']), KEYS_WHAT[4:5])

    def test_a_key_that_gets_lost(self):
        # an app can have Control-period for something of its own
        self.assertEqual(failed(GOOD[:-1]), KEYS_WHAT[5:])

    def test_nothing_at_all(self):
        self.assertEqual(len(failed([])), 11)


class Files(unittest.TestCase):
    def test_the_script_and_the_check_agree(self):
        script = read(wc.SCRIPT)
        self.assertEqual(int(re.search(r'constant kWait = (\d+)', script).group(1)), wc.WAIT)
        for line in GOOD:
            self.assertIn('logLine "%s"' % line.split()[1], script)
        self.assertLess(wc.SOON, wc.HOLD)
        # the mouse is let go before the wait is over
        self.assertLess(wc.HOLD + wc.SOON, wc.WAIT)
        kinds = re.search(r'constant kKinds = "([a-z,]+)"', script).group(1).split(',')
        self.assertEqual(kinds, [kind for kind, _ in wc.KINDS] + ['read', 'protected'])

    def test_runs_in_the_linux_build(self):
        self.assertIn('python3 tools/ci/wait_check.py --engine', read(os.path.join(WORKFLOWS, 'build-linux.yml')))


if __name__ == '__main__':
    unittest.main()
