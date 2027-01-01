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

"""The drawing diff: what two engines measure and draw, compared.

It is the gate a change to a drawing library (HarfBuzz, cairo, Skia), to
the engine's own text and graphics code or to the compiler that makes them
goes through before it merges: the engine before the change and the engine
after it make the same text and the same shapes on the same machine, and
nothing a script can measure, and no pixel, may differ.

  python3 tools/ci/drawing_diff.py run --engine FILE --out DIR
      Runs tools/ci/drawing-diff.livecodescript in a standalone engine
      (the runtime's Standalone, standalone-community in a build's output,
      on macOS the program in Standalone-Community.app): on Linux on an X
      server of its own (Xvfb), on Windows and macOS on the desktop of
      whoever runs it. The engine's PDF library, revpdfprinter, must be
      beside it (on macOS beside its app or in it) or, as in a package, in
      Support. The script writes metrics.txt, one <case>.png per case, the
      same card printed as <case>.pdf and log.txt into DIR. Exit status 0
      when it made every case, 2 when it did not.

  python3 tools/ci/drawing_diff.py compare OLD NEW [--report DIR]
      Compares two such folders. Exit status 0 when they are the same, 1
      when anything differs, 2 when a folder is not a whole run.

  python3 tools/ci/drawing_diff.py check --old FILE --new FILE --out DIR
      Runs the old engine twice and the new engine once, and compares, as
      compare does. Where a case is as in neither of the old engine's runs,
      that engine runs again, five times in all, to see whether it always
      makes the case so. If it makes it in more than one way itself, and in
      one of them as the new engine does, there is no difference: up to
      0.2.10, an engine gave a text that has no width (a vowel above a Thai
      letter) the width of another text in some of its runs, and broke the
      line in another place there. A case that it never makes the same way
      twice cannot show what a change did: that ends the check with status 2,
      by name, instead of being reported as a difference.

  --other-theme (compare and check)
      For two engines whose controls are drawn by two themes, which are
      the GTK 2 and the GTK 3 build of one engine (BUILDING.md, "The GTK 3
      build"). Pixels may then differ where the theme draws: in the areas
      that the script lists for the case (its themedAreas), which are the
      buttons, the scrollbars, the borders of the fields and the colour
      behind a selected line. Every measurement and every other pixel are
      compared as always, and an area that held more than one colour must
      still hold more than one: a control that is not drawn at all is a
      difference. A PDF of a case that has such areas may differ too, but
      not in its text: the letters, their places and the fonts.

  --changed FILE (compare and check)
      The cases that were changed on purpose, one a line, with the reason
      behind each ("*" stands for any characters, "#" starts a comment). An
      entry stands for the PDF of a case, which may then differ, and the old
      engine may make it another way each time. Or, as lines/<case>, for the
      lines of its PDF alone, such as the one around a field: each may lie up
      to a point from where it was. Or, as screen/<case>, for its
      picture, whose pixels may differ then. Or, as
      measured/<case>/<measurement>, for one thing that a script measures of
      it, once the owner has agreed to what scripts then get. Everything else
      of the case is compared as always.

What is compared:

  - Everything in metrics.txt, as text, exactly: the formattedWidth and
    formattedHeight of fields and buttons, where the lines break (the
    formattedText), the formattedRect of every word and line, the
    pageHeights, the font a field ends up with. A difference here is one
    a script can see: it stops the work and goes to the owner.
  - Every pixel of every picture, at zero tolerance. For a picture that
    differs the report says how many pixels, the largest difference in a
    channel and the box they are in, and with --report writes the two
    pictures and a picture of where they differ, to be looked at. A small
    difference is still a difference: nothing is accepted here.
  - Every printed PDF, object by object: each page's drawing, which has
    the text as letters, the fonts, the pictures, the links and the places
    they go to, the outline. Only when the file was made and how its data
    is packed (another zlib packs the same data another way) are no
    difference. The report names what differs first, and --report writes
    the two files. Whether a case could be printed at all is one of its
    measurements (printed). One that the old engine could not print and the
    new one can is named, and is no difference.
  - When two versions of cairo wrote them, which a PDF says itself: what
    every printed PDF shows. Another version writes the same page in other
    words, so tools/ci/pdf_page.py reads them, and compares each letter (the
    characters behind it, its place, its size, its colour, its font and its
    shape), each area, line, picture and gradient, the links, the places and
    the outline. What is known to be shown in another way is reported by
    name, and is no difference (KNOWN, below).
  - That both runs made the same cases: one that is missing or extra is a
    difference.

The web engine has the same check in tools/ci/drawing_diff_web.py and
OXT-Beyond's own Android engine in tools/ci/drawing_diff_android.py, which
run the same script there and use this file's comparison; they print no
PDF. tools/ci/drawing_diff_printer.py compares what a printer of Windows
makes of the same cards. The fonts are the repository's (FONTS), loaded by
the script, so the outlines are the same on every machine; the cases in the
engine's default font use the machine's, which is why both engines must run
on the same machine.

Only the Python 3 standard library is used.
"""

import argparse
import copy
import fnmatch
import math
import os
import re
import select
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

import pdf_page

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
SCRIPT = os.path.join(HERE, 'drawing-diff.livecodescript')

# The font files the script loads, relative to the repository
FONTS = (
    'engine/rsrc/emscripten-desktop-fonts/Arimo-Regular.ttf',
    'engine/rsrc/emscripten-desktop-fonts/Arimo-Bold.ttf',
    'engine/rsrc/emscripten-desktop-fonts/Arimo-Italic.ttf',
    'engine/rsrc/emscripten-desktop-fonts/Arimo-BoldItalic.ttf',
    'engine/rsrc/emscripten-desktop-fonts/Tinos-Regular.ttf',
    'engine/rsrc/emscripten-desktop-fonts/Cousine-Regular.ttf',
    'engine/rsrc/emscripten-standalone-template/boot/standalone/DroidSansCombined.ttf',
)

# The pictures the script prints from their files, relative to the repository:
# JPEG goes into a PDF as it is, with its colour profile when it has one
PICTURES = (
    'tests/lcs-input-files/colour/untagged.jpg',
    'tests/lcs-input-files/colour/p3.jpg',
    'tools/examples/assets/kenney/alienGreen.png',
    'tools/examples/assets/kenney/alien-walk.gif',
)

# The fewest cases a whole run has. The script makes more; a run that made
# fewer than this did not make its cases, whatever its log says.
MIN_CASES = 150

# And the fewest of its cards that an engine that prints PDFs has printed
MIN_PDFS = 150

# How many times "check" runs the old engine at most
MOST_RUNS = 5

SAME, DIFFERENT, BROKEN = 0, 1, 2


def log(text=''):
    print(text, flush=True)


class NotARun(Exception):
    """A folder that is not a whole run of the script."""


# ---------------------------------------------------------------- pictures

def undo_filter(kind, line, prev, bpp):
    """Reverses a PNG row's filter in place."""
    for i in range(len(line)):
        a = line[i - bpp] if i >= bpp else 0
        b = prev[i]
        c = prev[i - bpp] if i >= bpp else 0
        if kind == 1:
            line[i] = (line[i] + a) & 0xff
        elif kind == 2:
            line[i] = (line[i] + b) & 0xff
        elif kind == 3:
            line[i] = (line[i] + (a + b) // 2) & 0xff
        elif kind == 4:
            p = a + b - c
            pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
            line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 0xff
        elif kind != 0:
            raise ValueError('a PNG row filter %d' % kind)


def read_png(data):
    """(width, height, rgba) of a PNG file's bytes, rgba the pixels as
    bytes, four a pixel. What the engine's export writes: 8 bits a sample,
    grey, RGB, palette, grey with alpha or RGBA, not interlaced."""
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('not a PNG file')
    pos = 8
    width = height = depth = colour = None
    idat, palette, trns = [], None, None
    while pos + 8 <= len(data):
        length, kind = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b'IHDR':
            width, height, depth, colour, _, _, interlace = struct.unpack('>IIBBBBB', body)
            if interlace:
                raise ValueError('an interlaced PNG file')
        elif kind == b'PLTE':
            palette = body
        elif kind == b'tRNS':
            trns = body
        elif kind == b'IDAT':
            idat.append(body)
        elif kind == b'IEND':
            break
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(colour)
    if width is None or channels is None or depth != 8:
        raise ValueError('a PNG file of colour type %s, %s bits' % (colour, depth))
    if colour == 3 and palette is None:
        raise ValueError('a palette PNG file with no palette')
    stride = width * channels
    raw = zlib.decompress(b''.join(idat))
    if len(raw) < height * (stride + 1):
        raise ValueError('a PNG file cut short')
    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    o = 0
    for y in range(height):
        start = y * (stride + 1)
        line = bytearray(raw[start + 1:start + 1 + stride])
        undo_filter(raw[start], line, prev, channels)
        for x in range(width):
            p = x * channels
            if colour == 6:
                out[o:o + 4] = line[p:p + 4]
            elif colour == 2:
                out[o:o + 3] = line[p:p + 3]
                out[o + 3] = 255
            elif colour == 0:
                out[o] = out[o + 1] = out[o + 2] = line[p]
                out[o + 3] = 255
            elif colour == 4:
                out[o] = out[o + 1] = out[o + 2] = line[p]
                out[o + 3] = line[p + 1]
            else:
                i = line[p]
                out[o:o + 3] = palette[3 * i:3 * i + 3].ljust(3, b'\0')
                out[o + 3] = trns[i] if trns is not None and i < len(trns) else 255
            o += 4
        prev = line
    return width, height, bytes(out)


def write_png(width, height, rgba):
    """A PNG file's bytes from RGBA pixels."""
    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff)
    raw = b''.join(b'\x00' + rgba[y * width * 4:(y + 1) * width * 4] for y in range(height))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


def compare_pixels(old, new):
    """None when two decoded pictures are the same, else a dict: 'size'
    when their sizes differ, or 'pixels' (how many differ), 'largest' (the
    largest difference in one channel), 'box' (left, top, right, bottom of
    the pixels that differ) and 'mask' (RGBA: red where they differ, the
    old picture faded elsewhere)."""
    ow, oh, od = old
    nw, nh, nd = new
    if (ow, oh) != (nw, nh):
        return {'size': '%dx%d and %dx%d' % (ow, oh, nw, nh)}
    if od == nd:
        return None
    count = largest = 0
    left, top, right, bottom = ow, oh, -1, -1
    mask = bytearray(len(od))
    for y in range(oh):
        row = y * ow * 4
        if od[row:row + ow * 4] == nd[row:row + ow * 4]:
            for x in range(ow):
                p = row + x * 4
                mask[p] = 170 + od[p] // 3
                mask[p + 1] = 170 + od[p + 1] // 3
                mask[p + 2] = 170 + od[p + 2] // 3
                mask[p + 3] = 255
            continue
        for x in range(ow):
            p = row + x * 4
            a, b = od[p:p + 4], nd[p:p + 4]
            if a == b:
                mask[p] = 170 + a[0] // 3
                mask[p + 1] = 170 + a[1] // 3
                mask[p + 2] = 170 + a[2] // 3
                mask[p + 3] = 255
                continue
            count += 1
            largest = max(largest, abs(a[0] - b[0]), abs(a[1] - b[1]), abs(a[2] - b[2]), abs(a[3] - b[3]))
            left, top, right, bottom = min(left, x), min(top, y), max(right, x), max(bottom, y)
            mask[p:p + 4] = b'\xff\x00\x00\xff'
    return {'pixels': count, 'largest': largest, 'box': (left, top, right + 1, bottom + 1), 'mask': bytes(mask)}


# -------------------------------------------------------------- printed PDFs

# What is not the same in two PDFs of the same thing: when it was made
MADE = re.compile(rb'/(?:CreationDate|ModDate) *\([^)]*\)')


def read_pdf(data):
    """The objects of a PDF file, a dict of number to (what it says of itself,
    its data), each data unpacked, and None for an object that has none.
    Left out are the objects that say how long another's packed data is, the
    time the file was made, and where things are in the file: another zlib
    packs the same drawing into another length."""
    start = data.rfind(b'startxref')
    table = re.match(rb'\s*xref\s+0 (\d+)\s+', data[int(data[start + 9:].split()[0]):]) if start >= 0 else None
    if data[:5] != b'%PDF-' or not table:
        raise ValueError('not a PDF file, or one of a kind that is not known here')
    at = int(data[start + 9:].split()[0]) + table.end()
    raw = {}
    for number in range(int(table.group(1))):
        entry = data[at + 20 * number:at + 20 * number + 18]
        if entry[17:18] == b'n':
            begin = re.compile(rb'\s*%d 0 obj\s' % number).match(data, int(entry[:10]))
            if not begin:
                raise ValueError('object %d is not where the file says' % number)
            raw[number] = begin.end()

    def number_at(value):
        """A number, or the one in the object that is named in its place."""
        words = value.split()
        return int(data[raw[int(words[0])]:].split(None, 1)[0]) if len(words) > 1 else int(words[0])

    objects, lengths = {}, set()
    for number, begin in raw.items():
        end = re.compile(rb'\s*(?:stream\r?\n|endobj)').search(data, begin)
        if not end:
            raise ValueError('object %d has no end' % number)
        says, body = data[begin:end.start()], None
        if b'stream' in end.group():
            length = re.search(rb'/Length (\d+(?: 0 R)?)', says).group(1)
            if b'R' in length:
                lengths.add(int(length.split()[0]))
            body = data[end.end():end.end() + number_at(length)]
            if b'/FlateDecode' in says:
                body = zlib.decompress(body)
            says = re.sub(rb'/Length \d+(?: 0 R)?', b'/Length', says)
        objects[number] = MADE.sub(b'', says), body
    return {number: found for number, found in objects.items() if number not in lengths}


def pdf_part(objects, number):
    """What an object of a PDF is, for a person."""
    says, body = objects[number]
    pages = [n for n in sorted(objects) if re.search(rb'/Type /Page\b', objects[n][0])]
    for i, page in enumerate(pages):
        if page == number:
            return 'page %d' % (i + 1)
        if re.search(rb'/Contents %d 0 R' % number, objects[page][0]):
            return 'the drawing of page %d' % (i + 1)
    for mark, name in ((rb'/Subtype /Link', 'a link'), (rb'/S /URI', 'the address of a link'), (rb'/XYZ', 'a place'),
                       (rb'/Type /Outlines', 'the outline'), (rb'/Subtype /Image', 'a picture'),
                       (rb'/Subtype /Form', 'a group'), (rb'/Type /Font', 'a font'), (rb'/FontName', 'a font'),
                       (rb'/PatternType', 'a pattern'), (rb'/FunctionType', 'a gradient'),
                       (rb'/Title|/Producer|/Creator', 'what the file says of itself')):
        if re.search(mark, says):
            return name
    return 'its data' if body is not None else 'a part of it'


def first_difference(old, new, width=60):
    """Where two byte strings begin to differ, a piece of each, as text."""
    at = next((i for i, (a, b) in enumerate(zip(old, new)) if a != b), min(len(old), len(new)))
    start = max(0, at - width // 3)
    return tuple(repr(x[start:start + width])[2:-1] for x in (old, new))


def pdf_text(objects):
    """What a PDF prints as text: the letters and their places, page by page,
    and the fonts. (Not the numbers of the objects, which follow from how many
    pictures there are before them.)"""
    text = []
    for number, (says, body) in sorted(objects.items()):
        part = pdf_part(objects, number)
        if part.startswith('the drawing'):
            text += re.findall(rb'\bBT\b.*?\bET\b', body, re.DOTALL)
        elif part == 'a font' or re.search(rb'/Subtype /(?:Type1C|CIDFontType0C|OpenType)\b|/Length1 ', says):
            text.append((re.sub(rb'\d+ 0 R', b'R', says), body))
    return text


def compare_pdfs(old, new):
    """None when two PDF files print the same, else how they differ."""
    a = read_pdf(old)   # (two files that are the same can both be damaged)
    if MADE.sub(b'', old) == MADE.sub(b'', new):
        return None
    b = read_pdf(new)
    if a == b:
        return None   # (packed another way)
    differ = [n for n in sorted(set(a) | set(b)) if a.get(n) != b.get(n)]
    both = [n for n in differ if n in a and n in b]
    text = '%d of its %d parts differ' % (len(differ), len(set(a) | set(b)))
    if len(a) != len(b):
        text += ' (there were %d and are %d)' % (len(a), len(b))
    if both:
        # the drawing of a page says more than what follows from it
        number = next((n for n in both if pdf_part(a, n).startswith('the drawing')), both[0])
        was, now = [(x[number][1] if x[number][0] == y[number][0] else x[number][0]) or b'' for x, y in ((a, b), (b, a))]
        text += ', first in %s: `%s` was, `%s` is' % ((pdf_part(a, number),) + first_difference(was, now))
    return text


def pdf_writers(pdfs):
    """The versions of cairo that a run's PDFs say wrote them. (Up to 0.2.10,
    the engine's said nothing of it: that was 1.15.2.)"""
    found = set()
    for path in pdfs.values():
        with open(path, 'rb') as f:
            found.update(x.decode() for x in re.findall(rb'/Producer \(cairo ([\d.]+)', f.read()))
    return found


def in_its_colours(old, new):
    """Whether two marks of a page are one emoji, printed in one colour and then
    in its own: the letter is the same in all but its picture, and that is as
    good as at the same place, and shows wherever the other did. It may have more
    pixels than the other, and is at the same place then to within one of the
    other's: its edges are where the emoji's are, and not on the next of them."""
    if not all(x.kind == 'letter' and [m.kind for m in x.get('marks', ())] == ['picture'] for x in (old, new)):
        return False
    (was,), (now,) = old['marks'], new['marks']
    letters = [copy.copy(x) for x in (old, new)]
    for letter in letters:
        del letter['marks']
    a, b = was['pixels'], now['pixels']
    if 'colour' not in was or 'colour' in now or not b.through or pdf_page.mark_difference(*letters):
        return False
    (width, height), (across, down) = a.size, b.size
    left, bottom, right, top = was.around
    wide, high = (right - left) / width, (top - bottom) / height
    if a.size == b.size:
        if not pdf_page.near(was['place'], now['place'], 0.05):
            return False
    elif (across < width or down < height or any(x['place'][1:3] != (0, 0) for x in (was, now)) or
            any(abs(x - y) > by for x, y, by in zip(was.around, now.around, (wide, high) * 2))):
        return False
    # how much of each of the other's pixels it covers, on average
    shown, count = [0] * (width * height), [0] * (width * height)
    if a.size == b.size:
        shown, count = list(b.through.data), [1] * (width * height)
    else:
        begin, _, end, up = now.around
        columns = [math.floor((begin + (x + 0.5) * (end - begin) / across - left) / wide) for x in range(across)]
        rows = [math.floor((top - up + (y + 0.5) * (up - now.around[1]) / down) / high) for y in range(down)]
        for y, row in enumerate(rows):
            for x, column in enumerate(columns):
                if 0 <= row < height and 0 <= column < width:
                    shown[row * width + column] += b.through.data[y * across + x]
                    count[row * width + column] += 1
    line = (width + 7) // 8
    # (half of one is the least that the other showed, and more pixels say it more exactly)
    least = 128 if a.size == b.size else 96
    return all(shown[y * width + x] >= least * max(1, count[y * width + x]) for y in range(height) for x in range(width)
               if (a.data[y * line + x // 8] >> (7 - x % 8) & 1) == was['shows'])


def in_its_own_colours(old, new):
    """Whether two marks of a page are one picture with parts that show in part, such
    as a button's round corners, and these are in their own colours and were as much
    darker as they show less. (A colour of a part that hardly shows was made of few
    steps, so what counts is how much another it is where it shows.)"""
    if not all(x.kind == 'picture' for x in (old, new)):
        return False
    (a, b), marks = (old['pixels'], new['pixels']), [copy.copy(x) for x in (old, new)]
    for mark in marks:
        del mark['pixels']
    if pdf_page.mark_difference(*marks) or not a.through or not b.through or a.through.differs(b.through):
        return False
    if a.size != b.size or a.packed or b.packed or not a.depth == b.depth > 0 or (a.through.size, a.through.depth) != (a.size, 1):
        return False
    shows = [show for show in b.through.data for _ in range(a.depth)]
    return all(abs(was - now * show / 255) * show / 255 <= 2 for was, now, show in zip(a.data, b.data, shows) if was != now)


# What PDFs show in another way than those of 0.2.10 and before, which say of no
# version of cairo that it wrote them: whether two marks of a page differ only in
# that, and what to say of it. (To be taken out once a newer release than 0.2.10
# is what the builds are compared with.)
KNOWN = ((in_its_colours, 'its emoji are in their colours, and were in one'),
         (in_its_own_colours, 'what is partly clear has its own colours, and had darker ones'))


# How far, in points, a line may lie from where it was when an entry says so
MOVED = 1.0


def moved(old, new):
    """Whether two marks of a page are one line that lies no further than that from
    where it was, or one group of marks of which only such lines differ."""
    if not (old.kind == new.kind and old.kind in ('line', 'group')):
        return False
    by, marks = MOVED + pdf_page.NEAR, [copy.copy(x) for x in (old, new)]
    paths = [x.pop('path', None) for x in marks]
    inside = [x.pop('marks', None) for x in marks]
    if not pdf_page.near(old.seen, new.seen, by):
        return False
    marks[1].seen = marks[0].seen
    if pdf_page.mark_difference(*marks):
        return False
    if old.kind == 'group':
        return not pdf_page.marks_difference(inside[0], inside[1], moved)
    boxes = [pdf_page.rectangle(x) for x in paths]
    # (at which corner a rectangle begins shows in its dashes only)
    return pdf_page.near(*(boxes if all(boxes) and not old['dashes'] else paths), by)


def only_lines_moved(old, new, known=()):
    """Whether two PDFs show the same but for lines that lie a little elsewhere, and
    for what is known to be shown in another way."""
    return not pdf_page.compare(old, new, lambda was, now: moved(was, now) or any(rule(was, now) for rule, _ in known))


def compare_same_writer(old, new, themed):
    """How a PDF differs from another that the same version of cairo wrote, as
    (kind, text); None if it does not. themed: that it is of a case that a
    theme draws in, and the two have another."""
    text = compare_pdfs(old, new)
    if text and themed:
        if pdf_text(read_pdf(old)) == pdf_text(read_pdf(new)):
            return 'theme pdf', 'its PDF differs, and not in the text'
        text = 'the text or its fonts; ' + text
    return ('pdf', text) if text else None


def compare_other_writer(old, new, themed, known=()):
    """The same for PDFs that two versions of cairo wrote: how what they show
    differs."""
    text = pdf_page.compare(old, new)
    if text and themed:
        text = pdf_page.compare(old, new, text_only=True)
        if not text:
            return 'theme pdf', 'its PDF shows something else, and not in the text'
        text = 'the text; ' + text
    if not text:
        return None
    reasons = []

    def allowed(was, now):
        reason = next((reason for rule, reason in known if rule(was, now)), None)
        if reason and reason not in reasons:
            reasons.append(reason)
        return reason is not None
    if known and not pdf_page.compare(old, new, allowed, text_only=themed):
        return 'known pdf', '; '.join(sorted(reasons))
    return 'pdf', text


# ------------------------------------------------------------ another theme

def themed_areas(metrics, case):
    """The areas of a case's picture that the desktop's theme draws, as the
    script gives them: a list of (left, top, right, bottom)."""
    areas = []
    for area in metrics.get((case, 'themedAreas'), '').split(';'):
        if area:
            try:
                left, top, right, bottom = (int(x) for x in area.split(','))
            except ValueError:
                raise NotARun('an area of %s that is not one: %r' % (case, area[:120]))
            areas.append((left, top, right, bottom))
    return areas


def in_picture(area, width, height):
    """The part of an area that is in a picture of this size."""
    left, top, right, bottom = area
    return max(0, left), max(0, top), min(width, right), min(height, bottom)


def without_areas(picture, areas):
    """A decoded picture with nothing in the areas."""
    width, height, rgba = picture
    out = bytearray(rgba)
    for area in areas:
        left, top, right, bottom = in_picture(area, width, height)
        if left < right:
            for y in range(top, bottom):
                start = (y * width + left) * 4
                out[start:start + (right - left) * 4] = bytes((right - left) * 4)
    return width, height, bytes(out)


def one_colour(picture, area):
    """True when an area of a decoded picture is of a single colour."""
    width, height, rgba = picture
    left, top, right, bottom = in_picture(area, width, height)
    if left >= right or top >= bottom:
        return True
    first = (top * width + left) * 4
    row = rgba[first:first + 4] * (right - left)
    return all(rgba[(y * width + left) * 4:(y * width + right) * 4] == row for y in range(top, bottom))


# ------------------------------------------------------ changed on purpose

# How an entry of a --changed file begins that stands for the lines of a case's PDF
LINES = 'lines/'
# How one does that stands for the picture of a case, how one does that stands for a
# thing that a script measures of it, and how those do that stand for the page that a
# printer makes of its card
ON_SCREEN, MEASURED, ON_PAPER, BEHIND_TEXT = 'screen/', 'measured/', ('printed/', 'printed-ideal/'), 'behind-text/'
DRAWN = 'drawn/'   # the shapes, lines and pictures of such a page


def read_changed(path):
    """The entries of a --changed file, a list of (pattern, reason)."""
    changed = []
    with open(path, encoding='utf-8') as f:
        for line in f:
            words = line.split('#')[0].split(None, 1)
            if words:
                if len(words) < 2:
                    raise RuntimeError('%s: %s has no reason' % (path, words[0]))
                changed.append((words[0], words[1].strip()))
    return changed


def why_changed(case, changed):
    """The reason that a --changed file has for a case, or None."""
    return next((reason for pattern, reason in changed if fnmatch.fnmatchcase(case, pattern)), None)


def not_needed(cases, changed):
    """The lines that say which entries of a --changed file stand for none of
    these cases, so that they can go."""
    left = [pattern for pattern, _ in changed if not any(fnmatch.fnmatchcase(case, pattern) for case in cases)]
    return ['Nothing needed these entries of the --changed file any more: %s.' % ', '.join(left)] if left else []


# -------------------------------------------------------------------- runs

def read_run(folder):
    """(metrics, pictures, info, pdfs) of a run's folder: metrics an ordered
    dict of (case, property) to value, pictures and pdfs dicts of case to the
    file's path, info the log's INFO lines. NotARun when the script did not
    say DONE, logged an ERROR, or made fewer pictures or PDFs than it said."""
    log_file = os.path.join(folder, 'log.txt')
    if not os.path.isfile(log_file):
        raise NotARun('%s has no log.txt: the script did not run there' % folder)
    with open(log_file, encoding='utf-8', errors='replace') as f:
        lines = [x.rstrip('\r\n') for x in f if x.strip()]
    errors = [x for x in lines if x.startswith('ERROR')]
    if errors:
        raise NotARun('%s: the script logged %s' % (folder, '; '.join(errors)[:600]))
    done = [x for x in lines if x.startswith('DONE')]
    if not done:
        raise NotARun('%s: the script did not finish (no DONE in log.txt)' % folder)
    try:
        # (no count of PDFs is none: the script of before they were made)
        said, printed = [int(x) for x in (done[-1].split() + ['0'])[1:3]]
    except ValueError:
        raise NotARun('%s: a DONE line without a count: %r' % (folder, done[-1]))
    pictures, pdfs = {}, {}
    for name in sorted(os.listdir(folder)):
        if name.endswith('.png'):
            pictures[name[:-4]] = os.path.join(folder, name)
        elif name.endswith('.pdf'):
            pdfs[name[:-4]] = os.path.join(folder, name)
    if len(pictures) != said:
        raise NotARun('%s: the script made %d cases and there are %d pictures' % (folder, said, len(pictures)))
    if len(pdfs) != printed:
        raise NotARun('%s: the script printed %d PDFs and there are %d' % (folder, printed, len(pdfs)))
    if said < MIN_CASES:
        raise NotARun('%s: only %d cases, where a whole run has at least %d' % (folder, said, MIN_CASES))
    metrics = {}
    metrics_file = os.path.join(folder, 'metrics.txt')
    if not os.path.isfile(metrics_file):
        raise NotARun('%s has no metrics.txt' % folder)
    with open(metrics_file, encoding='utf-8', errors='replace') as f:
        for line in f:
            line = line.rstrip('\r\n')
            if not line:
                continue
            words = line.split(' ', 3)
            if len(words) < 3 or words[0] != 'M':
                raise NotARun('%s: a line of metrics.txt that is not a measurement: %r' % (folder, line[:120]))
            key = (words[1], words[2])
            if key in metrics:
                raise NotARun('%s: %s of %s is measured twice' % (folder, words[2], words[1]))
            metrics[key] = words[3] if len(words) > 3 else ''
    if not metrics:
        raise NotARun('%s: metrics.txt is empty' % folder)
    return metrics, pictures, [x for x in lines if x.startswith('INFO')], pdfs


def compare_runs(old, new, report=None, other_theme=False, changed=()):
    """The differences between two runs (as read_run gives them), a list of
    (kind, case, text): kind 'metric', 'pixels', 'pdf' or 'cases'. With
    report, a folder, the pictures and the PDFs that differ are written there.
    With other_theme, a picture that differs only where the desktop's theme
    draws is of the kind 'theme', and a PDF of such a case that has the same
    text of the kind 'theme pdf'; and one that shows what is KNOWN to be shown
    in another way since then is a 'known pdf'. A case that only the new engine
    could print is 'printed now', and what the entries of a --changed file stand
    for 'changed pdf', 'changed lines', 'changed picture' and 'changed metric'.
    These are no differences (see failing)."""
    old_metrics, old_pictures, _, old_pdfs = old
    new_metrics, new_pictures, _, new_pdfs = new
    found = []
    for key in old_metrics:
        if key not in new_metrics:
            found.append(('cases', key[0], '%s is measured by the old engine only' % key[1]))
        elif old_metrics[key] != new_metrics[key]:
            text = '%s was %s and is %s' % (key[1], short(old_metrics[key]), short(new_metrics[key]))
            why = why_changed(MEASURED + '/'.join(key), changed)
            if key[1] == 'printed' and new_metrics[key] == 'yes':
                found.append(('printed now', key[0], text))
            else:
                found.append(('changed metric', key[0], '%s (%s)' % (text, why)) if why else ('metric', key[0], text))
    for key in new_metrics:
        if key not in old_metrics:
            found.append(('cases', key[0], '%s is measured by the new engine only' % key[1]))
    for case in sorted(set(old_pictures) | set(new_pictures)):
        if case not in new_pictures:
            found.append(('cases', case, 'its picture is made by the old engine only'))
            continue
        if case not in old_pictures:
            found.append(('cases', case, 'its picture is made by the new engine only'))
            continue
        with open(old_pictures[case], 'rb') as f:
            old_bytes = f.read()
        with open(new_pictures[case], 'rb') as f:
            new_bytes = f.read()
        if old_bytes == new_bytes:
            continue
        try:
            a, b = read_png(old_bytes), read_png(new_bytes)
        except (ValueError, zlib.error, struct.error) as e:
            found.append(('pixels', case, 'a picture could not be read: %s' % e))
            continue
        gone = []
        if other_theme and a[:2] == b[:2] and a[2] != b[2]:
            areas = themed_areas(old_metrics, case)
            gone = [x for x in areas if one_colour(b, x) and not one_colour(a, x)]
            a, b = without_areas(a, areas), without_areas(b, areas)
            if a[2] == b[2] and not gone:
                found.append(('theme', case, 'the pixels that differ are the theme\'s'))
                continue
        for area in gone:
            found.append(('pixels', case, 'nothing is drawn within %d,%d,%d,%d any more' % area))
        diff = compare_pixels(a, b)
        if diff is None:
            # the same pixels in files that differ (how the PNG was packed)
            if not gone:
                continue
            diff = {}
        elif 'size' in diff:
            found.append(('pixels', case, 'the pictures are %s' % diff['size']))
        else:
            share = 100.0 * diff['pixels'] / (a[0] * a[1])
            text = ('%d pixels differ (%.2f%%), by up to %d of 255 in a channel, within %d,%d,%d,%d'
                    % ((diff['pixels'], share, diff['largest']) + diff['box']))
            why = why_changed(ON_SCREEN + case, changed)
            found.append(('changed picture', case, '%s (%s)' % (why, text)) if why else ('pixels', case, text))
        if report:
            os.makedirs(report, exist_ok=True)
            shutil.copyfile(old_pictures[case], os.path.join(report, case + '.old.png'))
            shutil.copyfile(new_pictures[case], os.path.join(report, case + '.new.png'))
            if 'mask' in diff:
                with open(os.path.join(report, case + '.where.png'), 'wb') as f:
                    f.write(write_png(a[0], a[1], diff['mask']))
    writers = [pdf_writers(x) for x in (old_pdfs, new_pdfs)]
    printed_now = {x[1] for x in found if x[0] == 'printed now'}
    for case in sorted((set(old_pdfs) | set(new_pdfs)) - printed_now):
        if case not in new_pdfs or case not in old_pdfs:
            found.append(('cases', case, 'its PDF is made by the %s engine only' % ('old' if case in old_pdfs else 'new')))
            continue
        with open(old_pdfs[case], 'rb') as f, open(new_pdfs[case], 'rb') as g:
            data = f.read(), g.read()
        themed = other_theme and (case, 'themedAreas') in old_metrics
        known = () if writers[0] == writers[1] or writers[0] else KNOWN
        try:
            if writers[0] == writers[1]:
                differs = compare_same_writer(data[0], data[1], themed)
            else:
                differs = compare_other_writer(data[0], data[1], themed, known)
            why, of_lines = why_changed(case, changed), why_changed(LINES + case, changed)
            if differs and differs[0] == 'pdf' and why:
                differs = 'changed pdf', '%s (%s)' % (why, differs[1])
            elif differs and differs[0] == 'pdf' and of_lines and only_lines_moved(data[0], data[1], known):
                differs = 'changed lines', '%s (%s)' % (of_lines, differs[1])
        except pdf_page.UNREADABLE as e:
            differs = 'pdf', 'a PDF could not be read: %s: %s' % (type(e).__name__, e)
        if not differs:
            continue
        found.append((differs[0], case, differs[1]))
        if report and differs[0] in ('pdf', 'changed pdf', 'changed lines'):
            os.makedirs(report, exist_ok=True)
            shutil.copyfile(old_pdfs[case], os.path.join(report, case + '.old.pdf'))
            shutil.copyfile(new_pdfs[case], os.path.join(report, case + '.new.pdf'))
    return found


def of_case(key, case):
    """Whether a measurement, a picture or a PDF of a run is one of a case's."""
    return (key[0] if isinstance(key, tuple) else key) == case


def with_cases_of(run, others):
    """A run in which some cases are those of other runs: {case: run}."""
    parts = [dict(run[0]), dict(run[1]), run[2], dict(run[3])]
    for case, other in others.items():
        for at in (0, 1, 3):
            parts[at] = {key: value for key, value in parts[at].items() if not of_case(key, case)}
            parts[at].update({key: value for key, value in other[at].items() if of_case(key, case)})
    return tuple(parts)


def sentence(text):
    """Words as a sentence begins with them."""
    return text[0].upper() + text[1:]


def names(cases, most=8):
    """Cases by name, in a sentence."""
    listed = sorted(cases)
    if len(listed) > most:
        return '%s and %d more' % (', '.join(listed[:most]), len(listed) - most)
    return ' and '.join(x for x in (', '.join(listed[:-1]), listed[-1]) if x)


def short(value, limit=160):
    return value if len(value) <= limit else value[:limit] + '... (%d characters)' % len(value)


def describe(found, old_name='the old engine', new_name='the new engine', printed=False):
    """The lines of a comparison's report. printed: that PDFs were compared too."""
    if not found:
        return ['The same: every measurement%s and every pixel of %s and %s agree.'
                % (', every printed PDF' if printed else '', old_name, new_name)]
    lines = []
    metric = [x for x in found if x[0] == 'metric']
    cases = [x for x in found if x[0] == 'cases']
    pixels = [x for x in found if x[0] == 'pixels']
    pdfs = [x for x in found if x[0] == 'pdf']
    theme = [x for x in found if x[0] == 'theme']
    theme_pdfs = [x for x in found if x[0] == 'theme pdf']
    known_pdfs = [x for x in found if x[0] == 'known pdf']
    printed_now = [x[1] for x in found if x[0] == 'printed now']
    changed_metrics = [x for x in found if x[0] == 'changed metric']
    changed_pictures = [x for x in found if x[0] == 'changed picture']
    changed_pdfs = [x for x in found if x[0] == 'changed pdf']
    changed_lines = [x for x in found if x[0] == 'changed lines']
    if metric:
        lines.append('%d measurement(s) a script can read differ between %s and %s. These stop the work:'
                     % (len(metric), old_name, new_name))
        lines += ['  %s: %s' % (case, text) for _, case, text in metric]
    if cases:
        lines.append('%d case(s) were not made by both:' % len(cases))
        lines += ['  %s: %s' % (case, text) for _, case, text in cases]
    if pixels:
        lines.append('%d picture(s) differ:' % len({x[1] for x in pixels}))
        lines += ['  %s: %s' % (case, text) for _, case, text in pixels]
    if pdfs:
        lines.append('%d printed PDF(s) differ:' % len(pdfs))
        lines += ['  %s: %s' % (case, text) for _, case, text in pdfs]
    if not lines:
        lines.append('Every %smeasurement and every %spixel that the engine draws of %s and %s agree.'
                     % ('other ' if printed_now or changed_metrics else '', 'other ' if changed_pictures else '',
                        old_name, new_name))
    if printed_now:
        lines.append('%d case(s) that %s could not print are printed now: %s.'
                     % (len(printed_now), old_name, ', '.join(printed_now)))
    if changed_metrics:
        lines.append('%d measurement(s) differ, which were changed on purpose:' % len(changed_metrics))
        lines += ['  %s: %s' % (case, text) for _, case, text in changed_metrics]
    if changed_pictures:
        lines.append('%d picture(s) differ, which were changed on purpose:' % len(changed_pictures))
        lines += ['  %s: %s' % (case, text) for _, case, text in changed_pictures]
    if changed_pdfs:
        lines.append('%d printed PDF(s) differ, which were changed on purpose:' % len(changed_pdfs))
        lines += ['  %s: %s' % (case, text) for _, case, text in changed_pdfs]
    if changed_lines:
        lines.append('%d printed PDF(s) differ in where a line lies, and in nothing else, which was changed on purpose:'
                     % len(changed_lines))
        lines += ['  %s: %s' % (case, text) for _, case, text in changed_lines]
    if theme:
        lines.append('%d picture(s) differ only where the desktop\'s theme draws, which --other-theme allows.'
                     % len(theme))
    if theme_pdfs:
        lines.append('%d printed PDF(s) of what the theme draws differ, with the same text, which it allows too.'
                     % len(theme_pdfs))
    if known_pdfs:
        lines.append('%d printed PDF(s) show in another way only what is known to be shown so since then:' % len(known_pdfs))
        lines += ['  %s: %s' % (case, text) for _, case, text in known_pdfs]
    return lines


def failing(found):
    """The differences that are ones: all but the theme's, what is known, what
    could not be printed before, and what was changed on purpose."""
    return [x for x in found if x[0] in ('metric', 'cases', 'pixels', 'pdf')]


# ----------------------------------------------------------------- running

def start_xvfb():
    xvfb = shutil.which('Xvfb')
    if not xvfb:
        raise RuntimeError('Xvfb is not installed')
    r, w = os.pipe()
    proc = subprocess.Popen([xvfb, '-displayfd', str(w), '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                            pass_fds=(w,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    os.close(w)
    number = b''
    while not number.endswith(b'\n'):
        ready, _, _ = select.select([r], [], [], 30)
        if not ready:
            proc.kill()
            raise RuntimeError('Xvfb did not start')
        chunk = os.read(r, 16)
        if not chunk:
            raise RuntimeError('Xvfb did not start')
        number += chunk
    os.close(r)
    return proc, ':' + number.decode().strip()


def lc_path(path):
    """A path as a script writes it: with forward slashes on Windows too."""
    return path.replace('\\', '/') if sys.platform == 'win32' else path


def file_list(names, repo=REPO):
    """Files of the repository as the script reads them: one path a line."""
    paths = [os.path.join(repo, *name.split('/')) for name in names]
    missing = [p for p in paths if not os.path.isfile(p)]
    if missing:
        raise RuntimeError('files the cases need are missing: %s' % ', '.join(missing))
    return '\n'.join(lc_path(p) for p in paths)


def font_list(repo=REPO):
    return file_list(FONTS, repo)


def runs_here():
    """Whether this system's engines can be run: Linux's, Windows' and macOS'."""
    return sys.platform.startswith('linux') or sys.platform in ('win32', 'darwin')


def pdf_library(engine):
    """The library an engine prints a PDF with: beside it in a build's
    output, in Support in a package. A Mac's engine is <app>/Contents/MacOS/
    <engine>, and its library is beside the app or, in some apps, in it."""
    name = 'revpdfprinter' + {'win32': '.dll', 'darwin': '.bundle'}.get(sys.platform, '.so')
    folder = os.path.dirname(engine)
    folders = [folder]
    if sys.platform == 'darwin':
        folders.append(os.path.normpath(os.path.join(folder, '..', '..', '..')))
    paths = [os.path.join(x, *y) for x in folders for y in ((name,), ('Support', name))]
    for path in paths:
        if os.path.exists(path):
            return path
    raise RuntimeError('%s cannot print a PDF: there is no %s' % (engine, ' and no '.join(paths)))


def run_engine(engine, out, timeout=600, more=None):
    """Runs the script in the engine, its results into the folder out
    (emptied first). Returns the engine's exit status, None when it had to
    be stopped. more: other environment variables for the script."""
    engine = os.path.abspath(engine)
    if not os.path.isfile(engine):
        raise RuntimeError('no engine at %s' % engine)
    library = pdf_library(engine)
    if sys.platform != 'darwin' and os.path.dirname(library) != os.path.dirname(engine):
        # An engine looks for it beside itself, which is where a standalone
        # has it: a copy of the two, for as long as the script runs
        with tempfile.TemporaryDirectory() as folder:
            for path in (engine, library):
                shutil.copy2(path, folder)
            return run_engine(os.path.join(folder, os.path.basename(engine)), out, timeout, more)
    out = os.path.abspath(out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    env = dict(os.environ)
    env.update({'OXT_DRAWING_OUT': lc_path(out), 'OXT_DRAWING_FONTS': font_list(),
                'OXT_DRAWING_PICTURES': file_list(PICTURES)}, **(more or {}))
    if sys.platform == 'darwin':
        # (an app is signed, so nothing is put into it: the script says where
        # the library is)
        env['OXT_DRAWING_PDF_LIBRARY'] = library
    xvfb = None
    if sys.platform not in ('win32', 'darwin'):
        xvfb, env['DISPLAY'] = start_xvfb()
        env.pop('WAYLAND_DISPLAY', None)
    try:
        try:
            proc = subprocess.run([engine, lc_path(SCRIPT)], cwd=out, env=env, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, timeout=timeout)
            code, output = proc.returncode, proc.stdout
        except subprocess.TimeoutExpired as e:
            code, output = None, e.stdout or b''
        with open(os.path.join(out, 'engine-output.txt'), 'wb') as f:
            f.write(output)
        return code
    finally:
        if xvfb is not None:
            xvfb.kill()
            xvfb.wait()


def run_and_read(engine, out, timeout):
    code = run_engine(engine, out, timeout)
    if code is None:
        raise NotARun('%s did not finish in %d seconds' % (engine, timeout))
    run = read_run(out)
    for line in run[2]:
        log('  ' + line)
    if len(run[3]) < MIN_PDFS:
        raise NotARun('%s printed only %d PDFs, where a whole run has at least %d' % (engine, len(run[3]), MIN_PDFS))
    return run


def summary(title, lines):
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            f.write('### %s\n\n```\n%s\n```\n' % (title, '\n'.join(lines)))


def finish(found, report, old_name, new_name, title='Drawing diff', printed=False, changed=()):
    lines = describe(found, old_name, new_name, printed)
    lines += not_needed([x[1] for x in found if x[0] in ('printed now', 'changed pdf')] +
                        [LINES + x[1] for x in found if x[0] in ('printed now', 'changed lines')] +
                        [ON_SCREEN + x[1] for x in found if x[0] == 'changed picture'] +
                        # (the text of such a one begins with the measurement's name)
                        ['%s%s/%s' % (MEASURED, x[1], x[2].split()[0]) for x in found if x[0] == 'changed metric'],
                        [x for x in changed if not x[0].startswith(ON_PAPER + (BEHIND_TEXT, DRAWN))])
    log('\n'.join(lines))
    found = failing(found)
    kinds = {x[0] for x in found}
    if report and os.path.isdir(report):
        if 'pixels' in kinds:
            log('The pictures that differ are in %s (.old.png, .new.png and .where.png, red where they differ).' % report)
        if 'pdf' in kinds:
            log('The PDFs that differ are in %s (.old.pdf and .new.pdf).' % report)
    summary(title, lines)
    if found and os.environ.get('GITHUB_ACTIONS') == 'true':
        print('::error title=%s::%d difference(s) between %s and %s' % (title, len(found), old_name, new_name))
    return DIFFERENT if found else SAME


def unsteady(unstable, who='The old engine'):
    """Reports that who did not make the same thing twice; the status."""
    lines = ['%s did not make %d thing(s) the same way twice, so they cannot show what a '
             'change did. Take them out of the cases or make them steady:' % (who, len(unstable))]
    lines += ['  %s: %s' % (case, text) for _, case, text in unstable]
    log('\n'.join(lines))
    summary('Drawing diff', lines)
    if os.environ.get('GITHUB_ACTIONS') == 'true':
        print('::error title=Drawing diff::%s does not draw %d case(s) the same way twice'
              % (who[0].lower() + who[1:], len(unstable)))
    return BROKEN


def check_engines(run, old, new, out, old_name='the old engine', new_name='the new engine', title='Drawing diff',
                  other_theme=False, printed=False, changed=()):
    """Runs two engines and reports how the new one differs from the old one; the
    status. run(engine, folder) runs one of them, and returns what read_run
    gives of the folder. How often the old one runs, and why: see the top, at
    check."""
    report, unstable = [os.path.join(out, name) for name in ('report', 'unstable')]
    for folder in (report, unstable):
        # (what an earlier check left there would be taken for this one's)
        shutil.rmtree(folder, ignore_errors=True)
    log('%s, %s:' % (sentence(old_name), old))
    olds = [run(old, os.path.join(out, 'old'))]
    log('%s again, to see that it draws the same way twice:' % sentence(old_name))
    olds.append(run(old, os.path.join(out, 'old-again')))
    log('%s, %s:' % (sentence(new_name), new))
    now = run(new, os.path.join(out, 'new'))
    unlike = []
    while True:
        # the cases that the new engine makes in another way than each run of the old one
        unlike += [{x[1] for x in failing(compare_runs(x, now, other_theme=other_theme, changed=changed))}
                   for x in olds[len(unlike):]]
        left = set.intersection(*unlike)
        if not left or len(olds) == MOST_RUNS:
            break
        log('It makes %s in another way than each of these runs. %s once more, to see whether it always makes %s so:' % (
            names(left), sentence(old_name), 'it' if len(left) == 1 else 'them'))
        olds.append(run(old, os.path.join(out, 'old-%d' % (len(olds) + 1))))
    for case in sorted(set.union(*unlike) - left):
        log('%s does not always make %s alike. In %d of its %d runs it is as %s makes it.' % (
            sentence(old_name), case, sum(case not in x for x in unlike), len(olds), new_name))
    # Of each case, the run that the new engine's is like, or else one that the
    # old engine made twice
    counts, never_twice = {case: next(x for x, y in zip(olds, unlike) if case not in y)
                           for case in set.union(*unlike) - left}, set()
    if left:
        pairs = [(a, {x[1] for x in compare_runs(a, b, changed=changed) if not x[0].startswith('changed ')})
                 for i, a in enumerate(olds) for b in olds[i + 1:]]
        for case in left:
            twice = [a for a, differ in pairs if case not in differ]
            if twice:
                counts[case] = twice[0]
            else:
                never_twice.add(case)
    if never_twice:
        return unsteady([x for x in compare_runs(olds[0], olds[1], unstable) if x[1] in never_twice], sentence(old_name))
    return finish(compare_runs(with_cases_of(olds[0], counts), now, report, other_theme, changed), report, old_name,
                  new_name, title, printed, changed)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command')
    sub.required = True
    p = sub.add_parser('run', help='run the cases in one engine')
    p.add_argument('--engine', required=True, help='the standalone engine to run')
    p.add_argument('--out', required=True, help='the folder for its results')
    p.add_argument('--timeout', type=int, default=600, help='seconds the engine may take')
    p = sub.add_parser('compare', help='compare two runs')
    p.add_argument('old')
    p.add_argument('new')
    p.add_argument('--report', help='a folder for the pictures that differ')
    p = sub.add_parser('check', help='run two engines and compare them')
    p.add_argument('--old', required=True, help='the standalone engine before the change')
    p.add_argument('--new', required=True, help='the standalone engine after it')
    p.add_argument('--out', required=True, help='the folder for the runs and the report')
    p.add_argument('--timeout', type=int, default=600, help='seconds each engine may take')
    for p in (sub.choices['compare'], sub.choices['check']):
        p.add_argument('--other-theme', action='store_true',
                       help='the engines draw their controls with two themes (GTK 2 and GTK 3): pixels may '
                            'differ where a theme draws, and nowhere else')
        p.add_argument('--changed', metavar='FILE', help='the cases that were changed on purpose, and why')
    args = ap.parse_args(argv)

    try:
        changed = read_changed(args.changed) if getattr(args, 'changed', None) else ()
        if args.command == 'run':
            if not runs_here():
                log('The drawing diff runs its engines on Linux, Windows and macOS only')
                return BROKEN
            metrics, pictures, _, pdfs = run_and_read(args.engine, args.out, args.timeout)
            log('%d cases, %d measurements, %d PDFs, in %s' % (len(pictures), len(metrics), len(pdfs), args.out))
            return SAME
        if args.command == 'compare':
            found = compare_runs(read_run(args.old), read_run(args.new), args.report, args.other_theme, changed)
            return finish(found, args.report, args.old, args.new, printed=True, changed=changed)
        if not runs_here():
            log('The drawing diff runs its engines on Linux, Windows and macOS only')
            return BROKEN
        return check_engines(lambda engine, out: run_and_read(engine, out, args.timeout), args.old, args.new, args.out,
                             other_theme=args.other_theme, printed=True, changed=changed)
    except (NotARun, RuntimeError) as e:
        log('The drawing diff could not be made: %s' % e)
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Drawing diff::%s' % str(e).replace('\n', ' '))
        return BROKEN


if __name__ == '__main__':
    # (its report can have the text of a card, in letters that Windows' code page has not)
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main())
