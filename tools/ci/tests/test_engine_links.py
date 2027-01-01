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
"""What the engine's files use of each other (tools/ci/engine_links.py): how it
reads objects, finds the files that need each other, and says that a file has
been tied to others again.

  python3 -m unittest discover -s tools/ci/tests
"""

import ast
import contextlib
import io
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import unittest.mock

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import engine_links  # noqa: E402
import engine_map  # noqa: E402

# The parts of the engine (as engine-sources.gypi names them) of which every
# file that Linux compiles needs neither the dispatcher nor the chunks
FREE_PARTS = ('Sockets', 'System')


def files(**wanted):
    """Files as read_objects gives them: a='b c' is a file that uses what b and
    c have. Each has one function, with its own name."""
    return dict((name, (set([name]), set(uses.split()))) for name, uses in wanted.items())


class Objects(unittest.TestCase):

    def test_what_an_object_has_and_needs(self):
        has, needs = engine_links.symbols('\n'.join([
            '_Z3onev T 0000000000000000 000000000000000b',
            'sSet b 0000000000000000 0000000000000004',
            'OXTset B 0000000000000000 0000000000000004',
            'kNames R 0000000000000000 0000000000000004',
            '_ZTV8OXTThing V 0000000000000000 0000000000000028',
            '_ZZN8OXTThing4sizeEvE4once V 0000000000000000 0000000000000008',
            '_ZN8OXTThing4sizeEv W 0000000000000000 0000000000000006',
            '_Z3twov U         ',
            'gdk_perhaps w         ', '']))
        self.assertEqual(has, {'_Z3onev', 'OXTset', 'kNames', '_ZTV8OXTThing'})
        self.assertEqual(needs, {'_Z3twov', 'gdk_perhaps'})

    def test_what_the_compiler_adds_is_no_link(self):
        has, needs = engine_links.symbols('__stack_chk_fail T 0 1\n')
        self.assertEqual((has, needs), (set(), set()))
        has, needs = engine_links.symbols('__stack_chk_fail U\nmalloc U\n')
        self.assertEqual((has, needs), (set(), {'malloc'}))

    def test_a_build_without_the_engine(self):
        with tempfile.TemporaryDirectory() as build:
            with self.assertRaises(engine_links.LinksError) as caught:
                engine_links.objects(build)
        self.assertIn('has kernel-language been built?', str(caught.exception))
        for folder in ('obj.target', 'obj', 'kernel-language.build'):
            self.assertIn(folder, str(caught.exception))

    def test_objects_have_the_names_of_their_sources(self):
        with tempfile.TemporaryDirectory() as build:
            folder = os.path.join(build, 'out', 'Release', 'obj.target', 'kernel', 'engine', 'src')
            os.makedirs(folder)
            for name in ('chunk.o', 'chunk.d', 'mac-core.o', 'made-by-the-build.o'):
                open(os.path.join(folder, name), 'w').close()
            found = engine_links.objects(build, ['kernel'])
        self.assertEqual(sorted(found), ['src/chunk.cpp', 'src/mac-core.mm', 'src/made-by-the-build'])
        self.assertEqual(found['src/chunk.cpp'], os.path.join(folder, 'chunk.o'))

    def test_a_file_that_moved_to_another_target(self):
        # The folder of an earlier build still has the object it had there
        for old, new in (('kernel', 'kernel-language'), ('kernel-language', 'kernel')):
            with tempfile.TemporaryDirectory() as build:
                made = {}
                for time, target in enumerate((old, new), 1000):
                    folder = os.path.join(build, 'out', 'Release', 'obj.target', target, 'engine', 'src')
                    os.makedirs(folder)
                    made[target] = os.path.join(folder, 'funcsm.o')
                    open(made[target], 'w').close()
                    os.utime(made[target], (time, time))
                self.assertEqual(engine_links.objects(build, ['kernel-language', 'kernel']),
                                 {'src/funcsm.cpp': made[new]})

    def test_the_folders_of_windows_and_the_mac(self):
        # What the build has written itself has its objects among the engine's
        for parts, ending in ((('engine', 'Release', 'obj', 'kernel'), '.obj'),
                              (('Release', 'kernel.build', 'Objects-normal', 'arm64'), '.o'),
                              (('Release', 'kernel.build', 'Objects-normal', 'x86_64'), '.o')):
            with tempfile.TemporaryDirectory() as build:
                folder = os.path.join(build, *parts)
                os.makedirs(folder)
                for name in ('chunk' + ending, 'chunk.d', 'mac-core' + ending, 'made-by-the-build' + ending):
                    open(os.path.join(folder, name), 'w').close()
                found = engine_links.objects(build, ['kernel'])
            self.assertEqual(found, {'src/chunk.cpp': os.path.join(folder, 'chunk' + ending),
                                     'src/mac-core.mm': os.path.join(folder, 'mac-core' + ending)})


def coff(sections, symbols, big=False):
    """An object as Microsoft's compiler writes one. sections: what the linker
    does when another object has the same (0: it is an ordinary section).
    symbols: (name, value, section, storage class)"""
    form, size = ('<8sIiHBB', 20) if big else ('<8sIhHBB', 18)
    entries = [('.text$mn', 0, n, 3, struct.pack('<IHHIHB', 16, 0, 0, 0, 0, select))
               for n, select in enumerate(sections, 1)] + [symbol + (b'',) for symbol in symbols]
    texts, table = b'', b''
    for name, value, section, kind, more in entries:
        name = name.encode()
        if len(name) > 8:
            name, texts = struct.pack('<II', 0, 4 + len(texts)), texts + name + b'\0'
        table += struct.pack(form, name, value, section, 0, kind, 1 if more else 0)
        table += more.ljust(size, b'\0') if more else b''
    count = len(table) // size
    heads = b''.join(struct.pack('<8sIIIIIIHHI', b'.text$mn', 0, 0, 0, 0, 0, 0, 0, 0, 0x1000 if select else 0)
                     for select in sections)
    if big:
        start = struct.pack('<HHHHI16sIIIIIII', 0, 0xffff, 2, 0x8664, 0, b'', 0, 0, 0, 0, len(sections),
                            56 + len(heads), count)
    else:
        start = struct.pack('<HHIIIHH', 0x8664, len(sections), 0, 20 + len(heads), count, 0, 0)
    return start + heads + table + struct.pack('<I', 4 + len(texts)) + texts


def macho(symbols):
    """An object as the Mac's compiler writes one: (name, kind, more, value)"""
    texts, table = b'\0', b''
    for name, kind, more, value in symbols:
        table += struct.pack('<IBBHQ', len(texts), kind, 1, more, value)
        texts += name.encode() + b'\0'
    commands = struct.pack('<II8x', 0x32, 16)  # another, before the one with the names
    at = 32 + len(commands) + 24
    commands += struct.pack('<IIIIII', 2, 24, at, len(symbols), at + len(table), len(texts))
    return struct.pack('<IIIIIIII', 0xfeedfacf, 0x100000c, 0, 1, 2, len(commands), 0, 0) + commands + table + texts


class ObjectsOfOtherSystems(unittest.TestCase):

    def test_windows(self):
        for big in (False, True):
            data = coff([0, 1, 2, 6], [
                ('one', 0, 1, 2), ('?getrealwindow@OXTStack@@SAPEAU1@XZ', 0, 2, 2),
                ('?twice@@YAHH@Z', 0, 3, 2), ('??_7Other@@6B@', 8, 4, 2), ('_ZTV5Thing', 0, 4, 2),
                ('own', 0, 1, 3), ('?OXTset@@3HA', 4, 0, 2), ('?two@@YAHXZ', 0, 0, 2), ('either', 0, 0, 105)], big)
            self.assertEqual(engine_links.coff_symbols(data), (
                {'one', '?getrealwindow@OXTStack@@SAPEAU1@XZ', '_ZTV5Thing', '?OXTset@@3HA'}, {'?two@@YAHXZ', 'either'}))

    def test_windows_code_that_only_the_linker_makes(self):
        with self.assertRaises(engine_links.LinksError):
            engine_links.coff_symbols(struct.pack('<HHHH', 0, 0xffff, 1, 0x8664) + bytes(64))

    def test_the_mac(self):
        data = macho([('_one', 0x0f, 0, 16), ('__Z3twov', 0x01, 0, 0), ('__Z5twicei', 0x0f, 0x80, 32),
                      ('__ZTV5Other', 0x0f, 0x80, 48), ('_hidden', 0x1f, 0, 64), ('_own', 0x0e, 0, 80),
                      ('_common', 0x01, 0, 4), ('chunk.cpp', 0x64, 0, 0), ('__Z5maybev', 0x01, 0x40, 0)])
        self.assertEqual(engine_links.macho_symbols(data),
                         ({'one', '_ZTV5Other', 'hidden', 'common'}, {'_Z3twov', '_Z5maybev'}))

    def test_the_system_that_objects_are_for(self):
        with tempfile.TemporaryDirectory() as folder:
            paths = {}
            for name, data in (('windows', coff([0], [])), ('windows big', coff([0], [], True)), ('mac', macho([])),
                               ('linux', b'\x7fELF\2\1\1'), ('web', b'\0asm\1'), ('none', b'hello')):
                paths[name] = os.path.join(folder, name)
                with open(paths[name], 'wb') as f:
                    f.write(data)
            for name in ('windows', 'mac', 'linux', 'web'):
                self.assertEqual(engine_links.system_of({'a': paths[name]}), name)
            # Android's are like Linux's, but for a file that Linux does not have
            self.assertEqual(engine_links.system_of({'a': paths['linux'], engine_links.ANDROID: paths['linux']}), 'android')
            self.assertTrue(os.path.exists(os.path.join(engine_links.REPO, 'engine', engine_links.ANDROID)))
            self.assertEqual(engine_links.system_of({'a': paths['windows'], 'b': paths['windows big']}), 'windows')
            for wrong in ({'a': paths['mac'], 'b': paths['windows']}, {'a': paths['none']}, {}):
                with self.assertRaises(engine_links.LinksError):
                    engine_links.system_of(wrong)
            # and an object that is cut short says so, by its name
            with open(paths['mac'], 'r+b') as f:
                f.truncate(40)
            with self.assertRaises(engine_links.LinksError) as caught:
                engine_links.read_objects({'a': paths['mac']})
            self.assertIn(paths['mac'], str(caught.exception))

    def test_the_names_of_microsofts_compiler(self):
        self.assertEqual(engine_links.readable(
            ['?getrealwindow@OXTStack@@UEAAPEAXXZ', '?two@@YAHXZ', '??_7type_info@@6B@', 'system_thing',
             '?Wait@EngineHost@inner@@UEAAHN_N@Z']),
            {'?getrealwindow@OXTStack@@UEAAPEAXXZ': 'OXTStack::getrealwindow', '?two@@YAHXZ': 'two',
             '??_7type_info@@6B@': '??_7type_info@@6B@', 'system_thing': 'system_thing',
             '?Wait@EngineHost@inner@@UEAAHN_N@Z': 'inner::EngineHost::Wait'})

    @unittest.skipUnless(shutil.which('clang++'), 'asks clang for objects of both systems')
    def test_what_a_compiler_writes(self):
        thing = 'struct Thing { virtual int one(); virtual int size(); }; '
        sources = {'a': thing + 'struct Other { virtual int size() { return 1; } }; '
                                'extern int OXTset; int two(); inline int twice(int x) { return x * 2; } '
                                'namespace { int own() { return 1; } } '
                                'int one(Other *o) { return two() + OXTset + twice(own()) + o->size(); } '
                                'int Thing::one() { Other o; return ::one(&o); } int Thing::size() { return 2; }',
                   'b': thing + 'int OXTset = 1; Thing mine; int two() { return 3; }'}
        with tempfile.TemporaryDirectory() as folder:
            # Microsoft's compiler puts the table of a class's functions into
            # every file that makes one, so that file needs them all
            for system, target, of_a, of_b in (
                    ('windows', 'x86_64-pc-windows-msvc', {'OXTset', 'two'}, {'Thing::one', 'Thing::size'}),
                    ('mac', 'x86_64-apple-macos11', {'OXTset', '_Z3twov'}, {'_ZTV5Thing'})):
                paths = {}
                for name, text in sources.items():
                    paths[name] = os.path.join(folder, '%s-%s.o' % (name, system))
                    done = subprocess.run(['clang++', '--target=' + target, '-std=c++17', '-O1', '-ffunction-sections',
                                           '-c', '-x', 'c++', '-', '-o', paths[name]], input=text.encode(),
                                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                    if done.returncode:
                        self.skipTest('this clang makes none for %s: %s' % (target, done.stdout.decode()[:200]))
                self.assertEqual(engine_links.system_of(paths), system)
                uses = engine_links.links(engine_links.read_objects(paths))
                names = engine_links.readable if system == 'windows' else (lambda found: dict((n, n) for n in found))
                self.assertEqual(set(names(uses['a']['b']).values()), of_a, system)
                self.assertEqual(set(names(uses['b']['a']).values()), of_b, system)


class Groups(unittest.TestCase):

    def test_what_nobody_has_is_no_link(self):
        uses = engine_links.links(files(a='b malloc', b=''))
        self.assertEqual(dict(uses['a']), {'b': {'b'}})
        self.assertEqual(dict(uses['b']), {})

    def test_knots(self):
        uses = engine_links.links(files(a='b', b='c', c='a d', d='', e='f', f='e', g='a e'))
        self.assertEqual(engine_links.knots(uses), [['a', 'b', 'c'], ['e', 'f'], ['d'], ['g']])

    def test_the_top_is_the_dispatcher_and_the_chunks(self):
        # The language is a larger group than what stands above the objects
        uses = engine_links.links(files(**{'src/dispatch.cpp': 'x', 'src/chunk.cpp': 'w', 'w': 'src/chunk.cpp x',
                                           'x': 'y', 'y': 'z', 'z': 'x', 'u': 'w', 'v': 'src/dispatch.cpp'}))
        groups = engine_links.knots(uses)
        self.assertEqual(groups[:2], [['x', 'y', 'z'], ['src/chunk.cpp', 'w']])
        self.assertEqual(engine_links.the_top(groups), ['src/chunk.cpp', 'src/dispatch.cpp', 'w'])
        self.assertEqual(engine_links.on_the_ground(uses, engine_links.the_top(groups)), ['x', 'y', 'z'])
        # Where neither is, it is the largest group
        self.assertEqual(engine_links.the_top([['a', 'b', 'c'], ['e', 'f'], ['g']]), ['a', 'b', 'c'])
        self.assertEqual(engine_links.the_top([['a'], ['b']]), [])

    def test_a_long_chain_is_no_deep_recursion(self):
        chain = dict(('f%05d' % n, 'f%05d' % (n + 1)) for n in range(5000))
        chain['f05000'] = 'f00000'
        self.assertEqual(len(engine_links.knots(engine_links.links(files(**chain)))[0]), 5001)

    def test_the_ground(self):
        result = engine_links.make(files(a='b', b='a c', c='d', d='', e='f', f='', g='e a', h='g'))
        self.assertEqual(result['top'], ['a', 'b'])
        # h needs nothing of the top itself, but g, which it uses, does
        self.assertEqual(result['ground'], ['c', 'd', 'e', 'f'])

    def test_what_holds_a_file(self):
        result = engine_links.make(files(a='b', b='a c', c='', g='a b c', h='g'))
        self.assertEqual(result['waiting'], [
            (1, 'a', [('b', 'b')]), (1, 'b', [('a', 'a')]), (1, 'h', [('g', 'g')]),
            (2, 'g', [('a', 'a'), ('b', 'b')])])

    def test_without_a_top_all_stand_on_the_ground(self):
        result = engine_links.make(files(a='b', b=''))
        self.assertEqual((result['top'], result['ground'], result['groups']), ([], ['a', 'b'], []))


class TheBaseline(unittest.TestCase):

    def compare(self, ground, **wanted):
        return engine_links.compare(engine_links.make(files(**wanted)), {'ground': ground})

    def test_as_it_was(self):
        self.assertEqual(self.compare(['c'], a='b', b='a c', c=''), ([], []))

    def test_a_file_that_is_tied_again(self):
        self.assertEqual(self.compare(['c'], a='b', b='a c', c='a'), ([('c', 'a', 'a')], []))

    def test_only_the_file_that_was_changed_is_named(self):
        # d and e use c, and c is what was tied
        self.assertEqual(self.compare(['c', 'd', 'e'], a='b c', b='a', c='a', d='c', e='d'),
                         ([('c', 'a', 'a')], []))

    def test_a_new_file_between(self):
        # c uses n, which is new and uses the top
        self.assertEqual(self.compare(['c'], a='b', b='a', c='n', n='a'), ([('c', 'n', 'n')], []))

    def test_a_file_that_is_gone(self):
        self.assertEqual(self.compare(['c', 'gone'], a='b', b='a c', c=''), ([], []))

    def test_a_file_that_has_come_to_the_ground(self):
        self.assertEqual(self.compare([], a='b', b='a', c=''), ([], ['c']))

    def test_every_system_has_what_linux_has(self):
        # c stands on the ground on Linux, and w does so on Windows
        baseline = {'ground': ['c'], 'windows': ['w']}
        result = engine_links.make(files(a='b', b='a', c='a', w='b'))
        self.assertEqual(engine_links.compare(result, baseline)[0], [('c', 'a', 'a')])
        self.assertEqual(engine_links.compare(result, baseline, 'mac')[0], [('c', 'a', 'a')])
        self.assertEqual(engine_links.compare(result, baseline, 'windows')[0], [('c', 'a', 'a'), ('w', 'b', 'b')])

    def test_a_file_that_stands_on_linux_only(self):
        baseline = {'ground': [], 'linux': ['c']}
        result = engine_links.make(files(a='b', b='a', c='a'))
        self.assertEqual(engine_links.compare(result, baseline)[0], [('c', 'a', 'a')])
        self.assertEqual(engine_links.compare(result, baseline, 'mac')[0], [])

    def test_the_list_is_written_again(self):
        baseline = {'ground': ['c', 'gone'], 'windows': ['w']}
        result = engine_links.make(files(a='b', b='a', c='', m=''))
        self.assertEqual(engine_links.updated(baseline, 'linux', result),
                         {'ground': ['c', 'm'], 'above': ['a', 'b'], 'groups': [['a', 'b']], 'windows': ['w']})
        baseline['groups'] = [['a', 'b', 'x']]
        self.assertEqual(engine_links.updated(baseline, 'mac', result),
                         {'ground': ['c', 'gone'], 'windows': ['w'], 'mac': ['m'], 'groups': [['a', 'b', 'x']]})
        # The Mac's own group goes in the list too, and only the Mac's build changes it
        baseline = {'ground': ['c'], 'groups': [['a', 'b']], 'together': {'windows': [['v', 'w']]}}
        result = engine_links.make(files(a='b', b='a', c='m', m='c'))
        self.assertEqual(engine_links.updated(baseline, 'mac', result),
                         dict(baseline, mac=['m'], together={'windows': [['v', 'w']], 'mac': [['c', 'm']]}))
        # What stands on Linux only stays in its own list, for as long as it stands there
        baseline = {'ground': ['c'], 'linux': ['l', 'gone']}
        result = engine_links.make(files(a='b', b='a', c='', l='', m=''))
        self.assertEqual(engine_links.updated(baseline, 'linux', result),
                         {'ground': ['c', 'm'], 'above': ['a', 'b'], 'groups': [['a', 'b']], 'linux': ['l']})

    def joined(self, groups, above='', **wanted):
        baseline = {'ground': sorted(set(wanted) - set(above.split())), 'above': above.split(), 'groups': groups}
        baseline['ground'] = [name for name in baseline['ground'] if not name.startswith('new')]
        return engine_links.joined(engine_links.make(files(**wanted)), baseline)

    def test_files_that_need_each_other_as_they_did(self):
        self.assertEqual(self.joined([['a', 'b', 'c']], a='b', b='c', c='a'), [])
        # Fewer do, which is good
        self.assertEqual(self.joined([['a', 'b', 'c']], a='b', b='a', c='a'), [])
        # A list that says nothing of them is no list of none
        result = engine_links.make(files(a='b', b='a'))
        self.assertEqual(engine_links.joined(result, {'ground': ['a', 'b']}), [])
        # The groups are those of the build for GTK 2
        self.assertEqual(len(self.joined([], a='b', b='a')), 1)
        self.assertEqual(self.joined([], a='b', b='a', **{engine_links.GTK3: ''}), [])
        self.assertTrue(os.path.exists(os.path.join(engine_links.REPO, 'engine', engine_links.GTK3)))

    def test_files_that_need_each_other_and_did_not(self):
        # A card needed no stack: s is the stack, c and d are cards and groups
        self.assertEqual(self.joined([['c', 'd']], c='d s', d='c', s='c'),
                         [(['c', 'd', 's'], [('c', 's', ['s']), ('s', 'c', ['c'])])])
        # Two links that each do it: neither is the one
        self.assertEqual(self.joined([['c', 'd']], c='d s', d='c s', s='c d'), [(['c', 'd', 's'], [])])
        # What stands above the ground is watched as well
        self.assertEqual(self.joined([], above='t u', t='u', u='t', g=''),
                         [(['t', 'u'], [('t', 'u', ['u']), ('u', 't', ['t'])])])

    def test_two_groups_that_become_one(self):
        self.assertEqual(self.joined([['a', 'b'], ['c', 'd']], a='b c', b='a', c='d', d='c a'),
                         [(['a', 'b', 'c', 'd'], [('a', 'c', ['c']), ('d', 'a', ['a'])])])

    def test_a_new_file_in_a_group(self):
        # What a file did may be in two now
        self.assertEqual(self.joined([['a', 'b']], a='new1', new1='b', b='a'), [])
        # and may not be the way by which others need each other
        self.assertEqual(self.joined([['a', 'b']], a='b new1', new1='c', b='a', c='a'),
                         [(['a', 'b', 'c', 'new1'], [('a', 'new1', ['new1']), ('c', 'a', ['a']),
                                                    ('new1', 'c', ['c'])])])

    def test_files_that_need_each_other_on_another_system(self):
        baseline = {'ground': ['a', 'b', 'c'], 'mac': ['m', 'n'], 'above': [], 'groups': [['a', 'b']],
                    'together': {'mac': [['b', 'm']]}}

        def joined(system, **wanted):
            return [group for group, _ in engine_links.joined(engine_links.make(files(**wanted)), baseline, system)]
        # As on Linux, and as it was on the Mac
        self.assertEqual(joined('mac', a='b', b='a'), [])
        self.assertEqual(joined('mac', a='', b='m', m='b'), [])
        # The Mac's file ties two of Linux's together, or one of its own with them
        self.assertEqual(joined('mac', b='m', c='b', m='c'), [['b', 'c', 'm']])
        self.assertEqual(joined('mac', a='n', n='a'), [['a', 'n']])
        # What the list has for the Mac says nothing of Windows
        self.assertEqual(joined('windows', b='w', c='b', w='c'), [['b', 'c', 'w']])

    def test_the_baseline_has_files_of_the_engine(self):
        with open(engine_links.BASELINE) as f:
            baseline = json.load(f)
        baseline.pop('next', None)
        groups = baseline.pop('groups')
        together = baseline.pop('together')
        self.assertEqual(sorted(baseline), ['above', 'android', 'ground', 'mac', 'web', 'windows'])
        self.assertGreater(len(baseline['ground']), 350)
        for system, ground in baseline.items():
            self.assertEqual(ground, sorted(set(ground)), system)
            for name in ground:
                self.assertTrue(os.path.exists(os.path.join(engine_links.REPO, 'engine', name)),
                                '%s is gone: take it from engine-links-baseline.json' % name)
            if system != 'ground':
                self.assertEqual(set(ground) & set(baseline['ground']), set(), system)
        grouped = [name for group in groups for name in group]
        self.assertEqual(len(grouped), len(set(grouped)))
        self.assertEqual(set(grouped) - set(baseline['ground']) - set(baseline['above']), set())
        for system, its in together.items():
            grouped = [name for group in its for name in group]
            self.assertEqual(len(grouped), len(set(grouped)), system)
            for name in grouped:
                self.assertTrue(os.path.exists(os.path.join(engine_links.REPO, 'engine', name)),
                                '%s is gone: take it from engine-links-baseline.json' % name)
            # What is a part of one of Linux's groups needs no place here
            self.assertEqual([group for group in its if engine_links.within(group, groups)], [], system)

    def test_what_an_object_is_made_of_stands_in_layers(self):
        # Each of these needs those before it, and none after it, however the
        # list is written again (docs/development/engine-modernization-plan.md,
        # section 7)
        with open(engine_links.BASELINE) as f:
            baseline = json.load(f)
        layers = ['scriptpt', 'object', 'control', 'field', 'image', 'graphic', 'player', 'card', 'stack', 'widget',
                  'dispatch', 'stackfile', 'chunk']
        known = set(baseline['ground']) | set(baseline['above'])
        for layer in layers:
            self.assertIn('src/%s.cpp' % layer, known)
        for group in baseline['groups']:
            here = [layer for layer in layers if 'src/%s.cpp' % layer in group]
            self.assertLess(len(here), 2, 'these need each other now: %s' % ', '.join(here))

    def test_files_programs_and_sockets_on_each_system(self):
        # What a file, a program or a socket needs of the system there, by
        # itself (docs/development/engine-modernization-plan.md, Phase 3)
        with open(engine_links.BASELINE) as f:
            baseline = json.load(f)
        for system, names in (
                ('windows', ('dskw32.cpp', 'dskw32files.cpp', 'dskw32process.cpp', 'dskw32program.cpp',
                             'dskw32registry.cpp', 'dskw32wait.cpp', 'sysw32network.cpp')),
                ('mac', ('dskmac.cpp', 'dskmacfiles.cpp', 'dskmacprocess.cpp', 'dskmacprograms.mm', 'mac-system.mm',
                         'mac-wait.mm', 'sysosxnetwork.cpp')),
                ('web', ('em-dialog.cpp', 'em-filehandle.cpp', 'em-osspec-misc.cpp', 'em-osspec-network.cpp',
                         'em-system.cpp', 'em-url.cpp'))):
            missing = set('src/' + name for name in names) - engine_links.listed(baseline, system)
            self.assertEqual(sorted(missing), [], system)

    def test_the_files_that_are_next_to_stand(self):
        with open(engine_links.BASELINE) as f:
            baseline = json.load(f)
        coming = baseline.get('next', {'files': [], 'uses': {}})
        self.assertEqual(coming['files'], sorted(coming['files']))
        self.assertEqual(sorted(set(coming['files']) & set(baseline['ground'])), [])
        for name in coming['files'] + sorted(coming['uses']):
            self.assertTrue(os.path.exists(os.path.join(engine_links.REPO, 'engine', name)),
                            '%s is gone: write engine-links-baseline.json again' % name)

    def test_whole_parts_stand_on_the_ground(self):
        # When the list is written again, a file of these parts must not
        # leave it unnoticed, and one that is new in them must be on it
        with open(engine_links.BASELINE) as f:
            ground = json.load(f)['ground']
        for part in FREE_PARTS:
            sources = [name for name, its in engine_links.parts().items()
                       if its == part and not name.endswith('.h') and engine_map.platform_of(name) in (None, 'linux')]
            # (the part is found at all: "System" has five since syslnxfs.cpp is gone)
            self.assertGreaterEqual(len(sources), 5, part)
            self.assertEqual(sorted(set(sources) - set(ground)), [],
                             'these files of "%s" need the dispatcher or the chunks, or are not on the list yet '
                             '(engine_links.py check, and then update)' % part)

    def test_the_script_language_stands_on_the_ground(self):
        # What it asks the rest of the engine goes through interfaces
        # (docs/development/script-pipeline.md, "What its files may include")
        with open(engine_links.BASELINE) as f:
            ground = json.load(f)['ground']
        # (rgb.cpp is no file by itself: colornames.cpp includes it)
        sources = [name for name in engine_links.parts()
                   if name.endswith('.cpp') and name != 'src/rgb.cpp'
                   and engine_map.LANGUAGE.match(os.path.basename(name))]
        # and all of its library, bar what Linux does not compile
        with open(os.path.join(engine_links.REPO, 'engine', 'engine-sources.gypi'), encoding='utf-8') as f:
            library = ast.literal_eval(f.read())['variables']['engine_language_source_files']
        sources += [name for name in library
                    if name.endswith('.cpp') and engine_map.platform_of(name) in (None, 'linux')]
        self.assertGreater(len(set(sources)), 50)
        self.assertEqual(sorted(set(sources) - set(ground)), [],
                         'these files of the script language need the dispatcher or the chunks, or are not on the list yet '
                         '(engine_links.py check, and then update)')

    def test_the_linux_builds_check_it(self):
        for workflow in ('build-linux.yml', 'linux-gtk3.yml'):
            with open(os.path.join(engine_links.REPO, '.github', 'workflows', workflow), encoding='utf-8') as f:
                steps = yaml.safe_load(f)['jobs']['build']['steps']
            order = [step['name'] for step in steps]
            checks = [step['name'] for step in steps if 'engine_links.py check --build ' in step.get('run', '')]
            self.assertEqual(len(checks), 1, workflow)
            self.assertGreater(order.index(checks[0]), order.index('Build'), workflow)

    def test_the_builds_of_the_other_systems_check_it(self):
        for workflow, build, before, after in (
                ('build-windows.yml', 'build-win-x86_64/livecode', 'Build (make.cmd)', 'C++ unit tests'),
                ('build-macos.yml', '_cache/mac', 'Build', 'C++ unit tests'),
                ('web.yml', 'build-emscripten/livecode', 'Build the web runtime', 'Save the runtime to the cache'),
                ('android-engine.yml', 'build-android-"$ARCH"/livecode', 'Build the engine and the externals',
                 'Upload the build logs')):
            with open(os.path.join(engine_links.REPO, '.github', 'workflows', workflow), encoding='utf-8') as f:
                jobs = yaml.safe_load(f)['jobs']
            found = [[step.get('name') for step in job['steps']] for job in jobs.values()
                     if any('engine_links.py check --build %s' % build in step.get('run', '')
                            for step in job.get('steps', []))]
            self.assertEqual(len(found), 1, workflow)
            order = found[0]
            here = order.index("What the engine's files need of each other")
            self.assertGreater(here, order.index(before), workflow)
            self.assertLess(here, order.index(after), workflow)


class TheReport(unittest.TestCase):

    def test_parts(self):
        result = engine_links.make(files(a='b', b='a c', c=''))
        part_of = {'a': 'Objects', 'b': 'Objects', 'c': 'System'}
        found = engine_links.between_parts(result, part_of)
        self.assertEqual(dict((k, dict(v)) for k, v in found.items()), {'Objects': {'System': {'c'}}})
        with unittest.mock.patch.object(engine_links, 'readable', lambda names: dict((n, n + '()') for n in names)):
            text = engine_links.markdown(result, part_of)
            self.assertIn('3 source files. 1 stand on the ground: they need neither the dispatcher nor the chunks '
                          '(`a`, `b`).', text)
            self.assertIn('- 2: `a`, `b`', text)
            self.assertIn('- **Objects**: System 1', text)
            self.assertIn('- `a` (1): `b()` of `b`', text)
            self.assertEqual(engine_links.part_report(result, part_of, 'Objects'),
                             'System: c\n    c() (b)\n')

    def test_a_part_that_there_is_not(self):
        with self.assertRaises(engine_links.LinksError) as caught:
            engine_links.part_report(engine_links.make(files(a='')), {'a': 'System'}, 'Sytem')
        self.assertIn('the parts are System', str(caught.exception))

    def test_names_as_they_are_where_nothing_can_read_them(self):
        self.assertEqual(engine_links.readable(['_Z3onev'], 'no-such-program'), {'_Z3onev': '_Z3onev'})


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('c++') and shutil.which('nm'),
                     'reads the objects of a Linux compiler')
class ABuild(unittest.TestCase):
    """The whole of it, on an engine of four files."""

    SOURCES = {
        'chunk.cpp': 'extern int OXTset; int two(); int one() { return two() + OXTset; }',
        'field.cpp': 'int one(); int ground(); int two() { return ground() ? one() : 0; }',
        'path.cpp': 'namespace { int own() { return 1; } } int ground() { return own(); }',
        'globals.cpp': 'int OXTset = 1;',
    }

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.build = folder.name
        self.baseline = os.path.join(self.build, 'baseline.json')
        patch = unittest.mock.patch.object(engine_links, 'BASELINE', self.baseline)
        patch.start()
        self.addCleanup(patch.stop)
        self.compile(self.SOURCES)

    def compile(self, sources):
        folder = os.path.join(self.build, 'out', 'Release', 'obj.target', 'kernel', 'engine', 'src')
        os.makedirs(folder, exist_ok=True)
        for name, text in sources.items():
            subprocess.run(['c++', '-c', '-x', 'c++', '-', '-o', os.path.join(folder, name[:-4] + '.o')],
                           input=text.encode(), check=True)

    def run_it(self, command, *more):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            status = engine_links.main([command] + list(more) + ['--build', self.build, '--targets', 'kernel'])
        return status, out.getvalue() + err.getvalue()

    def test_a_file_is_tied_and_freed(self):
        self.assertEqual(self.run_it('update')[0], 0)
        with open(self.baseline) as f:
            self.assertEqual(json.load(f), {'ground': ['src/globals.cpp', 'src/path.cpp'],
                                            'above': ['src/chunk.cpp', 'src/field.cpp'],
                                            'groups': [['src/chunk.cpp', 'src/field.cpp']]})
        self.assertEqual(self.run_it('check')[0], 0)
        self.compile({'path.cpp': 'int one(); int ground() { return one(); }'})
        status, said = self.run_it('check')
        self.assertEqual(status, 1, said)
        self.assertIn('path.cpp', said)
        self.assertIn('one()', said)
        # It leaves the list when that is written again, and not in silence
        status, said = self.run_it('update')
        self.assertEqual(status, 0, said)
        self.assertIn('NEW src/path.cpp stood on the ground, and uses one() of src/chunk.cpp', said)
        with open(self.baseline) as f:
            self.assertEqual(json.load(f)['ground'], ['src/globals.cpp'])
        self.compile({'path.cpp': self.SOURCES['path.cpp'], 'field.cpp': 'int two() { return 2; }'})
        status, said = self.run_it('check')
        self.assertEqual(status, 0, said)
        self.assertIn('chunk.cpp', said)

    def test_files_that_come_to_need_each_other(self):
        self.compile({'chunk.cpp': 'int one() { return 1; }'})
        self.run_it('update')
        self.assertEqual(self.run_it('check')[0], 0)
        self.compile({'path.cpp': 'int two(); int ground() { return two(); }'})
        status, said = self.run_it('check')
        self.assertEqual(status, 1, said)
        self.assertIn('NEW these files need each other, and did not: src/field.cpp, src/path.cpp\n'
                      '    perhaps because src/field.cpp uses ground() of src/path.cpp\n'
                      '    perhaps because src/path.cpp uses two() of src/field.cpp\n', said)
        status, said = self.run_it('update')
        self.assertEqual(status, 0, said)
        self.assertIn('NEW these files', said)
        self.assertEqual(self.run_it('check')[0], 0)

    @unittest.mock.patch.object(engine_links, 'TOP', ())
    def test_files_that_are_next_to_stand(self):
        self.run_it('update')
        with open(self.baseline) as f:
            baseline = json.load(f)
        baseline['next'] = {'files': ['src/chunk.cpp'], 'uses': {'src/field.cpp': ['two']}}
        with open(self.baseline, 'w') as f:
            json.dump(baseline, f)
        status, said = self.run_it('check')
        self.assertEqual(status, 0, said)
        self.assertIn('1 files are next to stand, and still use 1 functions and variables of 1 others: '
                      'src/chunk.cpp', said)

        # They must not come to use more, though the list of what stands is as it was
        field = 'int one(); int two() { return one(); } int three(int) { return 3; }'
        self.compile({'field.cpp': field,
                      'chunk.cpp': 'int two(); int three(int); int one() { return two() + three(3); }'})
        status, said = self.run_it('check')
        self.assertEqual(status, 1, said)
        self.assertIn('NEW they use three of src/field.cpp as well', said)

        # The other way it is written, and with nothing left they stand
        self.assertEqual(self.run_it('update')[0], 0)
        with open(self.baseline) as f:
            self.assertEqual(json.load(f)['next'], {'files': ['src/chunk.cpp'],
                                                    'uses': {'src/field.cpp': ['three', 'two']}})
        self.compile({'chunk.cpp': 'int one() { return 1; }'})
        status, said = self.run_it('check')
        self.assertEqual(status, 0, said)
        self.assertIn('still use 0 functions', said)
        self.assertEqual(self.run_it('update')[0], 0)
        with open(self.baseline) as f:
            self.assertNotIn('next', json.load(f))

    def test_a_class_with_virtual_functions(self):
        # Who makes an object needs the table of its functions, which is in
        # the file that has the first of them. A class that has none in any
        # file has its table wherever it is made: that is no link
        thing = 'struct Thing { %s; virtual int size(); }; '
        inline = 'struct Other { virtual int size() { return 1; } }; '
        self.compile({'path.cpp': thing % 'virtual int one()' + 'int one(); int Thing::one() { return ::one(); }'
                                  ' int Thing::size() { return 2; } int ground() { return 0; }',
                      'globals.cpp': thing % 'virtual int one()' + 'Thing thing; int OXTset = 1;',
                      'field.cpp': inline + 'Other mine; int one(); int two() { return one(); }',
                      'chunk.cpp': inline + 'Other its; int two(); int one() { return two(); }'})
        data = os.path.join(self.build, 'links.json')
        self.assertEqual(self.run_it('report', '--json', data)[0], 0)
        with open(data) as f:
            found = json.load(f)
        self.assertEqual(found['uses']['src/globals.cpp'], {'src/path.cpp': ['_ZTV5Thing']})
        self.assertEqual(found['uses']['src/field.cpp'], {'src/chunk.cpp': ['_Z3onev']})
        self.assertEqual(found['ground'], [])

    def test_the_report(self):
        data = os.path.join(self.build, 'links.json')
        status, said = self.run_it('report', '--json', data)
        self.assertEqual(status, 0, said)
        self.assertIn('4 source files. 2 stand on the ground', said)
        with open(data) as f:
            found = json.load(f)
        self.assertEqual(found['top'], ['src/chunk.cpp', 'src/field.cpp'])
        self.assertEqual(found['groups'], [['src/chunk.cpp', 'src/field.cpp']])
        self.assertEqual(found['uses']['src/chunk.cpp']['src/globals.cpp'], ['OXTset'])

    def test_no_build(self):
        status, said = self.run_it('check', '--nm', 'no-such-program')
        self.assertEqual(status, 2, said)


if __name__ == '__main__':
    unittest.main()
