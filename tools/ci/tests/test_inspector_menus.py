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

"""A menu that the Inspector shows for a property has something to choose.

The Style menu of a stack (Inspector, Basic) did not open: in the stack's
property definitions its choices stood in the column Default, one left of
Options, so the menu was empty, and "Reset to default" gave the stack the
whole list for a style. It offers toplevel, modeless and palette now, and
toplevel is its default. A choice changes a stack that is open at once, as
setting its style by a script does, and the same menu brings it back.

Modal is left out on purpose. A stack that is open would turn modal at the
click, and no other window of the IDE, the Inspector among them, takes a
click until it is closed: the menu could not take the choice back. The
menu shows the word for a stack that a script has made modal.

ide/tests/propertyinspector/stackstyle.livecodescript uses the menu in the
IDE; these tests hold the files.

  python3 -m unittest discover -s tools/ci/tests
"""

import glob
import os
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
DEFS = os.path.join(REPO, 'ide', 'Toolset', 'resources', 'supporting_files', 'property_definitions')
MENU = 'com.livecode.pi.enum'


def lines(name):
    with open(os.path.join(DEFS, name), encoding='utf-8-sig') as f:
        return f.read().split('\n')


COLUMNS = lines('propertyInfo.tsv')[0].split('\t')


def cells(line):
    """A row's cells by the name of their column, the empty ones left out."""
    return {c: v.strip() for c, v in zip(COLUMNS[1:], line.split('\t')[1:]) if v.strip()}


def rows(name):
    """Every row of a file of definitions, by its property's name."""
    return {line.split('\t')[0].split(':')[0].strip(): cells(line)
            for line in lines(name)[1:] if line.split('\t')[0].strip()}


def menus_shown():
    """(kind of object, property, its choices) of each menu that is shown:
    a kind's row, with what it leaves empty from propertyInfo.tsv, as
    revidelibrary.8.livecodescript reads them."""
    info = rows('propertyInfo.tsv')
    found = []
    for path in sorted(glob.glob(os.path.join(DEFS, 'com.livecode.interface.*.tsv'))):
        kind = os.path.basename(path)[len('com.livecode.interface.'):-len('.tsv')]
        for name, own in rows(os.path.basename(path)).items():
            row = dict(info.get(name, {}), **own)
            if row.get('Editor') == MENU and row.get('User Visible') != 'false':
                found.append((kind, name, row.get('Options', '')))
    return found


class EveryMenuHasChoices(unittest.TestCase):
    def test_the_columns(self):
        self.assertEqual(COLUMNS[7:9], ['Default', 'Options'])

    def test_no_menu_is_empty(self):
        menus = menus_shown()
        # (that they are found at all: the style of each kind of button and
        # of graphic is among them)
        self.assertGreater(len(menus), 50)
        self.assertIn('classic.Button', [kind for kind, name, _ in menus if name == 'style'])
        self.assertEqual([(kind, name) for kind, name, choices in menus if not choices], [])


class TheStyleOfAStack(unittest.TestCase):
    FILE = 'com.livecode.interface.classic.Stack.tsv'

    def test_its_choices_and_its_default(self):
        self.assertEqual(rows(self.FILE)['style'],
                         {'Default': 'toplevel', 'Options': 'toplevel,modeless,palette'})

    def test_the_row_has_every_column(self):
        line = next(l for l in lines(self.FILE) if l.startswith('style\t'))
        self.assertEqual(len(line.split('\t')), len(COLUMNS))


if __name__ == '__main__':
    unittest.main()
