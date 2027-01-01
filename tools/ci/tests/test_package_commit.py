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

"""The commit a package is built from (tools/oxt/package.py build_commit),
which every package carries as .commit beside .version: a nightly's Tools
> Components... finds the nightly it came from by it, and the nightly's
packs are made only from packages that carry the night's commit
(components.py packs --commit). Without it a Core nightly had no
components to add (bwmilby, openxtalk.org t=2420).

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import package  # noqa: E402

COMMIT = '0123456789abcdef0123456789abcdef01234567'


class BuildCommit(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-commit-test-')
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)

    def without(self):
        env = dict(os.environ)
        env.pop('OXT_BUILD_COMMIT', None)
        return mock.patch.dict(os.environ, env, clear=True)

    def test_the_environment_s_commit_first(self):
        with mock.patch.dict(os.environ, {'OXT_BUILD_COMMIT': COMMIT.upper()}):
            self.assertEqual(package.build_commit(self.tmp), COMMIT)

    def test_the_checkout_s_head(self):
        try:
            subprocess.run(['git', 'init', '-q', self.tmp], check=True)
            subprocess.run(['git', '-C', self.tmp, '-c', 'user.name=t', '-c', 'user.email=t@example.invalid',
                            'commit', '-q', '--allow-empty', '-m', 'x'], check=True)
            head = subprocess.run(['git', '-C', self.tmp, 'rev-parse', 'HEAD'], check=True,
                                  stdout=subprocess.PIPE).stdout.decode().strip()
        except (OSError, subprocess.CalledProcessError):
            self.skipTest('no git here')
        with self.without():
            self.assertEqual(package.build_commit(self.tmp), head)

    def test_none_when_it_is_not_known(self):
        with self.without():
            self.assertIsNone(package.build_commit(self.tmp))
        # nor anything that is not a whole commit
        for bad in ('abc123', COMMIT + '0', 'g' * 40, '../' + COMMIT[3:]):
            with mock.patch.dict(os.environ, {'OXT_BUILD_COMMIT': bad}):
                self.assertIsNone(package.build_commit(self.tmp), bad)

    def test_this_checkout_has_one(self):
        if not os.path.exists(os.path.join(REPO, '.git')):
            self.skipTest('not a checkout')
        with self.without():
            self.assertRegex(package.build_commit(REPO) or '', r'^[0-9a-f]{40}$')


class ThePackage(unittest.TestCase):

    def test_every_package_carries_it_beside_the_build_number(self):
        with open(os.path.join(REPO, 'tools', 'oxt', 'package.py'), encoding='utf-8') as f:
            text = f.read()
        plan = text[text.index('def plan('):]
        self.assertRegex(plan, r"pl\.generated\(tools \+ '\.commit', \(commit \+ '\\n'\)\.encode\('ascii'\)")
        self.assertLess(plan.index("tools + '.buildnumber'"), plan.index("tools + '.commit'"))

    def test_the_ide_reads_it_where_it_is_written(self):
        with open(os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript'),
                  encoding='utf-8') as f:
            text = f.read()
        self.assertIn('put oxtEnvironmentToolsPath() & "/.commit" into tFile', text)
        self.assertTrue(re.search(r'matchText\(tCommit, "\^\[0-9a-f\]\{40\}\$"\)', text))


if __name__ == '__main__':
    unittest.main()
