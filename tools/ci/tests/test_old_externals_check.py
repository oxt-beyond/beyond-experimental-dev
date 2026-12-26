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

"""tools/ci/old_externals_check.py: externals of 2021 in a new Windows
engine. The engine and the old externals run in build-windows.yml; these
tests hold what is around them, with an engine that only prints.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import tempfile
import unittest
import zipfile
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import old_externals_check as check  # noqa: E402
from test_binary_compare import make_pe  # noqa: E402

GOOD = 'INFO version=1\nPASS one: [1]\nPASS two: [2]\nSUMMARY passed=2 failed=0\n'


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


class Judge(unittest.TestCase):
    """What a run's lines and its exit status say."""

    def judge(self, status, output):
        return check.judge(status, check.read_output(output))

    def test_a_good_run(self):
        self.assertEqual(self.judge(0, GOOD), [])

    def test_a_library_that_prints_is_no_failure(self):
        self.assertEqual(self.judge(0, 'warning: something\n' + GOOD), [])

    def test_a_failed_check(self):
        self.assertEqual(self.judge(1, 'PASS one: [1]\nFAIL two: [3]\nSUMMARY passed=1 failed=1\n'), ['FAIL two: [3]'])

    def test_a_crash_names_the_last_check(self):
        for status, words in ((-11, 'killed by SIGSEGV'), (None, 'ran out of time'), (0, 'exited with status 0')):
            wrong = self.judge(status, 'PASS one: [1]\n')
            self.assertEqual(len(wrong), 1, wrong)
            self.assertIn(words, wrong[0])
            self.assertIn('the last check was: one: [1]', wrong[0])
        self.assertIn('(none)', self.judge(-11, '')[0])

    def test_a_crash_after_the_summary_is_still_a_crash(self):
        self.assertIn('killed by SIGSEGV', self.judge(-11, GOOD)[0])

    def test_lines_that_do_not_add_up(self):
        self.assertIn('is not what the lines say', self.judge(0, 'PASS one: [1]\nSUMMARY passed=2 failed=0\n')[0])
        self.assertIn('is not what the lines say', self.judge(4, GOOD)[0])

    def test_a_run_without_checks(self):
        self.assertEqual(self.judge(0, 'SUMMARY passed=0 failed=0\n'), ['no check was made'])


class Files(unittest.TestCase):
    """Which old files are taken, and from where."""

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.temp = temp.name

    def path(self, *parts):
        return os.path.join(self.temp, *parts)

    def test_the_packages_have_a_fixed_hash(self):
        for arch, package in check.PACKAGES.items():
            self.assertRegex(package['sha256'], r'^[0-9a-f]{64}$')
            self.assertGreater(package['size'], 1000000)
            self.assertTrue(package['url'].startswith('https://github.com/'), arch)

    def test_the_drivers_are_found_beside_the_externals_or_in_their_folder(self):
        write(self.path('Externals', 'revdb.dll'), make_pe())
        write(self.path('Externals', 'Database Drivers', 'dbsqlite.dll'), make_pe())
        write(self.path('Database Drivers', 'dbmysql.dll'), make_pe())
        write(self.path('Externals', 'dbodbc.dll'), make_pe())
        found = check.find(self.path('Externals'), check.DRIVERS)
        self.assertEqual(sorted(found), ['dbmysql', 'dbodbc', 'dbsqlite'])
        self.assertEqual(sorted(check.find(self.path('Externals'), check.EXTERNALS)), ['revdb'])

    def test_they_are_copied_to_a_folder_of_their_own_and_described(self):
        write(self.path('old', 'revzip.dll'), make_pe(linker=(14, 10), timestamp=1627562735))
        write(self.path('old', 'other.dll'), make_pe())
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            names = check.gather(self.path('old'), check.EXTERNALS, self.path('copy'), 'x86_64', 'old')
        self.assertEqual(names, ['revzip'])
        self.assertEqual(os.listdir(self.path('copy')), ['revzip.dll'])
        self.assertIn('linker 14.10, 2021-07-29', out.getvalue())

    def test_the_wrong_processor_is_refused(self):
        write(self.path('old', 'revzip.dll'), make_pe(wide=False))
        with self.assertRaisesRegex(check.CheckError, 'is for x86; the engine is x86_64'):
            check.gather(self.path('old'), check.EXTERNALS, self.path('copy'), 'x86_64', 'old')

    def test_the_package_gives_its_externals_and_drivers_only(self):
        package = check.PACKAGES['x86']
        with zipfile.ZipFile(self.path('package.zip'), 'w') as z:
            for name in check.EXTERNALS:
                z.writestr(package['externals'] + name + '.dll', name)
            for name in check.DRIVERS:
                z.writestr(package['drivers'] + name + '.dll', name)
            z.writestr(package['externals'] + 'revbrowser.dll', 'not this one')
        with mock.patch.object(check.fetch_assets, 'fetch', return_value=self.path('package.zip')) as fetch:
            check.fetch('x86', self.path('out'), self.path('cache'))
        self.assertIs(fetch.call_args[0][0], package)
        self.assertEqual(sorted(os.listdir(self.path('out'))),
                         sorted(n + '.dll' for n in check.EXTERNALS + check.DRIVERS))


class Plan(unittest.TestCase):
    OWN = {'externals': list(check.EXTERNALS), 'externals_dir': 'new/externals',
           'drivers': list(check.DRIVERS), 'drivers_dir': 'new/drivers'}
    OLD = {'externals': list(check.EXTERNALS), 'externals_dir': 'old/externals',
           'drivers': list(check.DRIVERS), 'drivers_dir': 'old/drivers'}

    def test_old_and_new_are_mixed_both_ways(self):
        runs = check.plan(self.OWN, self.OLD)
        self.assertEqual([(r['name'], r['externals_dir'], r['drivers_dir']) for r in runs],
                         [('own', 'new/externals', 'new/drivers'), ('old', 'old/externals', 'old/drivers'),
                          ('old drivers', 'new/externals', 'old/drivers'), ('old revdb', 'old/externals', 'new/drivers')])
        self.assertEqual([r['externals'] for r in runs[2:]], [['revdb'], ['revdb']])

    def test_what_is_not_there_is_left_out(self):
        runs = check.plan(self.OWN, dict(self.OLD, externals=['revxml'], drivers=[]))
        self.assertEqual([r['name'] for r in runs], ['own', 'old'])

    def test_the_scripts_environment(self):
        env = check.environment(check.plan(self.OWN, self.OLD)[2], 'work')
        self.assertEqual(env['OXT_EXTERNALS'], 'revdb')
        self.assertEqual(env['OXT_DRIVERS'], 'dbsqlite,dbmysql,dbodbc,dbpostgresql')
        self.assertTrue(env['OXT_EXTERNALS_DIR'].endswith('/new/externals'))
        self.assertTrue(env['OXT_DRIVERS_DIR'].endswith('/old/drivers'))
        self.assertNotIn('\\', env['OXT_WORK_DIR'])


class Whole(unittest.TestCase):
    """check(), with an engine that prints what it is told to."""

    def run_check(self, answers):
        """The exit status, what was printed and the files written; answers
        has (status, output) for each run, in order."""
        asked = []

        def engine(path, env, timeout):
            asked.append(env)
            return answers[len(asked) - 1]
        with tempfile.TemporaryDirectory() as temp:
            for side in ('bin', 'old'):
                for name in check.EXTERNALS + check.DRIVERS:
                    write(os.path.join(temp, side, name + '.dll'), make_pe())
            write(os.path.join(temp, 'bin', 'LiveCode-Community.exe'), make_pe())
            out = os.path.join(temp, 'out')
            printed = io.StringIO()
            summary = os.path.join(temp, 'summary.md')
            with mock.patch.object(check, 'run_engine', engine), contextlib.redirect_stdout(printed), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': summary}):
                code = check.check(os.path.join(temp, 'bin'), os.path.join(temp, 'old'), None, out, 60)
            files = {}
            for name in os.listdir(out):
                with open(os.path.join(out, name), encoding='utf-8') as f:
                    files[name] = f.read()
            with open(summary, encoding='utf-8') as f:
                files['summary'] = f.read()
        return code, printed.getvalue(), files, asked

    def test_every_run_passes(self):
        code, printed, files, asked = self.run_check([(0, GOOD)] * 4)
        self.assertEqual(code, 0, printed)
        self.assertEqual(sorted(files), ['old drivers.txt', 'old revdb.txt', 'old.txt', 'own.txt', 'summary'])
        # Nothing that differs between two builds of the same engine
        self.assertNotIn('version=', files['old.txt'])
        self.assertIn('PASS one: [1]\n', files['old.txt'])
        self.assertEqual([env['OXT_EXTERNALS'] for env in asked],
                         ['revxml,revzip,revdb,revspeech', 'revxml,revzip,revdb,revspeech', 'revdb', 'revdb'])
        self.assertEqual(files['summary'].count('all pass'), 4)

    def test_one_failure_fails_and_the_others_still_run(self):
        bad = (1, 'PASS one: [1]\nFAIL two: [3]\nSUMMARY passed=1 failed=1\n')
        code, printed, files, asked = self.run_check([(0, GOOD), bad, (0, GOOD), (0, GOOD)])
        self.assertEqual(code, 1)
        self.assertEqual(len(asked), 4)
        self.assertIn('  FAIL two: [3]', printed)
        self.assertIn('| the old externals and drivers | 1 | **1 wrong**: FAIL two: [3] |', files['summary'])

    def test_a_crash_fails(self):
        code, printed, files, asked = self.run_check([(0, GOOD), (-11, 'PASS one: [1]\n'), (0, GOOD), (0, GOOD)])
        self.assertEqual(code, 1)
        self.assertIn('before the end; the last check was: one: [1]', printed)

    def test_without_an_engine(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaisesRegex(check.CheckError, 'no development engine'):
                check.check(temp, temp, None, temp, 60)


class TheScript(unittest.TestCase):
    """tools/ci/old-externals-check.livecodescript and this agree."""

    def setUp(self):
        with open(check.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()

    def test_it_reads_what_the_check_sets(self):
        env = check.environment(check.plan(Plan.OWN, Plan.OLD)[0], 'work')
        read = set(re.findall(r'\$(OXT_\w+)', self.script))
        self.assertEqual(read, set(k for k in env if k.startswith('OXT_') and k in read))
        self.assertEqual(read, {'OXT_EXTERNALS', 'OXT_EXTERNALS_DIR', 'OXT_DRIVERS', 'OXT_DRIVERS_DIR',
                                'OXT_EXTERNAL_SUFFIX', 'OXT_WORK_DIR'})

    def test_it_uses_every_external_and_driver(self):
        for name in check.EXTERNALS:
            self.assertIn('case "%s"' % name, self.script)
        for name in check.DRIVERS:
            self.assertIn('if "%s" is among the items of $OXT_DRIVERS' % name, self.script)

    def test_every_handler_is_closed(self):
        opened = re.findall(r'^(?:private )?(?:command|function|on) (\w+)', self.script, re.M)
        closed = re.findall(r'^end (\w+)', self.script, re.M)
        self.assertEqual(opened, closed)


if __name__ == '__main__':
    unittest.main()
