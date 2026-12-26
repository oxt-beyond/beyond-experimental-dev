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

"""CGFloat, in which macOS and iOS take the numbers of what is drawn, is the
system's own type in every file of the engine and its libraries. In a file
that made a float of it, each number that AppKit was given arrived as good as
0: on a Mac every scrollbar's thumb was as short as can be, whatever its
thumbSize, and a group's frame and the ring around a field with the focus had
no width, so they were not seen.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FOLDERS = ('engine', 'libfoundation', 'libgraphics', 'libbrowser', 'libcore', 'libexternal', 'libexternalv1',
           'extensions', 'revbrowser', 'revpdfprinter', 'revspeech', 'revvideograbber', 'revxml', 'revzip')
ANOTHER = re.compile(r'^\s*#\s*define\s+CGFloat\b|\btypedef\s[^;]*\bCGFloat\s*;', re.MULTILINE)


def sources():
    for folder in FOLDERS:
        for where, folders, files in os.walk(os.path.join(ROOT, folder)):
            for name in files:
                if name.endswith(('.h', '.m', '.mm', '.c', '.cpp')):
                    yield os.path.join(where, name)


class TheSystemsNumbers(unittest.TestCase):
    def test_no_file_makes_another_type_of_it(self):
        found = []
        seen = 0
        for name in sources():
            seen += 1
            with open(name, encoding='utf-8', errors='replace') as f:
                if ANOTHER.search(f.read()):
                    found.append(os.path.relpath(name, ROOT))
        self.assertGreater(seen, 500)
        self.assertEqual(found, [])

    def test_what_is_looked_for(self):
        for line in ('#define CGFloat float', '# define CGFloat double', 'typedef float CGFloat;'):
            self.assertRegex(line, ANOTHER)
        for line in ('CGFloat t_width;', 'typedef float MCGFloat;', '#define CGFloatMin 1', 'typedef CGFloat Other;'):
            self.assertNotRegex(line, ANOTHER)


if __name__ == '__main__':
    unittest.main()
