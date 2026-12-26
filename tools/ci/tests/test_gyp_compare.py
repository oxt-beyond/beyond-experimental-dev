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

"""tools/ci/gyp_compare.py's verdicts on the kinds of difference gyp's
generators make when only the order of a list changes, each taken from
the first run of gyp-compare.yml (Python 2's gyp against Python 3's),
and on a difference that is not order and must fail. And what becomes of a
platform that a change adds, which the old config.py does not know.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import importlib.util
import io
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location(
    'gyp_compare', os.path.join(HERE, '..', 'gyp_compare.py'))
gyp_compare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gyp_compare)
classify = gyp_compare.classify


class GypCompareClassify(unittest.TestCase):
    def test_identical_lines_reordered(self):
        self.assertEqual(classify(['a', 'b'], ['b', 'a']), 'line order')

    def test_words_on_a_line_reordered(self):
        self.assertEqual(classify(['x: a b c'], ['x: c a b']), 'word order')

    def test_last_word_carries_the_semicolon(self):
        # An action's mkdir: the directory that ends the list carries the
        # shell's semicolon, and a different directory ends it in each.
        old = ['cd e; mkdir -p m/lci gen m; "lc" --bootstrap']
        new = ['cd e; mkdir -p m m/lci gen; "lc" --bootstrap']
        self.assertEqual(classify(old, new), 'word order')

    def test_list_continued_one_word_to_a_line(self):
        # LOCAL_STATIC_LIBRARIES: a word that moves moves between lines,
        # and only the last line has no backslash.
        old = ['L := \\', '\tkernel \\', '\tgrts-host \\', '\tffi-host', '']
        new = ['L := \\', '\tkernel \\', '\tffi-host \\', '\tgrts-host', '']
        self.assertEqual(classify(old, new), 'word order')

    def test_both_kinds_in_one_file(self):
        old = ['a b;', 'L := \\', '\tx \\', '\ty', 'z']
        new = ['z', 'L := \\', '\ty \\', '\tx', 'b a;']
        self.assertEqual(classify(old, new), 'word order')

    def test_a_changed_word_fails(self):
        self.assertIsNone(classify(['run python x'], ['run python3 x']))

    def test_a_word_moved_to_another_line_fails(self):
        self.assertIsNone(classify(['a: x', 'b: y'], ['a: y', 'b: x']))

    def test_a_dropped_word_fails(self):
        self.assertIsNone(classify(['L := \\', '\tx \\', '\ty'],
                                   ['L := \\', '\tx']))


class ANewPlatform(unittest.TestCase):
    # As much of config.py as the tool sees: it knows some platforms, writes
    # a project for each, and says so of any other
    CONFIG = """import os, sys
platform = sys.argv[sys.argv.index('--platform') + 1]
work = sys.argv[sys.argv.index('--generator-output') + 1]
if platform not in {known!r}:
    print("ERROR: Unrecognised platform: '{{}}'".format(platform))
    sys.exit(1)
if platform in {broken!r}:
    print('ERROR: no such luck')
    sys.exit(1)
os.makedirs(work)
with open(os.path.join(work, 'Makefile'), 'w') as f:
    f.write(platform + '\\n')
"""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(self.folder.name)

    def run_tool(self, *args):
        """The tool's exit status and what it printed."""
        out, argv = io.StringIO(), sys.argv
        sys.argv = ['gyp_compare.py'] + list(args)
        try:
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                gyp_compare.main()
            code = 0
        except SystemExit as e:
            code = e.code or 0
            if isinstance(code, str):
                out.write(code)
                code = 1
        finally:
            sys.argv = argv
        return code, out.getvalue()

    def generate(self, side, known, *args, broken=()):
        with open('config.py', 'w', encoding='utf-8') as f:
            f.write(self.CONFIG.format(known=tuple(known), broken=tuple(broken)))
        platforms = [a for p in ('linux-x86_64', 'linux-x86_64-gtk3') for a in ('--platform', p)]
        return self.run_tool('generate', '--python', sys.executable, '--out', side, *platforms, *args)

    def test_it_is_left_out_of_the_old_side_and_named(self):
        code, said = self.generate('old', ['linux-x86_64'], '--skip-unknown')
        self.assertEqual(code, 0, said)
        self.assertIn('linux-x86_64-gtk3: left out', said)
        self.assertEqual(sorted(os.listdir('old')), ['linux-x86_64', 'linux-x86_64.log'])
        self.assertEqual(self.generate('new', ['linux-x86_64', 'linux-x86_64-gtk3'])[0], 0)
        code, said = self.run_tool('diff', 'old', 'new')
        self.assertEqual(code, 0, said)
        self.assertIn('NEW PLATFORM: linux-x86_64-gtk3 (2 files, not compared)', said)
        self.assertIn('2 files: 2 identical, 0 order-only, 0 failing', said)

    def test_it_fails_where_all_must_be_known(self):
        code, said = self.generate('new', ['linux-x86_64'])
        self.assertEqual(code, 1)
        self.assertIn('config.py failed for linux-x86_64-gtk3', said)

    def test_another_failure_is_never_left_out(self):
        both = ['linux-x86_64', 'linux-x86_64-gtk3']
        code, said = self.generate('old', both, '--skip-unknown', broken=['linux-x86_64-gtk3'])
        self.assertEqual(code, 1)
        self.assertIn('no such luck', said)
        # Nor does the comparison take it for a new one
        self.assertEqual(self.generate('new', both)[0], 0)
        code, said = self.run_tool('diff', 'old', 'new')
        self.assertEqual(code, 1)
        self.assertIn('ONLY IN NEW: ' + os.path.join('linux-x86_64-gtk3', 'Makefile'), said)

    def test_two_runs_that_must_be_the_same_have_no_new_one(self):
        self.assertEqual(self.generate('a', ['linux-x86_64'], '--skip-unknown')[0], 0)
        self.assertEqual(self.generate('b', ['linux-x86_64', 'linux-x86_64-gtk3'])[0], 0)
        code, said = self.run_tool('diff', 'a', 'b', '--exact')
        self.assertEqual(code, 1)
        self.assertIn('ONLY IN NEW: linux-x86_64-gtk3.log', said)

    def test_one_that_is_gone_fails(self):
        self.assertEqual(self.generate('old', ['linux-x86_64', 'linux-x86_64-gtk3'])[0], 0)
        self.assertEqual(self.generate('new', ['linux-x86_64'], '--skip-unknown')[0], 0)
        code, said = self.run_tool('diff', 'old', 'new')
        self.assertEqual(code, 1)
        self.assertIn('ONLY IN OLD: ' + os.path.join('linux-x86_64-gtk3', 'Makefile'), said)


if __name__ == '__main__':
    unittest.main()
