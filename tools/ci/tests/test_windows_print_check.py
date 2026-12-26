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


"""tools/ci/windows_print_check.py: how it reads what Windows' own printer has made,
what it makes of the pages and of what the script had set, that it answers each
dialog, and that the Windows build runs it.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import struct
import sys
import tempfile
import unittest
import zlib
from base64 import b64decode
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..'), HERE]
import windows_print_check as wpc  # noqa: E402
from printed_pdf import box, printed_pdf, text  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
LETTER = (612, 792)


def page(drawing, size=LETTER):
    return wpc.read_pages(printed_pdf([size + (drawing,)]))[1][0]


class ReadingTest(unittest.TestCase):
    """read_pages: what is on the paper, and where, in points."""

    def near(self, found, expected):
        self.assertEqual(len(found), len(expected), found)
        for a, b in zip(found, expected):
            self.assertAlmostEqual(a, b, places=3)

    def test_letters_have_their_places_and_size(self):
        letters = page(text(100, 90, 12, 'A\u00e9'))['letters']
        self.assertEqual([x[0] for x in letters], ['A', '\u00e9'])
        self.near(letters[0][1:], (100, 106, 90, 12))
        self.near(letters[1][1:], (106, 112, 90, 12))

    def test_a_gap_in_a_line_moves_the_rest(self):
        self.near(page(text(100, 90, 10, 'abc', gaps={2: 3.5}))['letters'][2][1:3], (113.5, 118.5))

    def test_text_with_marks_is_placed_another_way(self):
        # (as the printer writes a text whose letters each have a place of their own)
        letters = page(b'q\n0 0 0 rg\nq\nQ\n1 0 0 -1 40 80 cm\nBT\n0 Tr\n/F1 16 Tf\n0 0 TD\n<0041> Tj\n12 4 TD\n<0042> Tj\nET\nQ\n')
        self.near(letters['letters'][0][1:], (30, 36, 60, 12))
        self.near(letters['letters'][1][1:], (39, 45, 57, 12))

    def test_shapes_and_colours(self):
        found = page(box(10, 20, 30, 45) + box(1, 2, 3, 4, '0.5 0.5 0.5'))
        self.assertEqual([x[0] for x in found['boxes']], [(1, 0, 0), (0.5, 0.5, 0.5)])
        self.near(found['boxes'][0][1:], (10, 20, 30, 45))
        self.assertEqual(found['colours'], {(1, 0, 0), (0.5, 0.5, 0.5)})

    def test_what_is_set_ends_with_its_part_of_the_drawing(self):
        found = page(b'q\n2 0 0 2 0 0 cm\n1 0 0 rg\nQ\n' + box(10, 20, 30, 40, '0 0 1'))
        self.near(found['boxes'][0][1:], (10, 20, 30, 40))

    def test_the_title_and_the_order_of_the_pages(self):
        title, pages = wpc.read_pages(printed_pdf([(612, 792, text(1, 9, 9, x)) for x in 'abc'], title='A (b) \\ \u0142'))
        self.assertEqual(title, 'A (b) \\ \u0142')
        self.assertEqual([x['letters'][0][0] for x in pages], ['a', 'b', 'c'])
        self.assertEqual(pages[0]['paper'], LETTER)


# The words of the first card: in three fonts, each in three sizes, seven words. A
# letter is half as wide as the size
WORDS, LINE = [], 40
for _ in range(3):
    for SIZE in (9, 12, 18):
        LINE += SIZE + 4
        LEFT = 8
        for WORD in 'Quick Arias %d waving over 0123456789 fi'.replace('%d', str(SIZE)).split():
            RIGHT = LEFT + len(WORD) * SIZE / 2
            WORDS.append((SIZE, (round(LEFT), LINE - SIZE, round(RIGHT), LINE + 3), WORD, LEFT))
            LEFT = RIGHT + SIZE / 2


def card(number, at=wpc.AT, colours=True, words=(), larger=1, along=0):
    """What a card of the script draws on a page. larger: how much larger its words
    are than they should be; along: how far they are to the right."""
    left, top, scale = at
    a, b, c, d = wpc.BOX
    red, blue = ('1.0 0.0 0.0', '0.0 0.0 1.0') if colours else ('0.3 0.3 0.3', '0.1 0.1 0.1')
    drawing = text(left + 8 * scale, top + 30 * scale, 24 * scale, 'Page %d' % number)
    for size, (_, _, _, bottom), word, x in words:
        drawing += text(left + (x + along) * scale, top + (bottom - 3) * scale, size * scale * larger, word,
                        colour=blue if word == 'over' else '0.0 0.0 0.0')
    return drawing + box(left + a * scale, top + b * scale, left + c * scale, top + d * scale, red)


def printer(what):
    """What the script has set for a job, as a printer keeps it: from the statements
    of the job alone, not from what the check expects."""
    is_set = {'printPaperSize': '612,792', 'printPaperOrientation': 'portrait', 'printMargins': '72,72,72,72',
              'printCopies': '1', 'printCollate': 'true', 'printColors': 'true', 'printRanges': 'all'}
    for name, value in re.findall(r'set the (\w+) to ([^;]*)', what['sets']):
        if name in is_set:
            is_set[name] = value.strip(' "').replace(', ', ',')
    return is_set


def said(is_set, output):
    return ('%(printPaperSize)s %(printPaperOrientation)s|%(printMargins)s|%(printCopies)s %(printCollate)s|'
            '%(printColors)s|%(printRanges)s|' % is_set) + output


def postscript(pages, copies=1, colours=True):
    """A file as the driver writes it that has these settings: cards in light grey with
    a red box and a blue word, in black where nothing is said."""
    space, card, red, blue, black = (('RGB', '0.941 0.941 0.941 1', '1 0 0 1', '0 0 1 1', '0 0 0 1') if colours else
                                     ('Gray', '0.941 0', '0.297 0', '0.105 0', '0 0'))
    lines = ['%!PS-Adobe-3.0', '%%Pages: (atend)', '/scol{1 eq{setrgbcolor}{setgray}?}b']
    if copies > 1:
        lines += ['%%%%BeginNonPPDFeature: NumCopies %d' % copies, '%d 2 ge { 1 dict dup /NumCopies 4 -1 roll put' % copies]
    for i in range(1, pages + 1):
        lines += ['%%%%Page: %d %d' % (i, i), '/Device%s dup setcolorspace /colspABC exch def' % space,
                  '   %s scol  L ; : N 592 617 825 325 rp C ' % card,
                  '   %s scol  L ; %s scol 0 Lj 0 Lc solid : 592 617 833 333 rc N ' % (red, black),
                  '%s scol F 380 750 M (over) [8 7 7 5 ] xS ' % blue, '%%PageTrailer']
    return '\r\n'.join(lines + ['%%Trailer', '%%%%Pages: %d' % pages, '%%EOF', '\x04']).encode()


def printed(what, **changes):
    """The file of a job as it should be, or with changes: 'cards', 'paper', 'title',
    'at', 'colours', and those of a card's words."""
    if what['kind'] == '.ps':
        return postscript(**dict({'pages': len(what['pages']), 'copies': what['copies'], 'colours': what['colours']}, **changes))
    is_set = printer(what)
    width, height = (int(x) for x in is_set['printPaperSize'].split(','))
    paper = (width, height) if 'portrait' in is_set['printPaperOrientation'] else (height, width)
    more = dict({'at': what['at'], 'colours': True, 'words': WORDS}, **changes)
    cards, paper = more.pop('cards', what['pages']), more.pop('paper', paper)
    title = more.pop('title', wpc.TITLE % what['name'])
    return printed_pdf([paper + (card(x, **more),) for x in cards], title=title)


def job(name):
    return next(x for x in wpc.JOBS + wpc.MORE_JOBS if x['name'] == name)


def printer_of(what):
    return re.findall('set the printerName to "(.*?)"', what['sets'] + '; set the printerName to "%s"' % wpc.PRINTER)[0]


def lines_and_files(jobs=wpc.JOBS):
    """What the script writes, and the printer, when all is well."""
    lines = ['WORD %d|%d,%d,%d,%d|%s' % ((x[0],) + x[1] + (x[2],)) for x in WORDS]
    for what in jobs:
        output = 'none/x.pdf' if what['name'] == 'no such folder' else what['name'] + what['kind']
        lines.append('JOB %s|%s|%s|%s' % (what['name'], what['results'], said(printer(what), 'file:' + output), printer_of(what)))
    for _, title, _, _, expected in wpc.STEPS:
        lines += ['OPEN ' + title, 'ANSWER ' + expected.replace('*', '72,72,72,72|1 true' if '|*|1' in expected else '1 false')]
    return lines + ['DONE'], {x['name']: printed(x) for x in jobs if x['pages']}


class JudgeTest(unittest.TestCase):
    """What the check makes of the script's lines and of the files."""

    def setUp(self):
        self.lines, self.files = lines_and_files()

    def failed(self):
        return {what: detail for ok, what, detail in wpc.judge(self.lines, self.files) if not ok}

    def changed(self, name, **changes):
        """The checks that fail when a job's file is another one."""
        self.files = dict(lines_and_files()[1], **{name: printed(job(name), **changes)})
        return self.failed()

    def test_what_is_as_it_should_be_passes(self):
        self.assertEqual(self.failed(), {})
        self.assertEqual(len(wpc.judge(self.lines, self.files)), len(wpc.JOBS) + 1 + len(wpc.STEPS) + 1)

    def test_other_pages_fail(self):
        for name, cards in (('four pages', [1, 2, 3]), ('four pages', [1, 2, 4, 3]), ('two copies', [1, 1, 2, 2, 3, 3, 4, 4]),
                            ('two copies', [1, 2, 3, 4]), ('pages apart', [1, 2, 3, 4]), ('some pages', [1, 2])):
            self.assertIn('the cards on its pages are %s, not' % cards, self.changed(name, cards=cards)[name])

    def test_another_paper_fails(self):
        self.assertIn('page 1 is of (612.0, 792.0) points, not [595, 842]', self.changed('A4', paper=LETTER)['A4'])
        self.assertEqual(list(self.changed('A4 landscape', paper=(595, 842))), ['A4 landscape'])
        self.assertEqual(list(self.changed('landscape turned', paper=LETTER)), ['landscape turned'])

    def test_a_card_at_another_place_or_of_another_size_fails(self):
        for name, at in (('margins', (72, 72, 1)), ('half as large', (72, 72, 1)), ('half as large', (72, 74, 0.5)),
                         ('into a place', (172, 192, 0.5)), ('one card', (72, 70, 1))):
            self.assertIn(name, self.changed(name, at=at))

    def test_no_colours_fail(self):
        self.assertIn('page 1 has no colour', self.changed('one card', colours=False)['one card'])

    def failed_with_more_printers(self, lines, files):
        return [x[1:] for x in wpc.judge(lines, files, wpc.JOBS + wpc.MORE_JOBS) if not x[0]]

    def test_what_a_printer_with_more_settings_is_told(self):
        lines, files = lines_and_files(wpc.JOBS + wpc.MORE_JOBS)
        self.assertEqual(self.failed_with_more_printers(lines, files), [])
        in_colour, in_grey = '[(0.0, 0.0, 1.0), (1.0, 0.0, 0.0)] and the greys []', '[] and the greys [0.105, 0.297, 0.941]'
        for name, changes, detail in (
                ('in colour', {'colours': False}, 'page 1 has the colours ' + in_grey),
                ('without colours', {'colours': True}, 'page 1 has the colours ' + in_colour),
                ('without colours', {'pages': 0}, 'it has 0 pages, and no copies of each'),
                ('copies together', {'pages': 4, 'copies': 2}, 'it has 4 pages, and 2 copies of each'),
                ('copies together', {'pages': 4}, 'it has 4 pages, and no copies of each'),
                ('copies apart', {'pages': 8, 'copies': 1}, 'it has 8 pages, and no copies of each')):
            other = dict(files, **{name: printed(job(name), **changes)})
            self.assertEqual(self.failed_with_more_printers(lines, other), [(name, detail)])

    def test_a_name_with_other_letters_is_kept(self):
        def failed(lines):
            return self.failed_with_more_printers(lines, files)
        lines, files = lines_and_files(wpc.JOBS + wpc.MORE_JOBS)
        self.assertEqual(failed(lines), [])
        self.assertEqual(len([x for x in lines if x.endswith('|' + wpc.SECOND)]), 1)
        for name in (wpc.PRINTER, '??d? ??'):
            (what, detail), = failed([x.replace('|' + wpc.SECOND, '|' + name) for x in lines])
            self.assertEqual(what, 'another name')
            self.assertIn('what is set is 612,792 portrait|', detail)
            self.assertIn('|%s, not ",,"' % name, detail)

    def test_another_title_fails(self):
        self.assertEqual(self.changed('A4', title='Pages'), {'A4': 'its title is "Pages"'})
        # as native text has it, and as the printer of an older Windows writes it
        self.assertEqual(self.changed('A4', title='The title of A4 ?'), {'A4': 'its title is "The title of A4 ?"'})
        self.assertEqual(self.changed('A4', title='The title of A4 ' + chr(ord('\u0142') % 256)), {})

    def test_words_of_another_size_fail(self):
        # (as they were printed: from 16% too small to 13% too large)
        what = 'each word is where the field has it, and as large'
        for larger in (0.84, 0.9, 1.02, 1.13):
            found = self.changed('one card', larger=larger)
            self.assertEqual(list(found), [what])
            self.assertIn('%d of %d are not' % (len(WORDS), len(WORDS)), found[what])
        self.assertIn('"Quick" is of [9.2] points, not 9', self.changed('one card', larger=1.02)[what])

    def test_words_beside_their_place_fail(self):
        what = 'each word is where the field has it, and as large'
        self.assertEqual(self.changed('one card', along=0.5), {})
        self.assertIn('"Quick" is from 83.0 to 128.0, not from 80.0 to 125.0', self.changed('one card', along=3)[what])
        self.assertIn('"uick" is where "Quick" (9 points) should be', self.changed('one card', along=-4)[what])

    def test_few_words_are_no_check(self):
        self.lines = [x for x in self.lines if not x.startswith('WORD')] + ['WORD 9|0,0,1,1|x'] * 3
        self.assertIn('each word is where the field has it, and as large', self.failed())

    def test_a_file_that_is_missing_or_should_not_be_there_fails(self):
        del self.files['margins']
        self.files.update({'nothing': b'', 'cancelled': printed(job('one card')), 'A4': b'%PDF-1.7 and no more'})
        found = self.failed()
        self.assertEqual(sorted(found), ['A4', 'cancelled', 'margins', 'nothing'])
        self.assertEqual((found['margins'], found['nothing']), ('there is no file', 'there is a file'))
        self.assertIn('could not be read', found['A4'])

    def test_other_results_and_settings_fail(self):
        self.lines = [x.replace('JOB four pages|,,|', 'JOB four pages|,printing failed,|').replace('|2-3|file', '|all|file')
                      .replace('JOB no such folder|printing failed', 'JOB no such folder|') for x in self.lines]
        self.assertEqual(sorted(self.failed()), ['four pages', 'no such folder', 'some pages'])

    def test_each_answer_is_looked_at(self):
        for i, (what, _, _, _, expected) in enumerate(wpc.STEPS):
            lines, at = list(self.lines), [n for n, x in enumerate(self.lines) if x.startswith('ANSWER')][i]
            lines[at] = 'ANSWER [] 8014,7991 portrait|72,72,72,72|29550 true|true|2-3|device'
            self.assertEqual([x[1] for x in wpc.judge(lines, self.files) if not x[0]], [what], expected)

    def test_a_script_that_stops_fails(self):
        whole = self.lines
        self.lines = whole[:-1]
        self.assertIn('it ended after', self.failed()['the script ran to its end'])
        self.lines = whole[:-1] + ['ERROR the printer is Another']
        self.assertIn('the printer is Another', self.failed()['the script ran to its end'])
        self.lines = []
        self.assertEqual(len(self.failed()), len(wpc.JOBS) + len(wpc.STEPS) + 1)

    def test_only_a_star_stands_for_any_text(self):
        self.assertTrue(wpc.matches('[] 1,2|x|y', '[] 1,2|*|y'))
        self.assertFalse(wpc.matches('[] 1,2|x|yz', '[] 1,2|*|y'))
        self.assertFalse(wpc.matches('[] 1.2|x|y', '[] 1,2|*|y'))


class Desk:
    """Stands in for the engine and for the desktop with its dialogs: each opens when
    the one before was closed. missing: a control that no dialog has."""
    pid = 7

    def __init__(self, path, missing=None, opens=True):
        self.path, self.missing, self.opens, self.used, self.at = path, missing, opens, [], -1
        self.go_on()

    def go_on(self):
        """The script goes on to the next dialog, or to its end."""
        with open(self.path, 'a', encoding='utf-8') as f:
            if self.at >= 0:
                f.write('ANSWER\n')
            self.at += 1
            while self.at < len(wpc.STEPS) and not wpc.STEPS[self.at][1]:
                f.write('OPEN \nANSWER\n')
                self.at += 1
            if self.at < len(wpc.STEPS):
                f.write('OPEN %s\n' % wpc.STEPS[self.at][1])

    def poll(self):
        return 0 if self.at == len(wpc.STEPS) else None

    def dialog(self, process, title):
        return title if self.opens and process == self.pid and title == wpc.STEPS[self.at][1] else None

    def use(self, dialog, action):
        if action == self.missing:
            return False
        self.used.append((self.at, action))
        if action in (1, 2):
            self.go_on()
        return True


class Clock:
    """Time that passes only when somebody waits."""
    now = 0

    def time(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


class DialogTest(unittest.TestCase):
    def answer(self, **desk):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(wpc, 'time', Clock()):
            path = os.path.join(tmp, 'log.txt')
            desk = Desk(path, **desk)
            wpc.answer_dialogs(desk, path, desk)
        return desk

    def test_each_dialog_gets_its_answer(self):
        expected = [(i, action) for i, step in enumerate(wpc.STEPS) for action in step[3]]
        self.assertEqual(self.answer().used, expected)

    def test_a_dialog_that_does_not_open_ends_the_check(self):
        with self.assertRaisesRegex(RuntimeError, 'no dialog "Print" opened'):
            self.answer(opens=False)

    def test_a_control_that_is_missing_ends_the_check(self):
        with self.assertRaisesRegex(RuntimeError, '^some pages in it: the dialog has no 1059 to use'):
            self.answer(missing=1059)

    def test_a_script_that_hangs_ends_the_check(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(wpc, 'time', Clock()):
            with self.assertRaisesRegex(RuntimeError, 'did not end in 240 seconds'):
                wpc.answer_dialogs(mock.Mock(poll=lambda: None), os.path.join(tmp, 'none.txt'), None)

    def test_a_dialog_is_closed_once_and_last(self):
        for what, title, _, actions, _ in wpc.STEPS:
            self.assertEqual([x in (1, 2) for x in actions], [False] * (len(actions) - 1) + [True] if title else [], what)


class SavedSettingsTest(unittest.TestCase):
    def test_they_are_those_that_the_engine_reads(self):
        data = b64decode(re.search(r'"(.*)"', wpc.saved_settings(b'abcde')).group(1))
        size, checksum = struct.unpack('>II', data[4:12])
        self.assertEqual((data[:4], size, checksum), (b'QDCT', len(data), zlib.adler32(data[12:])))
        self.assertEqual(data[12:44], b'NMEA' + struct.pack('>I', 23) + b'Microsoft Print to PDF\0\0')
        self.assertEqual(data[44:], b'W32A' + struct.pack('>I', 5) + b'abcde\0\0\0')

    def test_those_of_livecode_6_have_a_byte_for_each_letter(self):
        # DEVMODEA: its size, how it is turned, the copies, the colours, whether they
        # are put together, and the name of the paper
        mode = wpc.OLD_MODE
        self.assertEqual(len(mode), 156)
        self.assertEqual([struct.unpack_from('<h', mode, at)[0] for at in (36, 38, 44, 46, 54, 60, 68)], [156, 0, 2, 9, 3, 1, 0])
        self.assertEqual((mode[:22], mode[70:73]), (b'Microsoft Print to PDF', b'A4\0'))


class RunTest(unittest.TestCase):
    def run_main(self, *args, platform='win32'):
        with mock.patch.object(sys, 'platform', platform), mock.patch.object(wpc, 'Windows', mock.Mock()), \
                contextlib.redirect_stdout(io.StringIO()) as out:
            status = wpc.main(['--engine', sys.executable] + list(args))
        return status, out.getvalue()

    def test_it_is_for_windows_only(self):
        self.assertEqual(self.run_main(platform='linux'), (0, 'This check is for Windows only\n'))

    def test_more_printers_are_there_for_the_run_alone(self):
        # also when the run ends with an error, or when one can't be added
        for problem in (None, 'Add', 'run'):
            done = []

            def powershell(command, **more):
                done.append(command[-1])
                if problem == 'Add' and 'Add-Printer ' in command[-1]:
                    raise OSError
            with mock.patch.object(wpc.subprocess, 'run', powershell), \
                    mock.patch.object(wpc, 'run', side_effect=OSError if problem else (lambda *run: done.append(run[2]) or [])):
                if problem:
                    self.assertRaises(OSError, self.run_main, '--more-printers')
                else:
                    self.assertEqual(self.run_main('--more-printers')[0], 0)
            self.assertEqual(done[0].split('; '), [
                "$ErrorActionPreference = 'Stop'",
                "Add-PrinterDriver -Name 'Microsoft Print To PDF'",
                "Add-Printer -Name '\u0141\u00f3d\u017a \u4e2d\u6587' -DriverName 'Microsoft Print To PDF' -PortName 'PORTPROMPT:'",
                "Add-PrinterDriver -Name 'MS Publisher Color Printer'",
                "Add-Printer -Name 'OXT print check' -DriverName 'MS Publisher Color Printer' -PortName 'FILE:'"])
            self.assertTrue(done[-1].endswith("; Get-Printer | Where-Object Name -in '\u0141\u00f3d\u017a \u4e2d\u6587', "
                                              "'OXT print check' | Remove-Printer"), done[-1])
            self.assertEqual(done[1:-1], [] if problem else [wpc.JOBS + wpc.MORE_JOBS])

    def test_there_are_none_without_that(self):
        with mock.patch.object(wpc, 'powershell') as powershell, mock.patch.object(wpc, 'run', return_value=[]) as run:
            self.assertEqual(self.run_main()[0], 0)
        self.assertEqual((powershell.called, run.call_args[0][2]), (False, wpc.JOBS))

    def test_an_engine_that_prints_nothing_fails(self):
        # (Python is one: it can't read the script)
        with tempfile.TemporaryDirectory() as tmp:
            status, out = self.run_main('--out', tmp)
            self.assertEqual(sorted(os.listdir(tmp)), ['engine-output.txt', 'results.txt', 'steps.txt'])
        self.assertEqual(status, 1)
        self.assertIn('FAIL one card: it was not printed\n', out)
        self.assertTrue(out.endswith('\n0 of %d checks passed\n' % (len(wpc.JOBS) + len(wpc.STEPS) + 1)), out[-200:])

    def test_a_folder_that_holds_something_is_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            open(os.path.join(tmp, 'mine.pdf'), 'w').close()
            status, out = self.run_main('--out', tmp)
            self.assertEqual(os.listdir(tmp), ['mine.pdf'])
        self.assertEqual((status, out), (1, 'FAIL %s is not empty\n' % os.path.abspath(tmp)))


class ScriptTest(unittest.TestCase):
    """The script and the lists belong together."""

    @classmethod
    def setUpClass(cls):
        with open(wpc.SCRIPT, encoding='ascii') as f:
            cls.script = f.read()

    def test_the_steps_are_a_line_each(self):
        steps = wpc.steps().split('\n')
        self.assertEqual(len(steps), len(wpc.JOBS) + len(wpc.STEPS) + 1)
        for line in steps[:-1]:
            self.assertEqual(line.count('|'), 3 if line.startswith('JOB|') else 2, line)
        self.assertEqual(len({x['name'] for x in wpc.JOBS}), len(wpc.JOBS))

    def test_nothing_is_printed_with_another_printer(self):
        self.assertEqual(wpc.PRINTER, 'Microsoft Print to PDF')
        self.assertEqual(set(re.findall(r'set the printerName to (.*)', self.script)), {'sPrinter'})
        self.assertEqual(set(re.findall(r'set the printerName to ([^;\n]*)', wpc.steps())), {'"%s"' % wpc.PRINTER})
        self.assertEqual({x for what in wpc.MORE_JOBS for x in re.findall(r'set the printerName to ([^;\n]*)', what['sets'])},
                         {'"%s"' % name for name, _, _ in wpc.MORE})
        for handler, first in (('runJob', '   do pSets\n   checkPrinter\n'), ('runStatements', '   put the result into tResult\n   checkPrinter\n')):
            body = re.search(r'\n(?:private )?command %s\b.*?\nend %s\n' % (handler, handler), self.script, re.DOTALL).group()
            self.assertIn(first, body)

    def test_the_script_knows_what_it_is_told(self):
        for name in ('OXT_PRINT_CHECK_OUT', 'OXT_PRINT_CHECK_PRINTER', 'OXT_PRINT_CHECK_MORE'):
            self.assertIn('$' + name, self.script)
        self.assertIn('\ncommand printCards pFirst, pLast\n', self.script)
        for word in ('WORD', 'JOB', 'OPEN', 'ANSWER [', 'DONE', 'ERROR'):
            self.assertIn('logLine "%s"' % word, self.script)
        self.assertIn('to %d, %d, %d, %d\n' % wpc.BOX, self.script)
        self.assertIn('stack "Pages" to 60, 60, 500, 500', self.script)

    def test_a_card_fits_on_every_paper_that_is_used(self):
        # (it is 440 points wide and high)
        for what in wpc.JOBS:
            if what['pages']:
                is_set, (left, top, scale) = printer(what), what['at']
                paper = [int(x) for x in is_set['printPaperSize'].split(',')]
                margins = [int(x) for x in is_set['printMargins'].split(',')]
                if 'portrait' not in is_set['printPaperOrientation']:
                    paper.reverse()
                self.assertLessEqual(left + 440 * scale, paper[0] - margins[2], what['name'])
                self.assertLessEqual(top + 440 * scale, paper[1] - margins[3], what['name'])

    def test_the_windows_build_runs_it(self):
        with open(os.path.join(HERE, '..', '..', '..', '.github', 'workflows', 'build-windows.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Print and print dialogs'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertIn('run: python tools/ci/windows_print_check.py --engine win-x86_64-bin\\standalone-community.exe'
                      ' --more-printers --out "$env:RUNNER_TEMP\\build-logs\\print-check"', step)
        self.assertIn("if: ${{ !cancelled() && steps.upload.outcome == 'success' }}", step)
        self.assertNotIn('continue-on-error', step)


if __name__ == '__main__':
    unittest.main()
