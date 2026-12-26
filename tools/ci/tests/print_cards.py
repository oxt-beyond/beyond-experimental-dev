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

"""What tools/ci/print-check.livecodescript writes and prints when all is well, for the
tests of the checks that run it (windows_print_check.py and mac_print_check.py).
"""

import re

from print_check import AT, BOX, TITLE

# The words of the first card: in three fonts, each in three sizes, seven words, as
# (size, place, word, where it begins). A letter is half as wide as the size
WORDS, LINE = [], 40
for _ in range(3):
    for SIZE in (9, 12, 18):
        LINE += SIZE + 4
        LEFT = 8
        for WORD in 'Quick Arias %d waving over 0123456789 fi'.replace('%d', str(SIZE)).split():
            RIGHT = LEFT + len(WORD) * SIZE / 2
            WORDS.append((SIZE, (round(LEFT), LINE - SIZE, round(RIGHT), LINE + 3), WORD, LEFT))
            LEFT = RIGHT + SIZE / 2


def card(number, draw, at=AT, colours=True, words=(), larger=1, along=0):
    """What a card of the script draws on a page. draw: what draws a text and a box
    (printed_pdf.py). larger: how much larger its words are than they should be; along:
    how far they are to the right."""
    (text, box), (left, top, scale), (a, b, c, d) = draw, at, BOX
    red, blue = ('1.0 0.0 0.0', '0.0 0.0 1.0') if colours else ('0.3 0.3 0.3', '0.1 0.1 0.1')
    drawing = text(left + 8 * scale, top + 30 * scale, 24 * scale, 'Page %d' % number)
    for size, (_, _, _, bottom), word, x in words:
        drawing += text(left + (x + along) * scale, top + (bottom - 3) * scale, size * scale * larger, word,
                        colour=blue if word == 'over' else '0.0 0.0 0.0')
    return drawing + box(left + a * scale, top + b * scale, left + c * scale, top + d * scale, red)


def settings_of(what):
    """What the script has set for a job, as a printer keeps it: from the statements of
    the job alone, not from what the check expects."""
    is_set = {'printPaperSize': '612,792', 'printPaperOrientation': 'portrait', 'printMargins': '72,72,72,72',
              'printCopies': '1', 'printCollate': 'true', 'printColors': 'true', 'printRanges': 'all'}
    for name, value in re.findall(r'set the (\w+) to ([^;]*)', what['sets']):
        if name in is_set:
            is_set[name] = value.strip(' "').replace(', ', ',')
    return is_set


def paper_of(what):
    """The paper of a job, as it lies there."""
    is_set = settings_of(what)
    width, height = (int(x) for x in is_set['printPaperSize'].split(','))
    return (width, height) if 'portrait' in is_set['printPaperOrientation'] else (height, width)


def pages_of(what, draw, **changes):
    """(the pages, for one of printed_pdf.py's files; its title) of a job, as they
    should be or with changes: 'cards', 'paper', 'title', 'at', 'colours', and those of a
    card's words. draw: what draws on a page of a height, as card() wants it."""
    more = dict({'at': what['at'], 'colours': what.get('colours', True), 'words': WORDS}, **changes)
    cards, paper = more.pop('cards', what['pages']), more.pop('paper', paper_of(what))
    title = more.pop('title', TITLE % what['name'])
    return [paper + (card(x, draw(paper[1]), **more),) for x in cards], title


def lines_of(jobs, steps, printer):
    """What the script writes. printer: the one that it prints with if a job names no
    other."""
    lines = ['WORD %d|%d,%d,%d,%d|%s' % ((x[0],) + x[1] + (x[2],)) for x in WORDS]
    for what in jobs:
        is_set = ('%(printPaperSize)s %(printPaperOrientation)s|%(printMargins)s|%(printCopies)s %(printCollate)s|'
                  '%(printColors)s|%(printRanges)s' % settings_of(what))
        name = ([printer] + re.findall('set the printerName to "(.*?)"', what['sets']))[-1]
        output = ['"/%s.pdf"' % what['name']] + re.findall('set the printerOutput to ([^;]*)', what['sets'])
        output = re.sub('^.*"/(.*)"$', r'file:\1', output[-1]).strip('"')
        lines.append('JOB %s|%s|%s|%s|%s' % (what['name'], what['results'], is_set, output, name))
    for _, title, _, _, expected in steps:
        any_text = '72,72,72,72|1 true' if '|*|1' in expected else '1 false'
        lines += ['OPEN ' + title, 'ANSWER ' + expected.replace('*', any_text)]
    return lines + ['DONE']
