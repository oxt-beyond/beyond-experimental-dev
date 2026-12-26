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
run nor missed.

  python3 -m unittest discover -s tools/ci/tests
"""

import argparse
import os
import sys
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


if __name__ == '__main__':
    unittest.main()
