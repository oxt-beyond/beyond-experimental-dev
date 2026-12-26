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

"""docs/development/script-pipeline.md says which function of which file does
what to a script. Each one that it names is still in that file.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
PAGE = os.path.join(REPO, 'docs', 'development', 'script-pipeline.md')
SOURCE = os.path.join(REPO, 'engine', 'src')

FILE = r'[\w-]+\.(?:h|cpp)'
# `Name` (`file.cpp`), and `Name`, `Name` (`file.cpp`): the names that stand
# before a file, with nothing but commas, "and" and line ends between them. Or
# both in parentheses, (`Name`, `file.cpp`), where words say what it is
NAMES = r'(?:`[^`\n]+`(?:,|\s|and)*)+'
NAMED = re.compile(r'(%s)\(`(%s)`\)|\((%s)`(%s)`\)' % (NAMES, FILE, NAMES, FILE))


def read(path):
    with open(path, encoding='utf-8', errors='replace') as f:
        return f.read()


def names(page):
    """{(name, file)} of the page"""
    found = set()
    for before, file, inside, its_file in NAMED.findall(page):
        found |= {(name, file or its_file) for name in re.findall(r'`([^`]+)`', before or inside)}
    # The table of what all handlers share names its file once, in its head, and
    # another in the row that is not in it
    for file, rows in re.findall(r'^\| Variable \(`(%s)`\).*\n((?:\|.*\n)+)' % FILE, page, re.M):
        for row in rows.splitlines()[1:]:
            cell = row.split('|')[1]
            if not NAMED.search(cell):
                found |= {(name, file) for name in re.findall(r'`([^`]+)`', cell)}
    return found


def has(source, name, file):
    """Whether the file has it: a class's function where it is defined, or
    where its class declares it; anything else as a word that is no comment"""
    code = re.sub(r'//[^\n]*|/\*.*?\*/', ' ', source, flags=re.S)
    if '::' in name:
        owner, function = name.split('::')
        if re.search(r'\b%s\s*::\s*%s\s*\(' % (owner, function), code):
            return True
        body = re.search(r'\bclass\s+%s\b[^;{]*\{(.*?)\n\}' % owner, code, re.S)
        return bool(body and re.search(r'\b%s\s*\(' % function, body.group(1)))
    if file.endswith('.h') and re.fullmatch(r'MC[A-Z]\w+', name) and re.search(r'\bclass\s+%s\b' % name, code):
        return bool(re.search(r'\bclass\s+%s\b[^;{]*\{' % name, code))
    return bool(re.search(r'\b%s\b' % re.escape(name), code))


class ScriptPipeline(unittest.TestCase):
    def setUp(self):
        self.page = read(PAGE)

    def test_what_it_names_is_where_it_says(self):
        found = names(self.page)
        self.assertGreater(len(found), 60)
        sources, missing = {}, []
        for name, file in sorted(found):
            path = os.path.join(SOURCE, file)
            if file not in sources:
                sources[file] = read(path) if os.path.isfile(path) else ''
            if not has(sources[file], name, file):
                missing.append('%s is not in engine/src/%s' % (name, file))
        self.assertEqual(missing, [])

    def test_the_files_that_it_names_are_there(self):
        for file in sorted(set(re.findall(r'`(%s)`' % FILE, self.page))):
            with self.subTest(file=file):
                self.assertTrue(os.path.isfile(os.path.join(SOURCE, file)))
        for path in re.findall(r'`((?:engine|tools|docs|tests)/[\w./-]+)`', self.page):
            with self.subTest(path=path):
                self.assertTrue(os.path.exists(os.path.join(REPO, path)))

    def test_no_name_of_the_engine_stands_without_a_file(self):
        """An engine's name (MC..., ES_...) has its file somewhere on the page"""
        placed = {name for name, _ in names(self.page)}
        tables = set(re.findall(r'\bES_\w+', self.page)) | {'MCResult'}
        for name in sorted(set(re.findall(r'`(MC\w+(?:::\w+)?)`', self.page)) - tables):
            with self.subTest(name=name):
                self.assertIn(name, placed)

    def test_it_would_see_what_has_moved(self):
        page = ('reads it: `MCObject::message` and `MCObject::nothing` (`object.cpp`), or not (`MCgone`, `globals.h`)\n'
                '\n| Variable (`globals.h`) | What it is |\n| --- | --- |\n| `MCone`, `MCtwo` | `MCno` |\n'
                '| `MCthree` (`debug.h`) | |\n')
        self.assertEqual(names(page), {('MCObject::message', 'object.cpp'), ('MCObject::nothing', 'object.cpp'),
                                       ('MCgone', 'globals.h'), ('MCone', 'globals.h'), ('MCtwo', 'globals.h'),
                                       ('MCthree', 'debug.h')})
        source = '// MCgone\nExec_stat MCObject::message(MCNameRef mess)\n{\n}\nclass MCThing\n{\n\tvoid go();\n};\n'
        self.assertTrue(has(source, 'MCObject::message', 'object.cpp'))
        self.assertTrue(has(source, 'MCThing::go', 'thing.h'))
        for name in ('MCObject::nothing', 'MCThing::message', 'MCgone'):
            self.assertFalse(has(source, name, 'object.cpp'), name)
        self.assertFalse(has('class MCThing;\n', 'MCThing', 'thing.h'))


if __name__ == '__main__':
    unittest.main()
