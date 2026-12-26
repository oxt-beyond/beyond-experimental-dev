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

"""The PCRE2 of thirdparty/libpcre2 answers as PCRE 8.45 did, with no build
of the engine.

  python3 -m unittest discover -s tools/ci/tests

matchText, matchChunk, replaceText and the filter command match with it,
and stacks rely on what their patterns match. thirdparty/libpcre2/ORIGIN
says what was done so that they still do.

thirdparty/pcre_answers.cpp here is linked with the library and uses it as
the engine does (engine/src/regex.cpp):

- It answers every line of tests/lcs/core/strings/_regex-patterns.txt, and
  must give the file back: what 0.2.9 gave for its patterns and texts. (The
  script test beside that file has an engine do the same.)
- It makes 2,500 patterns at random for each of 38 seeds and matches each
  with four texts. pcre2.expected holds a SHA-256 of what PCRE 8.45 gave for
  each seed. Another answer to any of the patterns fails the test; to see
  which one, run the program with the seed and with PCRE 8.45 as well.

pcre2.expected was written with

  python3 tools/ci/tests/test_pcre2.py --pin <libpcre>

where <libpcre> was the thirdparty/libpcre folder of 0.2.9 (git archive).

The compiled tests run on Linux when a C and a C++ compiler are found (less
than a minute), and are skipped elsewhere. The checks of the sources run
everywhere.
"""

import ast
import concurrent.futures
import fnmatch
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
FIXTURES = os.path.join(HERE, 'thirdparty')
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
PCRE2 = os.path.join(REPO, 'thirdparty', 'libpcre2')
PATTERNS = os.path.join(REPO, 'tests', 'lcs', 'core', 'strings', '_regex-patterns.txt')
EXPECTED = os.path.join(FIXTURES, 'pcre2.expected')
ANSWERS = os.path.join(FIXTURES, 'pcre_answers.cpp')

SEEDS = range(1, 39)
PATTERNS_PER_SEED = 2500


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def read_bytes(path):
    with open(path, 'rb') as f:
        # (a checkout on Windows has CRLF line endings)
        return f.read().replace(b'\r\n', b'\n')


def tool(*names):
    for name in names:
        path = shutil.which(name)
        if path:
            return path
    return None


CC = tool('cc', 'gcc', 'clang')
CXX = tool('c++', 'g++', 'clang++')
CAN_COMPILE = sys.platform.startswith('linux') and CC is not None and CXX is not None
WHY_NOT = 'compiles with the host compiler: Linux with a C and a C++ compiler only'


def gyp_target(folder):
    """What <folder>/<folder's name>.gyp says of the library."""
    name = os.path.basename(os.path.normpath(folder)) + '.gyp'
    target = ast.literal_eval(read(os.path.join(folder, name)))['targets'][0]
    # (PCRE 1's has it in a condition: not when a system's PCRE is used)
    return target if 'sources' in target else target['conditions'][0][1]


def build_objects(work, folder, flags):
    """Compiles the C files that the folder's .gyp file has, with its
    defines, and returns the object files' paths."""
    target = gyp_target(folder)
    command = [CC, '-c', '-w'] + flags + ['-D' + d for d in target['defines']]
    command += ['-I' + os.path.join(folder, d) for d in target['include_dirs']]
    os.makedirs(work, exist_ok=True)

    def compile_one(source):
        path = os.path.join(work, os.path.basename(source)[:-2] + '.o')
        subprocess.run(command + [os.path.join(folder, source), '-o', path], check=True)
        return path

    sources = [s for s in target['sources'] if s.endswith('.c')]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 1) as pool:
        return list(pool.map(compile_one, sources))


def build_answers(work, folder, flags=(), defines=()):
    """pcre_answers with the library of the folder."""
    flags = list(flags)
    objects = build_objects(os.path.join(work, 'objects'), folder, ['-O1'] + flags)
    program = os.path.join(work, 'pcre_answers')
    subprocess.run([CXX, '-std=c++11', '-O1', '-w'] + flags + ['-D' + d for d in defines]
                   + ['-I' + os.path.join(folder, 'include'), ANSWERS] + objects
                   + ['-o', program], check=True)
    return program


def random_answers(program, seed, count=PATTERNS_PER_SEED):
    return subprocess.run([program, 'random', str(seed), str(count)],
                          stdout=subprocess.PIPE, check=True).stdout


def random_checksums(program):
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 1) as pool:
        answers = pool.map(lambda seed: random_answers(program, seed), SEEDS)
        return {str(seed): hashlib.sha256(answer).hexdigest()
                for seed, answer in zip(SEEDS, answers)}


def calls_through_pointers(objects):
    """The functions in the object files (of an x86-64 machine, compiled
    without optimization) that call through a pointer, or call one that
    does."""
    calls = {}
    for path in objects:
        listing = subprocess.run(['objdump', '-d', '-r', '--no-show-raw-insn', path],
                                 stdout=subprocess.PIPE, check=True).stdout.decode()
        function = None
        for line in listing.split('\n'):
            start = re.match(r'[0-9a-f]+ <([^>]+)>:$', line)
            if start:
                function = start.group(1)
                calls.setdefault(function, set())
            elif re.search(r'\bcallq?\s+\*', line):
                calls[function].add('*')
            else:
                called = (re.search(r'\bcallq?\s+[0-9a-f]+ <([^>+]+)>', line)
                          or re.search(r'R_X86_64_PLT32\s+([^\s-]+)-0x4', line))
                if called:
                    calls[function].add(called.group(1))
    found = {'*'}
    while True:
        more = {f for f, called in calls.items() if f not in found and called & found}
        if not more:
            return found - {'*'}
        found |= more


class Sources(unittest.TestCase):
    """What the copy of PCRE2 is, and how it is built and used."""

    def test_the_version_is_the_origin_files(self):
        header = read(os.path.join(PCRE2, 'include', 'pcre2.h'))
        version = '%s.%s%s' % re.search(
            r'#define PCRE2_MAJOR +(\d+)\n#define PCRE2_MINOR +(\d+)\n'
            r'#define PCRE2_PRERELEASE +(\S*)\n', header).groups()
        self.assertTrue(read(os.path.join(PCRE2, 'ORIGIN'))
                        .startswith('Files in this folder are based on PCRE2 %s\n' % version))

    def test_changes_are_marked_and_in_the_patch(self):
        """Every file of the library that OXT-Beyond changed says so where it
        does, the patch holds those files and no others, and what the patch
        adds is in them: the next update finds every change."""
        marked = set()
        for folder in ('src', 'include'):
            for name in os.listdir(os.path.join(PCRE2, folder)):
                if 'OXT-Beyond' in read(os.path.join(PCRE2, folder, name)):
                    marked.add(folder + '/' + name)
        # (config.h is made by whoever builds the library, and is not in a release)
        marked.remove('src/config.h')
        patch = read(os.path.join(PCRE2, 'oxt-beyond.patch'))
        self.assertEqual(marked, set(re.findall(r'^\+\+\+ (\S+)', patch, re.M)))
        added = {}
        for line in patch.split('\n'):
            if line.startswith('+++ '):
                name = line.split()[1]
                lines = read(os.path.join(PCRE2, name)).split('\n')
            elif line.startswith('+') and line[1:].strip():
                self.assertIn(line[1:], lines, name)
                added[name] = added.get(name, 0) + 1
        self.assertEqual(set(added), marked)
        self.assertGreater(sum(added.values()), 500)

    def test_every_source_is_built(self):
        target = gyp_target(PCRE2)
        self.assertEqual(sorted(target['sources']),
                         sorted(['include/pcre2.h'] + ['src/' + name for name in
                                                      os.listdir(os.path.join(PCRE2, 'src'))]))
        for define in ('HAVE_CONFIG_H=1', 'PCRE2_CODE_UNIT_WIDTH=16', 'PCRE2_STATIC=1'):
            self.assertIn(define, target['defines'])

    def test_its_limits_are_those_of_pcre_1(self):
        """A pattern that needs more than ten million steps matches nothing,
        and more than 250 brackets in each other are an error: scripts see
        both. (A pattern may be longer than PCRE 1 allowed: LINK_SIZE.)"""
        config = dict(re.findall(r'^#define (\w+)[ \t]*(.*?)[ \t]*$',
                                 re.sub(r'/\*.*?\*/', '', read(os.path.join(PCRE2, 'src', 'config.h')),
                                        flags=re.S), re.M))
        for name, value in {'MATCH_LIMIT': '10000000', 'MATCH_LIMIT_DEPTH': 'MATCH_LIMIT',
                            'PARENS_NEST_LIMIT': '250', 'MAX_NAME_COUNT': '10000',
                            'NEWLINE_DEFAULT': '2', 'LINK_SIZE': '4'}.items():
            self.assertEqual(config.get(name), value, name)
        self.assertIn('SUPPORT_UNICODE', config)
        self.assertNotIn('SUPPORT_JIT', config)
        self.assertNotIn('BSR_ANYCRLF', config)
        self.assertNotIn('NEVER_BACKSLASH_C', config)

    def test_the_engine_uses_the_mode(self):
        """The engine compiles with the options that these tests compile
        with, and has room for as many groups."""
        engine = ' '.join(read(os.path.join(REPO, 'engine', 'src', 'regex.cpp')).split())
        answers = read(ANSWERS)
        options = 'PCRE2_EXTRA_PCRE1 | PCRE2_EXTRA_ALLOW_LOOKAROUND_BSK'
        self.assertIn('kMCRegexExtraOptions = %s;' % options, engine)
        self.assertIn('pcre2_set_compile_extra_options(s_context, %s);' % options, answers)
        self.assertEqual(
            re.search(r'#define NSUBEXP +(\d+)',
                      read(os.path.join(REPO, 'engine', 'src', 'regex.h'))).group(1),
            re.search(r'#define GROUPS +(\d+)', answers).group(1))

    def test_the_patterns_are_written_as_they_should_be(self):
        """A heading, or a pattern, a text and its answer, with no character
        that an editor or Git could change."""
        text = read(PATTERNS)
        self.assertTrue(text.startswith('-- '))
        lines = text.split('\n')
        self.assertEqual(lines.pop(), '')
        self.assertGreater(len(lines), 700)
        for line in lines:
            self.assertTrue(line.startswith('-- ') or re.fullmatch(
                r'[^\t]*\t[^\t]*\t(?:no|error|(?:(?:-|\d+-\d+)(?: (?:-|\d+-\d+))*)?\t[^\t]*)',
                line), line)
            self.assertNotRegex(line, '[\x00-\x08\x0b-\x1f\x7f-\xa0\u0300-\u036f\u2028\u2029\ufeff]')


@unittest.skipUnless(CAN_COMPILE, WHY_NOT)
class Compiled(unittest.TestCase):
    """The library, compiled as the build does, gives PCRE 8.45's answers."""

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp()
        cls.addClassCleanup(shutil.rmtree, cls.work, ignore_errors=True)
        cls.program = build_answers(os.path.join(cls.work, 'plain'), PCRE2)

    def test_the_patterns_give_what_0_2_9_gave(self):
        expected = read_bytes(PATTERNS).decode('utf-8').split('\n')
        answers = subprocess.run([self.program, 'table', PATTERNS], stdout=subprocess.PIPE,
                                 check=True).stdout.decode('utf-8').split('\n')
        self.assertEqual(len(answers), len(expected))
        self.assertEqual([a for a, e in zip(answers, expected) if a != e], [])

    def test_random_patterns_give_what_pcre_1_gave(self):
        self.assertEqual(random_checksums(self.program), json.loads(read(EXPECTED)))

    def test_no_memory_is_used_wrongly(self):
        """The patterns, and a part of the random ones, with the compiler's
        checks of memory and of undefined behaviour."""
        flags = ['-fsanitize=address,undefined', '-fno-sanitize-recover=undefined']
        probe = os.path.join(self.work, 'probe')
        with open(probe + '.cpp', 'w') as f:
            f.write('int main() { return 0; }\n')
        if (subprocess.run([CXX] + flags + [probe + '.cpp', '-o', probe], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL).returncode != 0
                or subprocess.run([probe]).returncode != 0):
            self.skipTest('the compiler has no address and undefined behaviour sanitizers')
        program = build_answers(os.path.join(self.work, 'checked'), PCRE2, flags)
        expected = json.loads(read(EXPECTED))
        self.assertEqual(subprocess.run([program, 'table', PATTERNS], stdout=subprocess.PIPE,
                                        check=True).stdout, read_bytes(PATTERNS))
        for seed in list(SEEDS)[:3]:
            self.assertEqual(hashlib.sha256(random_answers(program, seed)).hexdigest(),
                             expected[str(seed)])

    @unittest.skipUnless(platform.machine() == 'x86_64' and tool('objdump'),
                         'reads the calls of an x86-64 build with objdump')
    def test_asyncify_leaves_it_alone(self):
        """In the web engine it runs no script, but every function that calls
        through a pointer, as this library calls the one that gives it memory,
        and every one that calls such a function, is instrumented by Asyncify
        unless its name is in the list: a larger, slower engine."""
        tree = ast.parse(read(os.path.join(REPO, 'util', 'emscripten-javascriptify.py')))
        listed, = [ast.literal_eval(n.value) for n in tree.body if isinstance(n, ast.Assign)
                   and any(getattr(t, 'id', None) == 'asyncify_remove' for t in n.targets)]
        names = calls_through_pointers(
            build_objects(os.path.join(self.work, 'calls'), PCRE2, ['-O0', '-fcf-protection=none']))
        self.assertLessEqual({'pcre2_compile_16', 'pcre2_match_16', 'match'}, names)
        self.assertEqual([name for name in sorted(names)
                          if not any(fnmatch.fnmatchcase(name, p) for p in listed)], [])


def pin(folder):
    """Writes pcre2.expected from the PCRE 1 in the folder."""
    work = tempfile.mkdtemp()
    try:
        program = build_answers(work, folder, defines=['PCRE1', 'PCRE_STATIC=1'])
        with open(EXPECTED, 'w', encoding='utf-8', newline='\n') as f:
            json.dump(random_checksums(program), f, indent=1)
            f.write('\n')
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    if len(sys.argv) == 3 and sys.argv[1] == '--pin':
        pin(sys.argv[2])
    else:
        unittest.main()
