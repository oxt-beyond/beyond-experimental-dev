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

"""The fonts of tests/lcs-input-files/fonts, which
tests/lcs/core/interface/font-names.livecodescript draws text in: they are what
make-fonts.py writes, and have the names that the test is about.

  python3 -m unittest tools/ci/tests/test_font_names.py
"""

import importlib.util
import os
import struct
import tempfile
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
FOLDER = os.path.join(REPO, 'tests', 'lcs-input-files', 'fonts')

spec = importlib.util.spec_from_file_location('make_fonts', os.path.join(FOLDER, 'make-fonts.py'))
make_fonts = importlib.util.module_from_spec(spec)
spec.loader.exec_module(make_fonts)


def read(name, folder=FOLDER):
    with open(os.path.join(folder, name), 'rb') as f:
        return f.read()


def names(data):
    """{(platform, encoding, language, number of the name): the name}"""
    count = struct.unpack('>H', data[4:6])[0]
    for i in range(count):
        tag, _, at, _ = struct.unpack('>4s 3I', data[12 + 16 * i:28 + 16 * i])
        if tag == b'name':
            break
    count, texts = struct.unpack('>2H', data[at + 2:at + 6])
    found = {}
    for i in range(count):
        platform, encoding, language, number, length, start = struct.unpack('>6H', data[at + 6 + 12 * i:at + 18 + 12 * i])
        text = data[at + texts + start:at + texts + start + length]
        found[platform, encoding, language, number] = text.decode('utf-16-be')
    return found


class Fonts(unittest.TestCase):

    def test_they_are_what_the_script_writes(self):
        fonts = sorted(x for x in os.listdir(FOLDER) if x.endswith('.ttf'))
        with tempfile.TemporaryDirectory() as tmp:
            make_fonts.main(tmp)
            self.assertEqual(sorted(os.listdir(tmp)), fonts)
            for name in fonts:
                self.assertEqual(read(name, tmp), read(name), name)

    def test_none_has_a_name_as_a_mac_had_it(self):
        for name, family, style, language, _, _ in make_fonts.FONTS:
            found = names(read(name))
            self.assertEqual(set(x[:3] for x in found), {(3, 1, language)}, name)
            self.assertEqual(found[3, 1, language, 1], family)
            self.assertEqual(found[3, 1, language, 4], '%s %s' % (family, style))

    def test_the_bold_font_of_the_family_is_its_first(self):
        # Android lists the fonts of an app in the order of the alphabet
        family = [x for x in make_fonts.FONTS if x[1] == 'OXT Test Family']
        self.assertEqual([x[2] for x in sorted(family)], ['Bold', 'Regular'])


if __name__ == '__main__':
    unittest.main()
