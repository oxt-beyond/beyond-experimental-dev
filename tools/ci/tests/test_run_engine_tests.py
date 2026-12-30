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

"""tools/ci/run_engine_tests.py: the suites whose runner runs all tests itself
("compiler", "parser" and "ide"). A runner that stops before its last test is a
failure, though every test that it ran passed: a parser test whose first line
began with "%{" stopped the runner, and the 17 tests from there on were neither
run nor missed. And the screens of --xvfb, which end with their test.

  python3 -m unittest discover -s tools/ci/tests
"""

import argparse
import os
import signal
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import run_engine_tests  # noqa: E402

LINE = '=' * 64 + '\n'
PASSED = 'PASS: lcs/parser/a: First [1/1]\n'
FAILED = 'FAIL: lcs/parser/a: Second [0/1]\n   not ok 1 - it is\n'


def run(suite, status, out, err='', only=None):
    """[(test, how it ended)] of a suite whose runner says this"""
    args = argparse.Namespace(timeout=1, filter=only)
    tools = {'engine': 'engine', 'development': sys.executable, 'lc-compile': 'lc-compile'}
    with mock.patch.object(run_engine_tests, 'run_process', return_value=(status, out, err)), \
            mock.patch.object(run_engine_tests, 'log'):
        results = run_engine_tests.run_runner_suite(suite, tools, REPO, args)
    return [(r.name, r.outcome) for r in results], results


class RunnerSuite(unittest.TestCase):
    FIRST, SECOND = ('lcs/parser/a: First', 'pass'), ('lcs/parser/a: Second', 'fail')
    STOPPED = ('(the test runner)', 'fail')

    def test_all_tests_ran(self):
        for suite in ('parser', 'compiler', 'ide'):
            with self.subTest(suite=suite):
                self.assertEqual(run(suite, 0, PASSED + LINE + 'All 1 tests passed\n' + LINE)[0], [self.FIRST])
                self.assertEqual(run(suite, 1, PASSED + FAILED + LINE + '1 OF 2 TESTS FAILED\n' + LINE)[0],
                                 [self.FIRST, self.SECOND])
        self.assertEqual(run('parser', 0, PASSED + LINE + 'All 1 tests behaved as expected\n' + LINE)[0],
                         [self.FIRST])

    def test_a_filter_leaves_out_failures_too(self):
        out = PASSED + FAILED + LINE + '1 OF 2 TESTS FAILED\n' + LINE
        self.assertEqual(run('parser', 1, out, only='First')[0], [self.FIRST])

    def test_a_test_that_the_runner_cannot_read_stops_it(self):
        error = "'lcs/parser/b.parsertest', line 36: unknown directive '%{HERE}private'\n"
        for suite in ('parser', 'compiler'):
            with self.subTest(suite=suite):
                names, results = run(suite, 1, PASSED, error)
                self.assertEqual(names, [self.FIRST, self.STOPPED])
                self.assertIn("line 36: unknown directive '%{HERE}private'", '\n'.join(results[-1].details))
                # (a known failure before it hides nothing)
                self.assertEqual(run(suite, 1, PASSED + FAILED, error)[0], [self.FIRST, self.SECOND, self.STOPPED])

    def test_the_runner_ends_in_another_way(self):
        done = PASSED + LINE + 'All 1 tests passed\n' + LINE
        self.assertEqual(run('ide', 0, PASSED)[0], [self.FIRST, self.STOPPED])
        self.assertEqual(run('parser', None, PASSED)[0], [self.FIRST, self.STOPPED])
        self.assertEqual(run('parser', -11, done)[0], [self.FIRST, self.STOPPED])
        self.assertEqual(run('parser', 0, '')[0], [self.STOPPED])


@unittest.skipIf(os.name == 'nt', 'a program there does not end by a signal')
class WhatTheXLibraryEnded(unittest.TestCase):
    """libX11 before 1.7 ends a program for a fault of its own: such a run is
    made again, but not for ever, and no other crash is"""

    WORDS = '[xcb] Unknown sequence number while processing queue\n[xcb] Aborting, sorry about that.\n'
    ENDED = (-signal.SIGABRT, 'ok - first\n', WORDS)
    PASSED = (0, 'ok - first\nok - second\n', '')

    def result(self, *runs):
        """(how the test ended, whether it is said to be flaky, the runs made)"""
        args = argparse.Namespace(timeout=1, retries=0)
        with mock.patch.object(run_engine_tests, 'run_process', side_effect=runs) as run_process, \
                mock.patch.object(run_engine_tests, 'crash_trace', return_value=[]):
            result = run_engine_tests.run_test('lcs', 'a: TestA', ['engine'], '.', {}, args, {}, 'linux', [], [])
        return result.outcome, getattr(result, 'flaky', False), run_process.call_count

    def test_it_runs_again(self):
        self.assertEqual(self.result(self.PASSED), ('pass', False, 1))
        self.assertEqual(self.result(self.ENDED, self.PASSED), ('pass', False, 2))
        self.assertEqual(self.result(self.ENDED, self.ENDED, self.PASSED), ('pass', False, 3))

    def test_not_for_ever(self):
        most = run_engine_tests.MOST_RUNS_FOR_THE_X_LIBRARY
        self.assertEqual(self.result(*[self.ENDED] * (most - 1), self.PASSED), ('pass', False, most))
        self.assertEqual(self.result(*[self.ENDED] * most), ('fail', False, most))

    def test_what_the_engine_does_wrong_stays(self):
        self.assertEqual(self.result((0, 'not ok - first\n', '')), ('fail', False, 1))
        self.assertEqual(self.result((-signal.SIGABRT, 'ok - first\n', 'Assertion failed\n')), ('fail', False, 1))
        self.assertEqual(self.result(self.ENDED, (0, 'not ok - first\n', '')), ('fail', False, 2))
        # (a test that only prints these words)
        self.assertEqual(self.result((0, 'not ok - first\n', self.WORDS)), ('fail', False, 1))


@unittest.skipUnless(os.name == 'posix', 'a screen of its own is for Linux')
class Screens(unittest.TestCase):
    """Screen, with a stand-in for Xvfb"""
    STAND_IN = """#!%s
import os, signal, sys, time
if %r:
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
os.write(int(sys.argv[sys.argv.index('-displayfd') + 1]), b'77\\n')
time.sleep(60)
"""

    def ends_with(self, deaf):
        """How the X server of a screen ended: its status"""
        with tempfile.TemporaryDirectory() as folder:
            xvfb = os.path.join(folder, 'Xvfb')
            with open(xvfb, 'w', encoding='utf-8') as f:
                f.write(self.STAND_IN % (sys.executable, deaf))
            os.chmod(xvfb, 0o755)
            screen = run_engine_tests.Screen()
            with mock.patch.dict(os.environ, PATH=folder + os.pathsep + os.environ['PATH']):
                with screen as display:
                    self.assertEqual(display, ':77')
                    self.assertIsNone(screen.server.poll())
            return screen.server.returncode

    def test_a_screen_ends_with_its_test(self):
        self.assertEqual(self.ends_with(deaf=False), -signal.SIGTERM)

    def test_a_screen_that_does_not_end_when_asked_is_killed(self):
        with mock.patch.object(run_engine_tests, 'END_TIME', 0.5):
            self.assertEqual(self.ends_with(deaf=True), -signal.SIGKILL)


if __name__ == '__main__':
    unittest.main()
