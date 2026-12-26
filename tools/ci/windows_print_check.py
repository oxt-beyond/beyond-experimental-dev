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

"""Check on Windows that a script prints what it has set, and that the print
dialogs start with that and give it what is chosen in them.

  python3 tools/ci/windows_print_check.py --engine FILE [--out DIR] [--more-printers]

--engine is a standalone engine: a build output's standalone-community.exe, or a
package's Standalone.exe.

It prints with "Microsoft Print to PDF", which every Windows has, into files, and
never with another printer. Then it reads the pages:

  * JOBS: which cards are on them, in what order and where; the paper and its
    direction; two copies, some of the pages, the title;
  * each word of a card is on the paper where the field has it, and as large as
    the textSize says, in seven fonts and three sizes. It was up to 12% wider or
    narrower than on the screen, so that the parts of a line ran into each other.

--more-printers adds two printers for as long as the check runs, and prints into
files with them too: one like that with Polish and Chinese letters in its name, and
one with another driver of Windows' own, which can print without colours, and the
copies of a page one after the other. It is for a machine of the builds: only an
administrator can add one.

"answer printer" and "answer page setup" open Windows' own dialogs. STEPS has
what is clicked in each, as somebody would, and what the script has after it, and
settings that were saved, by LiveCode 6 too.

The engine runs tools/ci/windows-print-check.livecodescript, which says what it
writes; all of it is left in --out (a folder that must be empty or not there), or
is gone afterwards without it. The dialogs need a desktop. drawing_diff.py's
--printer compares what two engines print.

Exit status 0 when every check passed, 1 otherwise.
"""

import argparse
import base64
import ctypes
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from drawing_diff import WORD, lc_path, placed, read_pdf, string_bytes, wait_for_file  # noqa: E402

SCRIPT = os.path.join(HERE, 'windows-print-check.livecodescript')
PRINTER = 'Microsoft Print to PDF'
# With --more-printers: a name with letters that native text has not, and a printer
# whose driver has settings that PRINTER has not, and writes PostScript
SECOND, POSTSCRIPT = '\u0141\u00f3d\u017a \u4e2d\u6587', 'OXT print check'
MORE = ((SECOND, 'Microsoft Print To PDF', 'PORTPROMPT:'), (POSTSCRIPT, 'MS Publisher Color Printer', 'FILE:'))
# The red box of the script's cards, and where a card is on the paper: its left
# and top, and its scale
BOX = (330, 5, 430, 30)
AT = (72, 72, 1)


def saved_settings(mode):
    """The printerSettings with what Windows calls a DEVMODE, as the engine makes
    them (MCDictionary::Pickle), as a part of a script. The printer's name ends with
    a null character, as in those of LiveCode 6."""
    parts = b''
    for key, value in ((b'NMEA', PRINTER.encode() + b'\0'), (b'W32A', mode)):
        parts += key + struct.pack('>I', len(value)) + value + bytes(-len(value) % 4)
    data = b'QDCT' + struct.pack('>II', 12 + len(parts), zlib.adler32(parts)) + parts
    return 'base64Decode("%s")' % base64.b64encode(data).decode()


# As LiveCode 6 and those before it saved them, with a byte for each letter of the
# two names: landscape, on A4 (9), three copies, without colours (1), page by page
OLD_MODE = struct.pack('<32s4HI13h32sH13I', PRINTER.encode(), 0x401, 0, 156, 0, 1 | 2 | 0x100 | 0x800 | 0x8000,
                       2, 9, 0, 0, 0, 3, 0, 0, 1, 0, 0, 0, 0, b'A4', 0, *[0] * 13)


def job(name, pages, sets='', prints='printCards 1, 1', at=AT, results=',,', has='', kind='.pdf'):
    """A print job: its name; the cards on its pages, or None when it makes no
    file; what the script sets before it; what it prints; where the card is on the
    paper; the results of opening, printing and closing; what is set then (the
    script's whatIsSet), or a part of it; the end of its file's name."""
    return {'name': name, 'pages': pages, 'sets': sets, 'prints': prints, 'at': at, 'results': results, 'has': has,
            'kind': kind}


def postscript_job(name, sets, has, copies=1, colours=True, **more):
    """One with the printer POSTSCRIPT; also: how many times the printer is told to
    print each page, and whether they are in colour."""
    sets = ('set the printerName to "%s"; %s; set the printerOutput to "file:" & $OXT_PRINT_CHECK_OUT & "/%s.ps"' %
            (POSTSCRIPT, sets, name))
    return dict(job(name, has=has + '|all|file:%s.ps|%s' % (name, POSTSCRIPT), sets=sets, kind='.ps', **more),
                copies=copies, colours=colours)


ALL = 'printCards 1, 4'
# (The printer of Windows Server 2022 leaves the first byte of a letter out of the
# title, and this one is a B then. From native text it is a question mark.)
TITLE, TITLE_THERE = 'The title of %s \u0142', 'The title of %s B'
A4 = 'set the printPaperSize to 595, 842; '
JOBS = (
    job('one card', [1], has=' portrait|72,72,72,72|1 true|true|all|file:one card.pdf'),
    job('four pages', [1, 2, 3, 4], prints=ALL),
    job('A4', [1], A4, has='595,842 portrait'),
    job('A4 landscape', [1], A4 + 'set the printPaperOrientation to "landscape"', has='595,842 landscape'),
    job('landscape turned', [1], 'set the printPaperOrientation to "reverse landscape"', has=' reverse landscape'),
    job('two copies', [1, 2, 3, 4, 1, 2, 3, 4], 'set the printCopies to 2', ALL, has='|2 true|'),
    job('some pages', [2, 3], 'set the printRanges to "2-3"', ALL, has='|2-3|'),
    job('pages apart', [1, 4], 'set the printRanges to "1,4"', ALL, has='|1,4|'),
    job('margins', [1], 'set the printMargins to 100, 20, 30, 40', at=(100, 20, 1), has='|100,20,30,40|'),
    job('half as large', [1], 'set the printScale to 0.5', at=(72, 72, 0.5)),
    job('into a place', [1], prints='print card 1 of stack "Pages" into 100, 120, 320, 340', at=(100, 120, 0.5)),
    job('settings put back', [1, 1], A4 + 'set the printCopies to 2; '
        'get the printerSettings; reset printing; set the printerSettings to it; '
        'set the printerOutput to "file:" & $OXT_PRINT_CHECK_OUT & "/settings put back.pdf"; '
        'set the printTitle to "The title of settings put back" && numToCodepoint(322)',
        has='595,842 portrait|72,72,72,72|2 true|'),
    job('nothing', None, prints=''),
    job('cancelled', None, prints='print card 1 of stack "Pages"; cancel printing', results=',Cancel,Cancel'),
    job('no such folder', None, 'set the printerOutput to "file:" & $OXT_PRINT_CHECK_OUT & "/none/x.pdf"',
        results='printing failed,printing failed,printing failed'),
)
# With --more-printers. The settings of the first have its name, and find it again
MORE_JOBS = (
    job('another name', [1], 'set the printerName to "%s"; get the printerSettings; reset printing; '
        'set the printerSettings to it; set the printTitle to "The title of another name" && numToCodepoint(322); '
        'set the printerOutput to "file:" & $OXT_PRINT_CHECK_OUT & "/another name.pdf"' % SECOND,
        has='|file:another name.pdf|' + SECOND),
    postscript_job('in colour', 'set the printColors to true', '|1 true|true', pages=[1]),
    postscript_job('without colours', 'set the printColors to false', '|1 true|false', pages=[1], colours=False),
    postscript_job('copies together', 'set the printCopies to 2', '|2 true|true', pages=[1, 2, 3, 4] * 2, prints=ALL),
    postscript_job('copies apart', 'set the printCopies to 2; set the printCollate to false', '|2 false|true', copies=2,
                   pages=[1, 2, 3, 4], prints=ALL),
)

# Then what the script does without printing, one after the other: what it is about;
# the title of the dialog that opens, if one does; the statements; what is clicked in
# the dialog, or written into a field, by the numbers that the controls have in it;
# the result, and what is set then. In the print dialog 1 is Print, 2 Cancel, 1002
# "Print to file", 1056 "All", 1057 "Selection", 1058 "Current Page" and 1059 "Pages"
# with its field 1152. In the page setup 1 is OK, 2 Cancel, 1056 and 1057 the two
# directions. (The copies are not looked at: with a printer that has none of its own,
# as this one, Windows gives one copy back. Nor is what this printer has no setting
# for: it prints in colour, with the copies together, whatever is asked of it, and
# Windows says so.)
START = 'reset printing; set the printerName to "%s"; ' % PRINTER + A4
SHEET = '595,842 landscape|72,72,72,72|*|true|'
STEPS = (
    ('settings that LiveCode 6 has saved', '', 'set the printerSettings to ' + saved_settings(OLD_MODE), (),
     '[] 595,842 landscape|*|3 *'),
    ('broken settings are refused', '', START + 'set the printerSettings to ' + saved_settings(b'broken' * 40), (),
     '[unknown printer] 595,842 portrait|*|1 true|true|all|device'),
    ('the print dialog starts with the pages that the script has set', 'Print',
     START + 'set the printPaperOrientation to "landscape"; set the printRanges to "2-3"; answer printer', (1,),
     '[] ' + SHEET + '2-3|device'),
    ('"All" in the print dialog', 'Print', 'answer printer', (1056, 1), '[] ' + SHEET + 'all|device'),
    ('some pages in it', 'Print', 'answer printer', (1059, (1152, '1,3-4'), 1), '[] ' + SHEET + '1,3-4|device'),
    ('"Current Page" in it', 'Print', 'answer printer', (1058, 1), '[] ' + SHEET + 'current|device'),
    ('"Selection" in it', 'Print', 'answer printer', (1057, 1), '[] ' + SHEET + 'selection|device'),
    ('it starts with that, and keeps it', 'Print', 'answer printer', (1,), '[] ' + SHEET + 'selection|device'),
    ('"Print to file" in it', 'Print', 'answer printer', (1056, 1002, 1), '[] ' + SHEET + 'all|file:'),
    ('the file that the script has named stays', 'Print',
     'set the printerOutput to "file:" & $OXT_PRINT_CHECK_OUT & "/named.pdf"; answer printer', (1,),
     '[] ' + SHEET + 'all|file:named.pdf'),
    ('Cancel in the print dialog changes nothing', 'Print', 'set the printerOutput to "device"; answer printer', (1057, 2),
     '[Cancel] ' + SHEET + 'all|device'),
    ('the page setup starts with what the script has set', 'Page Setup', 'answer page setup', (1,),
     '[] ' + SHEET + 'all|device'),
    ('the direction chosen in the page setup', 'Page Setup', 'answer page setup', (1056, 1),
     '[] 595,842 portrait|72,72,72,72|*|true|all|device'),
    ('Cancel in the page setup changes nothing', 'Page Setup', 'answer page setup', (1057, 2),
     '[Cancel] 595,842 portrait|72,72,72,72|*|true|all|device'),
)


def log(msg=''):
    print(msg, flush=True)


# ---------------------------------------------------------- what is on a page

def fonts_of(objects, number):
    """The fonts of a page by their names: which letter each glyph is, and how
    wide, in sizes."""
    fonts = {}
    for name, font in re.findall(rb'/(F\d+) (\d+) 0 R', objects[number][0]):
        says = objects[int(font)][0]
        letters = {}
        cmap = objects[int(re.search(rb'/ToUnicode (\d+) 0 R', says).group(1))][1]
        for part in re.findall(rb'beginbfchar(.*?)endbfchar', cmap, re.DOTALL):
            for glyph, letter in re.findall(rb'<(\w+)>\s*<(\w+)>', part):
                letters[int(glyph, 16)] = bytes.fromhex(letter.decode()).decode('utf-16-be')
        numbers = [float(x) for x in re.findall(rb'-?[\d.]+', objects[int(re.search(rb'/W (\d+) 0 R', says).group(1))][0])]
        widths = {}
        for first, last, width in zip(numbers[::3], numbers[1::3], numbers[2::3]):
            widths.update((glyph, width / 1000) for glyph in range(int(first), int(last) + 1))
        fonts[name] = letters, widths
    return fonts


def read_pages(data):
    """(title, pages) of a file from "Microsoft Print to PDF". A page is a dict:
    'paper', its width and height; 'letters', a list of (letter, left, right,
    line, size); 'boxes', the shapes that are filled, as (colour, left, top,
    right, bottom); 'colours', every colour that is set. All in points, from the
    top left of the paper."""
    objects = read_pdf(data)
    title, pages = '', []
    for says, _ in objects.values():
        found = re.search(rb'/Title \(((?:[^()\\]|\\.)*)\)', says, re.DOTALL)
        if found:
            title = string_bytes(b'(' + found.group(1) + b')')
            title = title[2:].decode('utf-16-be') if title[:2] == b'\xfe\xff' else title.decode('latin-1')
    kids = next(says for says, _ in objects.values() if b'/Kids' in says)
    for number in re.findall(rb'(\d+) 0 R', re.search(rb'/Kids \[([^]]*)\]', kids).group(1)):
        says = objects[int(number)][0]
        _, _, width, height = [float(x) for x in re.search(rb'/MediaBox \[([^]]*)\]', says).group(1).split()]
        fonts = fonts_of(objects, int(re.search(rb'/Resources (\d+) 0 R', says).group(1)))
        page = {'paper': (width, height), 'letters': [], 'boxes': [], 'colours': set()}
        for part in re.findall(rb'(\d+) 0 R', re.search(rb'/Contents (\[[^]]*\]|\d+ 0 R)', says).group(1)):
            read_drawing(page, objects[int(part)][1], fonts, height)
        pages.append(page)
    return title, pages


def read_drawing(page, drawing, fonts, height):
    """Adds what a page's drawing paints to the page (read_pages)."""
    state, stack, words, corners = {'in': (1, 0, 0, 1, 0, 0), 'rg': (0, 0, 0)}, [], [], []
    for word in WORD.findall(drawing):
        if word[:1] in b'(<[]/+-.0123456789':
            words.append(word)
            continue
        numbers = [float(x) for x in words if x[:1] not in b'(<[]/'] if word not in (b'TJ', b'Tj') else []
        if word == b'q':
            stack.append(dict(state))
        elif word == b'Q':
            state = stack.pop()
        elif word == b'cm':
            state['in'] = placed(numbers, state['in'])
        elif word in (b'rg', b'RG'):
            page['colours'].add(tuple(numbers))
            state[word.decode()] = tuple(numbers)
        elif word in (b'm', b'l', b'c'):
            corners += [placed((1, 0, 0, 1, x, y), state['in'])[4:] for x, y in zip(numbers[::2], numbers[1::2])]
        elif word in (b'f', b'f*', b'n', b'S'):
            if word[:1] == b'f' and corners:
                across, down = [x for x, _ in corners], [height - y for _, y in corners]
                page['boxes'].append((state['rg'], min(across), min(down), max(across), max(down)))
            corners = []
        elif word == b'BT':
            at = line = (1, 0, 0, 1, 0, 0)
        elif word in (b'Tm', b'TD', b'Td'):
            at = line = tuple(numbers) if word == b'Tm' else placed([1, 0, 0, 1] + numbers, line)
        elif word == b'Tf':
            (letters, widths), size = fonts[words[0][1:]], numbers[-1]
        elif word in (b'TJ', b'Tj'):
            for x in words:
                if x[:1] in b'(<':
                    x = string_bytes(x)
                    for glyph in (int.from_bytes(x[i:i + 2], 'big') for i in range(0, len(x), 2)):
                        left = placed(at, state['in'])
                        at = placed((1, 0, 0, 1, widths[glyph] * size, 0), at)
                        page['letters'].append((letters.get(glyph, '?'), left[4], placed(at, state['in'])[4],
                                                height - left[5], abs(left[3]) * size))
                elif x[:1] not in b'[]':
                    at = placed((1, 0, 0, 1, -float(x) * size / 1000, 0), at)
        words = []


# ------------------------------------------------------------------- verdicts

def near(a, b, by):
    return all(abs(x - y) <= by for x, y in zip(a, b))


def card_of(page, at):
    """The number of the card that is on a page, or 0: from its first line."""
    left, top, scale = at
    text = ''.join(x[0] for x in page['letters'] if top <= x[3] < top + 40 * scale and x[1] >= left)
    found = re.match(r'Page (\d)$', text.strip())
    return int(found.group(1)) if found else 0


def words_of(lines):
    """The WORD lines, as (size, (left, top, right, bottom), word)."""
    found = [re.match(r'WORD (\d+)\|([\d,-]+)\|(.*)$', line) for line in lines]
    return [(int(x.group(1)), tuple(int(y) for y in x.group(2).split(',')), x.group(3)) for x in found if x]


def words_in_place(page, words, at):
    """What is wrong with the words of a card on a page: a list of texts. In the
    place of each on the paper are its letters and no other's, and they are as
    large as the textSize says."""
    left, top, scale = at
    wrong = []
    for size, place, word in words:
        a, b, c, d = left + place[0] * scale, top + place[1] * scale, left + place[2] * scale, top + place[3] * scale
        letters = [x for x in page['letters'] if b < x[3] < d and a < (x[1] + x[2]) / 2 < c and x[0] != ' ']
        text = ''.join(x[0] for x in letters)
        sizes = sorted({round(x[4], 1) for x in letters})
        if text != word:
            wrong.append('"%s" is where "%s" (%d points) should be' % (text, word, size))
        elif [x for x in sizes if abs(x - size * scale) > 0.1]:
            wrong.append('"%s" is of %s points, not %g' % (word, sizes, size * scale))
        elif letters[0][1] < a - 1.5 or letters[-1][2] > c + 1.5:
            wrong.append('"%s" is from %.1f to %.1f, not from %.1f to %.1f' % (word, letters[0][1], letters[-1][2], a, c))
    return wrong


def judge_job(what, line, data, words):
    """The checks of a job, as (ok, what, detail). line: the script's of it, or
    None; data: the file, or None; words: words_of the script's lines."""
    name = what['name']
    if line is None:
        return [(False, name, 'it was not printed')]
    results, has = line[len('JOB ') + len(name) + 1:].split('|', 1)
    said = 'its results are "%s", and what is set is %s' % (results, has)
    if results != what['results'] or what['has'] not in has:
        return [(False, name, said + ', not "%s" and %s' % (what['results'], what['has']))]
    if data is None or what['pages'] is None:
        return [((data is None) == (what['pages'] is None), name, 'there is %s file' % ('no' if data is None else 'a'))]
    if what['kind'] == '.ps':
        return [judge_postscript(what, data)]
    try:
        title, pages = read_pages(data)
    except (ValueError, LookupError, AttributeError, StopIteration) as e:
        return [(False, name, 'its file could not be read: %r' % e)]
    wrong, at = [], what['at']
    paper = re.match(r'(\d+),(\d+) (.*?)\|', has).groups()
    paper = [int(x) for x in (paper[:2] if 'portrait' in paper[2] else paper[1::-1])]
    cards = [card_of(page, at) for page in pages]
    if cards != what['pages']:
        wrong.append('the cards on its pages are %s, not %s' % (cards, what['pages']))
    if title not in (TITLE % name, TITLE_THERE % name):
        wrong.append('its title is "%s"' % title)
    box = tuple(at[i % 2] + BOX[i] * at[2] for i in range(4))
    for i, page in enumerate(pages, 1):
        if not near(page['paper'], paper, 1):
            wrong.append('page %d is of %s points, not %s' % (i, page['paper'], paper))
        colours = [x for x in page['colours'] if max(x) - min(x) > 0.01]
        if not colours:
            wrong.append('page %d has no colour' % i)
        if not [x for x in page['boxes'] if near(x[1:], box, 1)]:
            wrong.append('page %d has no box at %s, but %s' % (i, box, page['boxes'][-3:]))
    return [(not wrong, name, '; '.join(wrong)[:1500])] + ([] if name != JOBS[0]['name'] or wrong else [
        (not x and len(words) > 60, 'each word is where the field has it, and as large',
         '%d of %d are not: %s' % (len(x), len(words), '; '.join(x)[:1500])) for x in [words_in_place(pages[0], words, at)]])


def judge_postscript(what, data):
    """The check of a file in PostScript: its pages, how many times each of them is
    asked for, and their colours. The driver writes "1 0 0 1 scol" for a colour and
    "0.3 0 scol" for a grey."""
    pages = ('\n' + data.decode('latin-1')).split('\n%%Page: ')
    copies = re.search(r'NumCopies (\d+)', pages[0])
    wrong = []
    if (len(pages) - 1, int(copies.group(1)) if copies else 1) != (len(what['pages']), what['copies']):
        wrong.append('it has %d pages, and %s copies of each' % (len(pages) - 1, copies.group(1) if copies else 'no'))
    number = r'(\d*\.?\d+)'
    for i, page in enumerate(pages[1:], 1):
        colours = {tuple(float(x) for x in found) for found in re.findall(' '.join([number] * 3) + r' 1 scol\b', page)}
        colours = {x for x in colours if max(x) - min(x) > 0.01}
        greys = {float(x) for x in re.findall(number + r' 0 scol\b', page)} - {0, 1}
        if ((1, 0, 0) not in colours) if what['colours'] else (colours or not greys):
            wrong.append('page %d has the colours %s and the greys %s' % (i, sorted(colours), sorted(greys)))
    return not wrong, what['name'], '; '.join(wrong)[:1500]


def matches(got, expected):
    """Whether an answer is what is expected, whose "*" stands for any text."""
    return re.fullmatch('.*'.join(re.escape(x) for x in expected.split('*')), got) is not None


def judge(lines, files, jobs=JOBS):
    """The checks of a run, as (ok, what, detail): lines are those of the script,
    files a dict of a job's name to what is in its file."""
    words, results = words_of(lines), []
    for what in jobs:
        line = next((x for x in lines if x.startswith('JOB %s|' % what['name'])), None)
        results += judge_job(what, line, files.get(what['name']), words)
    answers = [x[len('ANSWER '):] for x in lines if x.startswith('ANSWER ')]
    for i, (what, _, _, _, expected) in enumerate(STEPS):
        got = answers[i] if i < len(answers) else 'not answered'
        results.append((matches(got, expected), what, 'it is %s, not %s' % (got, expected)))
    ended = [x for x in lines if x.startswith(('DONE', 'ERROR'))]
    results.append((ended == ['DONE'], 'the script ran to its end', '%s after %s' % (ended or 'it ended', lines[-1:])))
    return results


# ------------------------------------------------------------------- dialogs

BM_CLICK, WM_SETTEXT, SMTO_ABORTIFHUNG = 0xF5, 0x0C, 2


class Windows:
    """The windows of the desktop that the check runs on."""

    def __init__(self):
        from ctypes import wintypes
        self.user32 = user32 = ctypes.WinDLL('user32', use_last_error=True)
        self.callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
        self.process_id = wintypes.DWORD
        user32.EnumWindows.argtypes = [self.callback, wintypes.LPARAM]
        user32.GetDlgItem.argtypes, user32.GetDlgItem.restype = [wintypes.HWND, ctypes.c_int], wintypes.HWND
        user32.EnumChildWindows.argtypes = [wintypes.HWND, self.callback, wintypes.LPARAM]
        for name in ('GetDlgCtrlID', 'IsWindowVisible', 'IsWindowEnabled'):
            getattr(user32, name).argtypes = [wintypes.HWND]
        user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
        user32.GetWindowTextW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        user32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
        user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
        user32.SendMessageTimeoutW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, ctypes.c_void_p,
                                               wintypes.UINT, wintypes.UINT, ctypes.POINTER(ctypes.c_size_t)]

    def dialog(self, process, title):
        """The dialog of a process with this title, or None."""
        found = []

        def look(window, _):
            owner, text, kind = self.process_id(), ctypes.create_unicode_buffer(100), ctypes.create_unicode_buffer(100)
            self.user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
            if owner.value == process and self.user32.IsWindowVisible(window):
                self.user32.GetWindowTextW(window, text, 100)
                self.user32.GetClassNameW(window, kind, 100)
                if (kind.value, text.value) == ('#32770', title):
                    found.append(window)
            return True
        self.user32.EnumWindows(self.callback(look), 0)
        return found[0] if found else None

    def control(self, dialog, number):
        """A control of a dialog, or of the page in it, by its number, that can be
        used, or None. (1 is also the number of the list of the printers.)"""
        found = []

        def look(window, _):
            if (self.user32.GetDlgCtrlID(window) == number and self.user32.IsWindowVisible(window) and
                    self.user32.IsWindowEnabled(window)):
                kind = ctypes.create_unicode_buffer(100)
                self.user32.GetClassNameW(window, kind, 100)
                if kind.value in ('Button', 'Edit'):
                    found.append(window)
            return True
        self.user32.EnumChildWindows(dialog, self.callback(look), 0)
        return found[0] if found else None

    def use(self, dialog, action):
        """Clicks a control, or writes a text into it: (number, text)."""
        number, text = action if isinstance(action, tuple) else (action, None)
        control = self.control(dialog, number)
        if control is None:
            return False
        if number in (1, 2):
            # (the dialog closes: what clicks does not wait for that)
            self.user32.PostMessageW(control, BM_CLICK, 0, 0)
        else:
            text = text and ctypes.create_unicode_buffer(text)
            self.user32.SendMessageTimeoutW(control, WM_SETTEXT if text else BM_CLICK, 0, text, SMTO_ABORTIFHUNG, 5000,
                                            ctypes.byref(ctypes.c_size_t()))
        return True


def read_lines(path):
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            return f.read().split('\n')[:-1]
    except OSError:
        return []


def answer_dialogs(proc, lines_file, windows, seconds=240):
    """Answers the dialogs of the script as they open, until it ends. A dialog
    that does not come, or a control that is not in it, ends the script."""
    answered, end = 0, time.time() + seconds
    while time.time() < end and proc.poll() is None:
        opened = sum(x.startswith('OPEN') for x in read_lines(lines_file))
        if opened > answered:
            what, title, _, actions, _ = STEPS[answered]
            answered += 1
            if not title:
                continue
            until, dialog = time.time() + 20, None
            while time.time() < until and proc.poll() is None and dialog is None:
                time.sleep(0.1)
                dialog = windows.dialog(proc.pid, title)
            # (the print dialog finds out about the printer when it is there already)
            time.sleep(1)
            for action in actions:
                if dialog is None or not windows.use(dialog, action):
                    raise RuntimeError('%s: %s' % (what, 'no dialog "%s" opened' % title if dialog is None else
                                                   'the dialog has no %s to use' % (action,)))
                time.sleep(0.2)
        time.sleep(0.1)
    if proc.poll() is None:
        raise RuntimeError('the script did not end in %d seconds' % seconds)


# ----------------------------------------------------------------------- run

def steps(jobs=JOBS):
    """The script's steps.txt."""
    return '\n'.join(['JOB|%(name)s|%(sets)s|%(prints)s' % x for x in jobs] +
                     ['DO|%s|%s' % (title, does) for _, title, does, _, _ in STEPS]) + '\n'


def powershell(commands):
    subprocess.run(['powershell', '-NoProfile', '-NonInteractive', '-Command',
                    '; '.join(["$ErrorActionPreference = 'Stop'"] + commands)], check=True, timeout=120)


def add_printers():
    # (the drivers come with Windows; that of PRINTER is there already)
    powershell([x for name, driver, port in MORE for x in (
        "Add-PrinterDriver -Name '%s'" % driver,
        "Add-Printer -Name '%s' -DriverName '%s' -PortName '%s'" % (name, driver, port))])


def remove_printers():
    powershell(["Get-Printer | Where-Object Name -in %s | Remove-Printer" % ', '.join("'%s'" % x[0] for x in MORE)])


def run(engine, out, jobs=JOBS):
    with open(os.path.join(out, 'steps.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(steps(jobs))
    lines_file = os.path.join(out, 'log.txt')
    env = dict(os.environ, OXT_PRINT_CHECK_OUT=lc_path(out), OXT_PRINT_CHECK_PRINTER=PRINTER,
               OXT_PRINT_CHECK_MORE='|'.join(x[0] for x in MORE) if len(jobs) > len(JOBS) else '')
    failed = []
    with open(os.path.join(out, 'engine-output.txt'), 'wb') as said:
        proc = subprocess.Popen([engine, lc_path(SCRIPT)], cwd=out, env=env, stdout=said, stderr=subprocess.STDOUT)
        try:
            answer_dialogs(proc, lines_file, Windows())
        except RuntimeError as e:
            failed.append((False, 'the run', str(e)))
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()
    # (Windows writes a file after the job was closed)
    files, lines, until = {}, read_lines(lines_file), time.time() + 60
    for what in jobs:
        path = os.path.join(out, what['name'] + what['kind'])
        if what['pages'] is not None and any(x.startswith('JOB %s|' % what['name']) for x in lines):
            wait_for_file(path, max(1, until - time.time()))
        if os.path.isfile(path):
            with open(path, 'rb') as f:
                files[what['name']] = f.read()
    return failed + judge(lines, files, jobs)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--engine', required=True, help='the standalone engine to run')
    ap.add_argument('--out', help='the folder for what it prints and writes')
    ap.add_argument('--more-printers', action='store_true',
                    help='print with two more printers too, which are added for that and removed again')
    args = ap.parse_args(argv)
    if sys.platform != 'win32':
        log('This check is for Windows only')
        return 0
    out = os.path.abspath(args.out or tempfile.mkdtemp(prefix='oxt-print-check-'))
    os.makedirs(out, exist_ok=True)
    if os.listdir(out):
        log('FAIL %s is not empty' % out)
        return 1
    try:
        try:
            if args.more_printers:
                add_printers()
            results = run(os.path.abspath(args.engine), out, JOBS + MORE_JOBS * args.more_printers)
        finally:
            if args.more_printers:
                remove_printers()
    finally:
        if not args.out:
            shutil.rmtree(out, ignore_errors=True)
    lines = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
             for ok, what, detail in results]
    failed = [x for x in results if not x[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    log('\n'.join(lines))
    if args.out:
        with open(os.path.join(out, 'results.txt'), 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main())
