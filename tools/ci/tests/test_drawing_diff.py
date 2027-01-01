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

"""tools/ci/drawing_diff.py: what it calls the same and what it calls a
difference, from two folders as the engine's script writes them; what it
refuses as not a whole run; how it runs an engine on each system; and that
the script, the font list and the Python agree. (What it takes for the same
in PDFs of two versions of cairo is in test_pdf_page.py.)

A gate that cannot see a difference still prints "the same", so every kind
of difference has a pair of runs here that has it: one measurement, one
pixel by one level, a picture's size, a letter, a place or a link of a
printed PDF, a case one engine did not make.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import zlib
from unittest import mock

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import drawing_diff  # noqa: E402
import test_pdf_page as pages  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))
CASES = drawing_diff.MIN_CASES


def picture(width=8, height=6, colour=(200, 100, 50, 255), dots=()):
    """A PNG file's bytes: one colour, with other pixels at dots, a list of
    (x, y, rgba)."""
    rgba = bytearray(bytes(colour) * (width * height))
    for x, y, value in dots:
        rgba[(y * width + x) * 4:(y * width + x) * 4 + 4] = bytes(value)
    return drawing_diff.write_png(width, height, bytes(rgba))


def pdf(drawing=None, link='https://openxtalk.org/', made='20261226042805Z', level=6, font=b'an outline', extra=(),
        moved=0):
    """A PDF file's bytes, as cairo writes them: a page with a drawing, the
    size of its packed data in an object of its own, a font and a link.
    level: how zlib packs; extra: more objects; moved: how far the table of
    the objects is from where they are."""
    packed = zlib.compress(drawing or PAGE, level)
    font = zlib.compress(font, level)
    objects = [b'<< /Type /Pages\n   /Kids [ 5 0 R ]\n   /Count 1\n>>',
               b'<< /Length 3 0 R\n   /Filter /FlateDecode\n>>\nstream\n' + packed + b'\nendstream',
               b'   %d' % len(packed),
               b'<< /Type /Font\n   /BaseFont /AAAAAA+Arimo\n   /FontDescriptor 7 0 R\n>>',
               b'<< /Type /Page\n   /Parent 1 0 R\n   /Contents 2 0 R\n   /Annots [ 6 0 R ]\n>>',
               b'<< /Type /Annot\n   /Subtype /Link\n   /A << /S /URI /URI (' + link.encode() + b') >>\n>>',
               b'<< /Type /FontDescriptor\n   /FontName /AAAAAA+Arimo\n   /FontFile3 8 0 R\n>>',
               b'<< /Length %d\n   /Filter /FlateDecode\n   /Subtype /Type1C\n>>\nstream\n' % len(font) + font +
               b'\nendstream',
               b'<< /Producer (cairo)\n   /CreationDate (' + made.encode() + b')\n>>'] + list(extra)
    data, places = b'%PDF-1.5\n%\xb5\xed\xae\xfb\n', []
    for i, says in enumerate(objects):
        places.append(len(data) + moved)
        data += b'%d 0 obj\n' % (i + 1) + says + b'\nendobj\n'
    table = b''.join(b'%010d 00000 n \n' % x for x in places)
    return (data + b'xref\n0 %d\n0000000000 65535 f \n' % (len(objects) + 1) + table +
            b'trailer\n<< /Size %d\n   /Root 5 0 R\n>>\nstartxref\n%d\n%%%%EOF\n' % (len(objects) + 1, len(data)))


# What its page draws: a field's border and ground, and a line of text
PAGE = (b'q\n0.62 0.61 0.57 RG 1 w\n82.5 709.5 298 -188 re S\n1 1 1 rg 83 709 298 -188 re f\n'
        b'0 0 0 rg BT\n12 0 0 12 89 697 Tm\n/f-0-0 1 Tf\n[(f)28(o)-28(x)]TJ\nET\nQ\n')


class Folders(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-test-')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def make(self, name, metrics=None, pictures=None, log=None, cases=CASES, pdfs=None):
        """A run's folder: cases pictures named case-000 onward and two
        measurements of each, then what the arguments change. metrics maps
        (case, property) to a value, or to None to leave it out; pictures
        maps a case to a file's bytes, or to None to leave it out; pdfs maps
        a case to a PDF file's bytes (none is made without it)."""
        folder = os.path.join(self.work, name)
        os.makedirs(folder)
        all_metrics, all_pictures = {}, {}
        for i in range(cases):
            case = 'case-%03d' % i
            all_metrics[(case, 'formattedWidth')] = str(100 + i)
            all_metrics[(case, 'wordRects')] = '1,2,3,4;5,6,7,8;'
            all_pictures[case] = picture()
        all_metrics.update(metrics or {})
        all_pictures.update(pictures or {})
        all_pictures = {k: v for k, v in all_pictures.items() if v is not None}
        with open(os.path.join(folder, 'metrics.txt'), 'w', encoding='utf-8') as f:
            for (case, prop), value in all_metrics.items():
                if value is not None:
                    f.write('M %s %s %s\n' % (case, prop, value))
        for case, data in all_pictures.items():
            with open(os.path.join(folder, case + '.png'), 'wb') as f:
                f.write(data)
        for case, data in (pdfs or {}).items():
            with open(os.path.join(folder, case + '.pdf'), 'wb') as f:
                f.write(data)
        if log is None:
            log = ['INFO platform=Linux version=9.7.1', 'INFO fonts loaded: 7',
                   'DONE %d %d' % (len(all_pictures), len(pdfs or {}))]
        with open(os.path.join(folder, 'log.txt'), 'w', encoding='utf-8') as f:
            f.write('\n'.join(log) + '\n')
        return folder


class Runs(Folders):
    def compare(self, old, new, report=None):
        return drawing_diff.compare_runs(drawing_diff.read_run(old), drawing_diff.read_run(new), report)

    # ------------------------------------------------------------ the same

    def test_two_runs_alike_are_the_same(self):
        self.assertEqual(self.compare(self.make('old'), self.make('new')), [])
        self.assertEqual(drawing_diff.main(['compare', self.make('a'), self.make('b')]), drawing_diff.SAME)

    def test_the_same_pixels_packed_another_way_are_the_same(self):
        # A PNG written with another filter or compression is another file
        # of the same picture
        import struct
        width, height = 8, 6
        raw = b''.join(b'\x00' + bytes((200, 100, 50)) * width for _ in range(height))

        def chunk(kind, body):
            return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff)
        rgb = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
               chunk(b'IDAT', zlib.compress(raw, 1)) + chunk(b'IEND', b''))
        self.assertNotEqual(rgb, picture())
        self.assertEqual(self.compare(self.make('old'), self.make('new', pictures={'case-003': rgb})), [])

    # -------------------------------------------------------- differences

    def test_one_measurement_is_a_difference(self):
        new = self.make('new', metrics={('case-007', 'formattedWidth'): '108'})
        found = self.compare(self.make('old'), new)
        self.assertEqual(found, [('metric', 'case-007', 'formattedWidth was 107 and is 108')])
        self.assertEqual(drawing_diff.main(['compare', os.path.join(self.work, 'old'), new]), drawing_diff.DIFFERENT)

    def test_one_word_one_pixel_along_is_a_difference(self):
        new = self.make('new', metrics={('case-000', 'wordRects'): '1,2,3,4;5,6,8,8;'})
        found = self.compare(self.make('old'), new)
        self.assertEqual([x[:2] for x in found], [('metric', 'case-000')])

    def test_one_pixel_by_one_level_is_a_difference(self):
        new = self.make('new', pictures={'case-010': picture(dots=[(5, 2, (200, 101, 50, 255))])})
        report = os.path.join(self.work, 'report')
        found = self.compare(self.make('old'), new, report)
        self.assertEqual(len(found), 1)
        kind, case, text = found[0]
        self.assertEqual((kind, case), ('pixels', 'case-010'))
        self.assertIn('1 pixels differ', text)
        self.assertIn('by up to 1 of 255', text)
        self.assertIn('within 5,2,6,3', text)
        # the pictures to look at: the two, and where they differ in red
        for suffix in ('.old.png', '.new.png', '.where.png'):
            self.assertTrue(os.path.isfile(os.path.join(report, 'case-010' + suffix)), suffix)
        with open(os.path.join(report, 'case-010.where.png'), 'rb') as f:
            width, height, rgba = drawing_diff.read_png(f.read())
        self.assertEqual(rgba[(2 * width + 5) * 4:(2 * width + 5) * 4 + 4], b'\xff\x00\x00\xff')
        self.assertNotEqual(rgba[:4], b'\xff\x00\x00\xff')

    def test_alpha_alone_is_a_difference(self):
        new = self.make('new', pictures={'case-001': picture(dots=[(0, 0, (200, 100, 50, 254))])})
        self.assertEqual([x[:2] for x in self.compare(self.make('old'), new)], [('pixels', 'case-001')])

    def test_another_size_is_a_difference(self):
        new = self.make('new', pictures={'case-002': picture(width=9)})
        found = self.compare(self.make('old'), new)
        self.assertEqual(found, [('pixels', 'case-002', 'the pictures are 8x6 and 9x6')])

    def test_a_case_only_one_engine_made_is_a_difference(self):
        new = self.make('new', pictures={'extra': picture()}, metrics={('extra', 'formattedWidth'): '5'})
        found = self.compare(self.make('old'), new)
        self.assertEqual(sorted(found), [('cases', 'extra', 'formattedWidth is measured by the new engine only'),
                                         ('cases', 'extra', 'its picture is made by the new engine only')])
        found = self.compare(new, os.path.join(self.work, 'old'))
        self.assertEqual(sorted(found), [('cases', 'extra', 'formattedWidth is measured by the old engine only'),
                                         ('cases', 'extra', 'its picture is made by the old engine only')])

    def test_a_measurement_only_one_engine_made_is_a_difference(self):
        new = self.make('new', metrics={('case-004', 'wordRects'): None})
        self.assertEqual(self.compare(self.make('old'), new),
                         [('cases', 'case-004', 'wordRects is measured by the old engine only')])

    def test_a_picture_that_is_not_one_is_a_difference(self):
        new = self.make('new', pictures={'case-005': b'not a picture'})
        found = self.compare(self.make('old'), new)
        self.assertEqual([x[:2] for x in found], [('pixels', 'case-005')])
        self.assertIn('could not be read', found[0][2])

    def test_the_report_says_which_stop_the_work(self):
        new = self.make('new', metrics={('case-007', 'formattedWidth'): '108'},
                        pictures={'case-010': picture(dots=[(5, 2, (0, 0, 0, 255))])})
        lines = drawing_diff.describe(self.compare(self.make('old'), new))
        self.assertIn('1 measurement(s) a script can read differ', lines[0])
        self.assertIn('These stop the work', lines[0])
        self.assertTrue(any(x.startswith('1 picture(s) differ') for x in lines))
        self.assertEqual(drawing_diff.describe([])[0][:8], 'The same')

    def test_the_report_says_that_pdfs_were_compared_only_when_they_were(self):
        # (the web engine and Android's print none)
        self.assertNotIn('PDF', drawing_diff.describe([])[0])
        self.assertIn('every printed PDF', drawing_diff.describe([], printed=True)[0])

    def test_the_report_has_every_letter(self):
        # What a program prints on Windows is in the code page of that computer,
        # which seldom has a "\u0159": the check ended there, in the middle of its report
        old, new = [self.make(name, metrics={('case-007', 'lines'): text}) for name, text in (('old', 'p\u0159'), ('new', 'x'))]
        env = {key: value for key, value in os.environ.items() if not key.startswith('GITHUB_')}
        done = subprocess.run([sys.executable, os.path.join(CI, 'drawing_diff.py'), 'compare', old, new], stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, env=dict(env, PYTHONIOENCODING='cp1252'), timeout=60)
        self.assertIn('  case-007: lines was p\u0159 and is x', done.stdout.decode('utf-8'))
        self.assertEqual(done.returncode, drawing_diff.DIFFERENT)

    # ---------------------------------------------------- not a whole run

    def refused(self, folder):
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff.read_run(folder)
        return str(caught.exception)

    def test_a_run_that_did_not_finish_is_refused(self):
        folder = self.make('old', log=['INFO platform=Linux'])
        self.assertIn('did not finish', self.refused(folder))
        self.assertEqual(drawing_diff.main(['compare', folder, self.make('new')]), drawing_diff.BROKEN)

    def test_a_run_with_an_error_is_refused(self):
        folder = self.make('old', log=['ERROR 348,0,0', 'DONE %d' % CASES])
        self.assertIn('ERROR 348', self.refused(folder))

    def test_a_run_with_a_picture_missing_is_refused(self):
        # DONE counts the cases; a picture that was not written is not a
        # case the other engine failed to make
        folder = self.make('old')
        os.remove(os.path.join(folder, 'case-000.png'))
        self.assertIn('%d cases and there are %d pictures' % (CASES, CASES - 1), self.refused(folder))

    def test_a_run_with_a_pdf_missing_is_refused(self):
        folder = self.make('old', pdfs={'case-000': pdf(), 'case-001': pdf()})
        self.assertEqual(sorted(drawing_diff.read_run(folder)[3]), ['case-000', 'case-001'])
        os.remove(os.path.join(folder, 'case-000.pdf'))
        self.assertIn('printed 2 PDFs and there are 1', self.refused(folder))

    def test_a_run_of_before_pdfs_were_made_has_none(self):
        # (and so has one of the web engine or of Android's)
        self.assertEqual(drawing_diff.read_run(self.make('old', log=['DONE %d' % CASES]))[3], {})
        self.assertEqual(drawing_diff.read_run(self.make('web', log=['DONE %d 0' % CASES]))[3], {})
        self.assertIn('without a count', self.refused(self.make('new', log=['DONE'])))
        self.assertIn('without a count', self.refused(self.make('newer', log=['DONE %d x' % CASES])))

    def test_a_run_of_too_few_cases_is_refused(self):
        # Two runs that both stopped early agree with each other
        folder = self.make('old', cases=CASES - 1)
        self.assertIn('only %d cases' % (CASES - 1), self.refused(folder))

    def test_an_empty_folder_is_refused(self):
        folder = os.path.join(self.work, 'empty')
        os.makedirs(folder)
        self.assertIn('no log.txt', self.refused(folder))

    def test_no_measurements_is_refused(self):
        folder = self.make('old')
        open(os.path.join(folder, 'metrics.txt'), 'w').close()
        self.assertIn('metrics.txt is empty', self.refused(folder))

    def test_a_measurement_made_twice_is_refused(self):
        folder = self.make('old')
        with open(os.path.join(folder, 'metrics.txt'), 'a', encoding='utf-8') as f:
            f.write('M case-000 formattedWidth 1\n')
        self.assertIn('measured twice', self.refused(folder))


class PrintedPDFs(Folders):
    def compare(self, old, new, report=None):
        """How two PDFs of one case differ, or None."""
        found = drawing_diff.compare_runs(drawing_diff.read_run(self.make('old', pdfs={'case-004': old})),
                                          drawing_diff.read_run(self.make('new', pdfs={'case-004': new})), report)
        shutil.rmtree(os.path.join(self.work, 'old'))
        shutil.rmtree(os.path.join(self.work, 'new'))
        self.assertLessEqual(len(found), 1)
        if not found:
            return None
        self.assertEqual(found[0][:2], ('pdf', 'case-004'))
        return found[0][2]

    def test_when_it_was_made_is_no_difference(self):
        self.assertIsNone(self.compare(pdf(), pdf()))
        self.assertIsNone(self.compare(pdf(), pdf(made='20270101000000Z')))
        # and with a date of another length, all else is somewhere else in it
        self.assertIsNone(self.compare(pdf(), pdf(made="D:20270101000000+01'00")))

    def test_the_same_packed_another_way_is_the_same(self):
        # (another zlib: the drawing's size, which is an object of its own,
        # and every place in the file are others)
        self.assertNotEqual(pdf(), pdf(level=0))
        self.assertIsNone(self.compare(pdf(), pdf(level=0)))

    def test_every_kind_of_difference(self):
        for new, text in (
                (pdf(PAGE.replace(b'(x)', b'(y)')), 'first in the drawing of page 1'),     # a letter
                (pdf(PAGE.replace(b' 89 697 ', b' 89 698 ')), '89 697 Tm'),                # its place
                (pdf(PAGE.replace(b'0.57 RG', b'0.58 RG')), '0.58 RG'),                    # a colour
                (pdf(PAGE.replace(b' re S\n', b' re f\n', 1)), 'the drawing of page 1'),   # a line
                (pdf(link='https://openxtalk.org/x'), 'first in a link'),
                (pdf(font=b'an outlime'), 'first in its data')):
            self.assertIn(text, self.compare(pdf(), new))
            self.assertIn('1 of its 8 parts differ', self.compare(pdf(), new))

    def test_a_part_more_or_less_is_a_difference(self):
        more = pdf(extra=[b'<< /Type /Annot >>'])
        self.assertEqual(self.compare(pdf(), more), '1 of its 9 parts differ (there were 8 and are 9)')
        self.assertEqual(self.compare(more, pdf()), '1 of its 9 parts differ (there were 9 and are 8)')

    def test_a_pdf_that_cannot_be_read_is_a_difference(self):
        whole = pdf()
        for name, data in (('no PDF', b'not a PDF'), ('empty', b''), ('cut', whole[:-40]),
                           ('its table is wrong', pdf(moved=3)),
                           ('its data is damaged', whole.replace(b'stream\nx', b'stream\ny', 1))):
            with self.subTest(name):
                self.assertIn('could not be read', self.compare(whole, data))
                self.assertIn('could not be read', self.compare(data, whole))
                # also when both engines make the same one
                self.assertIn('could not be read', self.compare(data, data))

    def test_the_two_are_in_the_report(self):
        report = os.path.join(self.work, 'report')
        old, new = pdf(), pdf(PAGE.replace(b'(x)', b'(y)'))
        self.compare(old, new, report)
        self.assertEqual(sorted(os.listdir(report)), ['case-004.new.pdf', 'case-004.old.pdf'])
        with open(os.path.join(report, 'case-004.new.pdf'), 'rb') as f:
            self.assertEqual(f.read(), new)

    def test_a_difference_ends_the_check(self):
        old = self.make('old', pdfs={'case-004': pdf()})
        new = self.make('new', pdfs={'case-004': pdf(link='x')})
        self.assertEqual(drawing_diff.main(['compare', old, new]), drawing_diff.DIFFERENT)
        lines = drawing_diff.describe(drawing_diff.compare_runs(drawing_diff.read_run(old), drawing_diff.read_run(new)))
        self.assertEqual(lines[0], '1 printed PDF(s) differ:')
        self.assertTrue(lines[1].startswith('  case-004: 1 of its 8 parts differ, first in a link: `'), lines[1])

    def test_a_pdf_only_one_engine_made_is_a_difference(self):
        old = drawing_diff.read_run(self.make('old', pdfs={'case-004': pdf()}))
        new = drawing_diff.read_run(self.make('new', pdfs={'case-005': pdf()}))
        self.assertEqual(drawing_diff.compare_runs(old, new),
                         [('cases', 'case-004', 'its PDF is made by the old engine only'),
                          ('cases', 'case-005', 'its PDF is made by the new engine only')])

    def test_a_case_that_cannot_be_printed(self):
        # The script says so in a measurement: the same when neither engine
        # can (a font of the machine's that nothing can be taken from), and
        # one that stops the work when only the new one cannot
        def run(name, says):
            return drawing_diff.read_run(self.make(name, {('case-004', 'printed'): says},
                                                   pdfs={'case-004': pdf()} if says == 'yes' else {}))
        failed = run('old', 'printing failed')
        self.assertEqual(drawing_diff.compare_runs(failed, run('new', 'printing failed')), [])
        self.assertEqual(drawing_diff.compare_runs(run('older', 'yes'), failed),
                         [('metric', 'case-004', 'printed was yes and is printing failed'),
                          ('cases', 'case-004', 'its PDF is made by the old engine only')])

    def test_a_run_that_printed_almost_nothing_is_no_run(self):
        # Two engines that cannot print would agree
        cases = ['case-%03d' % i for i in range(drawing_diff.MIN_PDFS)]
        for made, whole in ((cases, True), (cases[1:], False)):
            def run_engine(engine, out, timeout):
                self.make(os.path.basename(out), pdfs=dict.fromkeys(made, pdf()), cases=drawing_diff.MIN_PDFS)
                return 0
            out = os.path.join(self.work, 'whole' if whole else 'cut')
            with mock.patch.object(drawing_diff, 'run_engine', run_engine), mock.patch.object(drawing_diff, 'log'):
                if whole:
                    self.assertEqual(len(drawing_diff.run_and_read('engine', out, 1)[3]), drawing_diff.MIN_PDFS)
                else:
                    with self.assertRaisesRegex(drawing_diff.NotARun, 'printed only %d PDFs' % len(made)):
                        drawing_diff.run_and_read('engine', out, 1)


class PDFsOfTwoVersionsOfCairo(Folders):
    """Where the PDFs of the two runs say that two versions of cairo wrote them,
    what they show is compared."""

    def compare(self, old, new, metrics=None, report=None, **how):
        """The kinds and the texts of the differences of one case's PDFs."""
        runs = [drawing_diff.read_run(self.make('%s-%d' % (name, len(os.listdir(self.work))), metrics,
                                                pdfs={'case-004': data, 'case-005': other}))
                for name, data, other in (('old', old, pages.old()), ('new', new, pages.new()))]
        found = drawing_diff.compare_runs(*runs, report=report, **how)
        self.assertEqual({x[1] for x in found} - {'case-004'}, set())
        return [(kind, text) for kind, _, text in found]

    def test_one_page_in_the_words_of_each_is_the_same(self):
        self.assertIsNotNone(drawing_diff.compare_pdfs(pages.old(), pages.new()))
        self.assertEqual(self.compare(pages.old(), pages.new()), [])

    def test_what_shows_is_a_difference_and_is_named(self):
        for changes, says in ((dict(letters='AB'), "the letter 'C'"), (dict(pen=3), 'its width is'), (dict(pixel=0), 'its pixels'),
                              (dict(to='https://openxtalk.org/x'), 'of its links')):
            (kind, text), = self.compare(pages.old(), pages.new(**changes))
            self.assertEqual(kind, 'pdf')
            self.assertIn(says, text)

    def test_one_version_is_held_to_the_byte(self):
        """Then what the pages show is not enough."""
        moved = pages.old(extra='0 200 0 0 re f')
        for old, new in ((pages.new(), pages.new(widths=(600.586, 620.605, 639.65))), (pages.old(), moved)):
            self.assertIsNone(pages.pdf_page.compare(old, new) if new is not moved else None)
            runs = [drawing_diff.read_run(self.make('run-%d' % len(os.listdir(self.work)), pdfs={'case-004': x})) for x in (old, new)]
            (kind, case, text), = drawing_diff.compare_runs(*runs)
            self.assertEqual((kind, case), ('pdf', 'case-004'))
            self.assertIn('parts differ', text)

    def test_a_page_that_cannot_be_read_is_a_difference(self):
        for new in (pages.new(extra='0 0 5 5 re b'), pages.new()[:-60], b''):
            (kind, text), = self.compare(pages.old(), new)
            self.assertEqual(kind, 'pdf')
            self.assertIn('a PDF could not be read: ', text)

    def test_emoji_in_their_colours_are_known(self):
        """Up to 0.2.10 they were in one colour, on Linux. They are reported, and
        are no difference; with anything else beside them they are one."""
        (kind, text), = known = self.compare(pages.old(), pages.new(coloured=True), report=os.path.join(self.work, 'report'))
        self.assertEqual((kind, text), ('known pdf', 'its emoji are in their colours, and were in one'))
        self.assertFalse(os.path.exists(os.path.join(self.work, 'report')))
        found = [(kind, 'case-004', text)]
        self.assertEqual(drawing_diff.failing(found), [])
        said = '\n'.join(drawing_diff.describe(found, printed=True))
        self.assertIn('Every measurement and every pixel', said)
        self.assertIn('1 printed PDF(s) show in another way only what is known', said)
        self.assertIn('  case-004: its emoji are in their colours', said)
        self.assertEqual(self.compare(pages.old(low=0.2477), pages.new(coloured=True)), known)
        for changes in (dict(low=0.26), dict(letters='AB'), dict(pen=3), dict(title='x')):
            (kind, text), = self.compare(pages.old(), pages.new(coloured=True, **changes))
            self.assertEqual(kind, 'pdf', changes)
        # with more pixels it is at its place to within one of the old ones, which are 1.875 by 7.5 points here
        for finer, low in ((4, 0.25), (3, 0.35), (3, 0.15)):
            self.assertEqual(self.compare(pages.old(), pages.new(coloured=True, finer=finer, low=low)), known, (finer, low))
        # (the first of these does not show where the old one did)
        for finer, low in ((3, 0.75), (2, 0.9), (2, -0.4)):
            (kind, text), = self.compare(pages.old(), pages.new(coloured=True, finer=finer, low=low))
            self.assertEqual(kind, 'pdf', (finer, low))
        # the other way round it is not what is known, nor where the old one says what wrote it
        for old, new in ((pages.old(coloured=True), pages.new()), (pages.old(writer='cairo 1.18.2'), pages.new(coloured=True))):
            self.assertEqual([kind for kind, _ in self.compare_alone(old, new)], ['pdf'])

    def test_soft_edges_that_were_darker_are_known(self):
        """Up to 0.2.10 the colours of what is partly clear were made darker twice.
        A page can have such an edge and an emoji; anything else is a difference."""
        says = 'what is partly clear has its own colours, and had darker ones'
        for shows in (25, 128, 250):
            self.assertEqual(self.compare(pages.old(darkened=True, shows=shows), pages.new(shows=shows)), [('known pdf', says)], shows)
        self.assertEqual(self.compare(pages.old(darkened=True), pages.new(coloured=True)),
                         [('known pdf', 'its emoji are in their colours, and were in one; ' + says)])
        for changes in (dict(shows=130), dict(pixel=190), dict(picture_at=(150, 20, 191, 60)), dict(smooth=False),
                        dict(letters='AB'), dict(inline=70)):
            (kind, text), = self.compare(pages.old(darkened=True), pages.new(**changes))
            self.assertEqual(kind, 'pdf', changes)
        # the other way round it is not what is known, nor where the old one says what wrote it
        for old, new in ((pages.old(), pages.new(darkened=True)),
                         (pages.old(darkened=True, writer='cairo 1.18.2'), pages.new())):
            self.assertEqual([kind for kind, _ in self.compare_alone(old, new)], ['pdf'])

    def compare_alone(self, old, new):
        runs = [drawing_diff.read_run(self.make('alone-%d' % len(os.listdir(self.work)), pdfs={'case-004': x})) for x in (old, new)]
        return [(kind, text) for kind, _, text in drawing_diff.compare_runs(*runs)]

    def test_with_another_theme_the_text_is_compared(self):
        areas = {('case-004', 'themedAreas'): '1,1,3,3'}
        for changes, with_areas, without in (({}, [], []), (dict(box_colour=(0, 0, 0)), ['theme pdf'], ['pdf']),
                                             (dict(coloured=True, box_colour=(0, 0, 0)), ['known pdf'], ['pdf']),
                                             (dict(letters='AB'), ['pdf'], ['pdf'])):
            for metrics, kinds in ((areas, with_areas), (None, without)):
                found = self.compare(pages.old(), pages.new(**changes), metrics, other_theme=True)
                self.assertEqual([kind for kind, _ in found], kinds, changes)
        (kind, text), = self.compare(pages.old(), pages.new(text_size=13, box_colour=(0, 0, 0)), areas, other_theme=True)
        self.assertIn("the text; page 1: mark 1, the letter 'A' of Tiny at", text)


class OtherTheme(Folders):
    """--other-theme: two engines whose controls are drawn by two themes,
    the GTK 2 and the GTK 3 build. The theme draws case-010's left half and
    a control of it at 5,0,7,3; the rest is the engine's own drawing."""

    AREAS = '0,0,4,6;5,0,7,3'

    def setUp(self):
        super().setUp()
        # (the control has two colours in the old engine's picture)
        self.old = self.themed('old', [(5, 0, (9, 9, 9, 255))])

    def themed(self, name, dots, metrics=None, **others):
        themed = {('case-010', 'themedAreas'): self.AREAS}
        themed.update(metrics or {})
        return self.make(name, metrics=themed, pictures={'case-010': picture(dots=dots)}, **others)

    def compare(self, old, new, report=None, other_theme=True):
        return drawing_diff.compare_runs(drawing_diff.read_run(old), drawing_diff.read_run(new), report, other_theme)

    def test_pixels_in_the_areas_may_differ(self):
        new = self.themed('new', [(1, 1, (0, 0, 0, 255)), (3, 5, (1, 2, 3, 255)), (6, 2, (8, 8, 8, 255))])
        found = self.compare(self.old, new)
        self.assertEqual([x[:2] for x in found], [('theme', 'case-010')])
        self.assertEqual(drawing_diff.failing(found), [])
        self.assertEqual(drawing_diff.main(['compare', '--other-theme', self.old, new]), drawing_diff.SAME)
        text = '\n'.join(drawing_diff.describe(found))
        self.assertIn('1 picture(s) differ only where the desktop\'s theme draws', text)
        self.assertNotIn('These stop the work', text)

    def test_only_when_it_is_asked_for(self):
        new = self.themed('new', [(1, 1, (0, 0, 0, 255)), (5, 0, (9, 9, 9, 255))])
        self.assertEqual([x[:2] for x in self.compare(self.old, new, other_theme=False)], [('pixels', 'case-010')])
        self.assertEqual(drawing_diff.main(['compare', self.old, new]), drawing_diff.DIFFERENT)

    def test_one_pixel_beside_them_is_a_difference(self):
        # 4,1 is right of the left half, 7,0 right of the control, 5,3 below
        for i, (x, y) in enumerate(((4, 1), (7, 0), (5, 3))):
            new = self.themed('new%d' % i, [(1, 1, (0, 0, 0, 255)), (5, 0, (9, 9, 9, 255)), (x, y, (200, 101, 50, 255))])
            report = os.path.join(self.work, 'report%d' % i)
            found = self.compare(self.old, new, report)
            self.assertEqual([x[:2] for x in found], [('pixels', 'case-010')])
            # counted and shown without the theme's pixels
            self.assertIn('1 pixels differ', found[0][2])
            self.assertIn('within %d,%d,%d,%d' % (x, y, x + 1, y + 1), found[0][2])
            self.assertEqual(sorted(os.listdir(report)),
                             ['case-010.new.png', 'case-010.old.png', 'case-010.where.png'])
            self.assertEqual(drawing_diff.main(['compare', '--other-theme', self.old, new]), drawing_diff.DIFFERENT)

    def test_a_control_that_is_not_drawn_is_a_difference(self):
        new = self.themed('new', [])
        report = os.path.join(self.work, 'report')
        found = self.compare(self.old, new, report)
        self.assertEqual(found, [('pixels', 'case-010', 'nothing is drawn within 5,0,7,3 any more')])
        self.assertEqual(sorted(os.listdir(report)), ['case-010.new.png', 'case-010.old.png'])
        self.assertEqual(drawing_diff.main(['compare', '--other-theme', self.old, new]), drawing_diff.DIFFERENT)

    def test_the_text_of_a_printed_pdf_is_the_same(self):
        dots = [(5, 0, (9, 9, 9, 255))]
        old = self.themed('older', dots, pdfs={'case-010': pdf(), 'case-011': pdf()})
        border = pdf(PAGE.replace(b'0.62 0.61 0.57 RG', b'0.5 0.5 0.5 RG'))
        found = self.compare(old, self.themed('new', dots, pdfs={'case-010': border, 'case-011': pdf()}))
        self.assertEqual([x[:2] for x in found], [('theme pdf', 'case-010')])
        self.assertEqual(drawing_diff.failing(found), [])
        text = '\n'.join(drawing_diff.describe(found, printed=True))
        self.assertIn('1 printed PDF(s) of what the theme draws differ, with the same text', text)
        self.assertNotIn('picture(s) differ', text)
        # a letter, its place and the font are not the theme's
        for i, new in enumerate((pdf(PAGE.replace(b'(x)', b'(y)')), pdf(PAGE.replace(b' 89 697 ', b' 89 698 ')),
                                 pdf(font=b'an outlime'))):
            found = self.compare(old, self.themed('new%d' % i, dots, pdfs={'case-010': new, 'case-011': pdf()}))
            self.assertEqual([x[:2] for x in found], [('pdf', 'case-010')])
            self.assertIn('the text or its fonts', found[0][2])
        # and a case that has nothing of the theme's prints the same in all
        found = self.compare(old, self.themed('newer', dots, pdfs={'case-010': pdf(), 'case-011': border}))
        self.assertEqual([x[:2] for x in found], [('pdf', 'case-011')])

    def test_a_measurement_still_stops_the_work(self):
        # and so does an area that is not the same in both
        new = self.themed('new', [(5, 0, (9, 9, 9, 255))], {('case-007', 'formattedWidth'): '108'})
        self.assertEqual([x[:2] for x in self.compare(self.old, new)], [('metric', 'case-007')])
        wider = self.themed('wider', [(5, 0, (9, 9, 9, 255))], {('case-010', 'themedAreas'): '0,0,5,6;5,0,7,3'})
        self.assertEqual([x[:2] for x in self.compare(self.old, wider)], [('metric', 'case-010')])

    def test_a_case_with_no_areas_is_compared_whole(self):
        new = self.themed('new', [(5, 0, (9, 9, 9, 255))])
        shutil.copyfile(os.path.join(new, 'case-010.png'), os.path.join(new, 'case-011.png'))
        self.assertEqual([x[:2] for x in self.compare(self.old, new)], [('pixels', 'case-011')])

    def test_another_size_is_a_difference(self):
        new = self.make('new', metrics={('case-010', 'themedAreas'): self.AREAS},
                        pictures={'case-010': picture(width=9)})
        self.assertEqual([x[:2] for x in self.compare(self.old, new)], [('pixels', 'case-010')])

    def test_an_area_may_reach_past_the_picture(self):
        # a long label's button does
        metrics = {('case-010', 'themedAreas'): '-3,-2,4,99;40,40,50,50'}
        old = self.themed('older', [], metrics)
        new = self.themed('new', [(0, 0, (0, 0, 0, 255)), (3, 5, (0, 0, 0, 255))], metrics)
        self.assertEqual([x[:2] for x in self.compare(old, new)], [('theme', 'case-010')])

    def test_an_area_that_is_not_one_is_refused(self):
        metrics = {('case-010', 'themedAreas'): '0,0,4'}
        old, new = self.themed('older', [], metrics), self.themed('new', [(0, 0, (0, 0, 0, 255))], metrics)
        self.assertEqual(drawing_diff.main(['compare', '--other-theme', old, new]), drawing_diff.BROKEN)


class Pictures(unittest.TestCase):
    def test_a_picture_reads_back_as_written(self):
        rgba = bytes(range(256)) * 3
        width, height = 16, 12
        self.assertEqual(drawing_diff.read_png(drawing_diff.write_png(width, height, rgba)), (width, height, rgba))

    def test_the_same_pictures_compare_as_none(self):
        a = drawing_diff.read_png(picture())
        self.assertIsNone(drawing_diff.compare_pixels(a, a))

    def test_the_box_holds_every_pixel_that_differs(self):
        a = drawing_diff.read_png(picture())
        b = drawing_diff.read_png(picture(dots=[(1, 1, (0, 0, 0, 255)), (6, 4, (200, 100, 60, 255))]))
        diff = drawing_diff.compare_pixels(a, b)
        self.assertEqual((diff['pixels'], diff['largest'], diff['box']), (2, 200, (1, 1, 7, 5)))


class Engines(unittest.TestCase):
    """How an engine is run: on Linux on an X server of its own, on Windows
    and macOS on the desktop that is there."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-drawing-diff-test-')
        self.engine = os.path.join(self.work, 'engine')
        self.put(b'an engine', 'engine')
        self.libraries('')

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def put(self, data, *path):
        path = os.path.join(self.work, *path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)

    def libraries(self, folder):
        """Puts the libraries that the engines of Linux and Windows print a
        PDF with into a folder beside the engine, and nowhere else."""
        for name in ('revpdfprinter.so', 'revpdfprinter.dll'):
            for old in ('', 'Support'):
                if os.path.isfile(os.path.join(self.work, old, name)):
                    os.remove(os.path.join(self.work, old, name))
            if folder is not None:
                self.put(name.encode(), folder, name)

    def run_on(self, platform, answer=None):
        """Runs an engine as on platform. Returns its status, what was
        started (the arguments and the environment) and the X server."""
        started = []
        server = mock.Mock()

        def run(args, **kwargs):
            started.append((args, kwargs['env']))
            self.beside = sorted(os.listdir(os.path.dirname(args[0])))
            if isinstance(answer, Exception):
                raise answer
            return subprocess.CompletedProcess(args, 0, stdout=b'what it said')

        with mock.patch.object(drawing_diff.sys, 'platform', platform), \
                mock.patch.object(drawing_diff, 'start_xvfb', return_value=(server, ':77')) as xvfb, \
                mock.patch.object(drawing_diff.subprocess, 'run', run), \
                mock.patch.dict(os.environ, {'DISPLAY': ':0', 'WAYLAND_DISPLAY': 'wayland-0'}):
            code = drawing_diff.run_engine(self.engine, os.path.join(self.work, 'out'))
        self.assertEqual(len(started), 1)
        return code, started[0][0], started[0][1], server, xvfb

    def test_on_linux_on_an_x_server_of_its_own(self):
        code, args, env, server, xvfb = self.run_on('linux')
        self.assertEqual(code, 0)
        self.assertEqual(args, [self.engine, drawing_diff.SCRIPT])
        self.assertEqual(env['DISPLAY'], ':77')
        self.assertNotIn('WAYLAND_DISPLAY', env)
        self.assertNotIn('OXT_DRAWING_PDF_LIBRARY', env)   # (it is beside the engine)
        # and the server ends with the engine
        xvfb.assert_called_once_with()
        server.kill.assert_called_once_with()

    def test_on_windows_on_the_desktop(self):
        code, args, env, server, xvfb = self.run_on('win32')
        self.assertEqual(code, 0)
        self.assertEqual(args, [self.engine, drawing_diff.SCRIPT.replace('\\', '/')])
        self.assertEqual(env['OXT_DRAWING_OUT'], os.path.join(self.work, 'out').replace('\\', '/'))
        self.assertEqual(len(env['OXT_DRAWING_FONTS'].split('\n')), len(drawing_diff.FONTS))
        self.assertEqual(len(env['OXT_DRAWING_PICTURES'].split('\n')), len(drawing_diff.PICTURES))
        xvfb.assert_not_called()

    def test_a_packages_engine_gets_its_pdf_library_beside_it(self):
        # An engine loads it from beside itself; in a package it is in
        # Support, from where a standalone's builder takes it
        self.libraries('Support')
        for platform, library in (('linux', 'revpdfprinter.so'), ('win32', 'revpdfprinter.dll')):
            code, args, env, server, xvfb = self.run_on(platform)
            self.assertEqual(code, 0)
            self.assertNotEqual(args[0], self.engine)
            self.assertEqual(self.beside, ['engine', library])
            # the copy is gone, and nothing was put into the package
            self.assertFalse(os.path.exists(os.path.dirname(args[0])))
            self.assertEqual(sorted(os.listdir(self.work)), ['Support', 'engine', 'out'])
            self.assertEqual(env['OXT_DRAWING_OUT'].replace('\\', '/'),
                             os.path.join(self.work, 'out').replace('\\', '/'))

    def test_on_a_mac_in_its_app(self):
        # A build has the library beside the app, a package in Support beside
        # it, and the IDE's engine in the app itself. The app is signed, so
        # it runs where it is and nothing is put into it: the script is told
        # where the library is
        inside = ('Engine.app', 'Contents', 'MacOS')
        self.put(b'an engine', *inside, 'Engine')
        self.engine = os.path.join(self.work, *inside, 'Engine')
        for folder in ((), ('Support',), inside):
            library = os.path.join(self.work, *folder, 'revpdfprinter.bundle')
            self.put(b'its program', *folder, 'revpdfprinter.bundle', 'Contents', 'MacOS', 'revpdfprinter')
            code, args, env, server, xvfb = self.run_on('darwin')
            self.assertEqual(code, 0)
            self.assertEqual(args, [self.engine, drawing_diff.SCRIPT])
            self.assertEqual(env['OXT_DRAWING_PDF_LIBRARY'], library)
            self.assertEqual(env['DISPLAY'], ':0')
            xvfb.assert_not_called()
            self.assertEqual(self.beside, ['Engine'] + ['revpdfprinter.bundle'] * (folder is inside))
            shutil.rmtree(library)
        with mock.patch.object(drawing_diff.sys, 'platform', 'darwin'), \
                self.assertRaisesRegex(RuntimeError, 'cannot print a PDF: there is no .*revpdfprinter.bundle'):
            drawing_diff.run_engine(self.engine, os.path.join(self.work, 'out'))

    def test_an_engine_that_can_print_no_pdf_is_not_run(self):
        self.libraries(None)
        for platform, name in (('linux', 'revpdfprinter.so'), ('win32', 'revpdfprinter.dll')):
            with mock.patch.object(drawing_diff.sys, 'platform', platform), \
                    self.assertRaisesRegex(RuntimeError, 'cannot print a PDF: there is no .*' + re.escape(name)):
                drawing_diff.run_engine(self.engine, os.path.join(self.work, 'out'))

    def test_what_the_engine_said_is_kept(self):
        self.run_on('win32')
        with open(os.path.join(self.work, 'out', 'engine-output.txt'), 'rb') as f:
            self.assertEqual(f.read(), b'what it said')

    def test_an_engine_that_had_to_be_stopped(self):
        for platform in ('linux', 'win32'):
            code = self.run_on(platform, subprocess.TimeoutExpired('engine', 600))[0]
            self.assertIsNone(code)

    def test_a_script_gets_forward_slashes_on_windows(self):
        with mock.patch.object(drawing_diff.sys, 'platform', 'win32'):
            self.assertEqual(drawing_diff.lc_path('D:\\a\\out'), 'D:/a/out')
        with mock.patch.object(drawing_diff.sys, 'platform', 'linux'):
            self.assertEqual(drawing_diff.lc_path('/tmp/a\\b'), '/tmp/a\\b')

    def test_no_engine_is_run_on_another_system(self):
        with mock.patch.object(drawing_diff.sys, 'platform', 'freebsd14'), \
                mock.patch.object(drawing_diff, 'log') as log:
            self.assertEqual(drawing_diff.main(['run', '--engine', self.engine, '--out', self.work]),
                             drawing_diff.BROKEN)
            self.assertEqual(drawing_diff.main(['check', '--old', self.engine, '--new', self.engine,
                                                '--out', self.work]), drawing_diff.BROKEN)
        self.assertEqual({str(c.args[0]) for c in log.call_args_list},
                         {'The drawing diff runs its engines on Linux, Windows and macOS only'})


class Checks(Folders):
    """The runs of the two engines that "check" makes, and what it makes of them."""

    def test_a_checks_report_holds_nothing_of_an_earlier_ones(self):
        out = os.path.join(self.work, 'out')
        for name in ('report', 'unstable', 'mine'):
            os.makedirs(os.path.join(out, name))
        run = {('case-001', 'printed'): 'yes'}, {}, [], {}
        with mock.patch.object(drawing_diff.sys, 'platform', 'linux'), mock.patch.object(drawing_diff, 'log'), \
                mock.patch.object(drawing_diff, 'run_and_read', return_value=run):
            self.assertEqual(drawing_diff.main(['check', '--old', 'a', '--new', 'b', '--out', out]), drawing_diff.SAME)
        self.assertEqual(os.listdir(out), ['mine'])

    def check_with(self, olds, new, *options):
        """The status of a check whose old engine makes the first runs, in their
        order, and whose new one makes the last, and what it said. A run is a
        dict of cases to a measurement of each, or what read_run gives. Each run
        must be made, and in a folder of its own."""
        runs = [x if isinstance(x, tuple) else ({(case, 'lines'): value for case, value in x.items()}, {}, [], {})
                for x in olds + [new]]
        waiting, folders = {'old': runs[:-1], 'new': runs[-1:]}, []

        def run_and_read(engine, folder, timeout):
            folders.append(os.path.relpath(folder, out))
            return waiting[engine].pop(0)

        out = os.path.join(self.work, 'out')
        with mock.patch.object(drawing_diff.sys, 'platform', 'linux'), mock.patch.object(drawing_diff, 'log') as log, \
                mock.patch.object(drawing_diff, 'run_and_read', run_and_read):
            status = drawing_diff.main(['check', '--old', 'old', '--new', 'new', '--out', out] + list(options))
        self.assertEqual(waiting, {'old': [], 'new': []})
        self.assertEqual(folders, (['old', 'old-again', 'new'] + ['old-%d' % n for n in range(3, 9)])[:len(runs)])
        return status, '\n'.join(str(c.args[0]) for c in log.call_args_list)

    def test_what_differs_is_said_to_be_where_it_is(self):
        """The folder is named for the pictures and for the PDFs that are in it,
        and for neither where only a measurement differs."""
        said = []
        report = os.path.join(self.work, 'report')
        for new, names in ((dict(metrics={('case-004', 'formattedWidth'): '1'}), []),
                           (dict(pictures={'case-004': picture(dots=[(1, 1, (0, 0, 0, 255))])}), ['The pictures that differ']),
                           (dict(pdfs={'case-004': pdf(link='x')}), ['The PDFs that differ'])):
            shutil.rmtree(report, ignore_errors=True)
            runs = [drawing_diff.read_run(self.make('%s-%d' % (name, len(os.listdir(self.work))),
                                                    **dict(dict(pdfs={'case-004': pdf()}), **changes)))
                    for name, changes in (('old', {}), ('new', new))]
            found = drawing_diff.compare_runs(*runs, report=report)
            del said[:]
            with mock.patch.object(drawing_diff, 'log', said.append):
                self.assertEqual(drawing_diff.finish(found, report, 'old', 'new', printed=True), drawing_diff.DIFFERENT)
            self.assertEqual([x[:x.index(' are in ' + report)] for x in said if report in x], names)

    def test_an_old_engine_that_does_not_always_make_a_case_alike(self):
        """Up to 0.2.10 an engine broke a line of Thai in another place in some of
        its runs. It must not depend on chance whether a build passes."""
        right, wrong = {'thai': '1', 'other': '4'}, {'thai': '2', 'other': '4'}
        self.assertEqual(self.check_with([right, right], right), (drawing_diff.SAME, '\n'.join((
            'The old engine, old:', 'The old engine again, to see that it draws the same way twice:', 'The new engine, new:',
            'The same: every measurement, every printed PDF and every pixel of the old engine and the new engine agree.'))))
        for olds in ([wrong, right], [right, wrong], [wrong, wrong, right], [wrong] * (drawing_diff.MOST_RUNS - 1) + [right]):
            status, said = self.check_with(olds, right)
            self.assertEqual(status, drawing_diff.SAME)
            self.assertIn('The old engine does not always make thai alike. In 1 of its %d runs it is as the new engine '
                          'makes it.' % len(olds), said)
            self.assertEqual(said.count('It makes thai in another way than each of these runs. The old engine once more, '
                                        'to see whether it always makes it so:'), len(olds) - 2)
        # (two cases, each wrong in another run)
        status, said = self.check_with([{'thai': '2', 'other': '4'}, {'thai': '1', 'other': '5'}], right)
        self.assertEqual(status, drawing_diff.SAME)

    def test_what_the_old_engine_never_does_is_a_difference(self):
        right, wrong = {'thai': '1', 'other': '4'}, {'thai': '2', 'other': '4'}
        status, said = self.check_with([right] * drawing_diff.MOST_RUNS, wrong)
        self.assertEqual(status, drawing_diff.DIFFERENT)
        self.assertIn('thai: lines was 1 and is 2', said)
        self.assertNotIn('does not always', said)
        # the run that is compared is one that the engine made twice
        status, said = self.check_with([wrong] + [right] * (drawing_diff.MOST_RUNS - 1), {'thai': '3', 'other': '5'})
        self.assertEqual(status, drawing_diff.DIFFERENT)
        self.assertIn('It makes other and thai in another way', said)
        self.assertIn('thai: lines was 1 and is 3', said)
        self.assertIn('other: lines was 4 and is 5', said)
        # a case that is only in some of the runs
        status, said = self.check_with([right] * drawing_diff.MOST_RUNS, {'other': '4'})
        self.assertEqual(status, drawing_diff.DIFFERENT)
        self.assertIn('thai: lines is measured by the old engine only', said)
        self.assertEqual(self.check_with([right, {'other': '4'}], {'other': '4'})[0], drawing_diff.SAME)

    def test_what_the_old_engine_makes_in_another_way_each_time_ends_the_check(self):
        olds = [{'clock': str(n), 'other': '4'} for n in range(drawing_diff.MOST_RUNS)]
        status, said = self.check_with(olds, {'clock': '9', 'other': '5'})
        self.assertEqual(status, drawing_diff.BROKEN)
        self.assertIn('The old engine did not make 1 thing(s) the same way twice', said)
        self.assertIn('clock: lines was 0 and is 1', said)
        self.assertNotIn('other: lines', said)

    def test_what_may_differ_is_no_reason_for_another_run(self):
        """Neither where another theme draws, nor what PDFs are known to show in
        another way."""
        areas = {('case-004', 'themedAreas'): '1,1,3,3'}
        old = [drawing_diff.read_run(self.make('old-%d' % n, areas, pdfs={
            'case-004': pages.old(), 'case-005': pages.old()})) for n in range(2)]
        new = drawing_diff.read_run(self.make('new', areas, pdfs={
            'case-004': pages.new(box_colour=(0, 0, 0)), 'case-005': pages.new(coloured=True)}))
        status, said = self.check_with(old, new, '--other-theme')
        self.assertEqual(status, drawing_diff.SAME)
        self.assertIn('1 printed PDF(s) of what the theme draws differ, with the same text', said)
        self.assertIn('  case-005: its emoji are in their colours', said)

    def test_the_run_that_is_compared_has_each_case_whole(self):
        def run(name):
            return ({(case, what): name for case in ('a', 'b') for what in ('x', 'y')}, {'a': name, 'b': name}, [name],
                    {'a': name})
        one, two = run('one'), run('two')
        del two[0]['b', 'y'], two[1]['b']
        two[3]['b'] = 'two'
        self.assertEqual(drawing_diff.with_cases_of(one, {}), one)
        self.assertEqual(drawing_diff.with_cases_of(one, {'b': two}), (
            {('a', 'x'): 'one', ('a', 'y'): 'one', ('b', 'x'): 'two'}, {'a': 'one'}, ['one'], {'a': 'one', 'b': 'two'}))
        self.assertEqual(one, run('one'))


class ChangedOnPurpose(Folders):
    """--changed: the cases that were changed, with the reason for each. And a case
    that the old engine could not print at all."""

    check_with = Checks.check_with
    OTHER = PAGE.replace(b'(x)', b'(o)')

    def setUp(self):
        super().setUp()
        self.changed = os.path.join(self.work, 'changed.txt')
        self.write('# A comment\n\ncase-00[45]   its letters were one behind the other   # and one here\n'
                   'case-09*      a second reason\nprinted/*   not of this check\n')

    def write(self, text):
        with open(self.changed, 'w', encoding='utf-8') as f:
            f.write(text)

    def run_of(self, name, page=PAGE, says='yes', case='case-004', **others):
        """A run whose case is printed with this drawing, or not at all."""
        others.setdefault('metrics', {})[(case, 'printed')] = says
        page = page if page.startswith(b'%PDF') else pdf(page)
        return self.make(name, pdfs={case: page} if says == 'yes' else {}, **others)

    def compare(self, old, new, *more):
        """compare's status, and what it says."""
        with mock.patch.object(drawing_diff, 'log') as said:
            status = drawing_diff.main(['compare', old, new] + list(more))
        return status, '\n'.join(str(x.args[0]) for x in said.call_args_list)

    def check(self, *runs, changed=True):
        """The status of a check whose engines make these runs, the last is the new
        engine's."""
        runs = [drawing_diff.read_run(x) for x in runs]
        return self.check_with(runs[:-1], runs[-1], *(['--changed', self.changed] if changed else []))[0]

    def test_its_pdf_may_differ(self):
        old, new = self.run_of('old'), self.run_of('new', self.OTHER)
        self.assertEqual(self.compare(old, new)[0], drawing_diff.DIFFERENT)
        report = os.path.join(self.work, 'report')
        status, said = self.compare(old, new, '--changed', self.changed, '--report', report)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(re.sub(r' \(1 of its 8 parts differ, first in the drawing .*\)', ' (...)', said).split('\n'), [
            'Every measurement and every pixel that the engine draws of %s and %s agree.' % (old, new),
            '1 printed PDF(s) differ, which were changed on purpose:',
            '  case-004: its letters were one behind the other (...)',
            # what the file still has and nothing needs is named, so that it can go
            'Nothing needed these entries of the --changed file any more: case-09*.'])
        self.assertEqual(sorted(os.listdir(report)), ['case-004.new.pdf', 'case-004.old.pdf'])

    def test_of_two_versions_of_cairo_too(self):
        old, new = self.run_of('old', pages.old()), self.run_of('new', pages.new(text_at=(30.1, 120)))
        self.assertEqual(self.compare(old, new)[0], drawing_diff.DIFFERENT)
        self.assertEqual(self.compare(old, new, '--changed', self.changed)[0], drawing_diff.SAME)

    def test_its_lines_alone_may_lie_elsewhere(self):
        """Then the text, the areas and the pictures of its PDF are compared as ever."""
        self.write('lines/case-00[45]   its border lies where the screen has it\nlines/case-09*   a second reason\n')
        frame = '0 0 1 RG 10 10 50 40 re S'
        old = self.run_of('old', pages.new(extra=frame))
        new = self.run_of('new', pages.new(extra='0 0 1 RG 10 10 51 41 re S'))
        report = os.path.join(self.work, 'report')
        self.assertEqual(self.compare(old, new)[0], drawing_diff.DIFFERENT)
        status, said = self.compare(old, new, '--changed', self.changed, '--report', report)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(re.sub(r' \(1 of its \d+ parts differ, first in the drawing .*\)', ' (...)', said).split('\n'), [
            'Every measurement and every pixel that the engine draws of %s and %s agree.' % (old, new),
            '1 printed PDF(s) differ in where a line lies, and in nothing else, which was changed on purpose:',
            '  case-004: its border lies where the screen has it (...)',
            'Nothing needed these entries of the --changed file any more: lines/case-09*.'])
        self.assertEqual(sorted(os.listdir(report)), ['case-004.new.pdf', 'case-004.old.pdf'])
        # and it is no reason to run the old engine again
        self.assertEqual(self.check(old, old, new), drawing_diff.SAME)

        def other(**changes):
            changes.setdefault('extra', frame)
            return self.run_of('run-%d' % len(os.listdir(self.work)), pages.new(**changes))
        for changes in (dict(extra='0 0 1 RG 59.5 50.5 -50 -40 re S'),              # (from another corner on)
                        dict(corners=((20, 141), (120, 141), (70, 190)))):          # (one that is no box)
            self.assertEqual(self.compare(old, other(**changes), '--changed', self.changed)[0], drawing_diff.SAME, changes)
        for changes in (dict(extra='0 0 1 RG 10 10 51.5 40 re S'),                  # further than a point
                        dict(extra='[3 2] 0 d 0 0 1 RG 10 10 51 41 re S'),          # with something else about it
                        dict(extra='0 0 1 RG 2 w 10 10 51 41 re S'), dict(extra='0 0 0.9 RG 10 10 51 41 re S'),
                        dict(extra='q 0 0 40 40 re W n 0 0 1 RG 10 10 51 41 re S Q'),
                        dict(extra='0 0 1 rg 10 10 51 41 re f'),                    # an area
                        dict(extra=frame + ' ' + frame), dict(extra=''),            # a line more, or less
                        dict(box=(20, 20, 120, 80.5)), dict(text_at=(30.5, 120)), dict(pixel=0), dict(title='x')):
            self.assertEqual(self.compare(old, other(**changes), '--changed', self.changed)[0], drawing_diff.DIFFERENT, changes)
        # an entry of the whole PDF is enough by itself
        self.write('lines/case-004   a reason\ncase-004   another\n')
        self.assertIn('  case-004: another (', self.compare(old, new, '--changed', self.changed)[1])

    def test_the_lines_of_what_is_seen_through_and_of_two_versions_of_cairo(self):
        self.write('lines/case-004   its border lies where the screen has it\n')

        def compare(one, other):
            runs = [self.run_of('run-%d' % len(os.listdir(self.work)), x) for x in (one, other)]
            for x in runs:
                os.rename(x, x + '-')       # (so that the next is not of the same name)
            return self.compare(*([x + '-' for x in runs] + ['--changed', self.changed]))[0]
        # lines in a group
        was = pages.new(framed=(25, 92, 60, 108))
        self.assertEqual(compare(was, pages.new(framed=(25, 92, 61, 109))), drawing_diff.SAME)
        self.assertEqual(compare(was, pages.new(framed=(25, 92, 62, 108))), drawing_diff.DIFFERENT)
        for changes in (dict(group_alpha=0.4), dict(in_group=(0, 0.9, 0))):
            self.assertEqual(compare(was, pages.new(framed=(25, 92, 61, 109), **changes)), drawing_diff.DIFFERENT, changes)
        # two versions of cairo, with what is known to be shown in another way or without
        further = ((20, 141), (120, 141), (70, 190))
        for changes in ({}, dict(coloured=True)):
            self.assertEqual(compare(pages.old(), pages.new(corners=further, **changes)), drawing_diff.SAME, changes)
            self.assertEqual(compare(pages.old(), pages.new(corners=further, letters='AB', **changes)), drawing_diff.DIFFERENT)
        self.assertEqual(compare(pages.old(writer='cairo 1.18.2'), pages.new(corners=further)), drawing_diff.SAME)
        self.assertEqual(compare(pages.old(writer='cairo 1.18.2'), pages.new(corners=further, coloured=True)),
                         drawing_diff.DIFFERENT)
        # what cannot be read is not the same
        self.assertEqual(compare(was, pages.new(framed=(25, 92, 61, 109), extra='0 0 5 5 re b')), drawing_diff.DIFFERENT)

    def test_and_nothing_else(self):
        old = self.run_of('old')
        for i, new in enumerate((
                self.run_of('new', self.OTHER, metrics={('case-004', 'formattedWidth'): '1'}),
                self.run_of('new1', self.OTHER, pictures={'case-004': picture(dots=[(1, 1, (0, 0, 0, 255))])}),
                self.run_of('new2', says='printing failed'),      # not printed any more
                self.run_of('new3', b'%PDF-1.5 cut short'),
                self.run_of('new4', self.OTHER, case='case-014'))):    # another case
            self.assertEqual(self.compare(old, new, '--changed', self.changed)[0], drawing_diff.DIFFERENT, i)

    def test_a_picture_may_differ_too(self):
        # its own entry says so: that of the PDF does not, nor the other way round
        def run(name, page=PAGE, dots=(), width=8):
            return self.run_of(name, page, pictures={'case-004': picture(width, dots=dots)})
        old, dot = run('old'), [(1, 1, (0, 0, 0, 255))]
        new, both, wider = run('new', dots=dot), run('both', self.OTHER, dot), run('wider', width=9)
        self.write('screen/case-00[45]   a number was back to front\nscreen/case-09*   a second reason\n')
        status, said = self.compare(old, new, '--changed', self.changed)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(said.split('\n'), [
            'Every measurement and every other pixel that the engine draws of %s and %s agree.' % (old, new),
            '1 picture(s) differ, which were changed on purpose:',
            '  case-004: a number was back to front (1 pixels differ (2.08%), by up to 200 of 255 in a channel, '
            'within 1,1,2,2)',
            'Nothing needed these entries of the --changed file any more: screen/case-09*.'])
        self.assertEqual(self.compare(old, both, '--changed', self.changed)[0], drawing_diff.DIFFERENT)
        self.assertEqual(self.compare(old, wider, '--changed', self.changed)[0], drawing_diff.DIFFERENT)
        self.assertEqual(self.check(old, old, new), drawing_diff.SAME)

    def test_what_a_script_measures_may_differ_too(self):
        # Only what an entry names of it. No entry for its PDF or its picture says so
        def run(name, width='104', lines='1', **others):
            return self.run_of(name, metrics={('case-004', 'formattedWidth'): width, ('case-004', 'lines'): lines},
                               **others)
        old, new = run('old'), run('new', '301')
        self.write('case-004   a reason\nscreen/case-004   a reason\n')
        self.assertEqual(self.compare(old, new, '--changed', self.changed)[0], drawing_diff.DIFFERENT)
        self.write('measured/case-00[45]/formattedWidth   an emoji has a width\n'
                   'measured/case-09*/lines   a second reason\n')
        status, said = self.compare(old, new, '--changed', self.changed)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(said.split('\n'), [
            'Every other measurement and every pixel that the engine draws of %s and %s agree.' % (old, new),
            '1 measurement(s) differ, which were changed on purpose:',
            '  case-004: formattedWidth was 104 and is 301 (an emoji has a width)',
            'Nothing needed these entries of the --changed file any more: measured/case-09*/lines.'])
        # and it is no reason to run the old engine again
        self.assertEqual(self.check(old, old, new), drawing_diff.SAME)
        for i, other in enumerate((
                run('lines', '301', '2'),       # another measurement of it
                run('none', None),              # one that the new engine does not have
                run('drawn', '301', pictures={'case-004': picture(dots=[(1, 1, (0, 0, 0, 255))])}),
                run('printed', '301', page=self.OTHER),
                self.run_of('another', metrics={('case-004', 'lines'): '1', ('case-014', 'formattedWidth'): '301'}))):
            self.assertEqual(self.compare(old, other, '--changed', self.changed)[0], drawing_diff.DIFFERENT, i)

    def test_a_case_that_could_not_be_printed_before(self):
        old, new = self.run_of('old', says='printing failed'), self.run_of('new')
        status, said = self.compare(old, new)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(said, 'Every other measurement and every pixel that the engine draws of %s and %s agree.\n'
                               '1 case(s) that %s could not print are printed now: case-004.' % (old, new, old))
        # it can be one of the file's, which is then needed
        self.assertNotIn('case-00[45]', self.compare(old, new, '--changed', self.changed)[1])

    def test_the_old_engine_makes_it_another_way_each_time(self):
        # Up to 0.2.10 on Windows, whether an Arabic text can be printed is one
        # of the things that come out by chance. It is no reason to run it again
        old, other, failed = self.run_of('old'), self.run_of('other', self.OTHER), self.run_of('failed', says='x')
        third = self.run_of('third', PAGE.replace(b'(x)', b'(a)'))
        for again in (other, failed):
            self.assertEqual(self.check(old, again, third), drawing_diff.SAME)
            self.assertEqual(self.check(again, old, third), drawing_diff.SAME)
        # What else is different of it is a difference still, once the old
        # engine has shown twice what it makes
        wider = self.run_of('wider', self.OTHER, metrics={('case-004', 'formattedWidth'): '1'})
        self.assertEqual(self.check(*[old, other] * 2 + [old, wider]), drawing_diff.DIFFERENT)

    def test_an_entry_has_a_reason(self):
        old = self.run_of('old')
        self.write('case-004\n')
        status, said = self.compare(old, old, '--changed', self.changed)
        self.assertEqual(status, drawing_diff.BROKEN)
        self.assertIn('case-004 has no reason', said)


class Files(unittest.TestCase):
    def setUp(self):
        with open(drawing_diff.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()

    def cases(self):
        """The names of the script's cases: those that it makes of a sample and a
        font, and those that it has as they are."""
        fonts = re.findall(r'"(\w+):[^"]*" (?:& return|into tFonts)', self.script)
        self.assertEqual(len(fonts), 5)
        samples = re.search(r'function sampleNames\s+return "([^"]+)"', self.script).group(1).split(',')
        return (['text-%s-%s-12' % (sample, font) for sample in samples for font in fonts] +
                re.findall(r'(?:textCase|fieldCase|openPDF|snapshotCase|put) "(\w+(?:-\w+)+)"', self.script))

    def shapes(self):
        """The names of its cases without text: shapes, gradients, lines, effects and inks."""
        found = re.findall(r'(?:gradient|stroke|blend)Case "([\w-]+)"', self.script)
        styles = re.search(r'repeat for each item tStyle in "([\w,]+)"\n\s+shapeCase', self.script).group(1).split(',')
        found += ['shape-%s-%s' % (style, how) for style in styles for how in ('aa', 'plain')]
        inks = re.search(r'repeat for each item tInk in ((?:"[^"]*"|&|\\|\s)+)\n', self.script).group(1)
        inks = ''.join(re.findall('"([^"]*)"', inks)).split(',')
        self.assertLess({'gradient-xy', 'stroke-arrows', 'effect-innerGlow', 'shape-polygon-aa'}, set(found))
        self.assertLess({'srcCopy', 'blendSrc'}, set(inks))
        return found + ['ink-' + ink for ink in inks]

    def test_the_fonts_are_in_the_repository(self):
        for name in drawing_diff.FONTS:
            self.assertTrue(os.path.isfile(os.path.join(REPO, *name.split('/'))), name)
        self.assertEqual(len(drawing_diff.font_list().split('\n')), len(drawing_diff.FONTS))

    def test_the_pictures_are_in_the_repository(self):
        # and are of each kind the engine reads: a JPEG goes into a PDF as
        # it is, the others as their pixels
        begins = {'jpg': b'\xff\xd8\xff', 'png': b'\x89PNG', 'gif': b'GIF8'}
        for name in drawing_diff.PICTURES:
            with open(os.path.join(REPO, *name.split('/')), 'rb') as f:
                self.assertTrue(f.read(8).startswith(begins[name[-3:]]), name)
        self.assertEqual({x[-3:] for x in drawing_diff.PICTURES}, set(begins))

    def test_a_file_that_is_missing_is_named(self):
        with self.assertRaisesRegex(RuntimeError, 'missing: .*no-such-font.ttf'):
            drawing_diff.file_list(drawing_diff.FONTS + ('engine/no-such-font.ttf',))

    def test_the_script_uses_the_names_the_python_gives(self):
        for name in ('$OXT_DRAWING_OUT', '$OXT_DRAWING_FONTS', '$OXT_DRAWING_PICTURES', '/metrics.txt', '/log.txt',
                     '".pdf"', 'logLine "DONE" && sCases && sPrinted',
                     'set the revLibraryMapping["revpdfprinter"] to $OXT_DRAWING_PDF_LIBRARY'):
            self.assertIn(name, self.script)

    def test_the_script_prints_every_case_and_what_only_a_pdf_has(self):
        def handler(name):
            return re.search(r'^command %s\b.*?^end %s$' % (name, name), self.script, re.M | re.S).group(0)
        self.assertIn('print this card', handler('snapshotCase'))
        for printed in ('print link to url', 'print link to anchor', 'print anchor', 'print bookmark', 'print break',
                        'linkText', 'Title', 'into 72, 72, 282, 222', 'printPaperSize', 'printPaperOrientation',
                        'printScale', 'pageHeights'):
            self.assertIn(printed, handler('pdfCases'))
        # nothing there is the theme's: --other-theme compares each whole
        self.assertNotIn('themed', handler('pdfCases'))
        self.assertEqual(handler('pdfCases').count('create field'),
                         handler('pdfCases').count('set the showBorder of field "f" to false'))
        self.assertEqual(handler('pdfCases').count('openPDF '), handler('pdfCases').count('closePDF '))
        # With no PDF open, a card would go to the machine's own printer
        self.assertIn('throw "no PDF of"', handler('openPDF'))
        self.assertIn('metric pCase, "printed"', handler('closePDF'))

    def test_the_script_is_ascii(self):
        # Its samples are lists of codepoints, so that no editor or
        # checkout can change them
        self.script.encode('ascii')

    def test_the_script_makes_more_cases_than_a_whole_run_needs(self):
        # Counted roughly, from its calls: every sample in five fonts, and
        # the inks. If the cases are cut down, MIN_CASES must follow
        samples = re.search(r'function sampleNames\s+return "([^"]+)"', self.script).group(1).split(',')
        inks = re.search(r'repeat for each item tInk in "([^"]+)"', self.script).group(1).split(',')
        self.assertGreaterEqual(len(samples) * 5 + len(inks), 100)
        self.assertGreater(len(samples) * 5 + len(inks) + 60, drawing_diff.MIN_CASES)

    def test_the_script_covers_what_the_plan_names(self):
        for sample in ('latin', 'accents', 'greek', 'cyrillic', 'arabic', 'hebrew', 'devanagari', 'thai', 'cjk',
                       'emoji', 'nofont'):
            self.assertIn('case "%s"' % sample, self.script)
        for measured in ('formattedWidth', 'formattedHeight', 'formattedText', 'formattedRect of word',
                         'pageHeights'):
            self.assertIn(measured, self.script)
        for drawn in ('fillGradient', 'dashes', 'set the ink of', 'blendLevel', 'dropShadow', 'resizeQuality'):
            self.assertIn(drawn, self.script)

    def test_the_script_gives_the_themes_areas_where_a_theme_draws(self):
        # For the text, the styled text and the controls, and for nothing
        # else: a shape, an ink, a gradient, a stroke, an effect and a
        # picture are the engine's own drawing in every pixel
        def handler(name):
            return re.search(r'^command %s\b.*?^end %s$' % (name, name), self.script, re.M | re.S).group(0)
        for name in ('textCase', 'styledCases', 'controlCases'):
            self.assertIn('themedAreas ', handler(name))
        for name in ('groundCard', 'shapeCase', 'inkCase', 'gradientCase', 'strokeCase', 'blendCase', 'imageCase',
                     'fieldCase', 'fieldCases'):
            self.assertNotIn('themed', handler(name))
        # What the area of the box style's lines hides is seen in a case
        # whose lines are not of the theme's colour
        self.assertRegex(self.script, r'textCase "text-latin-arimo-box-coloured", .* "box", "left", empty, "\d+,\d+,\d+"')

    def test_the_fields_of_lines_that_differ_have_nothing_of_the_themes(self):
        # neither a border, nor a colour that a theme gives
        handler = re.search(r'^command plainField\b.*?^end plainField$', self.script, re.M | re.S).group(0)
        for what in ('showBorder', 'showFocusBorder'):
            self.assertIn('set the %s of field "f" to false' % what, handler)
        for what in ('backgroundColor', 'foregroundColor', 'borderColor', 'hiliteColor', 'topColor', 'bottomColor'):
            self.assertIn('set the %s of field "f" to "' % what, handler)
        cases = re.search(r'^command fieldCases\b.*?^end fieldCases$', self.script, re.M | re.S).group(0)
        self.assertNotRegex(cases, r'create field|[hv]Scrollbar|showBorder|focusBorder')
        self.assertEqual(cases.count('plainField '), cases.count('fieldCase "'))
        self.assertGreaterEqual(cases.count('fieldCase "'), 10)

    def test_a_buttons_label_is_whole_on_the_card(self):
        # A PDF has the pieces of a label that are on the card, and a release
        # up to 0.2.10 cuts one with letters of two fonts at another place
        # each time on Windows. So the button is as wide as its label before
        # it gets its place, and has the words that fit
        handler = re.search(r'^command textCase\b.*?^end textCase$', self.script, re.M | re.S).group(0)
        self.assertRegex(handler, r'repeat with tCount = 4 down to 1\n'
                                  r'\s+set the label of button "b" to word 1 to tCount of line 1 of tText\n'
                                  r'\s+if the formattedWidth of button "b" <= kCardWidth - 20 then\n\s+exit repeat\n')
        places = [handler.index(x) for x in ('set the label of button "b"', 'set the width of button "b"',
                                             'set the height of button "b"', 'set the topLeft of button "b" to 10, 230',
                                             'put the rect of button "b" into tThemed')]
        self.assertEqual(places, sorted(places))
        self.assertEqual(handler.count('of button "b" to 10'), 1)

    def test_a_fields_lines_end_inside_it_when_they_are_printed(self):
        # On Windows a line is up to a tenth wider in a PDF than on the
        # screen, and a release up to 0.2.10 leaves out what stands outside
        # of the field in some of its runs only. The field is printed with
        # room for that. What is measured of it, and its picture, are of
        # the field as it was
        handler = re.search(r'^command textCase\b.*?^end textCase$', self.script, re.M | re.S).group(0)
        self.assertRegex(handler, r'if sPrinting then\n\s+set the rightMargin of field "f" to 60\n\s+end if\n'
                                  r'\s+snapshotCase pCase\nend textCase$')
        self.assertEqual(handler.count('Margin'), 1)

    def test_the_linux_build_runs_it_against_the_newest_release(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Drawing diff with the newest release'):]
        step = step[:step.index('\n      - name: ', 10)]
        # the release's engine first, this build's second: a difference is
        # then "was ... and is ..."
        self.assertRegex(step, r'drawing_diff\.py check --old "\$old" \\\n\s+--new "\$OXT_ROOT/Runtime/Linux/x86-64/Standalone"')
        # a difference fails the job: nothing lets the step pass with one
        self.assertNotIn('continue-on-error', step)
        self.assertNotIn('|| true', step)
        # and no release to compare with is a failure, not a pass
        self.assertIn('no release of $DRAWING_BASE_REPO with Linux binaries', step)
        self.assertIn("matrix.arch == 'x86_64'", step)
        # its pictures go where the job's logs are uploaded from
        self.assertIn('--out "$RUNNER_TEMP/logs/drawing-diff"', step)
        # (with what was changed on purpose there, each with its reason; the
        # step of linux-gtk3.yml is held to this one by
        # test_linux_gtk3_workflow.py)
        self.assertIn('--changed tools/ci/drawing-changed-linux.txt', step)
        self.assertIsInstance(drawing_diff.read_changed(
            os.path.join(REPO, 'tools', 'ci', 'drawing-changed-linux.txt')), list)

    # What a script measures differently, on every system, of what it draws alike
    MEASURED_OTHERWISE = (
        # the labels of a list in the text of a field
        'measured/field-lists/formattedText$',
        # where text from right to left is
        r'measured/(text-(arabic|hebrew|mixed|nofont)-.*|field-bidi)/\w*Rects$',
        # a line that is aligned right, whose text goes on behind a tab in the next one
        r'measured/field-tabs/(formattedWidth|\w*Rects)$',
    )
    # and what the screen of every system shows otherwise: that line
    SHOWN_OTHERWISE = 'field-tabs$'

    def measurements(self):
        names = set(re.findall(r'\bmetric \w+, "(\w+)"', self.script))
        self.assertLess({'formattedWidth', 'themedAreas', 'effectiveTextFont'}, names)
        return [drawing_diff.MEASURED + case + '/' + name for case in self.cases() for name in sorted(names)]

    def measured_otherwise(self, name):
        return bool(re.match('|'.join(self.MEASURED_OTHERWISE), name))

    def test_the_same_measurements_and_pictures_were_changed_on_every_system(self):
        for system in ('windows', 'macos', 'linux', 'android', 'web'):
            changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-%s.txt' % system))
            for name in self.measurements():
                if self.measured_otherwise(name):
                    self.assertTrue(drawing_diff.why_changed(name, changed), (system, name))
            for case in self.cases():
                if re.match(self.SHOWN_OTHERWISE, case):
                    self.assertTrue(drawing_diff.why_changed(drawing_diff.ON_SCREEN + case, changed), (system, case))

    # What is printed otherwise, as the screen shows it, of what has no text or has it between two points
    PRINTED_OTHERWISE = '(effect|gradient|ink|stroke)-|text-.*-box|field-(fixed|pictures|runs|table|tabs)$'
    # and what a PDF alone shows otherwise: such a text too, an image that is partly clear, and a
    # shape that has a line around it
    WITH_A_LINE_AROUND = '|shape-(oval|rectangle|roundrect)-'
    IN_A_PDF_OTHERWISE = PRINTED_OTHERWISE + '|pdf-(links|pages|paper|pictures|places)$|styled-html$' + WITH_A_LINE_AROUND
    # and on Windows, the theme's check marks, arrows and knobs
    THEMED_OTHERWISE = '|controls-buttons$'
    # and on its paper, a closed line, what is filled, and a see-through object, which is a
    # picture there
    ON_WINDOWS_PAPER_OTHERWISE = PRINTED_OTHERWISE + THEMED_OTHERWISE + '|shape-(oval|polygon|rectangle|regular|roundrect)-|blend-(0|30|75)$'

    def test_the_entries_of_the_changed_file_stand_for_cases(self):
        cases = self.cases() + self.shapes()
        changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-windows.txt'))
        every = cases + [before + case for before in (drawing_diff.LINES, drawing_diff.ON_SCREEN) + drawing_diff.ON_PAPER
                         for case in cases]
        every += [drawing_diff.BEHIND_TEXT + 'printed/' + case for case in cases]
        every += [drawing_diff.DRAWN + paper + case for paper in drawing_diff.ON_PAPER for case in cases]
        every += self.measurements()
        for entry in changed:
            self.assertTrue([x for x in every if drawing_diff.why_changed(x, [entry])], entry)
        for case in cases:
            otherwise = re.match(self.ON_WINDOWS_PAPER_OTHERWISE, case)
            # not one PDF or picture of a plain text
            if not re.search('arabic|hebrew|mixed|nofont|thai|emoji|bidi', case):
                self.assertEqual(bool(drawing_diff.why_changed(case, changed)),
                                 bool(re.match(self.IN_A_PDF_OTHERWISE + self.THEMED_OTHERWISE, case)), case)
                self.assertEqual(bool(drawing_diff.why_changed('screen/' + case, changed)),
                                 bool(re.match(self.SHOWN_OTHERWISE, case)), case)
            # and with the formatForPrinting no other page without Hebrew, Arabic, a list or a
            # letter that no font has, which has a font of its own
            if not re.search('arabic|hebrew|mixed|nofont|styled|bidi|lists', case):
                self.assertEqual(bool(drawing_diff.why_changed('printed-ideal/' + case, changed)), bool(otherwise), case)

    def test_the_same_pages_were_changed_on_every_system_that_prints(self):
        for system in ('windows', 'macos', 'linux'):
            changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-%s.txt' % system))
            for case in [x for x in self.shapes() if re.match('(effect|gradient|ink)-', x)] + [
                    'stroke-arrows', 'text-latin-arimo-box', 'field-table', 'field-tabs', 'pdf-pictures',
                    'field-bidi', 'field-runs', 'controls-buttons'] + [
                        x for x in self.shapes() if re.match(self.WITH_A_LINE_AROUND[1:], x)]:
                self.assertTrue(drawing_diff.why_changed(case, changed), (system, case))
            # Of a plain text only the line around its field lies elsewhere, and of a shape that
            # is seen through the line around it: all else of these is compared as ever
            plain = [x for x in self.cases() if re.match('text-(latin|greek|cyrillic|long|tabs|cjk)-(arimo|tinos|cousine|droid)-', x)
                     and not re.search('-box', x)] + [x for x in self.shapes() if x.startswith('blend-')]
            self.assertGreater(len(plain), 30)
            for case in plain:
                self.assertIsNone(drawing_diff.why_changed(case, changed), (system, case))
                self.assertTrue(drawing_diff.why_changed(drawing_diff.LINES + case, changed), (system, case))

    def test_in_a_browser_only_labels_in_two_directions_lists_and_missing_letters_were_changed(self):
        cases = self.cases()
        changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-web.txt'))
        every = [drawing_diff.ON_SCREEN + case for case in cases] + self.measurements()
        for entry in changed:
            self.assertTrue([x for x in every if drawing_diff.why_changed(x, [entry])], entry)
        # The letters that a browser app's fonts lack have a sign each, and what holds one is
        # wider: a text with them, which can wrap then, and a label with a tab
        lacks = 'text-(arabic|hebrew|devanagari|thai|emoji|mixed|nofont)-|text-cjk-(arimo|cousine|tinos)-'
        wider = (r'measured/((' + lacks + r').*/(\w*Width|\w*Rects|themedAreas|lines|formattedText|formattedHeight)'
                 r'|field-bidi/(formattedWidth|\w*Rects|formattedText|formattedHeight|pageHeights)'
                 r'|text-tabs-.*/(buttonFormattedWidth|themedAreas))$')
        for name in self.measurements():
            self.assertEqual(bool(drawing_diff.why_changed(name, changed)),
                             self.measured_otherwise(name) or bool(re.match(wider, name)), name)
        for case in cases:
            self.assertEqual(bool(drawing_diff.why_changed(drawing_diff.ON_SCREEN + case, changed)),
                             bool(re.match(lacks + '|text-tabs-|(styled-html|field-lists|field-bidi)$|'
                                           + self.SHOWN_OTHERWISE, case)), case)
            # (no PDF is made there)
            self.assertIsNone(drawing_diff.why_changed(case, changed), case)

    def test_on_android_only_emoji_joined_letters_and_the_edge_of_a_box_were_changed(self):
        every = [drawing_diff.ON_SCREEN + case for case in self.cases()] + self.measurements()
        changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-android.txt'))
        for entry in changed:
            self.assertTrue([x for x in every if drawing_diff.why_changed(x, [entry])], entry)
        # Joined letters are as wide as they are drawn: a text of them wraps elsewhere then,
        # which two of them in another text are too few for
        joined = (r'screen/(text-(arabic|mixed)-|field-bidi$)|measured/(text-(arabic|mixed)-.*/\w*Width'
                  r'|text-arabic-.*/(themedAreas|lines|formattedText|formattedHeight))$')
        for name in every:
            if self.measured_otherwise(name) or re.match(drawing_diff.ON_SCREEN + self.SHOWN_OTHERWISE, name):
                continue
            if re.match(joined, name):
                self.assertTrue(drawing_diff.why_changed(name, changed), name)
                continue
            # (and of those not the font that a script finds there, nor how high its lines are)
            if not re.match('(screen|measured)/text-emoji-', name) or re.search('Font$|Height$|Heights$', name):
                if name not in ('measured/text-emoji-cousine-12/formattedHeight', drawing_diff.ON_SCREEN + 'field-runs'):
                    self.assertIsNone(drawing_diff.why_changed(name, changed), name)

    def test_on_the_mac_only_the_thumbs_of_scrollbars_and_joined_letters_were_changed_on_the_screen(self):
        # (the thumb is a picture on paper too)
        cases = self.cases() + self.shapes()
        changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-macos.txt'))
        every = cases + [before + case for before in (drawing_diff.LINES, drawing_diff.ON_SCREEN) for case in cases]
        every += self.measurements()
        for entry in changed:
            self.assertTrue([x for x in every if drawing_diff.why_changed(x, [entry])], entry)
        for case in cases:
            self.assertEqual(bool(drawing_diff.why_changed(drawing_diff.ON_SCREEN + case, changed)),
                             bool(re.match('text-(arabic|mixed)-|(controls-buttons|field-bidi)$|'
                                           + self.SHOWN_OTHERWISE, case)), case)
        self.assertTrue(drawing_diff.why_changed('controls-buttons', changed))
        # Joined letters are as wide as they are drawn, and a text of them wraps elsewhere then
        joined = (r'measured/(text-(arabic|mixed)-.*/(\w*Width|themedAreas|formattedText)'
                  r'|text-arabic-.*/(lines|formattedHeight))$')
        for name in self.measurements():
            self.assertEqual(bool(drawing_diff.why_changed(name, changed)),
                             self.measured_otherwise(name) or bool(re.match(joined, name)), name)

    def test_the_mac_builds_run_it_against_the_newest_release(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-macos.yml'), encoding='utf-8') as f:
            jobs = yaml.safe_load(f)['jobs']
        # in the job whose result "Build mac-<arch>" gives, for both processors
        job = jobs['engine-tests']
        self.assertIn('engine-tests', jobs['build-done']['needs'])
        self.assertEqual({x['arch'] for x in job['strategy']['matrix']['include']}, {'arm64', 'x86_64'})
        (step,) = [x for x in job['steps'] if x.get('name') == 'Drawing diff with the newest release']
        self.assertEqual(step['if'], '${{ !cancelled() }}')
        self.assertNotIn('continue-on-error', step)
        self.assertNotIn('|| true', step['run'])
        self.assertEqual(step['env']['DRAWING_BASE_REPO'], 'SethMorrowSoftware/OpenXTalk-Beyond')
        self.assertIn('no release of $DRAWING_BASE_REPO with Mac binaries', step['run'])
        self.assertIn('--old "$base/$engine" --new "_build/mac/$engine" --out drawing-diff', step['run'])
        # (with what was changed on purpose there, each with its reason)
        self.assertIn('--changed tools/ci/drawing-changed-macos.txt', step['run'])
        self.assertIsInstance(drawing_diff.read_changed(
            os.path.join(REPO, 'tools', 'ci', 'drawing-changed-macos.txt')), list)
        (upload,) = [x for x in job['steps'] if 'upload-artifact' in x.get('uses', '')]
        self.assertEqual(upload['if'], 'failure()')
        self.assertIn('drawing-diff/', upload['with']['path'].split())


if __name__ == '__main__':
    unittest.main()
