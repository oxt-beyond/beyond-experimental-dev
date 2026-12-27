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

"""Tests of tools/ci/fuzz_cairo.py: the cases it makes, what it calls a
finding and keeps of one, and a short run of the real thing (Linux with
a C compiler; skipped elsewhere)."""

import contextlib
import io
import os
import random
import shutil
import stat
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
sys.path.insert(0, HERE)

import fuzz_cairo  # noqa: E402
import test_cairo_pdf as cairo  # noqa: E402
import test_fuzz_harfbuzz as shaping  # noqa: E402


def stand_in(folder, script):
    """A program in cairo_pdf's place."""
    path = os.path.join(folder, 'program')
    with open(path, 'w') as f:
        f.write('#!/bin/sh\n' + script + '\n')
    os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
    return path


class Cases(unittest.TestCase):

    def test_the_fonts_and_the_jpegs(self):
        fonts = fuzz_cairo.font_files(REPO)
        # the fonts whose PDFs test_cairo_pdf.py holds
        self.assertEqual(sorted(os.path.relpath(path, REPO).replace(os.sep, '/') for _, path in cairo.pinned_fonts()),
                         sorted(fonts))
        for small in fuzz_cairo.SMALL_FONTS:
            self.assertTrue(small in fonts, small)
            # (a name with '/' in it, on Windows too)
            self.assertTrue(os.path.normpath(os.path.join(REPO, small)) in
                            [os.path.normpath(font) for font in (cairo.TINY_CFF, cairo.TINY_CID, cairo.TINY_TYPE1)], small)
        self.assertTrue(len(fonts) > len(fuzz_cairo.SMALL_FONTS))
        jpegs = fuzz_cairo.jpeg_files(REPO)
        self.assertTrue('tests/lcs-input-files/tiny.jpg' in jpegs)
        self.assertTrue(len(jpegs) >= 5)
        for jpeg in jpegs:
            self.assertTrue(os.path.getsize(os.path.join(REPO, jpeg)) <= fuzz_cairo.JPEG_LIMIT)

    def test_the_text_is_utf8_with_lines(self):
        seen = set()
        for seed in range(200):
            text = fuzz_cairo.text(random.Random(seed))
            decoded = text.decode('utf-8')
            self.assertTrue(decoded.endswith('\n'))
            seen.update(ord(c) >> 8 for c in decoded)
        # Latin, Greek or Cyrillic, Hebrew or Arabic, Devanagari, Han,
        # Hangul and a plane above the first
        for page in (0x00, 0x04, 0x06, 0x09, 0x4E, 0xAC, 0x1F6):
            self.assertTrue(page in seen, hex(page))

    def test_damage_changes_a_byte_or_a_few_and_cuts_now_and_then(self):
        data = bytes(range(256)) * 8
        cut = near = 0
        for seed in range(400):
            damaged = fuzz_cairo.damage(random.Random(seed), data, near_start=True)
            self.assertTrue(damaged != data, seed)
            self.assertTrue(len(damaged) <= len(data))
            cut += len(damaged) < len(data)
            changed = [i for i in range(len(damaged)) if damaged[i] != data[i]]
            self.assertTrue(len(changed) <= 4, seed)
            near += bool(changed) and max(changed) < 700
        self.assertTrue(10 < cut < 100, cut)
        self.assertTrue(near > 200, near)
        self.assertEqual(b'', fuzz_cairo.damage(random.Random(1), b''))

    def test_a_fonts_damage_is_in_the_tables_cairo_reads(self):
        data = shaping.sfnt([(b'CFF ', b'\x55' * 400), (b'name', b'\x55' * 400), (b'DSIG', b'\x55' * 400)])
        in_cff = in_name = in_dsig = 0
        for seed in range(400):
            damaged = fuzz_cairo.damage_font(random.Random(seed), data)
            self.assertTrue(damaged[:60] == data[:60], seed)    # the directory is whole
            in_cff += damaged[60:460] != data[60:460]
            in_name += damaged[460:860] != data[460:860]
            in_dsig += damaged[860:1260] != data[860:1260]
        self.assertTrue(in_cff > in_name > in_dsig, (in_cff, in_name, in_dsig))
        self.assertTrue(in_name > 20)

    def test_a_font_that_is_not_an_sfnt_is_damaged_anywhere(self):
        with open(cairo.TINY_TYPE1, 'rb') as f:
            data = f.read()
        places = set()
        for seed in range(300):
            damaged = fuzz_cairo.damage_font(random.Random(seed), data)
            places.update(i * 8 // len(data) for i in range(min(len(damaged), len(data))) if damaged[i] != data[i])
        self.assertEqual(set(range(8)), places)

    def test_a_case_comes_from_the_run_seed_alone(self):
        fonts = fuzz_cairo.font_files(REPO)
        jpegs = fuzz_cairo.jpeg_files(REPO)
        one = fuzz_cairo.make_case(fuzz_cairo.fuzz.case_rng('ab12', 1, 7), REPO, fonts, jpegs)
        two = fuzz_cairo.make_case(fuzz_cairo.fuzz.case_rng('ab12', 1, 7), REPO, fonts, jpegs)
        other = fuzz_cairo.make_case(fuzz_cairo.fuzz.case_rng('ab12', 2, 7), REPO, fonts, jpegs)
        self.assertTrue(one == two)
        self.assertTrue(one != other)

    def test_the_cases_are_of_every_kind(self):
        fonts = fuzz_cairo.font_files(REPO)
        jpegs = fuzz_cairo.jpeg_files(REPO)
        cases = [fuzz_cairo.make_case(fuzz_cairo.fuzz.case_rng('s', 0, n), REPO, fonts, jpegs) for n in range(200)]
        damaged = [c['damaged'] for c in cases]
        self.assertTrue(damaged.count(True) > 120 and damaged.count(False) > 15)
        small = [c for c in cases if c['font'] in fuzz_cairo.SMALL_FONTS]
        self.assertTrue(60 < len(small) < 160, len(small))
        self.assertEqual(set(fuzz_cairo.SMALL_FONTS), set(c['font'] for c in small))
        self.assertTrue(60 < len([c for c in cases if c['image'] is not None]) < 140)
        self.assertTrue(15 < len([c for c in cases if c['glyphs']]) < 80)
        self.assertTrue(len(set(c['seed'] for c in cases)) > 190)
        self.assertTrue(any(int(c['seed']) & 1 for c in cases) and any(not int(c['seed']) & 1 for c in cases))
        # some of the two CFF fonts are their CFF data by itself
        alone = [c for c in cases if c['font'].endswith('.otf.fixture') and not c['data'].startswith(b'OTTO')]
        self.assertTrue(5 < len(alone) < 60, len(alone))

    def test_cff_data_by_itself(self):
        with open(cairo.TINY_CFF, 'rb') as f:
            data = f.read()
        offset, length = cairo.sfnt_tables(data)[b'CFF ']
        self.assertTrue(fuzz_cairo.cff_data(data) == data[offset:offset + length])
        self.assertEqual(b'\x80\x01 a Type 1 font', fuzz_cairo.cff_data(b'\x80\x01 a Type 1 font'))


@unittest.skipUnless(os.name == 'posix', 'the stand-ins are shell scripts')
class Findings(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tmp)

    def run_main(self, script, *more):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = fuzz_cairo.main(['--program', stand_in(self.tmp, script), '--cases', '3', '--jobs', '2',
                                      '--seed', 'feed', '--out', os.path.join(self.tmp, 'out')] + list(more))
        return status, out.getvalue()

    def test_a_clean_run(self):
        status, output = self.run_main('exit 0')
        self.assertEqual(status, 0, output)
        self.assertTrue('6 case(s), 0 finding(s)' in output, output)
        self.assertFalse(os.path.exists(os.path.join(self.tmp, 'out')))

    def test_the_program_is_given_the_case(self):
        log = os.path.join(self.tmp, 'log')
        status, output = self.run_main('echo "$#: $1 $5 $6" >> %s; test -s "$2" && test -s "$3"' % log,
                                       '--jobs', '1', '--cases', '30')
        self.assertEqual(status, 0, output)
        fonts = fuzz_cairo.font_files(REPO)
        jpegs = fuzz_cairo.jpeg_files(REPO)
        with open(log) as f:
            lines = f.read().split('\n')[:-1]
        self.assertEqual(30, len(lines))
        for number, line in enumerate(lines):
            case = fuzz_cairo.make_case(fuzz_cairo.fuzz.case_rng('feed', 0, number), REPO, fonts, jpegs)
            self.assertEqual('%d: -l %s %s' % (6 if case['glyphs'] else 5, case['seed'], case['glyphs'] or ''), line)

    def test_a_check_that_fails_is_a_finding(self):
        status, output = self.run_main(
            'echo "SUMMARY: AddressSanitizer: heap-buffer-overflow x.c:1 in f" >&2; exit 1')
        self.assertEqual(status, 1, output)
        self.assertTrue('6 case(s), 6 finding(s)' in output, output)
        self.assertTrue('FOUND  feed-0-0  SUMMARY: AddressSanitizer: heap-buffer-overflow x.c:1 in f' in output, output)
        self.assertTrue('--seed feed' in output)
        # the case can be made again from what was kept
        case = fuzz_cairo.make_case(fuzz_cairo.fuzz.case_rng('feed', 1, 2), REPO, fuzz_cairo.font_files(REPO),
                                    fuzz_cairo.jpeg_files(REPO))
        kept = sorted(n for n in os.listdir(os.path.join(self.tmp, 'out')) if n.startswith('feed-1-2.'))
        self.assertEqual(['feed-1-2.font'] + (['feed-1-2.image'] if case['image'] is not None else [])
                         + ['feed-1-2.report', 'feed-1-2.text'], kept)
        for part, data in (('font', case['data']), ('text', case['text']), ('image', case['image'])):
            if data is not None:
                with open(os.path.join(self.tmp, 'out', 'feed-1-2.' + part), 'rb') as f:
                    self.assertTrue(f.read() == data, part)
        with open(os.path.join(self.tmp, 'out', 'feed-1-2.report')) as f:
            report = f.read()
        self.assertTrue('font: ' + case['font'] in report)
        self.assertTrue('cairo_pdf -l feed-1-2.font feed-1-2.text ' in report)
        self.assertTrue(' ' + case['seed'] in report)

    def test_a_document_that_is_given_up_is_a_finding(self):
        status, output = self.run_main('echo "status 1 out of memory" >&2')
        self.assertEqual(status, 1, output)
        self.assertTrue('FOUND  feed-0-0  the document was given up: status 1 out of memory' in output, output)
        # but not for a letter that FreeType cannot draw, nor a font that it
        # does not take (cairo_pdf writes nothing then)
        for said in ('echo "status 40 error occurred in libfreetype" >&2', 'echo "status 0 no error has occurred" >&2',
                     'echo "no face"'):
            status, output = self.run_main(said)
            self.assertEqual(status, 0, output)

    def test_undefined_behaviour_is_a_finding(self):
        status, output = self.run_main('echo "x.c:1:2: runtime error: shift exponent 64 is too large" >&2; exit 1')
        self.assertEqual(status, 1, output)
        self.assertTrue('FOUND  feed-0-0  x.c:1:2: runtime error: shift exponent 64 is too large' in output, output)

    def test_a_crash_is_a_finding(self):
        status, output = self.run_main('kill -SEGV $$')
        self.assertEqual(status, 1)
        self.assertTrue('killed by signal 11' in output, output)

    def test_a_hang_is_a_finding(self):
        status, output = self.run_main('exec sleep 30', '--timeout', '0.3', '--jobs', '1', '--cases', '1')
        self.assertEqual(status, 1)
        self.assertTrue('no answer in 0.3 seconds' in output, output)
        self.assertTrue('nor in 1.2' in output, output)

    def late_once(self, then):
        """A stand-in that has no answer the first time it is run, and does
        then the next."""
        mark = os.path.join(self.tmp, 'ran')
        return '%sif [ -e %s ]; then %s; fi; touch %s; exec sleep 30' % ('', mark, then, mark)

    def test_a_case_that_ends_when_given_longer_is_only_slow(self):
        # (it is run again with four times as long, and is named)
        status, output = self.run_main(self.late_once('exit 0'), '--timeout', '0.3', '--jobs', '1', '--cases', '1')
        self.assertEqual(status, 0, output)
        self.assertTrue('1 case(s), 0 finding(s)' in output, output)
        self.assertTrue('slow   feed-0-0  no answer in 0.3 seconds, but ended cleanly given 1.2' in output, output)
        self.assertFalse(os.path.exists(os.path.join(self.tmp, 'out')))

    def test_a_case_that_fails_when_given_longer_is_a_finding(self):
        status, output = self.run_main(self.late_once('kill -SEGV $$'), '--timeout', '0.3', '--jobs', '1',
                                       '--cases', '1')
        self.assertEqual(status, 1, output)
        self.assertTrue('FOUND  feed-0-0  killed by signal 11' in output, output)

    def test_no_fonts(self):
        empty = os.path.join(self.tmp, 'empty')
        os.makedirs(empty)
        status, _ = self.run_main('exit 0', '--repo', empty)
        self.assertEqual(status, 2)


@unittest.skipUnless(cairo.CAN_BUILD, cairo.WHY_NOT)
class Checked(unittest.TestCase):

    def test_a_short_run_of_the_real_thing_finds_nothing(self):
        """cairo_pdf with the checks built in makes four hundred cases'
        PDFs cleanly, and the checks are in it."""
        tmp = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, tmp)
        program = fuzz_cairo.build(tmp)
        with open(program, 'rb') as f:
            self.assertTrue(b'__asan_init' in f.read())
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = fuzz_cairo.main(['--program', program, '--cases', '100', '--jobs', '4', '--seed', 'c0de',
                                      '--minutes', '10', '--out', os.path.join(tmp, 'out')])
        self.assertEqual(status, 0, out.getvalue())
        self.assertTrue('400 case(s), 0 finding(s)' in out.getvalue(), out.getvalue())


class Workflow(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        try:
            import yaml
        except ImportError:
            raise unittest.SkipTest('no PyYAML')
        with open(os.path.join(REPO, '.github', 'workflows', 'fuzz-text.yml'), encoding='utf-8') as f:
            cls.wf = yaml.safe_load(f.read())

    def test_the_job(self):
        job = self.wf['jobs']['cairo']
        self.assertEqual(job['permissions'], {'contents': 'read'})
        steps = dict((s.get('name'), s) for s in job['steps'])
        self.assertTrue('python3 tools/ci/fuzz_cairo.py' in steps['Fuzz']['run'])
        # a finding fails the run, on a pull request too: the library is
        # this checkout's, not main's
        self.assertFalse('warning' in steps['Fuzz']['run'])
        upload = steps['Upload the findings']
        self.assertEqual(upload['if'], '${{ !cancelled() }}')
        self.assertEqual(upload['with']['name'], 'fuzz-cairo-findings')
        self.assertFalse(steps['Check out']['with']['persist-credentials'])

    def test_it_runs_when_what_it_fuzzes_changes(self):
        paths = self.wf[True]['pull_request']['paths']
        for path in ('tools/ci/fuzz_cairo.py', 'thirdparty/libcairo/**', 'thirdparty/libfreetype/**',
                     'thirdparty/libz/**', 'tools/ci/tests/thirdparty/cairo_pdf.c',
                     'tools/ci/tests/thirdparty/fonts/**', 'tools/ci/tests/test_cairo_pdf.py'):
            self.assertTrue(path in paths, path)


if __name__ == '__main__':
    unittest.main()
