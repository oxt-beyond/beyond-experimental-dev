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

"""What the pages of a PDF show, and whether two PDFs show the same.

The drawing diff (tools/ci/drawing_diff.py) compares the PDFs that two
engines print object by object, which holds them to the byte as long as one
version of cairo writes both. Another version writes the same page in other
words: from its top down instead of from its bottom up, with a font as it is
instead of redrawn, with its links in another place of the file. And one version
writes an area and its line as one thing where both have the same path, which a
gradient is a pattern of then. This module reads the words and compares what
they say.

  python3 tools/ci/pdf_page.py FILE
      Lists what the pages of a PDF show, mark by mark.

  python3 tools/ci/pdf_page.py OLD NEW
      Says what NEW shows that OLD does not, and the other way round. Exit
      status 0 when they show the same, 1 when they do not.

A page is a list of marks, in the order in which they are drawn: letters,
areas, lines, pictures, gradients, and groups of these. Two pages are the
same when each mark of one is the same as the mark at its place in the other:

  - a letter: the characters behind it (what is copied and searched for), its
    place and size, its font's name, and its shape. The shape is what its
    outline measures: its box, its area and the middle of that. Shapes of
    TrueType and CFF fonts can be compared with each other;
  - an area and a line: the path, and the line's width, ends, corners and
    dashes;
  - a picture: every pixel, its place and size;
  - a gradient: its place, and its colours along the way;
  - each mark: its colour or its transparency, its ink (PDF's blend mode), and
    what is cut away from it.

Then the pages' sizes, their links and where these lead, the named places, the
bookmarks, and what the document says of itself, but for when and with what it
was made. Places may differ by NEAR points and colours by SHADE, because the
numbers in a PDF are rounded.

One thing is known to differ and is no difference here: up to version 1.15.2,
cairo cut the width of a letter to a whole thousandth of its size, so that the
letters of a line stood a little further left, the more of them were before
them. When the widths of one of the documents are such, a letter's place is
compared as if none before it in its line had a width, and its own width to
within ROUGH thousandths.

In a picture that cairo drew itself, of a page that PDF cannot say in another
way, the pixels at the end of a shape may differ by up to EDGE: they are a
mixture, which another version mixes in another way.

What is not known here (an operator, a kind of font) is an error, never the
same. Only the Python 3 standard library is used.
"""

import argparse
import copy
import math
import re
import struct
import sys
import zlib

# How far apart two places can be that are the same, in points (1/72 inch),
# and two shades of a colour (1 is the whole of it: this is less than one of
# the 255 steps of a screen's)
NEAR = 0.02
SHADE = 0.003

# How far apart two shapes of a letter can be, in thousandths of its size (a
# font that is redrawn has its outline's points on whole thousandths), and two
# widths where one is rounded
SHAPE = 2.5
ROUGH = 2.0

# How far apart two shades of a picture's pixel can be, of 255, where cairo
# drew the picture itself and a shape in it ends: a quarter of the whole
EDGE = 64

# What reading a file raises that is not a PDF, is damaged, or has something in
# it that is not known here
UNREADABLE = (ValueError, KeyError, IndexError, TypeError, AttributeError, struct.error, zlib.error)


# ------------------------------------------------------------------ the file

class Name(str):
    """A name of a PDF: /Name."""


class Word(str):
    """A word of a PDF that is not a value: an operator, or true, false, null."""


class Ref(int):
    """The number of an object, in the place of what it says: 5 0 R."""


SPACE = rb'(?:[\0\t\n\f\r ]|%[^\r\n]*)*'
TOKEN = re.compile(SPACE + rb'''(?:
    (?P<ref>\d+[ ]\d+[ ]R\b)
  | (?P<number>[-+]?(?:\d+\.?\d*|\.\d+))
  | /(?P<name>[^\0\t\n\f\r ()<>\[\]{}/%]*)
  | (?P<open><<|\[|\()
  | (?P<close>>>|\])
  | <(?P<hex>[0-9A-Fa-f\0\t\n\f\r ]*)>
  | (?P<word>[^\0\t\n\f\r ()<>\[\]{}/%]+)
  | (?P<end>\Z))''', re.VERBOSE)
STRING = re.compile(rb'(?P<text>[^()\\]+)|\\(?P<octal>[0-7]{1,3})|\\(?P<char>\r\n|.)|(?P<bracket>[()])', re.DOTALL)
ESCAPES = {b'n': b'\n', b'r': b'\r', b't': b'\t', b'b': b'\b', b'f': b'\f', b'\n': b'', b'\r': b'', b'\r\n': b''}


def string(data, at):
    """The string that a bracket began before a place, and where it ends."""
    out, depth = [], 1
    while True:
        found = STRING.match(data, at)
        if not found:
            raise ValueError('a string that does not end')
        at = found.end()
        kind, text = found.lastgroup, found.group(found.lastgroup)
        if kind == 'octal':
            text = bytes([int(text, 8) & 0xff])
        elif kind == 'char':
            text = ESCAPES.get(text, text)
        elif kind == 'bracket':
            depth += 1 if text == b'(' else -1
            if not depth:
                return b''.join(out), at
        out.append(text)


def values(data, at=0):
    """Each value in a PDF's data from a place on, and where it ends: numbers,
    strings (as bytes), names, lists, dicts, and the words between them."""
    nested = []
    while True:
        found = TOKEN.match(data, at)
        if not found:
            raise ValueError('data that is not a PDF\'s: %r' % data[at:at + 20])
        at = found.end()
        kind, text = found.lastgroup, found.group(found.lastgroup)
        if kind == 'number':
            value = float(text) if b'.' in text else int(text)
        elif kind == 'word':
            value = {b'true': True, b'false': False, b'null': None}.get(text, Word(text.decode('latin-1')))
        elif kind == 'name':
            value = Name(re.sub(rb'#([0-9A-Fa-f]{2})', lambda m: bytes([int(m.group(1), 16)]), text).decode('latin-1'))
        elif kind == 'ref':
            value = Ref(text.split()[0])
        elif kind == 'hex':
            digits = re.sub(rb'[^0-9A-Fa-f]', b'', text).decode()
            value = bytes.fromhex(digits + '0' * (len(digits) % 2))
        elif text == b'(':
            value, at = string(data, at)
        elif kind == 'open':
            nested.append([])
            continue
        elif kind == 'close':
            if not nested:
                raise ValueError('a list that ends and did not begin')
            value = nested.pop()
            if text == b'>>':
                value = dict(zip(value[::2], value[1::2]))
        elif nested:
            raise ValueError('a list that does not end')
        else:
            return
        if nested:
            nested[-1].append(value)
        else:
            yield value, at


class Document:
    """A PDF file's objects."""

    def __init__(self, data):
        start = data.rfind(b'startxref')
        at = int(data[start + 9:].split()[0]) if start >= 0 else 0
        table = re.compile(rb'\s*xref\s+0 (\d+)\s+').match(data, at)
        if data[:5] != b'%PDF-' or not table:
            raise ValueError('not a PDF file, or one of a kind that is not known here')
        self.data, self.places, self.read = data, {}, {}
        self.rough = False              # (whether letters' widths are only known roughly)
        for number in range(int(table.group(1))):
            entry = data[table.end() + 20 * number:table.end() + 20 * number + 18]
            if entry[17:18] == b'n':
                self.places[number] = int(entry[:10])
        end = data.index(b'trailer', table.end() + 20 * int(table.group(1)))
        self.trailer = next(values(data, end + 7))[0]
        self.root = self.get(self.trailer['Root'])

    def get(self, value):
        """A value, or what the object says whose number is in its place: for one
        with data, a dict that has the data under the key None."""
        if not isinstance(value, Ref):
            return value
        if value not in self.read:
            begin = re.compile(rb'\s*%d 0 obj\b' % value).match(self.data, self.places.get(value, len(self.data)))
            if not begin:
                raise ValueError('object %d is not where the file says' % value)
            said, at = next(values(self.data, begin.end()))
            stream = re.compile(rb'\s*stream\r?\n').match(self.data, at)
            if stream:
                body = self.data[stream.end():stream.end() + self.get(said['Length'])]
                said = dict(said)
                if said.get('Filter') == 'FlateDecode':
                    body = zlib.decompress(body)
                elif 'Filter' in said and said['Filter'] != 'DCTDecode':
                    raise ValueError('data packed as %s' % said['Filter'])
                said[None] = body
            self.read[value] = said
        return self.read[value]

    def whole_widths(self):
        """Whether every letter is a whole number of thousandths wide."""
        widths = []
        for number in self.places:
            said = self.get(Ref(number))
            if isinstance(said, dict) and said.get('Type') == 'Font' and said.get('Subtype') != 'Type3':
                listed = [said.get('Widths', []), said.get('W', [])]
                while listed:
                    value = self.get(listed.pop())
                    if isinstance(value, list):
                        listed += value
                    else:
                        widths.append(value)
        return bool(widths) and all(float(x).is_integer() for x in widths)


# ------------------------------------------------------------------- places

EVERYWHERE = (-1e9, -1e9, 1e9, 1e9)


def times(m, n):
    """The matrix that does what m does, then what n does."""
    return (m[0] * n[0] + m[1] * n[2], m[0] * n[1] + m[1] * n[3], m[2] * n[0] + m[3] * n[2],
            m[2] * n[1] + m[3] * n[3], m[4] * n[0] + m[5] * n[2] + n[4], m[4] * n[1] + m[5] * n[3] + n[5])


def put(m, x, y):
    """Where a matrix puts a point."""
    return m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]


def box_of(points):
    """The smallest box around points: left, bottom, right, top."""
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    return (min(xs), min(ys), max(xs), max(ys)) if xs else None


def put_box(m, box):
    """The box around a box that a matrix has put somewhere."""
    left, bottom, right, top = box
    return box_of([put(m, x, y) for x in (left, right) for y in (bottom, top)])


def common(a, b):
    """The box that two boxes have in common, None if there is none."""
    box = max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3])
    return box if box[0] <= box[2] and box[1] <= box[3] else None


def grown(box, by):
    return box[0] - by, box[1] - by, box[2] + by, box[3] + by


def path_box(path):
    """A box around a path."""
    return box_of([p for part in path for p in part[1]])


def rectangle(path):
    """The box that a path is, None when it is another shape."""
    corners = [p for part in path for p in part[1]]
    if ''.join(part[0] for part in path) not in ('mlllh', 'mllll', 'mllllh') or (
            len(corners) == 5 and corners.pop() != corners[0]):
        return None
    for i in range(4):
        (ax, ay), (bx, by) = corners[i], corners[(i + 1) % 4]
        if (abs(ax - bx) if (i % 2 == 0) == (abs(corners[0][0] - corners[1][0]) < 1e-6) else abs(ay - by)) > 1e-6:
            return None
    return box_of(corners)


# -------------------------------------------------------------------- shapes

def measure(outline):
    """What an outline measures: its box, its area, and the middle of that. An
    outline is a list of closed lines, each a list of curves of 2, 3 or 4
    points (a line, and TrueType's and CFF's curves), one from where the last
    ended. The areas are the integrals over the curves, not approximations."""
    area = middle_x = middle_y = 0.0
    points = []
    for line in outline:
        for curve in line:
            if len(curve) == 3:     # (as the curve of CFF that it is too)
                a, b, c = curve
                curve = (a, ((a[0] + 2 * b[0]) / 3, (a[1] + 2 * b[1]) / 3),
                         ((c[0] + 2 * b[0]) / 3, (c[1] + 2 * b[1]) / 3), c)
            if len(curve) == 2:
                (ax, ay), (bx, by) = curve
                cross = ax * by - bx * ay
                area += cross / 2
                middle_x += (ax + bx) * cross / 6
                middle_y += (ay + by) * cross / 6
                points += curve
                continue
            # A curve's area is that between its ends and the origin, by Gauss's
            # formula, which is exact for what is integrated: x y' - y x' and
            # that times x or y, of the eighth degree at most
            for t, weight in GAUSS:
                s = 1 - t
                (ax, ay), (bx, by), (cx, cy), (dx, dy) = curve
                k0, k1, k2, k3 = s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t
                x, y = k0 * ax + k1 * bx + k2 * cx + k3 * dx, k0 * ay + k1 * by + k2 * cy + k3 * dy
                k0, k1, k2 = 3 * s * s, 6 * s * t, 3 * t * t
                xt = k0 * (bx - ax) + k1 * (cx - bx) + k2 * (dx - cx)
                yt = k0 * (by - ay) + k1 * (cy - by) + k2 * (dy - cy)
                cross = (x * yt - y * xt) * weight
                area += cross / 2
                middle_x += x * cross / 3
                middle_y += y * cross / 3
            points += [curve[0]] + [bezier(curve, t) for t in turns(curve)]
    if not points:
        return None
    around = box_of(points)
    if abs(area) < 1:
        return around, 0.0, ((around[0] + around[2]) / 2, (around[1] + around[3]) / 2)
    return around, abs(area), (middle_x / area, middle_y / area)


# Gauss's formula with five points between 0 and 1: where, and what each counts
GAUSS = [(0.5 + side * math.sqrt(5 + sign * 2 * math.sqrt(10 / 7)) / 6, (322 - sign * 13 * math.sqrt(70)) / 1800)
         for sign in (-1, 1) for side in (-1, 1)] + [(0.5, 128 / 450)]


def bezier(curve, t):
    """The point of a curve of four points at t, from 0 to 1."""
    s = 1 - t
    k = s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t
    return sum(a * p[0] for a, p in zip(k, curve)), sum(a * p[1] for a, p in zip(k, curve))


def turns(curve):
    """Where a curve of four points goes back in x or y, which is where its box
    can be larger than its ends'."""
    found = []
    for i in (0, 1):
        p0, p1, p2, p3 = [p[i] for p in curve]
        a, b, c = p3 - 3 * p2 + 3 * p1 - p0, 2 * (p2 - 2 * p1 + p0), p1 - p0
        if abs(a) < 1e-9:
            roots = [-c / b] if abs(b) > 1e-9 else []
        else:
            under = b * b - 4 * a * c
            roots = [(-b + sign * math.sqrt(under)) / (2 * a) for sign in (-1, 1)] if under >= 0 else []
        found += [t for t in roots if 0 < t < 1]
    return found


class TrueType:
    """The outlines of a TrueType font, in thousandths of its size."""

    def __init__(self, data):
        self.tables = {}
        for i in range(struct.unpack('>H', data[4:6])[0]):
            tag, _, at, length = struct.unpack('>4sIII', data[12 + 16 * i:28 + 16 * i])
            self.tables[tag] = data[at:at + length]
        head = self.tables[b'head']
        self.scale = 1000.0 / struct.unpack('>H', head[18:20])[0]
        wide = struct.unpack('>h', head[50:52])[0]
        loca = self.tables[b'loca']
        count = len(loca) // (4 if wide else 2)
        self.at = struct.unpack('>%d%s' % (count, 'I' if wide else 'H'), loca[:count * (4 if wide else 2)])
        if not wide:
            self.at = [2 * x for x in self.at]
        self.codes = self.read_codes()

    def read_codes(self):
        """The glyphs of the codes, from the tables of a kind that cairo writes."""
        codes, cmap = {}, self.tables.get(b'cmap')
        if not cmap:
            return codes
        for i in range(struct.unpack('>H', cmap[2:4])[0]):
            platform, encoding, at = struct.unpack('>HHI', cmap[4 + 8 * i:12 + 8 * i])
            kind = struct.unpack('>H', cmap[at:at + 2])[0]
            if kind == 6:
                first, count = struct.unpack('>HH', cmap[at + 6:at + 10])
                found = enumerate(struct.unpack('>%dH' % count, cmap[at + 10:at + 10 + 2 * count]), first)
            elif kind == 0:
                found = enumerate(cmap[at + 6:at + 262])
            elif kind == 4:
                found = self.read_segments(cmap, at)
            else:
                raise ValueError('a table of a TrueType font\'s codes of format %d' % kind)
            for code, glyph in found:
                codes.setdefault((platform, encoding), {})[code] = glyph
        return codes

    @staticmethod
    def read_segments(cmap, at):
        length, _, doubled = struct.unpack('>HHH', cmap[at + 2:at + 8])
        ends, starts, deltas, offsets = (struct.unpack('>%dH' % (doubled // 2), cmap[at + 14 + n:at + 14 + n + doubled])
                                         for n in (0, doubled + 2, 2 * doubled + 2, 3 * doubled + 2))
        for i, (first, last) in enumerate(zip(starts, ends)):
            for code in range(first, min(last, 0xfffe) + 1):
                glyph = code
                if offsets[i]:
                    where = at + 16 + 3 * doubled + 2 * i + offsets[i] + 2 * (code - first)
                    glyph = struct.unpack('>H', cmap[where:where + 2])[0]
                    if not glyph:
                        continue
                yield code, (glyph + deltas[i]) & 0xffff

    def glyph_of(self, code, character):
        """The glyph that a font of one byte a letter has for a code, which is
        that of a character."""
        for table, number in (((3, 1), ord(character)), ((1, 0), code), ((3, 0), code), ((3, 0), 0xf000 + code)):
            if number in self.codes.get(table, {}):
                return self.codes[table][number]
        return 0

    def outline(self, glyph, depth=0):
        """The outline of a glyph, a list of lines of curves."""
        data = self.tables[b'glyf'][self.at[glyph]:self.at[glyph + 1]]
        if len(data) < 10 or depth > 8:
            return []
        count = struct.unpack('>h', data[:2])[0]
        return self.simple(data, count) if count >= 0 else self.parts(data, depth)

    def parts(self, data, depth):
        """The outline of a glyph that is made of others."""
        lines, at = [], 10
        while True:
            flags, glyph = struct.unpack('>HH', data[at:at + 4])
            at += 4
            dx, dy = struct.unpack('>hh', data[at:at + 4]) if flags & 1 else struct.unpack('>bb', data[at:at + 2])
            at += 4 if flags & 1 else 2
            if not flags & 2:
                raise ValueError('a glyph whose parts are put at each other\'s points')
            m = [1.0, 0.0, 0.0, 1.0]
            if flags & 8:
                m[0] = m[3] = struct.unpack('>h', data[at:at + 2])[0] / 16384
                at += 2
            elif flags & 0x40:
                m[0], m[3] = (x / 16384 for x in struct.unpack('>hh', data[at:at + 4]))
                at += 4
            elif flags & 0x80:
                m = [x / 16384 for x in struct.unpack('>4h', data[at:at + 8])]
                at += 8
            m += [dx * self.scale, dy * self.scale]
            lines += [[tuple(put(m, *p) for p in curve) for curve in line] for line in self.outline(glyph, depth + 1)]
            if not flags & 0x20:
                return lines

    def simple(self, data, count):
        """The outline of a glyph that has points."""
        ends = struct.unpack('>%dH' % count, data[10:10 + 2 * count])
        total = ends[-1] + 1 if ends else 0
        at = 12 + 2 * count + struct.unpack('>H', data[10 + 2 * count:12 + 2 * count])[0]
        flags = []
        while len(flags) < total:
            flag = data[at]
            at += 1
            times_more = 0
            if flag & 8:
                times_more = data[at]
                at += 1
            flags += [flag] * (1 + times_more)
        both = []
        for short, same in ((2, 16), (4, 32)):
            value, places = 0, []
            for flag in flags[:total]:
                if flag & short:
                    value += data[at] if flag & same else -data[at]
                    at += 1
                elif not flag & same:
                    value += struct.unpack('>h', data[at:at + 2])[0]
                    at += 2
                places.append(value * self.scale)
            both.append(places)
        points, lines, first = list(zip(both[0], both[1], flags)), [], 0
        for end in ends:
            lines.append(self.curves(points[first:end + 1]))
            first = end + 1
        return [line for line in lines if line]

    @staticmethod
    def curves(points):
        """The curves of a closed line of TrueType's points: between two that are
        off the line there is one on it."""
        line = []
        for i, (x, y, flag) in enumerate(points):
            px, py, before = points[i - 1]
            if not flag & 1 and not before & 1:
                line.append(((x + px) / 2, (y + py) / 2, 1))
            line.append((x, y, flag & 1))
        start = next((i for i, p in enumerate(line) if p[2]), None)
        if start is None or len(line) < 2:
            return []
        line = line[start:] + line[:start + 1]
        curves, last = [], line[0][:2]
        off = None
        for x, y, on in line[1:]:
            if not on:
                off = (x, y)
            else:
                curves.append((last, (x, y)) if off is None else (last, off, (x, y)))
                last, off = (x, y), None
        return curves


class CFF:
    """The outlines of a CFF font, in thousandths of its size."""

    def __init__(self, data):
        self.data = data
        _, at = self.index(data[2])
        tops, at = self.index(at)
        self.strings, at = self.index(at)
        self.shared, _ = self.index(at)
        self.top = self.dictionary(tops[0])
        self.glyphs, _ = self.index(self.top[17][0])
        self.is_cid = (12, 30) in self.top
        self.privates, self.scales = [], []
        for font in ([self.dictionary(x) for x in self.index(self.top[(12, 36)][0])[0]] if self.is_cid else [self.top]):
            # (how large its units are: the whole font says it, or this part of it, or
            # each of them the half)
            units = [x[(12, 7)][0] for x in ((self.top, font) if self.is_cid else (font,)) if (12, 7) in x]
            self.scales.append(1000.0 * math.prod(units or [0.001]))
            size, at = font.get(18, [0, 0])
            private = self.dictionary(data[at:at + size])
            self.privates.append(self.index(at + private[19][0])[0] if 19 in private else [])
        self.names = self.read_charset()

    def index(self, at):
        """The parts of an index, and where it ends."""
        count = struct.unpack('>H', self.data[at:at + 2])[0]
        if not count:
            return [], at + 2
        size, at = self.data[at + 2], at + 3
        offsets = [int.from_bytes(self.data[at + size * i:at + size * i + size], 'big') for i in range(count + 1)]
        start = at + size * (count + 1) - 1
        return [self.data[start + a:start + b] for a, b in zip(offsets, offsets[1:])], start + offsets[-1]

    @staticmethod
    def dictionary(data):
        """What a dictionary of the font says: operator to its numbers."""
        said, numbers, at = {}, [], 0
        while at < len(data):
            b = data[at]
            at += 1
            if b <= 21:
                key = b
                if b == 12:
                    key = (12, data[at])
                    at += 1
                said[key], numbers = numbers, []
            elif b == 28:
                numbers.append(struct.unpack('>h', data[at:at + 2])[0])
                at += 2
            elif b == 29:
                numbers.append(struct.unpack('>i', data[at:at + 4])[0])
                at += 4
            elif b == 30:
                text = ''
                while not text.endswith('f'):
                    text += '%02x' % data[at]
                    at += 1
                text = text[:text.index('f')].replace('a', '.').replace('c', 'E-').replace('b', 'E').replace('e', '-')
                numbers.append(float(text))
            elif b >= 251:
                numbers.append(-(b - 251) * 256 - data[at] - 108)
                at += 1
            elif b >= 247:
                numbers.append((b - 247) * 256 + data[at] + 108)
                at += 1
            else:
                numbers.append(b - 139)
        return said

    def read_charset(self):
        """The glyph of each name's number, or of each number of a letter."""
        at = self.top.get(15, [0])[0]
        if at < 3:
            return {i: i for i in range(len(self.glyphs))}
        kind, at, names = self.data[at], at + 1, {0: 0}
        while len(names) < len(self.glyphs):
            first, more = struct.unpack('>H', self.data[at:at + 2])[0], 0
            at += 2
            if kind:
                more = int.from_bytes(self.data[at:at + kind], 'big')
                at += kind
            for name in range(first, first + more + 1):
                names[name] = len(names)
        return names

    def private_of(self, glyph):
        """Which of the font's dictionaries a glyph is under."""
        if not self.is_cid:
            return 0
        at = self.top[(12, 37)][0]
        if self.data[at] == 0:
            return self.data[at + 1 + glyph]
        count = struct.unpack('>H', self.data[at + 1:at + 3])[0]
        found = 0
        for i in range(count):
            first, font = struct.unpack('>HB', self.data[at + 3 + 3 * i:at + 6 + 3 * i])
            if first <= glyph:
                found = font
        return found

    def outline(self, glyph):
        """The outline of a glyph, a list of lines of curves."""
        part = self.private_of(glyph)
        lines = Charstring(self.shared, self.privates[part]).run(self.glyphs[glyph])
        k = self.scales[part]
        return [[tuple((x * k, y * k) for x, y in curve) for curve in line] for line in lines]


class Charstring:
    """Draws the outline of a glyph of a CFF font (Adobe's Type 2)."""

    def __init__(self, shared, own):
        self.shared, self.own = shared, own
        self.stack, self.lines, self.hints, self.at, self.start = [], [], 0, (0.0, 0.0), (0.0, 0.0)
        self.over = self.width_seen = False

    def run(self, code):
        self.call(code, 0)
        self.close()
        return [line for line in self.lines if line]

    def close(self):
        if self.lines and self.lines[-1] and self.at != self.start:
            self.lines[-1].append((self.at, self.start))

    def move(self, dx, dy):
        self.close()
        self.at = self.start = self.at[0] + dx, self.at[1] + dy
        self.lines.append([])

    def line(self, dx, dy):
        end = self.at[0] + dx, self.at[1] + dy
        self.lines[-1].append((self.at, end))
        self.at = end

    def curve(self, *d):
        points = [self.at]
        for i in range(0, 6, 2):
            points.append((points[-1][0] + d[i], points[-1][1] + d[i + 1]))
        self.lines[-1].append(tuple(points))
        self.at = points[-1]

    def take(self, wanted):
        """The numbers of an operator, without the width that the first may have."""
        numbers, self.stack = self.stack, []
        if not self.width_seen:
            self.width_seen = True
            if len(numbers) % 2 if wanted == 'even' else len(numbers) > wanted:
                numbers = numbers[1:]
        return numbers

    def call(self, code, depth):
        if depth > 10:
            raise ValueError('a glyph of a CFF font whose parts are nested too deep')
        at = 0
        while at < len(code) and not self.over:
            b = code[at]
            at += 1
            if b >= 32 or b == 28:
                at = self.number(code, b, at)
            elif b in (10, 29):
                parts = self.own if b == 10 else self.shared
                bias = 107 if len(parts) < 1240 else 1131 if len(parts) < 33900 else 32768
                self.call(parts[int(self.stack.pop()) + bias], depth + 1)
            elif b == 11:
                return
            elif b in (19, 20):
                self.hints += len(self.take('even')) // 2
                at += (self.hints + 7) // 8
            elif b in (1, 3, 18, 23):
                self.hints += len(self.take('even')) // 2
            elif b == 14:
                self.take(0)
                self.over = True
            else:
                self.draw(b if b != 12 else (12, code[at]))
                at += b == 12

    def number(self, code, b, at):
        if b == 28:
            self.stack.append(struct.unpack('>h', code[at:at + 2])[0])
            return at + 2
        if b == 255:
            self.stack.append(struct.unpack('>i', code[at:at + 4])[0] / 65536)
            return at + 4
        if b < 247:
            self.stack.append(b - 139)
            return at
        self.stack.append((b - 247) * 256 + code[at] + 108 if b < 251 else -(b - 251) * 256 - code[at] - 108)
        return at + 1

    def draw(self, operator):
        if operator in (21, 22, 4):
            n = self.take(2 if operator == 21 else 1)
            self.move(*(n if operator == 21 else (n[0], 0) if operator == 22 else (0, n[0])))
            return
        n, self.stack = self.stack, []
        if operator == 5:
            for i in range(0, len(n), 2):
                self.line(n[i], n[i + 1])
        elif operator in (6, 7):
            for i, d in enumerate(n):
                self.line(*((d, 0) if (i % 2 == 0) == (operator == 6) else (0, d)))
        elif operator in (8, 24, 25):
            curves = len(n) // 6 if operator != 25 else (len(n) - 6) // 2
            for i in range(curves):
                if operator == 25:
                    self.line(*n[2 * i:2 * i + 2])
                else:
                    self.curve(*n[6 * i:6 * i + 6])
            if operator == 24:
                self.line(*n[-2:])
            elif operator == 25:
                self.curve(*n[-6:])
        elif operator in (26, 27):
            side = n.pop(0) if len(n) % 4 else 0
            for i in range(0, len(n), 4):
                a, b, c, d = n[i:i + 4]
                self.curve(*((side, a, b, c, 0, d) if operator == 26 else (a, side, b, c, d, 0)))
                side = 0
        elif operator in (30, 31):
            across = operator == 31
            for i in range(0, len(n) - len(n) % 4, 4):
                a, b, c, d = n[i:i + 4]
                last = n[-1] if len(n) % 4 and i + 5 == len(n) else 0
                self.curve(*((a, 0, b, c, last, d) if across else (0, a, b, c, d, last)))
                across = not across
        elif operator == (12, 35):
            self.curve(*n[:6])
            self.curve(*n[6:12])
        elif operator == (12, 34):
            self.curve(n[0], 0, n[1], n[2], n[3], 0)
            self.curve(n[4], 0, n[5], -n[2], n[6], 0)
        elif operator == (12, 36):
            self.curve(n[0], n[1], n[2], n[3], n[4], 0)
            self.curve(n[5], 0, n[6], n[7], n[8], -(n[1] + n[3] + n[7]))
        elif operator == (12, 37):
            dx, dy = sum(n[0:10:2]), sum(n[1:10:2])
            self.curve(*n[:6])
            self.curve(*(n[6:10] + ([n[10], -dy] if abs(dx) > abs(dy) else [-dx, n[10]])))
        else:
            raise ValueError('an operator of a CFF font\'s glyph, %s' % (operator,))


# --------------------------------------------------------------------- fonts

# The names of the letters that a CFF font has numbers for of its own, from 1
# on, as the characters that they are (Adobe's list ends in others)
STANDARD_NAMES = (' !"#$%&\u2019()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_\u2018abcdefghijklmnopqrstuvwxyz{|}~'
                  '\xa1\xa2\xa3\u2044\xa5\u0192\xa7\xa4\'\u201c\xab\u2039\u203a\ufb01\ufb02\u2013\u2020\u2021\xb7\xb6\u2022'
                  '\u201a\u201e\u201d\xbb\u2026\u2030\xbf`\xb4\u02c6\u02dc\xaf\u02d8\u02d9\xa8\u02da\xb8\u02dd\u02db\u02c7'
                  '\u2014\xc6\xaa\u0141\xd8\u0152\xba\xe6\u0131\u0142\xf8\u0153\xdf\xb9\xac\xb5\u2122\xd0\xbd\xb1\xde\xbc'
                  '\xf7\xa6\xb0\xfe\xbe\xb2\xae\u2212\xf0\xd7\xb3\xa9\xc1\xc2\xc4\xc0\xc5\xc3\xc7\xc9\xca\xcb\xc8\xcd\xce'
                  '\xcf\xcc\xd1\xd3\xd4\xd6\xd2\xd5\u0160\xda\xdb\xdc\xd9\xdd\u0178\u017d\xe1\xe2\xe4\xe0\xe5\xe3\xe7\xe9'
                  '\xea\xeb\xe8\xed\xee\xef\xec\xf1\xf3\xf4\xf6\xf2\xf5\u0161\xfa\xfb\xfc\xf9\xfd\xff\u017e')


def text_behind(data):
    """The characters of the codes of a font, from its ToUnicode."""
    found, before = {}, []
    for value, _ in values(data):
        if value == 'endbfchar' and isinstance(value, Word):
            for code, text in zip(before[::2], before[1::2]):
                found[int.from_bytes(code, 'big')] = text.decode('utf-16-be', 'replace')
        elif value == 'endbfrange' and isinstance(value, Word):
            for first, last, text in zip(before[::3], before[1::3], before[2::3]):
                for i in range(int.from_bytes(last, 'big') - int.from_bytes(first, 'big') + 1):
                    one = text[i] if isinstance(text, list) else text[:-2] + struct.pack(
                        '>H', struct.unpack('>H', text[-2:])[0] + i)
                    found[int.from_bytes(first, 'big') + i] = one.decode('utf-16-be', 'replace')
        if isinstance(value, Word):
            before = []
        else:
            before.append(value)
    return found


class Font:
    """A font of a PDF: the characters, the width and the shape of each code."""

    def __init__(self, document, said):
        self.document, self.kind, self.shapes = document, said['Subtype'], {}
        self.name = re.sub(r'^[A-Z]{6}\+', '', said.get('BaseFont', ''))
        self.text = text_behind(document.get(said['ToUnicode'])[None]) if 'ToUnicode' in said else {}
        self.wide = self.kind == 'Type0'
        self.widths, self.default = {}, 0
        self.matrix = (0.001, 0, 0, 0.001, 0, 0)
        holder = said
        if self.wide:
            if said['Encoding'] != 'Identity-H':
                raise ValueError('a font with the encoding %s' % said['Encoding'])
            holder = document.get(document.get(said['DescendantFonts'])[0])
            self.default = holder.get('DW', 1000)
            listed = list(document.get(holder.get('W', [])))
            while listed:
                first, second = listed.pop(0), document.get(listed.pop(0))
                if isinstance(second, list):
                    self.widths.update(enumerate(second, first))
                else:
                    self.widths.update(dict.fromkeys(range(first, second + 1), listed.pop(0)))
            if document.get(holder.get('CIDToGIDMap', Name('Identity'))) != 'Identity':
                raise ValueError('a font with a map of its glyphs')
        else:
            self.widths.update(enumerate(document.get(said['Widths']), said['FirstChar']))
        self.whole = self.kind != 'Type3' and all(float(x).is_integer() for x in self.widths.values())
        self.said, self.program, self.by_name = said, None, {}
        if self.kind == 'Type3':
            self.matrix = tuple(document.get(said['FontMatrix']))
            self.procedures = document.get(said['CharProcs'])
            code = 0
            for item in document.get(document.get(said['Encoding'])['Differences']):
                if isinstance(item, Name):
                    self.by_name[code] = item
                    code += 1
                else:
                    code = item
            return
        described = document.get(holder['FontDescriptor'])
        if 'FontFile2' in described:
            self.program = TrueType(document.get(described['FontFile2'])[None])
        elif 'FontFile3' in described:
            self.program = CFF(document.get(described['FontFile3'])[None])
        else:
            raise ValueError('a font that is not in the document, or of a kind that is not known here')
        if not self.wide and isinstance(self.program, CFF):
            if self.program.is_cid or said.get('Encoding') != 'WinAnsiEncoding':
                raise ValueError('a font of one byte a letter with an encoding of its own')
            for number, glyph in self.program.names.items():
                if 1 <= number <= len(STANDARD_NAMES):
                    self.by_name[STANDARD_NAMES[number - 1]] = glyph
                elif number > 390 and self.program.strings[number - 391] == b'Euro':
                    self.by_name['\u20ac'] = glyph

    def codes(self, shown):
        """The codes in a string that is shown."""
        return [shown[i] * 256 + shown[i + 1] for i in range(0, len(shown), 2)] if self.wide else list(shown)

    def characters(self, code):
        """The characters behind a code."""
        if code in self.text:
            return self.text[code]
        return '' if self.wide or self.kind == 'Type3' else bytes([code]).decode('cp1252', 'replace')

    def shape(self, code):
        """What the outline of a code's glyph measures, None if it has none."""
        if code not in self.shapes:
            if self.wide:
                glyph = self.program.names[code] if isinstance(self.program, CFF) and self.program.is_cid else code
            elif isinstance(self.program, TrueType):
                glyph = self.program.glyph_of(code, bytes([code]).decode('cp1252', 'replace'))
            else:
                # (a space and a hyphen that do not break are drawn as the others)
                character = bytes([code]).decode('cp1252', 'replace')
                glyph = self.by_name.get({'\xa0': ' ', '\xad': '-'}.get(character, character), 0)
            self.shapes[code] = measure(self.program.outline(glyph))
        return self.shapes[code]


# --------------------------------------------------------------------- pages

class State:
    """What an operator's effect depends on: PDF's graphics state."""

    def __init__(self, matrix, box):
        self.matrix, self.clip = matrix, (box, ())
        self.fill = self.stroke = (0.0, 0.0, 0.0)
        self.width, self.cap, self.join, self.miter, self.dash = 1.0, 0, 0, 10.0, ([], 0)
        self.fill_alpha = self.stroke_alpha = 1.0
        self.blend, self.mask = 'Normal', None
        self.font, self.size = None, 0.0


class Gradient:
    """A gradient that areas are filled with: what it says, and the matrix that its
    places are in."""

    def __init__(self, said, place):
        self.said, self.place = said, place


class Mark(dict):
    """One thing on a page: what it says, by name. seen is the box that is left
    of it after what is cut away, around the box that is there, and loose how
    much further its place can be from another's, because of widths that are
    cut. at is where a letter is."""

    def __init__(self, kind, around, state, alpha=1.0, room=0.0, **says):
        super().__init__(says)
        self.kind, self.around, self.loose, self.at = kind, around, 0.0, None
        self.seen = common(grown(around, room), state.clip[0]) if state.clip[0] else None
        self['cut'] = state.clip[1]
        self['alpha'], self['ink'], self['mask'] = alpha, state.blend, state.mask

    def __str__(self):
        name = {'letter': 'the letter', 'area': 'an area', 'line': 'a line', 'picture': 'a picture',
                'gradient': 'a gradient', 'group': 'a group'}[self.kind]
        if self.kind == 'letter':
            name += ' %r of %s' % (self['characters'], self['font'])
        elif self.kind == 'picture':
            name += ' of %d by %d' % self['pixels'].size
        elif self.kind == 'group':
            name += ' of %d' % len(self['marks'])
        return '%s at %s,%s,%s,%s' % ((name,) + tuple('%g' % round(x, 2) for x in self.seen or self.around))


class Pixels:
    """A picture's data: its size, how many bytes a pixel has (0 for eight
    pixels a byte), the bytes, and how much of each pixel shows, as a picture
    of the same size (None for all). A JPEG's bytes are packed. drawn is
    whether cairo drew it, for want of something in PDF that shows the same."""

    def __init__(self, size, depth, data, packed=False):
        self.size, self.depth, self.data, self.packed, self.through = size, depth, data, packed, None
        self.drawn = False

    def differs(self, other):
        """How another differs from it, for a person; None if it shows the same.
        The colour of a pixel that hardly shows is hardly known: it was worked
        out from one that had been made as dark as it shows."""
        if self.size != other.size:
            return '%dx%d pixels, not %dx%d' % (other.size + self.size)
        if (self.depth, self.packed) != (other.depth, other.packed) or self.packed and self.data != other.data:
            return 'other data'
        shows = None
        if self.through or other.through:
            if not self.through or not other.through or self.through.differs(other.through):
                return 'other parts of it show'
            if (self.through.size, self.through.depth) == (self.size, 1):
                shows = self.through.data
        count = largest = 0
        width, depth = self.size[0], self.depth
        stride = width * depth if depth else (width + 7) // 8
        for y in range(self.size[1] if self.data != other.data else 0):
            a, b = self.data[y * stride:(y + 1) * stride], other.data[y * stride:(y + 1) * stride]
            if a == b:
                continue
            steps = [abs(p - q) for p, q in zip(a, b)]
            if shows:
                steps = [step * shows[y * width + i // depth] / 255 if step else 0 for i, step in enumerate(steps)]
            if max(steps) > 1:
                pixels = {}
                for i, step in enumerate(steps):
                    if step > 1:
                        pixels[i // max(1, depth)] = max(step, pixels.get(i // max(1, depth), 0))
                if self.drawn and other.drawn and depth:
                    pixels = {x: step for x, step in pixels.items() if step > EDGE or self.flat(x, y)}
                count += len(pixels)
                largest = max([largest] + list(pixels.values()))
        return '%d of its %d pixels differ, by up to %d of 255' % (count, width * self.size[1], largest) if count else None

    def flat(self, x, y):
        """Whether the pixels around one are all of its colour."""
        width, height = self.size
        around = set()
        for row in range(max(0, y - 1), min(height, y + 2)):
            for column in range(max(0, x - 1), min(width, x + 2)):
                at = row * width + column
                around.add((self.data[at * self.depth:(at + 1) * self.depth],
                            self.through.data[at] if self.through and self.through.depth == 1 else 255))
        return len(around) == 1


class Page:
    """What a page shows: its box and its marks."""

    def __init__(self, document, said):
        self.document, self.fonts = document, {}
        self.box = tuple(float(x) for x in document.get(said['MediaBox']))
        state = State((1.0, 0.0, 0.0, 1.0, 0.0, 0.0), self.box)
        marks = self.run(document.get(said['Contents'])[None], document.get(said.get('Resources', {})), state)
        self.marks = simplified(marks)

    def run(self, content, resources, state):
        """The marks of a page's or a group's drawing."""
        return Drawing(self, resources, state).run(content)

    def font(self, value):
        """The font of a resource."""
        key = value if isinstance(value, Ref) else id(value)
        if key not in self.fonts:
            self.fonts[key] = Font(self.document, self.document.get(value))
        return self.fonts[key]


class Drawing:
    """Follows the operators of a page's drawing, a group's or a glyph's."""

    def __init__(self, page, resources, state):
        self.page, self.document, self.resources, self.state = page, page.document, resources, state
        self.base = state.matrix        # (the matrix that the places of a pattern begin with)
        self.marks, self.saved, self.path, self.clipping = [], [], [], None
        self.text = self.line = None    # (the matrices of the text and of its line)
        self.behind = []                # (the text that BDC puts behind letters)
        self.bare = None                # (the text's, if none of its letters were wide)
        self.loose = 0.0                # (how far the next letter's place is unknown)

    def run(self, content):
        numbers, at = [], 0
        while at < len(content):
            for value, at in values(content, at):
                if not isinstance(value, Word):
                    numbers.append(value)
                    continue
                if value == 'BI':
                    at = self.inline_picture(content, at)
                    break
                method = OPERATORS.get(value)
                if method is None:
                    raise ValueError('an operator that is not known here, %s' % value)
                method(self, *numbers)
                numbers = []
            else:
                break
        if self.saved or numbers:
            raise ValueError('a drawing that is cut short')
        return self.marks

    def add(self, *args, **says):
        self.marks.append(Mark(*args, **says))

    def named(self, kind, name):
        return self.document.get(self.resources[kind])[name]

    # -- the state
    def save(self):
        self.saved.append(copy.copy(self.state))

    def restore(self):
        self.state = self.saved.pop()

    def concat(self, *m):
        self.state.matrix = times(m, self.state.matrix)

    def settings(self, name):
        said = self.document.get(self.named('ExtGState', name))
        for key, value in said.items():
            value = self.document.get(value)
            if key == 'ca':
                self.state.fill_alpha = float(value)
            elif key == 'CA':
                self.state.stroke_alpha = float(value)
            elif key == 'BM':
                self.state.blend = str(value)
            elif key == 'SMask':
                self.state.mask = None if value == 'None' else self.soft_mask(value)
            elif not (key == 'Type' or key == 'AIS' and value is False):
                raise ValueError('a setting that is not known here, %s' % key)

    def soft_mask(self, said):
        unknown = set(said) - {'Type', 'S', 'G'}
        if unknown:
            raise ValueError('a mask with %s' % ', '.join(sorted(unknown)))
        state = State(self.state.matrix, self.page.box)
        return {'by': str(said['S']), 'marks': simplified(self.group_marks(self.document.get(said['G']), state))}

    def set_state(self, name):
        def method(self, *value):
            setattr(self.state, name, value[0] if len(value) == 1 else value)
        return method

    def colours_of(self, name):
        """What areas are filled with from here on is a pattern (any other way to say a
        colour's numbers than rg and g is not known here)."""
        if name != 'Pattern':
            raise ValueError('the colours of %s' % name)
        self.state.fill = None

    def pattern(self, name):
        if self.state.fill is not None and not isinstance(self.state.fill, Gradient):
            raise ValueError('a pattern where a colour has to be')
        said = self.document.get(self.named('Pattern', name))
        if said['PatternType'] != 2 or set(said) - {'Type', 'PatternType', 'Matrix', 'Shading'}:
            raise ValueError('a pattern of a kind that is not known here')
        matrix = tuple(float(x) for x in self.document.get(said.get('Matrix', [1, 0, 0, 1, 0, 0])))
        self.state.fill = Gradient(self.document.get(said['Shading']), times(matrix, self.base))

    def colour(self):
        """The one colour that something is filled with."""
        if not isinstance(self.state.fill, tuple):
            raise ValueError('something that has no colour of its own, and is no area with a gradient')
        return self.state.fill

    # -- paths
    def move(self, x, y):
        if self.path and self.path[-1][0] == 'm':
            self.path.pop()
        self.path.append(('m', (put(self.state.matrix, x, y),)))

    def to(self, x, y):
        self.path.append(('l', (put(self.state.matrix, x, y),)))

    def curve(self, *n):
        self.path.append(('c', tuple(put(self.state.matrix, n[i], n[i + 1]) for i in (0, 2, 4))))

    def close(self):
        self.path.append(('h', ()))

    def box(self, x, y, width, height):
        self.move(x, y)
        self.to(x + width, y)
        self.to(x + width, y + height)
        self.to(x, y + height)
        self.close()

    def clip(self):
        self.clipping = 'winding'

    def clip_even(self):
        self.clipping = 'even-odd'

    def cut(self, path, rule):
        """Cuts away what is outside of a path, from here on."""
        box, cut = self.state.clip
        shape = rectangle(path)
        if shape or not path:
            box = common(box, shape) if box and shape else None
            if box and (box[0] == box[2] or box[1] == box[3]):
                box = None      # (what is kept has no room for anything)
        else:
            cut += ((rule, tuple(path)),)
        self.state.clip = box, cut

    def paint(self, fill=None, stroke=False):
        path, state = self.path, self.state
        if path and path[-1][0] == 'm':
            path.pop()
        around = path_box(path)
        # (an area and its line that are transparent are drawn as one thing)
        together = bool(fill and stroke) and (state.fill_alpha, state.stroke_alpha) != (1, 1)
        if fill and around and isinstance(state.fill, Gradient):
            # (the same as what sh draws where all but the path is cut away)
            self.state = copy.copy(state)
            self.cut(path, fill)
            self.gradient(state.fill.said, state.fill.place, **({'together': True} if together else {}))
            self.state = state
        elif fill and around:
            self.add('area', around, state, state.fill_alpha, path=tuple(path), rule=fill, colour=self.colour(),
                     together=together)
        if stroke and around:
            a, b, c, d = [x * state.width for x in state.matrix[:4]]
            pen = math.hypot(a, c), math.hypot(b, d), a * b + c * d
            scale = math.sqrt(abs(a * d - b * c)) / state.width if state.width else 0
            dashes = [x * scale for x in state.dash[0]]
            corner = max(pen[:2]) / 2 * (state.miter if state.join == 0 else 1)
            self.add('line', around, state, state.stroke_alpha, corner, path=tuple(path), colour=state.stroke, pen=pen,
                     ends=state.cap, corners=state.join, sharp=state.miter if state.join == 0 else None, dashes=dashes,
                     first=state.dash[1] * scale if dashes else 0, together=together)
        if self.clipping:
            self.cut(path, self.clipping)
            self.clipping = None
        self.path = []

    # -- pictures, groups and gradients
    def do(self, name):
        said = self.document.get(self.named('XObject', name))
        state = self.state
        if said['Subtype'] == 'Image':
            self.picture(said)
            return
        inside = State(state.matrix, state.clip[0])
        marks = self.group_marks(said, inside)
        around = [m.seen for m in marks if m.seen]
        if around:
            around = box_of([(x[0], x[1]) for x in around] + [(x[2], x[3]) for x in around])
            group = said.get('Group', {})
            self.add('group', around, state, state.fill_alpha, marks=marks, alone=bool(group.get('I')),
                     last_only=bool(group.get('K')), group=bool(group))

    def group_marks(self, said, state):
        """The marks of a group, or a mask's, in the page's places."""
        if said.get('Subtype') != 'Form':
            raise ValueError('a group that is none')
        state.matrix = times(tuple(self.document.get(said.get('Matrix', [1, 0, 0, 1, 0, 0]))), state.matrix)
        if state.clip[0]:
            state.clip = common(state.clip[0], put_box(state.matrix, self.document.get(said['BBox']))), ()
        return self.page.run(said[None], self.document.get(said.get('Resources', {})), state)

    def picture(self, said, data=None):
        """A picture, as a unit square that the matrix puts somewhere."""
        state = self.state
        says = {'place': state.matrix, 'smooth': bool(said.get('Interpolate')), 'pixels': self.pixels(said, data)}
        if said.get('ImageMask'):
            says['colour'], says['shows'] = self.colour(), said.get('Decode', [0, 1])[0]
        for key in set(said) - {'Type', 'Subtype', 'Width', 'Height', 'ColorSpace', 'BitsPerComponent', 'Filter', 'Length',
                                'Interpolate', 'SMask', 'ImageMask', 'Decode', None}:
            raise ValueError('a picture with %s' % key)
        if 'Decode' in said and not said.get('ImageMask'):
            says['decode'] = tuple(said['Decode'])
        if 'SMask' in said:
            says['pixels'].through = self.pixels(self.document.get(said['SMask']))
        around = put_box(state.matrix, (0, 0, 1, 1))
        says['pixels'].drawn = common(self.page.box, around) == self.page.box
        self.add('picture', around, state, state.fill_alpha, **says)

    def pixels(self, said, data=None):
        depth = said.get('BitsPerComponent', 1)
        space = self.document.get(said.get('ColorSpace', Name('DeviceGray')))
        profile = b''
        if isinstance(space, list) and space[0] == 'ICCBased':
            profile = self.document.get(space[1])
            space, profile = {1: 'DeviceGray', 3: 'DeviceRGB', 4: 'DeviceCMYK'}[profile['N']], profile[None]
        colours = {'DeviceGray': 1, 'DeviceRGB': 3, 'DeviceCMYK': 4}.get(space if isinstance(space, str) else None)
        if colours is None or depth not in (1, 8) or depth == 1 and colours != 1:
            raise ValueError('a picture of %s and %s bits' % (space, depth))
        return Pixels((said['Width'], said['Height']), colours if depth == 8 else 0,
                      (said[None] if data is None else data) + profile, said.get('Filter') == 'DCTDecode')

    def inline_picture(self, content, at):
        """A picture in the middle of a drawing: where it ends."""
        said, key = {}, None
        for value, at in values(content, at):
            if isinstance(value, Word) and value == 'ID':
                break
            if key is None:
                key = value
            else:
                said[{'W': 'Width', 'H': 'Height', 'IM': 'ImageMask', 'BPC': 'BitsPerComponent', 'D': 'Decode',
                      'CS': 'ColorSpace', 'F': 'Filter', 'I': 'Interpolate'}.get(key, key)] = value
                key = None
        said['ColorSpace'] = {'G': 'DeviceGray', 'RGB': 'DeviceRGB'}.get(said.get('ColorSpace', 'G'), said.get('ColorSpace'))
        at += 1
        if said.pop('Filter', None) in ('Fl', 'FlateDecode'):
            unpack = zlib.decompressobj()
            data = unpack.decompress(content[at:])
            at = len(content) - len(unpack.unused_data)
        else:
            depth = {'DeviceGray': 1, 'DeviceRGB': 3}[said['ColorSpace']] * said.get('BitsPerComponent', 1)
            length = (said['Width'] * depth + 7) // 8 * said['Height']
            data = content[at:at + length]
            at += length
        end = re.compile(rb'\s*EI\b').match(content, at)
        if not end:
            raise ValueError('a picture that does not end')
        said.pop('Length', None)
        self.picture(said, data)
        return end.end()

    def shading(self, name):
        self.gradient(self.document.get(self.named('Shading', name)), self.state.matrix)

    def gradient(self, said, place, **says):
        """Fills all that is not cut away."""
        if said['ShadingType'] not in (2, 3) or set(said) - {'ShadingType', 'ColorSpace', 'Coords', 'Domain', 'Extend',
                                                             'Function'}:
            raise ValueError('a gradient of a kind that is not known here')
        first, last = said.get('Domain', [0, 1])
        colours = tuple(tuple(self.function(said['Function'], first + (last - first) * i / 64)) for i in range(65))
        box = self.state.clip[0]
        if box:
            self.add('gradient', box, self.state, self.state.fill_alpha, shape=said['ShadingType'],
                     place=place, points=tuple(float(x) for x in said['Coords']), colours=colours,
                     beyond=tuple(said.get('Extend', [False, False])), **says)

    def function(self, value, x):
        """What a function says for a number: how a gradient's colour goes."""
        said = self.document.get(value)
        low, high = said['Domain']
        x = min(max(x, low), high)
        if said['FunctionType'] == 2:
            return [a + (b - a) * x ** said['N'] for a, b in zip(said.get('C0', [0]), said.get('C1', [1]))]
        if said['FunctionType'] != 3:
            raise ValueError('a function of a kind that is not known here')
        ends = [low] + said['Bounds'] + [high]
        i = next((n for n, end in enumerate(said['Bounds']) if x < end), len(said['Bounds']))
        a, b = said['Encode'][2 * i:2 * i + 2]
        share = (x - ends[i]) / (ends[i + 1] - ends[i]) if ends[i + 1] > ends[i] else 0
        return self.function(said['Functions'][i], a + (b - a) * share)

    # -- text
    def begin_text(self):
        self.text_matrix(1.0, 0.0, 0.0, 1.0, 0.0, 0.0)

    def end_text(self):
        self.text = self.line = None

    def set_font(self, name, size):
        self.state.font, self.state.size = self.page.font(self.named('Font', name)), size

    def next_line(self, x, y):
        self.text_matrix(*times((1, 0, 0, 1, x, y), self.line))

    def text_matrix(self, *m):
        self.text = self.line = self.bare = tuple(m)
        self.loose = 0.0

    def begin_marked(self, tag, said=None):
        text = None
        if isinstance(said, dict) and 'ActualText' in said:
            text = said['ActualText']
            text = text[2:].decode('utf-16-be', 'replace') if text[:2] == b'\xfe\xff' else text.decode('latin-1')
        self.behind.append(text)

    def end_marked(self):
        self.behind.pop()

    def show(self, *parts):
        """Letters, and the numbers between them that move the next one."""
        state = self.state
        font, size = state.font, state.size
        for part in (parts[0] if isinstance(parts[0], list) else parts):
            if not isinstance(part, bytes):
                self.text, self.bare = (times((1, 0, 0, 1, -part / 1000 * size, 0), m) for m in (self.text, self.bare))
                continue
            for code in font.codes(part):
                width = font.widths.get(code, font.default)
                place = times((size, 0, 0, size, 0, 0), times(self.text, state.matrix))
                characters = font.characters(code)
                if self.behind and self.behind[-1] is not None:
                    # (the first of the letters has all of the text, the others none)
                    characters, self.behind[-1] = self.behind[-1], ''
                self.letter(font, code, characters, place, width)
                self.text = times((1, 0, 0, 1, width * font.matrix[0] * size, 0), self.text)

    def letter(self, font, code, characters, place, width):
        state = self.state
        says = {'characters': characters, 'font': font.name, 'colour': self.colour(), 'place': place,
                'wide': width * font.matrix[0] * 1000}
        if self.document.rough:
            says['in line'] = times((state.size, 0, 0, state.size, 0, 0), times(self.bare, state.matrix))
            self.loose += ROUGH * math.hypot(*place[:2]) / 1000
            del says['place']
        if font.kind == 'Type3':
            # (what is in it is where it is from the letter's place on)
            inside = State(times(font.matrix, place[:4] + (0, 0)), EVERYWHERE)
            inside.fill = state.fill
            marks = self.page.run(self.document.get(font.procedures[font.by_name[code]])[None],
                                  self.document.get(font.said.get('Resources', {})), inside)
            says['marks'] = simplified(marks)
        else:
            says['shape'] = font.shape(code)
        # (a letter is no larger than twice its size, and none of it is looked
        # for where the page or a field ends)
        around = put_box(place, (-1, -1, max(width * font.matrix[0], 0) + 1, 2))
        self.add('letter', around, state, state.fill_alpha, **says)
        self.marks[-1].loose, self.marks[-1].at = self.loose, place[4:]

    def nothing(self, *_):
        """What does not draw: how wide a glyph is, and what is marked."""


OPERATORS = {
    'q': Drawing.save, 'Q': Drawing.restore, 'cm': Drawing.concat, 'gs': Drawing.settings,
    'rg': lambda d, *c: setattr(d.state, 'fill', tuple(float(x) for x in c)),
    'RG': lambda d, *c: setattr(d.state, 'stroke', tuple(float(x) for x in c)),
    'g': lambda d, c: setattr(d.state, 'fill', (float(c),) * 3),
    'G': lambda d, c: setattr(d.state, 'stroke', (float(c),) * 3),
    'cs': Drawing.colours_of, 'scn': Drawing.pattern,
    'w': lambda d, x: setattr(d.state, 'width', x), 'J': lambda d, x: setattr(d.state, 'cap', x),
    'j': lambda d, x: setattr(d.state, 'join', x), 'M': lambda d, x: setattr(d.state, 'miter', x),
    'd': lambda d, *x: setattr(d.state, 'dash', x),
    're': Drawing.box, 'm': Drawing.move, 'l': Drawing.to, 'c': Drawing.curve, 'h': Drawing.close,
    'W': Drawing.clip, 'W*': Drawing.clip_even, 'n': Drawing.paint,
    'f': lambda d: d.paint('winding'), 'f*': lambda d: d.paint('even-odd'), 'S': lambda d: d.paint(None, True),
    'B': lambda d: d.paint('winding', True), 'B*': lambda d: d.paint('even-odd', True),
    'Do': Drawing.do, 'sh': Drawing.shading,
    'BT': Drawing.begin_text, 'ET': Drawing.end_text, 'Tf': Drawing.set_font, 'Td': Drawing.next_line,
    'Tm': Drawing.text_matrix, 'Tj': Drawing.show, 'TJ': Drawing.show,
    'BDC': Drawing.begin_marked, 'BMC': Drawing.begin_marked, 'EMC': Drawing.end_marked,
    'd0': Drawing.nothing, 'd1': Drawing.nothing,
}


# ---------------------------------------------------------------- comparing

def one_shade(mask, box):
    """How much a mask leaves of all that is in a box, None if it is not the
    same everywhere."""
    if len(mask['marks']) != 1:
        return None
    mark = mask['marks'][0]
    covers = rectangle(mark['path']) if mark.kind == 'area' and not mark['cut'] and not mark['mask'] else None
    if not covers or mark['ink'] != 'Normal' or common(box, covers) != box:
        return None
    red, green, blue = mark['colour']
    return mark['alpha'] * (1 if mask['by'] == 'Alpha' else 0.3 * red + 0.59 * green + 0.11 * blue)


def simplified(marks):
    """Marks without what does not show: what is cut away or left out by a mask
    altogether, masks that are of one shade, and groups that change nothing."""
    found = []
    for mark in marks:
        if mark.seen is None:
            continue
        shade = one_shade(mark['mask'], mark.seen) if mark['mask'] else None
        if shade is not None:
            mark['alpha'], mark['mask'] = mark['alpha'] * shade, None
        if mark.kind != 'group':
            found.append(mark)
            continue
        inside = simplified(mark['marks'])
        if (mark['alpha'], mark['ink'], mark['mask']) == (1, 'Normal', None) and all(
                m['ink'] == 'Normal' for m in inside) and not mark['last_only']:
            for m in inside:
                m['cut'] = mark['cut'] + m['cut']
            found += inside
        elif inside:
            mark['marks'] = inside
            found.append(mark)
    return found


def near(a, b, by):
    """Whether two values are the same, numbers within by."""
    if isinstance(a, (tuple, list)) and isinstance(b, (tuple, list)):
        return len(a) == len(b) and all(near(x, y, by) for x, y in zip(a, b))
    if isinstance(a, bool) or isinstance(b, bool) or not (isinstance(a, (int, float)) and isinstance(b, (int, float))):
        return a == b
    return abs(a - b) <= by


def same_font(a, b):
    """Whether two names of fonts can be of one: cairo calls one that it has
    drawn again CairoFont."""
    return a == b or a.startswith('CairoFont') or b.startswith('CairoFont')


def same_shape(a, b):
    if a is None or b is None:
        return a is b
    (box_a, area_a, middle_a), (box_b, area_b, middle_b) = a, b
    around = box_a[2] - box_a[0] + box_a[3] - box_a[1]
    return near(box_a, box_b, SHAPE) and near(middle_a, middle_b, 2 * SHAPE) and abs(area_a - area_b) <= SHAPE * around


NAMES = {'characters': 'the characters behind it', 'font': 'its font', 'place': 'its place', 'colour': 'its colour',
         'shape': 'its shape', 'path': 'its path', 'pen': 'its width', 'ends': 'its ends', 'corners': 'its corners',
         'sharp': 'its corners', 'dashes': 'its dashes', 'first': 'its dashes', 'alpha': 'its transparency',
         'ink': 'its ink', 'mask': 'what covers it', 'cut': 'what is cut away from it', 'pixels': 'its pixels',
         'marks': 'what is in it', 'colours': 'its colours',
         'smooth': 'how it is made larger', 'rule': 'how its path is filled', 'in line': 'its place in its line',
         'wide': 'its width'}


def said(value):
    """A value for a person."""
    if isinstance(value, float):
        return '%g' % round(value, 3)
    if isinstance(value, (tuple, list)):
        return '(%s)' % ', '.join(said(x) for x in value)
    return repr(value) if isinstance(value, str) else str(value)


def said_differences(a, b):
    """How what a mark says differs from what another does: the name of each
    thing that differs, with the words for it."""
    if a.kind != b.kind:
        yield 'what it is', 'is %s' % b
        return
    for key in list(a) + [x for x in b if x not in a]:
        name = NAMES.get(key, key)
        if key not in a or key not in b:
            yield name, '%s is said of only one' % name
            continue
        x, y = a[key], b[key]
        if key == 'font':
            if not same_font(x, y):
                yield name, 'its font is %s' % y
        elif key == 'shape' and a.kind == 'letter':
            if not same_shape(x, y):
                yield name, 'its shape measures %s and measured %s' % (said(y), said(x))
        elif key == 'pixels':
            if x.differs(y):
                yield name, '%s: %s' % (name, x.differs(y))
        elif key == 'mask' and x and y:
            inside = 'by another rule' if x['by'] != y['by'] else marks_difference(x['marks'], y['marks'])
            if inside:
                yield name, '%s: %s' % (name, inside)
        elif key == 'marks':
            inside = marks_difference(x, y)
            if inside:
                yield name, '%s: %s' % (name, inside)
        elif key == 'mask':
            if x or y:
                yield name, '%s %s' % ('nothing covers it, and' if y else 'nothing covers it any more, and',
                                       'something does' if y else 'something did')
        elif key == 'path' and rectangle(x) and rectangle(y) and not a.get('dashes'):
            # (at which corner it begins and which way round it goes do not show)
            if not near(rectangle(x), rectangle(y), NEAR):
                yield name, '%s is a rectangle, %s, and was %s' % (name, said(rectangle(y)), said(rectangle(x)))
        elif not near(x, y, {'colour': SHADE, 'colours': SHADE, 'alpha': SHADE, 'wide': ROUGH}.get(key, NEAR)):
            yield name, '%s is %s and was %s' % (name, said(y)[:200], said(x)[:200])


def mark_differences(a, b):
    """The same, and when there is nothing of it: whether another part of the mark
    is cut away."""
    found = list(said_differences(a, b))
    if not found and not near(a.seen, b.seen, NEAR + max(a.loose, b.loose)):
        found.append(('what is left of it', 'what is left of it is %s and was %s' % (said(b.seen), said(a.seen))))
    return found


def mark_difference(a, b):
    """The first thing in which a mark differs from another, for a person; None
    if it does not."""
    return next((text for _, text in mark_differences(a, b)), None)


def marks_difference(old, new, allowed=None):
    """The first difference between two lists of marks, how many there are, and
    in what they are."""
    found, kinds = [], {}
    for i, (a, b) in enumerate(zip(old, new)):
        differs = mark_differences(a, b)
        if differs and not (allowed and allowed(a, b)):
            found.append('mark %d, %s: %s' % (i + 1, a, differs[0][1]))
            for name in {name for name, _ in differs}:
                kinds[name] = kinds.get(name, 0) + 1
    if len(old) != len(new):
        more = (old if len(old) > len(new) else new)[min(len(old), len(new))]
        found.append('there were %d marks and are %d, the first of the others is %s' % (len(old), len(new), more))
    if len(found) < 2:
        return found[0] if found else None
    return '%s (and %d more)%s' % (found[0], len(found) - 1, '. In all: %s' % ', '.join(
        '%s %d' % kind for kind in sorted(kinds.items(), key=lambda kind: (-kind[1], kind[0]))) if kinds else '')


def text_difference(old, new):
    """What there is to say of the letters of a page that differs: whether it has
    another text, and how far its letters are from where they were."""
    said_so_far = ''
    was, now = (''.join(letter['characters'] for letter in x) for x in (old, new))
    if was != now:
        first = next((i for i, (x, y) in enumerate(zip(was, now)) if x != y), min(len(was), len(now)))
        said_so_far = '. Its text was %r and is %r' % tuple(x[max(0, first - 20):first + 60] for x in (was, now))
        if first > 20:
            said_so_far += ', from its letter %d on' % (first - 19)
    if len(old) == len(new) and old:
        for i, further in enumerate(('further right', 'higher')):
            by = [b.at[i] - a.at[i] for a, b in zip(old, new)]
            if max(map(abs, by)) > NEAR:
                said_so_far += '. Its letters are between %s and %s %s' % (said(min(by)), said(max(by)), further)
                # (where a document rounds the widths of its letters, each is off
                # by what those before it in its line are, and that is not in this)
                by = [b['in line'][4 + i] - a['in line'][4 + i] for a, b in zip(old, new)
                      if 'in line' in a and 'in line' in b]
                if by:
                    said_so_far += ', and their places in their lines between %s and %s' % (said(min(by)), said(max(by)))
    return said_so_far


# ------------------------------------------------------------ the documents

def written(value):
    """The characters of a text of a PDF, or of a name."""
    if isinstance(value, bytes):
        return value[2:].decode('utf-16-be', 'replace') if value[:2] == b'\xfe\xff' else value.decode('latin-1')
    return value


class Shown:
    """What a document shows: its pages, and what is around them."""

    def __init__(self, data, rough=False):
        self.document = document = Document(data)
        document.rough = rough or document.whole_widths()
        self.numbers, self.sizes, pages = {}, [], []
        self.find_pages(document.root['Pages'], pages)
        self.places = {written(name): self.place(value) for name, value in self.named().items()}
        self.about = {key: written(document.get(value)) for key, value in
                      document.get(document.trailer.get('Info', {})).items()
                      if key not in ('Producer', 'CreationDate', 'ModDate')}
        self.bookmarks = self.read_bookmarks(document.get(document.root.get('Outlines', {})))
        self.links = [[self.link(document.get(x), i + 1) for x in document.get(said.get('Annots', []))]
                      for i, said in enumerate(pages)]
        self.pages = [Page(document, said) for said in pages]

    def find_pages(self, value, pages):
        said = self.document.get(value)
        if said['Type'] == 'Page':
            pages.append(said)
            self.numbers[value] = len(pages)
        for kid in self.document.get(said.get('Kids', [])):
            self.find_pages(kid, pages)

    def named(self):
        """The named places, from either of the two lists that a PDF can have."""
        get, root = self.document.get, self.document.root
        found = dict(get(root.get('Dests', {})))
        waiting = [get(get(root.get('Names', {})).get('Dests', {}))]
        while waiting:
            said = waiting.pop()
            waiting += [get(kid) for kid in get(said.get('Kids', []))]
            names = get(said.get('Names', []))
            found.update(zip(names[::2], names[1::2]))
        return found

    def place(self, value):
        """A place: the number of its page, and where on that; None if the name
        is no place's."""
        value = self.document.get(value)
        if isinstance(value, dict):
            value = self.document.get(value['D'])
        if isinstance(value, (str, bytes)):
            return self.places.get(written(value))
        # (cairo 1.15.2 wrote how many pages are before it, not which it is)
        page = self.numbers.get(value[0]) if isinstance(value[0], Ref) else value[0] + 1
        return (page, str(value[1])) + tuple(value[2:4])

    def link(self, said, page):
        """A link: its area, and where it leads."""
        if said['Subtype'] != 'Link':
            raise ValueError('a note of a page that is not known here, %s' % said['Subtype'])
        action = self.document.get(said.get('A', {}))
        if 'URI' in action:
            leads = written(action['URI'])
        else:
            leads = self.place(said['Dest'] if 'Dest' in said else action['D'])
            if leads in (None, (page, 'XYZ', None, None)):
                # (to a place that there is not; or, as cairo says that from
                # 1.18 on, to where the reader is)
                leads = 'nowhere'
        x, y, right, top = self.document.get(said['Rect'])
        return (min(x, right), min(y, top), max(x, right), max(y, top)), leads

    def read_bookmarks(self, said):
        """The bookmarks in one: title, place, whether it is open, and those in it."""
        found, at = [], self.document.get(said.get('First'))
        while at:
            place = self.place(at['Dest'] if 'Dest' in at else self.document.get(at['A'])['D'])
            found.append((written(at['Title']), place, at.get('Count', 0) > 0, self.read_bookmarks(at)))
            at = self.document.get(at.get('Next'))
        return found


def list_difference(name, old, new):
    """The first difference between two lists of what is around the pages."""
    if near(old, new, NEAR):
        return None
    if len(old) != len(new):
        return 'there were %d %s and are %d' % (len(old), name, len(new))
    a, b = next((a, b) for a, b in zip(old, new) if not near(a, b, NEAR))
    return 'of its %s, one is %s and was %s' % (name, said(b)[:300], said(a)[:300])


def compare(old, new, allowed=None, text_only=False):
    """None when two PDF files show the same, else the first difference, for a
    person. allowed, given two marks that differ, says whether they may. With
    text_only, only the letters are compared, wherever they are in groups."""
    a, b = Shown(old), Shown(new)
    if a.document.rough != b.document.rough:
        a, b = Shown(old, True), Shown(new, True)
    if len(a.pages) != len(b.pages):
        return 'there were %d pages and are %d' % (len(a.pages), len(b.pages))
    for i, (p, q) in enumerate(zip(a.pages, b.pages)):
        text = None
        if not near(p.box, q.box, NEAR):
            text = 'it is %s and was %s' % (said(q.box), said(p.box))
        if text_only:
            text = text or marks_difference(letters(p.marks), letters(q.marks), allowed)
        else:
            text = text or marks_difference(p.marks, q.marks, allowed) or list_difference('links', a.links[i], b.links[i])
        if text:
            return 'page %d: %s%s' % (i + 1, text, text_difference(letters(p.marks), letters(q.marks)))
    if text_only:
        return None
    return (list_difference('named places', sorted(a.places.items()), sorted(b.places.items()))
            or list_difference('bookmarks', a.bookmarks, b.bookmarks)
            or list_difference('entries about itself', sorted(a.about.items()), sorted(b.about.items())))


def letters(marks):
    """The letters among marks, also those in groups."""
    found = []
    for mark in marks:
        if mark.kind == 'letter':
            found.append(mark)
        elif mark.kind == 'group':
            found += letters(mark['marks'])
    return found


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('old', metavar='FILE')
    ap.add_argument('new', metavar='NEW', nargs='?')
    args = ap.parse_args(argv)
    with open(args.old, 'rb') as f:
        old = f.read()
    if args.new:
        with open(args.new, 'rb') as f:
            text = compare(old, f.read())
        print(text or 'They show the same.')
        return 1 if text else 0
    shown = Shown(old)
    for i, page in enumerate(shown.pages):
        print('page %d, %s' % (i + 1, said(page.box)))
        for mark in page.marks:
            print('  %s' % mark)
        for link in shown.links[i]:
            print('  a link at %s to %s' % (said(link[0]), said(link[1])))
    for name, what in (('places', shown.places), ('bookmarks', shown.bookmarks), ('about', shown.about)):
        print('%s: %s' % (name, what))
    return 0


if __name__ == '__main__':
    sys.exit(main())
