#!/usr/bin/env python3
"""Write the fonts that tests/lcs/core/interface/font-names.livecodescript
uses.

Each has one box for every character from the space to "~". It is two ems wide,
which a letter of no ordinary font is, and three in the bold font: so the width
of a text tells whether it is drawn in the font, and in which face. What matters
is what the fonts are called:

  windows-names.ttf   "OXT Test Sans". It has its names for Windows only, as
                      many fonts of these years do: none as a Mac had them
                      before OS X
  other-alphabet.ttf  a name in Japanese, and no other
  bold.ttf, plain.ttf "OXT Test Family Bold" and "OXT Test Family Regular": a
                      family whose plain font is not called by the name of the
                      family alone, and is not its first in the alphabet

    python3 tests/lcs-input-files/fonts/make-fonts.py [folder]

(into this folder if none is given; tools/ci/tests/test_font_names.py writes
them into another one, and compares)
"""

import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
EM = 1000
FIRST, LAST = 0x20, 0x7e
ASCENT, DESCENT = 800, 200
TOP, MARGIN = 700, 100

ENGLISH, JAPANESE = 0x0409, 0x0411

# (file, family, style, language, weight, width of a character)
FONTS = (
    ('windows-names.ttf', 'OXT Test Sans', 'Regular', ENGLISH, 400, 2 * EM),
    ('other-alphabet.ttf', '\u66f8\u4f53\u30c6\u30b9\u30c8', 'Regular', JAPANESE, 400, 2 * EM),
    ('bold.ttf', 'OXT Test Family', 'Bold', ENGLISH, 700, 3 * EM),
    ('plain.ttf', 'OXT Test Family', 'Regular', ENGLISH, 400, 2 * EM),
)


def names(family, style, language):
    """The name table: every name for Windows, in Unicode (3, 1)."""
    full = '%s %s' % (family, style)
    ascii_family = family if language == ENGLISH else 'OXT Test %x' % language
    texts = ((1, family), (2, style), (3, full + ' 1.0'), (4, full), (5, 'Version 1.0'),
             (6, '%s-%s' % (ascii_family.replace(' ', ''), style)))
    records = text = b''
    for number, name in texts:
        name = name.encode('utf-16-be')
        records += struct.pack('>6H', 3, 1, language, number, len(name), len(text))
        text += name
    return struct.pack('>3H', 0, len(texts), 6 + len(records)) + records + text


def characters():
    """The cmap table: a format 4 subtable, in which every character has glyph
    1. Its second segment is the one that ends every such table."""
    count = LAST - FIRST + 1
    table = (struct.pack('>4H', 2 * 2, 4, 1, 0)
             + struct.pack('>2H', LAST, 0xffff) + struct.pack('>H', 0)
             + struct.pack('>2H', FIRST, 0xffff)
             + struct.pack('>2H', 0, 1)
             + struct.pack('>2H', 2 * 2, 0)
             + struct.pack('>%dH' % count, *[1] * count))
    return struct.pack('>2H', 0, 1) + struct.pack('>2HI', 3, 1, 12) + struct.pack('>3H', 4, 6 + len(table), 0) + table


def box(width):
    """Glyph 1."""
    right = width - MARGIN
    return (struct.pack('>5h', 1, MARGIN, 0, right, TOP)
            + struct.pack('>2H', 3, 0) + b'\1' * 4
            + struct.pack('>4h', MARGIN, 0, right - MARGIN, 0)
            + struct.pack('>4h', 0, TOP, 0, -TOP)
            + b'\0' * 2)


def padded(data):
    return data + b'\0' * (-len(data) % 4)


def checksum(data):
    data = padded(data)
    return sum(struct.unpack('>%dI' % (len(data) // 4), data)) & 0xffffffff


def font(family, style, language, weight, width):
    bold = weight >= 700
    glyph = box(width)
    tables = {
        b'OS/2': (struct.pack('>H h 3H', 4, width, weight, 5, 0)
                  + struct.pack('>10h h', 650, 600, 0, 75, 650, 600, 0, 350, 50, 300, 0) + b'\0' * 10
                  + struct.pack('>4I 4s', 1, 0, 0, 0, b'OXTB')
                  + struct.pack('>3H 3h 2H', 0x20 if bold else 0x40, FIRST, LAST, ASCENT, -DESCENT, 0, ASCENT, DESCENT)
                  + struct.pack('>2I 2h 3H', 1, 0, 500, TOP, 0, FIRST, 1)),
        b'cmap': characters(),
        b'glyf': glyph,
        # its third number is the checksum of the font, below
        b'head': struct.pack('>4I 2H 2q 4h 2H 3h', 0x10000, 0x10000, 0, 0x5f0f3cf5, 3, EM, 0, 0,
                             MARGIN, 0, width - MARGIN, TOP, 1 if bold else 0, 8, 2, 0, 0),
        b'hhea': struct.pack('>I 3h H 11h H', 0x10000, ASCENT, -DESCENT, 0, width, MARGIN, MARGIN, width - MARGIN,
                             1, 0, 0, 0, 0, 0, 0, 0, 2),
        b'hmtx': struct.pack('>Hh Hh', EM, 0, width, MARGIN),
        # glyph 0, which a character that the font has not is, is empty
        b'loca': struct.pack('>3H', 0, 0, len(glyph) // 2),
        b'maxp': struct.pack('>I 14H', 0x10000, 2, 4, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0),
        b'name': names(family, style, language),
        b'post': struct.pack('>I i 2h 5I', 0x30000, 0, -100, 50, 0, 0, 0, 0, 0),
    }

    count = len(tables)
    power = count.bit_length() - 1
    header = struct.pack('>I 4H', 0x10000, count, 16 << power, power, (count << 4) - (16 << power))
    places, data = {}, b''
    for tag in sorted(tables):
        places[tag] = len(header) + 16 * count + len(data)
        data += padded(tables[tag])
    directory = b''.join(struct.pack('>4s 3I', tag, checksum(tables[tag]), places[tag], len(tables[tag]))
                         for tag in sorted(tables))
    whole = header + directory + data
    at = places[b'head'] + 8
    return whole[:at] + struct.pack('>I', (0xb1b0afba - checksum(whole)) & 0xffffffff) + whole[at + 4:]


def main(folder=HERE):
    for name, *what in FONTS:
        with open(os.path.join(folder, name), 'wb') as f:
            f.write(font(*what))


if __name__ == '__main__':
    main(*sys.argv[1:2])
