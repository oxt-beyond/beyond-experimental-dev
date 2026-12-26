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

"""Fuzzes the drawing library: libgraphics and the Skia under it.

Everything the engine draws goes through libgraphics, and through
thirdparty/libskia, which is Skia as LiveCode carried it (a revision of
2017) with OXT-Beyond's changes, so nobody else fuzzes it as it is built
here. A script reaches it with numbers of its own: a graphic's points
and angles, a gradient's stops and repeats, an effect's size, a widget's
canvas, where any number at all can be a coordinate, a radius or a
transform; and with bytes of its own: drawing data (what the drawing
library compiles an SVG into), which a script can put in an image.

This builds tools/ci/tests/thirdparty/graphics_ops.cpp with the
compiler's address and arithmetic checks in libgraphics and the address
checks in Skia (tools/ci/tests/test_graphics_ops.py), and gives it:

- calls on a drawing context, as a list: bytes at random, which the
  program reads as calls with numbers that are now and then enormous,
  tiny, negative, infinite or not numbers at all; and calls put together
  here with ordinary numbers and one or two such numbers among them;
- drawing data: drawings put together here from every opcode there is,
  whole, and damaged: a byte or a few set to other values, a count made
  larger than what follows, the end cut off.

A case that ends in anything but a clean exit, or does not end in time,
is a finding: its file and what the checks printed are written to --out,
and the run exits 1. A case that does not end in time is run again with
four times as long, and is only slow if it then ends cleanly
(fuzz_harfbuzz.SLOW). Linux, a C++ compiler and the headers of
fontconfig, FreeType, libpng, libjpeg and expat; nothing of the engine
is built.

  python3 tools/ci/fuzz_graphics.py --minutes 10 --jobs 4 --out findings
  python3 tools/ci/fuzz_graphics.py --seed 1f3a --cases 200    # a run again
"""

import argparse
import concurrent.futures
import math
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import fuzz_harfbuzz as fuzz  # noqa: E402

# graphics_ops.cpp's k_notable, in its order: a number that is one of
# these is the byte of its place.
NOTABLE = (
    0.0, 1.0, -1.0, 0.5, 2.0, 8.0, 32.0, 63.0, 64.0, 65.0, 100.0, 255.0, 256.0, 1000.0, -1000.0, 32767.0, 32768.0,
    65536.0, -65536.0, 1e6, -1e6, 1e9, -1e9, 2147483648.0, -2147483648.0, 4294967296.0, 1e20, -1e20, 1e38, -1e38,
    1e-6, 1e-20, 1e-38, 1e-45, 3.4028234663852886e38, -3.4028234663852886e38, math.inf, -math.inf, math.nan,
    3.14159265, 6.2831853, 90.0, 180.0, 360.0, 720.0, -360.0, 0.001, 0.999, 1.001,
)
# The numbers that go wrong first: past what a whole number holds, not
# numbers, and the smallest there are.
WILD = (1e9, -1e9, 2147483648.0, -2147483648.0, 4294967296.0, 1e20, -1e20, 1e38, -1e38, 1e-38, 1e-45,
        3.4028234663852886e38, -3.4028234663852886e38, math.inf, -math.inf, math.nan, 32767.0, 32768.0, 65536.0,
        -65536.0, 1e6, -1e6, -1000.0, 720.0, -360.0)

# The calls of graphics_ops.cpp's run_ops: name -> (byte, what follows:
# n a number, b a byte). The ones with a list or a picture are made by
# the functions below.
CALLS = {
    'save': (0, ''), 'restore': (1, ''), 'flatness': (2, 'n'), 'antialias': (3, 'b'), 'set transform': (4, 'nnnnnn'),
    'opacity': (5, 'n'), 'blend mode': (6, 'b'), 'begin': (7, 'b'), 'end': (8, ''), 'clip to rect': (9, 'nnnn'),
    'set clip to rect': (10, 'nnnn'), 'fill rule': (11, 'b'), 'fill opacity': (12, 'n'), 'fill none': (13, ''),
    'fill color': (14, 'nnnn'), 'stroke opacity': (17, 'n'), 'stroke none': (18, ''), 'stroke color': (19, 'nnnn'),
    'stroke width': (20, 'n'), 'miter limit': (21, 'n'), 'join': (22, 'b'), 'cap': (23, 'b'), 'dash offset': (24, 'n'),
    'concat': (26, 'nnnnnn'), 'rotate': (27, 'n'), 'translate': (28, 'nn'), 'scale': (29, 'nn'), 'reset transform': (30, ''),
    'rectangle': (31, 'nnnn'), 'rounded rectangle': (32, 'nnnnnn'), 'ellipse': (33, 'nnnnn'), 'arc': (34, 'nnnnnnn'),
    'sector': (35, 'nnnnnnn'), 'segment': (36, 'nnnnnnn'), 'line': (37, 'nnnn'), 'dot': (42, 'nn'), 'begin path': (43, ''),
    'move to': (44, 'nn'), 'line to': (45, 'nn'), 'quadratic to': (46, 'nnnn'), 'cubic to': (47, 'nnnnnn'),
    'arc to': (48, 'nnnbnn'), 'close': (49, ''), 'fill': (50, ''), 'stroke': (51, ''), 'fill and stroke': (52, ''),
    'copy path': (54, 'b'),
}
SHAPES = ('rectangle', 'rounded rectangle', 'ellipse', 'arc', 'sector', 'segment', 'line', 'dot')
PAINTS = ('fill', 'stroke', 'fill and stroke')


def number(value):
    """A number as graphics_ops reads one: the byte of a notable value,
    a byte for a multiple of 0.75 from -10 to 76.25, or 100 and a
    float's four bytes."""
    for place, notable in enumerate(NOTABLE):
        if value == notable or (value != value and notable != notable):
            return bytes([place])
    steps = (value + 10) / 0.75
    if steps == int(steps) and 0 <= steps <= 115:
        return bytes([140 + int(steps)])
    return b'\x64' + struct.pack('<f', value)


def call(name, *values):
    """One call of CALLS with its numbers and bytes."""
    byte, takes = CALLS[name]
    assert len(values) == len(takes), name
    out = bytes([byte])
    for kind, value in zip(takes, values):
        out += number(value) if kind == 'n' else bytes([value])
    return out


def gradient(stops, function=0, mirror=0, wrap=0, repeats=1, transform=(32, 0, 0, 32, 32, 32), image_filter=0,
             stroke=False):
    """A fill or stroke gradient: stops are (offset, colour as a 32-bit
    number); repeats above 250 are read as up to the largest count."""
    out = bytes([16 if stroke else 15, len(stops)])
    for offset, colour in stops:
        out += number(offset) + struct.pack('<I', colour)
    out += bytes([function, mirror, wrap, repeats])
    for value in transform:
        out += number(value)
    return out + bytes([image_filter])


def dashes(lengths, phase=None):
    """A dash array, or with a phase the dashes and their phase."""
    out = bytes([25, len(lengths)]) + b''.join(number(length) for length in lengths)
    return out + (b'\x01' if phase is None else b'\x00' + number(phase))


def polygon(points, closed=True):
    return bytes([38 if closed else 39, len(points)]) + b''.join(number(x) + number(y) for x, y in points)


def picture(width, height, pixels=None, raster_format=0):
    """The bytes of a small picture: its size, 256 bytes for its pixels
    and its format (0 opaque, 1 premultiplied, 2 not premultiplied)."""
    return bytes([width, height]) + (pixels or bytes(range(256))) + bytes([raster_format])


def image(rect, width=16, height=16, pixels=None, raster_format=0, image_filter=0):
    return bytes([55]) + picture(width, height, pixels, raster_format) + bytes([image_filter]) + b''.join(
        number(v) for v in rect)


def pattern(transform=(1, 0, 0, 1, 0, 0), width=16, height=16, pixels=None, raster_format=0, stroke=False):
    return bytes([58]) + picture(width, height, pixels, raster_format) + b''.join(
        number(v) for v in transform) + bytes([0, 0 if stroke else 1])


def effects(rect, which=16, size=5, spread=0, offset=(3, 3), blend=0):
    """A layer with effects (which: 1 colour overlay, 2 inner glow, 4
    inner shadow, 8 outer glow, 16 drop shadow) round a shape's
    rectangle; 'end' draws them."""
    out = bytes([59, which, blend])
    out += number(size) + number(spread) + bytes([blend, 0])                                        # inner glow
    out += number(size) + number(spread) + number(offset[0]) + number(offset[1]) + bytes([blend, 0])  # inner shadow
    out += number(size) + number(spread) + bytes([blend])                                           # outer glow
    out += number(size) + number(spread) + number(offset[0]) + number(offset[1]) + bytes([blend, 0])  # drop shadow
    return out + b''.join(number(v) for v in rect)


def ordinary_number(rng):
    """A coordinate on or near the 64 x 64 pixels."""
    return rng.randrange(0, 116) * 0.75 - 10


def ordinary_ops(rng, calls=None):
    """Calls with ordinary numbers, as a stack's objects make them: the
    drawing these make must stay what it was."""
    out = b''
    for _ in range(calls or rng.randint(4, 40)):
        way = rng.random()
        if way < 0.3:
            name = rng.choice(SHAPES)
            values = [ordinary_number(rng) for _ in CALLS[name][1]]
            if name in ('arc', 'sector', 'segment', 'ellipse'):
                values[4] = rng.choice((0, 0, 30, 45, 90))
            out += call(name, *values) + call(rng.choice(PAINTS))
        elif way < 0.4:
            out += polygon([(ordinary_number(rng), ordinary_number(rng)) for _ in range(rng.randint(2, 12))],
                           rng.random() < 0.5) + call(rng.choice(PAINTS))
        elif way < 0.5:
            out += call('move to', ordinary_number(rng), ordinary_number(rng))
            for _ in range(rng.randint(1, 5)):
                name = rng.choice(('line to', 'quadratic to', 'cubic to'))
                out += call(name, *[ordinary_number(rng) for _ in CALLS[name][1]])
            out += (call('close') if rng.random() < 0.5 else b'') + call(rng.choice(PAINTS))
        elif way < 0.6:
            name = rng.choice(('fill color', 'stroke color'))
            out += call(name, *[rng.choice((0, 0.5, 1)) for _ in range(4)])
        elif way < 0.68:
            out += gradient([(i / 4.0, rng.randrange(1 << 32)) for i in range(rng.randint(1, 5))],
                            function=rng.randrange(8), mirror=rng.randrange(2), wrap=rng.randrange(2),
                            repeats=rng.choice((1, 1, 2, 5)), image_filter=rng.randrange(4), stroke=rng.random() < 0.3)
        elif way < 0.76:
            name = rng.choice(('stroke width', 'miter limit', 'fill opacity', 'stroke opacity', 'opacity'))
            out += call(name, rng.choice((0, 0.5, 1, 2, 8)))
        elif way < 0.82:
            name = rng.choice(('join', 'cap', 'fill rule', 'antialias', 'blend mode'))
            out += call(name, rng.randrange(3 if name in ('join', 'cap') else 2 if name != 'blend mode' else 30))
        elif way < 0.88:
            name = rng.choice(('translate', 'scale', 'rotate', 'save', 'restore', 'reset transform'))
            values = {'translate': [rng.choice((-3, 2, 8)), rng.choice((-3, 2, 8))],
                      'scale': [rng.choice((0.5, 1, 2)), rng.choice((0.5, 1, 2, -1))],
                      'rotate': [rng.choice((30, 45, 90, 180))]}.get(name, [])
            out += call(name, *values)
        elif way < 0.92:
            out += dashes([rng.choice((1, 2, 5)) for _ in range(rng.randint(0, 4))], rng.choice((None, 0, 2)))
        elif way < 0.95:
            # (16 wide: the picture's rows are 16 pixels apart, and a
            # narrower one has rows longer than its pixels, which is not
            # ordinary: it is one of the faults)
            out += image([ordinary_number(rng) for _ in range(4)], 16, rng.randint(1, 16),
                         raster_format=rng.randrange(3), image_filter=rng.randrange(4))
        elif way < 0.97:
            out += pattern((rng.choice((0.5, 1, 2)), 0, 0, rng.choice((0.5, 1, 2)), 2, 2), 16,
                           rng.randint(1, 16), raster_format=rng.randrange(3), stroke=rng.random() < 0.3)
        else:
            out += effects([8, 8, 32, 32], which=rng.randrange(32), size=rng.choice((0, 2, 5, 8)),
                           spread=rng.choice((0, 0.5, 1)), blend=rng.randrange(30))
            out += call('rectangle', 8, 8, 32, 32) + call('fill') + call('end')
    return out


def wild_ops(rng):
    """Ordinary calls with some of their numbers made wild: the bytes of
    numbers are found by reading the calls as graphics_ops does, for the
    calls of CALLS (the others are left as they are)."""
    data = bytearray(ordinary_ops(rng))
    by_byte = {byte: takes for byte, takes in CALLS.values()}
    places = []
    at = 0
    while at < len(data):
        takes = by_byte.get(data[at])
        if takes is None:
            break
        at += 1
        for kind in takes:
            if at >= len(data):
                break
            if kind == 'n':
                places.append(at)
                at += 5 if 100 <= data[at] < 140 else 1
            else:
                at += 1
    for place in rng.sample(places, min(len(places), rng.choice((1, 1, 2, 4)))):
        if data[place] < 100 or data[place] >= 140:
            data[place] = NOTABLE.index(rng.choice(WILD)) if rng.random() < 0.9 else rng.randrange(100)
    return bytes(data)


def random_ops(rng):
    """Bytes at random: calls of every kind with numbers of every kind."""
    return bytes(rng.randrange(256) for _ in range(rng.choice((20, 60, 200, 600))))


# Drawing data: the opcodes of libgraphics/src/drawing.cpp.

def count(value):
    """A count as drawing data holds one: seven bits a byte, the least
    significant first, the top bit set on all but the last."""
    out = b''
    while value >= 0x80:
        out += bytes([0x80 | (value & 0x7f)])
        value >>= 7
    return out + bytes([value])


def drawing(opcodes, scalars, width=64.0, height=64.0):
    """Drawing data: the ident, the size, the scalars and the opcodes."""
    return (b'LCD\x00' + struct.pack('<ffI', width, height, len(scalars)) + struct.pack('<%df' % len(scalars), *scalars)
            + struct.pack('<I', len(opcodes)) + bytes(opcodes))


class Drawing:
    """Puts a drawing together an opcode at a time."""

    def __init__(self, rng):
        self.rng = rng
        self.opcodes = bytearray()
        self.scalars = []

    def scalar(self, kind='coordinate'):
        rng = self.rng
        if kind == 'unit':
            value = rng.choice((0, 0.25, 0.5, 1, rng.random()))
        elif kind == 'length':
            value = rng.choice((0, 1, 2, 5, 20, rng.random() * 64))
        else:
            value = rng.random() * 80 - 8
        self.scalars.append(value)

    def scalars_of(self, kinds):
        for kind in kinds:
            self.scalar({'c': 'coordinate', 'u': 'unit', 'l': 'length'}[kind])

    def transform(self):
        if self.rng.random() < 0.5:
            self.opcodes.append(0)
        else:
            self.opcodes.append(1)
            self.scalars += [self.rng.choice((0.5, 1, 2)), 0, 0, self.rng.choice((0.5, 1, 2)), self.rng.randrange(8),
                             self.rng.randrange(8)]

    def paint(self):
        kind = self.rng.randrange(6)
        self.opcodes.append(kind)
        if kind == 1:
            self.scalars_of('uuuu')
        elif kind in (2, 3, 4):
            self.opcodes.append(self.rng.randrange(3))
            self.transform()
            stops = self.rng.randint(0, 5)
            self.opcodes += count(stops)
            self.scalars_of('uuuu' * stops)
            self.scalars_of('u' * stops)
            if kind == 4:
                self.scalars_of('ccl')

    def path(self):
        for _ in range(self.rng.randint(1, 12)):
            opcode = self.rng.randint(1, 13)
            self.opcodes.append(opcode)
            self.scalars_of(('', 'cc', 'cc', 'c', 'c', 'cccccc', 'cccc', 'cccc', 'cc', 'llccc', 'llccc', 'llccc',
                             'llccc', '')[opcode])
        self.opcodes.append(0)

    def opcode(self):
        opcode = self.rng.randint(1, 23)
        self.opcodes.append(opcode)
        if opcode == 1:
            self.transform()
        elif opcode in (2, 5):
            self.paint()
        elif opcode in (3, 6):
            self.scalar('unit')
        elif opcode in (4, 8, 9):
            self.opcodes.append(self.rng.randrange(2 if opcode == 4 else 3))
        elif opcode in (7, 11, 12):
            self.scalar('length')
        elif opcode == 10:
            lengths = self.rng.randint(0, 6)
            self.opcodes += count(lengths)
            self.scalars_of('l' * lengths)
        elif opcode in (13, 14, 15, 16, 17):
            self.scalars_of({13: 'ccll', 14: 'ccllll', 15: 'ccl', 16: 'ccll', 17: 'cccc'}[opcode])
        elif opcode in (18, 19):
            points = self.rng.choice((1, 3, 5, 12, 40, 70))
            self.opcodes += count(points * 2)
            self.scalars_of('cc' * points)
        elif opcode == 20:
            self.path()


def whole_drawing(rng, opcodes=None):
    """A drawing of opcodes at random, each with what it takes."""
    made = Drawing(rng)
    # something to see: a colour to fill with, and a shape
    made.opcodes += bytes([2, 1])
    made.scalars += [0.2, 0.4, 0.8, 1.0]
    for _ in range(opcodes or rng.randint(2, 30)):
        made.opcode()
    made.opcodes.append(0)
    return drawing(made.opcodes, made.scalars, rng.choice((64.0, 64.0, 32.0, 100.5)), rng.choice((64.0, 64.0, 48.0)))


def damage_drawing(rng, data):
    """A drawing damaged: a byte or a few set to other values (a scalar
    made wild, an opcode or a count changed), a count in the header made
    larger, or the end cut off."""
    data = bytearray(data)
    scalars = struct.unpack_from('<I', data, 12)[0] if len(data) >= 16 else 0
    way = rng.random()
    if way < 0.35 and scalars:
        for _ in range(rng.choice((1, 1, 2))):
            struct.pack_into('<f', data, 16 + 4 * rng.randrange(scalars), rng.choice(WILD))
    elif way < 0.75:
        start = min(len(data) - 1, 20 + 4 * scalars)
        for _ in range(rng.choice((1, 1, 2, 4))):
            at = rng.randrange(start, len(data)) if rng.random() < 0.8 else rng.randrange(len(data))
            data[at] = rng.choice(fuzz.EDGES) if rng.random() < 0.3 else rng.randrange(256)
    elif way < 0.85:
        struct.pack_into('<I', data, 12, rng.choice((scalars + 1, scalars * 2 + 3, 0x3fffffff, 0x40000000, 0xffffffff)))
    elif way < 0.92:
        struct.pack_into('<f', data, rng.choice((4, 8)), rng.choice(WILD))
    else:
        del data[rng.randrange(len(data)):]
    return bytes(data)


def make_case(rng):
    """{'mode': 'ops' or 'drawing', 'data', 'kind'}"""
    way = rng.random()
    if way < 0.3:
        return {'mode': 'ops', 'data': random_ops(rng), 'kind': 'calls at random'}
    if way < 0.5:
        return {'mode': 'ops', 'data': wild_ops(rng), 'kind': 'calls with wild numbers'}
    if way < 0.55:
        return {'mode': 'ops', 'data': ordinary_ops(rng), 'kind': 'ordinary calls'}
    if way < 0.65:
        return {'mode': 'drawing', 'data': whole_drawing(rng), 'kind': 'a whole drawing'}
    return {'mode': 'drawing', 'data': damage_drawing(rng, whole_drawing(rng)), 'kind': 'a damaged drawing'}


def run_case(program, mode, path, timeout):
    """None for a clean exit, else what went wrong, in a line, and what
    the program wrote to stderr."""
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=1:allocator_may_return_null=1:max_allocation_size_mb=1024',
               UBSAN_OPTIONS='print_stacktrace=1:halt_on_error=1')
    try:
        result = subprocess.run([program, mode, path], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                                timeout=timeout, env=env)
    except subprocess.TimeoutExpired as e:
        return 'no answer in %g seconds' % timeout, (e.stderr or b'').decode('utf-8', 'replace')
    if result.returncode == 0:
        return None
    stderr = result.stderr.decode('utf-8', 'replace')
    lines = stderr.split('\n')
    summary = [line for line in lines if line.startswith('SUMMARY: ')] + [
        line[line.index('runtime error'):] for line in lines if 'runtime error' in line]
    what = summary[0].strip() if summary else (
        'killed by signal %d' % -result.returncode if result.returncode < 0 else 'exit status %d' % result.returncode)
    return what, stderr


def worker(program, run_seed, number, deadline, cases, timeout, out):
    """Runs cases until the deadline or the count; (count, [(case name,
    what)], [the names of the cases that were only slow])."""
    findings = []
    slow = []
    done = 0
    folder = tempfile.mkdtemp(prefix='fuzz-graphics-')
    try:
        path = os.path.join(folder, 'case')
        while (cases is None or done < cases) and (deadline is None or time.time() < deadline):
            case = make_case(fuzz.case_rng(run_seed, number, done))
            with open(path, 'wb') as f:
                f.write(case['data'])
            wrong = fuzz.run_again_if_late(lambda seconds: run_case(program, case['mode'], path, seconds), timeout)
            name = '%s-%d-%d' % (run_seed, number, done)
            if wrong == 'slow':
                slow.append(name)
            elif wrong is not None:
                os.makedirs(out, exist_ok=True)
                shutil.copyfile(path, os.path.join(out, '%s.%s' % (name, case['mode'])))
                with open(os.path.join(out, name + '.report'), 'w', encoding='utf-8', newline='\n') as f:
                    f.write('%s\n%s\ngraphics_ops %s %s.%s\n\n%s' % (wrong[0], case['kind'], case['mode'], name,
                                                                      case['mode'], wrong[1]))
                findings.append((name, '%s: %s' % (wrong[0], case['kind'])))
            done += 1
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    return done, findings, slow


def build(work):
    """graphics_ops with the checks, built by the library's own test."""
    sys.path.insert(0, os.path.join(CI, 'tests'))
    import test_graphics_ops as graphics
    why = graphics.can_build()
    if why:
        raise RuntimeError(why)
    return graphics.build_graphics(work, graphics.REPO)


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--minutes', type=float, default=10.0, help='how long each worker fuzzes')
    ap.add_argument('--cases', type=int, help='at most this many cases for each worker')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1, help='workers')
    ap.add_argument('--out', default='fuzz-findings', help='the folder for what is found')
    ap.add_argument('--seed', help='the run seed (default: a new one, printed)')
    ap.add_argument('--timeout', type=float, default=60.0,
                    help='seconds before a case is late, and is run again with %d times as long' % fuzz.SLOW)
    ap.add_argument('--program', help='a graphics_ops already built (default: build it)')
    return ap.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    run_seed = args.seed or '%08x' % random.SystemRandom().getrandbits(32)
    work = None
    try:
        program = args.program
        if program is None:
            work = tempfile.mkdtemp(prefix='fuzz-graphics-build-')
            try:
                program = build(work)
            except (RuntimeError, subprocess.CalledProcessError) as e:
                print('graphics_ops could not be built: %s' % e, file=sys.stderr)
                return 2
        print('Run seed %s: %d worker(s)' % (run_seed, args.jobs))
        sys.stdout.flush()
        deadline = None if args.cases is not None and args.minutes <= 0 else time.time() + args.minutes * 60
        total = 0
        findings = []
        slow = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = [pool.submit(worker, program, run_seed, n, deadline, args.cases, args.timeout, args.out)
                       for n in range(args.jobs)]
            for future in futures:
                done, found, late = future.result()
                total += done
                findings += found
                slow += late
    finally:
        if work is not None:
            shutil.rmtree(work, ignore_errors=True)
    print('%d case(s), %d finding(s)' % (total, len(findings)))
    fuzz.report_slow(slow, args.timeout)
    seen = set()
    for name, what in findings:
        print('%s  %s  %s' % ('FOUND' if what not in seen else 'again', name, what))
        seen.add(what)
    if findings:
        print('The cases and reports are in %s; --seed %s makes the cases again.' % (args.out, run_seed))
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
