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

"""tools/ci/foundation_tests.py: the files it compiles are the ones gyp
compiles for Linux, its reading of gyp's conditions and list filters, which
lines of a run are a sanitizer's report, and the workflow that runs it.
Nothing is compiled here (foundation-tests.yml does that), so this runs on
every platform the CI checks run on.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import sys
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import foundation_tests  # noqa: E402

import yaml  # noqa: E402

WORKFLOW = os.path.join(REPO, '.github', 'workflows', 'foundation-tests.yml')

# A run of the test program on the code before the overflow fixes
# (shortened): every test passes, and UBSan reports
RUN_WITH_REPORTS = '''[==========] Running 89 tests from 9 test suites.
[ RUN      ] hash.integer
libfoundation/src/foundation-hash.h:72:43: runtime error: negation of -2147483648 cannot be represented in type 'int'; cast to an unsigned type to negate this value to itself
[       OK ] hash.integer (0 ms)
[ RUN      ] name.index_equal_string
libfoundation/src/foundation-name.cpp:151:17: runtime error: negation of -2147483648 cannot be represented in type 'int'; cast to an unsigned type to negate this value to itself
[       OK ] name.index_equal_string (1 ms)
[==========] 89 tests from 9 test suites ran. (412 ms total)
[  PASSED  ] 89 tests.
'''

# A run that AddressSanitizer stops (the first, unpushed, fix of the name
# overflow wrote past the end of its buffer)
RUN_STOPPED = '''[ RUN      ] name.index_equal_string
AddressSanitizer:DEADLYSIGNAL
=================================================================
==6418==ERROR: AddressSanitizer: SEGV on unknown address 0x7fba2c66d45f (pc 0x55982031b17c bp 0x7fff93fac110 sp 0x7fff93fac0b0 T0)
==6418==The signal is caused by a WRITE memory access.
SUMMARY: AddressSanitizer: SEGV libfoundation/src/foundation-name.cpp:183 in __OXTNameIndexToNativeChars
==6418==ABORTING
'''

RUN_WITH_FAILURES = '''[==========] 89 tests from 9 test suites ran. (400 ms total)
[  PASSED  ] 87 tests.
[  FAILED  ] 2 tests, listed below:
[  FAILED  ] string.find
[  FAILED  ] name.index_every_length
'''


class RealGyp(unittest.TestCase):
    """The lists as libfoundation.gyp gives them for Linux today."""

    @classmethod
    def setUpClass(cls):
        variables = foundation_tests.linux_variables('x86_64')
        (cls.sources, cls.defines, cls.generated, cls.left_out,
         cls.files_left_out) = foundation_tests.foundation_build(variables)

    def test_the_linux_files_are_in_and_the_others_out(self):
        for source in ('src/foundation-string.cpp', 'src/foundation-name.cpp',
                       'src/system-file-posix.cpp', 'src/foundation-objc-dummy.cpp'):
            self.assertIn(source, self.sources)
        for source in ('src/system-file-w32.cpp', 'src/foundation-cf.cpp', 'src/foundation-objc.mm',
                       'src/foundation-ffi-js.cpp', 'include/foundation.h', 'src/foundation-private.h',
                       'src/system-library-linux.hpp', 'src/foundation-string-native.cpp.h'):
            self.assertNotIn(source, self.sources)

    def test_every_file_is_there(self):
        for source in self.sources:
            self.assertTrue(os.path.isfile(os.path.join(REPO, 'libfoundation', source)), source)
        tests, includes = foundation_tests.foundation_tests()
        self.assertIn('test/test_name.cpp', tests)
        for source in tests:
            self.assertTrue(os.path.isfile(os.path.join(REPO, 'libfoundation', source)), source)
        sources, includes, defines = foundation_tests.cpptest_build()
        self.assertIn('googletest/googletest/src/gtest-all.cc', sources)
        for source in sources:
            if not source.startswith('googletest/'):   # a submodule, checked out by the workflow
                self.assertTrue(os.path.isfile(os.path.join(REPO, 'libcpptest', source)), source)
        self.assertIn('GTEST_HAS_RTTI=0', defines)

    def test_what_is_left_out_is_named(self):
        # A new generated source or define fails here, so that someone
        # decides what the sanitizer build does with it
        self.assertEqual(sorted(self.generated), sorted(foundation_tests.GENERATED))
        self.assertEqual(self.left_out, ['TARGET_SUPPORTS_JAVA'])
        self.assertNotIn('TARGET_SUPPORTS_JAVA', self.defines)

    def test_the_files_of_the_java_bridge_go_with_its_define(self):
        # They include jni.h, which a runner without a JDK does not have:
        # the files that start Java stopped the lane when they were new
        self.assertEqual(sorted(self.files_left_out),
                         ['src/foundation-java-jvm-linux.cpp', 'src/foundation-java-jvm.cpp'])
        for source in self.files_left_out:
            self.assertNotIn(source, self.sources)
        # The files that say "no Java here" without the define stay
        for source in ('src/foundation-java.cpp', 'src/foundation-java-private.cpp'):
            self.assertIn(source, self.sources)

    def test_no_file_that_is_compiled_needs_a_jdk(self):
        # What a file includes outside of every #if is there in this build too
        for source in self.sources:
            with open(os.path.join(REPO, 'libfoundation', source), encoding='utf-8') as f:
                text = f.read()
            depth = 0
            for line in text.splitlines():
                word = line.replace(' ', '')
                if word.startswith('#if'):
                    depth += 1
                elif word.startswith('#endif'):
                    depth -= 1
                elif depth == 0:
                    self.assertFalse(word.startswith(('#include<jni.h>', '#include"foundation-java-machine.h"')),
                                     source)

    def test_the_build_flags_are_the_linux_debug_builds(self):
        cflags, cflags_cc, cflags_c, defines = foundation_tests.linux_flags(foundation_tests.linux_variables('x86_64'))
        for define in ('TARGET_PLATFORM_LINUX', 'TARGET_PLATFORM_POSIX', 'LINUX', '_LINUX', '_DEBUG'):
            self.assertIn(define, defines)
        for define in ('NDEBUG', '_RELEASE', '_SERVER'):
            self.assertNotIn(define, defines)
        for flag in ('-fPIC', '-fno-strict-aliasing', '-O0'):
            self.assertIn(flag, cflags)
        self.assertNotIn('-fsigned-char', cflags)
        for flag in ('-fno-exceptions', '-fno-rtti'):
            self.assertIn(flag, cflags_cc)
        self.assertFalse([f for f in cflags + cflags_cc + cflags_c if '<(' in f])

    def test_arm64_makes_char_signed_as_the_build_does(self):
        cflags = foundation_tests.linux_flags(foundation_tests.linux_variables('aarch64'))[0]
        self.assertIn('-fsigned-char', cflags)

    def test_only_arm64_looks_for_no_use_after_a_return(self):
        self.assertEqual(foundation_tests.asan_options('x86_64'),
                         'detect_leaks=0:allocator_may_return_null=1')
        self.assertEqual(foundation_tests.asan_options('aarch64'),
                         'detect_leaks=0:allocator_may_return_null=1:detect_stack_use_after_return=0')

    def test_the_sources_option_lists_and_builds_nothing(self):
        import contextlib
        import io
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(foundation_tests.main(['--sources', '--build', os.devnull]), 0)
        listed = out.getvalue().split()
        self.assertIn('libfoundation/src/foundation-name.cpp', listed)
        self.assertIn('libfoundation/test/test_name.cpp', listed)
        self.assertIn('libcpptest/src/gtest_main.cpp', listed)


class Arguments(unittest.TestCase):
    def test_a_relative_build_folder_is_made_absolute(self):
        # The test program runs with the build folder as its working
        # folder: from there, the relative path the workflow gives named a
        # program that was not there (the lane's first run in CI)
        args = foundation_tests.parse_args(['--build', 'build-foundation-tests'])
        self.assertTrue(os.path.isabs(args.build))
        self.assertEqual(args.build, os.path.abspath('build-foundation-tests'))

    def test_the_default_build_folder_is_in_the_checkout(self):
        self.assertEqual(foundation_tests.parse_args([]).build, os.path.join(REPO, 'build-foundation-tests'))


class Conditions(unittest.TestCase):
    """gyp's conditions and list filters, as gyp's input.py applies them."""

    VARIABLES = {'OS': 'linux', 'host_os': 'linux'}

    def test_a_condition_and_its_else(self):
        target = {
            'sources': ['a.cpp', 'b.cpp'],
            'conditions': [
                ['OS == "linux"', {'sources': ['c.cpp']}, {'sources': ['d.cpp']}],
                ['OS == "win"', {'sources': ['e.cpp']}, {'sources!': ['b.cpp']}],
                ['OS == "mac"', {'sources': ['f.cpp']}],
            ],
        }
        sources, defines = foundation_tests.target_lists(target, self.VARIABLES)
        self.assertEqual(sources, ['a.cpp', 'c.cpp'])

    def test_filters_in_order(self):
        target = {
            'sources': ['x-w32.cpp', 'x-posix.cpp', 'y-w32.cpp', 'z.cpp'],
            'conditions': [
                ['OS != "win"', {'sources/': [['exclude', '-w32\\.cpp$']]},
                 {'sources/': [['exclude', '-posix\\.cpp$']]}],
                ['host_os == "linux"', {'sources/': [['include', '^y-']]}],
            ],
        }
        sources, defines = foundation_tests.target_lists(target, self.VARIABLES)
        # the later include takes y-w32.cpp back, as in gyp
        self.assertEqual(sources, ['x-posix.cpp', 'y-w32.cpp', 'z.cpp'])

    def test_defaults_and_target_conditions_apply_too(self):
        target = {
            'sources': ['a.cpp', 'a_osx.cpp', 'js.cpp'],
            'defines': ['ONE'],
            'target_conditions': [['toolset_os != "emscripten"', {'sources!': ['js.cpp'], 'defines': ['TWO']}]],
        }
        defaults = [['OS != "mac"', {'sources/': [['exclude', '_osx\\.(cpp|mm)$']]}]]
        variables = dict(self.VARIABLES, toolset_os='linux')
        sources, defines = foundation_tests.target_lists(target, variables, defaults)
        self.assertEqual(sources, ['a.cpp'])
        self.assertEqual(defines, ['ONE', 'TWO'])

    def test_the_files_that_come_with_a_define(self):
        target = {
            'sources': ['a.cpp'],
            'defines': ['ONE'],
            'conditions': [
                ['OS == "linux"', {'defines': ['TWO', 'THREE'], 'sources': ['b.cpp', 'c.h']}],
                ['OS == "linux"', {'defines': ['FOUR'], 'sources': ['d.cpp']}],
                ['OS == "linux"', {'sources': ['e.cpp']}],
                ['OS == "win"', {'defines': ['TWO'], 'sources': ['f.cpp']}],
            ],
        }
        self.assertEqual(foundation_tests.given_with(target, ['TWO'], self.VARIABLES), ['b.cpp', 'c.h'])
        self.assertEqual(foundation_tests.given_with(target, ['TWO', 'FOUR'], self.VARIABLES),
                         ['b.cpp', 'c.h', 'd.cpp'])
        # The target's own list does not belong to its own define alone
        self.assertEqual(foundation_tests.given_with(target, ['ONE'], self.VARIABLES), [])
        self.assertEqual(foundation_tests.given_with(target, [], self.VARIABLES), [])

    def test_a_variable_it_does_not_know_is_refused(self):
        target = {'sources': ['a.cpp'], 'conditions': [['use_frobnicator == 1', {'sources': ['b.cpp']}]]}
        with self.assertRaises(foundation_tests.GypError):
            foundation_tests.target_lists(target, self.VARIABLES)

    def test_a_filter_that_is_neither_exclude_nor_include_is_refused(self):
        target = {'sources': ['a.cpp'], 'sources/': [['drop', 'a']]}
        with self.assertRaises(foundation_tests.GypError):
            foundation_tests.target_lists(target, self.VARIABLES)

    def test_a_condition_cannot_reach_pythons_builtins(self):
        target = {'sources': ['a.cpp'], 'conditions': [['open("x")', {'sources': ['b.cpp']}]]}
        with self.assertRaises(Exception):
            foundation_tests.target_lists(target, self.VARIABLES)


class Output(unittest.TestCase):
    def test_ubsan_reports_count_in_a_run_that_passed(self):
        reports = foundation_tests.sanitizer_reports(RUN_WITH_REPORTS)
        self.assertEqual(len(reports), 2)
        self.assertTrue(all('runtime error: negation' in r for r in reports))
        self.assertEqual(foundation_tests.test_counts(RUN_WITH_REPORTS), (89, 0))

    def test_an_address_sanitizer_report_counts_once(self):
        reports = foundation_tests.sanitizer_reports(RUN_STOPPED)
        self.assertEqual(reports, ['==6418==ERROR: AddressSanitizer: SEGV on unknown address 0x7fba2c66d45f '
                                   '(pc 0x55982031b17c bp 0x7fff93fac110 sp 0x7fff93fac0b0 T0)'])
        self.assertEqual(foundation_tests.test_counts(RUN_STOPPED), (None, 0))

    def test_failed_tests_are_counted(self):
        self.assertEqual(foundation_tests.test_counts(RUN_WITH_FAILURES), (87, 2))
        self.assertEqual(foundation_tests.sanitizer_reports(RUN_WITH_FAILURES), [])

    def test_a_cast_out_of_range_is_a_report(self):
        # -fsanitize=undefined leaves float-cast-overflow out; the number
        # hash's cast of a negative double to hash_t was one, and arm64
        # answered it otherwise than x86-64
        self.assertIn('-fsanitize=float-cast-overflow', foundation_tests.SANITIZE)
        line = ("foundation-hash.h:98:48: runtime error: -1.07374e+09 is outside "
                "the range of representable values of type 'unsigned int'")
        self.assertEqual(foundation_tests.sanitizer_reports(line + '\n'), [line])


class Workflow(unittest.TestCase):
    def setUp(self):
        with open(WORKFLOW, encoding='utf-8') as f:
            self.text = f.read()
        self.doc = yaml.safe_load(self.text)

    def test_it_starts_on_a_change_to_what_the_script_reads(self):
        on = self.doc[True]   # PyYAML reads the key "on" as True
        for event in ('push', 'pull_request'):
            paths = on[event]['paths']
            for path in ('libfoundation/**', 'libcpptest/**', 'config/exclusions.gypi',
                         'config/linux-settings.gypi', 'tools/ci/foundation_tests.py',
                         '.github/workflows/foundation-tests.yml'):
                self.assertIn(path, paths, event)
        # every gyp file the script reads is one of them
        for path in (foundation_tests.FOUNDATION_GYP, foundation_tests.CPPTEST_GYP,
                     foundation_tests.EXCLUSIONS_GYPI, foundation_tests.LINUX_GYPI):
            rel = os.path.relpath(path, REPO).replace(os.sep, '/')
            self.assertTrue(any(rel == p or (p.endswith('/**') and rel.startswith(p[:-2]))
                                for p in on['pull_request']['paths']), rel)

    def test_it_checks_out_googletest_and_runs_the_script(self):
        steps = self.doc['jobs']['tests']['steps']
        runs = '\n'.join(step.get('run') or '' for step in steps)
        self.assertIn('git submodule update --init libcpptest/googletest', runs)
        self.assertIn('python3 tools/ci/foundation_tests.py', runs)
        self.assertEqual(self.doc['permissions'], {'contents': 'read'})

    def test_both_architectures(self):
        matrix = self.doc['jobs']['tests']['strategy']['matrix']['include']
        self.assertEqual(sorted(m['arch'] for m in matrix), ['arm64', 'x86_64'])


if __name__ == '__main__':
    unittest.main()


class MinimalIcuData(unittest.TestCase):
    """The engine ships only the ICU data prebuilt/rsrc/icudata-minimal-list.txt
    keeps, and this suite runs on the system's whole ICU, so it cannot see a
    file the list leaves out. Since ICU 70 the emoji properties
    (Extended_Pictographic and the rest) are in their own file, uemoji.icu:
    without it u_hasBinaryProperty answers false for every emoji, and a ZWJ
    emoji sequence was several chars in the engine while the tests here said
    one (pull request 746)."""

    EMOJI_PROPERTIES = ('UCHAR_EMOJI', 'UCHAR_EMOJI_PRESENTATION',
                        'UCHAR_EMOJI_MODIFIER', 'UCHAR_EMOJI_MODIFIER_BASE',
                        'UCHAR_EMOJI_COMPONENT', 'UCHAR_EXTENDED_PICTOGRAPHIC',
                        'UCHAR_BASIC_EMOJI', 'UCHAR_RGI_EMOJI')

    def test_emoji_properties_have_their_data(self):
        users = []
        for top in ('libfoundation', 'engine', 'libscript', 'libgraphics'):
            for root, _dirs, files in os.walk(os.path.join(REPO, top)):
                for name in files:
                    if not name.endswith(('.cpp', '.c', '.h', '.mm')):
                        continue
                    path = os.path.join(root, name)
                    with open(path, encoding='latin-1') as handle:
                        text = handle.read()
                    if any(p + ')' in text or p + ' ' in text or p + ',' in text
                           for p in self.EMOJI_PROPERTIES):
                        users.append(os.path.relpath(path, REPO))
        self.assertIn(os.path.join('libfoundation', 'src', 'foundation-unicode.cpp'),
                      users, 'the scan no longer finds the use it was written for')
        with open(os.path.join(REPO, 'prebuilt', 'rsrc', 'icudata-minimal-list.txt'),
                  encoding='latin-1') as handle:
            kept = handle.read().split()
        self.assertIn('uemoji.icu', kept,
                      'these use an emoji property of ICU: %s' % ', '.join(users))
