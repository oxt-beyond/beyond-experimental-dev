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

"""Fuzzes the text shaping of the web and Android engines.

Those engines shape all their text with thirdparty/libharfbuzz, through
libgraphics/src/harfbuzz-compat.h, in fonts that a stack or a web page
can bring. HarfBuzz there is 15.2.0 with OXT-Beyond's changes
(thirdparty/libharfbuzz/ORIGIN), and the compat file is OXT-Beyond's own,
so neither has been fuzzed by anyone else as it is built here.

This builds tools/ci/tests/thirdparty/harfbuzz_shape.cpp, which calls
the library exactly as the engine does, with the compiler's address
checks in all of it (FreeType too) and its checks of undefined behaviour
in HarfBuzz and the program, and gives it:

- the fonts of the repository, whole, with text made at random from two
  dozen scripts, marks, invisible characters, halves of surrogate pairs
  and characters no font has;
- the same fonts damaged at random in the tables HarfBuzz and FreeType
  read (a hostile font), with such text.

A case that ends in anything but a clean exit, or does not end in time,
is a finding: its font, its text and what the checks printed are written
to --out, and the run exits 1. A case that does not end in time is run
again with four times as long, and is only slow if it then ends cleanly
(see SLOW). Linux, a C++ compiler and ICU's headers
(libicu-dev); nothing of the engine is built.

  python3 tools/ci/fuzz_harfbuzz.py --minutes 10 --jobs 4 --out findings
  python3 tools/ci/fuzz_harfbuzz.py --seed 1f3a --cases 200    # a run again
"""

import argparse
import concurrent.futures
import hashlib
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))

# The tables HarfBuzz and FreeType read to shape: most damage goes here.
SHAPING_TABLES = (b'GSUB', b'GPOS', b'GDEF', b'cmap', b'kern', b'hmtx', b'hhea', b'maxp', b'head',
                  b'loca', b'glyf', b'CFF ', b'OS/2', b'post', b'name', b'BASE', b'vhea', b'vmtx')
# Values that sit at the edges of what a table's fields hold.
EDGES = (0x00, 0x01, 0x7F, 0x80, 0xFE, 0xFF)
LINES_PER_CASE = 24
SIZES = (1, 6, 9, 12, 13, 24, 72, 150, 1000, 4000)
# A case with no answer in --timeout seconds is run again with this many
# times as long, as tools/ci/fuzz_import.py does. One that then ends
# cleanly was only slow: it is named, and is not a finding. (A drawing
# that added a path to itself again and again took 34 seconds under the
# checks, and more than the 60 of --timeout on a busy runner: December
# 2026, tools/ci/fuzz_graphics.py.) This file's fuzzer and
# fuzz_cairo.py's and fuzz_graphics.py's share it, through run_again_if_late.
SLOW = 4
NO_ANSWER = 'no answer in '


def span(first, last):
    return list(range(first, last + 1))


POOLS = (
    span(0x20, 0x7E) + span(0xA0, 0x17F),                              # Latin
    span(0x300, 0x36F) + [0x483, 0x591, 0x5B0, 0x5BC, 0x64B, 0x651, 0x670, 0x93C, 0x94D, 0xE31, 0xE48,
                          0x20D0, 0xFE20],                             # marks
    [0xAD, 0x34F, 0x61C, 0x200B, 0x200C, 0x200D, 0x200E, 0x200F, 0x202A, 0x202B, 0x202C, 0x202D, 0x202E,
     0x2060, 0x2066, 0x2067, 0x2069, 0xFEFF, 0xFE00, 0xFE0E, 0xFE0F, 0xE0100, 0x180B, 0x180E, 0xFFF9],
    span(0x370, 0x3FF), span(0x400, 0x52F),                            # Greek, Cyrillic
    span(0x590, 0x5FF) + span(0xFB1D, 0xFB4F),                         # Hebrew
    span(0x600, 0x6FF) + span(0x750, 0x77F) + span(0xFB50, 0xFBFF) + span(0xFE70, 0xFEFF),
    span(0x900, 0x97F), span(0x980, 0x9FF), span(0xB80, 0xBFF), span(0xD00, 0xD7F), span(0xD80, 0xDFF),
    span(0xE00, 0xE7F), span(0xE80, 0xEFF), span(0xF00, 0xFFF), span(0x1000, 0x109F),
    span(0x1100, 0x11FF) + span(0xAC00, 0xAC80), span(0x1780, 0x17FF), span(0x1800, 0x18AF),
    span(0x2000, 0x206F) + span(0x2070, 0x209F) + span(0x2190, 0x22FF),
    span(0x3000, 0x30FF) + span(0x4E00, 0x4E40) + span(0xFF00, 0xFFEF),
    span(0x30, 0x39) + span(0x660, 0x669) + [0x2044, 0x2F, 0x2E],      # digits and the fraction slash
    span(0x1F600, 0x1F64F) + span(0x1F3FB, 0x1F3FF) + span(0x1F1E6, 0x1F1FF),
    [0, 1, 9, 0xA, 0xD, 0x7F, 0x80, 0xD800, 0xDBFF, 0xDC00, 0xDFFF, 0xFFFD, 0xFFFE, 0xFFFF, 0x10FFFF,
     0xE000, 0xF8FF, 0xE0001, 0xFDFA, 0xFB01, 0xBD, 0x212B, 0x1E9B],   # the odd ones
)


# What make-fonts.py writes for a test of what fonts are called: a box for every
# character, so nothing that HarfBuzz reads
FONTS_OF_A_BOX = 'tests/lcs-input-files/fonts/'


def font_files(repo):
    """Every font file in a checkout, as paths from its root, but
    FONTS_OF_A_BOX."""
    fonts = []
    for top, dirs, files in os.walk(repo):
        dirs[:] = [d for d in dirs if d != '.git']
        for name in files:
            if name.lower().endswith(('.ttf', '.otf', '.ttc')):
                fonts.append(os.path.relpath(os.path.join(top, name), repo).replace(os.sep, '/'))
    return sorted(font for font in fonts if not font.startswith(FONTS_OF_A_BOX))


def text_lines(rng, count=LINES_PER_CASE):
    """Lines for harfbuzz_shape: a size, 0 or 1 (right to left), and the
    characters in hexadecimal."""
    lines = []
    for _ in range(count):
        pools = [rng.choice(POOLS) for _ in range(rng.randint(1, 3))]
        length = rng.randint(1, rng.choice((3, 8, 20, 40, 200)))
        characters = [rng.choice(rng.choice(pools)) for _ in range(length)]
        if rng.random() < 0.15:
            # the same few, many times over: long runs of marks, of joiners
            characters = (characters[:rng.randint(1, 4)] * 400)[:rng.randint(50, 1500)]
        lines.append('%d %d %s' % (rng.choice(SIZES), rng.randint(0, 1), ','.join('%x' % c for c in characters)))
    return lines


def tables(data):
    """[(tag, offset, length)] of an sfnt's tables that lie within it; []
    for anything else (a collection, a file cut short)."""
    if len(data) < 12 or data[:4] not in (b'\x00\x01\x00\x00', b'OTTO', b'true'):
        return []
    count = struct.unpack('>H', data[4:6])[0]
    found = []
    for i in range(count):
        entry = data[12 + 16 * i:28 + 16 * i]
        if len(entry) < 16:
            break
        tag, _, offset, length = struct.unpack('>4sIII', entry)
        if length and offset + length <= len(data):
            found.append((tag, offset, length))
    return found


def mutate_font(rng, data, mostly=SHAPING_TABLES):
    """A font's bytes, damaged: a few bytes of one or two tables (mostly
    the ones shaping reads, or the ones given) set to other values, a
    field's worth of them at a time; now and then the file is cut short
    as well."""
    data = bytearray(data)
    found = tables(bytes(data))
    shaping = [t for t in found if t[0] in mostly]
    for _ in range(rng.randint(1, 2)):
        if found:
            _, offset, length = rng.choice(shaping if shaping and rng.random() < 0.85 else found)
        else:
            offset, length = 0, len(data)
        for _ in range(rng.choice((1, 1, 2, 3, 8, 30))):
            at = offset + rng.randrange(length)
            width = min(rng.choice((1, 1, 2, 2, 4)), offset + length - at)
            for k in range(width):
                data[at + k] = rng.choice(EDGES) if rng.random() < 0.6 else rng.randrange(256)
    if rng.random() < 0.05 and len(data) > 64:
        del data[rng.randrange(64, len(data)):]
    return bytes(data)


def case_rng(run_seed, worker, number):
    """The random numbers of one case, from the run's seed alone."""
    digest = hashlib.sha256(('%s/%d/%d' % (run_seed, worker, number)).encode('ascii')).digest()
    return random.Random(int.from_bytes(digest[:8], 'big'))


def make_case(rng, repo, fonts):
    """(font path from the root, the font's bytes, damaged or not, lines)"""
    font = rng.choice(fonts)
    with open(os.path.join(repo, font), 'rb') as f:
        data = f.read()
    damaged = rng.random() < 0.7
    if damaged:
        data = mutate_font(rng, data)
    return font, data, damaged, text_lines(rng)


def run_case(program, font_path, lines, timeout):
    """None for a clean exit, else what went wrong, in a line, and what
    the program wrote to stderr. (The program frees nothing when it
    ends, so memory still held then is not looked for.)"""
    text = ('\n'.join(lines) + '\n').encode('ascii')
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=0:allocator_may_return_null=1',
               UBSAN_OPTIONS='print_stacktrace=1')
    try:
        result = subprocess.run([program, font_path], input=text, stdout=subprocess.DEVNULL,
                                stderr=subprocess.PIPE, timeout=timeout, env=env)
    except subprocess.TimeoutExpired as e:
        return 'no answer in %g seconds' % timeout, (e.stderr or b'').decode('utf-8', 'replace')
    if result.returncode == 0:
        return None
    stderr = result.stderr.decode('utf-8', 'replace')
    summary = [line for line in stderr.split('\n') if line.startswith('SUMMARY: ') or 'runtime error: ' in line]
    what = summary[0].strip() if summary else (
        'killed by signal %d' % -result.returncode if result.returncode < 0 else 'exit status %d' % result.returncode)
    return what, stderr


def run_again_if_late(run, timeout):
    """run(seconds) runs a case, and gives what run_case gives: None for
    a clean exit, else (what went wrong, what the program printed). This
    gives the same, but for a case with no answer in timeout seconds,
    which is run again with SLOW times as long: 'slow' when it then ends
    cleanly, else what went wrong that time."""
    wrong = run(timeout)
    if wrong is None or not wrong[0].startswith(NO_ANSWER):
        return wrong
    again = run(timeout * SLOW)
    if again is None:
        return 'slow'
    if again[0].startswith(NO_ANSWER):
        return '%s%g seconds, nor in %g' % (NO_ANSWER, timeout, timeout * SLOW), again[1]
    return again


def report_slow(slow, timeout):
    """Prints the cases that were only slow."""
    for name in slow:
        print('slow   %s  no answer in %g seconds, but ended cleanly given %g' % (name, timeout, timeout * SLOW))


def worker(program, repo, fonts, run_seed, number, deadline, cases, timeout, out):
    """Runs cases until the deadline or the count; (count, [(case name,
    what)], [the names of the cases that were only slow])."""
    findings = []
    slow = []
    done = 0
    folder = tempfile.mkdtemp(prefix='fuzz-harfbuzz-')
    try:
        while (cases is None or done < cases) and (deadline is None or time.time() < deadline):
            rng = case_rng(run_seed, number, done)
            font, data, damaged, lines = make_case(rng, repo, fonts)
            path = os.path.join(folder, 'font' + os.path.splitext(font)[1])
            with open(path, 'wb') as f:
                f.write(data)
            wrong = run_again_if_late(lambda seconds: run_case(program, path, lines, seconds), timeout)
            name = '%s-%d-%d' % (run_seed, number, done)
            if wrong == 'slow':
                slow.append(name)
            elif wrong is not None:
                os.makedirs(out, exist_ok=True)
                shutil.copyfile(path, os.path.join(out, name + os.path.splitext(font)[1]))
                with open(os.path.join(out, name + '.txt'), 'w', encoding='ascii', newline='\n') as f:
                    f.write('\n'.join(lines) + '\n')
                with open(os.path.join(out, name + '.report'), 'w', encoding='utf-8', newline='\n') as f:
                    f.write('%s\nfont: %s (%s)\n\n%s' % (wrong[0], font, 'damaged' if damaged else 'whole', wrong[1]))
                findings.append((name, '%s: %s, %s' % (wrong[0], font, 'damaged' if damaged else 'whole')))
            done += 1
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    return done, findings, slow


def build(work):
    """The checked harfbuzz_shape, built by the library's own test."""
    sys.path.insert(0, os.path.join(CI, 'tests'))
    import test_thirdparty_libraries as libraries
    why_not = libraries.can_shape()
    if why_not:
        raise RuntimeError(why_not)
    return libraries.build_harfbuzz(work, libraries.THIRDPARTY, checked=True)


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--minutes', type=float, default=10.0, help='how long each worker fuzzes')
    ap.add_argument('--cases', type=int, help='at most this many cases for each worker')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1, help='workers')
    ap.add_argument('--out', default='fuzz-findings', help='the folder for what is found')
    ap.add_argument('--seed', help='the run seed (default: a new one, printed)')
    ap.add_argument('--timeout', type=float, default=60.0,
                    help='seconds before a case is late, and is run again with %d times as long' % SLOW)
    ap.add_argument('--repo', default=REPO, help='the checkout with the fonts')
    ap.add_argument('--program', help='a harfbuzz_shape already built (default: build it)')
    return ap.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    fonts = font_files(args.repo)
    if not fonts:
        print('no font in %s' % args.repo, file=sys.stderr)
        return 2
    run_seed = args.seed or '%08x' % random.SystemRandom().getrandbits(32)
    work = None
    try:
        program = args.program
        if program is None:
            work = tempfile.mkdtemp(prefix='fuzz-harfbuzz-build-')
            try:
                program = build(work)
            except (RuntimeError, subprocess.CalledProcessError) as e:
                print('harfbuzz_shape could not be built: %s' % e, file=sys.stderr)
                return 2
        print('Run seed %s: %d font(s), %d worker(s)' % (run_seed, len(fonts), args.jobs))
        sys.stdout.flush()
        deadline = None if args.cases is not None and args.minutes <= 0 else time.time() + args.minutes * 60
        total = 0
        findings = []
        slow = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = [pool.submit(worker, program, args.repo, fonts, run_seed, n, deadline, args.cases,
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
    report_slow(slow, args.timeout)
    seen = set()
    for name, what in findings:
        print('%s  %s  %s' % ('FOUND' if what not in seen else 'again', name, what))
        seen.add(what)
    if findings:
        print('The fonts, texts and reports are in %s; --seed %s makes the cases again.' % (args.out, run_seed))
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
