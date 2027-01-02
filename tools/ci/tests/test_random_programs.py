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
import posixpath
import random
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
import random_files  # noqa: E402
import random_language  # noqa: E402
import random_objects  # noqa: E402
import random_pictures  # noqa: E402
import random_programs  # noqa: E402

MODULES = (random_language, random_behaviors, random_files, random_pictures, random_objects)
ENGINE_SOURCE = os.path.join(CI, '..', '..', 'engine', 'src')


def table_texts(module):
    """Every text in the tables of a module that has something to be filled in"""
    maker = module.Maker
    yield from (text for texts in maker.words.values() for text in texts)
    yield from (text for tables in maker.expressions.values() for table in tables for _, text in table)
    for name in ('STATEMENTS', 'BLOCKS', 'LOOPS', 'ALL', 'ITSELF'):
        yield from (text for _, text in getattr(module, name, ()))
    for table in getattr(module, 'KINDS', {}).values():
        yield from (text for _, text in table)


class Programs(unittest.TestCase):
    def test_the_same_seed_and_number_make_the_same_program(self):
        for module in MODULES:
            with self.subTest(module.RUNNER):
                self.assertEqual(module.program('a', 7), module.program('a', 7))
                self.assertNotEqual(module.program('a', 7), module.program('a', 8))
                self.assertNotEqual(module.program('a', 7), module.program('b', 7))

    def test_the_tables_name_nothing_that_is_not_there(self):
        own = {'part', 'written part', 'script', 'own', 'opening', 'closing', 'opened', 'readable', 'writable'}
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

    def test_what_ends_a_loop_sees_into_arrays(self):
        """A text that doubles in each turn fills the memory, also where an array holds it: there is
        nothing of an array in a text that is made of the variables"""
        self.assertEqual(random_language.HELD_BACK, 'if turns(tA, tB, tC, tD, tE) > 200 then exit repeat')
        with open(os.path.join(CI, random_language.RUNNER), encoding='utf-8') as f:
            script = f.read()
        turns = re.search(r'(?ms)^function turns .*?^end turns$', script).group(0)
        self.assertIn('addWhatIsHeldBy param(i)', turns)
        held = re.search(r'(?ms)^private command addWhatIsHeldBy .*?^end addWhatIsHeldBy$', script).group(0)
        self.assertRegex(held, r'(?s)repeat for each element tElement in pValue\n.*addWhatIsHeldBy tElement\n')

    @mock.patch.object(random_language, 'DAMAGED', 0)
    def test_whether_every_loop_ends(self):
        for number in range(300):
            lines = random_language.program('loops', number)[1]
            self.assertTrue(random_language.every_loop_ends(lines), number)
            without = [line for line in lines if line.strip() != random_language.HELD_BACK]
            self.assertEqual(random_language.every_loop_ends(without), len(without) == len(lines), number)

    def test_no_line_far_away_is_written_into(self):
        """All lines before it are made then: with thousands of millions of them, a program
        seems to have no end"""
        maker, small = random_language.Maker(random.Random('far')), random_language.WORDS['small']
        places = {'part': [], 'written part': []}
        for kind, found in places.items():
            for _ in range(3000):
                found += re.findall(r'\b(?:item|line|paragraph) (?!of )(\(.*? mod 1000\)|\S+)', maker.make(kind, 1))
        self.assertTrue([place for place in places['part'] if re.match(r'\(*(\d{6}|\d+e\d)', place)])
        self.assertEqual([place for place in places['written part']
                          if place not in small and not place.endswith(' mod 1000)')], [])

        lines = ['put 1 into line 2 of tA', 'put 4294967296 into tB', 'put 1e16 into tC']
        for seed in range(1000):
            damaged = random_language.Maker(random.Random(seed)).damaged(lines)
            self.assertNotRegex('\n'.join(damaged), r'into line (4294967296|1e16)', seed)

    def test_some_are_damaged(self):
        """Most programs compile, and so they are not all that the compiler has to be given"""
        with mock.patch.object(random_language, 'DAMAGED', 0):
            whole = [random_language.program('x', number) for number in range(300)]
        changed = sum(one != random_language.program('x', number) for number, one in enumerate(whole))
        self.assertGreater(changed, 10)
        self.assertLess(changed, 60)

    def test_no_loop_loses_its_end(self):
        """The place that is changed is not in what ends a loop that has gone on too long"""
        def ends(number, damaged):
            with mock.patch.object(random_language, 'DAMAGED', damaged):
                lines = random_language.program('ends', number)[1]
            return [line.strip() for line in lines].count(random_language.HELD_BACK)
        loops = 0
        for number in range(1500):
            whole = ends(number, 0)
            loops += whole
            self.assertEqual(ends(number, 1), whole, number)
        self.assertGreater(loops, 500)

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
        for module in (random_files, random_pictures):
            with open(os.path.join(CI, module.RUNNER), encoding='utf-8') as f:
                script = f.read()
            called = set(re.findall(r'\b([a-z]+[A-Z]\w*|repeated|listed|picture|pixels)\(', ' '.join(table_texts(module))))
            self.assertGreater(len(called), 1)
            for name in called - {'numToByte', 'numToChar', 'binaryEncode'}:
                self.assertRegex(script, r'(?m)^function %s\b' % name)
            self.assertIn('if tHow is "pictures" then', script)
        self.assertEqual(random_pictures.program('how', 1)[0], 'pictures')
        self.assertNotEqual(random_files.program('how', 1)[0], 'pictures')

    def test_no_program_leaves_its_folder(self):
        """A program about files deletes and overwrites what it has a name for"""
        for name in random_files.FILES + random_files.FOLDERS:
            with self.subTest(name):
                path = re.fullmatch(r'(ownFolder\(\) & )?"([^"]+)"', name)
                self.assertFalse(path.group(2).startswith('/') and not path.group(1))
                inside = posixpath.normpath('/own/folder/' + path.group(2))
                self.assertTrue(inside.startswith('/own/folder/'), inside)
                # (Nor does one that is moved: it is the same as seen from any other folder)
                self.assertFalse(path.group(2).startswith('..'))
        # A link that leads out is a way out for every name after it, and so is the folder that
        # the names are taken in. (What a variable holds may be "..")
        for text in table_texts(random_files):
            for target in re.findall(r'(?:create alias .* to file|set the defaultFolder to) (.*)', text):
                self.assertIn(target, ('{file to link to}', '{folder}', 'ownFolder()'))
        self.assertEqual(random_files.Maker.words['file to link to'], random_files.FILES)
        self.assertEqual(random_files.Maker.words['folder'], random_files.FOLDERS)

    def test_pictures_are_whole_or_damaged_and_never_enormous(self):
        """A hundred programs have to end in a second or two. What a damaged picture says of its own
        size decides how much memory its pixels take"""
        for name, parts in random_pictures.PNGS.items():
            with self.subTest(name):
                self.assertLess(random_pictures.pixels_of(random_pictures._png_file(parts)), 200)
        for name, data in random_pictures.OTHERS.items():
            with self.subTest(name):
                self.assertLess(random_pictures.pixels_of(data), 100000)
        whole = {random_pictures._png_file(parts) for parts in random_pictures.PNGS.values()}
        whole.update(random_pictures.OTHERS.values())
        chance = random.Random('pictures')
        made = [random_pictures.picture(chance) for _ in range(3000)]
        self.assertTrue(all(data in whole or random_pictures.pixels_of(data) <= random_pictures.MOST_PIXELS for data in made))
        kept = sum(data in whole for data in made) / len(made)
        self.assertGreater(kept, .25)
        self.assertLess(kept, .45)

    def test_what_a_picture_says_of_its_size(self):
        for start, pixels in ((b'\x89PNG\r\n\x1a\n' + bytes(8) + b'\0\1\0\0\0\0\0\3', 196608),
                              (b'GIF89a\5\0\4\0\0\0\0;', 20),
                              # (two frames, and the second is larger than the whole)
                              (b'GIF89a\5\0\4\0\0\0\0' + b'!\xf9\4\0\0\0\0\0' + b',' + bytes(4) + b'\2\0\2\0\0\2\1\0\0'
                               + b',' + bytes(4) + b'\xff\xff\2\0\0\2\0;', 3 * 131070),
                              (b'\xff\xd8\xff\xc4\0\x08\xff\xff\xff\xff\0\0\xff\xc2\0\x0b\x08\0\x09\0\x11', 153),
                              (b'BM' + bytes(16) + b'\x10\0\0\0\xfe\xff\xff\xff', 32), (b'P5\n300 200\n255\n', 76500),
                              (b'/* XPM */\nstatic char *a[] = {\n"70000 2 2 1",', 140000), (b'%!PS 99999 99999', 0)):
            with self.subTest(start[:4]):
                self.assertEqual(random_pictures.pixels_of(start), pixels)
                # (Cut off anywhere, it is no error)
                for at in range(len(start)):
                    random_pictures.pixels_of(start[:at])

    def test_most_files_are_open_for_what_is_done_with_them(self):
        """Else most statements would only tell that the file is not open"""
        fits = {'read from': random_files.READABLE, 'write': random_files.WRITABLE}
        good = {what: [] for what in fits}
        for number in range(1000):
            open_ = []
            for line in random_files.program('open', number)[1]:
                opened = re.match(r'open file (.*?)(?: for (.*))?$', line)
                if opened:
                    open_.append((opened.group(1), (opened.group(2) or 'update').split()[-1]))
                closed = re.match(r'close file (.*)$', line)
                if closed:
                    open_ = [one for one in open_ if one[0] != closed.group(1)]
                used = re.match(r'(read from|write)\b.*?file (ownFolder\(\) & "/f1"|tV|"[^"]*")(?: |$)', line)
                if used:
                    good[used.group(1)].append(any(name == used.group(2) and mode in fits[used.group(1)]
                                                   for name, mode in open_))
        for what, all_ in good.items():
            self.assertGreater(len(all_), 1000, what)
            self.assertGreater(sum(all_) / len(all_), .6, what)
            self.assertLess(sum(all_) / len(all_), .95, what)

    def test_the_objects_that_the_statements_name(self):
        """The script makes them, or another statement does"""
        with open(os.path.join(CI, random_objects.RUNNER), encoding='utf-8') as f:
            script = f.read()
        made = {('button', name) for name in
                re.search(r'repeat for each item tName in "(Popup,[^"]*)"', script).group(1).split(',')}
        made |= set(re.findall(r'(?m)^ *create (\w+) "([^"]+)"', script))
        named = set()
        for text in table_texts(random_objects):
            made |= set(re.findall(r"create (\w+) '([^']+)'", text))
            named |= set(re.findall(r"(\w+) '([^']+)'(?= of| as|\||$)", text))
        kinds = {'background': 'group', 'bg': 'group'}
        for kind, name in sorted(named):
            if kind in ('button', 'field', 'image', 'graphic', 'scrollbar', 'group', 'background', 'stack'):
                with self.subTest(kind=kind, name=name):
                    self.assertIn((kinds.get(kind, kind), name), made)
        self.assertGreater(len(named), 20)

    def test_each_kind_of_program_about_objects(self):
        """All are made, and each statement of their tables is in one of them"""
        seen = {how: set() for how in random_objects.KINDS}
        for number in range(6000):
            how, lines = random_objects.program('kinds', number)
            seen[how].update(line.split("'")[0].split(' ')[0] for line in lines)
        for how, table in random_objects.KINDS.items():
            for _, text in table:
                first = text.split("'")[0].split(' ')[0]
                if not first.startswith('{'):
                    self.assertIn(first, seen[how], text)

    def test_what_objects_do_in_the_middle(self):
        """A handler is for a message that the engine sends, and only handlers name their object. What
        is done during a statement, or later, is there"""
        with open(os.path.join(ENGINE_SOURCE, 'oxtstring.cpp'), encoding='utf-8') as f:
            messages = set(re.findall(r'\{ "(\w+)", &OXTM_\w+ \}', f.read()))
        # (The engine puts these together, in OXTControl::newmessage)
        messages |= {'new' + kind for kind in ('Button', 'Field', 'Graphic', 'Group', 'Image')}
        handlers = during = 0
        for number in range(3000):
            lines = random_objects.program('middle', number)[1]
            there = {line.split(':')[0] for line in lines if line.startswith('during ')}
            self.assertEqual(there, {'during %d' % (i + 1) for i in range(len(there))})
            for line in lines:
                handler = re.match(r"(?:when|passing) (\w+) in [^:]+: (?=.)", line)
                if handler:
                    handlers += 1
                    self.assertIn(handler.group(1), messages)
                else:
                    self.assertNotIn('itself', line)
                for one in re.findall(r'\bduring\((\d+), |\blater (\d+)', line):
                    during += 1
                    self.assertIn('during ' + ''.join(one), there, line)
        self.assertGreater(handlers, 5000)
        self.assertGreater(during, 1000)


# It takes the lines of a program one by one, and a few of them do what their name says
ENGINE = '''#!%s
import os, signal, sys, time
name = os.path.basename(sys.argv[0])
assert ('DISPLAY' in os.environ) == (sys.argv[1] != '-ui')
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
        if line == 'folder':
            print('folder: ' + os.getcwd())
        if line == 'where':
            print('where: %%s %%s' %% (os.path.basename(sys.argv[-1]), os.environ.get('DISPLAY')))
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
    def every_loop_ends(lines):
        return 'loop' not in lines or 'held' in lines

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

    def test_a_loop_keeps_what_ends_it(self):
        """Without it, a loop that goes on for ever would be taken for what was found"""
        with mock.patch.object(random_programs.Finding, 'still',
                               lambda self, kind, before, program, args: 'loop' in program[2]):
            status, printed = self.run_with({12: 'a loop held b crash c'})
        self.assertEqual(status, 1, printed)
        self.assertIn('(how):\n\nloop\nheld\n\n', self.found(12))

    def test_what_is_found_is_told_at_once(self):
        """The time of a workflow's step can be up before it is made shorter"""
        told = []

        def shorten(*_):
            told.append(sys.stdout.getvalue())
            return True
        with mock.patch.object(random_programs.Finding, 'shorten', shorten):
            self.run_with({14: 'a crash b'})
        self.assertEqual(told, ['Run seed s: programs of the kind "language"\n'
                                'Found in s:14: exit status 255: engine: the end\n'])

    def test_it_is_not_made_shorter_for_ever(self):
        status, printed = self.run_with({14: 'a b crash c d'}, '--programs', '20', '--shorten-minutes', '0')
        self.assertEqual(status, 1, printed)
        self.assertIn('(how):\n\na\nb\ncrash\nc\nd\n', self.found(14))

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

    def test_the_name_of_the_folder_is_no_difference(self):
        """Each start of an engine has one of its own, and a program can write it"""
        status, printed = self.run_with({12: 'a folder b'}, against='old')
        self.assertEqual(status, 0, printed)
        self.assertRegex(self.run_with({5: 'folder'}, '--only', 's:5')[1], r'\nfolder: \S+/random-programs\n')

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
                         'What it gave:\n\nerror: s 1,2\nwhere: random-language.livecodescript None\nforms: no\n'
                         'lines: 3\n\n')
        self.assertIn('forms: 1\n', self.run_with({5: 'forms'}, '--only', 's:5', '--forms')[1])
        self.assertEqual(self.run_with({5: 'crash'}, '--only', 's:5')[0], 1)

    def test_with_windows(self):
        """Each start of the engine has a screen of its own"""
        screens = []

        class Screen:
            def __enter__(self):
                screens.append('open')
                return ':%d' % (70 + len(screens))

            def __exit__(self, *_):
                screens.append('closed')

        with mock.patch.object(random_programs.run_engine_tests, 'Screen', Screen):
            status, printed = self.run_with({5: 'where'}, '--only', 's:5', '--xvfb')
        self.assertEqual(status, 0, printed)
        self.assertIn('\nwhere: random-language.livecodescript :71\n', printed)
        self.assertEqual(screens, ['open', 'closed'])

    def test_until_the_time_is_up(self):
        status, printed = self.run_with({}, '--minutes', '0.03')
        self.assertEqual(status, 0, printed)
        self.assertGreaterEqual(int(re.search(r'(?m)^(\d+) programs', printed).group(1)), 40)


if __name__ == '__main__':
    unittest.main()
