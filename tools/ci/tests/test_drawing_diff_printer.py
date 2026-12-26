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

"""Tests for the drawing diff on paper (tools/ci/drawing_diff_printer.py): the
pages of a printer of Windows, compared.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import drawing_diff  # noqa: E402
import drawing_diff_printer  # noqa: E402
from printed_pdf import box, printed_pdf, text  # noqa: E402

CASES = drawing_diff.MIN_CASES


class Work(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-printed-cards-test-')
        self.runs = 0

    def tearDown(self):
        shutil.rmtree(self.work, ignore_errors=True)

    def run_of(self, page=None, ideal=None, cases=CASES, log=None, **more):
        """A folder as an engine and the printer leave it: a page for each card in
        each of the two files, with another one for case-004."""
        self.runs += 1
        folder = os.path.join(self.work, 'run%d' % self.runs)
        for job, other in zip(drawing_diff_printer.PRINTED, (page, ideal)):
            pages = [(612, 792, text(72, 90, 12, 'case %d' % i)) for i in range(cases)]
            if other is not None:
                pages[4] = (612, 792, other)
            part = os.path.join(folder, job)
            os.makedirs(part)
            with open(os.path.join(part, job + '.pdf'), 'wb') as f:
                f.write(printed_pdf(pages, **more))
            lines = ['PAGE %d case-%03d' % (i + 1, i) for i in range(cases)]
            lines = ['INFO platform=Win32'] + lines + ['DONE %d 0' % cases]
            with open(os.path.join(part, 'log.txt'), 'w', encoding='utf-8') as f:
                f.write('\n'.join(lines if log is None else log) + '\n')
        return folder

    def write(self, *lines):
        """A --changed file."""
        path = os.path.join(self.work, 'changed.txt')
        with open(path, 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
        return path


class Pages(Work):
    """What is read of a file, and what of it is a difference."""

    TWO = [(612, 792, box(10, 20, 30, 40) + text(72, 90, 12, 'one')), (612, 792, text(72, 90, 12, 'two'))]

    def compare(self, old, new, *changed):
        return drawing_diff_printer.compare(drawing_diff_printer.read_printed(old), drawing_diff_printer.read_printed(new),
                                            changed)

    def test_the_pages_are_in_their_order(self):
        pages = drawing_diff_printer.printed_pages(printed_pdf(self.TWO))
        self.assertEqual([b'<%s>' % x.encode('utf-16-be').hex().upper().encode() in page[1]
                          for page, x in zip(pages, ('one', 'two'))], [True, True])

    def test_two_runs_alike_are_the_same(self):
        self.assertEqual(self.compare(self.run_of(), self.run_of(made='20270101000000Z', title='Another')), [])

    def test_what_a_page_calls_its_fonts_is_no_difference(self):
        # Their numbers follow the order in which the cards before used them
        def pages(first, second, **high):
            drawn = [(612, 792, text(9, 9, 9, 'a', first) + text(9, 30, 9, 'b', second))]
            return drawing_diff_printer.printed_pages(printed_pdf(drawn, fonts=[high]))
        one = pages('F1', 'F2', F1=700, F2=900)
        self.assertEqual(one, pages('F2', 'F1', F1=900, F2=700))
        self.assertNotEqual(one, pages('F2', 'F1', F1=700, F2=900))

    def test_a_letter_a_shape_and_the_paper_are_differences(self):
        plain = text(72, 90, 12, 'case 4')
        for page in (text(72, 90, 12.1, 'case 4'), text(72.1, 90, 12, 'case 4'), text(72, 90, 12, 'case 5'),
                     text(72, 90, 12, 'case 4', colour='1 0 0'), plain + box(1, 2, 3, 4)):
            found = self.compare(self.run_of(), self.run_of(page))
            self.assertEqual([x[:2] for x in found], [('page', 'printed/case-004')])
            self.assertRegex(found[0][2], '^`.*` was, `.*` is$')
        found = self.compare(self.run_of(), self.run_of(ideal=text(72, 90, 11, 'case 4')))
        self.assertEqual([x[:2] for x in found], [('page', 'printed-ideal/case-004')])
        old = drawing_diff_printer.read_printed(self.run_of())
        says, drawing = old['printed/case-001']
        new = dict(old, **{'printed/case-001': (says.replace(b'612', b'595'), drawing)})
        self.assertEqual([x[:2] for x in drawing_diff_printer.compare(old, new)], [('page', 'printed/case-001')])

    def test_text_may_differ_where_it_was_changed_and_nothing_else(self):
        old = self.run_of(box(1, 2, 3, 4) + text(72, 90, 11, 'case 4'))
        larger = self.run_of(box(1, 2, 3, 4) + text(72, 90, 12, 'case 4'))
        entry = ('printed/case-00[45]', 'its size')
        self.assertEqual(self.compare(old, larger, entry), [('changed page', 'printed/case-004', 'its size')])
        # an entry for the card's PDF, or for its page in the other file, is none for this one
        for other in ('case-004', 'printed-ideal/case-004'):
            self.assertEqual(self.compare(old, larger, (other, 'x'))[0][0], 'page')
        for page in (text(72, 90, 12, 'case 4'), box(1, 2, 3, 5) + text(72, 90, 12, 'case 4'),
                     box(1, 2, 3, 4, '0 0 1') + text(72, 90, 12, 'case 4')):
            self.assertEqual(self.compare(old, self.run_of(page), entry)[0][0], 'page')

    def test_what_a_page_paints_but_for_its_text(self):
        def painted(drawing):
            return drawing_diff_printer.painted(drawing)
        shape, words = box(1, 2, 3, 4), text(72, 90, 12, 'words')
        self.assertEqual(painted(words), [])
        self.assertEqual(len(painted(shape)), 1)
        self.assertEqual(painted(words + shape), painted(shape + text(9, 9, 9, 'x')))
        # what is set outside of what draws counts too, and only while it is set
        self.assertNotEqual(painted(shape), painted(b'2 0 0 2 0 0 cm ' + shape))
        self.assertEqual(painted(shape), painted(b'q 2 0 0 2 0 0 cm 5 w Q ' + shape))
        self.assertNotEqual(painted(shape), painted(b'0 0 9 9 re W n ' + shape))
        self.assertNotEqual(painted(shape), painted(b'/a gs ' + shape))
        self.assertNotEqual(painted(b'1 w 0 0 m 9 9 l S'), painted(b'2 w 0 0 m 9 9 l S'))
        self.assertNotEqual(painted(b'/a Do'), painted(b'/b Do'))
        # and what sets a colour takes the place of what set it another way
        self.assertEqual(painted(b'1 0 0 rg 0.5 g 0 0 1 1 re f'), painted(b'0.5 g 0 0 1 1 re f'))
        with self.assertRaisesRegex(ValueError, 'a drawing with xx'):
            painted(b'1 xx')

    def test_a_page_only_one_engine_printed_is_a_difference(self):
        found = self.compare(self.run_of(cases=CASES + 1), self.run_of())
        self.assertEqual([x[:2] for x in found], [('cases', 'printed/case-%03d' % CASES),
                                                  ('cases', 'printed-ideal/case-%03d' % CASES)])
        self.assertIn('by the old engine only', found[0][2])

    def refused(self, folder):
        with self.assertRaises(drawing_diff.NotARun) as caught:
            drawing_diff_printer.read_printed(folder)
        return str(caught.exception)

    def test_a_run_that_is_not_whole_is_refused(self):
        self.assertIn('the script did not run there', self.refused(os.path.join(self.work, 'nowhere')))
        self.assertIn('the script ended with nothing', self.refused(self.run_of(log=[])))
        self.assertIn('the script ended with ERROR no printer',
                      self.refused(self.run_of(log=['ERROR no printer', 'DONE 1 0'])))
        self.assertIn('the script ended with PAGE 1 case-000', self.refused(self.run_of(log=['PAGE 1 case-000'])))
        self.assertIn('printed.pdf has %d pages, and the script printed 1' % CASES,
                      self.refused(self.run_of(log=['PAGE 1 case-000', 'DONE 1 0'])))
        self.assertIn('printed.pdf has 9 pages', self.refused(self.run_of(cases=9)))
        folder = self.run_of()
        path = os.path.join(folder, 'printed-ideal', 'printed-ideal.pdf')
        with open(path, 'r+b') as f:
            f.truncate(5000)
        self.assertIn('printed-ideal.pdf could not be read', self.refused(folder))
        os.remove(path)
        self.assertIn('printed-ideal.pdf could not be read', self.refused(folder))


class Checks(Work):
    """Both engines, one after the other."""

    def check(self, *folders, **how):
        """The status of a check whose engines print these, and what it says."""
        self.asked = []

        def printed(engine, out, timeout, printer):
            self.asked.append((engine, os.path.basename(out), printer))
            return drawing_diff_printer.read_printed(folders[len(self.asked) - 1])
        with mock.patch.object(drawing_diff_printer.sys, 'platform', how.get('platform', 'win32')), \
                mock.patch.object(drawing_diff_printer, 'log') as said, mock.patch.object(drawing_diff, 'log', said), \
                mock.patch.object(drawing_diff_printer, 'run_and_read', printed):
            status = drawing_diff_printer.main(['check', '--old', 'a', '--new', 'b', '--out',
                                                os.path.join(self.work, 'out')] + how.get('more', []))
        return status, '\n'.join(str(x.args[0]) for x in said.call_args_list)

    def test_both_print(self):
        old, new = self.run_of(), self.run_of(text(72, 90, 11, 'case 4'))
        status, said = self.check(old, old)
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(self.asked, [('a', 'old', 'Microsoft Print to PDF'), ('b', 'new', 'Microsoft Print to PDF')])
        self.assertIn('Every page of the old engine and the new engine is the same: %d of %d.' % ((CASES * 2,) * 2), said)
        status, said = self.check(old, new, old, more=['--printer', 'One'])
        self.assertEqual(status, drawing_diff.DIFFERENT)
        self.assertEqual(self.asked, [('a', 'old', 'One'), ('b', 'new', 'One'), ('a', 'old-again', 'One')])
        self.assertIn('1 page(s) differ between the old engine and the new engine:\n  printed/case-004: `', said)

    def test_an_engine_that_never_prints_the_same_shows_nothing(self):
        old, new = self.run_of(), self.run_of(text(72, 90, 11, 'case 4'))
        self.assertEqual(self.check(old, new, new)[0], drawing_diff.BROKEN)

    def test_a_page_that_was_changed_on_purpose_passes(self):
        path = self.write('printed/*   its size', 'printed-ideal/case-001   not needed', 'case-002   of another check')
        status, said = self.check(self.run_of(), self.run_of(text(72, 90, 11, 'case 4')), more=['--changed', path])
        self.assertEqual(status, drawing_diff.SAME)
        self.assertEqual(len(self.asked), 2)
        self.assertIn('Every other page of the old engine and the new engine is the same: %d of %d.'
                      % (CASES * 2 - 1, CASES * 2), said)
        self.assertIn('1 page(s) differ in their text, which was changed on purpose: its size (printed/case-004)', said)
        self.assertEqual(said.split('\n')[-1],
                         'Nothing needed these entries of the --changed file any more: printed-ideal/case-001.')

    def test_it_is_for_windows(self):
        status, said = self.check(platform='linux')
        self.assertEqual((status, self.asked), (drawing_diff.BROKEN, []))
        self.assertIn('the printers are those of Windows', said)

    def test_each_file_is_printed_by_an_engine_started_for_it(self):
        started, files = [], []

        def run_engine(engine, out, timeout, more=None):
            started.append((engine, os.path.relpath(out, self.work), timeout, more))
            return 0
        with mock.patch.object(drawing_diff, 'run_engine', run_engine), \
                mock.patch.object(drawing_diff_printer, 'wait_for_file', files.append), \
                mock.patch.object(drawing_diff_printer, 'read_printed', lambda out: out):
            out = os.path.join(self.work, 'x')
            self.assertEqual(drawing_diff_printer.run_and_read('engine', out, 9, 'One'), out)
        self.assertEqual(started, [('engine', os.path.join('x', job), 9, {
            'OXT_DRAWING_PRINTER': 'One', 'OXT_DRAWING_PRINTED': job}) for job in ('printed', 'printed-ideal')])
        self.assertEqual(files, [os.path.join(out, job, job + '.pdf') for job in ('printed', 'printed-ideal')])

    def test_an_engine_that_does_not_end(self):
        with mock.patch.object(drawing_diff, 'run_engine', return_value=None), \
                self.assertRaisesRegex(drawing_diff.NotARun, 'engine did not print in 9 seconds'):
            drawing_diff_printer.run_and_read('engine', self.work, 9, 'One')

    def test_the_file_is_there_when_windows_has_written_its_end(self):
        path, now = os.path.join(self.work, 'a.pdf'), [0]

        def sleep(seconds):
            now[0] += seconds
            if now[0] > 3:
                with open(path, 'wb') as f:
                    f.write(printed_pdf(Pages.TWO) if now[0] > 5 else b'%PDF-1.7 ' * 9)
        with mock.patch.object(drawing_diff_printer, 'time', mock.Mock(time=lambda: now[0], sleep=sleep)):
            drawing_diff_printer.wait_for_file(path)
            self.assertTrue(5 < now[0] < 6, now)
            drawing_diff_printer.wait_for_file(path + '.none', 10)
            self.assertGreater(now[0], 15)


class Script(unittest.TestCase):
    def test_the_script_knows_the_names_that_are_given_to_it(self):
        with open(drawing_diff.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        for name in ('$OXT_DRAWING_PRINTER', '$OXT_DRAWING_PRINTED', '"PAGE"', '"printed-ideal"'):
            self.assertIn(name, script)
        self.assertEqual(drawing_diff_printer.PRINTED, ('printed', 'printed-ideal'))


if __name__ == '__main__':
    unittest.main()
