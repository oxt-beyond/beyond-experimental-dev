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

"""tools/ci/binary_compare.py: what two builds export and need, compared, on
small PE files made here and the ELF and Mach-O files of test_binfmt.py; and
what tools/oxt/xtalk_extensions.py reads of a PE file's headers for it
(pe_info).

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import struct
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import binary_compare  # noqa: E402
import xtalk_extensions  # noqa: E402
from test_binfmt import WEAK, make_elf, make_macho, make_universal  # noqa: E402

RVA = 0x1000      # where the one section is loaded
RAW = 0x400       # where it is in the file


def make_pe(exports=(), imports=(), wide=True, linker=(14, 44), system=(6, 0), dll_flags=0x160, file_flags=0x2022,
            timestamp=0x60000000, cet=False, safe_seh=False, more_sections=()):
    """The bytes of a PE file with one section, which holds the tables, and
    empty ones named more_sections after it."""
    body = bytearray()

    def add(data):
        while len(body) % 8:
            body.append(0)
        where = RVA + len(body)
        body.extend(data)
        return where

    directories = [(0, 0)] * 16
    if exports:
        names = [add(n.encode('ascii') + b'\0') for n in sorted(exports)]
        table = add(struct.pack('<%dI' % len(names), *names))
        entry = struct.pack('<IIHHIIIIIII', 0, 0, 0, 0, 0, 1, len(names), len(names), 0, table, 0)
        directories[0] = (add(entry), len(entry))
    if imports:
        entries = b''
        for dll, functions in imports:
            thunks = []
            for f in functions:
                if f.startswith('#'):
                    thunks.append((1 << (63 if wide else 31)) | int(f[1:]))
                else:
                    thunks.append(add(b'\0\0' + f.encode('ascii') + b'\0'))
            lookup = add(struct.pack('<%d%s' % (len(thunks) + 1, 'Q' if wide else 'I'), *(thunks + [0])))
            entries += struct.pack('<IIIII', lookup, 0, 0, add(dll.encode('ascii') + b'\0'), lookup)
        directories[1] = (add(entries + b'\0' * 20), len(entries) + 20)
    if cet:
        value = add(struct.pack('<I', 1))
        entry = struct.pack('<IIHHIIII', 0, 0, 0, 0, 20, 4, value, value - RVA + RAW)
        directories[6] = (add(entry), len(entry))
    if safe_seh:
        config = bytearray(72)
        struct.pack_into('<I', config, 0, 72)
        struct.pack_into('<II', config, 64, 0x401000, 3)
        directories[10] = (add(config), 72)
    optional = bytearray(240 if wide else 224)
    struct.pack_into('<HBB', optional, 0, 0x20b if wide else 0x10b, *linker)
    struct.pack_into('<HH', optional, 48, *system)
    struct.pack_into('<H', optional, 70, dll_flags)
    start = 112 if wide else 96
    struct.pack_into('<I', optional, start - 4, 16)
    for i, entry in enumerate(directories):
        struct.pack_into('<II', optional, start + 8 * i, *entry)
    head = bytearray(b'MZ'.ljust(0x3c, b'\0') + struct.pack('<I', 0x40))
    head += b'PE\0\0' + struct.pack('<HHIIIHH', 0x8664 if wide else 0x14c, 1 + len(more_sections), timestamp, 0, 0,
                                    len(optional), file_flags)
    head += optional
    head += b'.rdata'.ljust(8, b'\0') + struct.pack('<IIIIIIHHI', len(body), RVA, len(body), RAW, 0, 0, 0, 0, 0x40000040)
    for i, name in enumerate(more_sections):
        head += name.encode('ascii').ljust(8, b'\0') + struct.pack('<IIIIIIHHI', 0, 0x100000 * (i + 1), 0, 0, 0, 0, 0, 0,
                                                                   0x40000040)
    return bytes(head.ljust(RAW, b'\0') + body)


class Headers(unittest.TestCase):
    def test_what_is_read(self):
        info = xtalk_extensions.pe_info(make_pe(
            exports=['getXtable'], imports=[('KERNEL32.dll', ['Sleep', '#12'])], linker=(14, 16), system=(6, 0),
            timestamp=1627562735))
        self.assertEqual(info.exports, {'getXtable'})
        self.assertEqual(dict(info.imports), {'KERNEL32.dll': ['Sleep', '#12']})
        self.assertEqual((info.linker, info.system, info.timestamp), ((14, 16), (6, 0), 1627562735))
        self.assertEqual(info.flags, ['large addresses', 'high-entropy ASLR', 'ASLR', 'DEP'])
        self.assertEqual(info.sections, ['.rdata'])

    def test_a_32_bit_file(self):
        info = xtalk_extensions.pe_info(make_pe(exports=['a', 'b'], imports=[('user32.dll', ['#7'])], wide=False,
                                                dll_flags=0x100, file_flags=0x2102, safe_seh=True))
        self.assertEqual(info.machine, 0x14c)
        self.assertEqual(info.exports, {'a', 'b'})
        self.assertEqual(dict(info.imports), {'user32.dll': ['#7']})
        self.assertEqual(info.flags, ['DEP', 'SafeSEH'])

    def test_the_cet_mark_is_in_the_debug_entries(self):
        self.assertIn('CET', xtalk_extensions.pe_info(make_pe(cet=True)).flags)
        self.assertNotIn('CET', xtalk_extensions.pe_info(make_pe()).flags)


class Reports(unittest.TestCase):
    """The report on two folders, and the exit status."""

    def compare(self, before, after, *options):
        with tempfile.TemporaryDirectory() as temp:
            for side, files in (('before', before), ('after', after)):
                for name, data in files.items():
                    path = os.path.join(temp, side, name)
                    os.makedirs(os.path.dirname(path), exist_ok=True)
                    with open(path, 'wb') as f:
                        f.write(data)
            out = io.StringIO()
            env = dict(os.environ)
            env.pop('GITHUB_STEP_SUMMARY', None)
            with mock.patch.dict(os.environ, env, clear=True), contextlib.redirect_stdout(out):
                code = binary_compare.main(['--before', os.path.join(temp, 'before'),
                                            '--after', os.path.join(temp, 'after')] + list(options))
            return code, out.getvalue()


class Compared(Reports):
    def test_the_same_files(self):
        files = {'engine.exe': make_pe(['MCStringCreate'], [('kernel32.dll', ['Sleep'])]), 'notes.txt': b'text'}
        code, text = self.compare(files, files, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        self.assertIn('1 programs and libraries in both, 1 exported names.', text)
        self.assertIn('Nothing they export, need or ask for differs.', text)

    def test_a_name_that_is_gone_fails_when_asked(self):
        before = {'engine.exe': make_pe(['MCStringCreate', 'MCStringCopy'])}
        after = {'engine.exe': make_pe(['MCStringCreate', 'MCStringNew'])}
        code, text = self.compare(before, after)
        self.assertEqual(code, 0)
        self.assertIn('- **engine.exe**\n  - no longer exports 1: `MCStringCopy`\n  - exports 1 more: `MCStringNew`', text)
        self.assertIn('**A file or an exported name is gone: what was made to use it no longer works.**\n\n'
                      '- **engine.exe**: `MCStringCopy`\n', text)
        self.assertEqual(self.compare(before, after, '--fail-on-missing')[0], 1)

    def test_a_new_name_is_no_failure(self):
        code, text = self.compare({'a.dll': make_pe(['one'])}, {'a.dll': make_pe(['one', 'two'])}, '--fail-on-missing')
        self.assertEqual(code, 0)
        self.assertIn('exports 1 more: `two`', text)

    def test_a_file_that_is_gone_or_new(self):
        code, text = self.compare({'a.dll': make_pe(['one']), 'x/b.dll': make_pe()},
                                  {'a.dll': make_pe(['one']), 'c.dll': make_pe()}, '--fail-on-missing')
        self.assertEqual(code, 1)
        self.assertIn('- **x/b.dll** is gone', text)
        self.assertIn('- **c.dll** is new', text)

    def test_what_was_removed_on_purpose_does_not_fail(self):
        before = {'engine.exe': make_pe(['MCTextCellGetX', 'MCTextCellGetY', 'MCStringCopy']), 'old.dll': make_pe()}
        after = {'engine.exe': make_pe(['MCStringCopy'])}
        with tempfile.TemporaryDirectory() as temp:
            listed = os.path.join(temp, 'removed.txt')
            for text, expected in (('# nothing\n', 1), ('MCTextCell*  # never made\nold.dll\n', 0),
                                   ('MCTextCellGetX\nold.dll\n', 1), ('MCTextCell*\n', 1)):
                with open(listed, 'w', encoding='utf-8') as f:
                    f.write(text)
                code, printed = self.compare(before, after, '--fail-on-missing', '--removed', listed)
                self.assertEqual(code, expected, text)
                # It is reported all the same
                self.assertIn('no longer exports 2: `MCTextCellGetX`, `MCTextCellGetY`', printed)
                self.assertIn('- **old.dll** is gone', printed)
                self.assertEqual('is gone: what was made' in printed, expected == 1)
        self.assertEqual(self.compare(before, after, '--removed', listed)[0], 2)

    def test_chromiums_own_files_do_not_count(self):
        before = {'Externals/CEF/libcef.dll': make_pe(['cef_one', 'cef_two']), 'Externals/CEF/vulkan-1.dll': make_pe()}
        after = {'Externals/CEF/libcef.dll': make_pe(['cef_two'])}
        code, text = self.compare(before, after, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        self.assertIn('no longer exports 1: `cef_one`', text)
        self.assertIn('- **Externals/CEF/vulkan-1.dll** is gone', text)
        # The part of the browser that is built here does
        self.assertEqual(self.compare({'Externals/CEF/libbrowser-cef.dll': make_pe(['MCBrowserFactoryCreate'])},
                                      {'Externals/CEF/libbrowser-cef.dll': make_pe()}, '--fail-on-missing')[0], 1)

    def test_what_it_needs_of_windows(self):
        before = {'a.dll': make_pe(['one'], [('KERNEL32.dll', ['Sleep', 'Beep']), ('user32.dll', ['GetDC'])])}
        after = {'a.dll': make_pe(['one'], [('kernel32.dll', ['Sleep', 'WakeAll']), ('bcrypt.dll', ['Random'])],
                                  system=(10, 0))}
        code, text = self.compare(before, after, '--fail-on-missing')
        self.assertEqual(code, 0)
        for line in ('needs bcrypt.dll, which it did not: `Random`', 'calls 1 more of kernel32.dll: `WakeAll`',
                     'calls 1 fewer of kernel32.dll: `Beep`', 'no longer needs user32.dll',
                     'says it needs Windows 10.0, before 6.0'):
            self.assertIn('  - ' + line, text)

    def test_how_it_asks_to_be_loaded(self):
        code, text = self.compare({'a.dll': make_pe(['one'], dll_flags=0x100)},
                                  {'a.dll': make_pe(['one'], dll_flags=0x40, cet=True)})
        self.assertIn('is no longer marked: DEP', text)
        self.assertIn('is now marked: ASLR', text)
        self.assertIn('is now marked: CET', text)

    def test_its_sections_and_their_order(self):
        before = {'standalone.exe': make_pe(more_sections=['.project', '.rsrc'])}
        self.assertNotIn('sections', self.compare(before, before)[1])
        code, text = self.compare(before, {'standalone.exe': make_pe(more_sections=['.project', '_RDATA', '.rsrc'])})
        self.assertIn('  - its sections are .rdata .project _RDATA .rsrc, before .rdata .project .rsrc', text)
        self.assertEqual(self.compare(before, {'standalone.exe': make_pe(more_sections=['.rsrc', '.project'])})[1]
                         .count('its sections are'), 1)

    def test_a_new_compiler_is_told_once_and_a_shared_change_once(self):
        def build(linker, functions):
            return dict((n, make_pe(['one'], [('kernel32.dll', functions)], linker=linker)) for n in ('a.dll', 'b.dll'))
        code, text = self.compare(build((14, 16), ['Sleep']), build((14, 44), ['Sleep', 'FlsAlloc']))
        self.assertIn('- **a.dll, b.dll**\n  - calls 1 more of kernel32.dll: `FlsAlloc`\n', text)
        self.assertEqual(text.count('FlsAlloc'), 1)
        self.assertIn('- 2 files made by linker 14.44, before by linker 14.16', text)

    def test_a_long_list_of_names_is_cut(self):
        self.assertEqual(binary_compare.names_text(['n%02d' % i for i in range(14)]).count('`'), 24)
        self.assertTrue(binary_compare.names_text(['n%02d' % i for i in range(14)]).endswith(' and 2 more'))

    def test_what_cannot_be_compared(self):
        code, text = self.compare({'a.dll': make_pe()}, {'notes.txt': b'no programs'})
        self.assertEqual(code, 2)
        self.assertIn('no program or library in', text)
        code, text = self.compare({'a.dll': make_pe()}, {'a.dll': b'MZ and nothing else'})
        self.assertEqual(code, 2)
        self.assertIn('not a valid PE image', text)


class LinuxAndMac(Reports):
    def test_the_same_files(self):
        files = {'standalone-community': make_elf(['MCStringCreate', '_edata']), 'revdb.so': make_elf(['getXtable']),
                 'tz.dylib': make_universal(('x86_64', make_macho('x86_64', ['mktime_tz'])),
                                            ('arm64', make_macho('arm64', ['mktime_tz']))), 'notes.txt': b'text'}
        code, text = self.compare(files, files, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        # (the Mac file is one, with the names of two processors)
        self.assertIn('3 programs and libraries in both, 5 exported names.', text)
        self.assertIn('Nothing they export, need or ask for differs.', text)

    def test_a_name_that_is_gone_fails(self):
        for before, after, name in (
                (make_elf(['MCStringCreate', 'MCStringCopy']), make_elf(['MCStringCreate']), 'engine'),
                # A name that it keeps to itself is one that nobody finds
                (make_elf(['MCStringCreate', 'MCStringCopy']), make_elf(['MCStringCreate'], hidden=['MCStringCopy']),
                 'engine'),
                (make_macho('arm64', ['MCStringCreate', 'MCStringCopy']), make_macho('arm64', ['MCStringCreate']),
                 'engine (arm64)')):
            code, text = self.compare({'engine': before}, {'engine': after}, '--fail-on-missing')
            self.assertEqual(code, 1, text)
            self.assertIn('- **%s**\n  - no longer exports 1: `MCStringCopy`\n' % name, text)

    def test_the_compilers_own_names_do_not_count(self):
        before = ['MCStringCreate', '_ZNSt6vectorIiSaIiEED1Ev', '__cxa_throw', '_edata']
        for make, name in ((make_elf, 'engine'), (lambda names: make_macho('arm64', names), 'engine (arm64)')):
            code, text = self.compare({'engine': make(before)}, {'engine': make(['MCStringCreate'])}, '--fail-on-missing')
            self.assertEqual(code, 0, text)
            self.assertIn('- **%s**\n  - no longer exports 3: `_ZNSt6vectorIiSaIiEED1Ev`, `__cxa_throw`, `_edata`' % name,
                          text)
        # On Windows only what is meant for others is exported
        code, text = self.compare({'a.dll': make_pe(['_one@4'])}, {'a.dll': make_pe(['two'])}, '--fail-on-missing')
        self.assertEqual(code, 1, text)

    def test_a_new_version_of_icu(self):
        icu = ['u_toupper_78', 'icudt78_dat']
        after = {'engine': make_elf(['MCStringCreate', 'u_toupper_79', 'icudt79_dat'])}
        code, text = self.compare({'engine': make_elf(['MCStringCreate'] + icu)}, after, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        self.assertIn('no longer exports 2: `icudt78_dat`, `u_toupper_78`', text)
        # Other names that end in a number, and the same ones without ICU
        for names in (icu + ['EVP_rc4_40'], ['u_toupper_78']):
            code, text = self.compare({'engine': make_elf(['MCStringCreate'] + names)}, after, '--fail-on-missing')
            self.assertEqual(code, 1, text)
            # The one name that counts, not only among all that are gone
            self.assertIn('no longer works.**\n\n- **engine**: `%s`\n' % names[-1], text)

    def test_a_mac_program_that_one_processor_no_longer_runs(self):
        both = make_universal(('x86_64', make_macho('x86_64', ['one'])), ('arm64', make_macho('arm64', ['one'])))
        code, text = self.compare({'x.app/x': both}, {'x.app/x': make_macho('arm64', ['one'])}, '--fail-on-missing')
        self.assertEqual(code, 1, text)
        self.assertIn('- **x.app/x (x86_64)** is gone', text)
        self.assertTrue(text.rstrip().endswith('no longer works.**\n\n- **x.app/x (x86_64)**'), text)
        self.assertIn('1 programs and libraries in both, 1 exported names.', text)
        # On purpose: the list has the file's own name
        with tempfile.TemporaryDirectory() as temp:
            listed = os.path.join(temp, 'removed.txt')
            with open(listed, 'w', encoding='utf-8') as f:
                f.write('x  # no longer made for Intel\n')
            self.assertEqual(self.compare({'x.app/x': both}, {'x.app/x': make_macho('arm64', ['one'])},
                                          '--fail-on-missing', '--removed', listed)[0], 0)

    def test_one_processor_of_a_release_for_two(self):
        both = make_universal(('x86_64', make_macho('x86_64', ['one', 'two'])), ('arm64', make_macho('arm64', ['one'])))
        thin = {'x.app/x': make_macho('arm64', ['one'])}
        code, text = self.compare({'x.app/x': both}, thin, '--fail-on-missing', '--processor', 'arm64')
        self.assertEqual(code, 0, text)
        self.assertIn('Nothing they export, need or ask for differs.', text)
        code, text = self.compare({'x.app/x': both}, thin, '--fail-on-missing', '--processor', 'x86_64')
        self.assertEqual(code, 2, text)

    def test_a_runtime_for_standalones(self):
        engine, driver = make_elf(['one', 'two']), make_elf(['start'])
        before = {'Linux/x86-32/Standalone': engine, 'Linux/x86-32/Externals/Database Drivers/dbx.so': driver}
        after = {'standalone-community': engine, 'dbx.so': driver, 'LiveCode-Community': engine}
        code, text = self.compare(before, after, '--fail-on-missing', '--runtime')
        self.assertEqual(code, 0, text)
        self.assertIn('2 programs and libraries in both, 3 exported names.', text)
        self.assertIn('Nothing they export, need or ask for differs.', text)
        # Without the option they are other files
        self.assertEqual(self.compare(before, after, '--fail-on-missing')[0], 1)

        code, text = self.compare(before, dict(after, **{'dbx.so': make_elf(['stop'])}), '--fail-on-missing', '--runtime')
        self.assertEqual(code, 1)
        self.assertIn('- **dbx.so**\n  - no longer exports 1: `start`\n', text)
        code, text = self.compare(before, {'dbx.so': driver}, '--fail-on-missing', '--runtime')
        self.assertEqual(code, 1)
        self.assertIn('- **standalone-community** is gone', text)

        # A build has some files twice
        code, text = self.compare(before, dict(after, **{'Externals/dbx.so': driver}), '--fail-on-missing', '--runtime')
        self.assertEqual(code, 0, text)
        code, text = self.compare(before, dict(after, **{'Externals/dbx.so': engine}), '--fail-on-missing', '--runtime')
        self.assertEqual(code, 2)
        self.assertIn('are named dbx.so and differ', text)

    def test_a_windows_runtime(self):
        before = {'Windows/x86-32/Standalone': make_pe(['one'])}
        code, text = self.compare(before, {'standalone-community.exe': make_pe(['one'])}, '--fail-on-missing', '--runtime')
        self.assertEqual(code, 0, text)

    def test_what_a_linux_file_needs(self):
        libc = 'libc.so.6'
        before = make_elf(['one'], [(libc, 'GLIBC_2.29', 'pow'), (libc, 'GLIBC_2.2.5', 'free'), ('', '', 'XFree')],
                          needed=[libc, 'libX11.so.6'], soname='a.so', comments=['GCC: (Ubuntu 9.4.0) 9.4.0'])
        after = make_elf(['one'], [(libc, 'GLIBC_2.38', 'pow'), (libc, 'GLIBC_2.2.5', 'free'),
                                   ('libstdc++.so.6', 'GLIBCXX_3.4', '_Znwm')], needed=[libc, 'libstdc++.so.6', 'libm.so.6'],
                         soname='a.so.2', runpath='$ORIGIN', stack=7, comments=['GCC: (Ubuntu 13.2.0) 13.2.0'])
        code, text = self.compare({'a.so': before}, {'a.so': after}, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        for line in ('calls 1 more of libc.so.6: `pow@GLIBC_2.38`', 'calls 1 fewer of libc.so.6: `pow@GLIBC_2.29`',
                     'calls 1 fewer of other libraries: `XFree`', 'no longer needs libX11.so.6',
                     'needs libstdc++.so.6, which it did not: `_Znwm@GLIBCXX_3.4`', 'needs libm.so.6, which it did not\n',
                     'says it needs GLIBC 2.38, before 2.29', 'says it needs GLIBCXX 3.4, before none',
                     'is now marked: executable stack', 'calls itself a.so.2, before a.so',
                     'has its libraries looked for in $ORIGIN, before in no folder of its own'):
            self.assertIn('  - ' + line, text)
        self.assertIn('- 1 file made by GCC 13.2.0, before by GCC 9.4.0', text)

    def test_what_a_mac_file_needs(self):
        system, kit = '/usr/lib/libSystem.B.dylib', '/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit'
        before = make_macho('arm64', ['one'], [(system, 'malloc'), (system, 'renamex_np', WEAK)], [system, kit])
        after = make_macho('arm64', ['one'], [(system, 'malloc'), (system, 'renamex_np')],
                           [system, (kit, WEAK), '@rpath/libssl.3.dylib'], macos=(12, 0), linker=(1230, 1))
        code, text = self.compare({'a.dylib': before}, {'a.dylib': after}, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        # What it can be without is another matter than what must be there
        for line in ('calls 1 more of libSystem.B.dylib: `renamex_np`\n',
                     'calls 1 fewer of libSystem.B.dylib: `renamex_np (weak)`\n', 'no longer needs AppKit\n',
                     'needs AppKit (weak), which it did not\n', 'needs @rpath/libssl.3.dylib, which it did not\n',
                     'says it needs macOS 12.0, before 11.0'):
            self.assertIn('  - ' + line, text)
        self.assertIn('- 1 file made by ld 1230.1, before by ld 1167.5', text)

    def test_the_sections_of_a_linux_file(self):
        more = ['.s%d' % i for i in range(12)]
        code, text = self.compare({'a.so': make_elf(['one'], more_sections=more + ['.jcr', '.project'])},
                                  {'a.so': make_elf(['one'], more_sections=more + ['.tbss', '.project'])})
        self.assertIn('  - its sections changed: +.tbss -.jcr\n', text)
        # Another order alone is told in full
        code, text = self.compare({'a.so': make_elf(['one'], more_sections=more + ['.bss', '.project'])},
                                  {'a.so': make_elf(['one'], more_sections=more + ['.project', '.bss'])})
        self.assertIn('.s11 .project .bss .comment .shstrtab, before ', text)

    def test_what_is_left_out(self):
        build = {'revdb.so': make_elf(['getXtable']), 'revdb.so.dbg': make_elf(['getXtable']), 'zic': make_elf(),
                 'lcidlc': make_macho(), 'code.o': make_elf(['getXtable'], file_type=1),
                 'x.dSYM/Contents/Resources/DWARF/x': make_macho(file_type=0xa)}
        code, text = self.compare({'revdb.so': make_elf(['getXtable'])}, build, '--fail-on-missing')
        self.assertEqual(code, 0, text)
        self.assertNotIn('is new', text)

    def test_a_windows_program_of_another_name(self):
        # The Standalone of the runtimes has no .exe at its end
        code, text = self.compare({'Standalone': make_pe(['MCStringCopy'])}, {'Standalone': make_pe(['MCStringNew'])},
                                  '--fail-on-missing')
        self.assertEqual(code, 1)
        # ... and a text that begins as one does is none
        self.assertEqual(self.compare({'a.dll': make_pe(), 'b': b'MZ is a DOS mark'}, {'a.dll': make_pe()},
                                      '--fail-on-missing')[0], 0)

    def test_a_file_that_cannot_be_read(self):
        code, text = self.compare({'a.so': make_elf(['one'])}, {'a.so': make_elf(['one'])[:-80]})
        self.assertEqual(code, 2)
        self.assertIn('error: ', text)
        self.assertIn('a.so: ', text)


if __name__ == '__main__':
    unittest.main()
