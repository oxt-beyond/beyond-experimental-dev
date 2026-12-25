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

"""The words in the IDE's windows that do not fit, that lie over others or
that can hardly be read: what an eye that goes over some hundred
screenshots misses.

  python3 tools/ci/ui_tour_words.py OUT [--before OUT]

OUT is a folder of tools/ci/ui_tour_more.py, which calls this at the end of
its run and has what is found in its log. With each picture its script
measures the buttons and fields of the window (moreWords in
ui-tour-more.livecodescript, to words.txt): the engine itself says how wide
and how high their words are in that system's fonts. A line for each thing
found:

  WORDS g09-rotate-by: button "Left" is 22 too narrow: Left (Counter Clockwise)

  too narrow, too low   a button's words need more room than it has
  past its side, below  a field's words go on where it ends, and nothing
                        scrolls them
  cut off               the control goes on past the side of its window, or
                        of the group it is in
  over                  the words of two controls are in one place, and
                        both show
  hard to read          next to nothing in the words' place stands out from
                        the colour behind them: white on white, or nearly (a
                        control that is disabled is let off more)

It is a list for a person to look at, and nothing fails for it: a value or
the name of a file may well be longer than its place. Only the words of
buttons and fields are measured: what a widget or a picture writes is not.

With --before, a run of another build on the same system: only what was not
found in that one. Only the Python 3 standard library is used.
"""

import argparse
import collections
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import drawing_diff  # noqa: E402

# The contrast, as WCAG counts it (1 to 21), below which words are hard to
# read: it asks for 4.5, and for a disabled control for nothing
HARD, HARD_DISABLED = 2.6, 1.6

# What the engine puts beside a button's words: a check box or a radio
# button on their left, a menu's arrow on their right, and the frame of
# these styles on both sides
MARK, ARROW, FRAME = 20, 24, 6
FRAMED = 'standard', 'rectangle', 'roundrect', 'shadow'

# How much lower than its words a control may be: the letters that go below
# the line do not reach the end of it
LOWER = 2

# How much of a line must show for its colour to be judged: one at the end of
# a page that goes on is cut there
SHOWN = 8

# What is said of a window whose picture is missing or damaged
UNREAD = 'its picture', 'cannot be read: only the room for its words was looked at', ''


def rect(text):
    left, top, right, bottom = (int(x) for x in text.split(','))
    return left, top, right, bottom


def meet(a, b):
    """The part two boxes share, or None."""
    box = max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3])
    return box if box[2] > box[0] and box[3] > box[1] else None


class Words:
    """A button or a field with words in it: a line of words.txt. Of its
    card, the box card shows in the window."""

    def __init__(self, line, card):
        (self.kind, shows, whole, width, height, where, how, self.name, self.text) = line.split('\t')
        self.rect = rect(whole)
        self.shows = meet(rect(shows), card)
        self.width, self.height = int(float(width)), int(float(height))
        self.where = rect(where) if where else None
        self.how = dict(x.lower().split('=', 1) for x in how.split(';'))

    def has(self, name):
        return self.how.get(name) == 'true'

    def title(self):
        return '%s "%s"' % (self.kind, self.name)

    def box(self):
        """Where on the card its words are, or None: a field says so, and a
        button's follow from how it is drawn."""
        if self.kind == 'field':
            return self.where
        left, top, right, bottom = self.rect
        style, top = self.how['style'], (top + bottom - self.height) // 2
        margin = int(self.how['margins'].split(',')[0])
        if style in ('checkbox', 'radiobutton'):
            left += MARK
        elif self.how['textalign'] == 'right':
            left = right - margin - self.width
        elif self.how['textalign'] == 'left' or self.how['menumode'] == 'combobox':
            left += margin
        else:
            left = (left + right - self.width) // 2
        if self.has('icon'):
            top = bottom - self.height
        # (a few points more, for a frame or a theme that moves them)
        return left - 2, top, left + self.width + 2, top + self.height

    def place(self):
        """The part of that box which shows, or None."""
        box = self.box()
        return self.shows and box and meet(box, self.shows)

    def letters(self):
        """How many of its letters show, about. (Dots and dashes are none:
        they have too little ink to say.)"""
        left, top, right, bottom = self.box()
        place = self.place()
        part = (place[2] - place[0]) * (place[3] - place[1]) / float((right - left) * (bottom - top))
        return part * sum(x.isalnum() for x in self.text)

    def hides(self, box):
        """Whether nothing under it shows in a box of the card."""
        solid = self.has('opaque') if self.kind == 'field' else self.how['style'] in FRAMED + ('menu', 'opaque')
        return solid and meet(self.shows, box) == tuple(box)

    def lacks(self):
        """What they need and do not have, as text for each."""
        left, top, right, bottom = self.rect
        if self.kind == 'button':
            needs, style = self.width, self.how['style']
            if style in ('checkbox', 'radiobutton'):
                needs += MARK
            elif self.how['menumode'] in ('option', 'combobox'):
                needs += ARROW
            elif style in FRAMED:
                needs += FRAME
            if needs > right - left:
                yield 'is %d too narrow' % (needs - (right - left))
            if self.height > bottom - top + LOWER:
                yield 'is %d too low' % (self.height - (bottom - top))
        elif self.where:
            # (a point too many can be how their width was rounded, except
            # before words that begin at the left)
            before = left - self.where[0]
            if not self.has('hscrollbar') and before > (0 if self.how.get('textalign') == 'left' else 1):
                yield 'begins %d left of it' % before
            if self.has('dontwrap') and not self.has('hscrollbar') and self.where[2] > right + 1:
                yield 'goes on %d past its side' % (self.where[2] - right)
            if not self.has('vscrollbar') and self.how['scroll'] == '0' and self.where[3] > bottom + LOWER:
                yield 'goes on %d below it' % (self.where[3] - bottom)
        # (below the window or the group it is in, a page only goes on)
        if self.place():
            box = self.box()
            cut = max(self.shows[0] - max(left, box[0]), min(right, box[2]) - self.shows[2])
            if cut > LOWER:
                yield 'is cut off, %d of it, at the side of its window or group' % cut


def light(colour):
    """How light a colour is, 0 to 1, as WCAG counts it."""
    parts = [x / 255.0 for x in colour[:3]]
    parts = [x / 12.92 if x <= 0.03928 else ((x + 0.055) / 1.055) ** 2.4 for x in parts]
    return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]


def seen(picture, box, least):
    """How many pixels of a part of a picture stand out from the colour
    there is most of in it, by a contrast of least or more."""
    width, _, rgba = picture
    colours = collections.Counter()
    for y in range(box[1], box[3]):
        row = rgba[4 * (y * width + box[0]):4 * (y * width + box[2])]
        colours.update(row[x:x + 3] for x in range(0, len(row), 4))
    behind = light(colours.most_common(1)[0][0]) + 0.05
    found = 0
    for colour, count in colours.items():
        ink = light(colour) + 0.05
        if max(ink, behind) >= least * min(ink, behind):
            found += count
    return found


def read_picture(path):
    try:
        with open(path, 'rb') as f:
            return drawing_diff.read_png(f.read())
    except (OSError, ValueError, struct.error, zlib.error):
        return None


# A picture: its name, its box on the screen, the box of its window's card
# there, those of the windows before it, and the words in it
Window = collections.namedtuple('Window', 'name picture card front words')


def windows(out):
    """The pictures of a run whose window was measured."""
    try:
        with open(os.path.join(out, 'words.txt'), encoding='utf-8', errors='replace') as f:
            lines = f.read().split('\n')
    except OSError:
        return []
    found, words, shows = [], [], (0, 0, 0, 0)
    for line in lines:
        kind, _, rest = line.partition('\t')
        try:
            if kind == 'PICTURE':
                words = []
                name, picture, box, scroll, front = rest.split('\t')
                (left, top, right, bottom), scroll = rect(box), int(scroll)
                shows = 0, scroll, right - left, scroll + bottom - top
                found.append(Window(name, rect(picture), (left, top - scroll, right, bottom),
                                    [rect(x) for x in front.split()], words))
            elif kind in ('button', 'field'):
                words.append(Words(line, shows))
        except (ValueError, KeyError, IndexError):
            continue  # (a line cut short by a session that ended in it)
    return found


def look(out):
    """What is found in a run, in the order of its pictures: (picture, the
    control, what of it, its words)."""
    for window in windows(out):
        words = [x for x in window.words if x.shows and x.text.strip()]
        for one in words:
            for what in one.lacks():
                yield window.name, one.title(), what, one.text
        front = [[x - window.card[i % 2] for i, x in enumerate(box)] for box in window.front]
        # (each control is over those before it, and all are under the
        # windows before theirs)
        placed = [(x, x.place()) for x in words]
        placed = [(x, place) for i, (x, place) in enumerate(placed)
                  if place and not any(over.hides(place) for over in words[i + 1:])
                  and not any(meet(place, box) for box in front)]
        for i, (one, place) in enumerate(placed):
            for other, its in placed[i + 1:]:
                both = meet(place, its)
                if both and both[2] - both[0] > 6 and both[3] - both[1] > 4 and not other.hides(both):
                    yield window.name, one.title(), 'is over %s' % other.title(), '%s | %s' % (one.text, other.text)
        if not placed:
            continue
        picture = read_picture(os.path.join(out, 'shots', window.name + '.png'))
        if picture is None:
            yield (window.name,) + UNREAD
            continue
        # (a scaled screen has more than a pixel for a point)
        scale = picture[0] / float(window.picture[2] - window.picture[0])
        for one, place in placed:
            place = [int(round(scale * (x + window.card[i % 2] - window.picture[i % 2]))) for i, x in enumerate(place)]
            place = meet(place, (0, 0) + picture[:2])
            if not place or place[3] - place[1] < scale * SHOWN:
                continue
            # (a letter that can be read has some ten such pixels: fewer than
            # one for each are a line or an edge in the words' place)
            least = HARD_DISABLED if one.has('disabled') else HARD
            if seen(picture, place, least) < scale * scale * one.letters():
                yield window.name, one.title(), 'is hard to read', one.text


def lines(out, before=None):
    """The lines for a run: a thing that several pictures show is said
    once, with the first of them."""
    old = {x[1:] for x in look(before)} - {UNREAD} if before else set()
    where = collections.OrderedDict()
    for name, control, what, words in look(out):
        if (control, what, words) not in old:
            where.setdefault((control, what, words), []).append(name)
    said = []
    for (control, what, words), names in where.items():
        names = list(collections.OrderedDict.fromkeys(names))
        more = ' (and %d more)' % (len(names) - 1) if len(names) > 1 else ''
        said.append('WORDS %s%s: %s %s%s' % (names[0], more, control, what, ': ' + words[:120] if words else ''))
    return said


def main(argv=None):
    ap = argparse.ArgumentParser(description='The words of the IDE\'s windows that do not fit or can hardly be read.')
    ap.add_argument('out', metavar='OUT', help='the folder of a run of ui_tour_more.py')
    ap.add_argument('--before', metavar='OUT', help='the same of another build: only what is not in it')
    args = ap.parse_args(argv)
    found = lines(args.out, args.before)
    for line in found:
        print(line)
    print('%d pictures of windows, %d things to look at.' % (len(windows(args.out)), len(found)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
