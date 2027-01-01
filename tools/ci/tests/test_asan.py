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

"""The lane of the engines with a sanitizer: tools/ci/asan_reports.py, which
sums up the reports of a run, on reports such engines wrote (cut short), and
.github/workflows/asan.yml, which builds an engine with AddressSanitizer and
one with UndefinedBehaviorSanitizer, and runs the tests on each with the
options it needs."""

import ast
import contextlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import asan_reports  # noqa: E402

WORKFLOW = os.path.join(ROOT, '.github', 'workflows', 'asan.yml')

# Reports an ASan engine wrote running the tests (December 2026), cut short.
# Replacing text in a field read blocks the replacement had freed:
USE_AFTER_FREE = '''=================================================================
==8035==ERROR: AddressSanitizer: heap-use-after-free on address 0x50800002b950 at pc 0x000000c9b8e7 bp 0x7fff44ec07a0 sp 0x7fff44ec0790
READ of size 4 at 0x50800002b950 thread T0
    #0 0xc9b8e6 in OXTBlock::GetRange(int&, int&) ../../engine/src/block.cpp:2247
    #1 0xd1d3a1 in OXTLine::GetRange(int&, int&) ../../engine/src/line.cpp:120
    #2 0xd5c0b2 in OXTParagraph::finsertnew(OXTStringRef) ../../engine/src/paragraf.cpp:2001

freed by thread T0 here:
    #0 0x7f3e9aef3c38 in operator delete(void*, unsigned long) ../../../../src/libsanitizer/asan/asan_new_delete.cpp:164
    #1 0xc9a001 in OXTBlock::~OXTBlock() ../../engine/src/block.cpp:120

SUMMARY: AddressSanitizer: heap-use-after-free ../../engine/src/block.cpp:2247 in OXTBlock::GetRange(int&, int&)
'''

# The background jobs library's handlers, called through a libffi built with
# a checked alloca (a false report; the lane builds with
# --param asan-instrument-allocas=0). Two handlers, one kind of error:
DYNAMIC_STACK_SHELL = '''=================================================================
==1337==ERROR: AddressSanitizer: dynamic-stack-buffer-overflow on address 0x7ffcb3253c20 at pc 0x7f3e9aefa97d bp 0x7ffcb3253b00 sp 0x7ffcb32532a8
WRITE of size 48 at 0x7ffcb3253c20 thread T0
    #0 0x7f3e9aefa97c in memset ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors_memintrinsics.inc:87
    #1 0xc4c869 in memset /usr/include/x86_64-linux-gnu/bits/string_fortified.h:59
    #2 0xc4c869 in OXTAsyncJobsShell ../../engine/src/async.cpp:1208
    #3 0xfd8eff in ffi_call_unix64 ../../thirdparty/libffi/src/x86/unix64.S:76

SUMMARY: AddressSanitizer: dynamic-stack-buffer-overflow ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors_memintrinsics.inc:87 in memset
'''

DYNAMIC_STACK_PROCESS = '''=================================================================
==1426==ERROR: AddressSanitizer: dynamic-stack-buffer-overflow on address 0x7ffdc60d1e00 at pc 0x7fd7a9cfa97d bp 0x7ffdc60d1aa0 sp 0x7ffdc60d1248
WRITE of size 104 at 0x7ffdc60d1e00 thread T0
    #0 0x7fd7a9cfa97c in memset ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors_memintrinsics.inc:87
    #1 0xc4d519 in memset /usr/include/x86_64-linux-gnu/bits/string_fortified.h:59
    #2 0xc4d519 in OXTExecContext::OXTExecContext(OXTObject*, OXTHandlerlist*, OXTHandler*) ../../engine/src/exec.h:1265
    #3 0xc4d519 in OXTAsyncArgumentList ../../engine/src/async.cpp:928

SUMMARY: AddressSanitizer: dynamic-stack-buffer-overflow ../../../../src/libsanitizer/sanitizer_common/sanitizer_common_interceptors_memintrinsics.inc:87 in memset
'''

# Without allocator_may_return_null=1, the HyperCard import test's picture:
OUT_OF_MEMORY = '''==9331==ERROR: AddressSanitizer: out of memory: allocator is trying to allocate 0x14dc7bc0 bytes
    #0 0x7f3e9aef4b37 in malloc ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69
    #1 0x10a2c01 in OXTMemoryAllocate ../../libfoundation/src/foundation-core.cpp:126

SUMMARY: AddressSanitizer: out of memory ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69 in malloc
'''

WARNING_ONLY = '''==4242==WARNING: AddressSanitizer failed to allocate 0x14dc7bc0 bytes
'''

# What an engine with UndefinedBehaviorSanitizer wrote (January 2027), which
# goes on after each: the same place with other numbers, and another place
UNDEFINED_TWO = '''../../engine/src/util.cpp:1275:13: runtime error: left shift of negative value -2
    #0 0x56174dad7bb1 in OXTU_offset_points(OXTPoint*, unsigned int, short, short) ../../engine/src/util.cpp:1275
    #1 0x56174dad7bb1 in OXTGraphic::compute_minrect() ../../engine/src/graphic.cpp:1801

../../engine/src/hndlrlst.cpp:1021:8: runtime error: null pointer passed as argument 1, which is declared to never be null
    #0 0x56174dad8001 in OXTHandlerArray::sort() ../../engine/src/hndlrlst.cpp:1021

'''

UNDEFINED_AGAIN = '''../../engine/src/util.cpp:1275:13: runtime error: left shift of negative value -37
    #0 0x5572ab3d7bb1 in OXTU_offset_points(OXTPoint*, unsigned int, short, short) ../../engine/src/util.cpp:1275

'''

# Without a stack (print_stacktrace=0), at one place, of three kinds
UNDEFINED_KINDS = '''../../engine/src/line.cpp:412:20: runtime error: 40012.5 is outside the range of representable values of type 'short int'
../../engine/src/line.cpp:412:20: runtime error: nan is outside the range of representable values of type 'short int'
../../engine/src/line.cpp:412:31: runtime error: -3.2e+09 is outside the range of representable values of type 'int'
../../engine/src/line.cpp:412:9: runtime error: shift exponent 33 is too large for 32-bit type 'int'
'''


class Reports(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix='asan-reports-test-')
        self.addCleanup(shutil.rmtree, self.folder)

    def write(self, name, text):
        with open(os.path.join(self.folder, name), 'w', encoding='utf-8') as f:
            f.write(text)

    def run_main(self, folder=None):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = asan_reports.main([folder or self.folder])
        return status, out.getvalue()

    def test_a_report_is_known_by_its_error_and_the_first_function_of_ours(self):
        report = asan_reports.Report('asan.8035', USE_AFTER_FREE)
        self.assertTrue(report.is_error)
        self.assertEqual(report.kind, 'AddressSanitizer: heap-use-after-free in '
                                      'OXTBlock::GetRange(int&, int&) (../../engine/src/block.cpp:2247)')
        self.assertEqual(report.frames[0], '#0 0xc9b8e6 in OXTBlock::GetRange(int&, int&) ../../engine/src/block.cpp:2247')

    def test_the_sanitizers_frames_and_the_c_librarys_are_passed_over(self):
        report = asan_reports.Report('asan.1337', DYNAMIC_STACK_SHELL)
        self.assertEqual(report.kind, 'AddressSanitizer: dynamic-stack-buffer-overflow in '
                                      'OXTAsyncJobsShell (../../engine/src/async.cpp:1208)')

    def test_the_error_is_named_without_its_sizes(self):
        report = asan_reports.Report('asan.9331', OUT_OF_MEMORY)
        self.assertEqual(report.kind, 'AddressSanitizer: out of memory in '
                                      'OXTMemoryAllocate (../../libfoundation/src/foundation-core.cpp:126)')

    def test_reports_of_one_kind_are_listed_together(self):
        for name, text in (('asan.1337', DYNAMIC_STACK_SHELL), ('asan.1338', DYNAMIC_STACK_SHELL),
                           ('asan.1426', DYNAMIC_STACK_PROCESS), ('asan.8035', USE_AFTER_FREE)):
            self.write(name, text)
        kinds = asan_reports.group(asan_reports.read_reports(self.folder))
        self.assertEqual([len(v) for v in kinds.values()], [2, 1, 1])
        status, out = self.run_main()
        self.assertEqual(status, 1)
        self.assertIn('reported 4 error(s), of 3 kind(s)', out)
        self.assertIn('asan.1337, asan.1338', out)

    def test_undefined_behaviour_is_one_kind_for_each_line_of_the_source(self):
        self.write('ubsan.11', UNDEFINED_TWO)
        self.write('ubsan.12', UNDEFINED_AGAIN)
        status, out = self.run_main()
        self.assertEqual(status, 1)
        self.assertIn('reported 3 error(s), of 2 kind(s)', out)
        self.assertIn('**left shift of negative value N (../../engine/src/util.cpp:1275)** (2 report(s))', out)
        self.assertIn('ubsan.11, ubsan.12', out)
        # the first one's words and its stack, which ends where the next report begins
        reports = asan_reports.read_reports(self.folder)
        self.assertEqual(reports[0].frames[0], '../../engine/src/util.cpp:1275: left shift of negative value -2')
        self.assertEqual([f.split(' in ')[1].split('(')[0] for f in reports[0].frames[1:]],
                         ['OXTU_offset_points', 'OXTGraphic::compute_minrect'])
        self.assertEqual(len(reports[1].frames), 2)

    def test_the_numbers_in_its_words_make_no_other_kind_but_a_types_do(self):
        self.write('ubsan.13', UNDEFINED_KINDS)
        self.assertEqual(
            [k.rsplit(' (', 1)[0] for k in asan_reports.group(asan_reports.read_reports(self.folder))],
            ["N is outside the range of representable values of type 'short int'",
             "N is outside the range of representable values of type 'int'",
             "shift exponent N is too large for 32-bit type 'int'"])

    def test_a_file_can_have_reports_of_both_sanitizers(self):
        self.write('asan.14', UNDEFINED_AGAIN + USE_AFTER_FREE)
        kinds = list(asan_reports.group(asan_reports.read_reports(self.folder)))
        self.assertEqual(len(kinds), 2)
        self.assertIn('left shift', kinds[0])
        self.assertIn('heap-use-after-free', kinds[1])

    def test_a_report_that_every_engine_makes_does_not_name_every_file(self):
        for number in range(asan_reports.FILES_SHOWN + 5):
            self.write('ubsan.%d' % (1000 + number), UNDEFINED_AGAIN)
        status, out = self.run_main()
        self.assertEqual(status, 1)
        self.assertIn('ubsan.%d, and 5 more' % (1000 + asan_reports.FILES_SHOWN - 1), out)

    def test_a_warning_is_listed_but_not_counted(self):
        self.write('asan.4242', WARNING_ONLY)
        status, out = self.run_main()
        self.assertEqual(status, 0)
        self.assertIn('no error', out)
        self.assertIn('asan.4242', out)

    def test_no_folder_is_no_error(self):
        status, out = self.run_main(os.path.join(self.folder, 'none'))
        self.assertEqual(status, 0)
        self.assertIn('no error', out)

    def test_the_list_goes_into_the_jobs_summary(self):
        self.write('asan.8035', USE_AFTER_FREE)
        summary = os.path.join(self.folder, '..', os.path.basename(self.folder) + '-summary.md')
        self.addCleanup(lambda: os.path.exists(summary) and os.remove(summary))
        old = os.environ.get('GITHUB_STEP_SUMMARY')
        os.environ['GITHUB_STEP_SUMMARY'] = summary
        try:
            status, _ = self.run_main()
        finally:
            if old is None:
                del os.environ['GITHUB_STEP_SUMMARY']
            else:
                os.environ['GITHUB_STEP_SUMMARY'] = old
        self.assertEqual(status, 1)
        with open(summary, encoding='utf-8') as f:
            self.assertIn('heap-use-after-free in OXTBlock::GetRange', f.read())


# The steps run in bash on Linux (Windows' bash is WSL's, or Git's with
# Windows' find ahead of its own)
POSIX = unittest.skipUnless(os.name == 'posix' and shutil.which('bash'), 'the step runs in bash on Linux')

BROWSER_FILES = "Put the build's browser files where the build looks for them"
BUILD = 'Build the engines with the sanitizer'
COPY = "Put these engines in the build's bin folder"
TESTS = ('Engine tests', 'IDE tests', 'C++ tests')


class Workflow(unittest.TestCase):
    def setUp(self):
        with open(WORKFLOW, encoding='utf-8') as f:
            self.text = f.read()
        self.workflow = yaml.safe_load(self.text)
        # PyYAML reads the key "on" as True
        self.on = self.workflow.get('on', self.workflow.get(True))
        self.job = self.workflow['jobs']['asan']
        self.steps = {s['name']: s for s in self.job['steps']}
        # The job runs once for each of these
        self.sanitizers = {m['id']: m for m in self.job['strategy']['matrix']['include']}
        self.header = self.text.split('\nname:')[0]

    def test_it_runs_every_night_by_hand_and_on_a_change_to_itself(self):
        self.assertTrue(self.on['schedule'][0]['cron'])
        self.assertIn('workflow_dispatch', self.on)
        self.assertEqual(sorted(self.on['pull_request']['paths']),
                         ['.github/workflows/asan.yml', 'engine/test/script_language.h',
                          'engine/test/test_damaged_scripts.cpp', 'tools/ci/asan_reports.py',
                          'tools/ci/fuzz_script.py', 'tools/ci/random-*.livecodescript',
                          'tools/ci/random_*.py'])

    def test_it_may_read_other_runs_and_nothing_more(self):
        self.assertEqual(self.workflow['permissions'], {'contents': 'read'})
        self.assertEqual(self.job['permissions'], {'actions': 'read'})

    def test_the_engine_is_built_with_each_of_the_two_sanitizers(self):
        self.assertEqual(sorted(self.sanitizers), ['asan', 'ubsan'])
        # what one finds does not stop the other
        self.assertIs(self.job['strategy']['fail-fast'], False)
        for name, key in (('SANITIZE', 'sanitize'), ('SANITIZE_LINK', 'link'), ('SANITIZE_MARK', 'mark')):
            self.assertEqual(self.job['env'][name], '${{ matrix.%s }}' % key)
        build = self.steps[BUILD]['run']
        for part in (' standalone ', 'CFLAGS="$SANITIZE"', 'CXXFLAGS="$SANITIZE"',
                     'LDFLAGS="$SANITIZE_LINK"', 'LDFLAGS.host="$SANITIZE_LINK"', 'grep -c "$SANITIZE_MARK"'):
            self.assertIn(part, build)

    def test_asan_leaves_libffis_alloca_unchecked(self):
        asan = self.sanitizers['asan']
        for flag in ('-fsanitize=address', '-fno-omit-frame-pointer', '--param', 'asan-instrument-allocas=0'):
            self.assertIn(flag, asan['sanitize'].split())
        self.assertEqual((asan['link'], asan['mark']), ('-fsanitize=address', '__asan_init'))

    def test_ubsan_looks_at_numbers_with_a_fraction_too(self):
        ubsan = self.sanitizers['ubsan']
        for flag in ('-fsanitize=undefined', '-fsanitize=float-cast-overflow', '-fno-sanitize=vptr',
                     '-fno-omit-frame-pointer'):
            self.assertIn(flag, ubsan['sanitize'].split())
        # Nothing it looks at is left out but what needs RTTI
        self.assertEqual(ubsan['sanitize'].count('-fno-sanitize'), 1)
        self.assertEqual((ubsan['link'], ubsan['mark']), ('-fsanitize=undefined', '__ubsan_handle'))

    def test_what_ubsan_reports_is_written_down_wherever_it_happens(self):
        # An engine goes on after a report, so a step passes that has one: the
        # build's own tools and the tests each write theirs where the last
        # step finds them
        for name in (BUILD,) + TESTS:
            options = dict(o.split('=', 1) for o in self.steps[name]['env']['UBSAN_OPTIONS'].split(':'))
            self.assertEqual(options, {'print_stacktrace': '1', 'log_path': '${{ runner.temp }}/asan/ubsan'}, name)
        self.assertIn('mkdir -p "$RUNNER_TEMP/asan"', self.steps[BUILD]['run'])
        self.assertEqual(self.steps['Sum up the reports']['run'],
                         'python3 tools/ci/asan_reports.py "$RUNNER_TEMP/asan"')
        # The two tools end such a program instead, to keep what it was given
        import random_programs
        self.assertIn('halt_on_error=1', random_programs.UBSAN_OPTIONS.split(':'))
        for name in ('Damaged scripts for the script compiler', 'Random programs for the engine'):
            self.assertNotIn('UBSAN_OPTIONS', self.steps[name].get('env', {}), name)
        self.assertNotIn('UBSAN_OPTIONS', self.job['env'])

    def test_what_the_two_jobs_keep_has_two_names(self):
        names = [s['with']['name'] for s in self.job['steps'] if 'upload-artifact' in s.get('uses', '')]
        self.assertEqual(names, ['fuzz-script-findings-${{ matrix.id }}', 'random-programs-findings-${{ matrix.id }}',
                                 '${{ matrix.id }}-reports'])

    def test_the_tests_run_with_the_options_the_engine_needs(self):
        step = self.steps['Engine tests']
        options = dict(o.split('=', 1) for o in step['env']['ASAN_OPTIONS'].split(':'))
        for option in ('detect_leaks', 'detect_stack_use_after_return'):
            self.assertEqual(options[option], '0', option)
        self.assertEqual(options['allocator_may_return_null'], '1')
        self.assertEqual(options['verify_asan_link_order'], '0')
        self.assertTrue(options['log_path'].endswith('/asan/asan'))
        self.assertIn('--suite lcs --suite ext', step['run'])
        # those that need a screen too
        self.assertIn(' --xvfb ', step['run'])
        self.assertIn(' xvfb', self.steps['Install build tools and headers']['run'])

    def test_memory_must_be_freed_by_the_function_that_made_it(self):
        # Every place the tests reach frees memory as it was made, the
        # build's own tools (which the build runs with ASan) among them, so
        # neither the build nor the run turns ASan's check off
        for name in (BUILD, 'Engine tests'):
            self.assertNotIn('alloc_dealloc_mismatch', self.steps[name]['env']['ASAN_OPTIONS'], name)
        self.assertNotIn('alloc_dealloc_mismatch', self.header)

    def test_the_externals_the_tests_load_are_built_so_and_copied(self):
        externals = self.job['env']['ASAN_EXTERNALS'].split()
        self.assertEqual(sorted(externals), ['dbsqlite', 'external-mergjson', 'external-revdb', 'external-revpdfprinter',
                                             'external-revxml', 'external-revzip'])
        build = self.steps[BUILD]['run']
        self.assertIn('standalone server installer $ASAN_EXTERNALS ', build)
        # each target's file is the one the copy step looks for
        products = {}
        for gyp in ('mergjson/mergjson.gyp', 'revdb/revdb.gyp', 'revpdfprinter/revpdfprinter.gyp', 'revxml/revxml.gyp',
                    'revzip/revzip.gyp'):
            with open(os.path.join(ROOT, gyp), encoding='utf-8') as f:
                for target in ast.literal_eval(f.read())['targets']:
                    products[target['target_name']] = target.get('product_name', target['target_name'])
        copy = self.steps[COPY]['run']
        self.assertIn('file="${external#external-}.so"', copy)
        self.assertIn('[ "$external" != external-mergjson ] || file=mergJSON.so', copy)
        for external in externals:
            name = 'mergJSON' if external == 'external-mergjson' else external.replace('external-', '', 1)
            self.assertEqual(products[external], name, external)
        # a missing file, or one without the sanitizer, fails the step
        self.assertIn('the build made no $file', copy)
        self.assertIn('nm -D "$out/$file" | grep -c "$SANITIZE_MARK"', copy)

    def test_the_ides_own_tests_run_in_a_development_engine(self):
        # The target development, whose program is LiveCode-Community
        with open(os.path.join(ROOT, 'engine', 'engine.gyp'), encoding='utf-8') as f:
            products = {t['target_name']: t.get('product_name') for t in ast.literal_eval(f.read())['targets']}
        self.assertEqual(products['development'], 'LiveCode-Community')
        build = self.steps[BUILD]
        self.assertIn(' development ', build['run'])
        self.assertIn(' LiveCode-Community ', re.search(r'for engine in (.*); do', build['run']).group(1))
        self.assertIn('"$out"/LiveCode-Community linux-', self.steps[COPY]['run'])
        # Its first stack is made by the server engine of the same build, whose
        # handlers all end with an error without this
        self.assertIn('detect_stack_use_after_return=0', build['env']['ASAN_OPTIONS'].split(':'))
        # What Build (Linux) runs, with its list of known failures
        step = self.steps['IDE tests']
        for part in ('tools/ci/run_engine_tests.py --bin linux-"$ARCH"-bin --suite ide',
                     '--baseline tools/ci/ide-tests-baseline.txt'):
            self.assertIn(part, step['run'])
        # In the same way as the engine's tests, and whatever these did, as
        # long as there is an engine
        self.assertEqual(step['env'], self.steps['Engine tests']['env'])
        self.assertEqual(step['if'], "${{ !cancelled() && steps.%s.outcome == 'success' }}" % build['id'])
        names = [s['name'] for s in self.job['steps']]
        self.assertLess(names.index('IDE tests'), names.index('Sum up the reports'))
        # The runner's own limit ends a run that hangs, with its log, before
        # the step's does; and the log is kept
        limit = int(re.search(r'--timeout (\d+)', step['run']).group(1))
        self.assertLess(limit, 60 * step['timeout-minutes'])
        log = re.search(r'--log (\S+)', step['run']).group(1)
        self.assertIn(log, self.steps['Upload the reports']['with']['path'].split())

    def test_the_cpp_tests_run(self):
        # The program that gets the damaged scripts too, with all its tests
        # and from its own folder, as util/run-tests.pl does, and the script
        # language's own. Each runs whatever the one before it did
        build = self.steps[BUILD]
        self.assertIn(' test-kernel-standalone test-kernel-language ', build['run'])
        step = self.steps['C++ tests']
        self.assertEqual(step['run'].splitlines(), ['cd build-linux-"$ARCH"/livecode/out/Release',
                                                    'status=0',
                                                    './test-kernel-language || status=1',
                                                    './test-kernel-standalone || status=1',
                                                    './test-kernel-standalone --gtest_shuffle || status=1',
                                                    'exit "$status"'])
        self.assertEqual(step['env'], self.steps['Engine tests']['env'])
        self.assertEqual(step['if'], "${{ !cancelled() && steps.%s.outcome == 'success' }}" % build['id'])
        names = [s['name'] for s in self.job['steps']]
        self.assertLess(names.index('C++ tests'), names.index('Sum up the reports'))

    def test_the_script_compiler_gets_damaged_scripts(self):
        build = self.steps[BUILD]
        self.assertIn('$ASAN_EXTERNALS test-kernel-standalone ', build['run'])
        self.assertIn(' test-kernel-standalone test-kernel-language; do', build['run'])
        # (the C++ tests need googletest before the build is configured)
        names = [s['name'] for s in self.job['steps']]
        self.assertLess(names.index('Check out googletest'), names.index('Configure'))
        step = self.steps['Damaged scripts for the script compiler']
        self.assertIn('tools/ci/fuzz_script.py', step['run'])
        self.assertIn('out/Release/test-kernel-standalone', step['run'])
        # Whatever the tests before it did, as long as there is a program
        self.assertEqual(step['if'], "${{ !cancelled() && steps.%s.outcome == 'success' }}" % build['id'])
        upload = self.steps['Upload the damaged scripts that were found']
        self.assertEqual(upload['if'], '${{ !cancelled() }}')
        self.assertEqual(upload['with']['path'], '${{ runner.temp }}/fuzz-findings')
        self.assertIn('--out "$RUNNER_TEMP/fuzz-findings"', step['run'])
        # The test that it starts is there, and is one of the engine's
        import fuzz_script
        with open(os.path.join(ROOT, 'engine', 'test', 'test_damaged_scripts.cpp'), encoding='utf-8') as f:
            self.assertIn('TEST_F(%s, %s)' % tuple(fuzz_script.TEST.split('.')), f.read())
        with open(os.path.join(ROOT, 'engine', 'engine-sources.gypi'), encoding='utf-8') as f:
            self.assertIn("'test/test_damaged_scripts.cpp'", f.read())

    def test_the_engine_runs_random_programs(self):
        step = self.steps['Random programs for the engine']
        self.assertIn('tools/ci/random_programs.py linux-"$ARCH"-bin/standalone-community', step['run'])
        # Whatever the tests before it did, as long as there is an engine
        build = self.steps[BUILD]
        self.assertEqual(step['if'], "${{ !cancelled() && steps.%s.outcome == 'success' }}" % build['id'])
        # Every kind of program that there is, and the language for longer than the others
        import random_programs
        kinds = re.findall(r'(?m)^programs \w+ "\$[A-Z]+_MINUTES" (\w+)', step['run'])
        self.assertEqual(sorted(set(kinds)), sorted(random_programs.KINDS))
        self.assertEqual(sorted(step['env']), ['LANGUAGE_MINUTES', 'OTHER_MINUTES'])
        upload = self.steps['Upload the random programs that were found']
        self.assertEqual(upload['if'], '${{ !cancelled() }}')
        self.assertEqual(upload['with']['path'], '${{ runner.temp }}/random-findings')
        self.assertIn('--out "$RUNNER_TEMP/random-findings/$1"', step['run'])
        # The options that the tests have are what the tool sets by itself, and more
        for option in self.steps['Engine tests']['env']['ASAN_OPTIONS'].split(':'):
            if not option.startswith('log_path='):
                self.assertIn(option, random_programs.ASAN_OPTIONS.split(':'))

    @POSIX
    def test_a_kind_with_findings_does_not_stop_the_other_ones(self):
        step = self.steps['Random programs for the engine']
        with tempfile.TemporaryDirectory() as tmp:
            python = os.path.join(tmp, 'python3')
            with open(python, 'w') as f:
                f.write('#!/bin/sh\necho "$@" >> "%s/log"\ncase "$*" in *language*) exit 1;; esac\n' % tmp)
            os.chmod(python, 0o755)
            env = dict(os.environ, PATH=tmp + os.pathsep + os.environ['PATH'], ARCH='x86_64', RUNNER_TEMP=tmp,
                       LANGUAGE_MINUTES='3', OTHER_MINUTES='2')
            r = subprocess.run(['bash', '-e', '-o', 'pipefail', '-c', step['run']], env=env, cwd=tmp)
            self.assertEqual(r.returncode, 1)
            with open(os.path.join(tmp, 'log')) as f:
                calls = f.read().splitlines()
        self.assertEqual([call[call.index('--out'):].replace(tmp, 'TEMP') for call in calls],
                         ['--out TEMP/random-findings/language --minutes 3 --kind language',
                          '--out TEMP/random-findings/behaviors --minutes 2 --kind behaviors',
                          '--out TEMP/random-findings/files --minutes 2 --kind files',
                          '--out TEMP/random-findings/pictures --minutes 2 --kind pictures',
                          '--out TEMP/random-findings/objects --minutes 2 --kind objects',
                          '--out TEMP/random-findings/windows --minutes 2 --kind objects --xvfb'])

    def test_every_option_says_why_at_the_top(self):
        for word in ('asan-instrument-allocas=0', 'detect_stack_use_after_return=0',
                     'allocator_may_return_null=1', 'verify_asan_link_order=0', 'detect_leaks=0',
                     '-fsanitize=float-cast-overflow', '-fno-sanitize=vptr', 'print_stacktrace=1', 'halt_on_error=1'):
            self.assertIn(word, self.header)

    def test_the_prebuilt_libraries_never_go_into_the_linux_builds_cache(self):
        key = self.steps['Compute the prebuilt libraries cache key']['run']
        self.assertIn('key=prebuilt-asan-linux-', key)
        self.assertNotIn('focal', key)
        save = self.steps['Save prebuilt libraries to the cache']
        self.assertIn("github.ref == 'refs/heads/main'", save['if'])

    def test_the_build_takes_the_browsers_files_from_the_downloaded_build(self):
        # The lane's first run stopped on chrome-sandbox, and with empty
        # files in their place its second could not link the browser's
        # helper: the standalone target links libbrowser-cefprocess against
        # CEF and copies CEF's files (prebuilt/libcef.gyp), and the lane
        # builds and fetches no CEF. They come from the build it downloads.
        names = [s['name'] for s in self.job['steps']]
        order = ['Download the build', 'Unpack the build', BROWSER_FILES, 'Configure',
                 BUILD, COPY]
        self.assertEqual([n for n in names if n in order], order)
        self.assertIn('tar -xJf', self.steps['Unpack the build']['run'])
        # unpacked once
        self.assertNotIn('tar ', self.steps[COPY]['run'])

    def _browser_files(self):
        with open(os.path.join(ROOT, 'prebuilt', 'libcef.gyp'), encoding='utf-8') as f:
            wanted = re.findall(r"'lib/linux/<\(target_arch\)/CEF/([^']*)'", f.read())
        self.assertIn('chrome-sandbox', wanted)
        self.assertIn('libcef.so', wanted)
        self.assertIn('locales/en-US.pak', wanted)
        return wanted

    def _run_browser_files_step(self, root, leave_out=None):
        os.makedirs(os.path.join(root, 'prebuilt'))
        shutil.copy(os.path.join(ROOT, 'prebuilt', 'libcef.gyp'), os.path.join(root, 'prebuilt'))
        build = os.path.join(root, 'linux-x86_64-bin', 'Externals', 'CEF')
        for name in self._browser_files():
            if name == leave_out:
                continue
            os.makedirs(os.path.dirname(os.path.join(build, name)), exist_ok=True)
            with open(os.path.join(build, name), 'w', encoding='utf-8') as f:
                f.write(name)
        return subprocess.run(['bash', '--noprofile', '--norc', '-eo', 'pipefail', '-c',
                               self.steps[BROWSER_FILES]['run']],
                              cwd=root, env=dict(os.environ, ARCH='x86_64'), capture_output=True, text=True)

    @POSIX
    def test_every_browser_file_the_build_copies_is_linked_from_the_downloaded_build(self):
        with tempfile.TemporaryDirectory() as root:
            p = self._run_browser_files_step(root)
            self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
            for name in self._browser_files():
                linked = os.path.join(root, 'prebuilt', 'lib', 'linux', 'x86_64', 'CEF', name)
                # linked, not copied: CEF is most of a gigabyte
                self.assertTrue(os.path.samefile(
                    linked, os.path.join(root, 'linux-x86_64-bin', 'Externals', 'CEF', name)), name)

    @POSIX
    def test_a_browser_file_the_downloaded_build_lacks_fails_the_step_by_its_name(self):
        with tempfile.TemporaryDirectory() as root:
            p = self._run_browser_files_step(root, leave_out='locales/en-US.pak')
            self.assertNotEqual(p.returncode, 0)
            self.assertIn('::error::the build has no Externals/CEF/locales/en-US.pak', p.stdout)

    def test_the_engines_are_copied_into_the_bin_folder_not_linked(self):
        run = self.steps[COPY]['run']
        self.assertIn('cp "$out"/standalone-community "$out"/server-community "$out"/installer "$out"/LiveCode-Community linux-', run)
        self.assertIn('cp "$out/$file" linux-', run)
        self.assertNotIn('ln ', run)

    def test_every_engine_the_tests_start_is_built_here(self):
        # The tests come with this commit's engines. The one in the build that
        # is downloaded may be older: end-signals failed on such a server
        # engine, which still ended at the second of its hundred TERMs. A
        # server engine packs the test extensions too (run_engine_tests.py).
        # (In January 2027 the installer was the older one, and wrote the list
        # of its files as no script reads it any more.)
        named = {'server'}
        for folder, _, files in os.walk(os.path.join(ROOT, 'tests', 'lcs')):
            for name in files:
                if name.endswith('.livecodescript'):
                    with open(os.path.join(folder, name), encoding='utf-8') as f:
                        named.update(re.findall(r'\b(standalone|server|development|installer)-community\b', f.read()))
        self.assertIn('standalone', named)
        build = self.steps[BUILD]['run']
        looked_at = re.search(r'for engine in (.*); do', build).group(1).split()
        for engine in named:
            self.assertIn(' %s ' % engine, build)
            self.assertIn(engine + '-community', looked_at)
            self.assertIn('"$out"/%s-community ' % engine, self.steps[COPY]['run'])
        self.assertIn(' installer ', build)
        self.assertIn('installer', looked_at)
        self.assertIn('"$out"/installer ', self.steps[COPY]['run'])

    @POSIX
    def test_the_tests_extensions_are_compiled_with_this_commits_compiler(self):
        # lc-compile has the words of the engine's modules built in. The older
        # one of the downloaded build still took "place widget above" wrongly,
        # and the engine could not load the test's extension
        folder = tempfile.mkdtemp(prefix='asan-compiler-test-')
        self.addCleanup(shutil.rmtree, folder)
        out = os.path.join(folder, 'build-linux-x86_64', 'livecode', 'out', 'Release')
        there = os.path.join(folder, 'linux-x86_64-bin')
        for base, text in ((out, 'new'), (there, 'old')):
            os.makedirs(os.path.join(base, 'modules', 'lci'))
            for name in ('standalone-community', 'server-community', 'installer', 'LiveCode-Community', 'lc-compile',
                         os.path.join('modules', 'lci', 'com.livecode.widget.lci')):
                with open(os.path.join(base, name), 'w', encoding='utf-8') as f:
                    f.write(text)
        env = dict(os.environ, ARCH='x86_64', ASAN_EXTERNALS='', SANITIZE_MARK='x')
        p = subprocess.run(['bash', '-e', '-o', 'pipefail', '-c', self.steps[COPY]['run']], cwd=folder, env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding='utf-8')
        self.assertEqual(p.returncode, 0, p.stdout)
        for name in ('installer', 'lc-compile', os.path.join('modules', 'lci', 'com.livecode.widget.lci')):
            with open(os.path.join(there, name), encoding='utf-8') as f:
                self.assertEqual(f.read(), 'new', name)

    def test_at_night_the_commit_of_the_build_is_checked_out(self):
        # main is built once a night: what was merged since has tests that may
        # need an external or an extension that came with it. By hand and on a
        # pull request it is the commit that started the run (an empty ref).
        names = [s['name'] for s in self.job['steps']]
        self.assertEqual(names[:3], ['Find the build', "Limit git's fetches", 'Check out'])
        self.assertEqual(self.steps['Check out']['with']['ref'],
                         "${{ github.event_name == 'schedule' && steps.find.outputs.sha || '' }}")
        self.assertEqual(self.steps['Find the build']['id'], 'find')
        self.assertEqual(self.steps['Download the build']['with']['run-id'], '${{ steps.find.outputs.run_id }}')

    def _find_the_build(self, artifacts, gh='exec jq -r "$4" "$ANSWER"'):
        """Runs the step with a gh that answers with these artifacts: (exit
        status, what the step puts out, what it says)."""
        with tempfile.TemporaryDirectory() as root:
            answer, output = os.path.join(root, 'answer.json'), os.path.join(root, 'output')
            with open(answer, 'w', encoding='utf-8') as f:
                json.dump({'artifacts': artifacts}, f)
            with open(os.path.join(root, 'gh'), 'w', encoding='utf-8') as f:
                f.write('#!/bin/bash\n[ "$1 $3" = "api --jq" ] || exit 9\n%s\n' % gh)
            os.chmod(os.path.join(root, 'gh'), 0o755)
            open(output, 'w').close()
            env = dict(os.environ, PATH=root + os.pathsep + os.environ['PATH'], ANSWER=answer, GITHUB_OUTPUT=output,
                       GITHUB_STEP_SUMMARY=os.path.join(root, 'summary'), GITHUB_SERVER_URL='https://github.com',
                       GH_REPO='o/n')
            p = subprocess.run(['bash', '--noprofile', '--norc', '-eo', 'pipefail', '-c',
                                self.steps['Find the build']['run']],
                               cwd=root, env=env, capture_output=True, text=True)
            with open(output, encoding='utf-8') as f:
                return p.returncode, dict(line.split('=', 1) for line in f.read().splitlines()), p.stdout + p.stderr

    @staticmethod
    def _artifact(run, created, branch='main', repository=1, expired=False):
        return {'expired': expired, 'created_at': created,
                'workflow_run': {'id': run, 'head_sha': 'c%d' % run, 'head_branch': branch,
                                 'repository_id': 1, 'head_repository_id': repository}}

    @POSIX
    @unittest.skipUnless(shutil.which('jq'), "stands in for gh's --jq")
    def test_the_build_is_mains_newest_that_is_still_there(self):
        status, output, said = self._find_the_build([
            self._artifact(1, '2026-12-25T06:40:00Z'),
            self._artifact(3, '2026-12-26T06:40:00Z'),
            self._artifact(2, '2026-12-25T20:40:00Z'),
            self._artifact(4, '2026-12-26T09:00:00Z', branch='claude/a-change'),
            self._artifact(5, '2026-12-26T09:10:00Z', repository=2),
            self._artifact(6, '2026-12-26T09:20:00Z', expired=True)])
        self.assertEqual(status, 0, said)
        self.assertEqual(output, {'run_id': '3', 'sha': 'c3'})
        self.assertIn('[run 3](https://github.com/o/n/actions/runs/3), made from c3.', said)

    @POSIX
    @unittest.skipUnless(shutil.which('jq'), "stands in for gh's --jq")
    def test_no_build_of_main_fails_the_step_and_says_so(self):
        for artifacts in ([], [self._artifact(4, '2026-12-26T09:00:00Z', branch='claude/a-change')]):
            status, output, said = self._find_the_build(artifacts)
            self.assertEqual((status, output), (1, {}), said)
            self.assertIn('::error::there is no OXT-Beyond-linux-x86_64-bin of main', said)

    @POSIX
    def test_no_answer_from_github_fails_the_step(self):
        status, output, said = self._find_the_build([], gh='echo "HTTP 503" >&2; exit 1')
        self.assertEqual((status, output), (1, {}), said)
        self.assertIn('HTTP 503', said)
        self.assertNotIn('there is no OXT-Beyond', said)

    def test_the_reports_are_summed_up_and_kept_whatever_the_tests_did(self):
        for name in ('Sum up the reports', 'Upload the reports'):
            self.assertEqual(self.steps[name]['if'], '${{ !cancelled() }}')
        self.assertIn('asan_reports.py', self.steps['Sum up the reports']['run'])


if __name__ == '__main__':
    unittest.main()
