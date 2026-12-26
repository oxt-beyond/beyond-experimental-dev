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

"""Fuzzes the library that writes "print to PDF" files.

revpdfprinter writes its PDFs with thirdparty/libcairo, which is a
release of cairo with OXT-Beyond's changes (thirdparty/libcairo/ORIGIN).
It reads two things a stack can bring: a JPEG's header, and a font's own
tables, which it copies into the PDF.

This builds tools/ci/tests/thirdparty/cairo_pdf.c, which makes a PDF as
revpdfprinter does, "with checks" (tools/ci/tests/test_cairo_pdf.py: the
compiler's checks of addresses are in cairo, FreeType and zlib, and those
of undefined behaviour in cairo), and gives it:

- the fonts of the repository and the three small fonts of
  tools/ci/tests/thirdparty/fonts/ (two CFF and one Type 1), whole and
  damaged: a byte or a few of the tables cairo reads, or of anywhere, set
  to other values, now and then cut short; and now and then a CFF font's
  data by itself, without the OpenType font around it;
- JPEGs of the repository, whole and damaged in the same way, mostly
  near their start, where the header is;
- text made at random, with characters the fonts do not have, and now
  and then glyphs asked for by numbers alone.

A case that ends in anything but a clean exit, or does not end in time,
is a finding: its font, its text, its image and what the checks printed
are written to --out, and the run exits 1. So is a document that cairo
gave up, other than for a letter that FreeType cannot draw. A case that
does not end in time is run again with four times as long, and is only
slow if it then ends cleanly (fuzz_harfbuzz.SLOW). Linux and a C
compiler; nothing of the engine is built.

  python3 tools/ci/fuzz_cairo.py --minutes 10 --jobs 4 --out findings
  python3 tools/ci/fuzz_cairo.py --seed 1f3a --cases 200    # a run again
"""

import argparse
import concurrent.futures
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import fuzz_harfbuzz as fuzz  # noqa: E402

# The tables cairo's subsetters read: most damage goes here.
SUBSET_TABLES = (b'CFF ', b'name', b'cmap', b'maxp', b'head', b'hhea', b'hmtx', b'loca', b'glyf', b'OS/2', b'post')
SMALL_FONTS = ('tools/ci/tests/thirdparty/fonts/oxt-tiny-cff.otf.fixture',
               'tools/ci/tests/thirdparty/fonts/oxt-tiny-cid.otf.fixture',
               'tools/ci/tests/thirdparty/fonts/oxt-tiny.pfb.fixture')
JPEG_FOLDERS = ('tests/lcs-input-files', 'tests/lcs-input-files/colour', 'tests/lcs-input-files/damaged-images')
JPEG_LIMIT = 200000

CHARACTERS = (
    fuzz.span(0x20, 0x7E), fuzz.span(0x20, 0x7E) + fuzz.span(0xA0, 0x17F),
    fuzz.span(0x370, 0x3FF) + fuzz.span(0x400, 0x45F), fuzz.span(0x5D0, 0x5EA) + fuzz.span(0x620, 0x64A),
    fuzz.span(0x900, 0x97F) + fuzz.span(0xE00, 0xE3A), fuzz.span(0x4E00, 0x4E40) + fuzz.span(0xAC00, 0xAC40),
    [0x41, 0x42, 0x43, 0x61, 0x62, 0x31, 0x20], [0xA0, 0xAD, 0x200B, 0x200D, 0x2603, 0xFFFD, 0x1F600, 0x10FFFF],
)


def font_files(repo):
    """The fonts to embed, as paths from the checkout's root: every font
    file of it, and the three small ones."""
    return fuzz.font_files(repo) + [f for f in SMALL_FONTS if os.path.isfile(os.path.join(repo, f))]


def jpeg_files(repo):
    """The small JPEGs of the checkout's test files."""
    found = []
    for folder in JPEG_FOLDERS:
        path = os.path.join(repo, folder)
        if os.path.isdir(path):
            for name in sorted(os.listdir(path)):
                if name.lower().endswith(('.jpg', '.jpeg')) and os.path.getsize(os.path.join(path, name)) <= JPEG_LIMIT:
                    found.append(folder + '/' + name)
    return found


def text(rng):
    """A few lines, as UTF-8."""
    lines = []
    for _ in range(rng.randint(1, 12)):
        pools = [rng.choice(CHARACTERS) for _ in range(rng.randint(1, 2))]
        lines.append(''.join(chr(rng.choice(rng.choice(pools))) for _ in range(rng.randint(1, rng.choice((4, 20, 120))))))
    return ('\n'.join(lines) + '\n').encode('utf-8')


def damage(rng, data, near_start=False):
    """One to four bytes of a file set to other values; near_start: mostly
    in its first bytes. Now and then the file is cut short."""
    data = bytearray(data)
    if not data:
        return bytes(data)
    for _ in range(rng.choice((1, 1, 2, 4))):
        reach = min(len(data), rng.choice((64, 700, len(data))) if near_start else len(data))
        at = rng.randrange(reach)
        way = rng.random()
        if way < 0.4:
            data[at] = rng.choice(fuzz.EDGES)
        elif way < 0.8:
            data[at] = (data[at] + rng.choice((-1, 1, 2, -2, 16, 128))) % 256
        else:
            data[at] = rng.randrange(256)
    if rng.random() < 0.1 and len(data) > 4:
        del data[rng.randrange(2, len(data)):]
    return bytes(data)


def damage_font(rng, data):
    """A font's bytes, damaged: as fuzz_harfbuzz.py damages one, in the
    tables cairo reads; or a byte or a few of one of those tables, of its
    start or its end most often; or of anywhere in a file that is not an
    sfnt (a Type 1 font)."""
    found = [t for t in fuzz.tables(data) if t[0] in SUBSET_TABLES]
    if found and rng.random() < 0.4:
        return fuzz.mutate_font(rng, data, SUBSET_TABLES)
    if not found:
        return damage(rng, data)
    data = bytearray(data)
    cff = [t for t in found if t[0] == b'CFF ']
    _, offset, length = rng.choice(cff) if cff and rng.random() < 0.6 else rng.choice(found)
    for _ in range(rng.choice((1, 1, 2, 4))):
        reach = min(length, rng.choice((200, 3000, length)))
        at = offset + (rng.randrange(reach) if rng.random() < 0.6 else length - 1 - rng.randrange(reach))
        way = rng.random()
        if way < 0.4:
            data[at] = rng.choice(fuzz.EDGES)
        elif way < 0.8:
            data[at] = (data[at] + rng.choice((-1, 1, 2, -2, 16, 128))) % 256
        else:
            data[at] = rng.randrange(256)
    return bytes(data)


def cff_data(data):
    """An OpenType font's CFF data by itself, which is a font too; a font
    that has none, as it is."""
    for tag, offset, length in fuzz.tables(data):
        if tag == b'CFF ':
            return data[offset:offset + length]
    return data


def make_case(rng, repo, fonts, jpegs):
    """{'font': path from the root, 'data': its bytes, damaged or not,
    'damaged', 'text', 'image': a JPEG's bytes or None, 'seed', 'glyphs'}"""
    small = [f for f in fonts if f in SMALL_FONTS]
    font = rng.choice(small) if small and rng.random() < 0.5 else rng.choice(fonts)
    with open(os.path.join(repo, font), 'rb') as f:
        data = f.read()
    if rng.random() < 0.2:
        data = cff_data(data)
    damaged = rng.random() < 0.8
    if damaged:
        data = damage_font(rng, data)
    image = None
    if jpegs and rng.random() < 0.5:
        with open(os.path.join(repo, rng.choice(jpegs)), 'rb') as f:
            image = f.read()
        if rng.random() < 0.85:
            image = damage(rng, image, near_start=True)
    glyphs = None
    if rng.random() < 0.2:
        glyphs = ','.join(str(rng.choice((0, 1, 2, 3, 7, 40, 300, 65535, 70000))) for _ in range(rng.randint(1, 12)))
    return {'font': font, 'data': data, 'damaged': damaged, 'text': text(rng), 'image': image,
            'seed': str(rng.randrange(1 << 30)), 'glyphs': glyphs}


def run_case(program, font_path, text_path, image_path, seed, glyphs, timeout):
    """None for a clean exit, else what went wrong, in a line, and what
    the program wrote to stderr."""
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1')
    # (with links and an outline: a damaged font must not lose those either)
    command = [program, '-l', font_path, text_path, image_path or '-', seed] + ([glyphs] if glyphs else [])
    try:
        result = subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=timeout, env=env)
    except subprocess.TimeoutExpired as e:
        return 'no answer in %g seconds' % timeout, (e.stderr or b'').decode('utf-8', 'replace')
    stderr = result.stderr.decode('utf-8', 'replace')
    if result.returncode == 0:
        # (cairo's last status, which the program writes last)
        gave_up = re.search(r'^status (?!0 |40 )\d+ .*', stderr, re.M)
        return ('the document was given up: ' + gave_up.group(0), stderr) if gave_up else None
    summary = [line for line in stderr.split('\n') if line.startswith('SUMMARY: ') or ': runtime error: ' in line]
    what = summary[0].strip() if summary else (
        'killed by signal %d' % -result.returncode if result.returncode < 0 else 'exit status %d' % result.returncode)
    return what, stderr


def worker(program, repo, fonts, jpegs, run_seed, number, deadline, cases, timeout, out):
    """Runs cases until the deadline or the count; (count, [(case name,
    what)], [the names of the cases that were only slow])."""
    findings = []
    slow = []
    done = 0
    folder = tempfile.mkdtemp(prefix='fuzz-cairo-')
    try:
        while (cases is None or done < cases) and (deadline is None or time.time() < deadline):
            case = make_case(fuzz.case_rng(run_seed, number, done), repo, fonts, jpegs)
            paths = {}
            for part, data in (('font', case['data']), ('text', case['text']), ('image', case['image'])):
                if data is not None:
                    paths[part] = os.path.join(folder, part)
                    with open(paths[part], 'wb') as f:
                        f.write(data)
            wrong = fuzz.run_again_if_late(
                lambda seconds: run_case(program, paths['font'], paths['text'], paths.get('image'), case['seed'],
                                         case['glyphs'], seconds), timeout)
            name = '%s-%d-%d' % (run_seed, number, done)
            if wrong == 'slow':
                slow.append(name)
            elif wrong is not None:
                os.makedirs(out, exist_ok=True)
                for part, path in paths.items():
                    shutil.copyfile(path, os.path.join(out, '%s.%s' % (name, part)))
                kind = 'damaged' if case['damaged'] else 'whole'
                with open(os.path.join(out, name + '.report'), 'w', encoding='utf-8', newline='\n') as f:
                    f.write('%s\nfont: %s (%s)\ncairo_pdf -l %s.font %s.text %s %s %s\n\n%s' % (
                        wrong[0], case['font'], kind, name, name, name + '.image' if 'image' in paths else '-',
                        case['seed'], case['glyphs'] or '', wrong[1]))
                findings.append((name, '%s: %s, %s' % (wrong[0], case['font'], kind)))
            done += 1
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    return done, findings, slow


def build(work):
    """cairo_pdf "with checks", built by the library's own test."""
    sys.path.insert(0, os.path.join(CI, 'tests'))
    import test_cairo_pdf as cairo
    if not cairo.CAN_BUILD:
        raise RuntimeError(cairo.WHY_NOT)
    return cairo.build_cairo(work, checks=True)


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--minutes', type=float, default=10.0, help='how long each worker fuzzes')
    ap.add_argument('--cases', type=int, help='at most this many cases for each worker')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1, help='workers')
    ap.add_argument('--out', default='fuzz-findings', help='the folder for what is found')
    ap.add_argument('--seed', help='the run seed (default: a new one, printed)')
    ap.add_argument('--timeout', type=float, default=60.0,
                    help='seconds before a case is late, and is run again with %d times as long' % fuzz.SLOW)
    ap.add_argument('--repo', default=REPO, help='the checkout with the fonts and JPEGs')
    ap.add_argument('--program', help='a cairo_pdf already built (default: build it)')
    return ap.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    fonts = font_files(args.repo)
    jpegs = jpeg_files(args.repo)
    if not fonts:
        print('no font in %s' % args.repo, file=sys.stderr)
        return 2
    run_seed = args.seed or '%08x' % random.SystemRandom().getrandbits(32)
    work = None
    try:
        program = args.program
        if program is None:
            work = tempfile.mkdtemp(prefix='fuzz-cairo-build-')
            try:
                program = build(work)
            except (RuntimeError, subprocess.CalledProcessError) as e:
                print('cairo_pdf could not be built: %s' % e, file=sys.stderr)
                return 2
        print('Run seed %s: %d font(s), %d JPEG(s), %d worker(s)' % (run_seed, len(fonts), len(jpegs), args.jobs))
        sys.stdout.flush()
        deadline = None if args.cases is not None and args.minutes <= 0 else time.time() + args.minutes * 60
        total = 0
        findings = []
        slow = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = [pool.submit(worker, program, args.repo, fonts, jpegs, run_seed, n, deadline, args.cases,
                                   args.timeout, args.out) for n in range(args.jobs)]
            for future in futures:
                done, found, late = future.result()
                total += done
                findings += found
                slow += late
    finally:
        if work is not None:
            shutil.rmtree(work, ignore_errors=True)
    print('%d case(s), %d finding(s)' % (total, len(findings)))
    fuzz.report_slow(slow, args.timeout)
    seen = set()
    for name, what in findings:
        print('%s  %s  %s' % ('FOUND' if what not in seen else 'again', name, what))
        seen.add(what)
    if findings:
        print('The fonts, texts, images and reports are in %s; --seed %s makes the cases again.' % (args.out, run_seed))
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
