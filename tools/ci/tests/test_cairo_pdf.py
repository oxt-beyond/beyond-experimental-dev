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

cairo here is the release that thirdparty/libcairo/ORIGIN names, with
OXT-Beyond's changes (oxt-beyond.patch, beside it). It reads two things a
stack can bring:

- a JPEG, whose header it reads to say what the PDF's image is;
- a font, whose tables or Type 1 data it copies into the PDF, but for the
  glyphs that the document does not use (the TrueType, CFF and Type 1
  "subsetters").

thirdparty/cairo_pdf.c makes a PDF as revpdfprinter does on Linux and
Android, which is where FreeType reads the fonts. It is built here twice
with the sources and the settings of the build, FreeType and zlib from
thirdparty/ too: once "as built", and once "with checks", the compiler's of
addresses in all of it and of undefined behaviour in cairo.

Compiled.test_the_pdfs_are_the_same holds every PDF of both to
thirdparty/cairo.expected: SHA-256 of the PDFs of every font file of the
repository and of the three fonts of thirdparty/fonts/, made with the
release as it is, without OXT-Beyond's changes, by

  python3 tools/ci/tests/test_cairo_pdf.py --pin

(which takes oxt-beyond.patch back in a copy). So no change of ours changes
the PDF of a sound font. A PDF is held without its cross-reference table,
and without the page's number that the release writes in a comment
(OXT-Beyond's does not), which moves what comes after it. Those PDFs are of
version 1.4, and the other tests' of 1.5, as revpdfprinter's: the release
packs its objects away from 1.5 on, OXT-Beyond's only from 1.6 on.

Damaged holds the changes one by one: for each, a file that made a cairo
without it read or write outside its memory, take forever, or give up the
whole document for a font that it could have drawn in another way. The
file must now end cleanly, with a whole PDF. Linux with a C compiler;
skipped elsewhere. The checks of the sources run everywhere.

OnMacOS builds what cairo has for macOS, which reads macOS' own fonts, and
prints a page with it (thirdparty/cairo_quartz.c). macOS only.
"""

import ast
import concurrent.futures
import hashlib
import json
import math
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import test_thirdparty_libraries as libraries  # noqa: E402

FIXTURES = libraries.FIXTURES
REPO = libraries.REPO
THIRDPARTY = libraries.THIRDPARTY
CAIRO = os.path.join(THIRDPARTY, 'libcairo')
FONTS = os.path.join(FIXTURES, 'fonts')
sys.path.insert(0, FONTS)
sys.path.insert(0, os.path.dirname(HERE))

import make_fonts  # noqa: E402
import pdf_page  # noqa: E402

TINY_CFF = os.path.join(FONTS, 'oxt-tiny-cff.otf.fixture')
TINY_CID = os.path.join(FONTS, 'oxt-tiny-cid.otf.fixture')
TINY_TYPE1 = os.path.join(FONTS, 'oxt-tiny.pfb.fixture')
TINY_JPEG = os.path.join(REPO, 'tests', 'lcs-input-files', 'tiny.jpg')
ARIMO = os.path.join(REPO, 'engine', 'rsrc', 'emscripten-desktop-fonts', 'Arimo-Regular.ttf')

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
# and Type 2's, for the CFF ones
T2_CALLSUBR, T2_RETURN, T2_ENDCHAR, T2_CALLGSUBR = b'\x0a', b'\x0b', b'\x0e', b'\x1d'

CAN_BUILD = libraries.CAN_COMPILE
WHY_NOT = libraries.WHY_NOT


def cairo_target():
    """The settings of libcairo.gyp for a build of the library itself."""
    data = ast.literal_eval(libraries.read(os.path.join(CAIRO, 'libcairo.gyp')))
    return data['targets'][0]['conditions'][0][1]


def cairo_sources(system):
    """The .c files that the build for a system compiles, by libcairo.gyp."""
    target = cairo_target()
    sources = list(target['sources'])
    for condition, settings in target['conditions']:
        if '"%s"' % system in condition:
            sources += settings.get('sources', [])
    return [source for source in sources if source.endswith('.c')]


def zlib_sources(thirdparty):
    return sorted(set(re.findall(r"'(src/[a-z0-9_]+\.c)'", libraries.read(os.path.join(thirdparty, 'libz', 'libz.gyp')))))


# What Clang since version 16 (Android's too) and GCC since 14 refuse to
# compile, where older ones only warn
REFUSED = ['-Werror=' + what for what in ('int-conversion', 'incompatible-pointer-types',
                                          'implicit-function-declaration', 'implicit-int')]


def archive_of(objdir, root, sources, flags):
    """lib.a of the sources, compiled several at a time."""
    os.makedirs(objdir, exist_ok=True)

    def one(numbered):
        number, source = numbered
        obj = os.path.join(objdir, '%03d.o' % number)
        done = subprocess.run([libraries.compiler(), '-c', '-O1'] + REFUSED + flags
                              + [os.path.join(root, source), '-o', obj], stderr=subprocess.PIPE)
        if done.returncode != 0:
            raise AssertionError('%s does not compile:\n%s' % (source, done.stderr.decode(errors='replace')))
        return obj

    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        objects = list(pool.map(one, enumerate(sources)))
    archive = os.path.join(objdir, 'lib.a')
    subprocess.run(['ar', 'rcs', archive] + objects, check=True)
    return archive


def build_cairo(work, cairo_root=CAIRO, checks=False):
    """cairo_pdf, built with a cairo's sources and thirdparty/'s FreeType
    and zlib. checks: "with checks", else "as built" (see the top)."""
    name = 'cairo-checks' if checks else 'cairo-built'
    addresses = ['-g', '-fsanitize=address', '-fno-omit-frame-pointer'] if checks else []
    # (undefined behaviour ends the program too)
    flags = addresses + (['-fsanitize=undefined', '-fno-sanitize-recover=undefined'] if checks else [])
    freetype_root = os.path.join(THIRDPARTY, 'libfreetype')
    zlib_root = os.path.join(THIRDPARTY, 'libz')
    zlib_include = ['-I' + os.path.join(zlib_root, 'include'), '-I' + os.path.join(zlib_root, 'src')]
    freetype_include = ['-I' + os.path.join(freetype_root, 'include')]
    zlib = archive_of(os.path.join(work, name, 'z'), zlib_root, zlib_sources(THIRDPARTY), addresses + zlib_include)
    freetype = archive_of(os.path.join(work, name, 'freetype'), freetype_root,
                          libraries.gyp_c_sources(os.path.join(freetype_root, 'libfreetype.gyp')),
                          addresses + ['-DFT2_BUILD_LIBRARY', '-I' + os.path.join(freetype_root, 'src')]
                          + freetype_include + zlib_include)
    target = cairo_target()
    defines = ['-D' + define for define in target['defines']] + ['-DNDEBUG']
    includes = ['-I' + os.path.join(cairo_root, folder) for folder in target['include_dirs']]
    includes += freetype_include + zlib_include
    # (pixman, which scales pictures, shifts numbers below zero to the left. C
    # leaves open what that gives, and each compiler that builds it says what)
    archives = [archive_of(os.path.join(work, name, folder), cairo_root,
                           [source for source in cairo_sources('linux') if source.startswith(folder + '/')],
                           flags + more + defines + includes)
                for folder, more in (('src', []), ('pixman', ['-fno-sanitize=shift-base'] if checks else []))]
    program = os.path.join(work, name, 'cairo_pdf')
    subprocess.run([libraries.compiler(), '-O1', '-w'] + flags + defines + includes
                   + [os.path.join(FIXTURES, 'cairo_pdf.c')] + archives + [freetype, zlib, '-lm', '-o', program], check=True)
    return program


def write_texts(work):
    paths = []
    for number, text in enumerate(TEXTS):
        path = os.path.join(work, 'text%d.txt' % number)
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        paths.append(path)
    return paths


def make_pdf(program, font, text, image='-', seed='2', glyphs=None, timeout=120, options=()):
    """(exit status, the PDF, what the program wrote to stderr); options:
    cairo_pdf.c's."""
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1')
    result = subprocess.run([program] + list(options) + [font, text, image, seed] + ([glyphs] if glyphs else []),
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env, timeout=timeout)
    return result.returncode, result.stdout, result.stderr.decode('utf-8', 'replace')


def what_failed(status, stderr):
    """None, if the program ended cleanly and cairo made the whole PDF, or
    FreeType did not take the font (there is no PDF then); else what went
    wrong, in a line."""
    lines = stderr.strip().split('\n')
    if status == 0 and lines[-1] in ('status 0 no error has occurred', ''):
        return None
    found = [line for line in lines if line.startswith('SUMMARY: ') or ': runtime error: ' in line]
    return (found or lines)[0] or 'exit status %d' % status


def pinned_fonts():
    """(name in the answers, path) of every font whose PDFs are held."""
    fonts = [(font, os.path.join(REPO, font)) for font in libraries.font_files()]
    fonts += [(os.path.basename(path), path) for path in (TINY_CFF, TINY_CID, TINY_TYPE1)]
    return sorted(fonts)


def held_part(pdf):
    """What cairo.expected holds of a PDF (see the top)."""
    return re.sub(rb'(<< /Type /Page) % \d+\n', rb'\1\n', pdf[:pdf.rindex(b'\nxref\n')])


def pdf_digests(program, work):
    """{font: {seed: SHA-256 of the PDF's held part, or 'fails'}}; a seed's
    text and image are fixed by the seed."""
    texts = write_texts(work)
    jobs = [(name, path, seed) for name, path in pinned_fonts() for seed in SEEDS]

    def one(job):
        name, path, seed = job
        odd = int(seed) & 1
        status, pdf, stderr = make_pdf(program, path, texts[odd], TINY_JPEG if odd else '-', seed, options=['-4'])
        whole = what_failed(status, stderr) is None and pdf.startswith(b'%PDF')
        return name, seed, hashlib.sha256(held_part(pdf)).hexdigest() if whole else 'fails'

    digests = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as pool:
        for name, seed, digest in pool.map(one, jobs):
            digests.setdefault(name, {})[seed] = digest
    return digests


def pin():
    """Writes cairo.expected with the release: our cairo, with our changes
    taken back."""
    work = tempfile.mkdtemp()
    try:
        release = os.path.join(work, 'release')
        shutil.copytree(CAIRO, release)
        with open(os.path.join(release, 'oxt-beyond.patch'), 'rb') as f:
            subprocess.run(['patch', '-R', '-p0', '-s'], stdin=f, cwd=release, check=True)
        libraries.write_json(os.path.join(FIXTURES, 'cairo.expected'), pdf_digests(build_cairo(work, release), work))
    finally:
        shutil.rmtree(work)


def pdf_objects(pdf):
    """{number: bytes} of the objects of a PDF of cairo's."""
    return {int(m.group(1)): m.group(2) for m in re.finditer(rb'^(\d+) 0 obj\n(.*?)\nendobj$', pdf, re.S | re.M)}


def pdf_streams(pdf):
    """The data of the streams of a PDF of cairo's that are packed, unpacked."""
    return [zlib.decompress(m.group(1)) for m in re.finditer(rb'/FlateDecode\n(?:(?!endobj).)*?>>\nstream\n(.*?)\nendstream',
                                                             pdf, re.S)]


def pdf_pages(objects):
    """The numbers of the pages' objects, in order."""
    kids = [data for data in objects.values() if b'/Type /Pages' in data][0]
    return [int(n) for n in re.findall(rb'(\d+) 0 R', re.search(rb'/Kids \[(.*?)\]', kids, re.S).group(1))]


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

    def test_changes_are_marked_and_in_the_patch(self):
        """Every file of the library that OXT-Beyond changed says so where it
        does, the patch holds those files and no others, and what the patch
        adds is in them: the next update finds every change."""
        marked = set()
        for top, _, names in os.walk(CAIRO):
            for name in names:
                path = os.path.join(top, name)
                if top != CAIRO and 'OXT-Beyond' in libraries.read_bytes_as_text(path):
                    marked.add(os.path.relpath(path, CAIRO).replace(os.sep, '/'))
        # (these are ours: the build of a release makes its own)
        marked -= {'src/config.h', 'include/cairo-features.h', 'pixman/pixman-config.h'}
        patch = libraries.read(os.path.join(CAIRO, 'oxt-beyond.patch'))
        self.assertEqual(marked, set(re.findall(r'^\+\+\+ (\S+)', patch, re.M)))
        added = {}
        for line in patch.split('\n'):
            if line.startswith('+++ '):
                name = line.split()[1]
                lines = libraries.read(os.path.join(CAIRO, name)).split('\n')
            elif line.startswith('+') and line[1:].strip():
                self.assertIn(line[1:], lines, name)
                added[name] = added.get(name, 0) + 1
        self.assertEqual(set(added), marked)

    def test_origin_says_which_cairo_and_which_pixman_this_is(self):
        origin = libraries.read(os.path.join(CAIRO, 'ORIGIN'))
        for name, header, macro in (('cairo', 'include/cairo-version.h', 'CAIRO_VERSION'),
                                    ('pixman', 'pixman/pixman-version.h', 'PIXMAN_VERSION')):
            text = libraries.read(os.path.join(CAIRO, header))
            numbers = [re.search(r'#define %s_%s (\d+)' % (macro, part), text).group(1)
                       for part in ('MAJOR', 'MINOR', 'MICRO')]
            self.assertTrue('%s %s' % (name, '.'.join(numbers)) in origin, name)

    def test_every_source_is_built_somewhere(self):
        built = set()
        for system in ('linux', 'android', 'mac', 'win'):
            sources = cairo_sources(system)
            self.assertEqual(sorted(set(sources)), sorted(sources), system)
            built.update(sources)
        there = set()
        for folder in ('src', 'src/win32', 'pixman'):
            there.update(folder + '/' + name for name in os.listdir(os.path.join(CAIRO, folder)) if name.endswith('.c'))
        # (pixman-region.c is a part of three of the others)
        self.assertEqual(there - {'pixman/pixman-region.c'}, built)
        self.assertEqual(cairo_sources('linux'), cairo_sources('android'))

    def test_a_mac_checks_it_when_it_changes(self):
        import yaml
        workflow = yaml.safe_load(libraries.read(os.path.join(REPO, '.github', 'workflows', 'ci-checks-other-os.yml')))
        triggers = workflow[True] if True in workflow else workflow['on']
        for event in ('push', 'pull_request'):
            self.assertIn('thirdparty/libcairo/**', triggers[event]['paths'])

    def test_the_answers_are_whole(self):
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.expected')))
        self.assertEqual([name for name, _ in pinned_fonts()], sorted(expected))
        for font in expected:
            self.assertEqual(sorted(SEEDS), sorted(expected[font]), font)
            for seed in SEEDS:
                self.assertTrue(re.fullmatch('[0-9a-f]{64}', expected[font][seed]), (font, seed))

    def test_the_tiny_fonts_are_there(self):
        for path, start in ((TINY_CFF, b'OTTO'), (TINY_CID, b'OTTO'), (TINY_TYPE1, b'\x80\x01')):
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
        cls.built = build_cairo(cls.work)
        cls.checked = build_cairo(cls.work, checks=True)
        cls.texts = write_texts(cls.work)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def pdf(self, font, image='-', seed='3', text=1, options=()):
        """The PDF, which both programs must make alike. text: one of the two, or
        a file."""
        pdfs = []
        for program in (self.built, self.checked):
            status, pdf, stderr = make_pdf(program, font, self.texts[text] if isinstance(text, int) else text, image,
                                           seed, options=options)
            self.assertEqual(None, what_failed(status, stderr), os.path.basename(font))
            pdfs.append(pdf)
        self.assertTrue(pdfs[0] == pdfs[1])
        return pdfs[0]

    def test_the_pdfs_are_the_same(self):
        expected = json.loads(libraries.read(os.path.join(FIXTURES, 'cairo.expected')))
        for program in (self.built, self.checked):
            actual = pdf_digests(program, self.work)
            wrong = ['%s (seed %s)' % (font, seed) for font in sorted(actual) for seed in sorted(actual[font])
                     if actual[font][seed] != expected[font][seed]]
            self.assertEqual([], wrong, program)

    def test_a_font_goes_into_the_pdf_as_what_it_is(self):
        # (or the tests of damage below would test nothing)
        for font, kinds in ((TINY_CFF, (b'/FontFile3', b'/Subtype /Type1C')),
                            (TINY_CID, (b'/FontFile3', b'/Subtype /CIDFontType0C')),
                            (TINY_TYPE1, (b'/FontFile ', b'/Subtype /Type1\n')),
                            (ARIMO, (b'/FontFile2', b'/Subtype /TrueType'))):
            pdf = self.pdf(font, text=0, seed='2')
            for kind in kinds:
                self.assertTrue(kind in pdf, (os.path.basename(font), kind))

    def test_a_jpeg_goes_into_the_pdf_as_it_is(self):
        with open(TINY_JPEG, 'rb') as f:
            jpeg = f.read()
        pdf = self.pdf(ARIMO, TINY_JPEG)
        self.assertTrue(b'/Filter /DCTDecode' in pdf)
        self.assertTrue(jpeg in pdf)
        # tiny.jpg has no Adobe segment, so nothing inverts it
        self.assertFalse(b'/Decode [ 1 0 1 0 1 0 1 0 ]' in pdf)

    def test_the_document_is_in_the_open(self):
        """PDF 1.5, as from cairo 1.15.2, and nothing but data is packed: a
        script can look for its pages, its links and its title."""
        pdf = self.pdf(ARIMO, text=0, seed='2', options=['-l'])
        self.assertTrue(pdf.startswith(b'%PDF-1.5\n'), pdf[:9])
        self.assertFalse(b'/ObjStm' in pdf or b'/Type /XRef' in pdf)
        self.assertTrue(re.search(rb'\nxref\n0 \d+\n0000000000 65535 f *\n', pdf))
        self.assertTrue(b'\ntrailer\n' in pdf)

    def test_the_text_behind_letters_that_several_characters_make(self):
        """What a reader copies, searches for and reads aloud. (cairo writes
        it from PDF 1.5 on.)"""
        pdf = self.pdf(ARIMO, text=0, seed='2', options=['-c'])
        drawing = b'\n'.join(data for data in pdf_streams(pdf) if b'BT\n' in data)
        behind = re.findall(rb'/Span << /ActualText <(\w+)> >> BDC\n((?:(?!EMC).)*)EMC', drawing, re.S)
        # (what is outside the page is not drawn, and has its text so too)
        self.assertEqual([(b'feff00650301', b'e'), (b'feff0e33', b'ox')],
                         [(text, b''.join(re.findall(rb'\((.*?)\)', letters))) for text, letters in behind if letters])

    def test_letters_that_are_outlines_are_in_their_places(self):
        """cairo works out where a letter is from how wide those before it are.
        For a font that goes into the document as outlines the release writes
        the widths without their fractions, and the letters of a long line end
        up to the left of where they were put. (Arimo has 2048 units, so that
        few of its letters are as wide as a whole number of thousandths.)"""
        pdf = self.pdf(ARIMO, text=0, seed='2', options=['-o'])
        self.assertFalse(b'/FontFile2' in pdf)
        lines = {}
        for number, page in enumerate(pdf_page.Shown(pdf).pages):
            for letter in pdf_page.letters(page.marks):
                # (with whole widths, the letter says where it is in another way)
                size, (x, y) = (letter.get('place') or letter['in line'])[0], letter.at
                lines.setdefault((number, y, size), []).append(x)
        self.assertGreater(max(map(len, lines.values())), 24)
        for (_, _, size), places in lines.items():
            for i, x in enumerate(places):
                self.assertAlmostEqual(10 + 0.6 * size * i, x, delta=0.0035 * size, msg=(size, i))

    def test_an_emoji_is_where_it_was_drawn_for(self):
        """A picture of a font, in other sizes than its own: on the pixels that
        it touches there, of which each point of the page has 300 / 72. (The
        release had it a pixel too low, and one that begins left of its place a
        pixel too far to the right; and a pixel was a point.)"""
        # (one picture is inside its letter's place, the other around it; and with
        # 23 pixels, none of the edges is between two pixels in another size)
        sizes, pixels = set(), 23
        pictures = {'A': (23, 2, 15, 18, 16), '\U0001f600': (25, -1, 17, 21, 21)}
        font, text = os.path.join(self.work, 'colour.ttf'), os.path.join(self.work, 'colour.txt')
        with open(font, 'wb') as f:
            f.write(make_fonts.colour(pictures, pixels))
        with open(text, 'w', encoding='utf-8', newline='\n') as f:
            f.write('A\U0001f600A\n' * 12)
        for page in pdf_page.Shown(self.pdf(font, text=text, seed='2')).pages:
            letters = pdf_page.letters(page.marks)
            self.assertEqual(12, len(letters))
            for letter in letters:
                size = letter['place'][0]
                sizes.add(size)
                picture, = letter['marks']
                self.assertEqual('picture', picture.kind)
                in_a_point = 300 / 72
                _, left, top, width, height = [n * size * in_a_point / pixels for n in pictures[letter['characters']]]
                wanted = (math.floor(left), math.floor(top - height), math.ceil(left + width), math.ceil(top))
                for is_at, should_be in zip(picture.around, wanted):
                    self.assertAlmostEqual(should_be / in_a_point, is_at, 2,
                                           (size, letter['characters'], picture.around, wanted))
                self.assertEqual((wanted[2] - wanted[0], wanted[3] - wanted[1]), picture['pixels'].size)
        self.assertGreater(len(sizes), 6)

    def test_a_very_large_emoji(self):
        """It has no more pixels than are of use: 640 for the font's size, or
        one for each point of the page."""
        font, text = os.path.join(self.work, 'large.ttf'), os.path.join(self.work, 'large.txt')
        with open(font, 'wb') as f:
            f.write(make_fonts.colour({'A': (23, 0, 23, 23, 23)}, 23))
        with open(text, 'w', encoding='utf-8', newline='\n') as f:
            f.write('A\n')
        for times, wanted in ((1, lambda size: size * 300 / 72), (10, lambda size: 640), (30, lambda size: size)):
            page = pdf_page.Shown(self.pdf(font, text=text, seed='2', options=['-s%d' % times])).pages[0]
            letter = pdf_page.letters(page.marks)[0]
            pixels = math.ceil(wanted(letter['place'][0]) - 0.001)
            self.assertEqual((pixels, pixels), letter['marks'][0]['pixels'].size, letter['place'])

    def test_links_are_where_they_were_put(self):
        """On pages of three heights (300, 310 and 320), and not to whole
        points; with the border of no width in both the ways that readers
        know."""
        pdf = self.pdf(ARIMO, text=0, seed='2', options=['-l'])
        objects = pdf_objects(pdf)
        pages = pdf_pages(objects)
        self.assertEqual(3, len(pages))
        # (as from cairo 1.15.2: scripts count the pages by this line)
        self.assertEqual(3, pdf.count(b'/Type /Page\n'))
        for number, page in enumerate(pages):
            height = 300 + 10 * number
            annotations = re.search(rb'/Annots \[(.*?)\]', objects[page]).group(1)
            links = [objects[int(n)] for n in re.findall(rb'(\d+) 0 R', annotations)]
            self.assertEqual(3, len(links))
            for link, (top, tall, where) in zip(links, (
                    (10.25, 20, b'/Dest (first)'), (40, 20.5, b'/Dest (second)' if number else b'/Dest ['),
                    (70, 20, b'/URI (http://example.com/a\\(b\\))'))):
                box = [float(n) for n in re.search(rb'/Rect \[ (.*?) \]', link).group(1).split()]
                self.assertEqual([10, height - top - tall, 110, height - top], box)
                self.assertTrue(where in link, (where, link))
                self.assertTrue(b'/Border [ 0 0 0 ]' in link and b'/BS << /W 0 >>' in link)

    def test_an_anchor_given_twice_is_where_it_was_given_last(self):
        pdf = self.pdf(ARIMO, text=0, seed='2', options=['-l'])
        objects = pdf_objects(pdf)
        pages = pdf_pages(objects)
        names = [data for data in objects.values() if data.startswith(b'<< /Names [')]
        self.assertEqual([b'<< /Names [\n   (first) [%d 0 R /XYZ 10 279.5 0]\n   (second) [%d 0 R /XYZ 10 299.5 0]\n  ]\n>>'
                          % (pages[0], pages[2])], names)

    def test_the_bookmarks_that_are_shown_are_counted(self):
        # ("Start" is open, and shows the two in it)
        objects = pdf_objects(self.pdf(ARIMO, text=0, seed='2', options=['-l'])).values()
        outlines = [data for data in objects if b'/Type /Outlines' in data]
        self.assertEqual(1, len(outlines))
        self.assertTrue(outlines[0].endswith(b'/Count 3\n>>'), outlines[0])
        for title, count in ((b'Start', b'/Count 2\n'), (b'Chapter', None), (b'Last', None)):
            entry = [data for data in objects if data.startswith(b'<< /Title (%s)' % title)]
            self.assertEqual(1, len(entry), title)
            self.assertTrue(count in entry[0] if count else b'/Count' not in entry[0], entry[0])

    def test_the_information_about_the_document(self):
        information = [data for data in pdf_objects(self.pdf(ARIMO, text=0, seed='2', options=['-l'])).values()
                       if b'/Producer' in data]
        self.assertEqual([b'<<\n   /Title (A title \\(with brackets\\) \\\\ and more)\n'
                          b'   /Author <FEFF03A900200061006E00640020D83DDE00>\n'
                          b'   /CreationDate (20260102030405Z)\n   /Producer (cairo_pdf.c)\n>>'], information)

    def test_a_face_is_given_back_as_it_was(self):
        """The FT_Face that the font was made from: Pango's, on Linux, which
        the engine reads the height of a font from. (The release leaves it at
        the size and the transform that it needed last.)"""
        for font in (ARIMO, TINY_CFF, TINY_CID, TINY_TYPE1):
            _, _, stderr = make_pdf(self.built, font, self.texts[1], '-', '3')
            self.assertEqual('status 0 no error has occurred\n', stderr)

    def test_letters_of_any_size(self):
        """A letter larger than 32767 pixels, the most that FreeType makes a
        picture of: none is made. (The release made one of every letter, at
        its size, and used none of them; that lost this document, and took
        gigabytes for the text of a large poster.)"""
        for font in (ARIMO, TINY_CFF, TINY_CID, TINY_TYPE1):
            self.pdf(font, text=0, seed='2', options=['-s1500'])

    def test_a_disk_that_is_full(self):
        """Wherever it happens: the document ends with that error, and the
        program does not. (While the document was being finished, it did.)"""
        whole = len(self.pdf(ARIMO, text=0, seed='2', options=['-l']))
        for room in list(range(0, whole, 401)) + [whole - 1]:
            status, _, stderr = make_pdf(self.checked, ARIMO, self.texts[0], '-', '2', options=['-l', '-f%d' % room])
            self.assertEqual((0, 'status 11 error while writing to output stream'),
                             (status, what_failed(status, stderr)), room)


@unittest.skipUnless(sys.platform == 'darwin' and libraries.compiler(), 'builds with macOS\' own fonts: macOS only')
class OnMacOS(unittest.TestCase):
    """cairo's part for macOS, which no other system can build. (The engine's
    build does, but not before a change is ready, and an hour passes before it
    prints anything.)"""

    @classmethod
    def setUpClass(cls):
        work = tempfile.mkdtemp(prefix='oxt-cairo-test-')
        cls.addClassCleanup(shutil.rmtree, work, True)
        target = cairo_target()
        settings, = [settings for condition, settings in target['conditions'] if '"mac"' in condition]
        frameworks = re.findall(r'/(\w+)\.framework', ' '.join(settings['link_settings']['libraries']))
        zlib_root = os.path.join(THIRDPARTY, 'libz')
        zlib_include = ['-I' + os.path.join(zlib_root, 'include'), '-I' + os.path.join(zlib_root, 'src')]
        flags = ['-mmacosx-version-min=11.0'] + ['-D' + define for define in target['defines']] + ['-DNDEBUG']
        flags += ['-I' + os.path.join(CAIRO, folder) for folder in target['include_dirs']] + zlib_include
        archives = [archive_of(os.path.join(work, 'z'), zlib_root, zlib_sources(THIRDPARTY), flags[:1] + zlib_include),
                    archive_of(os.path.join(work, 'cairo'), CAIRO, cairo_sources('mac'), flags)]
        program, path = os.path.join(work, 'cairo_quartz'), os.path.join(work, 'text.pdf')
        subprocess.run([libraries.compiler(), '-O1', '-w'] + flags + [os.path.join(FIXTURES, 'cairo_quartz.c')]
                       + archives[::-1] + ['-lm'] + sum((['-framework', name] for name in frameworks + ['CoreFoundation']), [])
                       + ['-o', program], check=True)
        done = subprocess.run([program, path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=120)
        if done.returncode or done.stderr:
            raise AssertionError('it ended with %d: %s' % (done.returncode, done.stderr.decode('utf-8', 'replace')))
        cls.wanted = [json.loads(line) for line in done.stdout.decode('utf-8').splitlines()]
        with open(path, 'rb') as f:
            cls.page, = pdf_page.Shown(f.read()).pages
        cls.letters = pdf_page.letters(cls.page.marks)

    def report(self, about, found):
        """What is wrong with letters, and what there is to know of those, as
        nobody here can look for more on a Mac."""
        lines = ['%d %s' % (len(found), about)]
        for letter, wanted, wrong in found[:40]:
            lines.append('%r of %s, %g: %s; at %s, wide %s' % (
                wanted['character'], wanted['font'], wanted['size'], wrong, wanted['place'], wanted['wide']))
        lines.append('The page:')
        lines += ['%s %s %s' % (mark.kind, [round(n, 2) for n in mark.around],
                                [mark[name] for name in ('characters', 'font', 'wide') if mark.kind == 'letter'])
                  for mark in self.page.marks]
        return '\n'.join(lines)

    def pairs(self):
        """The letters of the page, each with what CoreText says of it."""
        self.assertEqual(''.join(wanted['character'] for wanted in self.wanted),
                         ''.join(letter['characters'] for letter in self.letters), self.report('letters', []))
        return zip(self.letters, self.wanted)

    def test_the_text_is_where_coretext_has_it(self):
        """cairo works out where a letter is from how wide those before it are,
        and leaves out what is less than three thousandths of the size. The
        release takes another width than the PDF says (CoreText's for a size of
        one point, or the ink's), so that letters stood too far left."""
        wrong = []
        for letter, wanted in self.pairs():
            x, y = wanted['place']
            dx, dy = letter['place'][4] - x, letter['place'][5] - (250 - y)
            if abs(dx) > 0.0035 * wanted['size'] + 0.01 or abs(dy) > 0.01:
                wrong.append((letter, wanted, 'is %.2f to the right and %.2f higher' % (dx, dy)))
        if wrong:
            self.fail(self.report('letters are not in their places', wrong))

    def test_the_letters_have_the_shapes_that_the_screen_has(self):
        """A font of the system is many in one file, thin and bold, for small
        and for large text, and only one of them is what its tables hold."""
        wrong = []
        for letter, wanted in self.pairs():
            if 'marks' in letter:
                continue
            is_so, screen = letter['shape'], pdf_page.measure(self.outline(wanted['outline'] or []))
            if not pdf_page.same_shape(is_so, screen):
                wrong.append((letter, wanted, 'its shape measures %s, on the screen %s' % (
                    pdf_page.said(is_so), pdf_page.said(screen))))
        if wrong:
            self.fail(self.report('letters have another shape', wrong))

    @staticmethod
    def outline(parts):
        """An outline as pdf_page has it, from CoreGraphics' parts of a path."""
        lines, at = [], None
        for name, *numbers in parts:
            points = list(zip(numbers[::2], numbers[1::2]))
            if name == 'M':
                lines.append([])
                start = at = points[0]
            elif name != 'Z':
                lines[-1].append((at,) + tuple(points))
                at = points[-1]
            elif at != start:
                lines[-1].append((at, start))
                at = start
        return [line for line in lines if line]

    def test_an_emoji_is_a_picture_in_its_colours(self):
        """As large as on the screen, which depends on the size of the text, on
        the pixels that it touches, 300 to the inch."""
        emoji = [(letter, wanted) for letter, wanted in self.pairs() if ord(wanted['character']) > 0xffff]
        self.assertEqual([32, 12], [wanted['size'] for _, wanted in emoji])
        for letter, wanted in emoji:
            shown = self.report('emoji', [(letter, wanted, 'is %s, on the screen in %s (%s with the font of one point)' % (
                letter['marks'], wanted['box'], wanted['small box']))])
            picture, = letter['marks']
            pixels = picture['pixels']
            self.assertEqual(('picture', 3), (picture.kind, pixels.depth), shown)
            colours, (across, down) = pixels.data, pixels.size
            self.assertTrue(any(colours[at] != colours[at + 1] for at in range(0, len(colours), 3)),
                            'the emoji is grey')
            left, bottom, width, height = wanted['box']
            for is_at, should in zip(picture.around, (left, bottom, left + width, bottom + height)):
                self.assertAlmostEqual(should, is_at, delta=0.3, msg=(picture.around, shown))
            for count, points in ((across, width), (down, height)):
                self.assertAlmostEqual(300 / 72, count / points, delta=0.3, msg=(pixels.size, shown))
            # (it fills that box: what shows of it begins within a tenth of each side)
            shows = [(x, y) for y in range(down) for x in range(across) if self.shows(pixels.through, x, y)]
            self.assertTrue(shows, shown)
            for count, places in ((across, [x for x, _ in shows]), (down, [y for _, y in shows])):
                self.assertTrue(min(places) < count / 10 and max(places) >= count * 9 / 10,
                                (min(places), max(places), count, shown))

    @staticmethod
    def shows(through, x, y):
        """Whether half or more of a pixel shows. (All do where nothing is said
        of it, and where none shows in part, eight share a byte.)"""
        if through is None:
            return True
        if through.depth:
            return through.data[y * through.size[0] + x] > 127
        return through.data[y * ((through.size[0] + 7) // 8) + x // 8] >> 7 - x % 8 & 1


@unittest.skipUnless(CAN_BUILD, WHY_NOT)
class Damaged(unittest.TestCase):
    """Files that made a cairo without our changes read or write outside its
    memory, or lose the document, each named for the change that stops it."""

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix='oxt-cairo-test-')
        cls.program = build_cairo(cls.work, checks=True)
        cls.texts = write_texts(cls.work)
        with open(ARIMO, 'rb') as f:
            cls.arimo = f.read()
        with open(TINY_CFF, 'rb') as f:
            cls.cff = f.read()
        with open(TINY_CID, 'rb') as f:
            cls.cid = f.read()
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
            self.assertEqual(None, what_failed(status, stderr), '%s, seed %s' % (name, seed))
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
            wrong = what_failed(status, stderr)
            return wrong and 'byte %d as %d: %s' % (at, value, wrong)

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
            self.assertEqual(None, what_failed(status, stderr))
            self.assertTrue(b'/DeviceCMYK' in pdf)
            self.assertFalse(b'/Decode [ 1 0 1 0 1 0 1 0 ]' in pdf)

    def test_a_cmyk_jpeg_with_an_adobe_segment_is_inverted(self):
        # (Adobe's programs write the colours so, and a reader must be told;
        # a segment of another program's of the same number says nothing)
        frame = jpeg_frame(self.jpeg)
        cmyk = self.changed(self.jpeg, frame + 9, 4)
        for word, inverted in ((b'Adobe', True), (b'Other', False)):
            segment = b'\xff\xee\x00\x0e' + word + b'\x00\x64\x00\x00\x00\x00\x02'
            for pdf in self.clean('cmyk-%s.jpg' % word.decode(), cmyk[:frame] + segment + cmyk[frame:], image=True):
                self.assertEqual(inverted, b'/DeviceCMYK\n' in pdf and b'/Decode [ 1 0 1 0 1 0 1 0 ]' in pdf, word)

    def test_a_jpeg_with_no_frame(self):
        # (its size and colours were whatever was in memory)
        for end in (b'', b'\xff\xd9', b'\xff\xff', b'\x00\x00\x00'):
            self.clean('empty-%d.jpg' % len(end), self.jpeg[:2] + end, image=True)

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
        # a table with no room for a record, or for its own header (the
        # length is in the font's directory)
        for size in (0, 1, 5, 6, 17):
            font = bytearray(self.arimo)
            for i in range(struct.unpack('>H', font[4:6])[0]):
                if font[12 + 16 * i:16 + 16 * i] == b'name':
                    struct.pack_into('>I', font, 24 + 16 * i, size)
            for pdf in self.clean('name-size-%d.ttf' % size, bytes(font)):
                self.assertTrue(b'/FontFile2' in pdf, size)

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

    def test_every_byte_of_a_cid_keyed_font_changed(self):
        offset, length = sfnt_tables(self.cid)[b'CFF ']
        wrong = self.sweep('cid.otf', self.cid, range(offset, offset + length),
                           lambda byte: (0, 0x7F, 0xFF, (byte + 1) % 256, byte ^ 0x10))
        self.assertEqual([], wrong[:10])

    def test_a_cff_font_cut_short(self):
        for name, whole in (('cff', self.cff), ('cid', self.cid)):
            offset, length = sfnt_tables(whole)[b'CFF ']
            for cut in range(4, length, 7):
                font = make_fonts.opentype(whole, whole[offset:offset + cut])
                self.clean('cut-%d-%s.otf' % (cut, name), font, seeds=('3',))

    def cff_fonts(self, name, subset, **changes):
        """Every kind of CFF font with these changes (make_fonts.cff), which
        must end cleanly: an OpenType font and CFF data by itself, each with
        its glyphs named and CID-keyed. subset: whether the data by itself is
        copied into the PDF; if not, cairo draws its glyphs there. (It must
        understand all of a glyph of such a font, for its width. For an
        OpenType font whose glyph it does not understand it copies all of
        the subroutines.) None: either, for both. Its glyphs are shown by
        number too: CID-keyed data by itself does not say which character
        each one is."""
        glyphs = ','.join(str(number) for number in range(len(make_fonts.GLYPHS)))
        for cid in (False, True):
            table = make_fonts.cff(cid=cid, **changes)
            kind = 'cid' if cid else 'cff'
            for font, data, copied in (('%s-%s.otf' % (name, kind), make_fonts.opentype(self.cff, table), True),
                                       ('%s-%s.cff' % (name, kind), table, subset)):
                for pdf in self.clean(font, data, glyphs=glyphs, timeout=30):
                    if subset is not None:
                        # (the fonts that cairo makes of what it draws have another name)
                        self.assertEqual(copied, b'+OxtTiny' in pdf, font)

    def test_the_cff_fonts_made_here_are_subset(self):
        # (or the tests below would test nothing)
        self.assertEqual(self.cid, make_fonts.opentype(self.cff, make_fonts.cff(cid=True)))
        self.cff_fonts('box', True)

    def test_a_cff_font_with_no_name(self):
        # (read from address zero, for one that is not in an OpenType font)
        table = make_fonts.cff(names=())
        self.clean('nameless.cff', table)
        self.clean('nameless.otf', make_fonts.opentype(self.cff, table))

    def test_a_cff_font_that_lacks_what_its_top_dictionary_should_have(self):
        for number, operator in enumerate((make_fonts.CFF_CHARSET, make_fonts.CFF_CHARSTRINGS, make_fonts.CFF_PRIVATE,
                                           make_fonts.CFF_FDARRAY, make_fonts.CFF_FDSELECT, make_fonts.CFF_ROS)):
            self.cff_fonts('without-%d' % number, None, without=(operator,))

    def test_a_real_number_longer_than_cairos_buffer(self):
        # (defaultWidthX, whose 60 bytes are four characters each)
        for byte in (b'\xcc', b'\x11', b'\xc1', b'\x1c'):
            self.cff_fonts('real-%x' % byte[0], None, private_entries=b'\x1e' + byte * 60 + b'\xff\x14')

    def test_an_operator_with_no_operands(self):
        # (it was said to be out of memory, and lost the document)
        for operator in (0, 1, 2, 3, 4, 5, 13, 14):
            self.cff_fonts('bare-%d' % operator, None, top_entries=bytes([operator]))
        for operator in (6, 7, 10, 11, 20, 21):
            self.cff_fonts('bare-private-%d' % operator, None, private_entries=bytes([operator]))

    def test_a_string_the_cff_font_does_not_have(self):
        for number in (393, 5000, 65000, 2147483647, -1):
            self.cff_fonts('string-%d' % number, None, top_entries=make_fonts.cff_entry(b'\x02', number))

    def test_a_cid_keyed_font_whose_glyph_has_no_font_dictionary(self):
        # (its number was a place in arrays with an entry for each)
        count = len(make_fonts.GLYPHS)
        for fdselect in (b'\x00' + b'\xff' * count, b'\x00' + b'\x02' * count, b'\x07',
                         b'\x03\x00\x01\x00\x00\x40' + struct.pack('>H', count),
                         b'\x03\x00\x01\x00\x00\x00\xff\xff', b'\x03\xff\xff'):
            table = make_fonts.cff(cid=True, fdselect=fdselect)
            self.clean('fdselect-%s.otf' % fdselect[:3].hex(), make_fonts.opentype(self.cff, table))
            self.clean('fdselect-%s.cff' % fdselect[:3].hex(), table)
        self.clean('no-fontdict.cff', make_fonts.cff(cid=True, fontdicts=0))

    def cff_glyph(self, tail, width=True):
        """{'A': a charstring with tail after its end}: it ends in the first
        global subroutine (T2_ENDCHAR, which the font must have there).
        FreeType draws no further than that, and cairo goes on behind the
        call, so the tail reaches cairo alone. width: whether it says how
        wide the glyph is; without, cairo reads every call of a subroutine
        and not only the first."""
        n = make_fonts.type2_number
        _, advance, box = [glyph for glyph in make_fonts.GLYPHS if glyph[0] == 'A'][0]
        whole = make_fonts.type2_charstring(advance, box)
        self.assertEqual(T2_ENDCHAR, whole[-1:])
        return {'A': whole[0 if width else len(n(advance)):-1] + n(-107) + T2_CALLGSUBR + tail}

    def test_a_cff_charstring_that_ends_in_a_number(self):
        for tail in (b'', b'\x1c', b'\x1c\x00', b'\xff', b'\xff\x00\x01\x02', b'\xf7', b'\xfb'):
            self.cff_fonts('number-%s' % tail.hex(), True, global_subrs=[T2_ENDCHAR],
                           charstrings=self.cff_glyph(tail))

    def test_a_cff_subroutine_number_the_font_does_not_have(self):
        # (one below zero, once the format's 107 is added, was a place before
        # the array of those used, and was written)
        n = make_fonts.type2_number
        for call in (T2_CALLSUBR, T2_CALLGSUBR):
            for number in (-32768, -1131, -108, -106, 1000, 32767):
                self.cff_fonts('subr-%d%d' % (call[0], number), False, global_subrs=[T2_ENDCHAR],
                               charstrings=self.cff_glyph(n(number) + call))

    def test_cff_subroutines_that_each_call_the_next_many_times(self):
        # (20 ** 9 calls, which took forever)
        n = make_fonts.type2_number
        for call in (T2_CALLSUBR, T2_CALLGSUBR):
            first = 1 if call == T2_CALLGSUBR else 0
            subrs = [(n(first + i + 1 - 107) + call) * 20 + T2_RETURN for i in range(8)] + [T2_RETURN]
            kinds = {'global_subrs': [T2_ENDCHAR] + subrs} if first else {'global_subrs': [T2_ENDCHAR], 'subrs': subrs}
            for width in (True, False):
                self.cff_fonts('many-%d' % call[0], None, charstrings=self.cff_glyph(n(first - 107) + call, width),
                               **kinds)
            for pdf in self.clean('many-%d.cff' % call[0], make_fonts.cff(
                    charstrings=self.cff_glyph(n(first - 107) + call, False), **kinds), glyphs='2'):
                self.assertFalse(b'+OxtTiny' in pdf)

    def test_cff_subroutines_nested_ten_deep_are_still_subset(self):
        n = make_fonts.type2_number
        for depth, subset in ((2, True), (10, True), (11, False)):
            subrs = [n(i + 1 - 107) + T2_CALLSUBR + T2_RETURN for i in range(depth - 1)] + [T2_RETURN]
            self.cff_fonts('deep-%d' % depth, subset, subrs=subrs, global_subrs=[T2_ENDCHAR],
                           charstrings=self.cff_glyph(n(-107) + T2_CALLSUBR))

    # Glyphs of every kind

    def test_a_font_whose_missing_glyph_cannot_be_drawn(self):
        # (the glyph's picture, which nothing uses, was asked for, and
        # without it the document was lost)
        notdef = {'.notdef': b'\x0a' * 4}
        for name, font in (('notdef.otf', make_fonts.opentype(self.cff, make_fonts.cff(charstrings=notdef))),
                           ('notdef.pfb', make_fonts.type1(charstrings=notdef))):
            self.clean(name, font)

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

    def test_a_type1_subroutine_and_a_glyph_of_no_bytes(self):
        # (each was said to be out of memory, and lost the document)
        for lenIV, made in ((4, make_fonts.encrypt), (-1, lambda code, key: code)):
            entry = b'/lenIV %d def\n' % lenIV
            for empty in (T1_RETURN, b''):
                def encrypted(code, key):
                    return b'' if code == b'\x0b' and not empty else made(code, key)
                font = make_fonts.type1(private_entries=entry, encrypted=encrypted)
                self.clean('no-bytes-%d-%d.pfb' % (lenIV, len(empty)), font)

    def test_a_type1_font_with_more_random_bytes_than_its_charstrings_have(self):
        for number in (5, 100, 65535, 2147483647, 2147483648, 4294967295, -2, -2147483648):
            self.clean('leniv-%d.pfb' % number, make_fonts.type1(private_entries=b'/lenIV %d def\n' % number))

    def test_a_type1_glyph_name_longer_than_cairos_buffer(self):
        # (what followed the buffer was written into the document)
        for length, subset in ((127, True), (200, True), (255, False), (300, False), (5000, False)):
            for pdf in self.clean('name-%d.pfb' % length, make_fonts.type1(names={'A': 'A' * length}), glyphs='0,1,2,3'):
                # (the glyph is in a font of its own, with others that are no letters)
                self.assertEqual(subset, b'+CairoFont-' not in pdf, length)

    def test_a_type1_font_in_hexadecimal(self):
        # (.pfa; one with an odd number of digits had a byte from past its
        # end)
        segments, at = [], 0
        while self.type1[at:at + 2] != b'\x80\x03':
            size = struct.unpack('<I', self.type1[at + 2:at + 6])[0]
            segments.append(self.type1[at + 6:at + 6 + size])
            at += 6 + size
        text = segments[1].hex().encode()
        for name, digits in (('whole', text), ('odd', text[:-1]), ('short', text[:301]), ('three', text[:3]), ('none', b'')):
            for tail in (b'\n' + segments[2], b''):
                self.clean('%s-%d.pfa' % (name, len(tail)), segments[0] + digits + tail)
        for size in (len(text) - 1, 9, 5, 1, 0):
            font = b''.join(b'\x80\x01' + struct.pack('<I', len(part)) + part
                            for part in (segments[0], text[:size], segments[2]))
            self.clean('ascii-segment-%d.pfb' % size, font + b'\x80\x03')
            self.clean('ascii-last-%d.pfb' % size, font[:12 + len(segments[0]) + size])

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
    if sys.argv[1:] == ['--pin']:
        pin()
    else:
        unittest.main()
