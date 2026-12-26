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

"""The externals and the database drivers leave memory when they are closed
(Linux): the engine closes an external when the last stack that uses it goes,
and the database library closes its drivers when it goes itself.

GCC marks a variable that a header defines (STB_GNU_UNIQUE), so that there is
one of it in the process however many libraries define it, and glibc then
never takes a library out of memory that such a variable was found in. C++17
lets headers define variables, and the standard library's do: compiled as
C++17, the SQLite driver stayed for std::piecewise_construct, which std::map
uses. The Linux builds turn the mark off (config/linux-settings.gypi).

The libraries are tried when OXT_BUILD_BIN names the folder of a Linux build,
as the build workflows do; the tests of the option need only a shell.

  OXT_BUILD_BIN=linux-x86_64-bin \\
    python3 -m unittest discover -s tools/ci/tests -p test_libraries_unload.py
"""

import os
import re
import stat
import subprocess
import sys
import tempfile
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SETTINGS = os.path.join(REPO, 'config', 'linux-settings.gypi')
BIN = os.environ.get('OXT_BUILD_BIN', '')

# Not the browser's (revbrowser.so) or the server's (server-*.so): CEF's code
# and the copy of the C++ library that the server's carry in themselves have
# such variables, and those libraries have always stayed.
LIBRARIES = ('revdb.so', 'dbsqlite.so', 'dbmysql.so', 'dbodbc.so', 'dbpostgresql.so',
             'revxml.so', 'revzip.so', 'revpdfprinter.so', 'mergJSON.so', 'revsecurity.so')

# Opens a library as the engine does, closes it and looks whether it is still
# in the process. In a process of its own for each: a variable that one
# library brought would be found in it for the next.
TRY = r'''
import ctypes, os, sys
path = os.path.realpath(sys.argv[1])

def in_memory():
    with open('/proc/self/maps') as maps:
        return any(line.rstrip('\n').endswith(path) for line in maps)

library = ctypes.CDLL(path, os.RTLD_NOW | os.RTLD_LOCAL)
if not in_memory():
    sys.exit('it is not in /proc/self/maps while it is open')
close = ctypes.CDLL(None).dlclose
close.argtypes = [ctypes.c_void_p]
if close(library._handle) != 0:
    sys.exit('dlclose failed')
print('stays' if in_memory() else 'leaves')
'''


def option_command():
    """The command that config/linux-settings.gypi asks for the option."""
    with open(SETTINGS, encoding='utf-8') as f:
        return re.search(r"'no_unique_variables': '<!\((.*)\)',", f.read()).group(1)


@unittest.skipIf(os.name == 'nt', 'needs a POSIX shell')
class TheOption(unittest.TestCase):

    def option_of(self, compiler):
        """What the command says when CXX is a program of these lines."""
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'compiler')
            with open(path, 'w') as f:
                f.write('#!/bin/sh\n' + compiler)
            os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
            r = subprocess.run(option_command(), shell=True, env=dict(os.environ, CXX=path),
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
        self.assertEqual((r.returncode, r.stderr), (0, ''))
        return r.stdout.strip()

    def test_a_compiler_that_knows_it(self):
        self.assertEqual(self.option_of('echo "$@" | grep -q -e -fno-gnu-unique'), '-fno-gnu-unique')

    def test_a_compiler_that_refuses_it(self):
        self.assertEqual(self.option_of('echo "error: unknown argument" >&2\nexit 1'), '-fPIC')

    def test_every_source_gets_it(self):
        with open(SETTINGS, encoding='utf-8') as f:
            flags = re.search(r"\n\t'cflags_cc':\n\t\[\n(.*?)\n\t\],", f.read(), re.S).group(1)
        self.assertIn("'<(no_unique_variables)',", flags)


@unittest.skipUnless(sys.platform.startswith('linux') and BIN, 'OXT_BUILD_BIN names no Linux build')
class TheLibraries(unittest.TestCase):

    def test_each_leaves_memory(self):
        for name in LIBRARIES:
            with self.subTest(library=name):
                path = os.path.join(BIN, name)
                self.assertTrue(os.path.isfile(path), path)
                r = subprocess.run([sys.executable, '-c', TRY, path], stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, universal_newlines=True, timeout=60)
                self.assertEqual(r.returncode, 0, r.stderr)
                self.assertEqual(r.stdout.strip(), 'leaves')


if __name__ == '__main__':
    unittest.main()
