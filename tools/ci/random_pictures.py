#!/usr/bin/env python3
# Copyright (C) 2027 OXT-Beyond contributors.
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

"""Makes programs about pictures at random, for random_programs.py.

Each program brings a few pictures of its own, in one of the formats that the
engine reads. Most of them are damaged: bytes are others, parts are
missing or there twice, or the end is cut off. The program puts them into
images, turns, crops and resizes these, writes them in another format, and
shows them in buttons, fields and graphics.

A program is a list of statements for random-steps.livecodescript, which does
one after another and tells what each gave. Its first ones are the pictures,
as "picture 1 (its bytes in base64)". At the end the script tells what the
images look like.

(fuzz_import.py opens damaged pictures too, each in an engine of its own with
little memory: also those that say they are enormous. Here none has more than
a quarter of a million pixels, so that a hundred programs take a second.)"""

import base64
import os
import random
import re
import struct
import zlib

import fuzz_import
import random_language

CI = os.path.dirname(os.path.abspath(__file__))

# The script that runs the programs, in this folder (and those of random_files.py)
RUNNER = 'random-steps.livecodescript'

# More than this, and a program takes longer than it is worth
MOST_PIXELS = 250000

# Of a hundred pictures, so many are as they should be
WHOLE = 30


# --- PNG

# Where the first pixel of each pass of an interlaced PNG is, and how far apart the others are
PASSES = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))
# The numbers that a pixel has, by the kind of PNG
NUMBERS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}


def _png(width, height, bits, kind, *parts, interlaced=0):
    """The parts of a PNG, [(name, bytes)], with its rows as they are before they are compressed"""
    chance = random.Random('%d %d %d %d' % (width, height, bits, kind))
    rows = b''
    for left, top, across, down in PASSES if interlaced else ((0, 0, 1, 1),):
        columns, lines = -((left - width) // across), -((top - height) // down)
        if columns > 0:
            for _ in range(lines):
                size = -(-columns * NUMBERS[kind] * bits // 8)
                rows += bytes([chance.randrange(5)]) + bytes(chance.randrange(256) for _ in range(size))
    header = struct.pack('>IIBBBBB', width, height, bits, kind, 0, 0, interlaced)
    return [(b'IHDR', header)] + list(parts) + [(b'IDAT', rows), (b'IEND', b'')]


def _png_file(parts):
    data = b'\x89PNG\r\n\x1a\n'
    for name, content in parts:
        if name == b'IDAT':
            # (Not made smaller, as what comes of that depends on the library)
            content = zlib.compress(content, 0)
        data += struct.pack('>I', len(content)) + name + content + struct.pack('>I', zlib.crc32(name + content))
    return data


def _colours(count):
    return bytes(number * 85 % 256 for number in range(count * 3))


GAMMA = (b'gAMA', struct.pack('>I', 100000))
PNGS = {
    'grey 1': _png(9, 5, 1, 0),
    'grey 2': _png(9, 5, 2, 0),
    'grey 4': _png(5, 4, 4, 0),
    'grey 8': _png(5, 4, 8, 0, GAMMA),
    'grey 8 with one that is clear': _png(5, 4, 8, 0, (b'tRNS', b'\0\x10')),
    'grey 16': _png(3, 3, 16, 0),
    'grey and alpha 8': _png(5, 4, 8, 4),
    'grey and alpha 16': _png(3, 3, 16, 4),
    'colours 8': _png(5, 4, 8, 2, (b'sRGB', b'\0'), (b'pHYs', struct.pack('>IIB', 5669, 5669, 1))),
    'colours 8 with one that is clear': _png(5, 4, 8, 2, (b'tRNS', bytes(6))),
    'colours 16': _png(3, 3, 16, 2, (b'cHRM', struct.pack('>8I', 31270, 32900, 64000, 33000, 30000, 60000, 15000, 6000))),
    'alpha 8': _png(5, 4, 8, 6, (b'tEXt', b'Title\0a picture')),
    'alpha 16': _png(3, 3, 16, 6, GAMMA),
    'table 1': _png(9, 5, 1, 3, (b'PLTE', _colours(2))),
    'table 2': _png(9, 5, 2, 3, (b'PLTE', _colours(4)), (b'tRNS', b'\0\x80')),
    'table 4': _png(5, 4, 4, 3, (b'PLTE', _colours(16)), (b'bKGD', b'\1')),
    'table 8': _png(5, 4, 8, 3, (b'PLTE', _colours(256)), (b'tRNS', bytes(range(0, 200, 7)))),
    'interlaced alpha 8': _png(9, 9, 8, 6, interlaced=1),
    'interlaced table 4': _png(10, 7, 4, 3, (b'PLTE', _colours(16)), interlaced=1),
    'interlaced grey 1': _png(17, 9, 1, 0, interlaced=1),
}


# --- GIF

def _pixels_of_a_gif(pixels, bits):
    """The pixels as GIF's codes, all of one length: the table of codes is begun anew before it grows"""
    clear = 1 << bits
    codes = []
    for at, pixel in enumerate(pixels):
        codes += ([clear] if at % (clear - 2) == 0 else []) + [pixel]
    codes.append(clear + 1)
    number = sum(code << at * (bits + 1) for at, code in enumerate(codes))
    data = number.to_bytes(-(-len(codes) * (bits + 1) // 8), 'little')
    return bytes([bits]) + b''.join(bytes([len(data[at:at + 255])]) + data[at:at + 255]
                                    for at in range(0, len(data), 255)) + b'\0'


def _gif(width, height, *frames, bits=2, turns=None):
    """A GIF of frames (left, top, width, height, what is done with it before the next one, the number of
    the colour that is clear or None, interlaced, whether it has colours of its own)"""
    data = b'GIF89a' + struct.pack('<HHBBB', width, height, 0x80 | bits - 1, 0, 0) + _colours(1 << bits)
    if turns is not None:
        data += b'!\xff\x0bNETSCAPE2.0\x03\x01' + struct.pack('<H', turns) + b'\0'
    for left, top, across, down, after, clear, interlaced, own in frames:
        data += b'!\xf9\x04' + struct.pack('<BHBB', after << 2 | (clear is not None), 10, clear or 0, 0)
        data += b',' + struct.pack('<HHHHB', left, top, across, down, interlaced << 6 | (0x80 | bits - 1 if own else 0))
        data += _colours(1 << bits)[::-1] if own else b''
        data += _pixels_of_a_gif([at * 3 % (1 << bits) for at in range(across * down)], bits)
    return data + b';'


# --- JPEG, which others made: nothing of the standard library writes one

JPEGS = {name: base64.b64decode(data) for name, data in {
    'in more than one pass':
        '/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6j'
        'q62rZ4C8ybqmx5moq6T/2wBDARweHigjKE4rK06kbl1upKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSk'
        'pKSkpKSkpKT/wgARCAAJABEDASIAAhEBAxEB/8QAFgABAQEAAAAAAAAAAAAAAAAAAwAE/8QAFQEBAQAAAAAAAAAAAAAAAAAAAgT/'
        '2gAMAwEAAhADEAAAAQZWAz2uNP8A/8QAGBAAAwEBAAAAAAAAAAAAAAAAAAEDEBL/2gAIAQEAAQUCUxTOBb//xAAXEQADAQAAAAAA'
        'AAAAAAAAAAAAAQMT/9oACAEDAQE/AZ0Zoz//xAAXEQADAQAAAAAAAAAAAAAAAAAAARIh/9oACAECAQE/Aawpn//EABQQAQAAAAAA'
        'AAAAAAAAAAAAACD/2gAIAQEABj8CX//EABoQAQABBQAAAAAAAAAAAAAAAAABEBExUWH/2gAIAQEAAT8hXBbpiin/2gAMAwEAAgAD'
        'AAAAEDDP/8QAFBEBAAAAAAAAAAAAAAAAAAAAEP/aAAgBAwEBPxAr/8QAFhEBAQEAAAAAAAAAAAAAAAAAEQEQ/9oACAECAQE/EKGZ'
        'f//EABwQAAIABwAAAAAAAAAAAAAAAAABEBExQWFxgf/aAAgBAQABPxBbU2hRxChsv5D/2Q==',
    'for print':
        '/9j/7gAOQWRvYmUAZAAAAAAA/9sAQwAbEhQXFBEbFxYXHhwbIChCKyglJShROj0wQmBVZWRfVV1baniZgWpxkHNbXYW1hpCeo6ut'
        'q2eAvMm6pseZqKuk/8AAFAgACQARBEMRAE0RAFkRAEsRAP/EABkAAQADAQEAAAAAAAAAAAAAAAAEBQYBAv/EACwQAAEDAgMDDQAA'
        'AAAAAAAAAAABAgQDEQUVQRIxYhQhIjVCRFNzg5GywtL/2gAOBEMATQBZAEsAAD8AqYGhGyXhK/DcPp1qK1qyo2m1Lq5TTGjgaDJe'
        'EmckjIibEVqKtlalTpOcll7KbudN97AtBkvCeLwPAjezf2DEQNDSnI3Vcbzm/FwNHA0BJxDvvpfQFoDgP//Z',
    'grey':
        '/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABQODxIPDRQSEBIXFRQYHjIhHhwcHj0sLiQySUBMS0dARkVQWnNiUFVtVkVGZIhlbXd7'
        'gYKBTmCNl4x9lnN+gXz/wAALCAAJABEBAREA/8QAFgABAQEAAAAAAAAAAAAAAAAABQME/8QAIhAAAQIEBwEAAAAAAAAAAAAAAAEC'
        'AwURIQQVMkJScYGR/9oACAEBAAA/ADMPKUVKq2wjBlKWoz6XytvBC8DQ3sQZu8NB/9k=',
    'that can begin again in the middle':
        '/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABsSFBcUERsXFhceHBsgKEIrKCUlKFE6PTBCYFVlZF9VXVtqeJmBanGQc1tdhbWGkJ6j'
        'q62rZ4C8ybqmx5moq6T/2wBDARweHigjKE4rK06kbl1upKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSkpKSk'
        'pKSkpKSkpKT/wAARCAAJABEDASIAAhEBAxEB/8QAFwABAQEBAAAAAAAAAAAAAAAABAADBf/EAB8QAAIBAwUBAAAAAAAAAAAAAAAB'
        'AwIFUhEUMkFxgf/EABUBAQEAAAAAAAAAAAAAAAAAAAME/8QAGxEAAgIDAQAAAAAAAAAAAAAAAAIEEQEDExT/3QAEAAH/2gAMAwEA'
        'AhEDEQA/AAwW5NatDIresBcPFejKO/gOdlJdAxpDn//Q02FOKI65EvViz0Of/9k=',
}.items()}


def _with_part(jpeg, number, content):
    """A JPEG with another part at its start"""
    return jpeg[:2] + b'\xff' + bytes([number]) + struct.pack('>H', len(content) + 2) + content + jpeg[2:]


def _turned(order, how):
    """What a camera writes into a photo that has to be turned, with the bytes of a number in that order"""
    entries = [(271, 3, 1, 7), (274, 3, 1, how)]
    data = (b'II' if order == '<' else b'MM') + struct.pack(order + 'HIH', 42, 8, len(entries))
    for entry in entries:
        data += struct.pack(order + 'HHIHxx', *entry)
    return b'Exif\0\0' + data + bytes(4)


def _drawing(width, height, numbers, steps):
    """An SVG as the engine keeps it: its size, its numbers, and what is drawn with them (a colour and a
    polygon of three points, then a colour and a rectangle)"""
    return struct.pack('<4sffI%dfI%dB' % (len(numbers), len(steps)), b'LCD\0', width, height, len(numbers), *numbers,
                       len(steps), *steps)


EPS = (b'%!PS-Adobe-3.0 EPSF-3.0\n%%BoundingBox: 0 0 100 50\n%%EndComments\n%%BeginPreview: 8 1 1 1\n% 00\n'
       b'%%EndPreview\n%%Page: 1 1\nnewpath 0 0 moveto 100 50 lineto stroke\n%%Trailer\n%%EOF\n')


def _others():
    """{name: bytes}: the pictures that are not PNGs"""
    found = dict(fuzz_import.made_images())
    found.update(('JPEG ' + name, data) for name, data in JPEGS.items())
    for name in fuzz_import.IMAGE_FILES:
        if name.endswith('.jpg'):
            with open(os.path.join(fuzz_import.REPO, name), 'rb') as f:
                found[name] = f.read()
    grey, print_ = JPEGS['grey'], JPEGS['for print']
    found.update({
        'JPEG turned 6': _with_part(grey, 0xe1, _turned('<', 6)),
        'JPEG turned 3': _with_part(print_, 0xe1, _turned('>', 3)),
        'GIF': _gif(5, 4, (0, 0, 5, 4, 0, None, 0, False)),
        'GIF interlaced': _gif(9, 11, (0, 0, 9, 11, 0, 1, 1, False), bits=3),
        'GIF frames': _gif(6, 5, (0, 0, 6, 5, 1, None, 0, False), (1, 1, 3, 2, 2, 0, 0, True),
                           (2, 0, 4, 5, 3, 2, 1, False), (0, 3, 2, 2, 0, None, 0, False), turns=0),
        'GIF frames past its edge': _gif(4, 4, (2, 2, 4, 4, 1, 1, 0, False), (0, 0, 4, 4, 2, None, 0, True), turns=3),
        'drawing': _drawing(20, 10, (1, 0, 0, 1, 2, 1, 18, 2, 10, 9, 0, 0, 1, 1, 0, 0, 5, 5),
                            (2, 1, 19, 6, 2, 1, 13, 0)),
        'drawing without a size': _drawing(0, 0, (), (0,)),
        'EPS': EPS,
        'EPS with a header': struct.pack('<I7I', 0xc6d3d0c5, 32, len(EPS), 0, 0, 0, 0, 0xffff) + EPS,
    })
    return found


OTHERS = _others()


# --- Damage

def _numbers_at(data, at, form):
    size = struct.calcsize(form)
    return struct.unpack(form, data[at:at + size]) if len(data) >= at + size else (0, 0)


def _gif_pixels(data):
    """The pixels of all frames of a GIF"""
    def after_blocks(at):
        while at < len(data) and data[at]:
            at += data[at] + 1
        return at + 1
    width, height = _numbers_at(data, 6, '<HH')
    at = 13 + (3 << (data[10] & 7) + 1 if len(data) > 10 and data[10] & 0x80 else 0)
    frames, most = 1, 0
    while at < len(data) and data[at] in b'!,':
        if data[at] == ord('!'):
            at = after_blocks(at + 2)
            continue
        across, down = _numbers_at(data, at + 5, '<HH')
        frames, most = frames + 1, max(most, across * down)
        own = data[at + 9] if len(data) > at + 9 else 0
        at = after_blocks(at + 11 + (3 << (own & 7) + 1 if own & 0x80 else 0))
    return frames * max(width * height, most)


def pixels_of(data):
    """How many pixels a picture says it has, or more: what it says can be in more than one place"""
    if data.startswith(b'\x89PNG'):
        width, height = _numbers_at(data, 16, '>II')
        return width * height
    if data.startswith(b'GIF'):
        return _gif_pixels(data)
    if data.startswith(b'\xff\xd8'):
        sizes = [_numbers_at(data, at.start() + 5, '>HH')
                 for at in re.finditer(rb'\xff[\xc0-\xc3\xc5-\xc7\xc9-\xcb\xcd-\xcf]', data)]
        return max([width * height for width, height in sizes] or [0])
    if data.startswith(b'BM'):
        width, height = _numbers_at(data, 18, '<ii')
        old_width, old_height = _numbers_at(data, 18, '<HH')
        return max(abs(width) * abs(height), old_width * old_height)
    if data.startswith((b'/* XPM', b'#define', b'P')):
        numbers = sorted(int(number) for number in re.findall(rb'\d{1,12}', data[:400]))
        return numbers[-1] * max(numbers[-2], 1) if len(numbers) > 1 else 0
    if data.startswith((b'%!', b'\xc5\xd0\xd3\xc6')):
        return 0
    if data.startswith(b'LCD\0'):
        width, height = _numbers_at(data, 4, '<ff')
        # (One of them can be no number at all)
        return int(abs(width * height)) if abs(width * height) < 1e15 else 10 ** 15
    # A picture of xwd says so nowhere: it can be any that is none of the others
    width, height = _numbers_at(data, 16, '>II')
    return width * height


def _damaged_png(chance, parts):
    parts = list(parts)
    for _ in range(chance.randint(1, 3)):
        at = chance.randrange(len(parts))
        name, content = parts[at]
        how = chance.random()
        if how < .65:
            # (What is most telling is in the header)
            at = 0 if chance.random() < .3 else at
            name, content = parts[at]
            parts[at] = (name, fuzz_import.mutate(chance, content or b'\0'))
        elif how < .75:
            parts[at] = (name, content[:chance.randrange(len(content) + 1)])
        elif how < .83 and len(parts) > 1:
            del parts[at]
        elif how < .91:
            parts.insert(chance.randrange(len(parts) + 1), parts[at])
        else:
            parts[at] = (bytes(chance.sample(name, 4)), content)
    data = _png_file(parts)
    return data[:chance.randrange(8, len(data))] if chance.random() < .1 else data


def picture(chance):
    """The bytes of a picture, damaged or not"""
    name = chance.choice(list(PNGS) + sorted(OTHERS))
    whole = _png_file(PNGS[name]) if name in PNGS else OTHERS[name]
    if chance.randrange(100) < WHOLE:
        return whole
    for _ in range(20):
        data = _damaged_png(chance, PNGS[name]) if name in PNGS else fuzz_import.mutate(chance, whole)
        if pixels_of(data) <= MOST_PIXELS:
            return data
    return whole


# --- Programs

class Maker(random_language.Tables):
    """What makes one program"""

    words = {
        'n': ['1', '1', '1', '2', '2', '3'],
        'image': ['image "i1"'] * 5 + ['image "i2"'] * 3 + ['image "i3"'] * 2 + ['image (the number of images)'],
        'object': ['{image}', '{image}', '{image}', '{image}', 'button "b"', 'field "f"', 'graphic "g"', 'card 1'],
        'small': '0 1 1 2 2 3 4 5 -1 -2 7 100'.split(),
        'length': '0 1 2 3 5 8 9 16 17 33 64 100 300 -5 2.5'.split(),
        'angle': '0 90 180 270 -90 45 30 1 359 360 720 -45 33.5 100000 "x"'.split(),
        'rect': ['0, 0, 10, 10', '0, 0, 1, 1', '2, 3, 7, 8', '10, 10, 5, 5', '-5, -5, 20, 20', '0, 0, 40, 3',
                 '5, 5, 5, 5', '12, 12, 26, 18', '3, 2, 9, 12', '100, 100, 200, 300', '0, 0, 0, 0', '-10, -10, -2, -2',
                 '1, 1, 2, 2', '"1,2"'],
        'part': ['(the rect of {object})', '(the rect of {object})', '(the rect of {object})', '{rect}'],
        'size': ['10, 10', '1, 1', '40, 3', '0, 0', '-3, 5', '200, 200', '16, 8', '7, 90'],
        'what': ['imageData', 'imageData', 'alphaData', 'maskData', 'text', 'text', 'width', 'height', 'rect',
                 'formattedWidth', 'formattedHeight', 'frameCount', 'currentFrame', 'repeatCount', 'palindromeFrames',
                 'hotSpot', 'angle', 'paintCompression', 'centerRect', 'size', 'metadata["density"]', 'frameDurations',
                 'playRate', 'constantMask', 'colorOverlay["color"]', 'opaque', 'ink', 'filename'],
        'format': ['PNG{colours}', 'PNG{colours}', 'PNG{colours}', 'GIF{colours}', 'GIF{colours}', 'raw{colours}',
                   'raw{colours}', 'raw argb{colours}', 'raw rgba', 'raw bgra', 'raw abgr', 'JPEG', 'BMP', 'paint', 'PPM',
                   'mask', 'XBM', 'XWD', 'EPS'],
        'colours': ['', '', '', '', '', '', ' with 2 color palette', ' with 16 color palette', ' with 256 color palette',
                    ' with standard palette', ' with optimized palette', ' with 1 color palette', ' with 1000 color palette',
                    ' with palette "red,green,blue"', ' with palette "255,0,0" & return & "black"', ' with palette ""'],
        'quality': ['"normal"', '"good"', '"best"', '"nothing"'],
        'way': ['horizontal', 'vertical'],
        'effect': ['dropShadow', 'innerShadow', 'outerGlow', 'innerGlow', 'colorOverlay'],
        'of an effect': ['"color"] of {object} to "red"', '"size"] of {object} to 5', '"size"] of {object} to 255',
                         '"distance"] of {object} to 20', '"opacity"] of {object} to 100', '"spread"] of {object} to 200',
                         '"filter"] of {object} to "box3pass"', '"blendMode"] of {object} to "multiply"'],
        'ink': ['"blend"', '"srcCopy"', '"reverse"', '"transparent"', '"srcAnd"', '"noOp"', '"blendDifference"',
                '"addMax"', '"blendClear"'],
        'milliseconds': ['40', '0', '-1', '"40" & return & "60.4" & return & return & "9"', 'empty', '"10,20"'],
        'boolean': ['true', 'false'],
        'bytes': ['empty', 'pixels(4, {number of image})', 'pixels(4, {number of image})', 'pixels(4, {number of image}) & "x"',
                  'byte 1 to -2 of pixels(4, {number of image})', 'pixels(100)', 'picture({n})'],
        'single bytes': ['empty', 'pixels(1, {number of image})', 'pixels(1, {number of image})', 'pixels(3)', 'picture({n})'],
        'number of image': ['1', '1', '2', '3'],
        'place': '1 2 3 8 20 50 100 -2 -10 -50'.split(),
        'last frame': ['the frameCount of {image}', '{small}', '{small}'],
        'cache': ['0', '0', '1000', '268435456'],
        'compression': ['"rle"', '"png"', '"gif"', '"jpeg"', '"nothing"'],
        'pattern': ['backgroundPattern', 'backgroundPattern', 'foregroundPattern', 'topPattern', 'borderPattern'],
        'with pattern': ['graphic "g"', 'graphic "g"', 'button "b"', 'field "f"', 'card 1'],
    }
    expressions = {
        'step': ((
            (60, 'put picture({n}) into {image}'), (10, 'set the text of {image} to picture({n})'),
            (30, 'set the filename of {image} to "p{n}"'), (2, 'set the filename of {image} to empty'),
            (12, 'import paint from file "p{n}"'), (6, 'import paint from file "p{n}" with mask "p{n}"'),
            (5, 'import eps from file "p{n}"'),
            (8, 'put byte {place} to {place} of picture({n}) into {image}'),
            (60, 'put the {what} of {image} into tV'), (6, 'put tV into {image}'), (3, 'put {image} into tV'),
            (6, 'put the text of {image} into {image}'), (2, 'put the properties of {image} into tV'),
            (15, 'set the width of {image} to {length}'), (15, 'set the height of {image} to {length}'),
            (10, 'set the rect of {image} to {rect}'), (3, 'set the lockLoc of {image} to {boolean}'),
            (20, 'set the currentFrame of {image} to {last frame}'), (3, 'set the repeatCount of {image} to {small}'),
            (2, 'set the palindromeFrames of {image} to {boolean}'), (2, 'set the constantMask of {image} to {boolean}'),
            (3, 'set the frameDurations of {image} to {milliseconds}'), (2, 'set the playRate of {image} to {small}'),
            (12, 'set the angle of {image} to {angle}'), (12, 'rotate {image} by {angle}'), (10, 'flip {image} {way}'),
            (12, 'crop {image} to {rect}'), (8, 'set the resizeQuality of {image} to {quality}'),
            (8, 'set the centerRect of {image} to {rect}'), (3, 'set the hotSpot of {image} to {size}'),
            (14, 'set the imageData of {image} to {bytes}'), (8, 'set the alphaData of {image} to {single bytes}'),
            (5, 'set the maskData of {image} to {single bytes}'), (4, 'set the alwaysBuffer of {image} to {boolean}'),
            (45, 'export {image} to tV as {format}'), (5, 'export {image} to file "out" with mask "mask" as PBM'),
            (5, 'export {image} to file "p{n}" as {format}'),
            (20, 'export snapshot from {object} to tV as {format}'),
            (8, 'export snapshot from {object} at size {size} to tV as PNG'),
            (8, 'export snapshot from rect {part} of {object} to tV as PNG'), (6, 'import snapshot from {object}'),
            (3, 'import snapshot from rect {part} of {object}'),
            (5, 'clone {image}'), (4, 'copy {image} to card 1'), (4, 'delete {image}'), (3, 'copy {image}'), (3, 'paste'),
            (8, 'set the icon of button "b" to the id of {image}'),
            (8, 'set the imageSource of char {small} of field "f" to the id of {image}'),
            (3, 'set the imageSource of char {small} of field "f" to "p{n}"'),
            (4, 'put the formattedHeight of field "f" into tV'), (2, 'put the formattedWidth of field "f" into tV'),
            (8, 'set the {pattern} of {with pattern} to the id of {image}'),
            (3, 'set the ink of {object} to {ink}'), (4, 'set the blendLevel of {object} to {length}'),
            (8, 'set the {effect}[{of an effect}'), (3, 'set the visible of {image} to {boolean}'),
            (2, 'set the JPEGQuality to {length}'), (2, 'set the cursor to the id of {image}'),
            # A file that an image shows gets another picture, a part of one, or is gone, and the
            # pixels that were read of it may be let go
            (12, 'put picture({n}) into url "binfile:p{n}"'),
            (4, 'put byte 1 to {place} of picture({n}) into url "binfile:p{n}"'), (2, 'delete file "p{n}"'),
            (4, 'set the imageCacheLimit to {cache}'), (2, 'prepare {image}'), (2, 'prepare image file "p{n}"'),
            (4, 'set the paintCompression to {compression}'),
        ),),
    }


def program(seed, number):
    """(how it is run, its lines): the same for the same seed and number, always"""
    maker = Maker(random.Random('%s/%s' % (seed, number)))
    lines = ['picture %d %s' % (at + 1, base64.b64encode(picture(maker.chance)).decode())
             for at in range(maker.chance.choice([1, 2, 3]))]
    lines.append(maker.chance.choice(['put picture(1) into image "i1"', 'set the filename of image "i1" to "p1"',
                                      'put picture(1) into image "i1"', 'import paint from file "p1"']))
    for _ in range(maker.chance.choice([3, 6, 12, 20])):
        lines.append(maker.make('step', 0))
    return 'pictures', lines


def text_of(how, lines):
    """What the engine is given"""
    return '\n'.join(lines)
