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

"""Every widget, library and module that the build makes from LiveCode
Builder has its documentation: a /** */ block before each property, before
each public handler of a library or module, and before the extension itself.
The dictionary is written from them, and the build of the extensions
(extensions/extensions.gyp, lcb-extensions) says "error: Required
documentation not found" for one that is missing (oxtDocsExtractDocBlocks in
ide-support/revdocsparser.livecodescript). On Windows that word alone fails
the build, thirteen minutes in; on Linux and macOS it does not. This finds
it at once, on all three.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def built_extensions():
    """The .lcb files of extensions/extensions.gyp's target lcb-extensions,
    without the lines that are commented out."""
    with open(os.path.join(REPO, 'extensions', 'extensions.gyp'), encoding='utf-8') as f:
        gyp = f.read()
    target = gyp[gyp.index("'target_name': 'lcb-extensions'"):]
    sources = target[target.index("'sources':"):target.index("'actions':")]
    return re.findall(r"(?m)^\s*'([^']+\.lcb)'", sources)


def undocumented(text):
    """What of an extension's source has no block of its own, as the docs
    parser reads it: a block belongs to the next thing that is declared,
    whatever comments and metadata stand between them."""
    missing = []
    block = in_block = is_widget = False
    ends = None
    for line in text.split('\n'):
        words = line.split()
        first = words[0] if words else ''
        if in_block:
            in_block = '*/' not in line
            continue
        if ends:
            if words[:2] == ends:
                ends = None
                block = False
            continue
        if first.startswith('/**') and not first.startswith('/**/'):
            block = True
            in_block = '*/' not in line
            continue
        if first.startswith('/*'):
            in_block = '*/' not in line
            continue
        needed = name = None
        if first in ('module', 'library', 'widget') and len(words) > 1:
            is_widget = is_widget or first == 'widget'
            needed, name = True, ' '.join(words[:2])
        elif first == 'property' and len(words) > 1:
            needed, name = True, ' '.join(words[:2])
        elif words[:2] == ['public', 'handler'] and words[2:3] != ['type']:
            needed, name = not is_widget, 'handler ' + re.split(r'[\s(]', words[2])[0]
            ends = ['end', 'handler']
        elif first == 'handler' or words[:2] == ['private', 'handler']:
            if 'type' not in words[:3]:
                needed, name = False, ''
                ends = ['end', 'handler']
        elif first == 'syntax' and len(words) > 1:
            needed, name = words[3:4] != ['phrase'], ' '.join(words[:2])
            ends = ['end', 'syntax']
        elif first == 'public' and words[1:2] in (['foreign'], ['type']):
            needed, name = False, ''
        if needed is None:
            continue
        if needed and not block:
            missing.append(name)
        if not ends:
            block = False
    return missing


class LcbDocs(unittest.TestCase):

    def test_every_extension_of_the_build_is_documented(self):
        built = built_extensions()
        self.assertGreater(len(built), 30)
        self.assertIn('widgets/navbar/navbar.lcb', built)
        for path in built:
            with self.subTest(extension=path):
                with open(os.path.join(REPO, 'extensions', *path.split('/')), encoding='utf-8-sig') as f:
                    self.assertEqual(undocumented(f.read()), [])

    def test_a_missing_block_is_found(self):
        source = '\n'.join((
            '/**', 'A widget', '*/',
            'widget com.example.box',
            '-- a comment stands between them',
            '/**', 'Summary: its colour', '*/',
            '-- and another', '',
            'metadata colour.label is "Colour"',
            'property boxColour get mColour set setColour',
            'property boxSize get mSize set setSize',
            'public handler OnPaint()', 'end handler',
            'end widget'))
        self.assertEqual(undocumented(source), ['property boxSize'])
        library = source.replace('widget com.example.box', 'library com.example.box')
        self.assertEqual(undocumented(library), ['property boxSize', 'handler OnPaint'])

    def test_a_handlers_block_is_its_own(self):
        source = '\n'.join((
            '/**', 'A library', '*/',
            'library com.example.lib',
            '/**', 'Summary: does one thing', '*/',
            'public handler one(in pX as Integer) returns Integer', '   return pX', 'end handler',
            '/* a plain comment, not a block of documentation */',
            'public handler two()', 'end handler',
            'private handler three()', 'end handler',
            'end library'))
        self.assertEqual(undocumented(source), ['handler two'])


if __name__ == '__main__':
    unittest.main()
