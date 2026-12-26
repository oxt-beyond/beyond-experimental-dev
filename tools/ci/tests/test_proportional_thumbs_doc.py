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

"""The Dictionary's proportionalThumbs entry says what the engine does.

It said the property was false by default on Mac OS, so setting it to true
there looked like it should change something (micmac, openxtalk.org
p=27471: "setting proportionalThumbs to true has no effect" on macOS). The
engine starts it true on every platform (engine/src/globals.cpp), and the
macOS look's scroll bars are drawn by the system with the thumb sized to
the content (engine/src/mac-theme-draw.mm says how long it is and never
reads the property), so with that native look it changes nothing either way; an
emulated lookAndFeel such as Motif draws with scrolbar.cpp, which reads it. Only the
Windows and Linux looks and the engine's own drawing read it. This test
holds the entry to those three facts in the source, so a change to the
engine that makes one of them false fails here until the entry follows.

  python3 -m unittest discover -s tools/ci/tests -p test_proportional_thumbs_doc.py
"""

import os
import re
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
DOC = os.path.join(REPO, 'docs', 'dictionary', 'property', 'proportionalThumbs.lcdoc')
SRC = os.path.join(REPO, 'engine', 'src')


def read(path):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read()


class ProportionalThumbsDoc(unittest.TestCase):
    def setUp(self):
        self.doc = read(DOC)
        self.text = ' '.join(self.doc.replace('\n> ', '\n').split())

    def test_engine_default_is_true(self):
        header = read(os.path.join(SRC, 'interface-settings.h'))
        settings = re.findall(r'bool proportional_thumbs\s*=\s*(\w+)\s*;', header)
        self.assertEqual(settings, ['true'])

    def test_doc_says_true_everywhere(self):
        self.assertIn('is set to true on every platform', self.text)
        self.assertNotIn('set to false on <Mac OS', self.text)

    def test_mac_look_ignores_the_property(self):
        for name in ('osxtheme.mm', 'mac-theme-draw.mm', 'mac-theme.mm'):
            self.assertNotIn('proportional_thumbs', read(os.path.join(SRC, name)), name)
        self.assertIn('setKnobProportion: t_share', read(os.path.join(SRC, 'mac-theme-draw.mm')))
        self.assertIn('has no effect there', self.text)
        # only the native look: an emulated lookAndFeel takes the theme away
        # (exec-interface2.cpp) and scrolbar.cpp reads the property
        self.assertIn('With the native <lookAndFeel> of <Mac OS|macOS>', self.text)
        self.assertIn('on macOS when the <lookAndFeel> is an emulated one', self.text)

    def test_other_looks_read_it(self):
        for name in ('w32theme.cpp', 'lnxgtktheme.cpp', 'scrolbar.cpp'):
            self.assertIn('proportional_thumbs', read(os.path.join(SRC, name)), name)

    def test_false_is_described(self):
        self.assertIn('is set to false, the <scrollbar thumb> is a fixed size', self.text)


if __name__ == '__main__':
    unittest.main()
