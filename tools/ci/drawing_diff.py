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
      (the runtime's Standalone, standalone-community in a build's output):
      on Linux on an X server of its own (Xvfb), on Windows on the desktop
      of whoever runs it. The engine's PDF library, revpdfprinter, must be
      beside it or, as in a package, in Support. The script writes
      metrics.txt, one <case>.png per case, the same card printed as
      <case>.pdf and log.txt into DIR. Exit status 0 when it made every
      case, 2 when it did not.

  python3 tools/ci/drawing_diff.py compare OLD NEW [--report DIR]
      Compares two such folders. Exit status 0 when they are the same, 1
      when anything differs, 2 when a folder is not a whole run.

  python3 tools/ci/drawing_diff.py check --old FILE --new FILE --out DIR
      Runs the old engine twice and the new engine once, and compares.
      The old engine's two runs must agree with each other first: a case
      that an engine does not make the same way twice cannot show what a
      change did, so it ends the check with status 2, by name, instead of
      being reported as a difference. Then old against new, as compare.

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
      The cases whose printed PDF was changed on purpose, with the reason
      (tools/ci/drawing-changed-windows.txt says how). Such a PDF may differ,
      and the old engine may make it another way each time. Everything else
      of the case is compared as always. An entry can also stand for the
      picture of a case: screen/<case>, whose pixels may differ then. Or for a
      page of --printer: printed/<case>, and printed-ideal/<case> with the
      stack's formatForPrinting set. There the text may differ, and nothing
      else.

  --printer NAME (check, on Windows)
      Prints the cards of the cases with this printer too, a page each,
      which is another way through the engine than a PDF's: with GDI, in
      the fonts that Windows has for it. It must be one that prints into
      files, as "Microsoft Print to PDF" does, which every Windows has.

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
    measurements (printed); one that the old engine could not print and the
    new one can is named, and is no difference. Neither is a line of text
    that is written in other pieces, each letter where it was: up to 0.2.10
    OXT-Beyond on Windows cuts one by chance.
  - Every page that --printer prints: its drawing, with the text as letters
    in their places, the fonts by their height and slope, and the pictures.
  - That both runs made the same cases: one that is missing or extra is a
    difference.

The web engine has the same check in tools/ci/drawing_diff_web.py and
OXT-Beyond's own Android engine in tools/ci/drawing_diff_android.py, which
run the same script there and use this file's comparison; they print no
PDF. What none of them covers yet, and so says nothing about, is macOS
(the plan's later step). The fonts are the repository's (FONTS), loaded by
the script, so the outlines are the same on every machine; the cases in
the engine's default font use the machine's, which is why both engines
must run on the same machine.

Only the Python 3 standard library is used.
"""

import argparse
import fnmatch
import hashlib
import os
import re
import select
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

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


# --------------------------------------------------- a line in other pieces

# The words of a page's drawing: a string, what a mark says of itself, a
# string in hexadecimal digits, the ends of a list, a name, number or operator
WORD = re.compile(rb'\((?:[^()\\]|\\.)*\)|<<.*?>>|<[0-9A-Fa-f\s]*>|[][]|[^][\s()<>]+', re.DOTALL)

# What sets the colour of a shape and of a line, how a line is drawn, and how
# both are laid over what is there
FILL, STROKE = (b'g', b'rg', b'k', b'cs', b'sc', b'scn'), (b'G', b'RG', b'K', b'CS', b'SC', b'SCN')
LINE, BOTH = (b'w', b'J', b'j', b'M', b'd'), (b'gs', b'i', b'ri')


def placed(inner, outer):
    """The matrix of what is in inner, which is in outer."""
    a, b, c, d, e, f = inner
    p, q, r, s, t, u = outer
    return a * p + b * r, a * q + b * s, c * p + d * r, c * q + d * s, e * p + f * r + t, e * q + f * s + u


def letter_widths(objects):
    """The fonts of a PDF by the names that its drawings use: how many bytes a
    letter is, the first one that has a width, and the widths, in sizes."""
    fonts = {}
    for says, _ in objects.values():
        for name, number in re.findall(rb'/(f-\d+-\d+) (\d+) 0 R', says):
            font, size, first = objects[int(number)][0], 1, 0
            inner = re.search(rb'/DescendantFonts \[ *(\d+) 0 R', font)
            if inner:
                size, widths = 2, re.search(rb'/W \[ *0 \[([^]]*)\]', objects[int(inner.group(1))][0])
            else:
                first, widths = int(re.search(rb'/FirstChar (\d+)', font).group(1)), re.search(rb'/Widths \[([^]]*)\]', font)
            matrix = re.search(rb'/FontMatrix \[ *(\S+)', font)
            unit = float(matrix.group(1)) if matrix else 0.001
            fonts[name] = size, first, [float(x) * unit for x in widths.group(1).split()]
    return fonts


def string_bytes(word):
    """The bytes that a string in a drawing stands for."""
    if word[:1] == b'<':
        return bytes.fromhex(b''.join(word[1:-1].split()).decode('ascii'))

    def plain(found):
        x = found.group(1)
        # (a line that is too long goes on behind a backslash)
        return bytes([int(x, 8)]) if x.isdigit() else x.strip(b'\r\n')
    return re.sub(rb'\\([0-7]{3}|\r?\n|.)', plain, word[1:-1], flags=re.DOTALL)


def painted(drawing, fonts=None):
    """What a page's drawing, or a group's, paints, in its order: a list of
    (what, how, where), a shape or a picture with its place, or one letter,
    whose where is its matrix and how many are before it in its piece. Where a
    letter is cut off (the clip) is left out: each piece says it anew. Without
    fonts, which letter_widths gives, no letters are in it."""
    out, stack, words, path, clip, text = [], [], [], (), None, False
    state = {'in': (1, 0, 0, 1, 0, 0), 'clip': ()}

    def paint(what, keys, where=None):
        out.append((what, tuple(state.get(x) for x in keys), where))

    for word in WORD.findall(drawing):
        if word[:1] in b'(<[]/+-.0123456789':
            words.append(word)
            continue
        text = word == b'BT' or text and word != b'ET'
        if text and fonts is None:
            pass
        elif word == b'q':
            stack.append(dict(state))
        elif word == b'Q':
            state = stack.pop()
        elif word == b'cm':
            state['in'] = placed([float(x) for x in words], state['in'])
        elif word in (b'm', b'l', b'c', b'v', b'y', b'h', b're'):
            path += (word,) + tuple(words),
        elif word in (b'W', b'W*'):
            clip = word
        elif word in (b'n', b'f', b'f*', b'B', b'B*', b'b', b'b*', b'S', b's'):
            if word != b'n':
                paint((word, path), ('in', 'clip') + BOTH + (() if word in b'Ss' else FILL) +
                      (() if word in b'f*' else STROKE + LINE))
            if clip:
                state['clip'] += (clip, path, state['in']),
            path, clip = (), None
        elif word in (b'Do', b'sh'):
            paint((word, words[0]), ('in', 'clip') + BOTH + FILL)
        elif word in (b'BDC', b'BMC'):
            paint((word,) + tuple(words), ())
        elif word == b'EMC':
            if out[-1][0][0] in (b'BDC', b'BMC'):
                out.pop()   # (what it marks is outside of the picture)
            else:
                paint((word,), ())
        elif word in (b'Tm', b'Td'):
            numbers = [float(x) for x in words]
            line = placed([1, 0, 0, 1] + numbers, line) if word == b'Td' else numbers
            at, before = line, 0
        elif word == b'Tf':
            font, size = words[0][1:], float(words[1])
        elif word in (b'Tj', b'TJ'):
            length, first, widths = fonts[font]
            for x in words:
                if x[:1] in b'(<':
                    x = string_bytes(x)
                    for letter in (int.from_bytes(x[i:i + length], 'big') for i in range(0, len(x), length)):
                        paint((b'letter', font, letter), BOTH + FILL, (placed(at, state['in']), before))
                        at, before = placed((1, 0, 0, 1, widths[letter - first] * size, 0), at), before + 1
                elif x not in (b'[', b']'):
                    at = placed((1, 0, 0, 1, -float(x) * size / 1000, 0), at)
        elif word in FILL + STROKE + LINE + BOTH:
            for x in FILL if word in FILL[:4] else STROKE if word in STROKE[:4] else ():
                state.pop(x, None)
            state[word] = tuple(words)
        elif word not in (b'BT', b'ET'):
            raise ValueError('a drawing with %r' % word)
        words = []
    return out


def in_other_pieces(old, new):
    """Whether two PDF files that differ do so only in the pieces that a line of
    text is written in: the same letters, in the same fonts and colours and at
    the same places, and all else the same. A letter's place follows from where
    its piece begins and from the widths before it, which the file has in
    thousandths of the size, cut off. A letter that is less than three
    thousandths beside it is left there."""
    try:
        old, new = read_pdf(old), read_pdf(new)
        for number in set(old) | set(new):
            if old.get(number) == new.get(number):
                continue
            if old[number][0] != new[number][0] or not pdf_part(old, number).startswith(('the drawing', 'a group')):
                return False
            was, now = [painted(x[number][1], letter_widths(x)) for x in (old, new)]
            if [x[:2] for x in was] != [x[:2] for x in now]:
                return False
            for (at, before), (at_now, before_now) in ((x[2], y[2]) for x, y in zip(was, now) if x[2]):
                size = max(abs(x) for x in at[:4])
                if max(abs(x - y) for x, y in zip(at, at_now)) > size * (max(before, before_now) + 6) / 1000:
                    return False
        return True
    except (ValueError, LookupError, AttributeError, TypeError, UnboundLocalError):
        return False   # (what is not understood here is a difference)


# ----------------------------------------------------- pages from a printer

# The files that the script prints: with the formatForPrinting as it is, and set
PRINTED = ('printed', 'printed-ideal')


def printed_pages(data):
    """The pages of a file that a Windows printer has made, in their order: a
    list of (what the page says of itself, its drawing). In the drawing each
    picture is named by what is in it, and each font by what it says of its
    height and slope: which letters it has follows from the other pages."""
    objects, names, pages = read_pdf(data), {}, []

    def named(number):
        if number not in names:
            says, body = objects[number]
            if b'/Type /Font' in says:
                says = b' '.join(re.findall(rb'/(?:Ascent|CapHeight|Descent|Flags|ItalicAngle) \S+', says))
            names[number] = hashlib.sha256(re.sub(rb'\d+ 0 R', b'R', says) + (body or b'')).hexdigest()[:16].encode()
        return b'/' + names[number]

    def walk(number):
        says = objects[number][0]
        kids = re.search(rb'/Kids \[([^]]*)\]', says)
        if kids:
            for kid in re.findall(rb'(\d+) 0 R', kids.group(1)):
                walk(int(kid))
            return
        parts = re.search(rb'/Contents (\[[^]]*\]|\d+ 0 R)', says).group(1)
        drawing = b''.join(objects[int(x)][1] for x in re.findall(rb'(\d+) 0 R', parts))
        has = dict(re.findall(rb'(/(?:F|Image)\d+) (\d+) 0 R', objects[int(re.search(rb'/Resources (\d+) 0 R', says).group(1))][0]))
        drawing = re.sub(rb'/(?:F|Image)\d+\b', lambda x: named(int(has[x.group()])), drawing)
        pages.append((re.sub(rb'\d+ 0 R', b'R', says), drawing))

    walk(next(n for n, (says, _) in objects.items() if b'/Type /Pages' in says and b'/Parent' not in says))
    return pages


def read_printed(folder):
    """The pages that a printer made of the cases, a dict of '<file>/<case>' to
    what printed_pages gives. NotARun when they are not all there."""
    with open(os.path.join(folder, 'log.txt'), encoding='utf-8', errors='replace') as f:
        lines = [x.rstrip('\r\n') for x in f if x.strip()]
    said = [x for x in lines if x.startswith('ERROR')] or ([] if lines[-1:] and lines[-1].startswith('DONE') else lines[-1:] or ['nothing'])
    if said:
        raise NotARun('%s: the script ended with %s' % (folder, '; '.join(said)[:600]))
    pages = {}
    for job in PRINTED:
        cases = [x.split()[3] for x in lines if x.startswith('PAGE %s ' % job)]
        try:
            with open(os.path.join(folder, job + '.pdf'), 'rb') as f:
                found = printed_pages(f.read())
        except (OSError, ValueError, LookupError, AttributeError, StopIteration, zlib.error) as e:
            raise NotARun('%s: %s.pdf could not be read: %s' % (folder, job, e))
        if len(found) != len(cases) or len(cases) < MIN_CASES:
            raise NotARun('%s: %s.pdf has %d pages, and the script printed %d' % (folder, job, len(found), len(cases)))
        pages.update(('%s/%s' % (job, case), page) for case, page in zip(cases, found))
    return pages


def compare_printed(old, new, changed=()):
    """The differences between the pages of two engines (as read_printed gives
    them), like compare_runs': kind 'page' or 'cases', and 'changed page' for
    one that differs in its text alone, where changed has an entry for it."""
    found = []
    for case in list(old) + [x for x in new if x not in old]:
        if case not in old or case not in new:
            found.append(('cases', case, 'its page is printed by the %s engine only' % ('old' if case in old else 'new')))
        elif old[case] != new[case]:
            (was_says, was), (now_says, now) = old[case], new[case]
            why = why_changed(case, changed)
            if why and was_says == now_says and painted(was) == painted(now):
                found.append(('changed page', case, why[1]))
            else:
                if was_says != now_says:
                    was, now = was_says, now_says
                found.append(('page', case, '`%s` was, `%s` is' % first_difference(was, now)))
    return found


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

def read_changed(path):
    """The cases of a --changed file, a list of (pattern, reason)."""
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
    """The entry of a --changed file that stands for a case, or None."""
    return next((x for x in changed if fnmatch.fnmatchcase(case, x[0])), None)


def not_needed(found, changed, printer=False):
    """The lines that say which entries of a --changed file nothing needed. An
    entry for the pages of a printer is left out when none has printed any."""
    cases = [case for kind, case, _ in found if kind in ('changed pdf', 'printed now', 'changed page')]
    cases += ['screen/' + case for kind, case, _ in found if kind == 'changed picture']
    left = [pattern for pattern, _ in changed if (printer or not pattern.startswith(PRINTED)) and
            not any(fnmatch.fnmatchcase(case, pattern) for case in cases)]
    return ['Nothing needed these entries of the --changed file any more: %s.' % ', '.join(left)] if left else []


def without_changed(run, changed):
    """A run without what there is of the PDFs that were changed on purpose."""
    metrics, pictures, info, pdfs = run
    return ({key: value for key, value in metrics.items() if key[1] != 'printed' or not why_changed(key[0], changed)},
            pictures, info, {case: path for case, path in pdfs.items() if not why_changed(case, changed)})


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
    These kinds are no differences (see failing): 'printed now', a case that
    only the new engine could print; 'pieces', a PDF whose lines of text are
    in other pieces; 'changed pdf' and 'changed picture', one that changed,
    the entries of a --changed file, stands for; and with other_theme 'theme',
    a picture that differs only where the desktop's theme draws, and 'theme
    pdf', a PDF of such a case that has the same text."""
    old_metrics, old_pictures, _, old_pdfs = old
    new_metrics, new_pictures, _, new_pdfs = new
    found = []
    for key in old_metrics:
        if key not in new_metrics:
            found.append(('cases', key[0], '%s is measured by the old engine only' % key[1]))
        elif old_metrics[key] != new_metrics[key]:
            kind = 'printed now' if key[1] == 'printed' and new_metrics[key] == 'yes' else 'metric'
            found.append((kind, key[0], '%s was %s and is %s' % (key[1], short(old_metrics[key]),
                                                                 short(new_metrics[key]))))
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
            kind, why = 'pixels', why_changed('screen/' + case, changed)
            text = ('%d pixels differ (%.2f%%), by up to %d of 255 in a channel, within %d,%d,%d,%d'
                    % ((diff['pixels'], share, diff['largest']) + diff['box']))
            if why:
                kind, text = 'changed picture', '%s (%s)' % (why[1], text)
            found.append((kind, case, text))
        if report:
            os.makedirs(report, exist_ok=True)
            shutil.copyfile(old_pictures[case], os.path.join(report, case + '.old.png'))
            shutil.copyfile(new_pictures[case], os.path.join(report, case + '.new.png'))
            if 'mask' in diff:
                with open(os.path.join(report, case + '.where.png'), 'wb') as f:
                    f.write(write_png(a[0], a[1], diff['mask']))
    printed_now = [x[1] for x in found if x[0] == 'printed now']
    for case in sorted((set(old_pdfs) | set(new_pdfs)) - set(printed_now)):
        if case not in new_pdfs or case not in old_pdfs:
            found.append(('cases', case, 'its PDF is made by the %s engine only' % ('old' if case in old_pdfs else 'new')))
            continue
        with open(old_pdfs[case], 'rb') as f, open(new_pdfs[case], 'rb') as g:
            data = f.read(), g.read()
        kind, why = 'pdf', why_changed(case, changed)
        try:
            text = compare_pdfs(*data)
            if text and other_theme and (case, 'themedAreas') in old_metrics:
                if pdf_text(read_pdf(data[0])) == pdf_text(read_pdf(data[1])):
                    found.append(('theme pdf', case, 'its PDF differs, and not in the text'))
                    continue
                text = 'the text or its fonts; ' + text
            elif text and why:
                kind, text = 'changed pdf', why[1]
            elif text and in_other_pieces(*data):
                kind = 'pieces'
        except (ValueError, KeyError, AttributeError, zlib.error) as e:
            text = 'a PDF could not be read: %s' % e
        if not text:
            continue
        found.append((kind, case, text))
        if report:
            os.makedirs(report, exist_ok=True)
            shutil.copyfile(old_pdfs[case], os.path.join(report, case + '.old.pdf'))
            shutil.copyfile(new_pdfs[case], os.path.join(report, case + '.new.pdf'))
    return found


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
    printed_now = [x[1] for x in found if x[0] == 'printed now']
    pieces = [x[1] for x in found if x[0] == 'pieces']
    changed = [x for x in found if x[0] == 'changed pdf']
    changed_pictures = [x for x in found if x[0] == 'changed picture']
    pages = [x for x in found if x[0] == 'page']
    changed_pages = [x for x in found if x[0] == 'changed page']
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
    if pages:
        lines.append('%d page(s) of the printer differ:' % len(pages))
        lines += ['  %s: %s' % (case, text) for _, case, text in pages]
    if not lines:
        lines.append('Every %smeasurement and every %spixel that the engine draws of %s and %s agree.'
                     % ('other ' if printed_now else '', 'other ' if changed_pictures else '', old_name, new_name))
    if printed_now:
        lines.append('%d case(s) that %s could not print are printed now: %s.'
                     % (len(printed_now), old_name, ', '.join(printed_now)))
    if pieces:
        lines.append('%d printed PDF(s) have a line of text in other pieces, with each letter where it was: %s.'
                     % (len(pieces), ', '.join(pieces)))
    if changed_pictures:
        lines.append('%d picture(s) differ, which were changed on purpose:' % len(changed_pictures))
        lines += ['  %s: %s' % (case, text) for _, case, text in changed_pictures]
    if changed:
        lines.append('%d printed PDF(s) differ, which were changed on purpose:' % len(changed))
        lines += ['  %s: %s' % (case, text) for _, case, text in changed]
    for reason in sorted({x[2] for x in changed_pages}):
        lines.append('%d page(s) of the printer differ in their text, which was changed on purpose: %s'
                     % (len([x for x in changed_pages if x[2] == reason]), reason))
    if theme:
        lines.append('%d picture(s) differ only where the desktop\'s theme draws, which --other-theme allows.'
                     % len(theme))
    if theme_pdfs:
        lines.append('%d printed PDF(s) of what the theme draws differ, with the same text, which it allows too.'
                     % len(theme_pdfs))
    return lines


def failing(found):
    """The differences that are ones."""
    return [x for x in found if x[0] in ('metric', 'cases', 'pixels', 'pdf', 'page')]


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
    """Whether this system's engines can be run: Linux's and Windows'."""
    return sys.platform.startswith('linux') or sys.platform == 'win32'


def pdf_library(engine):
    """The library an engine prints a PDF with: beside it in a build's
    output, in Support in a package."""
    name = 'revpdfprinter' + ('.dll' if sys.platform == 'win32' else '.so')
    paths = [os.path.join(os.path.dirname(engine), *x) for x in ((name,), ('Support', name))]
    for path in paths:
        if os.path.isfile(path):
            return path
    raise RuntimeError('%s cannot print a PDF: there is no %s' % (engine, ' and no '.join(paths)))


def run_engine(engine, out, timeout=600, printer=None):
    """Runs the script in the engine, its results into the folder out
    (emptied first). Returns the engine's exit status, None when it had to
    be stopped. With the name of a printer it prints the cases with that."""
    engine = os.path.abspath(engine)
    if not os.path.isfile(engine):
        raise RuntimeError('no engine at %s' % engine)
    library = pdf_library(engine)
    if os.path.dirname(library) != os.path.dirname(engine):
        # An engine looks for it beside itself, which is where a standalone
        # has it: a copy of the two, for as long as the script runs
        with tempfile.TemporaryDirectory() as folder:
            for path in (engine, library):
                shutil.copy2(path, folder)
            return run_engine(os.path.join(folder, os.path.basename(engine)), out, timeout, printer)
    out = os.path.abspath(out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    env = dict(os.environ)
    env.update({'OXT_DRAWING_OUT': lc_path(out), 'OXT_DRAWING_FONTS': font_list(),
                'OXT_DRAWING_PICTURES': file_list(PICTURES), 'OXT_DRAWING_PRINTER': printer or ''})
    xvfb = None
    if sys.platform != 'win32':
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


def wait_for_file(path, seconds=120):
    """Waits until Windows has written the file of a print job, a PDF or PostScript,
    which it does in its own time, after the script has closed the job."""
    end = time.time() + seconds
    while time.time() < end:
        try:
            with open(path, 'rb') as f:
                f.seek(-20, os.SEEK_END)
                if f.read().rstrip(b'\r\n\x04').endswith(b'%%EOF'):
                    return
        except OSError:
            pass   # (not there yet, or nobody else may read it yet)
        time.sleep(0.2)


def run_and_read_printed(engine, out, timeout, printer):
    if run_engine(engine, out, timeout, printer) is None:
        raise NotARun('%s did not print in %d seconds' % (engine, timeout))
    for job in PRINTED:
        wait_for_file(os.path.join(out, job + '.pdf'))
    return read_printed(out)


def summary(title, lines):
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if path:
        with open(path, 'a', encoding='utf-8') as f:
            f.write('### %s\n\n```\n%s\n```\n' % (title, '\n'.join(lines)))


def finish(found, report, old_name, new_name, title='Drawing diff', printed=False, notes=()):
    lines = describe(found, old_name, new_name, printed) + list(notes)
    log('\n'.join(lines))
    found = failing(found)
    if found and report:
        log('The pictures that differ are in %s (.old.png, .new.png and .where.png, red where they differ).' % report)
        if printed:
            log('So are the PDFs that do (.old.pdf and .new.pdf).')
        if any(x[0] == 'page' for x in found):
            log('The pages of the printer are in the folders old-printer and new-printer beside it.')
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
    p.add_argument('--printer', metavar='NAME', help='a printer of Windows that prints into files, to print with too')
    for p in (sub.choices['compare'], sub.choices['check']):
        p.add_argument('--other-theme', action='store_true',
                       help='the engines draw their controls with two themes (GTK 2 and GTK 3): pixels may '
                            'differ where a theme draws, and nowhere else')
        p.add_argument('--changed', metavar='FILE', help='the cases that were changed on purpose')
    args = ap.parse_args(argv)

    try:
        changed = read_changed(args.changed) if args.command != 'run' and args.changed else []
        if args.command == 'run':
            if not runs_here():
                log('The drawing diff runs its engines on Linux and Windows only')
                return BROKEN
            metrics, pictures, _, pdfs = run_and_read(args.engine, args.out, args.timeout)
            log('%d cases, %d measurements, %d PDFs, in %s' % (len(pictures), len(metrics), len(pdfs), args.out))
            return SAME
        if args.command == 'compare':
            found = compare_runs(read_run(args.old), read_run(args.new), args.report, args.other_theme, changed)
            return finish(found, args.report, args.old, args.new, printed=True, notes=not_needed(found, changed))
        if not runs_here():
            log('The drawing diff runs its engines on Linux and Windows only')
            return BROKEN
        if args.printer and sys.platform != 'win32':
            raise RuntimeError('--printer is for Windows')
        report, unstable_report = [os.path.join(args.out, name) for name in ('report', 'unstable')]
        for folder in (report, unstable_report):
            # (what an earlier check left there would be taken for this one's)
            shutil.rmtree(folder, ignore_errors=True)
        log('The old engine, %s:' % args.old)
        old = run_and_read(args.old, os.path.join(args.out, 'old'), args.timeout)
        log('The old engine again, to see that it draws the same way twice:')
        again = run_and_read(args.old, os.path.join(args.out, 'old-again'), args.timeout)
        unstable = compare_runs(without_changed(old, changed), without_changed(again, changed), unstable_report)
        unstable = [x for x in unstable if x[0] != 'pieces']
        if unstable:
            return unsteady(unstable)
        log('The new engine, %s:' % args.new)
        new = run_and_read(args.new, os.path.join(args.out, 'new'), args.timeout)
        found = compare_runs(old, new, report, args.other_theme, changed)
        if args.printer:
            log('Both engines again, with the printer "%s":' % args.printer)
            old, new = [run_and_read_printed(engine, os.path.join(args.out, name), args.timeout, args.printer)
                        for name, engine in (('old-printer', args.old), ('new-printer', args.new))]
            log('  %d pages' % len(old))
            pages = compare_printed(old, new, changed)
            if failing(pages):
                log('The old engine again, to see that it prints the same way twice:')
                again = run_and_read_printed(args.old, os.path.join(args.out, 'old-printer-again'), args.timeout,
                                             args.printer)
                unstable = failing(compare_printed(old, again, changed))
                if unstable:
                    return unsteady(unstable)
            found += pages
        return finish(found, report, 'the old engine', 'the new engine', printed=True,
                      notes=not_needed(found, changed, bool(args.printer)))
    except (NotARun, RuntimeError) as e:
        log('The drawing diff could not be made: %s' % e)
        if os.environ.get('GITHUB_ACTIONS') == 'true':
            print('::error title=Drawing diff::%s' % str(e).replace('\n', ' '))
        return BROKEN


if __name__ == '__main__':
    sys.exit(main())
