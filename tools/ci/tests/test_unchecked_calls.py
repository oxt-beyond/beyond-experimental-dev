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
"""tools/ci/unchecked_calls.py: the calls whose failure nobody looks at only get fewer."""

import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import unchecked_calls

NOTE = '    /* UNCHECKED */ OXTStringCreateMutable(0, &t_text);\n'


class UncheckedCallsTest(unittest.TestCase):
    def setUp(self):
        self.repo = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.repo, ignore_errors=True)
        self.git('init', '-q')
        self.write('engine/src/a.cpp', NOTE * 2 + '/* UNCKECKED */ x(); /*UNCHECKED*/ y();\n')
        self.write('engine/src/b.h', NOTE)
        self.write('thirdparty/c.cpp', NOTE * 5)
        self.write('docs/d.md', NOTE * 5)
        self.git('add', '-A')
        self.git('-c', 'user.name=t', '-c', 'user.email=t@example.com', 'commit', '-q', '-m', 'first')

    def git(self, *args):
        subprocess.run(('git', '-C', self.repo) + args, check=True)

    def write(self, name, text):
        path = os.path.join(self.repo, *name.split('/'))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w') as f:
            f.write(text)

    def run_tool(self, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = unchecked_calls.main(list(args), repo=self.repo)
        return status, out.getvalue()

    def test_counts_our_own_sources(self):
        status, text = self.run_tool('count')
        self.assertEqual(status, 0)
        self.assertEqual(text, '     5  engine\n     5  in all\n')

    def test_the_same_or_fewer_are_fine(self):
        self.assertEqual(self.run_tool('check', '--base', 'HEAD')[0], 0)
        self.write('engine/src/a.cpp', NOTE)
        status, text = self.run_tool('check', '--base', 'HEAD')
        self.assertEqual(status, 0)
        self.assertIn('2 calls whose failure nobody looks at, and 5 at HEAD', text)

    def test_code_that_moves_takes_them_along(self):
        self.write('engine/src/b.h', NOTE * 3)
        self.write('engine/src/a.cpp', NOTE * 2)
        self.assertEqual(self.run_tool('check', '--base', 'HEAD')[0], 0)

    def test_more_fail_and_name_the_file(self):
        self.write('engine/src/b.h', NOTE * 2)
        with mock.patch.dict(os.environ, {'GITHUB_ACTIONS': 'true'}):
            status, text = self.run_tool('check', '--base', 'HEAD')
        self.assertEqual(status, 1)
        self.assertIn('MORE engine/src/b.h has 2 /* UNCHECKED */, and had 1\n', text)
        self.assertIn('::error::engine/src/b.h has 2', text)
        self.assertNotIn('a.cpp', text)
        self.assertIn('docs/development/memory-and-failures.md', text)

    def test_none_at_all(self):
        self.write('engine/src/a.cpp', '')
        self.write('engine/src/b.h', '')
        status, text = self.run_tool('check', '--base', 'HEAD')
        self.assertEqual(status, 0)
        self.assertIn('0 calls', text)

    def test_says_when_the_base_is_not_there(self):
        status, text = self.run_tool('check', '--base', 'nowhere')
        self.assertEqual(status, 2)
        self.assertIn('error: ', text)


if __name__ == '__main__':
    unittest.main()
