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

"""tests/lcs-input-files/damaged-images: the damaged pictures of
tests/lcs/core/graphics/damaged-images.livecodescript are what
make-damaged.py there writes, every one of them is in its README and read
by a test, and the damage is what the README says (the JPEGs are the first
bytes of the pictures it names, the GIFs are ../tiny.gif cut or changed,
and the headers of the BMPs, the XBMs, the XPMs, the XWDs, the PGM and the
PPMs say what it says).

The long JPEG is Pillow's, whose encoder may write other bytes in another
version: it is held to its length and to being the start of a JPEG that
goes on past it, not regenerated.

  python3 -m unittest discover -s tools/ci/tests
"""

import importlib.util
import os
import re
import struct
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
FOLDER = os.path.join(ROOT, 'tests', 'lcs-input-files', 'damaged-images')
TESTS = os.path.join(ROOT, 'tests', 'lcs', 'core', 'graphics', 'damaged-images.livecodescript')
LONG = 'long-ends-in-its-pixels.jpg'


def load_generator():
    # (with no bytecode written: a __pycache__ in the folder of test input)
    spec = importlib.util.spec_from_file_location('make_damaged', os.path.join(FOLDER, 'make-damaged.py'))
    module = importlib.util.module_from_spec(spec)
    before = sys.dont_write_bytecode
    sys.dont_write_bytecode = True
    try:
        spec.loader.exec_module(module)
    finally:
        sys.dont_write_bytecode = before
    return module


def read(path):
    with open(path, 'rb') as f:
        return f.read()


class DamagedImages(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.generator = load_generator()
        cls.names = sorted(n for n in os.listdir(FOLDER) if n not in ('README.md', 'make-damaged.py')
                           and not n.startswith('.') and os.path.isfile(os.path.join(FOLDER, n)))

    def made(self):
        """The files the generator writes, the long JPEG left out when
        Pillow is not here to make it."""
        try:
            return self.generator.files()
        except ImportError:
            original = self.generator.long_jpeg
            self.generator.long_jpeg = lambda: read(os.path.join(FOLDER, LONG)) + b'\xff\xd9'
            try:
                return self.generator.files()
            finally:
                self.generator.long_jpeg = original

    def test_the_folder_holds_what_the_generator_writes(self):
        made = self.made()
        self.assertEqual(sorted(made), self.names)
        for name, data in made.items():
            if name != LONG:
                self.assertEqual(read(os.path.join(FOLDER, name)), data, name)

    def test_the_long_jpeg_is_cut_in_its_pixels_after_two_blocks(self):
        data = read(os.path.join(FOLDER, LONG))
        self.assertEqual(len(data), 8192)
        self.assertTrue(data.startswith(b'\xff\xd8'))
        start_of_scan = data.index(b'\xff\xda')
        self.assertLess(start_of_scan, 4096)
        self.assertNotIn(b'\xff\xd9', data)

    def test_the_jpegs_are_the_first_bytes_of_the_pictures_named(self):
        inputs = os.path.dirname(FOLDER)
        for name, source, count in [('ends-in-a-table.jpg', 'tiny.jpg', 93),
                                    ('ends-in-its-profile.jpg', 'colour/srgb.jpg', 101),
                                    ('ends-in-its-pixels.jpg', 'colour/untagged.jpg', 655)]:
            whole = read(os.path.join(inputs, source))
            self.assertGreater(len(whole), count, source)
            self.assertEqual(read(os.path.join(FOLDER, name)), whole[:count], name)

    def test_the_bmps_say_what_the_readme_says(self):
        def header(name):
            data = read(os.path.join(FOLDER, name))
            return struct.unpack('<IiiHHIIiiII', data[14:54])
        self.assertEqual(header('too-many-colours.bmp')[4], 8)
        self.assertEqual(header('too-many-colours.bmp')[9], 4294902015)
        self.assertEqual(header('300-colours.bmp')[9], 300)
        self.assertEqual(header('pixels-past-its-colours.bmp')[9], 2)
        rle = header('rle-without-colours.bmp')
        self.assertEqual((rle[4], rle[5], rle[9]), (12, 1, 2))
        wide = header('very-wide.bmp')
        # over 524,256 pixels, a row of bits of 65,536 bytes or more
        self.assertEqual((wide[1], wide[2], wide[4], wide[5]), (524292, 2, 8, 1))
        self.assertGreaterEqual(((wide[1] + 7) // 8 + 3) & ~3, 65536)
        tall = header('very-tall.bmp')
        # its planes of bits (a row of 4 bytes each), one for each of its 8
        # colours and one for transparency, more than 4 GB between them,
        # though no bitmap of it is (4 bytes a pixel)
        self.assertEqual((tall[1], tall[2], tall[4], tall[5], tall[9]), (1, 120000000, 8, 1, 8))
        self.assertGreater(4 * tall[2] * 9, 2 ** 32)
        self.assertLess(4 * tall[1] * tall[2], 2 ** 32)

    def test_the_deep_bmps_say_what_the_readme_says(self):
        def parts(name):
            # width, height, bits a pixel and compression, and what follows
            # the header (its bit fields, then the pixels)
            data = read(os.path.join(FOLDER, name))
            size, width, height, _, bits, compression = struct.unpack('<IiiHHI', data[14:34])
            self.assertEqual((data[:2], size), (b'BM', 40), name)
            return width, height, bits, compression, data[54:]
        # a row of 32 bits more than 32 bits can count, though a bitmap of it
        # (4 bytes a pixel) is under 4 GB
        width, height, bits, compression, rest = parts('row-too-long.bmp')
        self.assertEqual((width * bits, height, compression, len(rest)), (2 ** 32 + 32, 1, 0, 16))
        self.assertLess(4 * width * height, 2 ** 32)
        self.assertEqual(parts('bit-field-row-too-long.bmp')[:4], (width, height, bits, 3))
        # a row whole at 12 bits a pixel, and half of one at 32
        width, height, bits, compression, rest = parts('12-bits-a-pixel.bmp')
        self.assertEqual((width, height, bits, compression), (4, 1, 12, 0))
        self.assertEqual(len(rest), (width * bits + 31) // 32 * 4)
        self.assertEqual(len(rest) * 2, width * 4)
        width, height, bits, compression, rest = parts('15-bit-fields.bmp')
        self.assertEqual((width, height, bits, compression), (4, 1, 15, 3))
        self.assertEqual(len(rest), 12 + (width * bits + 31) // 32 * 4)
        self.assertEqual(parts('no-width.bmp'), (0, 2 ** 31 - 1, 24, 0, b''))
        self.assertEqual(parts('no-rows.bmp'), (5, 0, 24, 0, b''))
        self.assertEqual(parts('too-tall.bmp'), (0, -2 ** 31, 24, 0, b''))

    def test_the_xbms_and_xpms_say_what_the_readme_says(self):
        def lines(name):
            return read(os.path.join(FOLDER, name)).decode('ascii').splitlines()
        whole = lines('line-of-128.xbm')
        # the 127 characters that the reader takes at once end in a number,
        # and the picture is whole: 21 bytes a row, and two rows
        self.assertEqual(len(whole[3]), 128)
        self.assertRegex(whole[3][:127], r' 0x[0-9a-f]{2}$')
        self.assertEqual(whole[:2], ['#define cut_width 168', '#define cut_height 2'])
        self.assertEqual(len(re.findall('0x[0-9a-f]{2}', ''.join(whole[3:]))), 168 // 8 * 2)
        defines = [line.split()[1] for line in lines('xpm-1-defines.xbm') if line.startswith('#define')]
        self.assertEqual(defines, ['cut_width', 'cut_height', 'cut_format', 'cut_ncolors', 'cut_chars_per_pixel'])

        def values(name):
            text = lines(name)
            self.assertEqual(text[0], '/* XPM */', name)
            strings = re.findall('"([^"]*)"', '\n'.join(text))
            return [int(number) for number in strings[0].split()], strings[1:]
        (width, height, colours, characters), rest = values('65536-characters-a-pixel.xpm')
        self.assertEqual((width * characters, height, colours, rest), (2 ** 32, 1, 0, ['..']))
        self.assertEqual(values('2000000000-colours.xpm'), ([4, 1, 2000000000, 1], ['. c #FF0000', '....']))
        self.assertEqual(values('no-width.xpm'), ([0, 5, 1, 1], ['. c #FF0000'] + [''] * 5))

    def test_the_xwds_say_what_the_readme_says(self):
        def parts(name):
            # width, height, bits a pixel, bytes a line and colours, the
            # name, and the bytes of the pixels
            data = read(os.path.join(FOLDER, name))
            fields = struct.unpack('>25I', data[:100])
            self.assertEqual(fields[1], 7, name)
            colours = fields[19]
            return (fields[4], fields[5], fields[11], fields[12], colours, data[100:fields[0]],
                    data[fields[0] + 12 * colours:])
        # whole ones, a size of which is over 16 bits
        self.assertEqual(parts('65537-rows.xwd'), (8, 65537, 1, 1, 0, b'cut\0', bytes(65537)))
        self.assertEqual(parts('65537-wide.xwd'), (65537, 1, 1, 8193, 0, b'cut\0', bytes(8193)))
        width, height, bits, line, colours, name, pixels = parts('lines-of-2-gigabytes.xwd')
        self.assertEqual((line * height, pixels), (2 ** 32, b''))
        self.assertGreater(width, 0)
        width, height, bits, line, colours, name, pixels = parts('short-line.xwd')
        self.assertEqual((width, height, bits, line, len(pixels)), (4, 1, 8, 2, 2))
        width, height, bits, line, colours, name, pixels = parts('24-bits-a-pixel.xwd')
        self.assertEqual((width, height, bits, line, len(pixels)), (4, 1, 24, 12, 12))
        width, height, bits, line, colours, name, pixels = parts('pixels-past-its-colours.xwd')
        self.assertEqual((bits, colours, list(pixels)), (8, 1, [0, 1, 100, 255]))
        self.assertEqual(parts('name-with-no-end.xwd')[5], b'Terminal')
        self.assertEqual(parts('no-rows.xwd')[:2] + parts('no-rows.xwd')[6:], (5, 0, b''))
        self.assertEqual(parts('too-tall.xwd')[:2] + parts('too-tall.xwd')[6:], (0, 2 ** 32 - 1, b''))

    def test_the_pgm_and_ppms_say_what_the_readme_says(self):
        def parts(name):
            # the header (its kind, width, height and highest value) and
            # what follows its last line end
            kind, size, highest, rest = read(os.path.join(FOLDER, name)).split(b'\n', 3)
            width, height = size.split()
            return kind, int(width), int(height), int(highest), rest
        self.assertEqual(parts('highest-value-0.pgm'), (b'P2', 2, 2, 0, b'0 0\n0 0\n'))
        kind, width, height, highest, values = parts('highest-value-0.ppm')
        self.assertEqual((kind, width, height, highest, len(values)), (b'P6', 2, 1, 0, 2 * 3))
        self.assertGreater(max(values), 0)
        kind, width, height, highest, values = parts('very-wide.ppm')
        self.assertEqual((kind, height, highest, len(values)), (b'P6', 1, 65535, 8))
        # its row, 3 values of 16 bits a pixel, is 32 bits more than 32 bits
        # can count, though a bitmap of it (4 bytes a pixel) is under 4 GB
        self.assertEqual(width * 3 * 16, 2 ** 32 + 32)
        self.assertLess(4 * width * height, 2 ** 32)

    def test_the_gifs_are_tiny_gif_cut_or_changed(self):
        tiny = read(os.path.join(os.path.dirname(FOLDER), 'tiny.gif'))
        # its pixels: one block of 2 bytes, the empty block, the end (;)
        self.assertTrue(tiny.endswith(b'\x02\x4c\x01\x00;'))
        self.assertEqual(read(os.path.join(FOLDER, 'last-block-too-long.gif')), tiny[:-2] + b'\x10;')
        cut = read(os.path.join(FOLDER, 'ends-in-an-extension.gif'))
        self.assertEqual(cut, tiny[:20])
        self.assertEqual(cut[-1:], b'!')  # the extension introducer
        self.assertEqual(read(os.path.join(FOLDER, 'ends-after-its-pixels.gif')), tiny[:-2])

    def test_every_file_is_in_the_readme_and_read_by_a_test(self):
        with open(os.path.join(FOLDER, 'README.md')) as f:
            readme = f.read()
        with open(TESTS) as f:
            tests = f.read()
        read_by_tests = set(re.findall(r'_(?:Outcome|WithNoPixels)\("([^"]+)"', tests))
        for name in self.names:
            self.assertIn('`%s`' % name, readme, name)
            self.assertIn(name, read_by_tests, name)
        self.assertEqual(read_by_tests, set(self.names))


if __name__ == '__main__':
    unittest.main()
