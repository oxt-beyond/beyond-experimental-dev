#!/usr/bin/env python3
"""Write the damaged pictures that tests/lcs/core/graphics/damaged-images.livecodescript
imports (README.md says what each did to the engine before it was fixed).

Many are pictures cut short, as a download that stopped or a copy that ran
out of room leaves them; others have a header that does not fit their
pixels, and a few are whole but very wide or very tall. The short JPEGs
and the GIFs come from the pictures in the folder above; the long JPEG,
the BMPs, the XBMs, the XPMs, the XWDs, the PGM and the PPMs are written
here. Run it with Pillow installed (for the long JPEG only):

    python3 tests/lcs-input-files/damaged-images/make-damaged.py [folder]

The folder defaults to this one.
"""

import io
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
INPUTS = os.path.dirname(HERE)


def first_bytes(name, count):
    with open(os.path.join(INPUTS, name), 'rb') as f:
        data = f.read()
    assert len(data) > count, name
    return data[:count]


def long_jpeg():
    """A 160 x 160 JPEG of fine detail, over 8 KiB, so that a cut at 8192
    bytes falls in its pixels after the engine has read two full blocks of
    4096 bytes (what it held in memory then is the second block)."""
    from PIL import Image
    image = Image.new('RGB', (160, 160))
    image.putdata([((x * 7 + y * 3) % 256, (x * y) % 256, (x ^ y) % 256)
                   for y in range(160) for x in range(160)])
    out = io.BytesIO()
    image.save(out, 'JPEG', quality=95, subsampling=0)
    data = out.getvalue()
    assert len(data) > 3 * 4096, len(data)
    return data


def bmp(width, height, colours, rows, colour_count=None, bits=8, rle=None):
    """A BMP (BITMAPINFOHEADER) of 8 bits a pixel, uncompressed. colours is
    the table written; colour_count is what the header says it holds (by
    default, how many are written). Each row is padded to four bytes. With
    rle (RLE8 data), the pixels are those bytes instead of rows, and bits
    is what the header says."""
    table = b''.join(bytes((blue, green, red, 0)) for red, green, blue in colours)
    pixels = b''
    for row in reversed(rows):  # bottom-up
        line = bytes(row)
        pixels += line + b'\0' * (-len(line) % 4)
    if rle is not None:
        pixels = rle
    offset = 14 + 40 + len(table)
    header = struct.pack('<2sIHHI', b'BM', offset + len(pixels), 0, 0, offset)
    info = struct.pack('<IiiHHIIiiII', 40, width, height, 1, bits, 0 if rle is None else 1, len(pixels),
                       2835, 2835, len(colours) if colour_count is None else colour_count, 0)
    return header + info + table + pixels


def deep_bmp(width, height, bits, pixels, masks=()):
    """A BMP of more than 8 bits a pixel, which has no colour table. pixels
    is what follows the header, whatever the header says of it. With masks
    (the bits of red, green and blue), its compression is bit fields."""
    fields = b''.join(struct.pack('<I', mask) for mask in masks)
    offset = 14 + 40 + len(fields)
    header = struct.pack('<2sIHHI', b'BM', offset + len(pixels), 0, 0, offset)
    info = struct.pack('<IiiHHIIiiII', 40, width, height, 1, bits, 3 if masks else 0, len(pixels), 2835, 2835, 0, 0)
    return header + info + fields + pixels


def xpm(values, *lines):
    """An XPM whose values line says values, and then has lines."""
    quoted = ',\n'.join('"%s"' % line for line in (values,) + lines)
    return ('/* XPM */\nstatic char *cut[] = {\n%s};\n' % quoted).encode('ascii')


def xwd(width, height, bits, line, pixels, colours=(), name=b'cut\0'):
    """An XWD (what the X tool xwd writes of a window) of bits a pixel, whose
    header says that a line takes line bytes. pixels is what follows the
    colours, whatever the header says of it. Pixels of one bit are a plane
    of bits (XYPixmap, 1), and the others whole pixels (ZPixmap, 2)."""
    masks = (0xFF0000, 0xFF00, 0xFF) if bits > 8 else (0, 0, 0)
    header = struct.pack('>25I', 100 + len(name), 7, 1 if bits == 1 else 2, bits, width, height, 0, 1, 32, 1, 32,
                         bits, line, 4 if bits > 8 else 3, *masks, 8, 256, len(colours), width & 0xFFFF,
                         height & 0xFFFF, 0, 0, 0)
    table = b''.join(struct.pack('>IHHHBB', index, red * 257, green * 257, blue * 257, 7, 0)
                     for index, (red, green, blue) in enumerate(colours))
    return header + name + table + pixels


# Eight colours, told apart
EIGHT = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0), (255, 0, 255), (0, 255, 255), (128, 0, 0),
         (0, 128, 0)]


def files():
    # 300 colours, the first four of them told apart; pixels 0 1 / 2 3
    many = [(200, 10, 20), (30, 180, 40), (50, 60, 170), (250, 250, 5)]
    many += [(index % 256, 0, 0) for index in range(4, 300)]
    # ../tiny.gif, a 1 x 1 GIF of 43 bytes: its pixels are one block of two
    # bytes, then the empty block that ends them (0) and the GIF's end (;)
    gif = first_bytes('tiny.gif', 42) + b';'
    assert gif[-4:] == b'\x4c\x01\x00;', gif
    return {
        'ends-in-a-table.jpg': first_bytes('tiny.jpg', 93),
        'ends-in-its-profile.jpg': first_bytes('colour/srgb.jpg', 101),
        'ends-in-its-pixels.jpg': first_bytes('colour/untagged.jpg', 655),
        'long-ends-in-its-pixels.jpg': long_jpeg()[:8192],
        'too-many-colours.bmp': bmp(2, 2, [(255, 0, 0), (0, 0, 255)], [[0, 1], [1, 0]],
                                    colour_count=0xFFFF00FF),
        '300-colours.bmp': bmp(2, 2, many, [[0, 1], [2, 3]]),
        # two colours, and pixels of 5 and 200, which name none of them
        'pixels-past-its-colours.bmp': bmp(2, 2, [(255, 0, 0), (0, 0, 255)], [[0, 1], [5, 200]]),
        # RLE8 at 12 bits a pixel, so with no colour table, though its header
        # says two colours: runs of 0 and 1, the end of a line, the end
        'rle-without-colours.bmp': bmp(2, 2, [], [], colour_count=2, bits=12,
                                       rle=b'\x02\x00\x00\x00\x02\x01\x00\x01'),
        # 524,292 pixels wide (a row of more than 65,535 bytes in each
        # colour's plane when the engine keeps it), two high: runs of 2 blue
        # and 3 red, each followed by the end of its line, then the end
        'very-wide.bmp': bmp(524292, 2, [(255, 0, 0), (0, 0, 255)], [], bits=8,
                             rle=b'\x02\x01\x00\x00\x03\x00\x00\x01'),
        # 1 pixel wide and 120 million high, of 8 colours: its bottom 8 rows
        # a pixel of each colour, each followed by the end of its line, then
        # the end (the rest of its pixels are not set). The engine keeps it
        # as a plane of bits for each colour and one for transparency, 9 of
        # 480,000,000 bytes, more than 4 GB between them
        'very-tall.bmp': bmp(1, 120000000, EIGHT, [], bits=8,
                             rle=b''.join(bytes((1, colour, 0, 0)) for colour in range(8)) + b'\x00\x01'),
        # its pixels' last block says 16 bytes follow, and 1 does
        'last-block-too-long.gif': gif[:-2] + b'\x10;',
        # it ends at the start of its first extension
        'ends-in-an-extension.gif': gif[:20],
        # it ends after its pixels' blocks, before the empty one
        'ends-after-its-pixels.gif': gif[:-2],
        # an XBM and an XPM that end before their pixels
        'ends-early.xbm': (b'#define cut_width 8\n#define cut_height 2\n'
                           b'static unsigned char cut_bits[] = {\n   0x81, \n'),
        'ends-early.xpm': b'/* XPM */\nstatic char *cut[] = {\n',
        # a PGM of text and a PPM of bytes whose highest value is 0
        'highest-value-0.pgm': b'P2\n2 2\n0\n0 0\n0 0\n',
        'highest-value-0.ppm': b'P6\n2 1\n0\n\xff\x80\x40\x00\x00\x01',
        # 89,478,486 pixels wide, each 3 values of 16 bits, so 4,294,967,328
        # bits a row, 32 more than 32 bits can count: the first 8 bytes of
        # its only row
        'very-wide.ppm': b'P6\n89478486 1\n65535\n' + bytes(8),
        # 134,217,729 pixels wide, each of 32 bits, so 4,294,967,328 bits a
        # row, 32 more than 32 bits can count: the first 16 bytes of its only
        # row, with and without bit fields (which have a reader of their own)
        'row-too-long.bmp': deep_bmp(134217729, 1, 32, bytes(16)),
        'bit-field-row-too-long.bmp': deep_bmp(134217729, 1, 32, bytes(16), masks=(0xFF0000, 0xFF00, 0xFF)),
        # 12 bits a pixel, which no BMP has: a row of 4 pixels is 8 bytes,
        # and they are read as 32 bits each, so the file holds two of them
        '12-bits-a-pixel.bmp': deep_bmp(4, 1, 12, bytes((20, 10, 200, 0, 40, 180, 30, 0))),
        # bit fields of 15 bits a pixel, which is no whole number of bytes
        '15-bit-fields.bmp': deep_bmp(4, 1, 15, bytes(8), masks=(0x7C00, 0x3E0, 0x1F)),
        # no pixels at all: no width but 2,147,483,647 rows, and 5 wide with
        # no rows
        'no-width.bmp': deep_bmp(0, 2147483647, 24, b''),
        'no-rows.bmp': deep_bmp(5, 0, 24, b''),
        # no width and 2,147,483,648 rows (a BMP says with a sign that its
        # first row is the top one), which is one more than a number of 32
        # bits with a sign can be
        'too-tall.bmp': deep_bmp(0, -2147483648, 24, b''),
        # a whole XBM, 168 wide and 2 high: its first line of pixels is 128
        # characters, the last one a comma, so the 127 of it that the reader
        # takes at once end in a number
        'line-of-128.xbm': (b'#define cut_width 168\n#define cut_height 2\nstatic unsigned char cut_bits[] = {\n'
                            + b'0x12, ' * 20 + b'   0x34,\n' + b'0x12, ' * 20 + b'0x56};\n'),
        # a whole XBM, with the three defines that only the first XPM format
        # has besides
        'xpm-1-defines.xbm': (b'#define cut_width 8\n#define cut_height 1\n#define cut_format 1\n'
                              b'#define cut_ncolors 2\n#define cut_chars_per_pixel 1\n'
                              b'static unsigned char cut_bits[] = {\n   0x55};\n'),
        # 65,536 pixels wide, each of 65,536 characters: a row of 4,294,967,296
        # of them, which 32 bits count as none. It has no colours (a colour's
        # line would start with as many characters), and two in its row
        '65536-characters-a-pixel.xpm': xpm('65536 1 0 65536', '..'),
        # 2,000,000,000 colours, of which the file has one
        '2000000000-colours.xpm': xpm('4 1 2000000000 1', '. c #FF0000', '....'),
        # no width, and 5 rows of it
        'no-width.xpm': xpm('0 5 1 1', '. c #FF0000', '', '', '', '', ''),
        # two whole XWDs of one bit a pixel: 65,537 rows of a byte, and one
        # row of 65,537 pixels
        '65537-rows.xwd': xwd(8, 65537, 1, 1, bytes(65537)),
        '65537-wide.xwd': xwd(65537, 1, 1, 8193, bytes(8193)),
        # two lines of 2,147,483,648 bytes: 4 GB between them, which 32 bits
        # count as none, and the file has none
        'lines-of-2-gigabytes.xwd': xwd(3, 2, 8, 0x80000000, b'', colours=EIGHT),
        # 4 pixels of a byte in a line of 2 bytes
        'short-line.xwd': xwd(4, 1, 8, 2, bytes((0, 1)), colours=EIGHT),
        # a whole XWD of 24 bits a pixel, 4 wide: 12 bytes, which are read as
        # pixels of 32 bits, so they are 3 of them
        '24-bits-a-pixel.xwd': xwd(4, 1, 24, 12, bytes(range(1, 13))),
        # one colour, and pixels of 0, 1, 100 and 255
        'pixels-past-its-colours.xwd': xwd(4, 1, 8, 4, bytes((0, 1, 100, 255)), colours=EIGHT[:1]),
        # a name with no zero after it
        'name-with-no-end.xwd': xwd(4, 1, 8, 4, bytes((0, 1, 2, 3)), colours=EIGHT, name=b'Terminal'),
        # 5 wide, with no rows
        'no-rows.xwd': xwd(5, 0, 8, 8, b'', colours=EIGHT),
        # no width, and as many rows as 32 bits can count
        'too-tall.xwd': xwd(0, 4294967295, 8, 0, b'', colours=EIGHT),
    }


def main(argv):
    folder = argv[1] if len(argv) > 1 else HERE
    for name, data in sorted(files().items()):
        with open(os.path.join(folder, name), 'wb') as f:
            f.write(data)
        print(name, len(data))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
