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

"""Tests of thirdparty/libcairo, which writes the PDFs of "print to PDF"
(revpdfprinter): the PDFs it makes must not change, and a damaged font
or JPEG must not make it read or write outside its memory.

cairo here is 1.15.2 with LiveCode's additions and OXT-Beyond's changes
(thirdparty/libcairo/ORIGIN). It reads two things a stack can bring:

- a JPEG, whose header it reads to say what the PDF's image is, on every
  platform;
- a font, on Windows and macOS, where it copies the font's own tables
  into the PDF (the TrueType, CFF and Type 1 "subsetters"). On Linux and
  Android it cannot reach a font's tables, so it draws each glyph's
  outline into the PDF instead and reads nothing of the font itself.

thirdparty/cairo_pdf.c makes a PDF as revpdfprinter does. It is built
here twice with the sources the build compiles, FreeType and zlib from
thirdparty/ too:

- "as built": the settings of the Linux and Android builds;
- "with tables": with cairo's FreeType backend allowed to hand over a
  font's tables and Type 1 data, which sends fonts through the same
  subsetters that Windows and macOS send them through, and with the
  compiler's address checks in all of it.

Compiled.test_the_pdfs_are_the_same holds every PDF of both to
thirdparty/cairo.expected: SHA-256 of the PDFs of every font file of the
repository and of the two fonts of thirdparty/fonts/, written from the
cairo of main before OXT-Beyond's changes by

  python3 tools/ci/tests/test_cairo_pdf.py --pin <thirdparty>

(<thirdparty>: that thirdparty/ folder, from git archive). Where that
cairo did not finish (it wrote past an array for a TrueType font whose
glyphs are all used, read past one for a Type 1 font, and gave up with an
error at a glyph that stands for no character), the entry is "fails", and
the PDF is held to thirdparty/cairo.fixed instead, written from this cairo
by

  python3 tools/ci/tests/test_cairo_pdf.py --pin-fixed

Damaged holds the changes one by one: for each, a file that made the
cairo of before read or write outside its memory (seen with the address
checks, with --pin's folder), which must now end cleanly. Linux with a C
compiler; skipped elsewhere. The checks of the sources run everywhere.
"""

import ast
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import test_thirdparty_libraries as libraries  # noqa: E402

FIXTURES = libraries.FIXTURES
REPO = libraries.REPO
THIRDPARTY = libraries.THIRDPARTY
CAIRO = os.path.join(THIRDPARTY, 'libcairo')
FONTS = os.path.join(FIXTURES, 'fonts')
sys.path.insert(0, FONTS)

import make_fonts  # noqa: E402
TINY_CFF = os.path.join(FONTS, 'oxt-tiny-cff.otf.fixture')
TINY_TYPE1 = os.path.join(FONTS, 'oxt-tiny.pfb.fixture')
TINY_JPEG = os.path.join(REPO, 'tests', 'lcs-input-files', 'tiny.jpg')
ARIMO = os.path.join(REPO, 'engine', 'rsrc', 'emscripten-desktop-fonts', 'Arimo-Regular.ttf')

# The files with OXT-Beyond's changes, each marked "OXT-Beyond" where it
# was changed and named in ORIGIN
CHANGED = ('cairo-cff-subset.c', 'cairo-image-info.c', 'cairo-pdf-surface.c',
           'cairo-truetype-subset.c', 'cairo-type1-subset.c')

# Text for the PDFs: Latin with and without accents, other scripts, and
# characters few fonts have (each font shows what it has of them, and its
# "missing" glyph for the rest, several times over)
TEXTS = (
    'Hello, World! fi fl 123\n'
    'The quick brown fox jumps over the lazy dog.\n'
    'ABC ab 1 A B C a b 1 AB\n'
    'Àéîõü — “quotes” €\n',
    'xyz A Αβγ Привет\n'
    'שלום مرحبا สวัสดี\n'
    '中文 한글 नमस्ते\n'
    'B a b 1 C ☃☃ �\n',
)
SEEDS = ('2', '3')

# Type 1 charstring operators, for the damaged fonts made here
T1_CALLSUBR, T1_RETURN, T1_ESCAPE = b'\x0a', b'\x0b', b'\x0c'
T1_CALLOTHERSUBR, T1_POP = T1_ESCAPE + b'\x10', T1_ESCAPE + b'\x11'

CAN_BUILD = libraries.CAN_COMPILE
WHY_NOT = libraries.WHY_NOT


def cairo_target(thirdparty):
    """The settings of libcairo.gyp for a build of the library itself."""
    data = ast.literal_eval(libraries.read(os.path.join(thirdparty, 'libcairo', 'libcairo.gyp')))
    return data['targets'][0]['conditions'][0][1]


def cairo_sources(thirdparty):
    """The .c files the Android build compiles (the Linux build's too),
    by the rules of libcairo.gyp."""
    target = cairo_target(thirdparty)
    rules = list(target['sources/'])
    for condition, settings in target['conditions']:
        if condition in ('OS == "android"', 'OS != "mac" or target_arch == "arm64"'):
            rules += settings['sources/']
    sources = []
    for source in target['sources']:
        if not source.endswith('.c') or source in target['sources!']:
            continue
        kept = True
        for action, pattern in rules:
            if re.search(pattern, source):
                kept = action == 'include'
        if kept:
            sources.append(source)
    return sources


def zlib_sources(thirdparty):
    return sorted(set(re.findall(r"'(src/[a-z0-9_]+\.c)'", libraries.read(os.path.join(thirdparty, 'libz', 'libz.gyp')))))


def archive_of(objdir, root, sources, flags):
    """lib.a of the sources, compiled several at a time."""
    os.makedirs(objdir, exist_ok=True)

    def one(numbered):
        number, source = numbered
        obj = os.path.join(objdir, '%03d.o' % number)
        subprocess.run([libraries.compiler(), '-c', '-O1', '-w'] + flags + [os.path.join(root, source), '-o', obj],
                       check=True)
        return obj

    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        objects = list(pool.map(one, enumerate(sources)))
    archive = os.path.join(objdir, 'lib.a')
    subprocess.run(['ar', 'rcs', archive] + objects, check=True)
    return archive


def build_cairo(work, thirdparty, tables=False):
    """cairo_pdf, built with the cairo, FreeType and zlib of a thirdparty/
    folder. tables: "with tables", else "as built" (see the top)."""
    name = 'cairo-tables' if tables else 'cairo-built'
    checks = ['-g', '-fsanitize=address', '-fno-omit-frame-pointer'] if tables else []
    freetype_root = os.path.join(thirdparty, 'libfreetype')
    zlib_root = os.path.join(thirdparty, 'libz')
    cairo_root = os.path.join(thirdparty, 'libcairo')
    zlib_include = ['-I' + os.path.join(zlib_root, 'include'), '-I' + os.path.join(zlib_root, 'src')]
    freetype_include = ['-I' + os.path.join(freetype_root, 'include')]
    zlib = archive_of(os.path.join(work, name, 'z'), zlib_root, zlib_sources(thirdparty), checks + zlib_include)
    freetype = archive_of(os.path.join(work, name, 'freetype'), freetype_root,
                          libraries.gyp_c_sources(os.path.join(freetype_root, 'libfreetype.gyp')),
                          checks + ['-DFT2_BUILD_LIBRARY', '-I' + os.path.join(freetype_root, 'src')]
                          + freetype_include + zlib_include)
    # (the Android build's defines; the Linux build's differ in asking
    # fontconfig for fonts, which nothing here does)
    defines = ['-DTARGET_SUBPLATFORM_ANDROID', '-DNDEBUG']
    if tables:
        defines += ['-DHAVE_FT_LOAD_SFNT_TABLE=1', '-DHAVE_FT_GET_X11_FONT_FORMAT=1']
    includes = ['-I' + os.path.join(cairo_root, 'src')] + freetype_include + zlib_include
    cairo = archive_of(os.path.join(work, name, 'cairo'), cairo_root, cairo_sources(thirdparty),
                       checks + defines + includes)
    program = os.path.join(work, name, 'cairo_pdf')
    subprocess.run([libraries.compiler(), '-O1', '-w'] + checks + defines + includes
                   + [os.path.join(FIXTURES, 'cairo_pdf.c'), cairo, freetype, zlib, '-lm', '-o', program], check=True)
    return program


def write_texts(work):
    paths = []
    for number, text in enumerate(TEXTS):
        path = os.path.join(work, 'text%d.txt' % number)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        paths.append(path)
    return paths


def make_pdf(program, font, text, image='-', seed='2', glyphs=None, timeout=120):
    """(exit status, the PDF, what the program wrote to stderr)"""
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1')
    result = subprocess.run([program, font, text, image, seed] + ([glyphs] if glyphs else []),
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env, timeout=timeout)
    return result.returncode, result.stdout, result.stderr.decode('utf-8', 'replace')


def is_whole(status, pdf, stderr):
    """Whether the document came out, and to its end: cairo's status, which the
    program says last, is the one that revpdfprinter goes by."""
    return status == 0 and pdf.startswith(b'%PDF') and 'status 0 ' in stderr


def what_failed(stderr):
    lines = [line for line in stderr.split('\n') if line.startswith('SUMMARY: ')]
    return lines[0] if lines else stderr.strip().split('\n')[-1]


def pinned_fonts():
    """(name in the answers, path) of every font whose PDFs are held."""
    fonts = [(font, os.path.join(REPO, font)) for font in libraries.font_files()]
    fonts += [(os.path.basename(path), path) for path in (TINY_CFF, TINY_TYPE1)]
    return sorted(fonts)


def pdf_digests(program, work):
    """{font: {seed: SHA-256 of the PDF, or 'fails'}}; a seed's text and
    image are fixed by the seed."""
    texts = write_texts(work)
    jobs = [(name, path, seed) for name, path in pinned_fonts() for seed in SEEDS]

    def one(job):
        name, path, seed = job
        odd = int(seed) & 1
        made = make_pdf(program, path, texts[odd], TINY_JPEG if odd else '-', seed)
        return name, seed, hashlib.sha256(made[1]).hexdigest() if is_whole(*made) else 'fails'

    digests = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        for name, seed, digest in pool.map(one, jobs):
            digests.setdefault(name, {})[seed] = digest
    return digests


def all_digests(work, thirdparty):
    return {'as built': pdf_digests(build_cairo(work, thirdparty), work),
            'with tables': pdf_digests(build_cairo(work, thirdparty, tables=True), work)}


def fixed_only(expected, actual):
    """What this cairo makes where the cairo of before failed."""
    fixed = {}
    for build in sorted(expected):
        for font in sorted(expected[build]):
            for seed in sorted(expected[build][font]):
                if expected[build][font][seed] == 'fails':
                    fixed.setdefault(build, {}).setdefault(font, {})[seed] = actual[build][font][seed]
    return fixed


def pin(thirdparty):
    work = tempfile.mkdtemp()
    try:
        libraries.write_json(os.path.join(FIXTURES, 'cairo.expected'), all_digests(work, thirdparty))
    finally:
        shutil.rmtree(work)


def pin_fixed():
    work = tempfile.mkdtemp()
    try:
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.expected')))
        libraries.write_json(os.path.join(FIXTURES, 'cairo.fixed'),
                             fixed_only(expected, all_digests(work, THIRDPARTY)))
    finally:
        shutil.rmtree(work)


def sfnt_tables(data):
    """{tag: (offset, length)} of an sfnt's tables."""
    found = {}
    for i in range(struct.unpack('>H', data[4:6])[0]):
        tag, _, offset, length = struct.unpack('>4sIII', data[12 + 16 * i:28 + 16 * i])
        found[tag] = (offset, length)
    return found


def jpeg_frame(data):
    """Where the frame header's marker (0xFF 0xC0 to 0xCF) is in a JPEG."""
    at = 2
    while at + 4 <= len(data):
        marker = data[at + 1]
        if 0xC0 <= marker <= 0xCF and marker not in (0xC4, 0xC8, 0xCC):
            return at
        at += 2 + struct.unpack('>H', data[at + 2:at + 4])[0]
    raise ValueError('no frame header')


class Sources(unittest.TestCase):
    """What can be read without compiling."""

    def test_every_changed_file_says_so_and_origin_names_it(self):
        origin = libraries.read(os.path.join(CAIRO, 'ORIGIN'))
        for name in CHANGED:
            source = libraries.read_bytes_as_text(os.path.join(CAIRO, 'src', name))
            self.assertTrue('OXT-Beyond' in source, name)
            self.assertTrue('src/' + name in origin, name)

    def test_no_other_file_is_marked(self):
        marked = []
        for name in sorted(os.listdir(os.path.join(CAIRO, 'src'))):
            path = os.path.join(CAIRO, 'src', name)
            if os.path.isfile(path) and 'OXT-Beyond' in libraries.read_bytes_as_text(path):
                marked.append(name)
        self.assertEqual(sorted(CHANGED), marked)

    def test_origin_says_which_cairo_this_is(self):
        origin = libraries.read(os.path.join(CAIRO, 'ORIGIN'))
        version = libraries.read(os.path.join(CAIRO, 'cairo-version.h'))
        numbers = [re.search(r'#define CAIRO_VERSION_%s (\d+)' % part, version).group(1)
                   for part in ('MAJOR', 'MINOR', 'MICRO')]
        self.assertTrue('cairo ' + '.'.join(numbers) in origin)

    def test_the_build_still_cannot_reach_font_tables_through_freetype(self):
        # "as built" stands for the Linux and Android builds only while
        # nothing defines these for them; a build that does must have the
        # subsetters' tests run for it as "with tables" is
        for top, dirs, files in os.walk(REPO):
            dirs[:] = [d for d in dirs if d not in ('.git', 'tools', 'libcairo', 'node_modules')]
            for name in files:
                if name.endswith(('.gyp', '.gypi')):
                    text = libraries.read_bytes_as_text(os.path.join(top, name))
                    self.assertFalse('HAVE_FT_LOAD_SFNT_TABLE' in text, name)
                    self.assertFalse('HAVE_FT_GET_X11_FONT_FORMAT' in text, name)

    def test_the_sources_are_the_builds(self):
        sources = cairo_sources(THIRDPARTY)
        self.assertTrue('src/cairo-ft-font.c' in sources)
        self.assertTrue('src/cairo-pdf-surface.c' in sources)
        self.assertTrue('src/cairo-pdf-ext.c' in sources)
        self.assertFalse('src/cairo-png.c' in sources)
        self.assertFalse('src/cairo-win32-font.c' in sources)
        self.assertFalse('src/pixman-region.c' in sources)
        self.assertFalse('src/pixman-sse2.c' in sources)
        for source in sources:
            self.assertTrue(os.path.isfile(os.path.join(CAIRO, source)), source)

    def test_the_answers_are_whole(self):
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.expected')))
        fixed = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.fixed')))
        self.assertEqual(['as built', 'with tables'], sorted(expected))
        names = [name for name, _ in pinned_fonts()]
        for build in expected:
            self.assertEqual(names, sorted(expected[build]), build)
            for font in expected[build]:
                self.assertEqual(sorted(SEEDS), sorted(expected[build][font]), font)
        # the Linux and Android builds made every one of these PDFs before
        self.assertFalse('as built' in fixed)
        # cairo.fixed holds an answer for each PDF the cairo of before
        # did not make, and for no other
        failed = [(b, f, s) for b in expected for f in expected[b] for s in expected[b][f]
                  if expected[b][f][s] == 'fails']
        held = [(b, f, s) for b in fixed for f in fixed[b] for s in fixed[b][f]]
        self.assertEqual(sorted(failed), sorted(held))
        for build, font, seed in held:
            self.assertTrue(re.fullmatch('[0-9a-f]{64}', fixed[build][font][seed]), (build, font, seed))

    def test_the_tiny_fonts_are_there(self):
        for path, start in ((TINY_CFF, b'OTTO'), (TINY_TYPE1, b'\x80\x01')):
            with open(path, 'rb') as f:
                self.assertEqual(start, f.read(len(start)), path)
        for font in libraries.font_files():
            self.assertFalse(font.startswith(os.path.relpath(FONTS, REPO).replace(os.sep, '/')), font)


@unittest.skipUnless(CAN_BUILD, WHY_NOT)
class Compiled(unittest.TestCase):
    """cairo_pdf with this cairo, both ways."""

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix='oxt-cairo-test-')
        cls.built = build_cairo(cls.work, THIRDPARTY)
        cls.tables = build_cairo(cls.work, THIRDPARTY, tables=True)
        cls.texts = write_texts(cls.work)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def damaged(self, name, data):
        path = os.path.join(self.work, name)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def assertClean(self, program, font, image='-', seed='3', glyphs=None, text=1):
        status, pdf, stderr = make_pdf(program, font, self.texts[text], image, seed, glyphs)
        self.assertTrue(status == 0, '%s: %s' % (os.path.basename(font), what_failed(stderr)))
        return pdf

    def test_the_pdfs_are_the_same(self):
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.expected')))
        fixed = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.fixed')))
        for build, program in (('as built', self.built), ('with tables', self.tables)):
            actual = pdf_digests(program, self.work)
            wrong = []
            for font in sorted(actual):
                for seed in sorted(actual[font]):
                    held = expected[build][font][seed]
                    if held == 'fails':
                        held = fixed[build][font][seed]
                    if actual[font][seed] != held:
                        wrong.append('%s (seed %s)' % (font, seed))
            self.assertEqual([], wrong, build)

    def test_the_tiny_fonts_go_through_the_subsetters(self):
        # (or the tests of damage below would test nothing)
        for font, built_as, tables_as in ((TINY_CFF, b'/FontFile3', b'/FontFile3'),
                                          (TINY_TYPE1, b'/FontFile3', b'/FontFile '),
                                          (ARIMO, b'/FontFile3', b'/FontFile2')):
            self.assertTrue(built_as in self.assertClean(self.built, font, text=0), font)
            self.assertTrue(tables_as in self.assertClean(self.tables, font, text=0), font)
        # a font copied into the PDF is smaller there than its outlines
        self.assertTrue(len(self.assertClean(self.tables, TINY_CFF, text=0))
                        != len(self.assertClean(self.built, TINY_CFF, text=0)))

    def test_a_glyph_that_stands_for_no_character(self):
        # A font's list of characters ends with U+FFFF, no character, which it
        # gives to its "missing" glyph. A glyph that comes without its text (or
        # with a NUL) is looked up there, and that was the end of the whole PDF
        for program in (self.built, self.tables):
            made = make_pdf(program, ARIMO, self.texts[0], '-', '2', '0,36,0')
            self.assertTrue(is_whole(*made), what_failed(made[2]))
        text = os.path.join(self.work, 'nul.txt')
        with open(text, 'wb') as f:
            f.write(b'A bullet \xe2\x80\xa2\0 and a NUL\n')
        for program in (self.built, self.tables):
            made = make_pdf(program, ARIMO, text)
            self.assertTrue(is_whole(*made), what_failed(made[2]))

    def test_a_jpeg_goes_into_the_pdf_as_it_is(self):
        with open(TINY_JPEG, 'rb') as f:
            jpeg = f.read()
        pdf = self.assertClean(self.built, ARIMO, TINY_JPEG)
        self.assertTrue(b'/Filter /DCTDecode' in pdf)
        self.assertTrue(jpeg in pdf)
        # tiny.jpg has no Adobe segment, so nothing inverts it
        self.assertFalse(b'/Decode [ 1 0 1 0 1 0 1 0 ]' in pdf)


@unittest.skipUnless(CAN_BUILD, WHY_NOT)
class Damaged(unittest.TestCase):
    """Files that made the cairo of before read or write outside its
    memory, each named for the change that stops it."""

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix='oxt-cairo-test-')
        cls.program = build_cairo(cls.work, THIRDPARTY, tables=True)
        cls.texts = write_texts(cls.work)
        with open(ARIMO, 'rb') as f:
            cls.arimo = f.read()
        with open(TINY_CFF, 'rb') as f:
            cls.cff = f.read()
        with open(TINY_TYPE1, 'rb') as f:
            cls.type1 = f.read()
        with open(TINY_JPEG, 'rb') as f:
            cls.jpeg = f.read()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def clean(self, name, data, image=None, glyphs=None, seeds=SEEDS, timeout=120):
        """The PDFs made with the file, one for each seed, once each has
        ended cleanly."""
        path = os.path.join(self.work, name)
        with open(path, 'wb') as f:
            f.write(data)
        pdfs = []
        for seed in seeds:
            status, pdf, stderr = make_pdf(self.program, ARIMO if image else path, self.texts[1],
                                           path if image else '-', seed, glyphs, timeout)
            self.assertTrue(status == 0, '%s, seed %s: %s' % (name, seed, what_failed(stderr)))
            pdfs.append(pdf)
        return pdfs

    def changed(self, data, at, value):
        changed = bytearray(data)
        changed[at] = value
        return bytes(changed)

    def sweep(self, name, data, places, values):
        """Every place set to every value, one at a time; the names of
        what did not end cleanly."""
        jobs = sorted(set((at, value) for at in places for value in values(data[at]) if value != data[at]))

        def one(job):
            at, value = job
            path = os.path.join(self.work, '%d-%d-%s' % (at, value, name))
            with open(path, 'wb') as f:
                f.write(self.changed(data, at, value))
            try:
                status, _, stderr = make_pdf(self.program, path, self.texts[1], '-', '3')
            finally:
                os.remove(path)
            return None if status == 0 else 'byte %d as %d: %s' % (at, value, what_failed(stderr))

        with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
            return [wrong for wrong in pool.map(one, jobs) if wrong]

    # JPEG

    def test_a_jpeg_that_ends_in_its_frame_header(self):
        frame = jpeg_frame(self.jpeg)
        for length in range(frame + 2, frame + 12):
            self.clean('frame-%d.jpg' % length, self.jpeg[:length], image=True)

    def test_a_jpeg_that_ends_in_a_segments_length(self):
        frame = jpeg_frame(self.jpeg)
        for tail in (b'\xff\xe1', b'\xff\xe1\x7f', b'\xff\xe1\xff\xff', b'\xff\xee\x00', b'\xff\xee\x00\x0e\x41\x64'):
            self.clean('tail-%d.jpg' % len(tail), self.jpeg[:frame] + tail, image=True)

    def test_a_jpeg_whose_segment_says_it_is_longer_than_the_file(self):
        self.clean('long.jpg', self.jpeg[:4] + b'\xff\xff' + self.jpeg[6:20], image=True)

    def test_a_cmyk_jpeg_without_an_adobe_segment_is_not_inverted(self):
        # (is_adobe was never set for such a file, and was read)
        frame = jpeg_frame(self.jpeg)
        self.assertEqual(3, self.jpeg[frame + 9])
        cmyk = self.changed(self.jpeg, frame + 9, 4)
        path = os.path.join(self.work, 'cmyk.jpg')
        with open(path, 'wb') as f:
            f.write(cmyk)
        for _ in range(3):
            status, pdf, stderr = make_pdf(self.program, ARIMO, self.texts[0], path, '3')
            self.assertTrue(status == 0, what_failed(stderr))
            self.assertTrue(b'/DeviceCMYK' in pdf)
            self.assertFalse(b'/Decode [ 1 0 1 0 1 0 1 0 ]' in pdf)

    # TrueType

    def test_a_truetype_font_whose_glyphs_are_all_used(self):
        offset, _ = sfnt_tables(self.arimo)[b'maxp']
        for count in (1, 2, 3, 8):
            font = bytearray(self.arimo)
            struct.pack_into('>H', font, offset + 4, count)
            self.clean('few-%d.ttf' % count, bytes(font), glyphs=','.join(str(g) for g in range(count)))

    def test_a_name_table_that_points_outside_itself(self):
        offset, length = sfnt_tables(self.arimo)[b'name']
        count = struct.unpack('>H', self.arimo[offset + 2:offset + 4])[0]
        for field, value in ((8, 0xFFFF), (10, 0xFFFF), (8, 0x8000)):
            font = bytearray(self.arimo)
            for record in range(count):
                struct.pack_into('>H', font, offset + 6 + 12 * record + field, value)
            self.clean('name-%d-%x.ttf' % (field, value), bytes(font))
        # more records than the table holds, and strings said to start far on
        font = bytearray(self.arimo)
        struct.pack_into('>HH', font, offset + 2, 0xFFFF, 0xFFFF)
        self.clean('name-count.ttf', bytes(font))

    def test_a_cmap_subtable_shorter_than_its_header(self):
        offset, _ = sfnt_tables(self.arimo)[b'cmap']
        for record in range(struct.unpack('>H', self.arimo[offset + 2:offset + 4])[0]):
            platform, encoding, start = struct.unpack('>HHI', self.arimo[offset + 4 + 8 * record:offset + 12 + 8 * record])
            if (platform, encoding) == (3, 1):
                break
        else:
            self.fail('no Windows Unicode cmap in Arimo')
        self.assertEqual(4, struct.unpack('>H', self.arimo[offset + start:offset + start + 2])[0])
        for length in (0, 4, 8, 14, 23):
            font = bytearray(self.arimo)
            struct.pack_into('>H', font, offset + start + 2, length)
            self.clean('cmap-%d.ttf' % length, bytes(font))

    # CFF

    def test_every_byte_of_a_cff_fonts_tables_changed(self):
        tables = sfnt_tables(self.cff)
        places = []
        for tag in (b'CFF ', b'name', b'cmap', b'maxp'):
            offset, length = tables[tag]
            places += range(offset, offset + length)
        wrong = self.sweep('cff.otf', self.cff, places,
                           lambda byte: (0, 1, 0x7F, 0x80, 0xFF, (byte + 1) % 256, (byte - 1) % 256, byte ^ 0x10))
        self.assertEqual([], wrong[:10])

    def test_a_cff_font_cut_short(self):
        offset, length = sfnt_tables(self.cff)[b'CFF ']
        for cut in range(4, length, 7):
            font = bytearray(self.cff)
            # (the table's length in the font's directory)
            for i in range(struct.unpack('>H', font[4:6])[0]):
                if font[12 + 16 * i:16 + 16 * i] == b'CFF ':
                    struct.pack_into('>I', font, 24 + 16 * i, cut)
            self.clean('cut-%d.otf' % cut, bytes(font[:offset + cut]) + bytes(font[offset + length:]), seeds=('3',))

    # Type 1

    def test_a_type1_font_shown_with_characters_it_does_not_have(self):
        # (texts[1] has several; each is the font's .notdef, and the
        # widths were made for one glyph fewer than were asked for)
        self.clean('whole.pfb', self.type1)

    def test_a_type1_segment_longer_than_the_file(self):
        for at in (2, 3, 4, 5):
            for value in (0xFF, 0x7F):
                self.clean('segment-%d-%x.pfb' % (at, value), self.changed(self.type1, at, value))
        for cut in (1, 2, 5, 6, 7, 40, len(self.type1) // 2, len(self.type1) - 3):
            self.clean('cut-%d.pfb' % cut, self.type1[:cut])

    def test_every_third_byte_of_a_type1_font_changed(self):
        wrong = self.sweep('type1.pfb', self.type1, range(0, len(self.type1), 3),
                           lambda byte: (0, 0x80, 0xFF, (byte + 1) % 256, byte ^ 0x10))
        self.assertEqual([], wrong[:10])

    def type1_with(self, tail, subrs=None):
        """The tiny Type 1 font with tail after the endchar of its A (texts[1]
        has an A). FreeType draws a glyph only as far as its endchar, and
        cairo's subsetter reads all of it, so the tail reaches cairo alone;
        before an endchar, FreeType refuses most of these glyphs and cairo
        then never subsets the font. subrs: the font's subroutines."""
        _, advance, box = [glyph for glyph in make_fonts.GLYPHS if glyph[0] == 'A'][0]
        return make_fonts.type1({'A': make_fonts.charstring(advance, box) + tail}, subrs)

    def test_the_type1_fonts_made_here_are_subset(self):
        # (or the tests below would test nothing)
        self.assertEqual(self.type1, make_fonts.type1())
        for pdf in self.clean('box.pfb', self.type1_with(b'')):
            self.assertTrue(b'/FontFile ' in pdf)

    def test_a_type1_charstring_that_ends_in_an_escape(self):
        # (the fuzzer's find of six nights: the escape's second byte was
        # read from past the charstring)
        self.clean('escape.pfb', self.type1_with(T1_ESCAPE))

    def test_a_type1_pop_onto_a_full_stack(self):
        # (it wrote the othersubr's argument over the stack's count, and
        # the next number went wherever that count said)
        n = make_fonts.number
        self.clean('pop.pfb', self.type1_with(n(2147483647) * 3 + n(2) + n(3) + T1_CALLOTHERSUBR
                                              + n(1) * 24 + T1_POP + n(5) * 3))

    def test_a_type1_subroutine_that_calls_itself(self):
        n = make_fonts.number
        self.clean('itself.pfb', self.type1_with(n(0) + T1_CALLSUBR, [n(0) + T1_CALLSUBR + T1_RETURN]))

    def test_type1_subroutines_that_each_call_the_next_many_times(self):
        # (20 ** 10 calls, which took forever)
        n = make_fonts.number
        subrs = [(n(i + 1) + T1_CALLSUBR) * 20 + T1_RETURN for i in range(10)] + [T1_RETURN]
        self.clean('many.pfb', self.type1_with(n(0) + T1_CALLSUBR, subrs), timeout=30)

    def test_type1_subroutines_nested_64_deep_are_still_subset(self):
        n = make_fonts.number
        for depth, subset in ((2, True), (64, True), (65, False)):
            subrs = [n(i + 1) + T1_CALLSUBR + T1_RETURN for i in range(depth - 1)] + [T1_RETURN]
            for pdf in self.clean('deep-%d.pfb' % depth, self.type1_with(n(0) + T1_CALLSUBR, subrs)):
                self.assertEqual(subset, b'/FontFile ' in pdf, depth)
        # a call that succeeds after the one that went too deep does not
        # undo the refusal (it did, and the font was copied without the
        # subroutine past the limit)
        subrs = [n(i + 1) + T1_CALLSUBR + T1_RETURN for i in range(64)] + [T1_RETURN]
        for pdf in self.clean('deep-then.pfb', self.type1_with(n(0) + T1_CALLSUBR + n(64) + T1_CALLSUBR, subrs)):
            self.assertFalse(b'/FontFile ' in pdf)


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--pin':
        pin(sys.argv[2])
    elif sys.argv[1:] == ['--pin-fixed']:
        pin_fixed()
    else:
        unittest.main()
