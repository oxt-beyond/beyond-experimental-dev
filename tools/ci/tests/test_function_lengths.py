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
"""No function of the engine has more than 400 lines, but for the few below,
which only get shorter.

  python3 -m unittest discover -s tools/ci/tests
  python3 tools/ci/tests/test_function_lengths.py 200    (lists those over 200)
"""

import os
import re
import sys
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
SOURCES = os.path.join(ROOT, 'engine', 'src')
LIMIT = 400

# The ones that are still longer, and how long each may be. When one of them
# is taken apart, its line goes; none is added.
LONGER = {
    'fieldhtml.cpp: OXTField::importhtmltext': 460,
}

NOT_A_FUNCTION = re.compile(r'(typedef|struct|class|enum|union|namespace|extern "C"$|@)|.*=$')


def functions(text):
    """The name and the number of lines of each function of a source, from its
    first line to the brace that closes it. The braces of a function are at
    the start of their lines, or the first one ends the line with its name."""
    lines = text.split('\n')
    start = None        # the first line of what may be a function
    opened = False
    for number, line in enumerate(lines):
        if opened:
            if line.startswith('}'):
                head = ' '.join(x.strip() for x in lines[start:opening + 1])
                head = re.sub(r'/\*.*?\*/', '', head).strip().rstrip('{').strip()
                name = re.match(r'[^(]*?([\w:~]+)\s*\(', head)
                if name and not NOT_A_FUNCTION.match(head):
                    yield name.group(1), number - start + 1
                opened, start = False, None
            continue
        if not line.strip() or line[0] in '#}' or line.startswith(('//', '/*', ' *', '*/')) or line.rstrip().endswith(';'):
            start = None
            continue
        if start is None:
            start = number
        if line.rstrip().endswith('{') and not line[0].isspace():
            opened, opening = True, number
            if re.match(r'namespace\b|extern "C"', line) or (
                    line.startswith('{') and re.match(r'namespace\b|extern "C"\s*$', lines[start])):
                opened, start = False, None


def longer_than(limit, folder=SOURCES):
    found = {}
    for name in sorted(os.listdir(folder)):
        if not name.endswith(('.cpp', '.c', '.mm', '.m', '.h')):
            continue
        with open(os.path.join(folder, name), encoding='utf-8', errors='replace') as source:
            for function, count in functions(source.read()):
                if count > limit:
                    key = name + ': ' + function
                    found[key] = max(count, found.get(key, 0))
    return found


class Functions(unittest.TestCase):

    def test_none_is_too_long(self):
        for name, count in longer_than(LIMIT).items():
            self.assertLessEqual(
                count, LONGER.get(name, LIMIT),
                '%s has %d lines. Give its parts functions of their own: %d is the most.'
                % (name, count, LONGER.get(name, LIMIT)))

    def test_the_list_is_up_to_date(self):
        found = longer_than(LIMIT)
        for name in LONGER:
            self.assertIn(name, found, name + ' is not that long any more: take it out of LONGER')


class Reading(unittest.TestCase):
    """What counts as a function, and how long it is."""

    def read(self, *lines):
        return list(functions('\n'.join(lines)))

    def test_a_function(self):
        self.assertEqual(self.read('static void one(int a)', '{', '\tif (a) {', '\t}', '}'), [('one', 5)])

    def test_two_lines_of_parameters(self):
        self.assertEqual(self.read('bool OXTThing::two(int a,', '                   int b)', '{', '}'), [('OXTThing::two', 4)])

    def test_a_brace_at_the_end_of_the_line(self):
        self.assertEqual(self.read('int three() {', '\treturn 3;', '}'), [('three', 3)])

    def test_what_comes_before_it_is_not_counted(self):
        self.assertEqual(self.read('// A comment', 'int x;', '#ifdef A', 'int four()', '{', '}'), [('four', 3)])

    def test_in_a_namespace(self):
        self.assertEqual(self.read('namespace {', '', 'int five()', '{', '}', '', '}'), [('five', 3)])
        self.assertEqual(self.read('extern "C"', '{', 'int six()', '{', '}', '}'), [('six', 3)])

    def test_tables_and_types_are_no_functions(self):
        self.assertEqual(self.read('static const struct { int (*a)(void); } kTable[] =', '{', '\t{ nil },', '};',
                                   'struct Thing: public Other', '{', '\tvoid a();', '};'), [])


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1].isdigit():
        for row, size in sorted(longer_than(int(sys.argv[1])).items(), key=lambda item: -item[1]):
            print('%5d  %s' % (size, row))
    else:
        unittest.main()
