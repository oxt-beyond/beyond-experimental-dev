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
the script, the font list and the Python agree.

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

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import drawing_diff  # noqa: E402
from printed_pdf import box, printed_pdf, text  # noqa: E402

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
               b'<< /Type /Font\n   /BaseFont /AAAAAA+Arimo\n   /FirstChar 102\n   /LastChar 120\n'
               b'   /FontDescriptor 7 0 R\n   /Widths [ 278 0 0 0 0 0 0 0 0 556 0 0 0 0 0 0 0 0 500 ]\n>>',
               b'<< /Type /Page\n   /Parent 1 0 R\n   /Contents 2 0 R\n   /Annots [ 6 0 R ]\n'
               b'   /Resources << /Font << /f-0-0 4 0 R >> >>\n>>',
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


class OtherPieces(Folders):
    """A line of text that one engine writes in one piece and the other in two,
    each letter where it was: OXT-Beyond up to 0.2.10 cuts one by chance on
    Windows."""

    # PAGE's line, cut in front of its second letter: 89 and 12 * (278 - 28) / 1000
    TWO = PAGE.replace(b'[(f)28(o)-28(x)]TJ\nET\nQ\n',
                       b'(f)Tj\nET\nQ q\n92 709 289 -188 re W n\n0 0 0 rg\nBT\n12 0 0 12 92 697 Tm\n'
                       b'/f-0-0 1 Tf\n[(o)-28(x)]TJ\nET\nQ\n')
    # What only one of the two says, of letters that the field's edge hides
    HIDDEN = b'/Span << /ActualText <feff0062> >> BDC\nEMC\nET\n'

    def kind(self, old, new):
        found = drawing_diff.compare_runs(drawing_diff.read_run(self.make('old', pdfs={'case-004': pdf(old)})),
                                          drawing_diff.read_run(self.make('new', pdfs={'case-004': pdf(new)})))
        for name in ('old', 'new'):
            shutil.rmtree(os.path.join(self.work, name))
        self.assertEqual([x[1] for x in found], ['case-004'])
        self.assertEqual(drawing_diff.failing(found), [x for x in found if x[0] == 'pdf'])
        return found[0][0]

    def test_a_line_in_two_pieces_is_no_difference(self):
        self.assertEqual(self.kind(PAGE, self.TWO), 'pieces')
        self.assertEqual(self.kind(self.TWO, PAGE), 'pieces')
        self.assertEqual(self.kind(PAGE.replace(b'ET\n', self.HIDDEN), self.TWO), 'pieces')

    def test_it_is_named(self):
        old, new = [self.make(name, pdfs={'case-004': pdf(page)}) for name, page in (('old', PAGE), ('new', self.TWO))]
        self.assertEqual(drawing_diff.main(['compare', old, new]), drawing_diff.SAME)
        text = drawing_diff.describe(drawing_diff.compare_runs(*[drawing_diff.read_run(x) for x in (old, new)]))
        self.assertEqual(text[1], '1 printed PDF(s) have a line of text in other pieces, with each letter where it was: '
                                  'case-004.')

    def test_what_else_differs_is_a_difference(self):
        for was, now in ((b'(x)', b'(y)'), (b'(x)]', b'(xx)]'),              # a letter, and one more
                         (b' 92 697 ', b' 93 697 '), (b' 92 697 ', b' 92 698 '),   # its place
                         (b'12 0 0 12 92', b'13 0 0 13 92'),                       # its size
                         (b'n\n0 0 0 rg', b'n\n1 0 0 rg'),                         # its colour
                         (b'/f-0-0 1 Tf\n[', b'/f-0-1 1 Tf\n['),                   # its font
                         (b'0.57 RG', b'0.58 RG'), (b' 1 w', b' 2 w'),             # a line
                         (b'1 1 1 rg 83', b'1 1 0 rg 83'), (b'83 709', b'84 709'),   # a shape
                         (b'n\n0 0 0 rg', b'n\n0 0 0 rg 1 0 0 1 0 0 cm 5 5 m 9 9 l S'),
                         (b'ET\nQ q', b'ET\nQ q /x7 Do'), (b'ET\nQ q', b'/a << >> BDC (f)Tj EMC ET\nQ q'),
                         (b'ET\nQ q', b'2 Tr ET\nQ q')):                         # what is not known here
            self.assertIn(was, self.TWO)
            self.assertEqual(self.kind(PAGE, self.TWO.replace(was, now)), 'pdf', now)

    def test_a_difference_elsewhere_in_the_file_too(self):
        for more in ({'link': 'x'}, {'font': b'an outlime'}, {'extra': [b'<< /Type /Annot >>']}):
            self.assertFalse(drawing_diff.in_other_pieces(pdf(), pdf(self.TWO, **more)))
        self.assertTrue(drawing_diff.in_other_pieces(pdf(), pdf(self.TWO)))

    def test_how_far_a_letter_may_be(self):
        # The widths in the file are cut off to a thousandth of the size each:
        # behind forty letters one can be 40 of them away, and three more
        def line(at, cut=None):
            text = b'(' + b'o' * 40 + b')Tj\n'
            return pdf(b'BT\n10 0 0 10 0 0 Tm\n/f-0-0 1 Tf\n' + text + (b'10 0 0 10 %s 0 Tm\n' % at if at else b'') +
                       b'(x)Tj\nET\n')
        for at, same in ((b'222.4', True), (b'222.8', True), (b'222.9', False), (b'221.9', False)):
            self.assertIs(drawing_diff.in_other_pieces(line(None), line(at)), same, at)

    def test_the_strings_of_a_drawing(self):
        for word, says in ((b'(fox)', b'fox'), (b'(\\(\\)\\\\)', b'()\\'), (b'(\\351x\\0171)', b'\xe9x\x0f1'), (b'()', b''),
                           (b'(a\\\nb\\\r\nc)', b'abc'), (b'<0001 0a\n0F>', b'\0\1\n\x0f'), (b'<>', b'')):
            self.assertEqual(drawing_diff.string_bytes(word), says, word)

    def test_letters_of_two_bytes(self):
        # A font with more than 255 letters has them so, and its widths in
        # another object
        letters = [b'<< /Type /Font\n   /Subtype /Type0\n   /DescendantFonts [ 11 0 R]\n>>',
                   b'<< /Type /Font\n   /Subtype /CIDFontType0\n   /W [0 [ 750 333 500 ]]\n>>',
                   b'<< /Font << /f-0-1 10 0 R >> >>']
        one, two, other = [pdf(b'BT 10 0 0 10 5 5 Tm /f-0-1 1 Tf ' + x + b' ET', extra=letters) for x in (
            b'<000100020001>Tj', b'[<0001>]TJ 10 0 0 10 8.33 5 Tm <00020001>Tj', b'[<0001>]TJ 10 0 0 10 8.33 5 Tm <00010002>Tj')]
        self.assertTrue(drawing_diff.in_other_pieces(one, two))
        self.assertFalse(drawing_diff.in_other_pieces(one, other))


class ChangedOnPurpose(Folders):
    """--changed: the cases whose printed PDF was changed, with the reason. And
    a case that the old engine could not print at all."""

    def setUp(self):
        super().setUp()
        self.changed = os.path.join(self.work, 'changed.txt')
        self.write('# A comment\n\ncase-00[45]   its letters were one behind the other   # and one here\n'
                   'case-09*      a second reason\n')

    def write(self, text):
        with open(self.changed, 'w', encoding='utf-8') as f:
            f.write(text)

    def run_of(self, name, page=PAGE, says='yes', case='case-004', **others):
        """A run whose case is printed with this drawing, or not at all."""
        others.setdefault('metrics', {})[(case, 'printed')] = says
        return self.make(name, pdfs={case: page if page[:4] == b'%PDF' else pdf(page)} if says == 'yes' else {}, **others)

    def compare(self, old, new, *more):
        """compare's status, and what it says."""
        with mock.patch.object(drawing_diff, 'log') as said:
            status = drawing_diff.main(['compare', old, new] + list(more))
        return status, '\n'.join(str(x.args[0]) for x in said.call_args_list)

    def check(self, *runs, changed=True):
        """The status of a check whose engines make these runs."""
        with mock.patch.object(drawing_diff.sys, 'platform', 'linux'), mock.patch.object(drawing_diff, 'log'), \
                mock.patch.object(drawing_diff, 'run_and_read', side_effect=[drawing_diff.read_run(x) for x in runs]):
            return drawing_diff.main(['check', '--old', 'a', '--new', 'b', '--out', os.path.join(self.work, 'out')] +
                                     (['--changed', self.changed] if changed else []))

    OTHER = PAGE.replace(b'(x)', b'(o)')

    def test_its_pdf_may_differ(self):
        old, new = self.run_of('old'), self.run_of('new', self.OTHER)
        self.assertEqual(self.compare(old, new)[0], drawing_diff.DIFFERENT)
        status, said = self.compare(old, new, '--changed', self.changed)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertIn('1 printed PDF(s) differ, which were changed on purpose:\n'
                      '  case-004: its letters were one behind the other\n', said)
        # what the file still has and nothing needs is named, so that it can go
        self.assertIn('Nothing needed these entries of the --changed file any more: case-09*.', said)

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
        # what the old engine draws is the same each time
        self.assertEqual(self.check(old, new, new), drawing_diff.BROKEN)
        self.assertEqual(self.check(old, old, new), drawing_diff.SAME)

    def test_a_case_that_could_not_be_printed_before(self):
        old, new = self.run_of('old', says='printing failed'), self.run_of('new')
        status, said = self.compare(old, new)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(said, 'Every other measurement and every pixel that the engine draws of %s and %s agree.\n'
                               '1 case(s) that %s could not print are printed now: case-004.' % (old, new, old))
        # it can be one of the file's, which is then needed
        self.assertNotIn('case-00[45]', self.compare(old, new, '--changed', self.changed)[1])

    def test_the_old_engine_makes_it_another_way_each_time(self):
        # Up to 0.2.10 on Windows, whether an Arabic text can be printed is
        # one of the things that come out by chance. Another case, or anything
        # else of this one, still cannot show what a change did
        old, other, failed = self.run_of('old'), self.run_of('other', self.OTHER), self.run_of('failed', says='x')
        for again in (other, failed):
            self.assertEqual(self.check(old, again, other), drawing_diff.SAME)
            self.assertEqual(self.check(old, again, other, changed=False), drawing_diff.BROKEN)
        self.assertEqual(self.check(failed, old, other), drawing_diff.SAME)
        self.assertEqual(self.check(failed, old, other, changed=False), drawing_diff.BROKEN)
        wider = self.run_of('wider', metrics={('case-004', 'formattedWidth'): '1'})
        self.assertEqual(self.check(old, wider, other), drawing_diff.BROKEN)

    def test_the_old_engine_cuts_a_line_by_chance(self):
        old, cut, other = self.run_of('old'), self.run_of('cut', OtherPieces.TWO), self.run_of('other', self.OTHER)
        self.assertEqual(self.check(old, cut, old, changed=False), drawing_diff.SAME)
        self.assertEqual(self.check(old, cut, cut, changed=False), drawing_diff.SAME)
        self.assertEqual(self.check(old, cut, other, changed=False), drawing_diff.DIFFERENT)

    def test_an_entry_has_a_reason(self):
        old = self.run_of('old')
        self.write('case-004\n')
        status, said = self.compare(old, old, '--changed', self.changed)
        self.assertEqual(status, drawing_diff.BROKEN)
        self.assertIn('case-004 has no reason', said)


class Printer(Folders):
    """--printer: the cards on the paper of a printer of Windows, a page each."""

    SMALL = [(612, 792, box(10, 20, 30, 40) + text(72, 90, 12, 'one')), (612, 792, text(72, 90, 12, 'two'))]

    def setUp(self):
        super().setUp()
        self.runs = 0

    def run_of(self, page=None, case=4, cases=CASES, log=None, ideal=None, **more):
        """A folder as an engine and the printer leave it: a card on each page, with
        another page for one of them."""
        self.runs += 1
        folder = os.path.join(self.work, 'printed%d' % self.runs)
        os.makedirs(folder)
        lines = []
        for job, other in zip(drawing_diff.PRINTED, (page, ideal)):
            pages = [(612, 792, text(72, 90, 12, 'case %d' % i)) for i in range(cases)]
            if other is not None:
                pages[case] = (612, 792, other)
            with open(os.path.join(folder, job + '.pdf'), 'wb') as f:
                f.write(printed_pdf(pages, **more))
            lines += ['PAGE %s %d case-%03d' % (job, i + 1, i) for i in range(cases)]
        with open(os.path.join(folder, 'log.txt'), 'w') as f:
            f.write('\n'.join(lines + ['DONE %d 0' % cases] if log is None else log) + '\n')
        return folder

    def compare(self, old, new, *changed):
        return drawing_diff.compare_printed(drawing_diff.read_printed(old), drawing_diff.read_printed(new), changed)

    def test_the_pages_are_in_their_order(self):
        pages = drawing_diff.printed_pages(printed_pdf(self.SMALL))
        self.assertEqual([b'<%s>' % x.encode('utf-16-be').hex().upper().encode() in page[1]
                          for page, x in zip(pages, ('one', 'two'))], [True, True])

    def test_two_runs_alike_are_the_same(self):
        self.assertEqual(self.compare(self.run_of(), self.run_of(made='20270101000000Z', title='Another')), [])

    def test_what_a_page_calls_its_fonts_is_no_difference(self):
        # Their numbers follow the order in which the cards before used them
        def drawn(first, second):
            return [(612, 792, text(9, 9, 9, 'a', first) + text(9, 30, 9, 'b', second))]
        one = drawing_diff.printed_pages(printed_pdf(drawn('F1', 'F2'), fonts=[{'F1': 700, 'F2': 900}]))
        self.assertEqual(one, drawing_diff.printed_pages(printed_pdf(drawn('F2', 'F1'), fonts=[{'F1': 900, 'F2': 700}])))
        self.assertNotEqual(one, drawing_diff.printed_pages(printed_pdf(drawn('F2', 'F1'), fonts=[{'F1': 700, 'F2': 900}])))

    def test_a_letter_a_shape_and_the_paper_are_differences(self):
        plain = text(72, 90, 12, 'case 4')
        for page in (text(72, 90, 12.1, 'case 4'), text(72.1, 90, 12, 'case 4'), text(72, 90, 12, 'case 5'),
                     text(72, 90, 12, 'case 4', colour='1 0 0'), plain + box(1, 2, 3, 4)):
            found = self.compare(self.run_of(), self.run_of(page))
            self.assertEqual([x[:2] for x in found], [('page', 'printed/case-004')])
            self.assertRegex(found[0][2], '^`.*` was, `.*` is$')
        found = self.compare(self.run_of(), self.run_of(ideal=text(72, 90, 11, 'case 4')))
        self.assertEqual([x[:2] for x in found], [('page', 'printed-ideal/case-004')])
        paper = [dict(old) for old in [drawing_diff.read_printed(self.run_of())] * 2]
        paper[1]['printed/case-001'] = paper[1]['printed/case-001'][0].replace(b'612', b'595'), paper[1]['printed/case-001'][1]
        self.assertEqual([x[:2] for x in drawing_diff.compare_printed(*paper)], [('page', 'printed/case-001')])

    def test_text_may_differ_where_it_was_changed_and_nothing_else(self):
        old = self.run_of(box(1, 2, 3, 4) + text(72, 90, 11, 'case 4'))
        larger = self.run_of(box(1, 2, 3, 4) + text(72, 90, 12, 'case 4'))
        entry = ('printed/case-00[45]', 'its size')
        self.assertEqual(self.compare(old, larger, entry), [('changed page', 'printed/case-004', 'its size')])
        self.assertEqual(self.compare(old, larger, ('case-004', 'its PDF'))[0][0], 'page')
        for page in (text(72, 90, 12, 'case 4'), box(1, 2, 3, 5) + text(72, 90, 12, 'case 4'),
                     box(1, 2, 3, 4, '0 0 1') + text(72, 90, 12, 'case 4')):
            self.assertEqual(self.compare(old, self.run_of(page), entry)[0][0], 'page')

    def test_a_page_only_one_engine_printed_is_a_difference(self):
        found = self.compare(self.run_of(cases=CASES + 1), self.run_of())
        self.assertEqual([x[:2] for x in found], [('cases', 'printed/case-%03d' % CASES), ('cases', 'printed-ideal/case-%03d' % CASES)])
        self.assertIn('by the old engine only', found[0][2])

    def refused(self, folder):
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff.read_printed(folder)
        return str(caught.exception)

    def test_a_run_that_is_not_whole_is_refused(self):
        self.assertIn('the script ended with ERROR no printer', self.refused(self.run_of(log=['ERROR no printer'])))
        self.assertIn('the script ended with PAGE printed 1 case-000', self.refused(self.run_of(log=['PAGE printed 1 case-000'])))
        self.assertIn('printed.pdf has %d pages, and the script printed 1' % CASES,
                      self.refused(self.run_of(log=['PAGE printed 1 case-000', 'DONE 1 0'])))
        self.assertIn('printed.pdf has 9 pages', self.refused(self.run_of(cases=9)))
        folder = self.run_of()
        with open(os.path.join(folder, 'printed-ideal.pdf'), 'r+b') as f:
            f.truncate(5000)
        self.assertIn('printed-ideal.pdf could not be read', self.refused(folder))

    def check(self, *folders, platform='win32', changed=None):
        """The status of a check whose engines print these, and what it says."""
        run = {('case-001', 'printed'): 'yes'}, {}, [], {}
        self.asked = []

        def printed(engine, out, timeout, printer):
            self.asked.append((engine, os.path.basename(out), printer))
            return drawing_diff.read_printed(folders[len(self.asked) - 1])
        with mock.patch.object(drawing_diff.sys, 'platform', platform), mock.patch.object(drawing_diff, 'log') as said, \
                mock.patch.object(drawing_diff, 'run_and_read', return_value=run), \
                mock.patch.object(drawing_diff, 'run_and_read_printed', printed):
            status = drawing_diff.main(['check', '--old', 'a', '--new', 'b', '--out', os.path.join(self.work, 'out'),
                                        '--printer', 'One'] + (['--changed', changed] if changed else []))
        return status, '\n'.join(str(x.args[0]) for x in said.call_args_list)

    def test_a_check_prints_with_both(self):
        old, new = self.run_of(), self.run_of(text(72, 90, 11, 'case 4'))
        self.assertEqual(self.check(old, old)[0], drawing_diff.SAME)
        self.assertEqual(self.asked, [('a', 'old-printer', 'One'), ('b', 'new-printer', 'One')])
        status, said = self.check(old, new, old)
        self.assertEqual(status, drawing_diff.DIFFERENT)
        self.assertEqual(self.asked[2], ('a', 'old-printer-again', 'One'))
        self.assertIn('printed/case-004', said)
        self.assertIn('in the folders old-printer and new-printer', said)

    def test_an_engine_that_never_prints_the_same_shows_nothing(self):
        old, new = self.run_of(), self.run_of(text(72, 90, 11, 'case 4'))
        self.assertEqual(self.check(old, new, new)[0], drawing_diff.BROKEN)

    def test_a_page_that_was_changed_on_purpose_passes(self):
        path = os.path.join(self.work, 'changed.txt')
        with open(path, 'w') as f:
            f.write('printed/*   its size\nprinted-ideal/case-001   not needed\n')
        status, said = self.check(self.run_of(), self.run_of(text(72, 90, 11, 'case 4')), changed=path)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(len(self.asked), 2)
        self.assertIn('1 page(s) of the printer differ in their text, which was changed on purpose: its size', said)
        self.assertIn('Nothing needed these entries of the --changed file any more: printed-ideal/case-001.', said)

    def test_it_is_for_windows(self):
        status, said = self.check(platform='linux')
        self.assertEqual((status, self.asked), (drawing_diff.BROKEN, []))
        self.assertIn('--printer is for Windows', said)

    def test_the_file_is_there_when_windows_has_written_its_end(self):
        path, now = os.path.join(self.work, 'a.pdf'), [0]

        def sleep(seconds):
            now[0] += seconds
            if 3 < now[0] < 4:
                with open(path, 'wb') as f:
                    f.write(b'%PDF-1.7 ' * 9)
            elif now[0] > 5:
                with open(path, 'wb') as f:
                    f.write(printed_pdf(self.SMALL))
        with mock.patch.object(drawing_diff, 'time', mock.Mock(time=lambda: now[0], sleep=sleep)):
            drawing_diff.wait_for_file(path)
            self.assertTrue(5 < now[0] < 6, now)
            drawing_diff.wait_for_file(path + '.none', 10)
            self.assertGreater(now[0], 15)

    def test_the_engine_gets_the_name_of_the_printer(self):
        with mock.patch.object(drawing_diff, 'run_engine', return_value=0) as run, \
                mock.patch.object(drawing_diff, 'wait_for_file') as wait:
            folder = self.run_of()
            drawing_diff.run_and_read_printed('engine', folder, 600, 'One')
        run.assert_called_once_with('engine', folder, 600, 'One')
        self.assertEqual([os.path.basename(x.args[0]) for x in wait.call_args_list], ['printed.pdf', 'printed-ideal.pdf'])
        with mock.patch.object(drawing_diff, 'run_engine', return_value=None), \
                self.assertRaisesRegex(drawing_diff.NotARun, 'engine did not print in 600 seconds'):
            drawing_diff.run_and_read_printed('engine', folder, 600, 'One')

    def test_the_script_prints_with_no_other_printer(self):
        with open(drawing_diff.SCRIPT, encoding='ascii') as f:
            script = f.read()
        handler = re.search(r'^command printCases\b.*?^end printCases$', script, re.M | re.S).group(0)
        self.assertIn('set the printerName to $OXT_DRAWING_PRINTER', handler)
        self.assertLess(handler.index('throw'), handler.index('open printing'))
        for job in drawing_diff.PRINTED:
            self.assertIn('printCases "%s"' % job, script)
        self.assertIn('logLine "PAGE" && sJob && sPages && pCase', script)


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
    on the desktop that is there."""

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

    def test_a_checks_report_holds_nothing_of_an_earlier_ones(self):
        out = os.path.join(self.work, 'out')
        for name in ('report', 'unstable', 'mine'):
            self.put(b'', 'out', name, 'case-001.old.png')
        run = {('case-001', 'printed'): 'yes'}, {}, [], {}
        with mock.patch.object(drawing_diff.sys, 'platform', 'linux'), mock.patch.object(drawing_diff, 'log'), \
                mock.patch.object(drawing_diff, 'run_and_read', return_value=run):
            self.assertEqual(drawing_diff.main(['check', '--old', 'a', '--new', 'b', '--out', out]), drawing_diff.SAME)
        self.assertEqual(os.listdir(out), ['mine'])

    def test_no_engine_is_run_on_a_mac(self):
        with mock.patch.object(drawing_diff.sys, 'platform', 'darwin'), \
                mock.patch.object(drawing_diff, 'log') as log:
            self.assertEqual(drawing_diff.main(['run', '--engine', self.engine, '--out', self.work]),
                             drawing_diff.BROKEN)
            self.assertEqual(drawing_diff.main(['check', '--old', self.engine, '--new', self.engine,
                                                '--out', self.work]), drawing_diff.BROKEN)
        self.assertEqual({str(c.args[0]) for c in log.call_args_list},
                         {'The drawing diff runs its engines on Linux and Windows only'})


class Files(unittest.TestCase):
    def setUp(self):
        with open(drawing_diff.SCRIPT, encoding='utf-8') as f:
            self.script = f.read()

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
                     '".pdf"', 'logLine "DONE" && sCases && sPrinted'):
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
                       'emoji'):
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
        for name in ('groundCard', 'shapeCase', 'inkCase', 'gradientCase', 'strokeCase', 'blendCase', 'imageCase'):
            self.assertNotIn('themed', handler(name))
        # What the area of the box style's lines hides is seen in a case
        # whose lines are not of the theme's colour
        self.assertRegex(self.script, r'textCase "text-latin-arimo-box-coloured", .* "box", "left", empty, "\d+,\d+,\d+"')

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

    def test_what_was_changed_on_windows_are_cases_of_the_script(self):
        # The names that the script makes of a sample and a font, and those
        # that it has as they are
        fonts = re.findall(r'"(\w+):[^"]*" (?:& return|into tFonts)', self.script)
        self.assertEqual(len(fonts), 5)
        samples = re.search(r'function sampleNames\s+return "([^"]+)"', self.script).group(1).split(',')
        cases = ['text-%s-%s-12' % (sample, font) for sample in samples for font in fonts]
        cases += re.findall(r'(?:textCase|openPDF|snapshotCase) "([\w-]+)"', self.script)
        changed = drawing_diff.read_changed(os.path.join(CI, 'drawing-changed-windows.txt'))
        pages = ['%s/%s' % (job, case) for job in drawing_diff.PRINTED + ('screen',) for case in cases]
        self.assertTrue(changed)
        for entry in changed:
            self.assertTrue([x for x in cases + pages if drawing_diff.why_changed(x, [entry])], entry)
        # not one PDF or picture of a plain text, and no page with the formatForPrinting
        for case in cases:
            if not re.search('arabic|hebrew|mixed|thai|emoji|accents-droid-12', case):
                self.assertIsNone(drawing_diff.why_changed(case, changed), case)
                self.assertIsNone(drawing_diff.why_changed('screen/' + case, changed), case)
            self.assertIsNone(drawing_diff.why_changed('printed-ideal/' + case, changed), case)

    def test_the_windows_build_runs_it_against_the_newest_release(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-windows.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Drawing diff with the newest release'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertRegex(step, r'drawing_diff\.py check --old \$old\.FullName --new win-x86_64-bin\\standalone-community\.exe')
        self.assertIn('--changed tools/ci/drawing-changed-windows.txt', step)
        self.assertIn('--printer "Microsoft Print to PDF"', step)
        self.assertNotIn('continue-on-error', step)
        self.assertIn('exit $LASTEXITCODE', step)
        self.assertIn('no release of $env:DRAWING_BASE_REPO with Windows binaries', step)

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
        # and nothing was changed there on purpose
        self.assertNotIn('--changed', step)


if __name__ == '__main__':
    unittest.main()
