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

"""Tests for tools/ci/fuzz_script.py, which .github/workflows/asan.yml runs: the
handlers it finds, and what it calls a finding (with programs that stand in for the
engine's C++ tests, and fail on purpose)."""

import contextlib
import io
import os
import shutil
import stat
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import fuzz_script  # noqa: E402

DONE = 'echo "1000 damaged scripts, 300 of them compile"'


class Handlers(unittest.TestCase):
    def test_each_is_found_from_its_first_line_to_its_last(self):
        self.assertEqual(fuzz_script.handlers_of(
            'script "x"\r\nlocal sA\r\non mouseUp pB\r\n   if a then\r\n      b\r\n   end if\r\nend mouseUp\r\n'
            '-- on this\nprivate function two\n  return 2\nend  TWO\n'
            'getProp cThree[pKey]\nend cThree\nbefore four\nend four\n'
            'on never\n   get 1\n'),
            ['on mouseUp pB\n   if a then\n      b\n   end if\nend mouseUp',
             'private function two\n  return 2\nend  TWO',
             'getProp cThree[pKey]\nend cThree',
             'before four\nend four'])

    def test_a_line_with_other_names_goes_with_the_handler_after_it(self):
        self.assertEqual(fuzz_script.handlers_of(
            'alias "a*" for "b*"\n\non bOne\n   alias "no*" for "x*"\nend bOne\n  Alias "c" for "bTwo"\n'
            'local sAlias\non bTwo\nend bTwo\non bThree\nend bThree\nalias "d" for "bTwo"\n'),
            ['alias "a*" for "b*"\non bOne\n   alias "no*" for "x*"\nend bOne',
             '  Alias "c" for "bTwo"\non bTwo\nend bTwo', 'on bThree\nend bThree'])

    def test_the_repository_has_thousands(self):
        found = fuzz_script.scripts_of(REPO)
        self.assertGreater(len([handler for handler in found if handler.startswith('alias "')]), 20)
        self.assertGreater(len(found), 5000)
        self.assertEqual(len(found), len(set(found)))
        self.assertLess(max(map(len, found)), fuzz_script.LONGEST)
        self.assertFalse([handler for handler in found if '\x01' in handler])


@unittest.skipIf(os.name == 'nt', 'the programs that stand in are shell scripts')
class Findings(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix='test-fuzz-script-')
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        os.mkdir(os.path.join(self.folder, 'tests'))
        with open(os.path.join(self.folder, 'tests', 'a.livecodescript'), 'w', encoding='utf-8') as f:
            f.write('script "a"\non one\n   get "\u00e9"\nend one\n\non two\nend two\n')
        self.out = os.path.join(self.folder, 'findings')

    def run_with(self, program, *options):
        """main() with a program that is this shell script: its status and what it printed"""
        path = os.path.join(self.folder, 'program')
        with open(path, 'w', encoding='utf-8') as f:
            f.write('#!/bin/sh\n%s\n' % program)
        os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed), contextlib.redirect_stderr(printed):
            status = fuzz_script.main([path, '--minutes', '0', '--jobs', '1', '--seed', '7', '--repo', self.folder,
                                       '--out', self.out] + list(options))
        return status, printed.getvalue()

    def found(self, name='script-7'):
        """The script and the report of a finding"""
        contents = []
        for ending in ('.livecodescript', '.report'):
            with open(os.path.join(self.out, name + ending), encoding='utf-8') as f:
                contents.append(f.read())
        return contents

    def test_none(self):
        status, printed = self.run_with(
            'test "$1" = --gtest_filter=%s || exit 9\n'
            'test "$OXT_DAMAGED_SEED $OXT_DAMAGED_SECONDS" = "7 1" || exit 8\n'
            'test "$(tr "\\001" "\\n" < "$OXT_DAMAGED_SCRIPTS" | grep -c "^on ")" = 2 || exit 7\n%s'
            % (fuzz_script.TEST, DONE))
        self.assertEqual(status, 0, printed)
        self.assertIn('Run seed 7: 2 handlers, 1 worker(s)', printed)
        self.assertIn('1000 damaged scripts, 300 of them compile, 0 finding(s)', printed)
        self.assertFalse(os.path.exists(self.out))

    def test_a_script_that_ends_the_program(self):
        status, printed = self.run_with('printf "on\\nbad" > "$OXT_DAMAGED_LAST"\necho before\nkill -SEGV $$')
        self.assertEqual(status, 1, printed)
        self.assertIn('FOUND  script-7  killed by signal 11', printed)
        script, report = self.found()
        self.assertEqual(script, 'on\nbad')
        self.assertIn('before', report)

    def test_what_the_address_checks_say(self):
        status, printed = self.run_with(
            'printf bad > "$OXT_DAMAGED_LAST"\n'
            'echo "SUMMARY: AddressSanitizer: heap-use-after-free x.cpp:1 in y" >&2\nexit 1')
        self.assertEqual(status, 1, printed)
        self.assertIn('FOUND  script-7  SUMMARY: AddressSanitizer: heap-use-after-free x.cpp:1 in y', printed)

    def test_a_script_that_the_test_complains_of(self):
        status, printed = self.run_with(
            'printf bad > "$OXT_DAMAGED_LAST"\necho "[  FAILED  ] damaged_scripts"\n%s\nexit 1' % DONE)
        self.assertEqual(status, 1, printed)
        self.assertIn('FOUND  script-7  the test failed', printed)

    def test_a_script_without_end(self):
        status, printed = self.run_with('printf slow > "$OXT_DAMAGED_LAST"\nexec sleep 60', '--timeout', '1')
        self.assertEqual(status, 1, printed)
        self.assertIn('FOUND  script-7  does not end', printed)
        self.assertEqual(self.found()[0], 'slow')

    def test_a_program_without_the_test(self):
        """googletest ends cleanly where no test has the name"""
        status, printed = self.run_with('echo "[==========] 0 tests ran."')
        self.assertEqual(status, 1, printed)
        self.assertIn('the program has no such test', printed)

    def test_rounds_until_the_time_is_up(self):
        """Each round starts from other random numbers, and the same finding is named once"""
        status, printed = self.run_with('printf bad > "$OXT_DAMAGED_LAST"\nsleep 0.5\nexit 3',
                                        '--minutes', '0.05', '--round', '1')
        self.assertEqual(status, 1, printed)
        self.assertIn('FOUND  script-7  exit status 3', printed)
        self.assertIn('again  script-1000007  exit status 3', printed)

    def test_no_script(self):
        shutil.rmtree(os.path.join(self.folder, 'tests'))
        status, printed = self.run_with(DONE)
        self.assertEqual(status, 2, printed)


if __name__ == '__main__':
    unittest.main()
