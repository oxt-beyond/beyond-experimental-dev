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

"""tools/ci/run_ci_tests.py, which runs the CI scripts' tests in several
processes at once: on small test folders made here, it gives unittest's
own results (counts, failures, errors, a module that cannot be imported),
keeps the tests that share a fixture together, and fails, rather than
hangs, when a test ends its process; the CI workflows run the tests
through it."""

import os
import shutil
import subprocess
import sys
import tempfile
import textwrap
import unittest

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import run_ci_tests  # noqa: E402

RUNNER = os.path.join(CI, 'run_ci_tests.py')

PLAIN = '''
import unittest

class Plain(unittest.TestCase):
    def test_one(self):
        pass

    def test_two(self):
        self.assertEqual(1 + 1, 2)

    @unittest.skip('not here')
    def test_skipped(self):
        pass

    @unittest.expectedFailure
    def test_expected(self):
        self.fail('as expected')
'''

# setUpClass counts itself in a file, and each test reads the count: one
# setUpClass for the class's tests, whichever process runs them
SHARED_CLASS = '''
import os
import unittest

COUNT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'class-count')

class Shared(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(COUNT, 'a') as f:
            f.write('x')

    def test_a(self):
        self.assertEqual(open(COUNT).read(), 'x')

    def test_b(self):
        self.assertEqual(open(COUNT).read(), 'x')
'''

SHARED_MODULE = '''
import os
import unittest

COUNT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'module-count')

def setUpModule():
    with open(COUNT, 'a') as f:
        f.write('x')

class First(unittest.TestCase):
    def test_a(self):
        self.assertEqual(open(COUNT).read(), 'x')

class Second(unittest.TestCase):
    def test_b(self):
        self.assertEqual(open(COUNT).read(), 'x')
'''

FAILING = '''
import unittest

class Failing(unittest.TestCase):
    def test_fails(self):
        self.assertEqual('found', 'wanted')

    def test_errs(self):
        raise RuntimeError('a test that raises')
'''

FAILS_IN_OTHER_LETTERS = '''
import unittest

class Letters(unittest.TestCase):
    def test_letters(self):
        self.fail(chr(0x4e00) + chr(0xd800) + ' is what it says')
'''

BROKEN = '''
import a_module_that_is_not_there
'''

ENDS_ITS_PROCESS = '''
import os
import unittest

class Ends(unittest.TestCase):
    def test_ends(self):
        os._exit(3)
'''


class Folder(unittest.TestCase):
    """A folder of test modules, removed after the test."""

    def make(self, **modules):
        folder = tempfile.mkdtemp(prefix='run-ci-tests-')
        self.addCleanup(shutil.rmtree, folder, True)
        for name, text in modules.items():
            with open(os.path.join(folder, name + '.py'), 'w') as f:
                f.write(textwrap.dedent(text))
        return folder

    def run_runner(self, folder, *extra):
        proc = subprocess.run([sys.executable, RUNNER, '--start-dir', folder, '--jobs', '3'] + list(extra),
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=300)
        return proc.returncode, proc.stdout

    def unittest_counts(self, folder):
        """What unittest's own run of the folder gives, in a process of its own."""
        script = ('import sys, unittest\n'
                  's = unittest.defaultTestLoader.discover(sys.argv[1], top_level_dir=sys.argv[1])\n'
                  'r = unittest.TextTestRunner(stream=open("/dev/null" if sys.platform != "win32" else "nul", "w"))'
                  '.run(s)\n'
                  'print(r.testsRun, len(r.failures), len(r.errors), len(r.skipped), len(r.expectedFailures))\n')
        out = subprocess.run([sys.executable, '-c', script, folder], stdout=subprocess.PIPE, text=True,
                             timeout=300).stdout.split()
        return [int(n) for n in out]


class Results(Folder):
    def test_a_passing_folder_gives_unittest_s_counts(self):
        folder = self.make(test_plain=PLAIN, test_shared_class=SHARED_CLASS)
        expected = self.unittest_counts(folder)
        # (unittest's own run made the class's count: start again)
        os.remove(os.path.join(folder, 'class-count'))
        status, out = self.run_runner(folder)
        self.assertEqual(status, 0, out)
        self.assertEqual(expected, [6, 0, 0, 1, 1])
        self.assertIn('Ran 6 tests in ', out)
        self.assertIn('\nOK (skipped=1, expected failures=1)', out)
        self.assertIn('test_one (test_plain.Plain.test_one) ... ok', out)
        self.assertIn("test_skipped (test_plain.Plain.test_skipped) ... skipped 'not here'", out)

    def test_failures_and_errors_fail_the_run_in_full(self):
        folder = self.make(test_plain=PLAIN, test_failing=FAILING)
        status, out = self.run_runner(folder)
        self.assertEqual(status, 1, out)
        self.assertEqual(self.unittest_counts(folder), [6, 1, 1, 1, 1])
        self.assertIn('FAIL: test_fails (test_failing.Failing.test_fails)', out)
        self.assertIn("AssertionError: 'found' != 'wanted'", out)
        self.assertIn('ERROR: test_errs (test_failing.Failing.test_errs)', out)
        self.assertIn('RuntimeError: a test that raises', out)
        self.assertIn('FAILED (failures=1, errors=1, skipped=1, expected failures=1)', out)

    def test_letters_that_the_output_s_encoding_has_not(self):
        # as on Windows, where the run ended with a UnicodeEncodeError in
        # place of the failure it had to tell of
        folder = self.make(test_letters=FAILS_IN_OTHER_LETTERS, test_plain=PLAIN)
        proc = subprocess.run([sys.executable, RUNNER, '--start-dir', folder, '--jobs', '3'],
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300,
                              env=dict(os.environ, PYTHONIOENCODING='cp1252', PYTHONUTF8='0'))
        out = proc.stdout.decode('utf-8')
        self.assertEqual(proc.returncode, 1, out)
        self.assertIn('\u4e00\\ud800 is what it says', out)
        self.assertIn('FAILED (failures=1, skipped=1, expected failures=1)', out)

    def test_a_module_that_cannot_be_imported_is_an_error(self):
        folder = self.make(test_plain=PLAIN, test_broken=BROKEN)
        status, out = self.run_runner(folder)
        self.assertEqual(status, 1, out)
        self.assertIn('a_module_that_is_not_there', out)
        self.assertIn('FAILED (errors=1, skipped=1, expected failures=1)', out)

    def test_a_test_that_ends_its_process_fails_the_run(self):
        folder = self.make(test_plain=PLAIN, test_ends=ENDS_ITS_PROCESS)
        status, out = self.run_runner(folder)
        self.assertEqual(status, 1, out)
        self.assertIn('test_ends.Ends.test_ends', out)
        self.assertIn('the process that ran it ended', out)

    def test_a_pool_that_takes_no_more_units_fails_the_run_in_words(self):
        # on macOS the first unit's process had ended while the others were
        # still being handed out, and submit itself raised
        # BrokenProcessPool: the runner ended on a traceback that named no
        # test (Experimental's main, run 51270849501). Each unit the pool
        # did not take is an error of the run, named
        import concurrent.futures
        import contextlib
        import io
        from concurrent.futures.process import BrokenProcessPool

        class Pool:
            def __init__(self, *args, **kwargs):
                self.taken = 0

            def __enter__(self):
                return self

            def __exit__(self, *exc):
                return False

            def submit(self, function, ids):
                self.taken += 1
                if self.taken > 1:
                    raise BrokenProcessPool('A child process terminated abruptly')
                future = concurrent.futures.Future()
                future.set_exception(BrokenProcessPool('A child process terminated abruptly'))
                return future

        folder = self.make(test_plain=PLAIN, test_ends=ENDS_ITS_PROCESS)
        real, out = concurrent.futures.ProcessPoolExecutor, io.StringIO()
        concurrent.futures.ProcessPoolExecutor = Pool
        try:
            with contextlib.redirect_stdout(out):
                status = run_ci_tests.main(['--start-dir', folder, '--jobs', '3'])
        finally:
            concurrent.futures.ProcessPoolExecutor = real
        out = out.getvalue()
        self.assertEqual(status, 1, out)
        self.assertIn('test_ends.Ends.test_ends', out)
        self.assertIn('test_plain.Plain', out)
        self.assertEqual(out.count('ERROR (its process ended)'), int(out.split(' tests in ')[1].split(' units')[0]), out)
        self.assertIn('the process that ran it ended', out)
        self.assertIn('FAILED (errors=', out)

    def test_an_empty_folder_is_not_a_pass(self):
        folder = self.make()
        status, out = self.run_runner(folder)
        self.assertEqual(status, 2, out)
        self.assertIn('no tests', out)


class SharedFixtures(Folder):
    def test_a_class_fixture_is_made_once_for_its_tests(self):
        folder = self.make(test_shared_class=SHARED_CLASS, test_plain=PLAIN)
        status, out = self.run_runner(folder)
        self.assertEqual(status, 0, out)
        with open(os.path.join(folder, 'class-count')) as f:
            self.assertEqual(f.read(), 'x')

    def test_a_module_fixture_is_made_once_for_its_tests(self):
        folder = self.make(test_shared_module=SHARED_MODULE, test_plain=PLAIN)
        status, out = self.run_runner(folder)
        self.assertEqual(status, 0, out)
        with open(os.path.join(folder, 'module-count')) as f:
            self.assertEqual(f.read(), 'x')

    def test_the_plan_keeps_shared_fixtures_together(self):
        folder = self.make(rct_plan_plain=PLAIN, rct_plan_class=SHARED_CLASS, rct_plan_module=SHARED_MODULE,
                           rct_plan_broken=BROKEN)
        suite = unittest.defaultTestLoader.discover(folder, pattern='rct_plan_*.py', top_level_dir=folder)
        self.addCleanup(lambda: [sys.modules.pop(m, None) for m in list(sys.modules) if m.startswith('rct_plan_')])
        self.addCleanup(lambda: sys.path.remove(folder) if folder in sys.path else None)
        units, broken = run_ci_tests.plan(suite)
        self.assertEqual(len(broken), 1)
        # the units that hold more than one test first, then a test each
        self.assertEqual(units[:2], [
            ['rct_plan_class.Shared.test_a', 'rct_plan_class.Shared.test_b'],
            ['rct_plan_module.First.test_a', 'rct_plan_module.Second.test_b'],
        ])
        self.assertEqual(sorted(units[2:]), [['rct_plan_plain.Plain.test_expected'], ['rct_plan_plain.Plain.test_one'],
                                             ['rct_plan_plain.Plain.test_skipped'], ['rct_plan_plain.Plain.test_two']])


class Workflows(unittest.TestCase):
    """Every job that ran `python -m unittest discover -s tools/ci/tests`
    runs the tests through the runner, which finds the same tests."""

    def steps(self, name):
        with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
            data = yaml.safe_load(f)
        for job in data['jobs'].values():
            for step in job.get('steps', []):
                if step.get('name') == 'Test the CI scripts':
                    yield step['run']

    def test_the_linux_job(self):
        runs = list(self.steps('ci-checks.yml'))
        self.assertEqual(len(runs), 1)
        self.assertIn('python3 tools/ci/run_ci_tests.py', runs[0])
        self.assertNotIn('-m unittest discover', runs[0])

    def test_the_windows_and_macos_job(self):
        runs = list(self.steps('ci-checks-other-os.yml'))
        self.assertEqual(len(runs), 1)
        self.assertIn('python tools/ci/run_ci_tests.py', runs[0])
        self.assertNotIn('-m unittest discover', runs[0])


if __name__ == '__main__':
    unittest.main()
