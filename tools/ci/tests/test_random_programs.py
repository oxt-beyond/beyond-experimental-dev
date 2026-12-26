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

"""Tests for tools/ci/random_programs.py, which .github/workflows/asan.yml runs: the
programs that it makes, and what it calls a finding (with a program that stands in for
the engine, and ends in the middle on purpose)."""

import contextlib
import io
import os
import re
import shutil
import stat
import sys
import tempfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
sys.path.insert(0, CI)

import random_behaviors  # noqa: E402
import random_language  # noqa: E402
import random_programs  # noqa: E402

MODULES = (random_language, random_behaviors)


def table_texts(module):
    """Every text in the tables of a module that has something to be filled in"""
    maker = module.Maker
    yield from (text for texts in maker.words.values() for text in texts)
    yield from (text for tables in maker.expressions.values() for table in tables for _, text in table)
    for name in ('STATEMENTS', 'BLOCKS', 'LOOPS'):
        yield from (text for _, text in getattr(module, name, ()))


class Programs(unittest.TestCase):
    def test_the_same_seed_and_number_make_the_same_program(self):
        for module in MODULES:
            with self.subTest(module.RUNNER):
                self.assertEqual(module.program('a', 7), module.program('a', 7))
                self.assertNotEqual(module.program('a', 7), module.program('a', 8))
                self.assertNotEqual(module.program('a', 7), module.program('b', 7))

    def test_the_tables_name_nothing_that_is_not_there(self):
        own = {'part', 'script'}
        for module in MODULES:
            for text in table_texts(module):
                for word, _ in random_language.WORD.findall(text):
                    if word in ('block', 'loop', 'held back'):
                        continue
                    with self.subTest(module.RUNNER, text=text, word=word):
                        self.assertTrue(word in module.Maker.words or word in module.Maker.expressions or
                                        word in own)

    def test_nothing_is_left_to_be_filled_in(self):
        for module in MODULES:
            for number in range(500):
                text = module.text_of(*module.program('filled', number))
                self.assertNotRegex(text, r'\{[a-z ]+\.?\}', number)

    @mock.patch.object(random_language, 'DAMAGED', 0)
    def test_every_block_has_its_end(self):
        starts = {'repeat': r'repeat ', 'if': r'if .* then$', 'switch': r'switch', 'try': r'try$'}
        seen = set()
        for number in range(1500):
            how, lines = random_language.program('blocks', number)
            open_ = []
            for line in (line.strip() for line in random_language.text_of(how, lines).split('\n')):
                if line.startswith('end ') and line != 'end theProgram':
                    self.assertEqual(open_.pop(), line[4:], number)
                for word, start in starts.items():
                    if re.match(start, line):
                        open_.append(word)
                        seen.add(word)
            self.assertEqual(open_, [], number)
        self.assertEqual(seen, set(starts))

    @mock.patch.object(random_language, 'DAMAGED', 0)
    def test_no_loop_goes_on_for_ever(self):
        """The first thing in each turn is what ends a loop that has gone on too long"""
        loops = 0
        for number in range(1500):
            lines = [line.strip() for line in random_language.program('loops', number)[1]]
            for line, behind in zip(lines, lines[1:]):
                if line.startswith('repeat '):
                    loops += 1
                    self.assertEqual(behind, random_language.HELD_BACK, number)
        self.assertGreater(loops, 500)

    def test_some_are_damaged(self):
        """Most programs compile, and so they are not all that the compiler has to be given"""
        with mock.patch.object(random_language, 'DAMAGED', 0):
            whole = [random_language.program('x', number) for number in range(300)]
        changed = sum(one != random_language.program('x', number) for number, one in enumerate(whole))
        self.assertGreater(changed, 10)
        self.assertLess(changed, 60)

    def test_the_scripts_that_run_them(self):
        """Each step of a program about behaviors is one that its script knows, and each function
        that a program of the language calls is in the other script"""
        with open(os.path.join(CI, random_behaviors.RUNNER), encoding='utf-8') as f:
            script = f.read()
        for table in random_behaviors.Maker.expressions['step']:
            for _, step in table:
                if not step.startswith('{'):
                    self.assertIn('case "%s"' % step.split()[0], script)
        with open(os.path.join(CI, random_language.RUNNER), encoding='utf-8') as f:
            script = f.read()
        for name in ('turns', 'twice', 'joined', 'depth', 'keysOf'):
            self.assertRegex(script, r'(?m)^function %s ' % name)
        for name in ('tell', 'swap', 'grow', 'answers', 'answersFor'):
            self.assertRegex(script, r'(?m)^(on|command) %s ' % name)
        self.assertIn('local ' + ', '.join(random_language.VARIABLES), script)


# It takes the lines of a program one by one, and a few of them do what their name says
ENGINE = '''#!%s
import os, signal, sys, time
name = os.path.basename(sys.argv[0])
assert sys.argv[1] == '-ui'
path = os.environ['RANDOM_PROGRAMS']
if name == 'broken':
    sys.exit('no such font')
remembered = False
for one in open(path, encoding='utf-8').read().split('\\n@@@ ')[1:]:
    head, *lines = one.rstrip('\\n').split('\\n')
    number = head.split()[0]
    with open(path + '.at', 'w') as f:
        f.write(number)
    print('### ' + number)
    for line in lines:
        if line == 'crash':
            sys.stderr.write('some words\\n/a/path/%%s: the end\\n' %% name)
            sys.stdout.flush()
            os.kill(os.getpid(), signal.SIGSEGV) if name == 'signal' else sys.exit(255)
        if line == 'checks':
            sys.exit('==1==ERROR: AddressSanitizer\\nSUMMARY: AddressSanitizer: use-after-free a.cpp:7 in b(0x12ab)')
        if line == 'sleep':
            sys.stdout.flush()
            time.sleep(60)
        if line == 'remember':
            remembered = True
        if line == 'recall' and remembered and name != 'old':
            print('remembered: yes')
        if line == 'differs':
            print('differs: ' + name)
        if line == 'refused':
            print('does not compile: s 1,2')
        if line == 'fails':
            print('error: s 1,2')
        if line == 'forms':
            print('forms: ' + os.environ.get('RANDOM_PROGRAMS_FORMS', 'no'))
        if line == 'where':
            print('where: %%s %%s' %% (os.path.basename(sys.argv[2]), 'DISPLAY' in os.environ))
    print('lines: %%d' %% len(lines))
''' % sys.executable


class Kind:
    """Programs that are given, each as its lines in one text; all others are "one two three" """
    RUNNER = 'random-language.livecodescript'

    def __init__(self, programs):
        self.programs = programs

    def program(self, seed, number):
        return 'how', self.programs.get(number, 'one two three').split()

    @staticmethod
    def text_of(how, lines):
        return '\n'.join(lines)


@unittest.skipIf(os.name == 'nt', 'the program that stands in is a script')
class Findings(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix='test-random-programs-')
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        self.out = os.path.join(self.folder, 'findings')

    def engine(self, name):
        path = os.path.join(self.folder, name)
        if not os.path.exists(path):
            with open(path, 'w', encoding='utf-8') as f:
                f.write(ENGINE)
            os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
        return path

    def run_with(self, programs, *options, engine='engine', against=None):
        """main() with these programs among others: its status, and what it printed"""
        options = options or ('--programs', '40')
        if against:
            options += ('--against', self.engine(against))
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed), \
                mock.patch.dict(random_programs.KINDS, language=Kind(programs)):
            status = random_programs.main([self.engine(engine), '--seed', 's', '--jobs', '2', '--batch', '10',
                                           '--out', self.out] + list(options))
        return status, printed.getvalue()

    def found(self, number):
        with open(os.path.join(self.out, 'language-s-%d.txt' % number), encoding='utf-8') as f:
            return f.read()

    def test_none(self):
        status, printed = self.run_with({3: 'refused', 14: 'fails', 15: 'fails'})
        self.assertEqual(status, 0, printed)
        self.assertIn('Run seed s: programs of the kind "language"', printed)
        self.assertIn('40 programs, of which 2 had an error and 1 do not compile: 0 finding(s)\n', printed)
        self.assertFalse(os.path.exists(self.out))

    def test_a_program_that_ends_the_engine(self):
        """It is made as short as it can be, and all the others are run"""
        status, printed = self.run_with({14: 'a b c d crash e f g', 39: 'fails'})
        self.assertEqual(status, 1, printed)
        self.assertIn('40 programs, of which 1 had an error and 0 do not compile: 1 finding(s)\n', printed)
        self.assertEqual(self.found(14),
                         'exit status 255: engine: the end\n\n'
                         'Program s:14, of the kind "language" (how):\n\ncrash\n\n'
                         'What it gave:\n\nexit status 255: engine: the end\n\n'
                         'some words\n/a/path/engine: the end\n\n')

    def test_a_signal(self):
        status, printed = self.run_with({0: 'crash'}, engine='signal')
        self.assertEqual(status, 1, printed)
        self.assertTrue(self.found(0).startswith('killed by signal 11: signal: the end\n'))

    def test_the_same_end_is_one_finding(self):
        status, printed = self.run_with({14: 'a crash', 16: 'crash b', 30: 'c crash d', 31: 'x checks y'})
        self.assertEqual(status, 1, printed)
        self.assertIn(': 2 finding(s), and 2 more that look the same\n', printed)
        self.assertEqual(sorted(os.listdir(self.out)), ['language-s-14.txt', 'language-s-31.txt'])
        self.assertTrue(self.found(31).startswith('AddressSanitizer: use-after-free a.cpp:7 in b(0x)\n'))

    def test_a_program_without_end(self):
        status, printed = self.run_with({12: 'a sleep b'}, '--programs', '20', '--timeout', '1')
        self.assertEqual(status, 1, printed)
        self.assertTrue(self.found(12).startswith('does not end\n\nProgram s:12, of the kind "language" (how):\n\n'
                                                  'sleep\n'))

    def test_what_another_engine_gives(self):
        status, printed = self.run_with({12: 'a differs b', 13: 'crash', 25: 'c differs', 26: 'differs d fails'},
                                        against='old')
        self.assertEqual(status, 1, printed)
        # (The first and the second are the same program once they are as short as they can be.
        # Both engines end in the one that ends them, so that nothing is different there)
        self.assertIn(': 1 finding(s), and 2 more that look the same\n', printed)
        self.assertEqual(self.found(12),
                         'the other engine: something else\n\nProgram s:12, of the kind "language" (how):\n\n'
                         'differs\n\nWhat it gave:\n\ndiffers: engine\nlines: 1\n\n'
                         'What it gave in the other engine:\n\ndiffers: old\nlines: 1\n')

    def test_an_engine_that_ends_where_the_other_one_does_not(self):
        for new, old in ((None, None), ('x', None), (None, 'x'), ('x', 'x'), ('x', 'y')):
            with self.subTest(new=new, old=old):
                wrong = random_programs.wrong_with(random_programs.Given('', new), random_programs.Given('', old))
                self.assertEqual(wrong, {('x', None): 'x', (None, 'x'): 'the other engine: x'}.get((new, old)))

    def test_what_is_only_so_after_another_program(self):
        """That one is found, and is a part of the finding"""
        status, printed = self.run_with({11: 'recall', 12: 'a remember b', 18: 'c recall d', 21: 'recall'}, against='old')
        self.assertEqual(status, 1, printed)
        self.assertEqual(self.found(18),
                         'the other engine: something else\n\nAfter s:12, of the kind "language" (how):\n\n'
                         'remember\n\nProgram s:18, of the kind "language" (how):\n\nrecall\n\n'
                         'What it gave:\n\nremembered: yes\nlines: 1\n\n'
                         'What it gave in the other engine:\n\nlines: 1\n')

    def test_an_engine_that_does_not_start(self):
        with self.assertRaises(SystemExit) as raised:
            self.run_with({}, engine='broken')
        self.assertIn('did not start: exit status 1: no such font', str(raised.exception))

    def test_one_program(self):
        status, printed = self.run_with({5: 'fails where forms'}, '--only', 's:5')
        self.assertEqual(status, 0, printed)
        self.assertEqual(printed,
                         'Nothing is wrong\n\nProgram s:5, of the kind "language" (how):\n\nfails\nwhere\nforms\n\n'
                         'What it gave:\n\nerror: s 1,2\nwhere: random-language.livecodescript False\nforms: no\n'
                         'lines: 3\n\n')
        self.assertIn('forms: 1\n', self.run_with({5: 'forms'}, '--only', 's:5', '--forms')[1])
        self.assertEqual(self.run_with({5: 'crash'}, '--only', 's:5')[0], 1)

    def test_until_the_time_is_up(self):
        status, printed = self.run_with({}, '--minutes', '0.03')
        self.assertEqual(status, 0, printed)
        self.assertGreaterEqual(int(re.search(r'(?m)^(\d+) programs', printed).group(1)), 40)


if __name__ == '__main__':
    unittest.main()
