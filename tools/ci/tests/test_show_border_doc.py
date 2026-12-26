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

"""The Dictionary says what becomes of a field's fill without its border.

A field with no colour of its own is white while its border shows and has
its owner's colour once its showBorder is false, as in LiveCode Community.
Neither the showBorder nor the backgroundColor entry said so, and it looks
like a lost colour (neville, openxtalk.org p=27935). This test holds the two
entries to the engine's source, so a change to the rule fails here until
they follow, and holds the showBorder entry's way to keep a fill to the
words the Inspector has. What the engine draws is checked by
tests/lcs/core/field/fill-without-border.livecodescript.

  python3 -m unittest discover -s tools/ci/tests -p test_show_border_doc.py
"""

import os
import re
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
PROPERTIES = os.path.join(REPO, 'docs', 'dictionary', 'property')
SRC = os.path.join(REPO, 'engine', 'src')
INSPECTOR = os.path.join(REPO, 'ide', 'Toolset', 'resources', 'supporting_files',
                         'property_definitions', 'propertyInfo.tsv')


def read(path):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read()


def words(name):
    """An entry's words in one line, its links as they are read."""
    text = ' '.join(read(os.path.join(PROPERTIES, name + '.lcdoc')).replace('\n> ', '\n').split())
    text = re.sub(r'<[^<>|]*\|([^<>]*)>', r'\1', text)
    return re.sub(r'<([^<>()]*)(?:\([^<>]*\))?>', r'\1', text)


class ShowBorderDoc(unittest.TestCase):
    def test_the_engine_s_rule(self):
        # with its border (and enabled) a field asks the theme before its
        # owners; without, its owners are asked first
        self.assertIn('setforeground(dc, DI_BACK, False, flags & F_SHOW_BORDER && ',
                      read(os.path.join(SRC, 'fieldf.cpp')))
        drawing = read(os.path.join(SRC, 'object.cpp')).split('\nBoolean MCObject::getforecolor(', 1)[1]
        rule = re.search(r'if \(MClook != LF_MOTIF && hilite && flags & F_OPAQUE\s*'
                         r'&& !\(flags & F_DISABLED\)\)', drawing)
        self.assertIsNotNone(rule)
        self.assertLess(rule.start(), drawing.index('return parent->getforecolor('))

    def test_the_show_border_entry(self):
        entry = words('showBorder')
        self.assertIn('While it has a border, a field whose backgroundColor is empty is white '
                      '(dark in a dark system appearance), whatever the color of its owner.', entry)
        self.assertIn('When its showBorder is set to false on a card that has a color, '
                      "it takes the card's color", entry)
        self.assertIn('To keep a field filled without a border, set its backgroundColor, which is '
                      'the Background fill in the Colors section of the property inspector.', entry)
        # the rule above is not Motif's, and a phone's engine has no theme:
        # its look is the one compiled in
        self.assertIn('On Android and iOS, whose lookAndFeel is "Motif", a field takes its '
                      "owner's color with a border too.", entry)
        self.assertRegex(read(os.path.join(SRC, 'mblmain.cpp')),
                         r'MCTheme \*MCThemeCreateNative\(void\)\s*\{\s*return nil;\s*\}')
        self.assertIn('\n    MClook = LF_MOTIF;\n', read(os.path.join(SRC, 'globals.cpp')))

    def test_the_inspector_s_words(self):
        rows = [line.split('\t') for line in read(INSPECTOR).splitlines()]
        (row,) = [row for row in rows if row[0] == 'backgroundColor']
        self.assertEqual((row[2], row[6]), ('Colors', 'Background fill'))

    def test_the_background_color_entry(self):
        entry = words('backgroundColor')
        self.assertIn("This applies while the field's showBorder is true and the field is enabled. "
                      "Without its border, it inherits its owner's color as other objects do. With its "
                      'border but disabled, it takes the color of the group or card it is on, but not the '
                      'one of its stack.', entry)
        self.assertIn('To keep a field white without a border, set its backgroundColor to white.', entry)


if __name__ == '__main__':
    unittest.main()
