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
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import exec_tests  # noqa: E402
import run_engine_tests  # noqa: E402

BASELINE = os.path.join(CI, 'exec-tests-baseline.txt')
# (the runner's names for the failures of one platform, and of one processor)
FOR_LINUX, FOR_WINDOWS, FOR_WINDOWS_64 = (
    run_engine_tests.family_baseline(BASELINE, which) for which in ('linux', 'windows', 'windows-x86_64'))
BASELINES = (BASELINE, FOR_LINUX, FOR_WINDOWS, FOR_WINDOWS_64)
ON_THE_DESKTOP = run_engine_tests.INTRUSIVE + run_engine_tests.CLIPBOARD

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
        self.assertIn('   put ("func" is among the tokens of "x func(y)") into ___temp___\n'
                      '   put the result into ___result___\n'
                      '   TestAssert "line 5: " & quote & "func" & quote & " is among the tokens of " & quote & '
                      '"x func(y)" & quote & "", ___temp___\n'
                      '   keepResult ___result___\n', self.script)

    def test_test_error_checks_the_error_it_caught(self):
        # the framework checked "__error__", a variable it never set, so
        # every test-error line failed
        block = self.script[self.script.index('put (1 + "x") into ___temp___') - 60:]
        self.assertIn('catch ___error___', block)
        self.assertIn('TestAssert "line 6: 1 + " & quote & "x" & quote & " throws", ___error___ is not empty', block)
        self.assertIn('TestAssert "line 7: 1 + 2 does not throw", ___error___ is empty', self.script)
        self.assertNotIn('__error__ is', self.script.replace('___error___', ''))

    def test_the_result_is_still_there_for_the_next_check(self):
        # "test queryRegistry(tKey) is empty", then "test the result is
        # "bad key"": a TestAssert between the two empties the result
        self.assertIn('private command keepResult pResult\n   return pResult\nend keepResult\n', self.script)
        lines = self.script.splitlines()
        checks = [i for i, line in enumerate(lines) if line.startswith('   TestAssert ')]
        self.assertEqual(len(checks), 4)
        for i in checks:
            self.assertEqual(lines[i - 1], '   put the result into ___result___')
            self.assertEqual(lines[i + 1], '   keepResult ___result___')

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
        for path in BASELINES:
            known = run_engine_tests.read_baseline(path)
            self.assertTrue(known, path)
            for name in known:
                self.assertIn(name, names, path)

    def test_every_group_says_why(self):
        for path in BASELINES:
            groups = read(path).split('\n\n')[1:]
            for group in groups:
                lines = group.strip().splitlines()
                self.assertTrue(lines[0].startswith('#'), group[:80])
                self.assertTrue(any(x.startswith(('exec: ', '? exec: ')) for x in lines), group[:80])

    def test_an_entry_is_in_one_list_of_a_platform(self):
        shared = set(run_engine_tests.read_baseline(BASELINE))
        windows = set(run_engine_tests.read_baseline(FOR_WINDOWS))
        for path in (FOR_LINUX, FOR_WINDOWS, FOR_WINDOWS_64):
            self.assertEqual(shared & set(run_engine_tests.read_baseline(path)), set(), path)
        self.assertEqual(windows & set(run_engine_tests.read_baseline(FOR_WINDOWS_64)), set())

    def test_windows_has_what_the_tests_were_written_for(self):
        """The registry, starting programs and the clipboard work there."""
        known = [name for path in (BASELINE, FOR_WINDOWS, FOR_WINDOWS_64) for name in run_engine_tests.read_baseline(path)]
        for name in known:
            self.assertNotRegex(name, r'Registry|ExecLaunch|ExecOpenProcess|pasteboard/')


def steps(workflow, name='Legacy engine tests'):
    """{job: step} of the workflow's steps of that name."""
    with open(os.path.join(REPO, '.github', 'workflows', workflow), encoding='utf-8') as f:
        jobs = yaml.safe_load(f)['jobs']
    return dict((job, step) for job, what in jobs.items() for step in what.get('steps', ()) if step.get('name') == name)


class Workflow(unittest.TestCase):
    ARGUMENTS = '--suite exec --jobs 4 --baseline tools/ci/exec-tests-baseline.txt --log '

    def test_build_linux_runs_them_on_x86_64(self):
        (job, step), = steps('build-linux.yml').items()
        self.assertEqual(job, 'build')
        self.assertEqual(step['if'], "matrix.arch == 'x86_64'")
        # (on Linux those that need windows have a screen)
        self.assertIn(' --bin "linux-$ARCH-bin" ' + self.ARGUMENTS.replace(' --baseline', ' --xvfb --baseline'),
                      step['run'])

    def test_both_windows_builds_run_them(self):
        found = steps('build-windows.yml')
        self.assertEqual(sorted(found), ['build', 'build-x86'])
        for job, which in (('build', 'win-x86_64-bin'), ('build-x86', 'win-x86-bin --arch x86')):
            self.assertIn(' --bin %s %s' % (which, self.ARGUMENTS), found[job]['run'])
            self.assertNotIn('continue-on-error', found[job])
            # What it prints and the log are there whatever failed before it
            self.assertEqual(found[job]['if'], "${{ !cancelled() && steps.upload.outcome == 'success' }}")

    def test_they_disturb_nothing_after_them_on_windows(self):
        """They act on the desktop: no other check of the 64-bit job comes
        after them, only what collects and sums up."""
        with open(os.path.join(REPO, '.github', 'workflows', 'build-windows.yml'), encoding='utf-8') as f:
            names = [s['name'] for s in yaml.safe_load(f)['jobs']['build']['steps']]
        self.assertEqual(names[names.index('Legacy engine tests') + 1:],
                         ['Collect logs', 'Report failure diagnostics', 'Upload logs', 'Write job summary'])

    def test_the_desktop_ones_are_intrusive(self):
        for ident in ('exec: files/ExecLaunchApplication: TestBlock1', 'exec: files/EvalSetRegistry: TestBlock1',
                      'exec: pasteboard/ExecCopy: TestBlock1'):
            self.assertTrue(any(re.search(x, ident) for x in ON_THE_DESKTOP), ident)
        self.assertFalse(any(re.search(x, 'exec: math/EvalAbsAsReal: TestBlock1') for x in ON_THE_DESKTOP))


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

    def test_the_script_tests_that_act_on_the_desktop_do_too(self):
        """One that sets the clipboard, or ends every Notepad, would do so
        under the others."""
        tests = run_engine_tests.lcs_tests(os.path.join(REPO, 'tests', 'lcs'), None)
        entries = [x for x in ON_THE_DESKTOP if x.startswith('^lcs: ')]
        self.assertTrue(entries)
        for entry in entries:
            named = [ident for path, name, ident in tests if re.search(entry, 'lcs: ' + ident)]
            self.assertTrue(named, 'no script test is ' + entry)
            for ident in named:
                self.assertTrue(ident.startswith(run_engine_tests.SERIAL_FILES), ident)

    def test_the_legacy_tests_that_act_on_the_desktop_do_too(self):
        """The legacy clipboard tests cut, copy and paste through the one
        system clipboard. Beside each other, one replaced what another had
        put there before it pasted: pasteboard/ExecCutObject failed twice on
        win-x86, and ExecCutText and ExecPaste once each, in one run."""
        root = os.path.join(REPO, 'engine', 'exec-tests')
        names = []
        for folder, dirs, files in os.walk(root):
            for n in files:
                if n.endswith('.test'):
                    path = os.path.relpath(os.path.join(folder, n), root)
                    names.append(path.replace('\\', '/')[:-len('.test')])
        self.assertIn('pasteboard/ExecCutObject', names)
        entries = [x for x in run_engine_tests.INTRUSIVE if x.startswith('^exec: ')]
        self.assertTrue(entries)
        for entry in entries:
            # named as the runner names them: "exec: <path>: <handler>"
            named = [n for n in names if re.search(entry, 'exec: %s: TestBlock1' % n)]
            self.assertTrue(named, 'no legacy test is ' + entry)
            for name in named:
                self.assertTrue(name.startswith(run_engine_tests.SERIAL_FILES), name)


class WhatTheyPrint(unittest.TestCase):
    """What an engine prints is in files that come with it and go with it.
    files/EvalFiles goes through the files of the temporary folder, and
    failed once on win-x86: two of them were gone before it came to them,
    because an engine that ran beside it had ended."""

    def test_it_is_not_in_the_folder_that_a_test_goes_through(self):
        show = 'import os, sys; print([n for n in os.listdir(sys.argv[1]) if os.path.isfile(os.path.join(sys.argv[1], n))])'
        with tempfile.TemporaryDirectory() as folder:
            run_engine_tests.output_folder.cache_clear()
            try:
                # (files with a name, as Windows has them: elsewhere a
                # temporary file has none, and nothing sees it)
                with mock.patch.object(tempfile, 'tempdir', folder), \
                     mock.patch.object(tempfile, 'TemporaryFile', tempfile.NamedTemporaryFile):
                    status, out, err = run_engine_tests.run_process(
                        [sys.executable, '-c', show, folder], None, dict(os.environ), 60)
                    of_the_run = run_engine_tests.output_folder()
                    self.assertEqual(run_engine_tests.output_folder(), of_the_run)
            finally:
                run_engine_tests.output_folder.cache_clear()
            self.assertEqual((status, out.strip(), err), (0, '[]', ''))
            self.assertEqual(os.path.dirname(of_the_run), folder)
            self.assertEqual(os.listdir(of_the_run), [])

    def test_the_folder_goes_with_the_run(self):
        folder = subprocess.run([sys.executable, '-c', 'import run_engine_tests; print(run_engine_tests.output_folder())'],
                                cwd=CI, stdout=subprocess.PIPE, check=True).stdout.decode().strip()
        self.assertIn('engine-tests-', folder)
        self.assertFalse(os.path.exists(folder))


if __name__ == '__main__':
    unittest.main()
