#!/usr/bin/env python3
#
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
"""What scripts read and set of an object stands in engine/src/exec-interface-*.cpp, one file
for each kind of object: the table of its properties, and the functions that the table names.

An object's own source file does not say which properties it has, and none that changes there
is changed for scripts by accident (docs/development/engine-modernization-plan.md, phase 6).
What each kind of object gives and takes is in tests/lcs/core/interface/property-tables.livecodescript.

  python3 -m unittest discover -s tools/ci/tests
"""

import glob
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(HERE))), 'engine', 'src')

# The kinds of objects, and what a field's text is made of
CLASSES = ('MCObject MCStack MCCard MCGroup MCControl MCButton MCField MCParagraph MCBlock MCGraphic MCImage '
           'MCEPS MCPlayer MCScrollbar MCMagnify MCColors MCWidget MCAudioClip MCVideoClip MCDispatch').split()

# Where else such a table or function may stand
OTHERS = {
    'objectprops.cpp': 'what every object has, and how a property is looked up',
    'objectpropsets.cpp': 'custom properties',
    'mode_development.cpp': 'what a stack has in the IDE only',
    'mode_installer.cpp': 'and in the installer',
    'mode_server.cpp': 'in the server',
    'mode_standalone.cpp': 'and in an application',
}

CLASS = r'\b(?:%s)' % '|'.join(CLASSES)
TABLE = re.compile(r'\bMCPropertyInfo\s+(' + CLASS + r'::k\w+)\s*\[\s*\]\s*=')
FUNCTION = re.compile(r'^(?:void|bool)\s+(' + CLASS + r'::(?:(?:Do)?[GS]et[A-Z]\w*|[gs]et(?:custom)?prop))'
                      r'\s*\(\s*MCExecContext\s*&[^;{}()]*\)\s*\{', re.M)


def code(text):
    """The text without its comments."""
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def properties(text):
    """The tables of properties, and the functions that read or set one."""
    text = code(text)
    return TABLE.findall(text) + FUNCTION.findall(text)


def tables_in_conditions(text):
    """The tables that only some platforms or kinds of engine have, each with the condition."""
    conditions, found = [], []
    for line in code(text).split('\n'):
        directive = re.match(r'\s*#\s*(if|elif|else|endif)', line)
        if directive and directive.group(1) == 'if':
            conditions.append(line.strip())
        elif directive and directive.group(1) == 'endif':
            conditions.pop()
        elif conditions:
            found += [(name, conditions[-1]) for name in TABLE.findall(line)]
    return found


class TheSources(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.found = {}
        for path in sorted(glob.glob(os.path.join(SOURCES, '*.cpp')) + glob.glob(os.path.join(SOURCES, '*.mm'))):
            with open(path, encoding='utf-8', errors='replace') as f:
                names = properties(f.read())
            if names:
                cls.found[os.path.basename(path)] = names

    def test_properties_are_read_and_set_in_the_interface_sources(self):
        others = {name: names for name, names in self.found.items()
                  if not name.startswith('exec-interface-') and name not in OTHERS}
        self.assertEqual(others, {}, 'What a script reads or sets of an object belongs in the '
                                     'engine/src/exec-interface-*.cpp of its kind')

    def test_each_table_is_in_the_file_of_its_kind(self):
        """...and the check above sees nothing where it is blind, too."""
        files = {'MCScrollbar': 'scrollbar', 'MCAudioClip': 'aclip', 'MCVideoClip': 'vclip'}
        tables = [name.split('::')[0] for names in self.found.values() for name in names if '::kProperties' in name]
        self.assertGreater(len(tables), 14)
        self.assertEqual(len(tables), len(set(tables)))
        for kind in tables:
            name = 'objectprops.cpp' if kind == 'MCObject' else \
                'exec-interface-%s.cpp' % files.get(kind, kind[2:].lower())
            with self.subTest(kind=kind):
                self.assertIn(kind + '::kProperties', self.found.get(name, []))

    def test_every_platform_has_each_table(self):
        """One in an #ifdef links on this computer, and not on another."""
        for name in sorted(self.found):
            with open(os.path.join(SOURCES, name), encoding='utf-8', errors='replace') as f:
                with self.subTest(name=name):
                    self.assertEqual(tables_in_conditions(f.read()), [])

    def test_a_table_in_a_condition(self):
        table = 'MCPropertyInfo MCAudioClip::kProperties[] =\n{\n};\n'
        self.assertEqual(tables_in_conditions('#ifdef A\n#endif\n' + table), [])
        self.assertEqual(tables_in_conditions('#ifdef A\n#if B\n#endif\n' + table + '#elif defined(C)\n#endif\n'),
                         [('MCAudioClip::kProperties', '#ifdef A')])

    def test_functions_are_seen(self):
        for name, function in (('exec-interface-field.cpp', 'MCField::SetAutoTab'),
                               ('exec-interface-object.cpp', 'MCObject::GetId'),
                               ('exec-interface-widget.cpp', 'MCWidget::getprop'),
                               ('exec-interface-dispatch.cpp', 'MCDispatch::GetDefaultTextFont')):
            self.assertIn(function, self.found.get(name, []), name)

    def test_a_new_kind_of_object(self):
        text = '''
MCPropertyInfo MCField::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_TAB, Bool, MCField, AutoTab)
};

// void MCField::GetGone(MCExecContext& ctxt, bool& r_value) {
void MCField::GetAutoTab(MCExecContext& ctxt, bool& r_value)
{
	r_value = getflag(F_AUTO_TAB);
}

bool MCWidget::setprop(MCExecContext& ctxt, uint32_t p_part_id, Properties p_which, MCExecValue p_value)
{
}

void MCField::settext(uint4 parid, MCStringRef p_text, Boolean formatted)
{
	GetAutoTab(ctxt, t_value);
}

void MCGraphicSettings::SetSlices(MCExecContext& ctxt, int4 p_slices)
{
}
'''
        self.assertEqual(properties(text), ['MCField::kProperties', 'MCField::GetAutoTab', 'MCWidget::setprop'])


if __name__ == '__main__':
    unittest.main()
