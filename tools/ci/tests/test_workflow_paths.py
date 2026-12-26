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

"""tools/ci/workflow_paths.py: a workflow's own lists of the files it is
for, read as GitHub reads them.

  python3 -m unittest discover -s tools/ci/tests -p test_workflow_paths.py
"""

import glob
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import workflow_paths as wp  # noqa: E402

WORKFLOW = """\
# paths: a comment, and pull_request: another
name: Build
on:
  push:
    branches: [ main ]
    paths:
      - 'prebuilt/**'
  # what a pull request
  pull_request:
    branches: [ main ]
    types: [ opened ]
    paths-ignore: &ignored
      # the notes
      - '*.md'

      - "a b/**"
      - tools/x.py
    # (no paths here)
  workflow_dispatch:
    inputs:
      paths:
        - not/this
  other:
    paths: *ignored
jobs:
  paths:
    - nor/this
"""


class Lists(unittest.TestCase):

    def read(self, text):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        path = os.path.join(folder.name, 'w.yml')
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)
        return path

    def test_a_pull_request_s_own_list(self):
        path = self.read(WORKFLOW)
        self.assertEqual(wp.paths_ignore(path), ['*.md', 'a b/**', 'tools/x.py'])
        # the push's list, before it, is not the pull request's, nor is a
        # list further down
        self.assertEqual(wp.paths(path), [])
        self.assertEqual(wp.listed(path, 'paths', 'push'), ['prebuilt/**'])
        self.assertEqual(wp.listed(path, 'paths-ignore', 'push'), [])

    def test_an_alias_is_no_list(self):
        self.assertEqual(wp.listed(self.read(WORKFLOW), 'paths', 'other'), [])

    def test_no_such_trigger(self):
        path = self.read('on:\n  push:\n    paths:\n      - a\n')
        self.assertEqual((wp.paths(path), wp.paths_ignore(path)), ([], []))

    def test_every_workflow_is_read_as_yaml_reads_it(self):
        try:
            import yaml
        except ImportError:
            self.skipTest('no PyYAML')
        read = 0
        for path in sorted(glob.glob(os.path.join(REPO, '.github', 'workflows', '*.yml'))):
            with open(path, encoding='utf-8') as f:
                text = f.read()
            on = yaml.safe_load(text)[True]
            of = (on.get('pull_request') if isinstance(on, dict) else None) or {}
            for key, reader in (('paths', wp.paths), ('paths-ignore', wp.paths_ignore)):
                with self.subTest(workflow=os.path.basename(path), key=key):
                    got = reader(path)
                    if key in of and not got:
                        # only an alias is not followed
                        self.assertRegex(text, r'(?m)^  pull_request:\n(?:    .*\n)*?    %s: \*[\w-]+$' % key)
                        continue
                    self.assertEqual(got, of.get(key, []))
                    read += bool(got)
        self.assertGreater(read, 10)


class Filters(unittest.TestCase):

    def test_the_last_pattern_that_matches_says(self):
        patterns = ['**', '!docs/**', '!*.md', 'docs/kept/*.txt']
        for path, taken in (('engine/src/a.cpp', True), ('docs/a.lcdoc', False), ('README.md', False),
                            ('ide/README.md', True), ('docs/kept/a.txt', True), ('docs/kept/b/a.txt', False)):
            self.assertIs(wp.matches(path, patterns), taken, path)
        self.assertIs(wp.matches('a', []), False)

    def test_names(self):
        self.assertEqual(wp.names(['a', 'b']), 'a, b')
        self.assertEqual(wp.names(['a', 'b', 'c', 'd', 'e', 'f', 'g']), 'a, b, c, d, e and 2 more')


if __name__ == '__main__':
    unittest.main()
