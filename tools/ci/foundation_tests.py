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

"""libFoundation's own C++ tests (libfoundation/test, on googletest through
libcpptest), built and run under AddressSanitizer and
UndefinedBehaviorSanitizer, on Linux.

Why: libFoundation is the layer under every string, name, array and number
of the engine; built with the sanitizers, its tests found two signed
overflows in it on 5 December 2026 (the smallest integer negated, in
OXTHashInt and in __OXTNameIndexToNativeChars), which a plain run of the same
tests passes. The builds make that plain run (the "check" target, their
"C++ unit tests" steps).

  python3 tools/ci/foundation_tests.py [--build DIR] [--cxx CXX] [--cc CC]
      [--jobs N] [--sources]

The sources are libfoundation.gyp's for Linux: its "sources", with its own
conditions and config/exclusions.gypi's evaluated as gyp evaluates them for
OS "linux". The tests are its module_test_sources, and the test program's
main and googletest are libcpptest.gyp's. The flags are the Linux build's
(config/linux-settings.gypi with its Debug configuration, so that
libFoundation's own assertions are on), with the sanitizers added. The
system's ICU, libffi and zlib stand in for the ones the build makes
(prebuilt/, thirdparty/), so the ICU under the tests is the system's, not
the one the engine ships. Left out: what gyp generates (the minimal ICU
data, whose place the system ICU's own data takes, and the JVM stubs) and
the Java bridge that needs those stubs (TARGET_SUPPORTS_JAVA with the files
that are compiled only for it: they need a JDK's headers too, and no test
reaches them).

A run fails when a test fails, when the test program ends with a status
other than 0, or when a sanitizer reports anything, even in a test that
passed (UBSan goes on after a report, so that one run shows them all).
Leaks are not counted: the tests do not free what they make. On arm64 a use of
a function's variables after its return is not looked for (asan_options says
why); x86-64 looks for it. --sources
prints the files that would be compiled and builds nothing. The build
folder (build-foundation-tests in the checkout unless --build says
otherwise) keeps the objects, the test program and its output
(test-libFoundation.log). Exit status 0 when every test passes and nothing
is reported, 1 when not (a compile or link error included), 2 when the
check cannot run (no compiler, no googletest checkout, no ICU, libffi or
zlib headers). Only the Python 3 standard library is used.
"""

import argparse
import ast
import concurrent.futures
import os
import platform
import re
import shutil
import subprocess
import sys

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))
FOUNDATION_GYP = os.path.join(REPO, 'libfoundation', 'libfoundation.gyp')
CPPTEST_GYP = os.path.join(REPO, 'libcpptest', 'libcpptest.gyp')
EXCLUSIONS_GYPI = os.path.join(REPO, 'config', 'exclusions.gypi')
LINUX_GYPI = os.path.join(REPO, 'config', 'linux-settings.gypi')

# The sources gyp generates, which this leaves out (see the docstring);
# tools/ci/tests/test_foundation_tests.py fails when another appears, so
# that someone decides what to do with it
GENERATED = (
    '<(SHARED_INTERMEDIATE_DIR)/src/icudata-minimal.cpp',
    '<(INTERMEDIATE_DIR)/src/libfoundationjvm.stubs.cpp',
)

# Defines that gyp's conditions give libFoundation and that this leaves
# out, with why
LEFT_OUT_DEFINES = {
    'TARGET_SUPPORTS_JAVA': 'the Java bridge needs a JDK and the JVM stubs gyp generates',
}

# What prebuilt/libicu.gyp gives every target that uses ICU, bar
# U_STATIC_IMPLEMENTATION (the build links a static ICU, this the
# system's shared one): UChar as the engine's unichar_t
ICU_DEFINES = ['UCHAR_TYPE=uint16_t']

SANITIZE = ['-fsanitize=address,undefined',
            # -fsanitize=vptr needs RTTI, which the build turns off
            '-fno-sanitize=vptr',
            # A double made an integer it does not fit (a negative one made
            # unsigned, a NaN): -fsanitize=undefined leaves this check out.
            # x86-64 and arm64 give different answers to it, and the number
            # hash's gave arm64 a test that failed in half its runs.
            '-fsanitize=float-cast-overflow',
            '-fno-omit-frame-pointer']

LIBRARIES = ['-licui18n', '-licuuc', '-licudata', '-lffi', '-lz', '-lpthread', '-ldl']

# The system headers the build needs, with the package that has them on
# Ubuntu (for the message when one is missing)
HEADERS = (
    ('unicode/uvernum.h', 'libicu-dev'),
    ('ffi.h', 'libffi-dev'),
    ('zlib.h', 'zlib1g-dev'),
)

# One line of a sanitizer's report: UBSan's "file:line:col: runtime
# error: ..." and the first line of an AddressSanitizer report
REPORT = re.compile(r'runtime error: |^==\d+==ERROR: AddressSanitizer', re.M)

RUN_TIMEOUT = 900


class GypError(Exception):
    pass


def read_gyp(path):
    """A .gyp or .gypi file, which is a Python literal (as gyp reads it)."""
    with open(path, encoding='utf-8') as f:
        return ast.literal_eval(f.read())


def asan_options(machine=None):
    """What AddressSanitizer is told when the tests run on such a processor."""
    # (A request for more memory than there can be fails, as it does without it:
    # the tests look at what comes of that.)
    options = ['detect_leaks=0', 'allocator_may_return_null=1']
    # A function's variables are on a frame of their own, so that a use after
    # its return is seen. The code that GCC 13 makes for arm64 never gives such
    # a frame back: after some thousand calls there is none left, nothing is
    # seen any more, and each call still looks at all of them for a free one,
    # which made the tests take a hundred times as long.
    if (machine or platform.machine()) in ('aarch64', 'arm64'):
        options.append('detect_stack_use_after_return=0')
    return ':'.join(options)


def linux_variables(machine=None):
    """The variables gyp gives a Linux build's conditions (config.py; the
    late ones, _toolset and toolset_os, for target_conditions)."""
    machine = machine or platform.machine()
    arch = {'x86_64': 'x86_64', 'aarch64': 'arm64', 'arm64': 'arm64',
            'i686': 'x86', 'i386': 'x86'}.get(machine, machine)
    return {
        'OS': 'linux',
        'host_os': 'linux',
        'toolset_os': 'linux',
        '_toolset': 'target',
        'target_arch': arch,
        'mobile': 0,
        'server_mode': 0,
        'silence_warnings': 0,
    }


def holds(test, variables):
    """Whether a gyp condition holds: gyp evaluates it as a Python
    expression over its variables, and so does this. A variable this does
    not know is refused, never guessed."""
    try:
        return bool(eval(test, {'__builtins__': {}}, dict(variables)))
    except NameError as e:
        raise GypError('a gyp condition asks for a variable this script does not give: %s (%r)' % (e, test))


def chosen(conditions, variables):
    """The dictionaries of a gyp conditions list that apply: each
    condition's own when its test holds, its else (a third item) when not."""
    out = []
    for condition in conditions or []:
        if holds(condition[0], variables):
            out.append(condition[1])
        elif len(condition) > 2:
            out.append(condition[2])
    return out


def apply_filters(items, merged):
    """gyp's list filters on a merged list (ProcessListFiltersInDict in
    gyp/pylib/gyp/input.py): "name!" items are taken out, then each
    ['exclude', regex] or ['include', regex] of "name/" in turn decides
    for the items it matches; what is not excluded stays."""
    actions = [None] * len(items)
    for item in merged.get('!', []):
        for i, value in enumerate(items):
            if value == item:
                actions[i] = 'exclude'
    for action, pattern in merged.get('/', []):
        if action not in ('exclude', 'include'):
            raise GypError('a list filter that is neither exclude nor include: %r' % action)
        rx = re.compile(pattern)
        for i, value in enumerate(items):
            if actions[i] != action and rx.search(value):
                actions[i] = action
    return [value for value, action in zip(items, actions) if action != 'exclude']


def merged_key(dicts, key):
    """A list key of a target and the condition dictionaries that apply to
    it, merged as gyp merges them: the list, its "!" items and its "/"
    filters."""
    out = {'': [], '!': [], '/': []}
    for d in dicts:
        for suffix in out:
            out[suffix] += d.get(key + suffix, [])
    return out


def target_lists(target, variables, defaults_conditions=()):
    """A target's sources and defines for these variables: the target's
    own, with the conditions that apply merged in (config/exclusions.gypi's
    target_defaults first, as gyp merges them, then the target's conditions
    and its target_conditions)."""
    dicts = [target]
    dicts += chosen(defaults_conditions, variables)
    dicts += chosen(target.get('conditions'), variables)
    dicts += chosen(target.get('target_conditions'), variables)
    sources = merged_key(dicts, 'sources')
    defines = merged_key(dicts, 'defines')
    return (apply_filters(sources[''], sources),
            apply_filters(defines[''], defines))


def given_with(target, names, variables):
    """The sources that the conditions of a target give together with one of
    these defines: the files that are there for it alone, in no build
    without it."""
    out = []
    for given in chosen(target.get('conditions'), variables):
        if any(name in given.get('defines', []) for name in names):
            out += given.get('sources', [])
    return out


def find_target(gyp, name):
    for target in gyp.get('targets', []):
        if target.get('target_name') == name:
            return target
    raise GypError('no target %r' % name)


def compiled(sources):
    """The sources that are compiled (not the headers that gyp lists)."""
    return [s for s in sources if s.endswith(('.c', '.cc', '.cpp', '.mm', '.m'))]


def foundation_build(variables=None):
    """What libFoundation's Linux build compiles: (sources, defines,
    generated sources left out, defines left out, the sources left out with
    those defines), the paths relative to libfoundation/."""
    variables = variables or linux_variables()
    gyp = read_gyp(FOUNDATION_GYP)
    exclusions = read_gyp(EXCLUSIONS_GYPI)['target_defaults'].get('conditions', [])
    target = find_target(gyp, 'libFoundation')
    sources, defines = target_lists(target, variables, exclusions)
    sources = compiled(sources)
    generated = [s for s in sources if s.startswith('<')]
    sources = [s for s in sources if not s.startswith('<')]
    unknown = [s for s in generated if s not in GENERATED]
    if unknown:
        raise GypError('libfoundation.gyp generates a source this script does not know: %s' % ', '.join(unknown))
    left_out = [d for d in defines if d in LEFT_OUT_DEFINES]
    defines = [d for d in defines if d not in LEFT_OUT_DEFINES]
    with_them = given_with(target, left_out, variables)
    files_left_out = [s for s in sources if s in with_them]
    sources = [s for s in sources if s not in with_them]
    for source in sources:
        if source.endswith(('.mm', '.m')):
            raise GypError('an Objective-C source in the Linux list: %s' % source)
    return sources, defines, generated, left_out, files_left_out


def foundation_tests():
    """libfoundation.gyp's test sources and include folders (its
    module_test_sources and module_test_include_dirs)."""
    variables = read_gyp(FOUNDATION_GYP)['variables']
    return variables['module_test_sources'], variables['module_test_include_dirs']


def cpptest_build():
    """libcpptest's sources, include folders and defines (its gyp target),
    relative to libcpptest/."""
    target = find_target(read_gyp(CPPTEST_GYP), 'libcpptest')
    return target['sources'], target['include_dirs'], target['defines']


def linux_flags(variables=None):
    """config/linux-settings.gypi's flags and defines for a build with a UI
    and its Debug configuration: (cflags, cflags_cc, cflags_c, defines).
    The C++ standard, -std=<(c++_std), is a variable that the gypi takes from
    the environment, so it is left out here; it is C++17."""
    variables = variables or linux_variables()
    gypi = read_gyp(LINUX_GYPI)
    dicts = [gypi] + chosen(gypi.get('conditions'), variables) + chosen(gypi.get('target_conditions'), variables)
    dicts.append(gypi['configurations']['Debug'])
    out = []
    for key in ('cflags', 'cflags_cc', 'cflags_c', 'defines'):
        merged = merged_key(dicts, key)
        out.append([v for v in apply_filters(merged[''], merged) if '<(' not in v])
    return tuple(out)


def sanitizer_reports(text):
    """The lines of a test program's output that are a sanitizer's report."""
    return [line for line in text.splitlines() if REPORT.search(line)]


def test_counts(text):
    """(passed, failed) as googletest's summary gives them, None for a
    count it does not give."""
    passed = re.search(r'^\[  PASSED  \] (\d+) tests?\.', text, re.M)
    failed = re.search(r'^\[  FAILED  \] (\d+) tests?, listed below', text, re.M)
    return (int(passed.group(1)) if passed else None,
            int(failed.group(1)) if failed else 0)


def missing_headers(cxx):
    """The headers of HEADERS that the compiler cannot find: [(header,
    package)]."""
    missing = []
    for header, package in HEADERS:
        p = subprocess.run([cxx, '-x', 'c++', '-E', '-'], input='#include <%s>\n' % header,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, universal_newlines=True)
        if p.returncode != 0:
            missing.append((header, package))
    return missing


def icu_major(cxx):
    """The major version of the ICU whose headers the compiler finds: its
    common data symbol is icudt<major>_dat."""
    p = subprocess.run([cxx, '-x', 'c++', '-E', '-dM', '-'], input='#include <unicode/uvernum.h>\n',
                       stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, universal_newlines=True)
    m = re.search(r'^#define U_ICU_VERSION_MAJOR_NUM (\d+)', p.stdout, re.M)
    return int(m.group(1)) if m else None


def compile_all(jobs, units):
    """Compile (command, source) units, jobs at a time: the failures, as
    (source, the compiler's output)."""
    def one(unit):
        command, source = unit
        p = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        return source, p.returncode, p.stdout
    failures = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        for source, status, output in pool.map(one, units):
            if status != 0:
                failures.append((source, output))
    return failures


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('--build', default=os.path.join(REPO, 'build-foundation-tests'),
                        help='the build folder (default: build-foundation-tests in the checkout)')
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--cc', default=os.environ.get('CC', 'gcc'))
    parser.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    parser.add_argument('--sources', action='store_true',
                        help='print the files that would be compiled, and build nothing')
    args = parser.parse_args(argv)
    # The test program runs in the build folder, so a relative folder would
    # name another place from there: it is made absolute here, against the
    # folder the script was started in (the workflow gives a relative one)
    args.build = os.path.abspath(args.build)
    return args


def main(argv=None):
    args = parse_args(argv)

    try:
        variables = linux_variables()
        sources, defines, generated, left_out, files_left_out = foundation_build(variables)
        tests, test_includes = foundation_tests()
        cpptest_sources, cpptest_includes, cpptest_defines = cpptest_build()
        cflags, cflags_cc, cflags_c, linux_defines = linux_flags(variables)
    except (GypError, OSError, KeyError, ValueError, SyntaxError) as e:
        print('foundation-tests: cannot read the gyp files: %s' % e, file=sys.stderr)
        return 2

    # (paths relative to the checkout, written with / on every system)
    foundation = ['libfoundation/' + s for s in sources]
    test_files = ['libfoundation/' + s for s in tests]
    cpptest = ['libcpptest/' + s for s in cpptest_sources]
    if args.sources:
        for path in foundation + test_files + cpptest:
            print(path)
        return 0

    print('foundation-tests: %d libFoundation sources, %d test sources, libcpptest\'s %d'
          % (len(foundation), len(test_files), len(cpptest)))
    for source in generated:
        print('  left out (generated): %s' % source)
    for define in left_out:
        print('  left out: %s (%s)' % (define, LEFT_OUT_DEFINES[define]))
    for source in files_left_out:
        print('  left out (compiled only with it): %s' % source)

    cxx = shutil.which(args.cxx)
    cc = shutil.which(args.cc)
    if not cxx or not cc:
        print('foundation-tests: no compiler (%s, %s)' % (args.cxx, args.cc), file=sys.stderr)
        return 2
    gtest_all = os.path.join(REPO, 'libcpptest', 'googletest', 'googletest', 'src', 'gtest-all.cc')
    if not os.path.isfile(gtest_all):
        print('foundation-tests: googletest is not checked out; it is a submodule:\n'
              '  git submodule update --init libcpptest/googletest', file=sys.stderr)
        return 2
    missing = missing_headers(cxx)
    if missing:
        for header, package in missing:
            print('foundation-tests: no <%s> (on Ubuntu, in %s)' % (header, package), file=sys.stderr)
        return 2
    major = icu_major(cxx)
    if major is None:
        print('foundation-tests: cannot read the version of the system ICU', file=sys.stderr)
        return 2

    objects_dir = os.path.join(args.build, 'obj')
    os.makedirs(objects_dir, exist_ok=True)

    def unit(path, includes, extra_defines):
        source = os.path.join(REPO, path)
        obj = os.path.join(objects_dir, re.sub(r'[/\\]', '_', path) + '.o')
        if path.endswith('.c'):
            command = [cc] + cflags + cflags_c
        else:
            command = [cxx] + cflags + cflags_cc + ['-std=c++17']
        command += SANITIZE
        command += ['-D' + d for d in linux_defines + extra_defines]
        command += ['-I' + os.path.join(REPO, i) for i in includes]
        command += ['-c', source, '-o', obj]
        return command, path, obj

    foundation_includes = ['libfoundation/include', 'libfoundation/src']
    gtest_includes = ['libcpptest/' + i for i in cpptest_includes]
    gtest_public = ['libcpptest/googletest/googletest/include']
    # foundation-unicode.cpp hands ICU the data the build generates
    # (s_icudata); the system ICU's own data is icudt<major>_dat
    foundation_defines = defines + ICU_DEFINES + ['s_icudata=icudt%d_dat' % major]
    units = [unit(p, foundation_includes, foundation_defines) for p in foundation]
    units += [unit(p, ['libfoundation/' + i for i in test_includes] + gtest_public,
                   defines + ICU_DEFINES + cpptest_defines) for p in test_files]
    units += [unit(p, gtest_includes, cpptest_defines) for p in cpptest]

    failures = compile_all(max(1, args.jobs), [(command, path) for command, path, obj in units])
    if failures:
        for path, output in failures:
            print('FAIL compile %s' % path)
            print('\n'.join(output.splitlines()[:60]))
        print('foundation-tests: FAIL (%d of %d sources did not compile)' % (len(failures), len(units)))
        return 1

    program = os.path.join(args.build, 'test-libFoundation')
    link = [cxx] + SANITIZE + [obj for command, path, obj in units] + ['-o', program] + LIBRARIES
    p = subprocess.run(link, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    if p.returncode != 0:
        print(p.stdout)
        print('foundation-tests: FAIL (the test program did not link)')
        return 1

    env = dict(os.environ)
    env['ASAN_OPTIONS'] = asan_options()
    env['UBSAN_OPTIONS'] = 'print_stacktrace=1'
    log = os.path.join(args.build, 'test-libFoundation.log')
    try:
        p = subprocess.run([program, '--gtest_color=no'], cwd=args.build, env=env, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, universal_newlines=True, errors='replace',
                           timeout=RUN_TIMEOUT)
        output, status = p.stdout, p.returncode
    except subprocess.TimeoutExpired as e:
        output = e.stdout or ''
        if isinstance(output, bytes):
            output = output.decode('utf-8', 'replace')
        output += '\n(stopped after %d s)\n' % RUN_TIMEOUT
        status = None
    with open(log, 'w', encoding='utf-8') as f:
        f.write(output)
    print(output)

    reports = sanitizer_reports(output)
    passed, failed = test_counts(output)
    problems = []
    if status != 0:
        problems.append('the test program ended with status %s' % status)
    if failed:
        problems.append('%d test(s) failed' % failed)
    if passed is None:
        problems.append('no googletest summary')
    if reports:
        problems.append('%d sanitizer report(s)' % len(reports))
        for line in reports:
            print('  report: %s' % line.strip())
    if problems:
        print('foundation-tests: FAIL (%s)' % '; '.join(problems))
        return 1
    print('foundation-tests: OK (%d tests passed under ASan and UBSan, no report)' % passed)
    return 0


if __name__ == '__main__':
    sys.exit(main())
