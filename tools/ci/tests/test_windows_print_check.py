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


"""tools/ci/windows_print_check.py: what it makes of the pages and of what the script
had set, which printers it uses, and that the Windows build runs it. (What it has
from print_check.py is in test_print_check.py.)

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
from base64 import b64decode
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..'), HERE]
import print_check as pc  # noqa: E402
import windows_print_check as wpc  # noqa: E402
from print_cards import WORDS, lines_of, pages_of  # noqa: E402
from printed_pdf import box, printed_pdf, text  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
LETTER = (612, 792)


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
    """The file of a job as it should be, or with changes (print_cards.pages_of)."""
    if what.get('kind') == '.ps':
        plain = {'pages': len(what['pages']), 'copies': what['copies'], 'colours': what['colours']}
        return postscript(**dict(plain, **changes))
    pages, title = pages_of(what, lambda height: (text, box), **changes)
    return printed_pdf(pages, title=title)


def job(name):
    return next(x for x in wpc.JOBS + wpc.MORE_JOBS if x['name'] == name)


def lines_and_files(jobs=wpc.JOBS):
    """What the script writes, and the printer, when all is well."""
    return lines_of(jobs, wpc.STEPS, wpc.PRINTER), {x['name']: printed(x) for x in jobs if x['pages']}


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
                    mock.patch.object(wpc, 'run_with_another_default', lambda *run: done.append('needed') or []), \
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
            self.assertEqual(done[1:-1], {None: ['needed', wpc.JOBS + wpc.MORE_JOBS], 'run': ['needed'], 'Add': []}[problem])

    def test_there_are_none_without_that(self):
        # nor is another printer the default one for a moment
        with mock.patch.object(wpc, 'powershell') as powershell, mock.patch.object(wpc, 'run', return_value=[]) as run, \
                mock.patch.object(wpc, 'default_printer') as default_printer:
            self.assertEqual(self.run_main()[0], 0)
        self.assertEqual((powershell.called, default_printer.called, run.call_args[0][2]), (False, False, wpc.JOBS))

    def test_the_default_printer_is_the_one_of_before_again(self):
        # also when the engine does not run
        for problem in (None, OSError):
            names = ['A printer']

            def default_printer(name=None):
                names.extend([name] * (name is not None))
                return names[-1]

            def run_script(engine, out, jobs, steps, desk, printer):
                steps[0][3]()
                if problem:
                    raise problem
                return [], ['ANSWER [%s] 612,792 portrait|x|device' % names[-1], 'DONE']
            with tempfile.TemporaryDirectory() as tmp, mock.patch.object(wpc, 'default_printer', default_printer), \
                    mock.patch.object(wpc, 'run_script', run_script), mock.patch.object(wpc, 'Windows'):
                if problem:
                    self.assertRaises(problem, wpc.run_with_another_default, 'engine', os.path.join(tmp, 'needed'))
                else:
                    results = wpc.run_with_another_default('engine', os.path.join(tmp, 'needed'))
                    self.assertEqual([x[0] for x in results], [True, True])
            self.assertEqual(names, ['A printer', wpc.SECOND, 'A printer'])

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


class ListsTest(unittest.TestCase):
    def test_nothing_is_printed_with_another_printer(self):
        self.assertEqual(wpc.PRINTER, 'Microsoft Print to PDF')
        for jobs, steps, names in ((wpc.JOBS, wpc.STEPS, [wpc.PRINTER]),
                                   (wpc.MORE_JOBS, (), [x for x, _, _ in wpc.MORE])):
            named = re.findall(r'set the printerName to ([^;\n]*)', pc.steps_text(jobs, steps))
            self.assertEqual(set(named), {'"%s"' % x for x in names})

    def test_a_dialog_is_closed_once_and_last(self):
        for what, title, _, actions, _ in wpc.STEPS:
            closes = [x in (1, 2) for x in actions]
            self.assertEqual(closes, [False] * (len(actions) - 1) + [True] if title else [], what)

    def test_saved_settings_are_those_of_an_older_engine(self):
        data = b64decode(wpc.settings_with(b'abcde').split('"')[1])
        self.assertEqual(pc.settings_parts(data), {b'NMEA': b'Microsoft Print to PDF\0', b'W32A': b'abcde'})
        # those of LiveCode 6 have a byte for each letter. DEVMODEA: its size, how it is
        # turned, the paper, the copies, the colours, whether they are put together, and
        # the name of the paper
        mode = wpc.OLD_MODE
        self.assertEqual(len(mode), 156)
        self.assertEqual([struct.unpack_from('<h', mode, at)[0] for at in (36, 38, 44, 46, 54, 60, 68)],
                         [156, 0, 2, 9, 3, 1, 0])
        self.assertEqual((mode[:22], mode[70:73]), (b'Microsoft Print to PDF', b'A4\0'))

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
