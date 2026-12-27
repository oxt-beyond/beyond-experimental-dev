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

"""What the checks of printing on Windows and on a Mac share
(windows_print_check.py and mac_print_check.py).

Both have an engine run tools/ci/print-check.livecodescript, which prints four
cards in many ways and opens the print dialogs. Here is how its steps are written
down, how the PDFs that come out are read, and what is wrong with them.
"""

import os
import re
import shutil
import struct
import subprocess
import tempfile
import time
import unicodedata
from base64 import b64encode

from drawing_diff import lc_path, read_pdf
from pdf_page import Word, string, times, values

SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'print-check.livecodescript')
# The red box of the script's cards, and where a card is on the paper: its left
# and top, and its scale
BOX = (330, 5, 430, 30)
AT = (72, 72, 1)


def log(msg=''):
    print(msg, flush=True)


def job(name, pages, sets='', prints='printCards 1, 1', at=AT, results=',,', has='', **more):
    """A print job: its name; the cards on its pages, or None when it makes no
    file; what the script sets before it; what it prints; where the card is on the
    paper; the results of opening, printing and closing; what is set then (the
    script's whatIsSet), or a part of it; and what one of the checks looks at."""
    what = {'name': name, 'pages': pages, 'sets': sets, 'prints': prints, 'at': at, 'results': results, 'has': has}
    return dict(what, **more)


ALL = 'printCards 1, 4'
A4 = 'set the printPaperSize to 595, 842; '
TITLE = 'The title of %s \u0142'


def into_file(name):
    """What a script sets to print into a file of the check."""
    return 'set the printerOutput to "file:" & $OXT_PRINT_CHECK_OUT & "/%s"' % name


def jobs_into_files(copies):
    """The jobs that both systems print into files. copies: how often the pages are
    in a file when the script asks for two copies. The printer of Windows writes them
    twice; a Mac tells a printer how many are to be made, and a file has them once."""
    return (
        job('one card', [1], has=' portrait|72,72,72,72|1 true|true|all|file:one card.pdf'),
        job('four pages', [1, 2, 3, 4], prints=ALL),
        job('A4', [1], A4, has='595,842 portrait'),
        job('A4 landscape', [1], A4 + 'set the printPaperOrientation to "landscape"', has='595,842 landscape'),
        job('landscape turned', [1], 'set the printPaperOrientation to "reverse landscape"', has=' reverse landscape'),
        job('two copies', [1, 2, 3, 4] * copies, 'set the printCopies to 2', ALL, has='|2 true|'),
        job('some pages', [2, 3], 'set the printRanges to "2-3"', ALL, has='|2-3|'),
        job('pages apart', [1, 4], 'set the printRanges to "1,4"', ALL, has='|1,4|'),
        job('margins', [1], 'set the printMargins to 100, 20, 30, 40', at=(100, 20, 1), has='|100,20,30,40|'),
        job('half as large', [1], 'set the printScale to 0.5', at=(72, 72, 0.5)),
        job('into a place', [1], prints='print card 1 of stack "Pages" into 100, 120, 320, 340', at=(100, 120, 0.5)),
        job('settings put back', [1] * copies,
            A4 + 'set the printCopies to 2; get the printerSettings; reset printing; set the printerSettings to it; '
            'set the printTitle to "The title of settings put back" && numToCodepoint(322); ' +
            into_file('settings put back.pdf'), has='595,842 portrait|72,72,72,72|2 true|'),
        job('nothing', None, prints=''),
        job('cancelled', None, prints='print card 1 of stack "Pages"; cancel printing', results=',Cancel,Cancel'),
        job('no such folder', None, into_file('none/x.pdf'), results='printing failed,printing failed,printing failed'),
    )


def checksum(data):
    """What an engine puts before the settings that it writes (MCDictionary::Checksum).
    That is an Adler-32, but for more than some thousand bytes: the second sum goes
    round at 32 bits then."""
    a, b = 1, 0
    for byte in data:
        a += byte
        b = (b + a) & 0xFFFFFFFF
        if a > 0xFFFFFF00:
            a %= 65521
        if b > 0xFFFFFF00:
            b %= 65521
    return b % 65521 << 16 | a % 65521


def saved_settings(*parts):
    """The printerSettings that hold these parts, (name of four letters, bytes) each,
    as an engine writes them (MCDictionary::Pickle), as a part of a script."""
    data = b''.join(name + struct.pack('>I', len(value)) + value + bytes(-len(value) % 4) for name, value in parts)
    data = b'QDCT' + struct.pack('>II', 12 + len(data), checksum(data)) + data
    return 'base64Decode("%s")' % b64encode(data).decode()


def settings_parts(data):
    """The parts of printerSettings, by their names: what saved_settings made them of."""
    parts, at = {}, 12
    while at + 8 <= len(data):
        size, = struct.unpack_from('>I', data, at + 4)
        parts[data[at:at + 4]] = data[at + 8:at + 8 + size]
        at += 8 + (size + 3) // 4 * 4
    return parts


def steps_text(jobs, steps):
    """The script's steps.txt. steps: what the script does then without printing, one
    after the other: what it is about; the title of the dialog that opens, if one does;
    the statements; what is done in the dialog; the result, and what is set then. Without
    a dialog a function can stand for what is done in it. The check calls that while the
    script waits for it (waitForCheck)."""
    return '\n'.join(['JOB|%(name)s|%(sets)s|%(prints)s' % x for x in jobs] +
                     ['DO|%s|%s' % (title, does) for _, title, does, _, _ in steps]) + '\n'


def asked_when_needed(change, name, does=''):
    """The step of a script that first needs the printer after the check has made another
    one the default printer: it finds that one, whose name this is. change: what makes it
    that; does: what the script does then, before it says what is set. An engine that asks
    for the default printer as it starts keeps every app waiting for one of the network
    that is asleep. To end what was never begun needs none either: the IDE closes the
    printing before it shows a script's error."""
    return ('the default printer is asked for when a script first needs it', '',
            'close printing; cancel printing; reset printing; waitForCheck; %stell the printerName' % does,
            change, '[%s] *|device' % name)


# ---------------------------------------------------------- what is on a page

def letters_of(cmap):
    """Which text each code of a font is, from its ToUnicode."""
    letters = {}
    for part in re.findall(rb'beginbfchar(.*?)endbfchar', cmap, re.DOTALL):
        for code, text in re.findall(rb'<(\w+)>\s*<(\w+)>', part):
            letters[int(code, 16)] = bytes.fromhex(text.decode()).decode('utf-16-be')
    for part in re.findall(rb'beginbfrange(.*?)endbfrange', cmap, re.DOTALL):
        for first, last, text in re.findall(rb'<(\w+)>\s*<(\w+)>\s*<(\w+)>', part):
            for code in range(int(first, 16), int(last, 16) + 1):
                letters[code] = bytes.fromhex(text.decode()).decode('utf-16-be')[:-1] + chr(
                    int(text[-4:], 16) + code - int(first, 16))
    return letters


def fonts_of(objects, number):
    """The fonts of a page by their names: which text each code is, how wide, in
    sizes, and how many bytes a code has."""
    fonts = {}
    for name, font in re.findall(rb'/([A-Z]+\d+)\s+(\d+)\s+0\s+R', objects[number][0]):
        says = objects[int(font)][0]
        if not re.search(rb'/Type\s*/Font\b', says):
            continue
        cmap = re.search(rb'/ToUnicode\s+(\d+)\s+0\s+R', says)
        letters = letters_of(objects[int(cmap.group(1))][1]) if cmap else {}
        plain = re.search(rb'/FirstChar\s+(\d+).*?/Widths\s*\[([^]]*)\]', says, re.DOTALL)
        if plain:
            first, widths = int(plain.group(1)), [float(x) / 1000 for x in plain.group(2).split()]
            widths = {first + i: width for i, width in enumerate(widths)}
            if b'/MacRomanEncoding' in says:
                letters = {code: bytes([code]).decode('mac_roman') for code in widths}
        else:
            numbers = [float(x) for x in
                       re.findall(rb'-?[\d.]+', objects[int(re.search(rb'/W\s+(\d+)\s+0\s+R', says).group(1))][0])]
            widths = {}
            for first, last, width in zip(numbers[::3], numbers[1::3], numbers[2::3]):
                widths.update((code, width / 1000) for code in range(int(first), int(last) + 1))
        # (a letter that stands for two, "fi", is the two)
        fonts[name.decode()] = ({code: unicodedata.normalize('NFKC', text) for code, text in letters.items()}, widths,
                                1 if plain else 2)
    return fonts


def read_pages(data):
    """(title, pages) of a PDF from "Microsoft Print to PDF" or from macOS. A page is
    a dict: 'paper', its width and height; 'letters', a list of (letter, left,
    right, line, size); 'boxes', the shapes that are filled, as (colour, left, top,
    right, bottom); 'colours', every colour that is set. All in points, from the
    top left of the paper."""
    objects = read_pdf(data)
    title, pages = '', []
    for says, _ in objects.values():
        found = re.search(rb'/Title\s*\(', says)
        if found:
            title, _ = string(says, found.end())
            title = title[2:].decode('utf-16-be') if title[:2] == b'\xfe\xff' else title.decode('latin-1')
    kids = next(says for says, _ in objects.values() if b'/Kids' in says)
    for number in re.findall(rb'(\d+)\s+0\s+R', re.search(rb'/Kids\s*\[([^]]*)\]', kids).group(1)):
        says = objects[int(number)][0]
        _, _, width, height = [float(x) for x in re.search(rb'/MediaBox\s*\[([^]]*)\]', says).group(1).split()]
        fonts = fonts_of(objects, int(re.search(rb'/Resources\s+(\d+)\s+0\s+R', says).group(1)))
        page = {'paper': (width, height), 'letters': [], 'boxes': [], 'colours': set()}
        contents = re.search(rb'/Contents\s*(\[[^]]*\]|\d+\s+0\s+R)', says).group(1)
        for part in re.findall(rb'(\d+)\s+0\s+R', contents):
            read_drawing(page, objects[int(part)][1], fonts, height)
        pages.append(page)
    return title, pages


def read_drawing(page, drawing, fonts, height):
    """Adds what a page's drawing paints to the page (read_pages)."""
    state, stack, words, corners = {'in': (1, 0, 0, 1, 0, 0), 'rg': (0, 0, 0), 'gap': 0}, [], [], []
    for word, _ in values(drawing):
        if not isinstance(word, Word):
            words.append(word)
            continue
        if word == 'q':
            stack.append(dict(state))
        elif word == 'Q':
            state = stack.pop()
        elif word == 'cm':
            state['in'] = times(words, state['in'])
        elif word in ('rg', 'RG', 'sc', 'SC'):
            colour = tuple(words * 3 if len(words) == 1 else words)
            page['colours'].add(colour)
            state[word.replace('sc', 'rg').replace('SC', 'RG')] = colour
        elif word in ('m', 'l', 'c'):
            corners += [times((1, 0, 0, 1, x, y), state['in'])[4:] for x, y in zip(words[::2], words[1::2])]
        elif word == 're':
            x, y, across, up = words
            corners += [times((1, 0, 0, 1) + corner, state['in'])[4:] for corner in ((x, y), (x + across, y + up))]
        elif word in ('f', 'f*', 'n', 'S'):
            if word in ('f', 'f*') and corners:
                across, down = [x for x, _ in corners], [height - y for _, y in corners]
                page['boxes'].append((state['rg'], min(across), min(down), max(across), max(down)))
            corners = []
        elif word == 'BT':
            at = line = (1, 0, 0, 1, 0, 0)
        elif word in ('Tm', 'TD', 'Td'):
            at = line = words if word == 'Tm' else times([1, 0, 0, 1] + words, line)
        elif word == 'Tc':
            state['gap'] = words[0]
        elif word == 'Tf':
            (letters, widths, each), size = fonts[words[0]], words[1]
        elif word in ('TJ', 'Tj'):
            for x in words[0] if word == 'TJ' else words:
                if isinstance(x, bytes):
                    for code in (int.from_bytes(x[i:i + each], 'big') for i in range(0, len(x), each)):
                        left = times(at, state['in'])
                        right = times(times((1, 0, 0, 1, widths[code] * size, 0), at), state['in'])
                        at = times((1, 0, 0, 1, widths[code] * size + state['gap'], 0), at)
                        page['letters'].append((letters.get(code, '?'), left[4], right[4], height - left[5],
                                                abs(left[3]) * size))
                else:
                    at = times((1, 0, 0, 1, -x * size / 1000, 0), at)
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
        a, b, c, d = [(left, top)[i % 2] + place[i] * scale for i in range(4)]
        letters = [x for x in page['letters'] if b < x[3] < d and a < (x[1] + x[2]) / 2 < c and x[0] != ' ']
        text = ''.join(x[0] for x in letters)
        sizes = sorted({round(x[4], 1) for x in letters})
        if text != word:
            wrong.append('"%s" is where "%s" (%d points) should be' % (text, word, size))
        elif [x for x in sizes if abs(x - size * scale) > 0.1]:
            wrong.append('"%s" is of %s points, not %g' % (word, sizes, size * scale))
        elif letters[0][1] < a - 1.5 or letters[-1][2] > c + 1.5:
            wrong.append('"%s" is from %.1f to %.1f, not from %.1f to %.1f' %
                         (word, letters[0][1], letters[-1][2], a, c))
    return wrong


def said_of_job(what, line):
    """(what is set at a job, what is wrong with that and with its results), from
    the script's line of it, or None."""
    if line is None:
        return '', 'it was not printed'
    results, has = line[len('JOB ') + len(what['name']) + 1:].split('|', 1)
    if results == what['results'] and what['has'] in has:
        return has, ''
    return has, ('its results are "%s", and what is set is %s, not "%s" and %s' %
                 (results, has, what['results'], what['has']))


def judge_pages(what, cards, has, data, titles):
    """(pages, wrong): the pages of a job's PDF, and what is wrong with them: a list
    of texts. cards: those that should be on them; has: what was set; titles: what
    the title may be."""
    try:
        title, pages = read_pages(data)
    except (ValueError, LookupError, AttributeError, StopIteration) as e:
        return [], ['its file could not be read: %r' % e]
    wrong, at = [], what['at']
    paper = re.match(r'(\d+),(\d+) (.*?)\|', has).groups()
    paper = [int(x) for x in (paper[:2] if 'portrait' in paper[2] else paper[1::-1])]
    found = [card_of(page, at) for page in pages]
    if found != cards:
        wrong.append('the cards on its pages are %s, not %s' % (found, cards))
    if title not in titles:
        wrong.append('its title is "%s"' % title)
    box = tuple(at[i % 2] + BOX[i] * at[2] for i in range(4))
    for i, page in enumerate(pages, 1):
        if not near(page['paper'], paper, 1):
            wrong.append('page %d is of %s points, not %s' % (i, page['paper'], paper))
        colours = [x for x in page['colours'] if max(x) - min(x) > 0.01]
        if bool(colours) != what.get('colours', True):
            wrong.append('page %d has %s' % (i, 'the colours %s' % sorted(colours) if colours else 'no colour'))
        if not [x for x in page['boxes'] if near(x[1:], box, 1)]:
            wrong.append('page %d has no box at %s, but %s' % (i, box, page['boxes'][-3:]))
    return pages, wrong


def judge_words(page, lines, at=AT):
    """The check that the words of the first card are on a page as they are in the
    field: (ok, what, detail)."""
    words = words_of(lines)
    wrong = words_in_place(page, words, at)
    return (not wrong and len(words) > 60, 'each word is where the field has it, and as large',
            '%d of %d are not: %s' % (len(wrong), len(words), '; '.join(wrong)[:1500]))


def judge_job(what, lines, data, titles=(TITLE,), other=None):
    """The checks of a job that prints into a file, as (ok, what, detail). lines: those
    of the script; data: the file, or None; titles: what its title may be, with "%s" for
    the job's name; other: what looks at the file instead, if it is no PDF."""
    name = what['name']
    has, wrong = said_of_job(what, line_of(lines, what))
    if wrong:
        return [(False, name, wrong)]
    if data is None or what['pages'] is None:
        return [((data is None) == (what['pages'] is None), name, 'there is %s file' % ('no' if data is None else 'a'))]
    if other:
        return [other(what, data)]
    pages, wrong = judge_pages(what, what['pages'], has, data, [x % name for x in titles])
    results = [(not wrong, name, '; '.join(wrong)[:1500])]
    # (the words are looked at once: they are the same in every job)
    return results if wrong or name != 'one card' else results + [judge_words(pages[0], lines)]


def matches(got, expected):
    """Whether an answer is what is expected, whose "*" stands for any text."""
    return re.fullmatch('.*'.join(re.escape(x) for x in expected.split('*')), got) is not None


def judge_steps(lines, steps):
    """The checks of the script's answers, and of its end, as (ok, what, detail)."""
    answers, results = [x[len('ANSWER '):] for x in lines if x.startswith('ANSWER ')], []
    for i, (what, _, _, _, expected) in enumerate(steps):
        got = answers[i] if i < len(answers) else 'not answered'
        results.append((matches(got, expected), what, 'it is %s, not %s' % (got, expected)))
    ended = [x for x in lines if x.startswith(('DONE', 'ERROR'))]
    results.append((ended == ['DONE'], 'the script ran to its end', '%s after %s' % (ended or 'it ended', lines[-1:])))
    return results


def line_of(lines, what):
    """The script's line of a job, or None."""
    return next((x for x in lines if x.startswith('JOB %s|' % what['name'])), None)


# ----------------------------------------------------------------------- run

def read_lines(path):
    """What the script has written up to now, a line each."""
    try:
        with open(path, encoding='utf-8', errors='replace') as f:
            return f.read().split('\n')[:-1]
    except OSError:
        return []


def answer_dialogs(proc, lines_file, desk, steps, seconds=240):
    """Answers the dialogs of the script as they open, until it ends. desk: what finds
    the dialog of a process by its title, and does in it what a step says. A dialog
    that does not come or go, or a control that is not in it, ends the script."""
    answered, end = 0, time.time() + seconds

    def written(word):
        return sum(x.startswith(word) for x in read_lines(lines_file))
    while time.time() < end and proc.poll() is None:
        if written('OPEN') > answered:
            what, title, _, actions, _ = steps[answered]
            answered += 1
            if not title:
                if callable(actions):
                    actions()
                    open(os.path.join(os.path.dirname(lines_file), 'go on'), 'w').close()
                continue
            until, dialog = time.time() + 20, None
            while time.time() < until and proc.poll() is None and dialog is None:
                time.sleep(0.1)
                dialog = desk.dialog(proc.pid, title)
            # (the print dialog finds out about the printer when it is there already)
            time.sleep(desk.pause)
            for action in actions:
                if dialog is None or not desk.use(dialog, action):
                    raise RuntimeError('%s: %s' % (what, 'no dialog "%s" opened' % title if dialog is None else
                                                   'the dialog has no %s to use' % (action,)))
                time.sleep(0.2)
            until = time.time() + 20
            while proc.poll() is None and written('ANSWER') < answered:
                if time.time() > until:
                    raise RuntimeError('%s: the dialog "%s" did not close' % (what, title))
                time.sleep(0.1)
        time.sleep(0.1)
    if proc.poll() is None:
        raise RuntimeError('the script did not end in %d seconds' % seconds)


def run_script(engine, out, jobs, steps, desk, **printers):
    """Has an engine run the script in the folder out: (what is wrong with the run, as
    checks; the lines that it has written). printers: what the script gets to know of
    them, as 'printer', 'more' and 'queue'."""
    with open(os.path.join(out, 'steps.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(steps_text(jobs, steps))
    lines_file = os.path.join(out, 'log.txt')
    env = dict(os.environ, OXT_PRINT_CHECK_OUT=lc_path(out))
    for name in ('printer', 'more', 'queue'):
        env['OXT_PRINT_CHECK_' + name.upper()] = printers.get(name, '')
    failed = []
    with open(os.path.join(out, 'engine-output.txt'), 'wb') as said:
        proc = subprocess.Popen([engine, lc_path(SCRIPT)], cwd=out, env=env, stdout=said, stderr=subprocess.STDOUT)
        try:
            answer_dialogs(proc, lines_file, desk, steps)
        except RuntimeError as e:
            failed.append((False, 'the run', str(e)))
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()
    return failed, read_lines(lines_file)


def check(run, out=None):
    """The status of a check: run(folder) gives its results, which are printed, and
    stay in the folder out, which must be empty or not there. Without one, all of
    it is gone afterwards."""
    folder = os.path.abspath(out or tempfile.mkdtemp(prefix='oxt-print-check-'))
    os.makedirs(folder, exist_ok=True)
    if os.listdir(folder):
        log('FAIL %s is not empty' % folder)
        return 1
    try:
        results = run(folder)
    finally:
        if not out:
            shutil.rmtree(folder, ignore_errors=True)
    lines = ['%s %s%s' % ('PASS' if ok else 'FAIL', what, (': ' + detail) if detail and not ok else '')
             for ok, what, detail in results]
    failed = [x for x in results if not x[0]]
    lines.append('%d of %d checks passed' % (len(results) - len(failed), len(results)))
    log('\n'.join(lines))
    if out:
        with open(os.path.join(folder, 'results.txt'), 'w', encoding='utf-8') as f:
            f.write('\n'.join(lines) + '\n')
    return 1 if failed else 0
