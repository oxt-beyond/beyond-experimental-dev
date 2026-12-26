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

"""The legacy engine tests of engine/exec-tests run in CI as the "exec"
suite of tools/ci/run_engine_tests.py, made into LiveCode Script tests by
tools/ci/exec_tests.py. Until then nothing ran them.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import exec_tests  # noqa: E402
import run_engine_tests  # noqa: E402

BASELINE = os.path.join(CI, 'exec-tests-baseline.txt')

SAMPLE = '''setup " <a> is among the tokens of <b> "

local tVar
put "a" into tVar
test "func" is among the tokens of "x func(y)"
test-error 1 + "x"
test-no-error 1 + 2

teardown
-- a comment between blocks

setup
test the seconds is an integer
teardown
'''


def read(path):
    with open(path, encoding='utf-8-sig') as f:
        return f.read()


class Convert(unittest.TestCase):
    def setUp(self):
        self.script = exec_tests.convert(SAMPLE, 'strings', 'EvalSample')

    def test_one_handler_for_each_block(self):
        self.assertTrue(self.script.startswith('script "exec_strings_EvalSample"\n'))
        self.assertEqual(re.findall(r'(?m)^on (TestBlock\d+)$', self.script), ['TestBlock1', 'TestBlock2'])
        self.assertIn('end TestBlock1\n', self.script)
        self.assertIn('on TestSetup\n', self.script)
        self.assertIn('on TestTeardown\n', self.script)

    def test_each_block_runs_with_the_test_stack_as_default(self):
        # the runner sets the default stack after TestSetup, so the block does
        for block in re.findall(r'(?ms)^on TestBlock\d+$.*?^end TestBlock\d+$', self.script):
            self.assertIn('   set the defaultStack to "Test"', block)

    def test_a_test_line_is_an_assertion_named_by_its_line(self):
        self.assertIn('   TestAssert "line 5: " & quote & "func" & quote & " is among the tokens of " & quote & '
                      '"x func(y)" & quote & "", ("func" is among the tokens of "x func(y)")', self.script)

    def test_test_error_checks_the_error_it_caught(self):
        # the framework checked "__error__", a variable it never set, so
        # every test-error line failed
        block = self.script[self.script.index('put (1 + "x") into ___temp___') - 60:]
        self.assertIn('catch ___error___', block)
        self.assertIn('TestAssert "line 6: 1 + " & quote & "x" & quote & " throws", ___error___ is not empty', block)
        self.assertIn('TestAssert "line 7: 1 + 2 does not throw", ___error___ is empty', self.script)
        self.assertNotIn('__error__ is', self.script.replace('___error___', ''))

    def test_script_lines_are_kept_and_a_description_is_a_diagnostic(self):
        self.assertIn('\nput "a" into tVar\n', self.script)
        self.assertIn('TestDiagnostic "strings/EvalSample: <a> is among the tokens of <b>"', self.script)
        self.assertIn('TestDiagnostic "strings/EvalSample: functionality"', self.script)
        self.assertIn('-- a comment between blocks', self.script)

    def test_a_broken_file_is_refused(self):
        for text in ('test 1 is 1\n', 'setup\nsetup\n', 'setup\ntest 1 is 1\n', 'teardown\n'):
            with self.assertRaises(exec_tests.ConvertError, msg=text):
                exec_tests.convert(text, 'm', 'n')

    def test_an_empty_file_has_no_tests(self):
        self.assertIsNone(exec_tests.convert('', 'm', 'n'))

    def test_the_network_tests_skip_without_the_internet(self):
        self.assertIn('TestSkipIfNot "internet"', exec_tests.convert(SAMPLE, 'network', 'EvalHostName'))
        self.assertNotIn('TestSkipIfNot "internet"', self.script)

    def test_a_skipped_file_says_why(self):
        script = exec_tests.convert(SAMPLE, 'engine', 'ExecWaitUntil')
        self.assertIn('   TestSkip "block 1", "waits until the millisecs', script)
        self.assertIn('   exit TestBlock1\n', script)


class EveryFile(unittest.TestCase):
    def test_every_test_file_converts(self):
        with tempfile.TemporaryDirectory() as tmp:
            written, errors, empty = exec_tests.write_all(out_dir=tmp)
            tests = run_engine_tests.lcs_tests(tmp, None, 'exec', tmp)
        self.assertEqual(errors, [])
        self.assertGreaterEqual(written, 320)
        self.assertEqual(empty, ['multimedia/EvalRecordCompressionTypes.test'])
        self.assertGreaterEqual(len(tests), 380)
        self.assertIn('math/EvalAbsAsReal: TestBlock1', [t[2] for t in tests])

    def test_the_suite_is_known_but_not_a_default(self):
        self.assertIn('exec', run_engine_tests.SUITES)
        self.assertNotIn('exec', run_engine_tests.DEFAULT_SUITES)

    def test_the_suite_makes_its_tests_in_the_checkout(self):
        tests = run_engine_tests.exec_suite_tests(REPO, r'^exec: math/EvalAbsAsReal: ')
        self.assertEqual([t[2] for t in tests][:1], ['math/EvalAbsAsReal: TestBlock1'])
        self.assertTrue(tests[0][0].startswith(os.path.join(REPO, '_tests', '_exec')))


class Baseline(unittest.TestCase):
    def test_every_entry_is_a_block_that_exists(self):
        with tempfile.TemporaryDirectory() as tmp:
            exec_tests.write_all(out_dir=tmp)
            names = set('exec: ' + t[2] for t in run_engine_tests.lcs_tests(tmp, None, 'exec', tmp))
        known = run_engine_tests.read_baseline(BASELINE)
        self.assertTrue(known)
        for name in known:
            self.assertIn(name, names)

    def test_every_group_says_why(self):
        groups = read(BASELINE).split('\n\n')[1:]
        for group in groups:
            lines = group.strip().splitlines()
            self.assertTrue(lines[0].startswith('#'), group[:80])
            self.assertTrue(any(x.startswith(('exec: ', '? exec: ')) for x in lines), group[:80])


class Workflow(unittest.TestCase):
    def test_build_linux_runs_them_on_x86_64(self):
        text = read(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'))
        start = text.index('- name: Legacy engine tests\n')
        step = text[start:text.index('\n\n', start)]
        self.assertIn("if: matrix.arch == 'x86_64'", step)
        self.assertIn('--suite exec', step)
        self.assertIn('--baseline tools/ci/exec-tests-baseline.txt', step)

    def test_the_desktop_ones_are_intrusive(self):
        for ident in ('exec: files/ExecLaunchApplication: TestBlock1', 'exec: files/EvalSetRegistry: TestBlock1',
                      'exec: pasteboard/ExecCopy: TestBlock1'):
            self.assertTrue(any(re.search(x, ident) for x in run_engine_tests.INTRUSIVE), ident)
        self.assertFalse(any(re.search(x, 'exec: math/EvalAbsAsReal: TestBlock1') for x in run_engine_tests.INTRUSIVE))


if __name__ == '__main__':
    unittest.main()


class Serial(unittest.TestCase):
    """The legacy file tests make, rename and delete the same test.tmp and
    folders in the one working folder the tests share: with --jobs they run
    one after the other, never beside each other."""

    def test_the_file_tests_run_one_after_the_other(self):
        source = os.path.join(REPO, 'engine', 'exec-tests', 'files')
        names = ['files/' + n[:-len('.test')] for n in os.listdir(source) if n.endswith('.test')]
        self.assertIn('files/ExecOpenFile', names)
        for name in names:
            self.assertTrue(name.startswith(run_engine_tests.SERIAL_FILES), name)

    def test_the_other_legacy_tests_still_run_beside_each_other(self):
        self.assertFalse('math/EvalAbs'.startswith(run_engine_tests.SERIAL_FILES))
