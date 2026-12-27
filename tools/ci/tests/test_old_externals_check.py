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

"""tools/ci/old_externals_check.py: externals of 2021 in a new engine, on
Windows, Linux and macOS. The engine and the old externals run in
build-windows.yml, build-linux.yml, linux-gtk3.yml and build-macos.yml; these
tests hold what is around them, with an engine that only prints.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import tarfile
import tempfile
import unittest
import zipfile
from unittest import mock

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
sys.path.insert(0, CI)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import old_externals_check as check  # noqa: E402
from old_externals_check import LINUX, MACOS, WINDOWS  # noqa: E402
from test_binary_compare import make_pe  # noqa: E402
from test_binfmt import make_elf, make_macho, make_universal  # noqa: E402


def make_mac(wide=True):
    """The code of a library for both processors of a Mac, or of one for the
    32-bit Macs of old."""
    if not wide:
        return make_macho('i386')
    return make_universal(('x86_64', make_macho('x86_64')), ('arm64', make_macho('arm64')))


MAKE = {WINDOWS: make_pe, LINUX: make_elf, MACOS: make_mac}
GOOD = 'INFO version=1\nPASS one: [1]\nPASS two: [2]\nSUMMARY passed=2 failed=0\n'


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def write_library(folder, name, system, code=None):
    """A library of a system in a folder. A Mac's is a folder itself."""
    first, *others = check.files_of(system, name)
    write(os.path.join(folder, first), MAKE[system]() if code is None else code)
    for file in others:
        write(os.path.join(folder, file), b'<plist/>')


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
        for (system, arch), package in check.PACKAGES.items():
            self.assertRegex(package['sha256'], r'^[0-9a-f]{64}$')
            self.assertGreater(package['size'], 1000000)
            self.assertTrue(package['url'].startswith('https://github.com/'), (system.name, arch))

    def test_each_system_has_the_last_of_livecode_and_the_first_of_ours(self):
        self.assertEqual(set(check.PACKAGES), {(system, arch) for system in (WINDOWS, LINUX) for arch in ('x86', 'x86_64')}
                         | {(MACOS, 'arm64'), (MACOS, 'x86_64')})
        for system in (WINDOWS, LINUX):
            old, first = check.PACKAGES[system, 'x86'], check.PACKAGES[system, 'x86_64']
            self.assertEqual(old['sha256'], check.LIVECODE['sha256'])
            self.assertIn('/%s/x86-32/' % system.name, old['externals'])
            self.assertIn('/OXT-Beyond-', first['url'])
        # (macOS runs nothing 32-bit since 2019)
        self.assertIn('/OXT-Beyond-', check.PACKAGES[MACOS, 'arm64']['url'])
        self.assertIs(check.PACKAGES[MACOS, 'arm64'], check.PACKAGES[MACOS, 'x86_64'])

    def test_the_drivers_are_found_beside_the_externals_or_in_their_folder(self):
        for system in check.SYSTEMS:
            externals = self.path(system.name, 'Externals')
            inside, beside = os.path.join(externals, 'Database Drivers'), self.path(system.name, 'Database Drivers')
            for folder, name in ((externals, 'revdb'), (inside, 'dbsqlite'), (beside, 'dbmysql'), (externals, 'dbodbc')):
                write_library(folder, name, system)
            self.assertEqual(check.find(externals, check.DRIVERS, system),
                             {'dbmysql': beside, 'dbodbc': externals, 'dbsqlite': inside})
            self.assertEqual(check.find(externals, system.externals, system), {'revdb': externals})

    def gather(self, system, arch='x86_64'):
        """(the names, what was printed) of the externals of the folder old."""
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            names = check.gather(self.path('old'), system.externals, self.path('copy'), system, arch, 'old')
        return names, out.getvalue()

    def test_they_are_copied_to_a_folder_of_their_own_and_described(self):
        write(self.path('old', 'revzip.dll'), make_pe(linker=(14, 10), timestamp=1627562735))
        write(self.path('old', 'other.dll'), make_pe())
        names, printed = self.gather(WINDOWS)
        self.assertEqual(names, ['revzip'])
        self.assertEqual(os.listdir(self.path('copy')), ['revzip.dll'])
        self.assertIn('linker 14.10, 2021-07-29', printed)

    def test_a_linux_library_says_its_compiler(self):
        write(self.path('old', 'revzip.so'), make_elf(comments=('GCC: (Debian 4.9.2-10+deb8u1) 4.9.2',)))
        write(self.path('old', 'revxml.so'), make_elf(comments=()))
        write(self.path('old', 'other.so'), make_elf())
        names, printed = self.gather(LINUX)
        self.assertEqual(names, ['revxml', 'revzip'])
        self.assertEqual(sorted(os.listdir(self.path('copy'))), ['revxml.so', 'revzip.so'])
        self.assertRegex(printed, r'revzip +old +GCC 4\.9\.2\n')
        self.assertRegex(printed, r'revxml +old +its compiler is not known\n')

    def test_a_mac_library_is_copied_with_all_of_its_folder(self):
        write_library(self.path('old'), 'revzip', MACOS)
        write_library(self.path('old'), 'other', MACOS)
        names, printed = self.gather(MACOS, 'arm64')
        self.assertEqual(names, ['revzip'])
        self.assertEqual(os.listdir(self.path('copy')), ['revzip.bundle'])
        for file in ('Contents/MacOS/revzip', 'Contents/Info.plist', 'Contents/_CodeSignature/CodeResources'):
            self.assertTrue(os.path.isfile(self.path('copy', 'revzip.bundle', file)), file)
        self.assertRegex(printed, r'revzip +old +ld 1167\.5, for macOS 11\.0\n')

    def test_the_wrong_processor_is_refused(self):
        for system, make in MAKE.items():
            write_library(self.path('old'), 'revzip', system, make(wide=False))
            with self.assertRaisesRegex(check.CheckError, 'is for %s; the engine is x86_64' % ('i386' if system is MACOS
                                                                                               else 'x86')):
                self.gather(system)

    def test_a_file_of_the_other_system_is_refused(self):
        write(self.path('old', 'revzip.so'), make_pe())
        with self.assertRaisesRegex(check.CheckError, 'revzip.so is for x86_64; the engine is x86_64'):
            self.gather(LINUX)
        write(self.path('old', 'revzip.so'), b'<html>Not Found</html>')
        with self.assertRaisesRegex(check.CheckError, 'revzip.so is for no processor'):
            self.gather(LINUX)

    def pack(self, system, arch, but=()):
        """A package like that of a system and a processor, but for some of
        its files, with others beside them."""
        package = check.PACKAGES[system, arch]
        files = {}
        for folder, names in (('externals', system.externals + ('revbrowser',)), ('drivers', check.DRIVERS)):
            for name in names:
                if name not in but:
                    files.update({package[folder] + file: file for file in check.files_of(system, name)})
        path = self.path(package['url'].split('/')[-1])
        if path.endswith('.zip'):
            with zipfile.ZipFile(path, 'w') as z:
                for name, text in files.items():
                    z.writestr(name, text)
        else:
            with tarfile.open(path, 'w:xz') as t:
                for name, text in files.items():
                    info = tarfile.TarInfo(name)
                    info.size = len(text)
                    t.addfile(info, io.BytesIO(text.encode('ascii')))
        return package, path

    def test_the_package_gives_its_externals_and_drivers_only(self):
        for (system, arch) in check.PACKAGES:
            package, path = self.pack(system, arch)
            out = self.path(system.name, arch)
            with mock.patch.object(check.fetch_assets, 'fetch', return_value=path) as fetch:
                check.fetch(system, arch, out, self.path('cache'))
            self.assertIs(fetch.call_args[0][0], package)
            wanted = system.externals + check.DRIVERS
            self.assertEqual(sorted(os.listdir(out)), sorted(n + system.suffix for n in wanted))
            for file in [file for name in wanted for file in check.files_of(system, name)]:
                with open(os.path.join(out, file), encoding='ascii') as f:
                    self.assertEqual(f.read(), file)

    def test_livecodes_engine_comes_from_the_same_package(self):
        self.assertEqual({key for key, package in check.PACKAGES.items() if 'engine' in package},
                         {key for key, package in check.PACKAGES.items() if package['url'] == check.LIVECODE['url']})
        for system in (WINDOWS, LINUX):
            package, path = self.pack(system, 'x86')
            with zipfile.ZipFile(path, 'a') as z:
                z.writestr(package['engine'], 'the engine for ' + system.name)
            with mock.patch.object(check.fetch_assets, 'fetch', return_value=path) as fetch:
                engine = check.fetch_livecode(system, 'x86', self.path(system.name), self.path('cache'))
            self.assertEqual(fetch.call_args[0], (package, self.path('cache')))
            # under the name that is_engine and binfmt look for, and to be run
            self.assertEqual(engine, self.path(system.name, system.engine))
            self.assertTrue(os.access(engine, os.X_OK))
            with open(engine, encoding='ascii') as f:
                self.assertEqual(f.read(), 'the engine for ' + system.name)

    def test_livecodes_engine_where_there_is_none(self):
        for system, arch in ((LINUX, 'x86_64'), (LINUX, 'arm64'), (WINDOWS, 'x86_64'), (MACOS, 'arm64')):
            with self.assertRaisesRegex(check.CheckError, 'no engine of LiveCode here for %s on %s' % (system.name, arch)):
                check.fetch_livecode(system, arch, self.path('out'), self.path('cache'))

    def test_a_package_without_one_of_them_is_an_error(self):
        for (system, arch) in check.PACKAGES:
            _, path = self.pack(system, arch, but=('revdb',))
            with mock.patch.object(check.fetch_assets, 'fetch', return_value=path):
                with self.assertRaisesRegex(check.CheckError, r'has no \S+/revdb\%s\b' % system.suffix):
                    check.fetch(system, arch, self.path('out'), self.path('cache'))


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
        env = check.environment(check.plan(self.OWN, self.OLD)[2], 'work', '.so')
        self.assertEqual(env['OXT_EXTERNALS'], 'revdb')
        self.assertEqual(env['OXT_DRIVERS'], 'dbsqlite,dbmysql,dbodbc,dbpostgresql')
        self.assertTrue(env['OXT_EXTERNALS_DIR'].endswith('/new/externals'))
        self.assertTrue(env['OXT_DRIVERS_DIR'].endswith('/old/drivers'))
        self.assertNotIn('\\', env['OXT_WORK_DIR'])
        self.assertEqual(env['OXT_EXTERNAL_SUFFIX'], '.so')


class Whole(unittest.TestCase):
    """check(), with an engine that prints what it is told to."""

    def run_check(self, answers, system=WINDOWS):
        """The exit status, what was printed and the files written; answers
        has (status, output) for each run, in order."""
        asked = []

        def engine(path, env, timeout):
            self.assertTrue(path.replace(os.sep, '/').endswith('/bin/' + system.engine), path)
            asked.append(env)
            return answers[len(asked) - 1]
        with tempfile.TemporaryDirectory() as temp:
            for side in ('bin', 'old'):
                for name in system.externals + check.DRIVERS:
                    write_library(os.path.join(temp, side), name, system)
            write(os.path.join(temp, 'bin', system.engine), MAKE[system]())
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
        self.assertEqual([env['OXT_EXTERNAL_SUFFIX'] for env in asked], [system.suffix] * len(asked))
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

    def test_every_run_passes_on_linux(self):
        code, printed, files, asked = self.run_check([(0, GOOD)] * 4, LINUX)
        self.assertEqual(code, 0, printed)
        self.assertEqual(sorted(files), ['old drivers.txt', 'old revdb.txt', 'old.txt', 'own.txt', 'summary'])
        # (Linux never had revSpeech)
        self.assertEqual([env['OXT_EXTERNALS'] for env in asked],
                         ['revxml,revzip,revdb', 'revxml,revzip,revdb', 'revdb', 'revdb'])

    def test_every_run_passes_on_a_mac_of_either_kind(self):
        for arch in ('arm64', 'x86_64'):
            with mock.patch.object(check.platform, 'machine', return_value=arch):
                code, printed, files, asked = self.run_check([(0, GOOD)] * 4, MACOS)
            self.assertEqual(code, 0, printed)
            self.assertIn('The externals and the drivers (%s):' % arch, printed)
            self.assertEqual([env['OXT_EXTERNALS'] for env in asked],
                             ['revxml,revzip,revdb,revspeech', 'revxml,revzip,revdb,revspeech', 'revdb', 'revdb'])
            self.assertIn('Old externals in this build (%s)' % arch, files['summary'])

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
            # (a name is not enough)
            write(os.path.join(temp, 'LiveCode-Community'), b'#!/bin/sh')
            with self.assertRaisesRegex(check.CheckError, 'no development engine'):
                check.check(temp, temp, None, temp, 60)

    def test_a_processor_without_old_externals(self):
        with tempfile.TemporaryDirectory() as temp:
            arm = bytearray(make_elf())
            arm[18] = 183
            write(os.path.join(temp, 'LiveCode-Community'), bytes(arm))
            with self.assertRaisesRegex(check.CheckError, 'is for arm64, and this knows no old externals for that'):
                check.check(temp, None, None, os.path.join(temp, 'out'), 60)

    def test_it_runs_where_the_engine_does(self):
        for system in check.SYSTEMS:
            with tempfile.TemporaryDirectory() as temp:
                write(os.path.join(temp, system.engine), MAKE[system]())
                for here, ran in (('win32', system is WINDOWS), ('linux', system is LINUX), ('darwin', system is MACOS)):
                    printed = io.StringIO()
                    with mock.patch.object(check.sys, 'platform', here), contextlib.redirect_stdout(printed), \
                            mock.patch.object(check, 'check', return_value=0) as made:
                        code = check.main(['--bin', temp])
                    self.assertEqual((code, made.called), (0, True) if ran else (2, False), (system.name, here))
                    if not ran:
                        self.assertIn('are for %s: run this there' % system.name, printed.getvalue())

    def test_nothing_stays_behind(self):
        with tempfile.TemporaryDirectory() as temp:
            with mock.patch.object(tempfile, 'tempdir', temp):
                with self.assertRaises(ZeroDivisionError):
                    with check.temporary_folder() as folder:
                        write(os.path.join(folder, 'a', 'b'), b'c')
                        1 / 0
            self.assertEqual(os.listdir(temp), [])


class TheScript(unittest.TestCase):
    """tools/ci/old-externals-check.livecodescript and this agree."""

    def setUp(self):
        with open(check.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()

    def test_it_reads_what_the_check_sets(self):
        env = check.environment(check.plan(Plan.OWN, Plan.OLD)[0], 'work', '.dll')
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


class Builds(unittest.TestCase):
    """The Linux and Mac builds check it (test_windows_comparisons.py holds
    the two Windows builds to it, and test_linux_gtk3_workflow.py the GTK 3
    build to the GTK 2 one)."""

    def test_the_linux_builds(self):
        with open(os.path.join(WORKFLOWS, 'build-linux.yml'), encoding='utf-8') as f:
            jobs = yaml.safe_load(f)['jobs']
        for job, command, only in (
                ('build', 'python3 tools/ci/old_externals_check.py --bin "linux-$ARCH-bin" --out old-externals',
                 "matrix.arch == 'x86_64'"),
                ('build-x86', "tools/ci/i386-container.sh run 'python3 tools/ci/old_externals_check.py "
                              "--bin linux-x86-bin --out old-externals --cache \"$RUNNER_TEMP/livecode\"'", None)):
            steps = {step['name']: step for step in jobs[job]['steps']}
            self.assertEqual(' '.join(steps['Old externals']['run'].replace('\\\n', ' ').split()), command)
            self.assertEqual(steps['Old externals'].get('if'), only)
            self.assertNotIn('continue-on-error', steps['Old externals'])
            # what each run gave is there to be looked at when one fails
            self.assertIn('old-externals/', steps['Upload build logs']['with']['path'].split('\n'))

    def test_the_mac_builds(self):
        with open(os.path.join(WORKFLOWS, 'build-macos.yml'), encoding='utf-8') as f:
            job = yaml.safe_load(f)['jobs']['engine-tests']
        self.assertEqual({leg['arch'] for leg in job['strategy']['matrix']['include']}, {'arm64', 'x86_64'})
        steps = {step['name']: step for step in job['steps']}
        self.assertEqual(steps['Old externals']['run'],
                         'python3 tools/ci/old_externals_check.py --bin _build/mac/Release --out old-externals')
        self.assertEqual(steps['Old externals']['if'], '${{ !cancelled() }}')
        self.assertNotIn('continue-on-error', steps['Old externals'])
        upload, = [step for step in job['steps'] if 'upload-artifact' in step.get('uses', '')]
        self.assertEqual(upload['if'], 'failure()')
        self.assertIn('old-externals/', upload['with']['path'].split('\n'))


if __name__ == '__main__':
    unittest.main()
