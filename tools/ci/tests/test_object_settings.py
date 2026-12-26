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
# WARRANTY; without even the implied warranty of MERCHANTABILITY or
# FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
# for more details.
#
# You should have received a copy of the GNU General Public License
# along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.
"""Every property that a script can set of an object is in
tests/lcs-input-files/object-settings.txt, with the values that
tests/lcs/core/interface/shown-at-once.livecodescript gives it, or with the reason why it
gives it none."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SETTINGS = ROOT / 'tests/lcs-input-files/object-settings.txt'
SCRIPT = ROOT / 'tests/lcs/core/interface/shown-at-once.livecodescript'

# The kind of object in the settings, and the engine's files that have the tables of
# its properties
TABLES = {
    'object': ('objectprops.cpp', 'exec-interface-control.cpp'),
    'button': ('exec-interface-button.cpp',),
    'graphic': ('exec-interface-graphic.cpp',),
    'image': ('exec-interface-image.cpp',),
    'scrollbar': ('exec-interface-scrollbar.cpp',),
    'field': ('exec-interface-field.cpp',),
    'group': ('exec-interface-group.cpp',),
}


def words_of_properties(source):
    """The names a script can use for each property, by the engine's name for it"""
    words = {}
    for word, name in re.findall(r'\{"([a-z0-9]+)",\s*TT_PROPERTY,\s*(P_\w+)\}', source):
        words.setdefault(name, set()).add(word)
    return words


def settable(source):
    """The engine's names of the properties that a table lets a script set"""
    return set(re.findall(r'\bDEFINE_(?:RW|WO)_OBJ_\w*\(\s*(P_\w+)', source))


def settings(start=''):
    """(kind, property in small letters, values or the reason, whether it is not set), of
    the lines that start with start"""
    for line in SETTINGS.read_text(encoding='utf-8').splitlines():
        if not line or line.startswith('#') or not line.startswith(start):
            continue
        if not start and line.startswith('~ '):
            continue
        left_out = line.startswith('- ')
        kind, name, *values = line.removeprefix(start).removeprefix('- ').split('\t')
        yield kind, re.sub(r'\[.*', '', name).lower(), values, left_out


class ObjectSettingsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = ROOT / 'engine/src'
        cls.words = words_of_properties((source / 'lextable.cpp').read_text(encoding='utf-8', errors='replace'))
        cls.properties = {
            kind: set().union(*(settable((source / name).read_text(encoding='utf-8', errors='replace'))
                                for name in names))
            for kind, names in TABLES.items()}
        cls.settings = list(settings())

    def test_the_tables_are_found(self):
        for kind, number in (('object', 90), ('button', 35), ('graphic', 30), ('image', 20),
                             ('scrollbar', 9), ('field', 60), ('group', 20)):
            self.assertGreaterEqual(len(self.properties[kind]), number, kind)

    def test_every_property_is_in_the_settings(self):
        for kind, names in self.properties.items():
            here = {word for of, word, _, _ in self.settings if of in (kind, 'object')}
            for name in sorted(names):
                words = self.words.get(name)
                if not words:
                    continue    # no script has a word for it
                self.assertTrue(
                    words & here,
                    f'{kind}: a script can set {" or ".join(sorted(words))}, and {SETTINGS.name} does '
                    'not have it. Add a line with two or more values that look different, or one '
                    'that starts with "- " and says why not.')

    def test_every_setting_is_a_property(self):
        for kind, word, _, _ in self.settings:
            self.assertIn(kind, TABLES)
            names = self.properties[kind] | self.properties['object']
            self.assertTrue(any(word in self.words.get(name, ()) for name in names), f'{kind}: {word}')

    def test_a_line_has_values_or_a_reason(self):
        for kind, word, values, left_out in self.settings:
            self.assertTrue(values and all(values), f'{kind}: {word} (two tabs, or one at the end)')
            if left_out:
                self.assertEqual(len(values), 1, f'{kind}: {word}')

    def test_nothing_is_there_twice(self):
        seen = set()
        for line in SETTINGS.read_text(encoding='utf-8').splitlines():
            if line and not line.startswith('#'):
                name = tuple(line.removeprefix('- ').split('\t')[:2])
                self.assertNotIn(name, seen)
                seen.add(name)

    def test_what_looks_different_later_is_set(self):
        script = SCRIPT.read_text(encoding='utf-8')
        given = {(kind, word) for kind, word, _, left_out in self.settings if not left_out}
        for kind, word, reason, _ in settings('~ '):
            *look, kind = kind.split(' ')
            self.assertTrue((kind, word) in given or ('object', word) in given, f'{kind}: {word}')
            self.assertEqual(len(reason), 1, f'{kind}: {word}')
            if look:
                self.assertIn(f'   _SetEverythingOf "{kind}", "{look[0]}"\n', script)

    def test_every_kind_is_set_by_the_script(self):
        script = SCRIPT.read_text(encoding='utf-8')
        for kind in TABLES:
            if kind != 'object':
                self.assertRegex(script, rf'\n   _SetEverythingOf "{kind}", "\w+"\n')


if __name__ == '__main__':
    unittest.main()
