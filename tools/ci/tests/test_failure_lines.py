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

"""What tools/ci/run_engine_tests.py says of a failed test in a build's log:
the assertion, and what it expected and got.

  python3 -m unittest tools/ci/tests/test_failure_lines.py
"""

import argparse
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import run_engine_tests  # noqa: E402

FAILED = '''ok - script compiles
ok - there is no socket
not ok - the result
# expected: "can't resolve hostname"
#      got: ""
ok - later
# of the one before
not ok - without a reason
not ok - the result
# expected: "a"
#      got: "b"
# a third line
'''


def explained(text):
    return run_engine_tests.explain_failures(text, run_engine_tests.analyse_tap(text)[1])


class FailureLines(unittest.TestCase):
    def test_a_failure_has_what_was_expected_and_what_came(self):
        self.assertEqual(explained(FAILED), [
            'not ok - the result # expected: "can\'t resolve hostname" # got: ""',
            'not ok - without a reason',
            'not ok - the result # expected: "a" # got: "b" # a third line'])

    def test_a_long_list_is_cut(self):
        """A test of a table of cases has a line for each that differs."""
        line = explained('not ok - x\n' + ''.join('# case %d\n' % n for n in range(1, 500)))[0]
        self.assertTrue(line.startswith('not ok - x # case 1 # case 2 # case 3 '))
        self.assertEqual(line.count('#'), run_engine_tests.DIAGNOSTICS)

    def test_a_long_text_is_cut(self):
        line = explained('not ok - x\n# expected: "%s"\n#      got: ""\n' % ('a' * 5000))[0]
        self.assertTrue(line.startswith('not ok - x # expected: "aaa'))
        self.assertTrue(line.endswith('aaa... # got: ""'))
        self.assertLess(len(line), 300)

    def test_known_failures_and_passes_say_nothing(self):
        self.assertEqual(explained('not ok - x # TODO later\n# expected: "a"\nok - y\n# z\n'), [])

    def test_a_test_that_runs_is_explained(self):
        """From the process to the line in the log, also when it failed the
        first time only."""
        with tempfile.TemporaryDirectory() as d:
            script = os.path.join(d, 'engine.py')
            with open(script, 'w', encoding='utf-8') as f:
                f.write('import os, sys\n'
                        'if sys.argv[1] == "once" and os.path.exists("ran"):\n'
                        '    print("ok - a")\n'
                        'else:\n'
                        '    open("ran", "w").close()\n'
                        '    print("not ok - a\\n# expected: \\"1\\"\\n#      got: \\"2\\"")\n')
            args = argparse.Namespace(timeout=60, retries=1)
            for how, flaky in (('once', True), ('always', False)):
                out = []
                result = run_engine_tests.run_test('lcs', 'x: ' + how, [sys.executable, script, how], d,
                                                   dict(os.environ), args, {}, 'linux', [], out)
                self.assertEqual(getattr(result, 'flaky', False), flaky)
                self.assertEqual(result.failures, ['not ok - a # expected: "1" # got: "2"'])


if __name__ == '__main__':
    unittest.main()
