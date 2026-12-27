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


"""tools/ci/print_check.py: how it reads what the printers of Windows and macOS have
made, what is wrong with a page, and that it answers each dialog.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from base64 import b64decode
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, '..'), HERE]
import print_check as pc  # noqa: E402
from print_cards import WORDS, card, lines_of, paper_of, settings_of  # noqa: E402
from printed_pdf import box, printed_pdf, quartz, quartz_pdf, text  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))

LETTER = (612, 792)


def page(drawing, size=LETTER):
    return pc.read_pages(printed_pdf([size + (drawing,)]))[1][0]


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
        letters = page(b'q\n0 0 0 rg\nq\nQ\n1 0 0 -1 40 80 cm\nBT\n0 Tr\n/F1 16 Tf\n0 0 TD\n<0041> Tj\n'
                       b'12 4 TD\n<0042> Tj\nET\nQ\n')['letters']
        self.near(letters[0][1:], (30, 36, 60, 12))
        self.near(letters[1][1:], (39, 45, 57, 12))

    def test_shapes_and_colours(self):
        found = page(box(10, 20, 30, 45) + box(1, 2, 3, 4, '0.5 0.5 0.5'))
        self.assertEqual([x[0] for x in found['boxes']], [(1, 0, 0), (0.5, 0.5, 0.5)])
        self.near(found['boxes'][0][1:], (10, 20, 30, 45))
        self.assertEqual(found['colours'], {(1, 0, 0), (0.5, 0.5, 0.5)})

    def test_what_is_set_ends_with_its_part_of_the_drawing(self):
        found = page(b'q\n2 0 0 2 0 0 cm\n1 0 0 rg\nQ\n' + box(10, 20, 30, 40, '0 0 1'))
        self.near(found['boxes'][0][1:], (10, 20, 30, 40))

    def test_the_title_and_the_order_of_the_pages(self):
        given = 'A (b) \\ \u0142'
        title, pages = pc.read_pages(printed_pdf([(612, 792, text(1, 9, 9, x)) for x in 'abc'], title=given))
        self.assertEqual(title, given)
        self.assertEqual([x['letters'][0][0] for x in pages], ['a', 'b', 'c'])
        self.assertEqual(pages[0]['paper'], LETTER)


class QuartzTest(unittest.TestCase):
    """read_pages, with what macOS writes."""
    near = ReadingTest.near

    def page(self, drawing, size=LETTER):
        return pc.read_pages(quartz_pdf([size + (drawing,)]))[1][0]

    def test_letters_have_their_places_and_size(self):
        letters = self.page(quartz(792)[0](100, 90, 12, 'A\u00e9(1'))['letters']
        self.assertEqual([x[0] for x in letters], ['A', '\u00e9', '(', '1'])
        for i, letter in enumerate(letters):
            for a, b in zip(letter[1:], (100 + 6 * i, 106 + 6 * i, 90, 12)):
                self.assertAlmostEqual(a, b, delta=0.02)

    def test_one_letter_for_two(self):
        self.assertEqual([x[0] for x in self.page(quartz(792)[0](9, 9, 9, '9 fi'))['letters']], ['9', ' ', 'fi'])

    def test_what_is_between_letters(self):
        # (Tc is for each letter, and TJ has thousandths of the size)
        found = self.page(b'/Cs1 cs 0 0 0 sc BT 0.1 Tc 10 0 0 10 100 702 Tm /TT1 1 Tf [ (ab) -200 (c) ] TJ (d) Tj ET')
        self.near([x[1] for x in found['letters']], [100, 106, 114, 120])
        self.near(found['letters'][3][1:], (120, 125, 90, 10))

    def test_what_is_set_ends_with_its_part_of_the_drawing(self):
        found = self.page(b'q BT 5 Tc ET Q BT 10 0 0 10 100 702 Tm /TT1 1 Tf (ab) Tj ET')
        self.near([x[1] for x in found['letters']], [100, 105])

    def test_shapes_and_colours(self):
        draw = quartz(792)[1]
        found = self.page(draw(10, 20, 30, 45) + draw(1, 2, 3, 4, '0.5 0.5 0.5') + b'/Cs1 cs 0.2 sc 5 700 20 30 re f')
        self.assertEqual([x[0] for x in found['boxes']], [(1, 0, 0), (0.5, 0.5, 0.5), (0.2, 0.2, 0.2)])
        self.near(found['boxes'][0][1:], (10, 20, 30, 45))
        self.near(found['boxes'][2][1:], (5, 62, 25, 92))

    def test_the_title_and_the_order_of_the_pages(self):
        for title in ('A (b) \\ \u0142', 'plain (1)'):
            drawings = [quartz(792)[0](1, 9, 9, x) for x in 'abc']
            found, pages = pc.read_pages(quartz_pdf([(612, 792, x) for x in drawings], title=title))
            self.assertEqual(found, title)
            self.assertEqual([x['letters'][0][0] for x in pages], ['a', 'b', 'c'])
            self.assertEqual(pages[0]['paper'], LETTER)


class WordsTest(unittest.TestCase):
    """Where the words of a card are, in the files of both systems."""

    def judge(self, **changes):
        lines = lines_of((), (), '')
        for made, draw in ((printed_pdf, (text, box)), (quartz_pdf, quartz(792))):
            page = pc.read_pages(made([LETTER + (card(1, draw, words=WORDS, **changes),)]))[1][0]
            self.assertEqual(pc.card_of(page, pc.AT), 1)
            yield pc.judge_words(page, lines)

    def test_they_are_where_they_should_be(self):
        self.assertEqual([x[0] for x in self.judge()], [True, True])
        self.assertEqual([x[0] for x in self.judge(along=0.5)], [True, True])

    def test_words_of_another_size(self):
        for larger in (0.84, 1.02, 1.13):
            for ok, _, detail in self.judge(larger=larger):
                self.assertFalse(ok)
                self.assertIn('%d of %d are not' % (len(WORDS), len(WORDS)), detail)

    def test_words_at_another_place(self):
        for ok, _, detail in self.judge(along=3):
            self.assertFalse(ok)
            self.assertIn('"Quick" is from 83.0 to ', detail)


class SavedSettingsTest(unittest.TestCase):
    def test_they_are_those_that_the_engine_reads(self):
        said = pc.saved_settings((b'NMEA', b'A printer\0'), (b'W32A', b'abcde'))
        self.assertRegex(said, r'^base64Decode\("[A-Za-z0-9+/=]+"\)$')
        data = b64decode(said.split('"')[1])
        size, checksum = struct.unpack('>II', data[4:12])
        self.assertEqual((data[:4], size, checksum), (b'QDCT', len(data), pc.checksum(data[12:])))
        self.assertEqual(data[12:], b'NMEA' + struct.pack('>I', 10) + b'A printer\0\0\0' +
                         b'W32A' + struct.pack('>I', 5) + b'abcde\0\0\0')
        self.assertEqual(pc.settings_parts(data), {b'NMEA': b'A printer\0', b'W32A': b'abcde'})

    def test_the_checksum_is_the_engines_own(self):
        # (macOS has 10,000 bytes of settings, for which it is no Adler-32)
        cxx = shutil.which('c++') or shutil.which('g++') or shutil.which('clang++')
        if not cxx:
            self.skipTest('no C++ compiler')
        with open(os.path.join(ROOT, 'engine', 'src', 'util.cpp'), encoding='utf-8') as f:
            util = f.read()
        function = re.search(r'^uint32_t MCDictionary::Checksum\(.*?^}$', util, re.MULTILINE | re.DOTALL).group(0)
        sizes = (0, 1, 5000, 10000, 100000)
        with tempfile.TemporaryDirectory() as tmp:
            source, program = (os.path.join(tmp, x) for x in ('checksum.cpp', 'checksum.exe'))
            with open(source, 'w', encoding='utf-8') as f:
                f.write('#include <cstdint>\n#include <cstdio>\n#include <initializer_list>\n'
                        'static uint8_t data[1 << 17];\n'
                        'struct MCDictionary { static uint32_t Checksum(const void *, uint32_t); };\n' + function + '''
int main(void)
{
	for (uint32_t i = 0; i < sizeof(data); i++)
		data[i] = (uint8_t)(i * 7 + i / 251);
	for (uint32_t size : {%s})
		printf("%%u\\n", (unsigned)MCDictionary::Checksum(data, size));
	return 0;
}
''' % ', '.join('%du' % x for x in sizes))
            built = subprocess.run([cxx, '-std=c++17', '-w', '-o', program, source], stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT)
            self.assertEqual(built.returncode, 0, built.stdout.decode('utf-8', 'replace'))
            said = [int(x) for x in subprocess.run([program], stdout=subprocess.PIPE, check=True).stdout.split()]
        data = bytes((i * 7 + i // 251) & 0xFF for i in range(max(sizes)))
        self.assertEqual(said, [pc.checksum(data[:x]) for x in sizes])
        self.assertEqual([x == zlib.adler32(data[:size]) for x, size in zip(said, sizes)], [True] * 3 + [False] * 2)


class StepsTest(unittest.TestCase):
    def test_the_steps_are_a_line_each(self):
        jobs = pc.jobs_into_files(1)
        lines = pc.steps_text(jobs, [('what', 'Print', 'answer printer', (1,), '[]')]).split('\n')
        self.assertEqual((len(lines), lines[-2:]), (len(jobs) + 2, ['DO|Print|answer printer', '']))
        self.assertEqual(len({x['name'] for x in jobs}), len(jobs))
        self.assertEqual({x.count('|') for x in lines[:-2]}, {3})

    def test_only_a_star_stands_for_any_text(self):
        self.assertTrue(pc.matches('[] 1,2|x|y', '[] 1,2|*|y'))
        self.assertFalse(pc.matches('[] 1,2|x|yz', '[] 1,2|*|y'))
        self.assertFalse(pc.matches('[] 1.2|x|y', '[] 1,2|*|y'))


# In the first dialog a control is used before it is closed, and the last one is cancelled
STEPS = (
    ('no dialog', '', 'tell 1', (), '[1]'),
    ('some pages', 'Print', 'answer printer', (9, 1), '[]'),
    ('nor here', '', 'tell 2', (), '[2]'),
    ('the paper', 'Page Setup', 'answer page setup', (2,), '[Cancel]'),
)


class Desk:
    """Stands in for the engine and for the desktop with its dialogs: each opens when
    the one before was closed. missing: a control that no dialog has; stays: whether a
    dialog stays when it should close."""
    pid = 7
    pause = 1

    def __init__(self, path, missing=None, opens=True, stays=False):
        self.path, self.missing, self.opens, self.stays, self.used, self.at = path, missing, opens, stays, [], -1
        self.go_on()

    def go_on(self):
        """The script goes on to the next dialog, or to its end."""
        with open(self.path, 'a', encoding='utf-8') as f:
            if self.at >= 0:
                f.write('ANSWER\n')
            self.at += 1
            while self.at < len(STEPS) and not STEPS[self.at][1]:
                f.write('OPEN \nANSWER\n')
                self.at += 1
            if self.at < len(STEPS):
                f.write('OPEN %s\n' % STEPS[self.at][1])

    def poll(self):
        return 0 if self.at == len(STEPS) else None

    def dialog(self, process, title):
        return title if self.opens and process == self.pid and title == STEPS[self.at][1] else None

    def use(self, dialog, action):
        if action == self.missing:
            return False
        self.used.append((self.at, action))
        if action in (1, 2) and not self.stays:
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
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(pc, 'time', Clock()):
            path = os.path.join(tmp, 'log.txt')
            desk = Desk(path, **desk)
            pc.answer_dialogs(desk, path, desk, STEPS)
        return desk

    def test_each_dialog_gets_its_answer(self):
        self.assertEqual(self.answer().used, [(1, 9), (1, 1), (3, 2)])

    def test_a_dialog_that_does_not_open_ends_the_check(self):
        with self.assertRaisesRegex(RuntimeError, 'some pages: no dialog "Print" opened'):
            self.answer(opens=False)

    def test_a_control_that_is_missing_ends_the_check(self):
        with self.assertRaisesRegex(RuntimeError, '^some pages: the dialog has no 9 to use'):
            self.answer(missing=9)

    def test_a_dialog_that_stays_ends_the_check(self):
        with self.assertRaisesRegex(RuntimeError, '^some pages: the dialog "Print" did not close'):
            self.answer(stays=True)

    def test_what_is_done_while_the_script_waits(self):
        # once, and before the script goes on
        done = []
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(pc, 'time', Clock()):
            path, go_on = os.path.join(tmp, 'log.txt'), os.path.join(tmp, 'go on')
            with open(path, 'w', encoding='utf-8') as f:
                f.write('OPEN \n')
            step = pc.asked_when_needed(lambda: done.append(os.path.exists(go_on)), 'A printer')
            pc.answer_dialogs(mock.Mock(poll=lambda: 0 if os.path.exists(go_on) else None), path, None, (step,))
        self.assertEqual(done, [False])
        self.assertEqual([x[0] for x in pc.judge_steps(['ANSWER [A printer] 612,792 portrait|x|device', 'DONE'], (step,))],
                         [True, True])

    def test_a_script_that_hangs_ends_the_check(self):
        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(pc, 'time', Clock()):
            with self.assertRaisesRegex(RuntimeError, 'did not end in 240 seconds'):
                pc.answer_dialogs(mock.Mock(poll=lambda: None), os.path.join(tmp, 'none.txt'), None, STEPS)


class RunTest(unittest.TestCase):
    def test_the_script_is_told_what_to_do(self):
        # (Python in the place of an engine: it writes what it was given)
        with tempfile.TemporaryDirectory() as tmp:
            script = os.path.join(tmp, 'engine.py')
            with open(script, 'w', encoding='utf-8') as f:
                f.write('import os\n'
                        'told = [os.environ["OXT_PRINT_CHECK_" + x] for x in ("OUT", "PRINTER", "MORE", "QUEUE")]\n'
                        'told[0] = str(os.path.samefile(told[0], "."))\n'
                        'with open("log.txt", "w", encoding="utf-8") as f:\n'
                        '    f.write("\\n".join(told + ["OPEN", "ANSWER 1", ""]))\n')
            jobs = [pc.job('a job', [1], 'set 1', 'print 2')]
            with mock.patch.object(pc, 'SCRIPT', script):
                failed, lines = pc.run_script(sys.executable, tmp, jobs, STEPS[:1], None, printer='One', more='Z\u0142o|Two')
            with open(os.path.join(tmp, 'steps.txt'), encoding='utf-8') as f:
                self.assertEqual(f.read(), 'JOB|a job|set 1|print 2\nDO||tell 1\n')
        self.assertEqual((failed, lines), ([], ['True', 'One', 'Z\u0142o|Two', '', 'OPEN', 'ANSWER 1']))

    def check(self, results, out=None):
        """(the status, what is printed) of a check with these results"""
        with contextlib.redirect_stdout(io.StringIO()) as said:
            status = pc.check(lambda folder: self.folders.append(folder) or results, out)
        return status, said.getvalue()

    def test_the_results_are_told_and_kept(self):
        self.folders = []
        with tempfile.TemporaryDirectory() as tmp:
            said, new = 'PASS one\nFAIL two: why\n1 of 2 checks passed\n', os.path.join(tmp, 'new')
            self.assertEqual(self.check([(True, 'one', 'not said'), (False, 'two', 'why')], new), (1, said))
            with open(os.path.join(new, 'results.txt'), encoding='utf-8') as f:
                self.assertEqual(f.read(), said)
        self.assertEqual(self.check([(True, 'one', '')]), (0, 'PASS one\n1 of 1 checks passed\n'))
        self.assertFalse(os.path.exists(self.folders[-1]))

    def test_a_folder_that_holds_something_is_refused(self):
        self.folders = []
        with tempfile.TemporaryDirectory() as tmp:
            open(os.path.join(tmp, 'mine.pdf'), 'w').close()
            self.assertEqual(self.check([], tmp), (1, 'FAIL %s is not empty\n' % os.path.abspath(tmp)))
            self.assertEqual((os.listdir(tmp), self.folders), (['mine.pdf'], []))


class ScriptTest(unittest.TestCase):
    """The script and what reads its lines belong together."""

    @classmethod
    def setUpClass(cls):
        with open(pc.SCRIPT, encoding='ascii') as f:
            cls.script = f.read()

    def test_nothing_is_printed_with_another_printer(self):
        for handler, first in (('runJob', '   do pSets\n   checkPrinter\n'),
                               ('runStatements', '   put the result into tResult\n   checkPrinter\n')):
            body = r'\n(?:private )?command %s\b.*?\nend %s\n' % (handler, handler)
            self.assertIn(first, re.search(body, self.script, re.DOTALL).group())
        self.assertEqual(set(re.findall(r'set the printerName to (.*)', self.script)), {'sPrinter'})
        # what is not for a file is for the one printer that may get it, before anything is printed
        body = self.script[self.script.index('private command runJob'):]
        self.assertLess(body.index('or the printerName is not sQueue then throw'), body.index('open printing'))

    def test_the_script_knows_what_it_is_told(self):
        for name in ('OUT', 'PRINTER', 'MORE', 'QUEUE'):
            self.assertIn('$OXT_PRINT_CHECK_' + name, self.script)
        self.assertIn('\ncommand printCards pFirst, pLast\n', self.script)
        self.assertIn('\ncommand tell pWhat\n', self.script)
        self.assertIn('\ncommand waitForCheck\n   wait until there is a file (sOut & "/go on") ', self.script)
        for word in ('WORD', 'JOB', 'OPEN', 'ANSWER [', 'DONE', 'ERROR'):
            self.assertIn('logLine "%s"' % word, self.script)
        self.assertIn('to %d, %d, %d, %d\n' % pc.BOX, self.script)
        self.assertIn('stack "Pages" to 60, 60, 500, 500', self.script)

    def test_a_card_fits_on_every_paper_that_is_used(self):
        # (it is 440 points wide and high)
        for what in [x for x in pc.jobs_into_files(1) if x['pages']]:
            (left, top, scale), paper = what['at'], paper_of(what)
            margins = [int(x) for x in settings_of(what)['printMargins'].split(',')]
            self.assertLessEqual(left + 440 * scale, paper[0] - margins[2], what['name'])
            self.assertLessEqual(top + 440 * scale, paper[1] - margins[3], what['name'])


if __name__ == '__main__':
    unittest.main()
