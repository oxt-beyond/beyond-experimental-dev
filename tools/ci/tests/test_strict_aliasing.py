#!/usr/bin/env python3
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

"""Memory that is written as one type and read as another means the same to
every compiler.

C++ lets a compiler take it that this does not happen. The engine was made
with one that never does (Visual C++), and it happens in many places, such as
a list whose first node is written through a pointer to the base of its
class. GCC and Clang have to be told, and the Android and the web build were
not: there a compiler that is allowed to can keep the old value of such a
variable. Clang does so for pointers from its version 20 on, and both of
these builds have a newer one.

  python3 -m unittest discover -s tools/ci/tests
"""

import ast
import os
import re
import subprocess
import unittest
import warnings

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def read(path):
    with open(os.path.join(REPO, *path.split('/')), encoding='utf-8') as f:
        return f.read()


def gyp(path):
    # (gyp's escapes, such as '\.', are Python 2's)
    with warnings.catch_warnings():
        warnings.simplefilter('ignore', SyntaxWarning)
        return ast.literal_eval(read(path))


class StrictAliasing(unittest.TestCase):

    def test_gcc_and_clang_are_told(self):
        for name in ('linux', 'android', 'emscripten'):
            settings = gyp('config/%s-settings.gypi' % name)
            self.assertIn('-fno-strict-aliasing', settings['cflags'], name)

    def test_so_is_the_mac(self):
        self.assertEqual(gyp('config/mac.gypi')['xcode_settings']['GCC_STRICT_ALIASING'], 'NO')

    def test_nothing_turns_it_on_again(self):
        # (the last of two such flags counts)
        out = subprocess.run(['git', 'ls-files', '-z', '--', '*.gyp', '*.gypi'], cwd=REPO,
                             stdout=subprocess.PIPE, check=True).stdout.decode('utf-8')
        paths = [path for path in out.split('\0') if path and not path.startswith('gyp/')]
        self.assertIn('config/android-settings.gypi', paths)
        for path in paths:
            text = re.sub(r'(?m)^\s*#.*$', '', read(path))
            self.assertFalse('-fstrict-aliasing' in text, path)
            self.assertFalse(re.search(r"'GCC_STRICT_ALIASING'\s*:\s*'YES'", text), path)


if __name__ == '__main__':
    unittest.main()
