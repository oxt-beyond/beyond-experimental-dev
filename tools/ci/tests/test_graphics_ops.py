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

"""Tests of the drawing library, libgraphics, and the Skia under it
(thirdparty/libskia): what they draw must not change, and no number or
drawing data a script can hand them may make them read or write outside
their memory, or never finish.

thirdparty/graphics_ops.cpp makes calls on a drawing context from a
file, or plays a file as drawing data, on 64 x 64 pixels, and prints a
checksum of the pixels. It is built here from libgraphics' sources and
the Skia sources the build compiles (libskia.gyp), with the compiler's
address and arithmetic checks in libgraphics and its address checks in
Skia. Text is left out (it is the platform's), and what libgraphics
takes from libfoundation is in the program in its plainest form.

Compiled.test_the_pixels_are_the_same holds the checksums of ordinary
drawing, calls and drawing data put together by tools/ci/
fuzz_graphics.py from fixed seeds, to thirdparty/graphics.expected,
written from the libgraphics and Skia of main before OXT-Beyond's
changes (built there without the checks, which would have stopped it) by

  python3 tools/ci/tests/test_graphics_ops.py --pin <folder>

(<folder>: libgraphics/, libfoundation/include/ and thirdparty/libskia/
of that commit, from git archive). Where that library did not finish,
the entry is "fails", and the pixels are held to thirdparty/
graphics.fixed instead, and so are those that it drew wrong (REPAIRED).
They are written from this one by

  python3 tools/ci/tests/test_graphics_ops.py --pin-fixed

Faults holds the changes one by one: for each, calls that made the
library of before read or write outside its memory, overflow its whole
numbers or never finish (seen with the checks, with --pin's folder),
which must now end cleanly, with the pixels of thirdparty/
graphics.fixed.

Building Skia takes a few minutes of a processor, so the classes that
build run only where OXT_GRAPHICS_TESTS is set: the "graphics" job of
.github/workflows/fuzz-text.yml sets it, on every pull request that
changes libgraphics, Skia or these tools, and each night. Linux, a C++
compiler and the headers of fontconfig, FreeType, libpng, libjpeg and
expat. The checks of the sources run everywhere.
"""

import ast
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))

import test_thirdparty_libraries as libraries  # noqa: E402
import fuzz_graphics  # noqa: E402

FIXTURES = libraries.FIXTURES
REPO = libraries.REPO
GRAPHICS = os.path.join(REPO, 'libgraphics', 'src')
SKIA = os.path.join(REPO, 'thirdparty', 'libskia')

# libgraphics' sources that are not a platform's text
GRAPHICS_SOURCES = ('context', 'path', 'image', 'drawing', 'blur', 'legacygradients', 'region', 'utils', 'spread',
                    'cachetable', 'SkStippleMaskFilter', 'skia-memory')
# What Skia's Linux build is linked with here: the system's
SYSTEM_PACKAGES = ('fontconfig', 'freetype2', 'libpng', 'libjpeg', 'expat', 'zlib')
SYSTEM_LIBRARIES = ['-lfontconfig', '-lfreetype', '-lpng', '-ljpeg', '-lexpat', '-lz', '-lpthread', '-ldl']
# The Skia files with OXT-Beyond's changes, each marked "OXT-Beyond"
# where it was changed and named in ORIGIN
SKIA_CHANGED = ('include/core/SkPath.h', 'include/private/SkFixed.h', 'src/core/SkAAClip.cpp', 'src/core/SkPath.cpp',
                'src/core/SkStroke.cpp', 'src/opts/SkXfermode_opts.h')

WANTED = bool(os.environ.get('OXT_GRAPHICS_TESTS'))
ORDINARY_CASES = 240
DRAWING_CASES = 120

inf = float('inf')
call = fuzz_graphics.call
RED = call('fill color', 1, 0, 0, 1)
SQUARE = call('rectangle', 2, 2, 50, 50) + call('fill')
TRIANGLE = call('move to', 2, 2) + call('line to', 60, 5) + call('line to', 30, 60) + call('close')
TWO_STOPS = [(0, 0xff0000ff), (1, 0xffff0000)]


def picture_with_centre(centre, rect):
    """image() with the part of the picture that is stretched, which the
    call after image()'s takes before the rectangle."""
    out = fuzz_graphics.image(centre)
    return bytes([out[0] + 1]) + out[1:] + b''.join(fuzz_graphics.number(v) for v in rect)


# name: (the calls, what the library of before did with them)
FAULTS = {
    'a picture narrower than its rows': (
        fuzz_graphics.image([4, 4, 20, 20], width=5, height=9),
        'wrote past the end of the copy of the picture'),
    'a pattern from a picture narrower than its rows': (
        fuzz_graphics.pattern(width=3, height=16) + SQUARE,
        'wrote past the end of the copy of the picture'),
    'a gradient with no stops': (
        fuzz_graphics.gradient([], function=5) + SQUARE,
        'wrote before the start of its stops'),
    'a smoothed gradient with no stops': (
        fuzz_graphics.gradient([], function=0, image_filter=2) + SQUARE,
        'wrote before the start of its stops'),
    'a smoothed gradient, to its last stop': (
        fuzz_graphics.gradient(TWO_STOPS, function=0, image_filter=2) + call('rectangle', 0, 0, 64, 64) + call('fill'),
        'overflowed an int between two stops, and read the stop after the last'),
    'a diamond gradient, to its last stop': (
        fuzz_graphics.gradient([(0, 0xff0000ff), (0.5, 0xff00ff00), (1, 0xffff0000)], function=5,
                               transform=(8, 0, 0, 8, 32, 32)) + call('rectangle', 0, 0, 64, 64) + call('fill'),
        'overflowed an int between two stops, and read the stop after the last'),
    'a gradient under a transform of 1e9': (
        fuzz_graphics.gradient(TWO_STOPS, function=5, transform=(1e9, 0, 0, 1e9, 1e9, 1e9)) + SQUARE,
        'overflowed an int'),
    'a gradient whose first stop is far below nought': (
        fuzz_graphics.gradient([(-32768, 0xff0000ff), (1, 0xffff0000)], function=3) + call('rectangle', 0, 0, 64, 64)
        + call('fill'),
        "overflowed an int taking the stop's offset from a place in the gradient"),
    'a smoothed gradient whose first stop is far below nought': (
        fuzz_graphics.gradient([(-32768, 0xff0000ff), (1, 0xffff0000)], function=3, image_filter=2)
        + call('rectangle', 0, 0, 64, 64) + call('fill'),
        "overflowed an int taking the stop's offset from a place in the gradient"),
    'a gradient of no stops, repeated four thousand million times': (
        fuzz_graphics.gradient([], function=0, mirror=1, repeats=255) + SQUARE,
        'did not finish'),
    'a turned arc of 1e20 degrees': (
        call('stroke color', 1, 0, 0, 1) + call('arc', 32, 32, 20, 10, 30, 0, 1e20) + call('stroke'),
        'added curves until memory ran out'),
    'a turned arc without end': (
        call('stroke color', 1, 0, 0, 1) + call('arc', 32, 32, 20, 10, 30, 0, inf) + call('stroke'),
        'added curves until memory ran out'),
    'a turned sector of minus 1e20 degrees': (
        RED + call('sector', 32, 32, 20, 10, 45, 0, -1e20) + call('fill'),
        'added curves until memory ran out'),
    'a clip wider than an int can count, then a path': (
        call('set clip to rect', -2e9, 0, 4e9, 64) + call('antialias', 1) + TRIANGLE + call('copy path', 0)
        + call('rectangle', 0, 0, 64, 64) + call('fill'),
        "Skia read past the clip's one row"),
    'a layer under a clip at the far corner': (
        call('set clip to rect', -2147483648.0, -2147483648.0, 100, 100) + call('begin', 1) + call('end'),
        'negated the least int'),
    'a line of six hundred thousand dots': (
        call('stroke color', 1, 0, 0, 1) + call('stroke width', 5) + call('cap', 1) + fuzz_graphics.dashes([0, 0.1])
        + call('line', 2, 20, 60000, 30) + call('stroke'),
        'went through all of the dots again for each of them, which took minutes'),
    'effects of a size and with offsets that no int has room for': (
        fuzz_graphics.effects([8, 8, 32, 32], which=31, size=1e20, offset=(1e20, -1e20))
        + call('rectangle', 8, 8, 32, 32) + call('fill') + call('end'),
        'left it to the compiler what int comes of 1e20'),
    'a picture that ends where no int reaches': (
        fuzz_graphics.image([4, 4, 1e20, 1e20], image_filter=2),
        'left it to the compiler what int comes of 1e20'),
    'a picture whose middle is where no int reaches': (
        picture_with_centre([1e20, -1e20, 1e20, 4], [4, 4, 20, 20]),
        'left it to the compiler what int comes of 1e20'),
    'a gradient under a transform of 1e20': (
        fuzz_graphics.gradient(TWO_STOPS, function=5, transform=(1e20, 0, 0, 1e20, 1e20, 1e20)) + SQUARE,
        'left it to the compiler what int comes of 1e20'),
}

# An arc below the size at which the old loop stopped ending is what it
# was, however long: the bound changes nothing that used to finish.
# (graphics_ops leaves out the ones of millions of turns, which take
# minutes to draw, then as now.)
LONG_ARC = call('stroke color', 1, 0, 0, 1) + call('arc', 32, 32, 20, 10, 30, 0, 1e6) + call('stroke')


def can_build():
    """None, or why graphics_ops cannot be built here."""
    if not libraries.CAN_COMPILE:
        return libraries.WHY_NOT
    if libraries.cxx_compiler() is None:
        return 'Skia needs a C++ compiler (c++, g++ or clang++)'
    if shutil.which('pkg-config') is None:
        return 'pkg-config is needed to find the system libraries Skia is linked with'
    missing = [name for name in SYSTEM_PACKAGES
               if subprocess.run(['pkg-config', '--exists', name]).returncode != 0]
    if missing:
        return 'Skia is linked with the system\'s %s (pkg-config does not find: %s)' % (
            ', '.join(SYSTEM_PACKAGES), ', '.join(missing))
    return None


def skia_gyp(root):
    return ast.literal_eval(libraries.read(os.path.join(root, 'thirdparty', 'libskia', 'libskia.gyp')))


def skia_sources(root):
    """[(source, the flags of its own)] the Linux build compiles, by the
    rules of libskia.gyp: its sources, less the other platforms', and
    the ones for each kind of x86 processor."""
    data = skia_gyp(root)
    variables = data['variables']
    target = [t for t in data['targets'] if t['target_name'] == 'libskia'][0]
    rules = list(target['sources/'])
    removed = set(target.get('sources!', []))
    defines = list(variables['skia_defines'])
    for condition, settings in target['target_conditions']:
        if eval(condition.replace('toolset_os', repr('linux')), {}):  # (conditions on toolset_os alone)
            rules += settings.get('sources/', [])
            removed |= set(settings.get('sources!', []))
            defines += settings.get('defines', [])
    sources = []
    for source in target['sources']:
        if not source.endswith(('.cpp', '.c')) or source in removed:
            continue
        kept = True
        for action, pattern in rules:
            if re.search(pattern, source):
                kept = action == 'include'
        if kept:
            sources.append((source, []))
    for name, flags in (('opts_sse2_srcs', ['-msse2']), ('opts_sse3_srcs', ['-mssse3']),
                        ('opts_sse41_srcs', ['-msse4.1']), ('opts_sse42_srcs', ['-msse4.2']),
                        ('opts_avx_srcs', ['-mavx']),
                        ('opts_hsw_srcs', ['-mavx2', '-mbmi', '-mbmi2', '-mf16c', '-mfma'])):
        sources += [(source, flags) for source in variables[name]]
    return sources, defines


def skia_includes(root):
    skia = os.path.join(root, 'thirdparty', 'libskia')
    return ['-I' + os.path.join(skia, folder) for folder in skia_gyp(root)['variables']['skia_include_dirs']]


def build_graphics(work, root, checks=True):
    """graphics_ops, built from the libgraphics, libfoundation headers
    and Skia under root. checks: the compiler's address and arithmetic
    checks in libgraphics and the program; Skia has the address checks
    either way."""
    address = ['-g1', '-fsanitize=address', '-fno-omit-frame-pointer']
    # (float-cast-overflow: a number that is made an int that has no room
    # for it. -fsanitize=undefined leaves this check out.)
    undefined = ['-fsanitize=undefined', '-fsanitize=float-cast-overflow', '-fno-sanitize=vptr',
                 '-fno-sanitize-recover=undefined,float-cast-overflow'] if checks else []
    skia = os.path.join(root, 'thirdparty', 'libskia')
    sources, defines = skia_sources(root)
    defines = ['-D' + define for define in defines]
    includes = skia_includes(root)
    thirdparty = os.path.join(REPO, 'thirdparty')
    codecs = ['-I' + os.path.join(thirdparty, folder) for folder in (
        'libfreetype/include', 'libgif/include', 'libexpat/lib', 'libexpat/include', 'libjpeg/include',
        'libpng/include', 'libz/include', 'libgif/src', 'libjpeg/src', 'libpng/src', 'libz/src')]
    objdir = os.path.join(work, 'skia')
    os.makedirs(objdir, exist_ok=True)

    def one(numbered):
        number, (source, flags) = numbered
        obj = os.path.join(objdir, '%04d.o' % number)
        compiler = [libraries.cxx_compiler(), '-std=gnu++17'] if source.endswith('.cpp') else [libraries.compiler()]
        subprocess.run(compiler + ['-c', '-w', '-O1', '-fPIC', '-DNDEBUG'] + address + flags + defines + includes
                       + codecs + [os.path.join(skia, source), '-o', obj], check=True)
        return obj

    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        objects = list(pool.map(one, enumerate(sources)))
    archive = os.path.join(objdir, 'libskia.a')
    subprocess.run(['ar', 'rcs', archive] + objects, check=True)

    graphics = ['-std=gnu++17', '-w', '-O1', '-DNDEBUG', '-D_LINUX', '-DTARGET_PLATFORM_LINUX', '-D__LITTLE_ENDIAN__',
                '-I' + os.path.join(root, 'libgraphics', 'include'), '-I' + os.path.join(root, 'libgraphics', 'src'),
                '-I' + os.path.join(root, 'libfoundation', 'include')] + defines + includes
    mine = (address if checks else []) + undefined

    def own(name):
        obj = os.path.join(work, name + '.o')
        subprocess.run([libraries.cxx_compiler(), '-c', '-fPIC'] + graphics + mine
                       + [os.path.join(root, 'libgraphics', 'src', name + '.cpp'), '-o', obj], check=True)
        return obj

    # (One from before has Skia's own in the place of skia-memory)
    names = [name for name in GRAPHICS_SOURCES
             if os.path.exists(os.path.join(root, 'libgraphics', 'src', name + '.cpp'))]
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        objects = list(pool.map(own, names))
    program = os.path.join(work, 'graphics_ops')
    subprocess.run([libraries.cxx_compiler()] + graphics + address + undefined
                   + [os.path.join(FIXTURES, 'graphics_ops.cpp')] + objects + [archive] + SYSTEM_LIBRARIES
                   + ['-o', program], check=True)
    return program


def draw(program, mode, data, work, timeout=120):
    """(exit status, what the program printed, what it wrote to stderr);
    the status is 'no answer' when it did not end in time."""
    handle, path = tempfile.mkstemp(dir=work)
    with os.fdopen(handle, 'wb') as f:
        f.write(data)
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1:max_allocation_size_mb=1024')
    try:
        result = subprocess.run([program, mode, path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env,
                                timeout=timeout)
    except subprocess.TimeoutExpired:
        return 'no answer', '', ''
    finally:
        os.remove(path)
    return result.returncode, result.stdout.decode('ascii', 'replace').strip(), result.stderr.decode('utf-8', 'replace')


# Skia works out a radial gradient with the processor's approximate
# reciprocal square root (rsqrtps), which AMD's and Intel's processors
# round differently, so a few pixels of such a gradient differ by one
# step of a channel between them. The answers in graphics.expected were
# made on an Intel processor; these are the same cases' on the AMD
# processors of GitHub's runners, where this library was first run by
# the "graphics" job of fuzz-text.yml. They were not compared with the
# library before the fixes on such a processor: every other case there,
# and every case on Intel's, is the same as that library drew.
ON_OTHER_PROCESSORS = {'calls 065': ('valid 7ff0f828',)}


# Ordinary drawing that the library of before drew wrong, and why. Nothing
# else of it may change, so a case is only put here with its reason
REPAIRED = {name: 'a shadow or a glow on a canvas that is turned by an eighth: its size there was none, '
                  'so there was no blur' for name in ('calls 005', 'calls 027', 'calls 052', 'calls 080', 'calls 204')}


def wanted_answers(expected, fixed):
    """{name: the pixels that a pinned case has to have}"""
    return {name: fixed[name] if answer == 'fails' or name in REPAIRED else answer for name, answer in expected.items()}


def pinned_cases():
    """[(name, mode, data)] of the ordinary drawing whose pixels are
    held: made from the name alone."""
    cases = []
    for number in range(ORDINARY_CASES):
        name = 'calls %03d' % number
        cases.append((name, 'ops', fuzz_graphics.ordinary_ops(fuzz_graphics.fuzz.case_rng('pinned', 0, number))))
    for number in range(DRAWING_CASES):
        name = 'drawing %03d' % number
        cases.append((name, 'drawing', fuzz_graphics.whole_drawing(fuzz_graphics.fuzz.case_rng('pinned', 1, number))))
    cases.append(('a turned arc of a million degrees', 'ops', LONG_ARC))
    return cases


def checksums(program, work, cases, timeout=120):
    """{name: what graphics_ops printed, or 'fails'}"""
    def one(case):
        name, mode, data = case
        status, printed, _ = draw(program, mode, data, work, timeout)
        return name, printed if status == 0 else 'fails'

    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        return dict(pool.map(one, cases))


def fault_cases():
    return [(name, 'ops', data) for name, (data, _) in sorted(FAULTS.items())]


def pin(root):
    work = tempfile.mkdtemp()
    try:
        program = build_graphics(work, root, checks=False)
        libraries.write_json(os.path.join(FIXTURES, 'graphics.expected'), checksums(program, work, pinned_cases()))
    finally:
        shutil.rmtree(work)


def pin_fixed():
    work = tempfile.mkdtemp()
    try:
        program = build_graphics(work, REPO)
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'graphics.expected')))
        other = [case for case in pinned_cases() if expected[case[0]] == 'fails' or case[0] in REPAIRED]
        libraries.write_json(os.path.join(FIXTURES, 'graphics.fixed'),
                             checksums(program, work, other + fault_cases()))
    finally:
        shutil.rmtree(work)


class Sources(unittest.TestCase):
    """What can be read without compiling."""

    def test_the_sources_built_are_the_build_s(self):
        sources, defines = skia_sources(REPO)
        names = [source for source, _ in sources]
        self.assertGreater(len(names), 400)
        self.assertEqual(len(names), len(set(names)))
        self.assertIn('src/core/SkAAClip.cpp', names)
        self.assertIn('src/ports/SkFontMgr_fontconfig.cpp', names)
        # nothing of another platform's
        for name in names:
            self.assertNotRegex(name, r'_(win|mac|android|ios)\.|/SkFontMgr_(win|android|custom)')
            self.assertTrue(os.path.isfile(os.path.join(SKIA, name)), name)
        self.assertIn('SK_RELEASE', defines)
        gyp = libraries.read(os.path.join(REPO, 'libgraphics', 'libgraphics.gyp'))
        for name in GRAPHICS_SOURCES:
            self.assertIn("'src/%s.cpp'" % name, gyp)

    def test_every_changed_skia_file_says_so_and_origin_names_it(self):
        origin = libraries.read(os.path.join(SKIA, 'ORIGIN'))
        for name in SKIA_CHANGED:
            self.assertIn('OXT-Beyond', libraries.read_bytes_as_text(os.path.join(SKIA, name)), name)
            self.assertIn(name, origin)
        marked = []
        for top, _, files in os.walk(SKIA):
            for name in files:
                if name.endswith(('.h', '.cpp', '.c')):
                    path = os.path.join(top, name)
                    if 'OXT-Beyond' in libraries.read_bytes_as_text(path):
                        marked.append(os.path.relpath(path, SKIA).replace(os.sep, '/'))
        self.assertEqual(sorted(SKIA_CHANGED), sorted(marked))

    def test_the_program_takes_nothing_of_the_engine_s(self):
        program = libraries.read(os.path.join(FIXTURES, 'graphics_ops.cpp'))
        for include in re.findall(r'^#include\s+[<"]([^>"]+)[>"]', program, re.M):
            self.assertRegex(include, r'^(c[a-z]+|limits|vector|graphics\.h|graphics-internal\.h)$')
        # the calls fuzz_graphics.py writes are the program's
        for name, (byte, takes) in fuzz_graphics.CALLS.items():
            self.assertIn('case %d:' % byte, program, name)
        self.assertEqual(len(fuzz_graphics.NOTABLE), 49)
        self.assertIn('if (b < 100)', program)
        self.assertIn('if (b < 140)', program)

    def test_a_number_is_written_as_the_program_reads_it(self):
        self.assertEqual(fuzz_graphics.number(0), b'\x00')
        self.assertEqual(fuzz_graphics.number(inf), bytes([fuzz_graphics.NOTABLE.index(inf)]))
        self.assertEqual(fuzz_graphics.number(float('nan')), bytes([38]))
        self.assertEqual(fuzz_graphics.number(-10), b'\x8c')
        self.assertEqual(fuzz_graphics.number(76.25), b'\xff')
        self.assertEqual(fuzz_graphics.number(30), b'\x64\x00\x00\xf0\x41')
        self.assertEqual(fuzz_graphics.count(5), b'\x05')
        self.assertEqual(fuzz_graphics.count(300), b'\xac\x02')

    def test_the_answers_are_of_every_case(self):
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'graphics.expected')))
        fixed = json.loads(libraries.read(os.path.join(FIXTURES, 'graphics.fixed')))
        names = [name for name, _, _ in pinned_cases()]
        self.assertEqual(sorted(expected), sorted(names))
        failed = sorted(name for name in names if expected[name] == 'fails')
        self.assertEqual(sorted(fixed), sorted(failed + list(REPAIRED) + list(FAULTS)))
        for name in REPAIRED:
            self.assertRegex(expected[name], r'^valid [0-9a-f]{8}$', name)
            self.assertNotEqual(expected[name], fixed[name], name)
        # nearly all of the ordinary drawing finished before, and drew
        self.assertLess(len(failed), 12)
        drawn = [name for name in names if not expected[name].endswith(' 76efddc5') and expected[name] != 'fails']
        self.assertGreater(len(drawn), len(names) * 3 // 4)
        for name, answer in fixed.items():
            self.assertRegex(answer, r'^(valid|invalid) [0-9a-f]{8}$', name)
        # the long arc that used to finish is held to what it drew then
        self.assertRegex(expected['a turned arc of a million degrees'], r'^valid [0-9a-f]{8}$')

    def test_the_fixes_are_in_the_sources(self):
        def source(name):
            return libraries.read_bytes_as_text(os.path.join(GRAPHICS, name))
        self.assertIn('t_dst_stride == p_raster . stride', source('utils.cpp'))
        self.assertIn('((size_t)1 << 24)', source('utils.cpp'))
        self.assertIn('m_ramp[m_ramp_length] = m_ramp[m_ramp_length - 1];', source('legacygradients.cpp'))
        self.assertEqual(source('legacygradients.cpp').count('((uint32_t)t_index - (uint32_t)t_current_offset)'), 2)
        self.assertIn('fabsf(p_sweep) >= 33554432.0f', source('path.cpp'))
        self.assertIn('p_x_radius >= 0 && p_x_radius <= 1000000', source('blur.cpp'))
        self.assertIn('OXTGIWrapSub', source('context.cpp'))
        # the wrapping subtraction is for rectangles of whole numbers: the
        # clip's bounds under a transform are fractions, and keep them
        # (a review of the pull request found them cut to whole numbers)
        self.assertIn('t_clip . x(), t_clip . y(), t_clip . width(), t_clip . height()', source('context.cpp'))
        self.assertIn('kFarthest = 1 << 29', libraries.read_bytes_as_text(os.path.join(SKIA, 'src/core/SkAAClip.cpp')))
        self.assertIn('copy.next(pts, true, false, true)', libraries.read_bytes_as_text(os.path.join(SKIA, 'src/core/SkStroke.cpp')))
        # (what was wrong shows in 32-bit Linux builds alone, where this test does not build it)
        modes = libraries.read_bytes_as_text(os.path.join(SKIA, 'src/opts/SkXfermode_opts.h'))
        self.assertIn('same_byte(s, sa).thenElse(srcover', modes)
        self.assertIn('same_byte(d, da).thenElse(dstover', modes)


@unittest.skipUnless(WANTED, 'builds Skia, which takes minutes: set OXT_GRAPHICS_TESTS (the "graphics" job of '
                             'fuzz-text.yml does)')
class Compiled(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        why = can_build()
        if why:
            if libraries.IN_CI:
                raise AssertionError(why)
            raise unittest.SkipTest(why)
        cls.work = tempfile.mkdtemp()
        cls.program = build_graphics(cls.work, REPO)
        cls.expected = json.loads(libraries.read(os.path.join(FIXTURES, 'graphics.expected')))
        cls.fixed = json.loads(libraries.read(os.path.join(FIXTURES, 'graphics.fixed')))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(getattr(cls, 'work', ''), ignore_errors=True)

    def test_the_checks_are_built_in(self):
        with open(self.program, 'rb') as f:
            built = f.read()
        self.assertIn(b'__asan_init', built)
        self.assertIn(b'__ubsan_handle', built)

    def test_the_pixels_are_the_same(self):
        actual = checksums(self.program, self.work, pinned_cases())
        for name, wanted in sorted(wanted_answers(self.expected, self.fixed).items()):
            with self.subTest(case=name):
                if actual[name] != wanted:
                    self.assertIn(actual[name], ON_OTHER_PROCESSORS.get(name, ()), 'not ' + wanted)

    def test_the_faults_end_cleanly(self):
        for name, (data, _) in sorted(FAULTS.items()):
            with self.subTest(case=name):
                status, printed, stderr = draw(self.program, 'ops', data, self.work, timeout=60)
                self.assertEqual(status, 0, stderr[-2000:])
                self.assertEqual(printed, self.fixed[name])

    def test_damaged_drawings_end_cleanly(self):
        cases = []
        for number in range(200):
            rng = fuzz_graphics.fuzz.case_rng('damaged', 0, number)
            cases.append(('damaged %d' % number, 'drawing',
                          fuzz_graphics.damage_drawing(rng, fuzz_graphics.whole_drawing(rng))))
        cases += [('empty', 'drawing', b''), ('the ident alone', 'drawing', b'LCD\x00'),
                  ('counts past the end', 'drawing', b'LCD\x00' + b'\x00\x00\x80\x42' * 2 + b'\xff' * 8)]
        for name, answer in sorted(checksums(self.program, self.work, cases).items()):
            self.assertNotEqual(answer, 'fails', name)


def main(argv):
    if len(argv) == 3 and argv[1] == '--pin':
        pin(argv[2])
    elif len(argv) == 2 and argv[1] == '--pin-fixed':
        pin_fixed()
    else:
        unittest.main()


if __name__ == '__main__':
    main(sys.argv)
