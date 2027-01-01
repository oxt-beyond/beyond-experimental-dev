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

"""The builds' "C++ unit tests" steps (build-linux.yml, build-windows.yml
and build-macos.yml): the build's "check" target, which builds and runs
every C++ test program on googletest (libcpptest's, libFoundation's and the
engine's, linked into each kind of engine), after the build, on every leg of
the main builds, with googletest checked out first and the tests' logs kept
when the job fails. Until 5 December 2026 no workflow ran the engine's
(engine/test), and test_numbertext.cpp, added on 30 November, had never run;
until 23 December only Linux's did.

And util/run-tests.pl, which runs each program: a program that fails must
fail the build, on every system.

  python3 -m unittest discover -s tools/ci/tests
"""

import ast
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
WORKFLOWS = os.path.join(REPO, '.github', 'workflows')
RUN_TESTS = os.path.join(REPO, 'util', 'run-tests.pl')

# engine/test files that neither list of engine-sources.gypi has, with why
NOT_BUILT = {}

# What the "check" target runs
PROGRAMS = (
    'libcpptest/libcpptest.gyp:run-test-libcpptest',
    'libfoundation/libfoundation.gyp:run-test-libFoundation',
    'engine/kernel-language.gyp:run-test-kernel-language',
    'engine/kernel-standalone.gyp:run-test-kernel-standalone',
    'engine/kernel-server.gyp:run-test-kernel-server',
    'engine/kernel-development.gyp:run-test-kernel-development',
    'engine/kernel-installer.gyp:run-test-kernel-installer',
)


def read_gyp(path):
    with open(os.path.join(REPO, path), encoding='utf-8') as f:
        return ast.literal_eval(f.read())


class Job(unittest.TestCase):
    WORKFLOW = None
    JOB = 'build'

    def setUp(self):
        with open(os.path.join(WORKFLOWS, self.WORKFLOW), encoding='utf-8') as f:
            self.job = yaml.safe_load(f)['jobs'][self.JOB]
        self.steps = self.job['steps']
        self.names = [step.get('name') for step in self.steps]

    def step(self, name):
        return self.steps[self.names.index(name)]

    def assertAfter(self, name, earlier):
        self.assertIn(name, self.names)
        self.assertIn(earlier, self.names)
        self.assertGreater(self.names.index(name), self.names.index(earlier))


class Linux(Job):
    WORKFLOW = 'build-linux.yml'

    def test_it_runs_the_check_target_after_the_build(self):
        self.assertIn('C++ unit tests', self.names)
        self.assertGreater(self.names.index('C++ unit tests'), self.names.index('Build'))
        run = self.step('C++ unit tests')['run']
        self.assertIn('git submodule update --init libcpptest/googletest', run)
        self.assertRegex(run, r'make -C build-linux-"\$ARCH"/livecode check BUILDTYPE=Release')
        # googletest is there before make needs it
        self.assertLess(run.index('git submodule update'), run.index('make -C'))

    def test_on_every_leg(self):
        # (no "if": x86-64 and arm64 alike)
        self.assertNotIn('if', self.step('C++ unit tests'))
        self.assertEqual(sorted(m['arch'] for m in self.job['strategy']['matrix']['include']),
                         ['arm64', 'x86_64'])

    def test_the_logs_are_kept_when_it_fails(self):
        upload = self.step('Upload build logs')
        self.assertEqual(upload.get('if'), 'failure()')
        self.assertIn('build-linux-*/livecode/out/Release/test-*.log', upload['with']['path'].split())


class Windows(Job):
    WORKFLOW = 'build-windows.yml'
    PLATFORM = 'win-x86_64'
    UPLOADS = ('Upload packages', 'Upload the installer alone')

    def test_it_runs_the_check_target_after_the_uploads(self):
        # After them, so that a test that fails leaves the build to look at
        self.assertAfter('C++ unit tests', 'Build (make.cmd)')
        for upload in self.UPLOADS:
            self.assertAfter('C++ unit tests', upload)
        step = self.step('C++ unit tests')
        self.assertNotIn('if', step)
        self.assertNotIn('continue-on-error', step)
        run = step['run']
        self.assertRegex(run, r'build-windows\.ps1 -Stage build -Target check')
        self.assertLess(run.index('git submodule update --init libcpptest/googletest'),
                        run.index('-Target check'))
        # make.cmd finds Visual Studio as the build does
        self.assertEqual(step['env']['VSINSTALLDIR'], self.step('Build (make.cmd)')['env']['VSINSTALLDIR'])

    def test_the_builds_own_log_is_kept(self):
        # msbuild writes msbuild.log again, and the logs that the job
        # uploads would no longer have the build's
        run = self.step('C++ unit tests')['run']
        copy = "-LiteralPath 'build-%s\\msbuild.log'" % self.PLATFORM
        self.assertIn(copy, run)
        self.assertLess(run.index(copy), run.index('-Target check'))

    def test_the_logs_are_kept(self):
        self.assertAfter('Collect logs', 'C++ unit tests')
        self.assertAfter('Upload logs', 'Collect logs')
        self.assertEqual(self.step('Collect logs').get('if'), 'always()')
        self.assertIn("'build-%s\\livecode\\Release\\test-*.log'" % self.PLATFORM, self.step('Collect logs')['run'])


class Windows32Bit(Windows):
    JOB = 'build-x86'
    PLATFORM = 'win-x86'
    UPLOADS = ('Upload the bin folder', 'Upload the debug symbols')


class MacOS(Job):
    WORKFLOW = 'build-macos.yml'

    def test_it_runs_the_check_target_after_the_build_is_packed(self):
        # _build/mac/Release is the build output: a test program put there
        # before the tarballs are made would ship
        self.assertAfter('C++ unit tests', 'Build')
        for earlier in ('Package the build products and the debug symbols', 'Upload the build products',
                        'Upload the debug symbols', 'IDE compile check (repository)'):
            self.assertAfter('C++ unit tests', earlier)
        run = self.step('C++ unit tests')['run']
        self.assertIn('git submodule update --init libcpptest/googletest', run)
        self.assertRegex(run, r'-configuration Release -target check\b')
        self.assertLess(run.index('git submodule update'), run.index('xcodebuild'))
        self.assertIn('[ "$status" = 0 ]', run)

    def test_on_every_leg(self):
        self.assertNotIn('if', self.step('C++ unit tests'))
        self.assertEqual(sorted(m['arch'] for m in self.job['strategy']['matrix']['include']),
                         ['arm64', 'x86_64'])

    def test_it_looks_for_every_programs_log(self):
        run = self.step('C++ unit tests')['run']
        named = re.search(r'for t in ([^;]*);', run).group(1).split()
        self.assertEqual(sorted(named), sorted(p.split(':run-test-')[1] for p in PROGRAMS))

    def test_the_logs_are_kept_when_it_fails(self):
        self.assertAfter('Upload build logs', 'C++ unit tests')
        upload = self.step('Upload build logs')
        self.assertEqual(upload.get('if'), 'failure()')
        self.assertIn('_build/mac/Release/test-*.log', upload['with']['path'].split())

    def test_the_end_of_the_logs_is_shown_when_it_fails(self):
        # (a test that hangs is stopped by the time limit, and nothing else
        # in the job's own log says which it was)
        name = "End of the C++ unit tests' logs"
        self.assertAfter(name, 'C++ unit tests')
        step = self.step(name)
        self.assertEqual(step.get('if'), 'failure()')
        self.assertIn('_build/mac/Release/test-*.log', step['run'])
        # (and what a test that failed has said, which nothing else shows)
        self.assertRegex(step['run'], r"grep -A \d+ ': Failure\$' .*xcodebuild-check\.log")


class RunTests(unittest.TestCase):
    """util/run-tests.pl with a test program that is a small Python script."""

    def setUp(self):
        self.perl = os.environ.get('PERL') or shutil.which('perl')
        if self.perl is None:
            self.skipTest('no perl')
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder, True)

    def run_program(self, text):
        program = os.path.join(self.folder, 'test-made-up.py')
        with open(program, 'w', encoding='utf-8') as f:
            f.write('import os, sys, time\n' + text)
        log = os.path.join(self.folder, 'test-made-up.log')
        result = subprocess.run([self.perl, RUN_TESTS, sys.executable, program, log],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        return result, log

    def test_a_program_that_passes(self):
        # ...and is waited for: its log, written last, is there
        result, log = self.run_program(
            'time.sleep(1)\n'
            # (it runs in its own folder)
            'assert os.path.exists("test-made-up.py")\n'
            'open(sys.argv[1].split("=", 1)[1], "w").write("1..1\\n")\n')
        self.assertEqual(result.returncode, 0, result.stdout)
        with open(log, encoding='utf-8') as f:
            self.assertEqual(f.read(), '1..1\n')

    def test_a_program_that_fails_fails_the_build(self):
        # On Windows Perl's exec ended the script with success at once
        result, _log = self.run_program('time.sleep(1)\nsys.exit(1)\n')
        self.assertNotEqual(result.returncode, 0, result.stdout)

    def test_a_program_that_ends_in_a_crash_fails_the_build(self):
        # (an access violation, which Perl takes for a program it could not
        # start, and what abort gives)
        for end in ('import ctypes; ctypes.windll.kernel32.ExitProcess(0xC0000005)', 'os._exit(3)') \
                if os.name == 'nt' else ('os.abort()',):
            with self.subTest(end):
                result, _log = self.run_program(end + '\n')
                self.assertNotEqual(result.returncode, 0, result.stdout)

    @unittest.skipUnless(os.name == 'nt', 'elsewhere an exit status is a byte')
    def test_an_exit_status_with_nothing_in_its_low_byte_is_a_failure(self):
        result, _log = self.run_program('os._exit(256)\n')
        self.assertNotEqual(result.returncode, 0, result.stdout)


class CheckTarget(unittest.TestCase):
    def test_check_runs_every_test_program(self):
        targets = {t['target_name']: t for t in read_gyp('livecode.gyp')['targets']}
        self.assertEqual(targets['check']['dependencies'], ['cpptest-run-all'])
        run_all = targets['cpptest-run-all']
        dependencies = list(run_all['dependencies'])
        for condition in run_all.get('conditions', []):
            if condition[0] == 'mobile == 0':
                dependencies += condition[1]['dependencies']
        self.assertEqual(sorted(dependencies), sorted(PROGRAMS))

    def test_every_engine_test_file_is_built_or_said_not_to_be(self):
        lists = read_gyp('engine/engine-sources.gypi')['variables']
        listed = lists['engine_test_source_files'] + lists['engine_language_test_source_files']
        # (what is the same in every kind of the engine, or needs the server's OpenSSL, and is in one program alone)
        for kind in ('standalone', 'server'):
            sources = read_gyp('engine/kernel-%s.gyp' % kind)['variables']['module_test_sources']
            listed += [f for f in sources if f.startswith('test/')]
        self.assertEqual(sorted(listed), sorted(set(listed)), 'a program would build a file twice')
        files = sorted(f for f in os.listdir(os.path.join(REPO, 'engine', 'test')) if f.endswith('.cpp'))
        for name in files:
            if name in NOT_BUILT:
                self.assertNotIn('test/' + name, listed)
            else:
                self.assertIn('test/' + name, listed, '%s is in engine/test but no kernel test program builds it' % name)
        for name in NOT_BUILT:
            self.assertIn(name, files, 'NOT_BUILT names a file that is gone: %s' % name)

    def test_the_language_has_a_program_without_the_rest_of_the_engine(self):
        # test-kernel-language links the language's library whole, with libFoundation and
        # PCRE2: what the language needs beyond them is missing there
        def kernel(path, name):
            found = read_gyp(path)
            return found.get('variables'), [t for t in found['targets'] if t['target_name'] == name][0]
        lists = read_gyp('engine/engine-sources.gypi')['variables']
        tests, library = kernel('engine/kernel-language.gyp', 'kernel-language')
        self.assertEqual(library['sources'], ['<@(engine_language_source_files)'])
        self.assertEqual(library['dependencies'], ['../libfoundation/libfoundation.gyp:libFoundation',
                                                   '../prebuilt/thirdparty.gyp:thirdparty_prebuilt_pcre2',
                                                   'engine-common.gyp:encode_version'])
        self.assertEqual(tests['module_test_dependencies'],
                         ['kernel-language', '../libfoundation/libfoundation.gyp:libFoundation'])
        self.assertEqual(tests['module_test_sources'], ['<@(engine_language_test_source_files)', 'src/lextable.cpp',
                                                        '<@(engine_security_source_files)'])
        linux = [c[1] for c in library['conditions'] if c[0] == 'OS == "linux"'][0]
        self.assertEqual([f.split('/')[-1] for f in linux['direct_dependent_settings']['ldflags']],
                         ['-Wl,--whole-archive', 'libkernel-language.a', '-Wl,--no-whole-archive'])
        # The engines have the same files: three through kernel, and the server compiles them as its own,
        # with the tests, which so run in a whole engine too
        engines = kernel('engine/kernel.gyp', 'kernel')[1]
        self.assertIn('kernel-language.gyp:kernel-language', engines['dependencies'])
        self.assertNotIn('<@(engine_language_source_files)', engines['sources'])
        tests, server = kernel('engine/kernel-server.gyp', 'kernel-server')
        self.assertIn('<@(engine_language_source_files)', server['sources'])
        self.assertIn('<@(engine_language_test_source_files)', tests['module_test_sources'])
        for name in lists['engine_language_source_files']:
            for other, listed in lists.items():
                if other != 'engine_language_source_files' and isinstance(listed, list):
                    self.assertNotIn(name, listed, other)

    def test_unix_headers_are_not_included_on_windows(self):
        # test_time64.cpp included <unistd.h> on every system, which Visual
        # C++ does not have; nothing had compiled it there. So they are for
        # Linux only (the engine's own names for it are in
        # test_linux_encodings.cpp), for the Mac only (test_mac_files.cpp),
        # or for all but Windows (test_system-file.cpp)
        guard = re.compile(r'.*__linux__'
                           r'|\s*#\s*if(def\s+|\s+defined\s*\(?\s*)'
                           r'(_LINUX_DESKTOP|_LINUX_SERVER|TARGET_PLATFORM_MACOS_X|_MACOSX)\b'
                           r'|\s*#\s*if\s+!\s*defined\s*\(?\s*__WINDOWS__\b')
        for folder in ('engine/test', 'libfoundation/test'):
            for name in sorted(os.listdir(os.path.join(REPO, folder))):
                if not name.endswith('.cpp') or name in NOT_BUILT:
                    continue
                with open(os.path.join(REPO, folder, name), encoding='utf-8') as f:
                    lines = f.read().splitlines()
                guards = []
                for number, line in enumerate(lines, 1):
                    if re.match(r'\s*#\s*if', line):
                        guards.append(line)
                    elif re.match(r'\s*#\s*endif', line):
                        guards.pop()
                    elif re.match(r'\s*#\s*include\s*(<(unistd\.h|sys/|pthread\.h|dlfcn\.h)|"oxttime64\.h")', line):
                        self.assertTrue(any(guard.match(g) for g in guards),
                                        '%s/%s:%d: %s' % (folder, name, number, line))

    def test_the_kernel_tests_start_libfoundation_once_per_test(self):
        # The path and number tests finalize libFoundation and initialize it
        # again around each test; test_core.cpp holds that libFoundation can
        # be made again (its empty values were used after they were freed)
        for name in ('test_path.cpp', 'test_numbertext.cpp'):
            with open(os.path.join(REPO, 'engine', 'test', name), encoding='utf-8') as f:
                text = f.read()
            self.assertTrue(re.search(r'OXTInitialize\(\)', text) and re.search(r'OXTFinalize\(\)', text), name)
        tests = read_gyp('libfoundation/libfoundation.gyp')['variables']['module_test_sources']
        self.assertIn('test/test_core.cpp', tests)


if __name__ == '__main__':
    unittest.main()
