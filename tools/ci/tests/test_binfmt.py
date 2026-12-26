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

"""tools/oxt/binfmt.py: what it reads of ELF and Mach-O files, on small ones
made here (make_elf, make_macho, make_universal; test_binary_compare.py has
them too).

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import struct
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import binfmt  # noqa: E402

GLOBAL, WEAK = 1, 2


class Strings(object):
    """A table of strings, each ended by a 0, that begins with an empty one."""

    def __init__(self):
        self.data = b'\0'

    def add(self, text):
        at = len(self.data)
        self.data += text.encode('utf-8') + b'\0'
        return at


def make_elf(exports=(), imports=(), needed=(), wide=True, order='<', hidden=(), soname=None, runpath=None,
             stack=6, relro=False, now=False, comments=('GCC: (Ubuntu 9.4.0-1ubuntu1~20.04.2) 9.4.0',),
             more_sections=(), section_table=True, file_type=3):
    """The bytes of an ELF file. exports: names, or (name, WEAK); hidden: names
    that it keeps to itself; imports: (library, version, name) or (library,
    version, name, WEAK), with an empty library and version for a function
    whose library the file does not say; stack: the flags of its
    PT_GNU_STACK, None for a file without one."""
    strings, headers = Strings(), 64 if wide else 52
    program = 56 if wide else 32
    body = bytearray(headers + 4 * program)     # the headers, written at the end
    sections = [('', 0, 0, 0, 0, 0)]            # (name, type, offset, size, link, info)

    def add(name, kind, data, link=0, info=0):
        while len(body) % 8:
            body.append(0)
        sections.append((name, kind, len(body), len(data), link, info))
        body.extend(data)
        return sections[-1][2]

    numbers = {}                                # (library, version) -> what .gnu.version calls it
    for entry in imports:
        if entry[1]:
            numbers.setdefault(entry[:2], len(numbers) + 2)
    symbols, versions = [(0, 0, 0, 0)], [0]
    for entry in exports:
        name, bind = entry if isinstance(entry, tuple) else (entry, GLOBAL)
        symbols.append((strings.add(name), bind << 4 | 2, 0, 7))
        versions.append(1)
    for name in hidden:
        symbols.append((strings.add(name), GLOBAL << 4 | 2, 2, 7))
        versions.append(1)
    for entry in imports:
        bind = entry[3] if len(entry) > 3 else GLOBAL
        symbols.append((strings.add(entry[2]), bind << 4 | 2, 0, 0))
        # (the highest bit says that the version is not the default one)
        versions.append(numbers[entry[:2]] | 0x8000 if entry[1] else 1)
    table = b''.join(struct.pack(order + 'IBBHQQ', name, kind, seen, where, 0, 0) if wide else
                     struct.pack(order + 'IIIBBH', name, 0, 0, kind, seen, where) for name, kind, seen, where in symbols)

    verneed, libraries = b'', []
    for library, _ in numbers:
        if library not in libraries:
            libraries.append(library)
    for i, library in enumerate(libraries):
        own = [(version, number) for (of, version), number in numbers.items() if of == library]
        entry = struct.pack(order + 'HHIII', 1, len(own), strings.add(library), 16,
                            0 if i == len(libraries) - 1 else 16 + 16 * len(own))
        for j, (version, number) in enumerate(own):
            entry += struct.pack(order + 'IHHII', 0, 0, number, strings.add(version), 0 if j == len(own) - 1 else 16)
        verneed += entry

    tags = [(1, strings.add(library)) for library in needed]
    if soname:
        tags.append((14, strings.add(soname)))
    if runpath:
        tags.append((29, strings.add(runpath)))
    if now:
        tags.append((0x6ffffffb, 1))
    strtab = add('.dynstr', 3, strings.data)
    add('.dynsym', 11, table, link=1)
    add('.gnu.version', 0x6fffffff, struct.pack(order + '%dH' % len(versions), *versions), link=2)
    if verneed:
        tags += [(0x6ffffffe, add('.gnu.version_r', 0x6ffffffe, verneed, link=1, info=len(libraries))),
                 (0x6fffffff, len(libraries))]
    tags += [(5, strtab), (10, len(strings.data)), (0, 0)]
    dynamic = b''.join(struct.pack(order + ('qQ' if wide else 'iI'), *tag) for tag in tags)
    dynamic_at = add('.dynamic', 6, dynamic, link=1)
    for name in more_sections:
        add(name, 1, b'')
    if comments:
        add('.comment', 1, b''.join(text.encode('utf-8') + b'\0' for text in comments))
    names = Strings()
    named = [names.add(section[0]) if section[0] else 0 for section in sections]
    named.append(names.add('.shstrtab'))
    add('.shstrtab', 3, names.data)

    segments = [(1, 5, 0, len(body)), (2, 6, dynamic_at, len(dynamic))]
    if stack is not None:
        segments.append((0x6474e551, stack, 0, 0))
    if relro:
        segments.append((0x6474e552, 4, 0, 0))
    for i, (kind, flags, at, size) in enumerate(segments):
        entry = (struct.pack(order + 'IIQQQQQQ', kind, flags, at, at, at, size, size, 8) if wide else
                 struct.pack(order + 'IIIIIIII', kind, at, at, at, size, size, flags, 4))
        body[headers + i * program:headers + (i + 1) * program] = entry
    while len(body) % 8:
        body.append(0)
    shoff = len(body) if section_table else 0
    if section_table:
        for name, (_, kind, at, size, link, info) in zip(named, sections):
            body += struct.pack(order + ('IIQQQQIIQQ' if wide else 'IIIIIIIIII'), name, kind, 0, 0, at, size, link,
                                info, 1, 0)
    machine = {(True, '<'): 62, (False, '<'): 3, (True, '>'): 21, (False, '>'): 20}[wide, order]
    head = b'\x7fELF' + bytes([2 if wide else 1, 1 if order == '<' else 2, 1]) + bytes(9)
    head += struct.pack(order + ('HHIQQQIHHHHHH' if wide else 'HHIIIIIHHHHHH'), file_type, machine, 1, 0, headers, shoff,
                        0, headers, program, len(segments), 64 if wide else 40, len(sections) if section_table else 0,
                        len(sections) - 1 if section_table else 0)
    body[:headers] = head
    return bytes(body)


CPUS = {'x86_64': 0x01000007, 'arm64': 0x0100000c, 'i386': 7}


def uleb(value, width=3):
    """value as a ULEB128 number of width bytes, whatever its size, so that
    its place can be counted before it is known."""
    return bytes((value >> 7 * i & 0x7f) | (0x80 if i < width - 1 else 0) for i in range(width))


def make_trie(names):
    """dyld's tree of the names that a Mach-O image exports: a branch is the
    beginning that some of them share, written once."""
    nodes = []                                  # [ends a name, [(text, number of the node)]]

    def grow(endings):
        node = ['' in endings, []]
        nodes.append(node)
        number = len(nodes) - 1
        for first in sorted(set(ending[0] for ending in endings if ending)):
            some = [ending for ending in endings if ending.startswith(first)]
            shared = os.path.commonprefix(some)
            node[1].append((shared, grow([ending[len(shared):] for ending in some])))
        return number

    def written(node, places):
        ends, branches = node
        return ((b'\4' + uleb(0, 1) + uleb(0x1000) if ends else b'\0') + bytes([len(branches)])
                + b''.join(text.encode('utf-8') + b'\0' + uleb(places[number]) for text, number in branches))

    grow(names)
    places = [0] * len(nodes)
    for i in range(1, len(nodes)):
        places[i] = places[i - 1] + len(written(nodes[i - 1], places))
    return b''.join(written(node, places) for node in nodes)


def make_macho(cpu='arm64', exports=(), imports=(), libraries=(), hidden=(), not_in_trie=(), own_name=None, rpaths=(),
               macos=(11, 0), linker=(1167, 5), segments=('__TEXT', '__DATA', '__LINKEDIT'),
               trie='LC_DYLD_EXPORTS_TRIE', pie=True, file_type=6):
    """The bytes of a Mach-O image. libraries: install names, or (name,
    WEAK); imports: (library, name) or (library, name, WEAK), with None for
    a name that is looked for in every library; hidden: names that it keeps
    to itself; trie: the load command that has the names it exports, or None
    for an old file, whose symbol table alone has them; not_in_trie: names
    that the symbol table has as it has the exported ones, and the tree has
    not."""
    wide = cpu != 'i386'
    header = 32 if wide else 28
    order = [entry[0] if isinstance(entry, tuple) else entry for entry in libraries]
    strings, symbols = Strings(), b''

    def symbol(name, kind, desc, value):
        return struct.pack('<IBBHQ' if wide else '<IBBHI', strings.add('_' + name), kind, 1 if value else 0, desc, value)

    symbols += symbol('a local one', 0x0e, 0, 0x1000) + symbol('one that the debugger reads', 0x25, 0, 0x1000)
    count = 2
    for name in hidden:
        symbols += symbol(name, 0x1f, 0, 0x1000)
        count += 1
    for name in list(exports) + list(not_in_trie):
        symbols += symbol(name, 0x0f, 0, 0x1000)
        count += 1
    for entry in imports:
        number = order.index(entry[0]) + 1 if entry[0] is not None else 0xfe
        symbols += symbol(entry[1], 0x01, number << 8 | (0x40 if len(entry) > 2 else 0), 0)
        count += 1
    tree = make_trie(['_' + name for name in exports]) if exports and trie else b''

    def padded(data):
        return data + bytes(-len(data) % 8)

    def command(kind, data):
        data = padded(data) if wide else data + bytes(-len(data) % 4)
        return struct.pack('<II', kind, 8 + len(data)) + data

    def text_command(kind, text, fields=b''):
        return command(kind, struct.pack('<I', 12 + len(fields)) + fields + text.encode('utf-8') + b'\0')

    def commands(symbols_at, strings_at, tree_at):
        out = [command(0x19 if wide else 0x1, name.encode('ascii').ljust(16, b'\0') + bytes(48 if wide else 32))
               for name in segments]
        if own_name:
            out.append(text_command(0xd, own_name, bytes(12)))
        out.append(command(0x2, struct.pack('<IIII', symbols_at, count, strings_at, len(strings.data))))
        if trie == 'LC_DYLD_EXPORTS_TRIE':
            out.append(command(0x80000033, struct.pack('<II', tree_at, len(tree))))
        elif trie:
            out.append(command(0x80000022, bytes(32) + struct.pack('<II', tree_at, len(tree))))
        if macos:
            minos = macos[0] << 16 | macos[1] << 8
            out.append(command(0x32, struct.pack('<IIII', 1, minos, minos, 1)
                               + struct.pack('<II', 3, linker[0] << 16 | linker[1] << 8)))
        for entry in libraries:
            name, kind = entry if isinstance(entry, tuple) else (entry, None)
            out.append(text_command(0x80000018 if kind == WEAK else 0xc, name, bytes(12)))
        for path in rpaths:
            out.append(text_command(0x8000001c, path))
        return out

    size = header + sum(len(one) for one in commands(0, 0, 0))
    symbols_at = size + -size % 8
    tree_at = symbols_at + len(padded(symbols))
    strings_at = tree_at + len(padded(tree))
    written = commands(symbols_at, strings_at, tree_at)
    head = struct.pack('<IiiIIII', 0xfeedfacf if wide else 0xfeedface, CPUS[cpu], 0, file_type, len(written),
                       size - header, 0x200000 if pie else 0) + (bytes(4) if wide else b'')
    return padded(head + b''.join(written)) + padded(symbols) + padded(tree) + strings.data


def make_universal(*images):
    """A universal Mach-O file: images are (cpu, bytes)."""
    at, entries, body = 4096, b'', b''
    for cpu, data in images:
        entries += struct.pack('>iiIII', CPUS[cpu], 0, at + len(body), len(data), 12)
        body += data + bytes(-len(data) % 4096)
    return (struct.pack('>II', 0xcafebabe, len(images)) + entries).ljust(at, b'\0') + body


class Read(unittest.TestCase):
    def read(self, data, names=True):
        with tempfile.TemporaryDirectory() as temp:
            path = os.path.join(temp, 'file')
            with open(path, 'wb') as f:
                f.write(data)
            return binfmt.parse(path, names=names)


class Elf(Read):
    def test_the_names(self):
        for wide in (True, False):
            for order in '<>':
                info = self.read(make_elf(
                    exports=['getXtable', ('MCStringCreate', WEAK)], hidden=['nobody_else'], wide=wide, order=order,
                    needed=['libm.so.6', 'libc.so.6', 'libX11.so.6'],
                    imports=[('libm.so.6', 'GLIBC_2.29', 'pow'), ('libc.so.6', 'GLIBC_2.4', '__stack_chk_fail'),
                             ('libc.so.6', 'GLIBC_2.17', 'secure_getenv'), ('', '', 'XOpenDisplay'),
                             ('', '', '__gmon_start__', WEAK), ('libc.so.6', 'GLIBC_2.4', 'cxa', WEAK)]))
                self.assertEqual(info.exports, {'getXtable', 'MCStringCreate'})
                self.assertEqual(info.imports, {
                    'libm.so.6': {'pow@GLIBC_2.29'}, 'libX11.so.6': set(),
                    'libc.so.6': {'__stack_chk_fail@GLIBC_2.4', 'secure_getenv@GLIBC_2.17', 'cxa@GLIBC_2.4 (weak)'},
                    '': {'XOpenDisplay', '__gmon_start__ (weak)'}})
                self.assertEqual(dict(info.floors), {'GLIBC': (2, 29)})

    def test_how_it_is_made_and_loaded(self):
        info = self.read(make_elf(soname='revdb.so', runpath='$ORIGIN:$ORIGIN/lib', more_sections=['.bss', '.project'],
                                  comments=['GCC: (Ubuntu 10.5.0-1ubuntu1~20.04) 10.5.0',
                                            'GCC: (Ubuntu 9.4.0-1ubuntu1~20.04.2) 9.4.0', 'Linker: LLD 19.1',
                                            'Ubuntu clang version 18.1.3 (1ubuntu1)']))
        self.assertEqual((info.own_name, info.rpaths), ('revdb.so', ['$ORIGIN', '$ORIGIN/lib']))
        self.assertEqual(info.sections, ['.dynstr', '.dynsym', '.gnu.version', '.dynamic', '.bss', '.project',
                                         '.comment', '.shstrtab'])
        self.assertEqual(info.made_by, ['GCC 10.5.0', 'GCC 9.4.0', 'clang 18.1.3'])
        self.assertEqual(info.marks, [])

    def test_the_marks(self):
        self.assertEqual(self.read(make_elf(relro=True, now=True)).marks, ['RELRO', 'BIND_NOW'])
        # The stack can be run as a program when the file asks for it, and
        # when it does not say
        self.assertEqual(self.read(make_elf(stack=7)).marks, ['executable stack'])
        self.assertEqual(self.read(make_elf(stack=None)).marks, ['executable stack'])

    def test_the_names_are_read_when_asked_for(self):
        info = self.read(make_elf(exports=['getXtable'], needed=['libc.so.6'], section_table=False), names=False)
        self.assertEqual((info.exports, info.needed), (set(), ['libc.so.6']))

    def test_a_file_whose_names_cannot_be_read(self):
        for data in (make_elf(exports=['getXtable'], section_table=False), make_elf(exports=['getXtable'])[:-80]):
            with self.assertRaises(binfmt.FormatError):
                self.read(data)


class MachO(Read):
    LIBRARIES = ['/usr/lib/libSystem.B.dylib', ('/System/Library/Frameworks/AVKit.framework/AVKit', WEAK)]

    def test_the_names(self):
        for cpu in CPUS:
            for trie in ('LC_DYLD_EXPORTS_TRIE', 'LC_DYLD_INFO_ONLY', None):
                info = self.read(make_macho(
                    cpu, exports=['MCStringCreate', 'MCStringCopy', 'MCString', '_ZN3icu7ToUpperE'], hidden=['nobody_else'],
                    trie=trie, libraries=self.LIBRARIES,
                    imports=[('/usr/lib/libSystem.B.dylib', 'malloc'), ('/usr/lib/libSystem.B.dylib', 'renamex_np', WEAK),
                             (None, 'found_anywhere')]))
                self.assertEqual(info.exports, {'MCStringCreate', 'MCStringCopy', 'MCString', '_ZN3icu7ToUpperE'})
                self.assertEqual(info.imports, {
                    '/usr/lib/libSystem.B.dylib': {'malloc', 'renamex_np (weak)'},
                    '/System/Library/Frameworks/AVKit.framework/AVKit (weak)': set(), '': {'found_anywhere'}})

    def test_the_tree_says_what_is_exported(self):
        # dlsym() looks there, and in the symbol table of an old file only
        for trie, names in (('LC_DYLD_EXPORTS_TRIE', {'one'}), ('LC_DYLD_INFO_ONLY', {'one'}), (None, {'one', 'two'})):
            self.assertEqual(self.read(make_macho(exports=['one'], not_in_trie=['two'], trie=trie)).exports, names)

    def test_a_program_that_exports_nothing(self):
        self.assertEqual(self.read(make_macho()).exports, set())

    def test_how_it_is_made_and_loaded(self):
        info = self.read(make_macho(own_name='@rpath/tz.dylib', rpaths=['@loader_path'], macos=(10, 15), linker=(1115, 7),
                                    segments=['__TEXT', '__PROJECT', '__LINKEDIT']))
        self.assertEqual((info.own_name, info.rpaths, dict(info.floors)),
                         ('@rpath/tz.dylib', ['@loader_path'], {'macOS': (10, 15)}))
        self.assertEqual((info.sections, info.made_by, info.marks),
                         (['__TEXT', '__PROJECT', '__LINKEDIT'], ['ld 1115.7'], ['PIE']))
        self.assertEqual(self.read(make_macho(pie=False)).marks, [])

    def test_a_universal_file(self):
        info = self.read(make_universal(('x86_64', make_macho('x86_64', exports=['one'], macos=(10, 15))),
                                        ('arm64', make_macho('arm64', exports=['one', 'two']))))
        self.assertEqual(info.archs, ['x86_64', 'arm64'])
        self.assertEqual([part.exports for part in info.slices], [{'one'}, {'one', 'two'}])
        self.assertEqual(dict(info.floors), {'macOS': (11, 0)})

    def test_a_damaged_tree_ends(self):
        # A branch that leads back to the root
        self.assertEqual(binfmt._trie_names(make_trie(['_a', '_ab']), 0, 1000), ['_a', '_ab'])
        with self.assertRaises(binfmt.FormatError):
            binfmt._trie_names(b'\0\1a\0\0', 0, 5)


if __name__ == '__main__':
    unittest.main()
