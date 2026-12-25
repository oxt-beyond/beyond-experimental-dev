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

"""tools/ci/remote_check.py counts tries against limits that the server
keeps in windows of the clock. A run of tries that crosses the end of a
window is counted in two halves and never reaches its limit, so the
check waits for the next window when too little of this one is left.
On 2026-12-24 it did not wait long enough on a slow Mac runner: the
tries were counted in windows of ten minutes and only the five-minute
ends were kept clear of, with 30 seconds of room. On 2026-12-25 another
check did not wait at all: the first of five uploads was counted before
16:20:00 and the other four after it, so three of those were taken.

  python3 -m unittest discover -s tools/ci/tests
"""

import inspect
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'remote'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
import remote_check  # noqa: E402


class WindowWait(unittest.TestCase):

    def test_no_wait_with_room_left(self):
        self.assertEqual(remote_check.window_wait(1200, 600, 150), 0)
        self.assertEqual(remote_check.window_wait(1200 + 450, 600, 150), 0)

    def test_waits_into_the_next_window_without_room(self):
        self.assertEqual(remote_check.window_wait(1200 + 451, 600, 150), 150)
        self.assertEqual(remote_check.window_wait(1200 + 599.5, 600, 150), 1.5)

    def test_the_wait_ends_inside_the_next_window(self):
        for now in (451, 500, 599, 599.99):
            wait = remote_check.window_wait(now, 600, 150)
            self.assertEqual((now + wait) // 600, 1, now)
            self.assertEqual(remote_check.window_wait(now + wait, 600, 150), 0, now)

    def test_the_run_of_2026_12_24_would_have_waited(self):
        # the sign-ins began 37 seconds before a ten-minute end; the
        # old guard kept clear of the last 30 seconds only
        self.assertGreater(remote_check.window_wait(600 - 37, 600, 150), 0)


class TheChecksUseIt(unittest.TestCase):

    def test_the_limits_check_writes_no_guard_out_by_hand(self):
        source = inspect.getsource(remote_check.check_limits)
        self.assertEqual(re.findall(r'if time\.time\(\) % \d+ > \d+', source), [])

    def test_the_tries_page_is_guarded_by_its_own_window(self):
        # tries.lc counts in windows of 600 seconds: its tries must be
        # kept clear of that end, with room for a slow runner
        source = inspect.getsource(remote_check.check_limits)
        before = source[:source.index("'tries.lc'")]
        guard = re.findall(r'clear_of_window_end\((\d+), (\d+)\)', before)
        self.assertEqual(len(guard), 1, guard)
        self.assertEqual(guard[0][0], '600')
        self.assertGreaterEqual(int(guard[0][1]), 120)
        self.assertIn('remoteLimit "signIn", 5, 600', source)

    # every run of calls whose last ones a check expects to be refused:
    # words of its first line, the seconds of the window it is counted
    # in, and the least room for it (over twice what it took on the
    # slowest runner)
    RUNS = (
        (remote_check.check_accounts, "enumerate(('tess', ' TESS '))", 600, 120),
        (remote_check.check_accounts, "'wrong-%d' % n, address='198.51.100.%d' % (30 + n))", 900, 60),
        (remote_check.check_repeat, "calls(*[('limited',)] * 5", 600, 30),
        (remote_check.check_hooks, "deliver('/limit.lc', order", 600, 30),
        (remote_check.check_tools, "call('signIn', 'edsger', 'longest path'", 600, 60),
        (remote_check.check_links, "{'page': 'limited.lc'}", 600, 30),
        (remote_check.check_uploads, "path='/limited.lc'", 600, 30),
        (remote_check.check_shop, "'shop-check-limit-%04d'", 600, 30),
        (remote_check.check_admin, "address='198.51.100.40'", 300, 40),
        (remote_check.check_keyproxy, "for _ in range(31)", 3600, 30),
        (remote_check.check_twostep, "eli = sign_in(", 600, 40),
        (remote_check.check_twostep, "fay = sign_in(", 600, 40),
        (remote_check.check_mail, "[engine, 'mail.lc']", 3600, 60),
    )

    def test_a_run_up_to_a_limit_starts_just_after_its_own_guard(self):
        for check, first, window, room in self.RUNS:
            with self.subTest(check=check.__name__, first=first):
                source = inspect.getsource(check)
                self.assertEqual(source.count(first), 1)
                before = source[:source.index(first)]
                guards = list(re.finditer(r'clear_of_window_end\((\d+), (\d+)\)', before))
                self.assertTrue(guards, 'no guard before it')
                self.assertEqual(int(guards[-1].group(1)), window)
                self.assertGreaterEqual(int(guards[-1].group(2)), room)
                # (the room of a guard at the top of a check is used up by
                # what comes between)
                self.assertLessEqual(before[guards[-1].end():].count('\n'), 6)

    def test_a_check_that_sets_a_limit_has_a_guard_for_its_window(self):
        # (none of what this one sends comes near its limit)
        never_reached = ('check_memcheck',)
        found = set()
        for name, check in inspect.getmembers(remote_check, inspect.isfunction):
            source = inspect.getsource(check)
            for window in re.findall(r'"(?:rateLimit|userRateLimit|signInTries)", "[1-9]\d*/(\d+)"', source):
                # (a check waits for a window of some seconds to begin)
                if int(window) >= 60 and name not in never_reached:
                    found.add(name)
                    self.assertIn('clear_of_window_end(%s, ' % window, source, name)
        self.assertLessEqual({'check_limits', 'check_uploads', 'check_links', 'check_hooks', 'check_twostep'}, found)


if __name__ == '__main__':
    unittest.main()
