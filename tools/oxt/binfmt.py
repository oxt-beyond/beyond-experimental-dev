#!/usr/bin/env python3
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

"""Read what packaging and the CI checks need from ELF (Linux) and Mach-O
(macOS) binaries, with the Python standard library only, so that the same
checks run on any host (a Windows or Linux machine can check a macOS
build, which has no otool there). Of Windows (PE) files only the machine
is read (pe_arch), for the checks of the Windows standalone runtimes:

  the architecture(s)     ELF e_machine; Mach-O cputype of each slice of a
                          universal ("fat") file
  the libraries needed    ELF DT_NEEDED; Mach-O LC_LOAD_DYLIB,
                          LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB,
                          LC_LAZY_LOAD_DYLIB and LC_LOAD_UPWARD_DYLIB
  the run paths           ELF DT_RPATH / DT_RUNPATH; Mach-O LC_RPATH
  its own name            ELF DT_SONAME; Mach-O LC_ID_DYLIB
  the OS floor            ELF: the newest symbol version needed per
                          prefix (GLIBC_2.38, GLIBCXX_3.4.30, OPENSSL_3.0.0)
                          from DT_VERNEED; Mach-O: the minimum macOS of
                          LC_BUILD_VERSION or LC_VERSION_MIN_MACOSX
  the names (when asked)  the functions and variables that it offers to
                          others and those that it takes from them (ELF
                          .dynsym; Mach-O the exports trie and LC_SYMTAB),
                          its sections (Mach-O: segments), the compiler or
                          linker that made it, and how it asks to be loaded

WHY a parser of our own: readelf and otool are not on every machine that
packages (otool only exists on macOS), and a check that silently needs a
tool the runner lacks would pass by doing nothing.

  python tools/oxt/binfmt.py FILE...     prints what it reads, one block
                                         per file (for looking at a build)
"""

import collections
import re
import struct
import sys

ELF_MAGIC = b'\x7fELF'
# e_machine -> the architecture names used in platform ids and folders
ELF_MACHINES = {3: 'x86', 62: 'x86_64', 40: 'arm', 183: 'arm64'}

# PE (COFF) Machine -> the same names as ELF_MACHINES
PE_MACHINES = {0x14c: 'x86', 0x8664: 'x86_64', 0xaa64: 'arm64', 0x1c4: 'arm'}

# Mach-O cputype -> name (lipo -archs spelling)
MACHO_CPUS = {7: 'i386', 0x01000007: 'x86_64', 12: 'arm', 0x0100000c: 'arm64', 0x0200000c: 'arm64_32',
              18: 'ppc', 0x01000012: 'ppc64'}
MH_MAGIC, MH_MAGIC_64 = 0xfeedface, 0xfeedfacf
FAT_MAGIC, FAT_MAGIC_64 = 0xcafebabe, 0xcafebabf

LC_SEGMENT, LC_SEGMENT_64, LC_SYMTAB = 0x1, 0x19, 0x2
LC_DYLD_INFO, LC_DYLD_INFO_ONLY, LC_DYLD_EXPORTS_TRIE = 0x22, 0x80000022, 0x80000033
LC_ID_DYLIB = 0xd
LC_CODE_SIGNATURE = 0x1d
LC_DYLIB_LOADS = {0xc: 'load', 0x80000018: 'weak', 0x8000001f: 'reexport', 0x20: 'lazy', 0x80000023: 'upward'}
LC_RPATH = 0x8000001c
LC_VERSION_MIN_MACOSX = 0x24
LC_BUILD_VERSION = 0x32
LC_DYLD_CHAINED_FIXUPS = 0x80000034
PLATFORM_MACOS = 1
TOOL_LD = 3               # of LC_BUILD_VERSION's tools
MH_PIE = 0x200000
# A symbol of LC_SYMTAB: its type, and in n_desc the library it comes from
N_STAB, N_PEXT, N_TYPE, N_EXT = 0xe0, 0x10, 0x0e, 0x01
N_WEAK_REF = 0x40
SELF_LIBRARY_ORDINAL = 0

SHT_DYNSYM, SHT_GNU_VERSYM = 11, 0x6fffffff
STB_GLOBAL, STB_WEAK, STB_GNU_UNIQUE = 1, 2, 10
STV_DEFAULT, STV_PROTECTED = 0, 3
PT_GNU_STACK, PT_GNU_RELRO, PF_X = 0x6474e551, 0x6474e552, 1
DT_BIND_NOW, DT_FLAGS, DT_FLAGS_1, DF_BIND_NOW, DF_1_NOW = 24, 30, 0x6ffffffb, 8, 1

DT_NULL, DT_NEEDED, DT_STRTAB, DT_STRSZ, DT_SONAME, DT_RPATH, DT_RUNPATH = 0, 1, 5, 10, 14, 15, 29
DT_VERNEED, DT_VERNEEDNUM = 0x6ffffffe, 0x6fffffff
PT_LOAD, PT_DYNAMIC = 1, 2


class FormatError(Exception):
    pass


class Binary(object):
    """What was read from one file. For a universal Mach-O file, archs
    lists every slice and the other fields are the union over the slices
    (floors: the highest of them), since each slice must load on its
    own; slices holds one Binary per slice with that slice's own fields,
    for checks that must not mix them (an @rpath library found through an
    LC_RPATH of another slice does not load). A thin file or an ELF file
    has one slice, itself.

    The fields from exports on are read when parse is asked for the names,
    and those of a universal file are in its slices only."""
    __slots__ = ('format', 'archs', 'needed', 'rpaths', 'own_name', 'floors', 'filetype', 'chained_fixups',
                 'slices', 'exports', 'imports', 'sections', 'made_by', 'marks')

    def __init__(self, fmt):
        self.format = fmt                 # 'elf' or 'macho'
        self.archs = []                   # ['x86_64'], ['x86_64', 'arm64']
        self.needed = []                  # library names or install names, in order, no duplicates
        self.rpaths = []
        self.own_name = None              # DT_SONAME or LC_ID_DYLIB
        self.floors = collections.OrderedDict()  # 'GLIBC' -> (2, 38); 'macOS' -> (11, 0)
        self.filetype = None              # ELF e_type / Mach-O filetype
        self.chained_fixups = False       # Mach-O LC_DYLD_CHAINED_FIXUPS (the Mac deployer rejects it)
        self.slices = [self]
        self.exports = set()              # the names that others find in it, as a C program writes them
        # library -> the names that it takes from it; '' for the names whose
        # library the file does not say. A name that may be missing there
        # ends in WEAK, and so does a library that may be
        self.imports = collections.OrderedDict()
        self.sections = []                # of ELF the sections, of Mach-O the segments, in the file's order
        self.made_by = []                 # 'GCC 9.4.0', 'ld 1167.5'
        self.marks = []                   # how it asks to be loaded: 'PIE', 'RELRO', ...


# Ends a name or a library that may be missing when the program is loaded
WEAK = ' (weak)'


def sniff(data):
    """'elf', 'macho', 'pe' or None from the first bytes of a file."""
    if data[:4] == ELF_MAGIC:
        return 'elf'
    if len(data) >= 8:
        be = struct.unpack_from('>I', data, 0)[0]
        le = struct.unpack_from('<I', data, 0)[0]
        if le in (MH_MAGIC, MH_MAGIC_64) or be in (MH_MAGIC, MH_MAGIC_64):
            return 'macho'
        # 0xcafebabe is also a Java class file's magic, whose next word is
        # its version (45 and up); a fat header's is its slice count
        if be in (FAT_MAGIC, FAT_MAGIC_64) and 0 < struct.unpack_from('>I', data, 4)[0] < 16:
            return 'macho'
    if data[:2] == b'MZ':
        return 'pe'
    return None


def read_file(path, limit=None):
    with open(path, 'rb') as f:
        return f.read() if limit is None else f.read(limit)


def parse(path, names=False):
    """Binary for an ELF or Mach-O file; FormatError for anything else."""
    data = read_file(path)
    kind = sniff(data)
    if kind == 'elf':
        return parse_elf(data, names)
    if kind == 'macho':
        return parse_macho(data, names)
    raise FormatError('not an ELF or Mach-O file')


def _cstr(data, off):
    end = data.find(b'\0', off)
    if off < 0 or off >= len(data) or end < 0:
        raise FormatError('string offset 0x%x out of range' % off)
    return data[off:end].decode('utf-8', 'replace')


def _version_tuple(text):
    try:
        return tuple(int(x) for x in text.split('.'))
    except ValueError:
        return None


def version_text(version):
    return '.'.join(str(x) for x in version) if version else ''


# ---------------------------------------------------------------------------
# ELF

def parse_elf(data, names=False):
    try:
        return _parse_elf(data, names)
    except (struct.error, IndexError) as e:
        raise FormatError('truncated or malformed ELF file: %s' % e)


def _parse_elf(data, names):
    if data[:4] != ELF_MAGIC:
        raise FormatError('no ELF header')
    wide = {1: False, 2: True}.get(data[4])
    order = {1: '<', 2: '>'}.get(data[5])
    if wide is None or order is None:
        raise FormatError('unknown ELF class or byte order')
    info = Binary('elf')
    e_type, machine = struct.unpack_from(order + 'HH', data, 16)
    info.filetype = e_type
    info.archs = [ELF_MACHINES.get(machine, 'machine-%d' % machine)]
    if wide:
        phoff = struct.unpack_from(order + 'Q', data, 32)[0]
        phentsize, phnum = struct.unpack_from(order + 'HH', data, 54)
    else:
        phoff = struct.unpack_from(order + 'I', data, 28)[0]
        phentsize, phnum = struct.unpack_from(order + 'HH', data, 42)

    loads, dynamic = [], None
    stack = PF_X          # what a file without a PT_GNU_STACK gets
    for i in range(phnum):
        o = phoff + i * phentsize
        if wide:
            p_type, p_flags, p_offset, p_vaddr, _, p_filesz = struct.unpack_from(order + 'IIQQQQ', data, o)
        else:
            p_type, p_offset, p_vaddr, _, p_filesz, _, p_flags = struct.unpack_from(order + 'IIIIIII', data, o)
        if p_type == PT_LOAD:
            loads.append((p_vaddr, p_offset, p_filesz))
        elif p_type == PT_DYNAMIC:
            dynamic = (p_offset, p_filesz)
        elif p_type == PT_GNU_STACK:
            stack = p_flags & PF_X
        elif p_type == PT_GNU_RELRO:
            info.marks.append('RELRO')
    if stack:
        info.marks.append('executable stack')
    if dynamic is None:
        return info      # static executable: needs nothing

    def offset(vaddr):
        for va, off, size in loads:
            if va <= vaddr < va + size:
                return vaddr - va + off
        raise FormatError('address 0x%x is in no loaded segment' % vaddr)

    entry = struct.Struct(order + ('qQ' if wide else 'iI'))
    tags = []
    off, end = dynamic[0], dynamic[0] + dynamic[1]
    while off + entry.size <= end:
        tag, val = entry.unpack_from(data, off)
        if tag == DT_NULL:
            break
        tags.append((tag, val))
        off += entry.size
    values = dict(tags)
    if DT_STRTAB not in values:
        raise FormatError('dynamic section without a string table')
    strtab = offset(values[DT_STRTAB])
    for tag, val in tags:
        if tag == DT_NEEDED:
            name = _cstr(data, strtab + val)
            if name not in info.needed:
                info.needed.append(name)
        elif tag in (DT_RPATH, DT_RUNPATH):
            for p in _cstr(data, strtab + val).split(':'):
                if p and p not in info.rpaths:
                    info.rpaths.append(p)
        elif tag == DT_SONAME:
            info.own_name = _cstr(data, strtab + val)
    if DT_BIND_NOW in values or values.get(DT_FLAGS, 0) & DF_BIND_NOW or values.get(DT_FLAGS_1, 0) & DF_1_NOW:
        info.marks.append('BIND_NOW')

    # Symbol versions needed (Elf_Verneed, then its Elf_Vernaux chain):
    # the newest version per prefix is the floor the library sets, which a
    # plain DT_NEEDED list does not show (glibc 2.38 and libssl.so.3 both
    # read as "libc.so.6" and "libssl.so.3")
    versions = {}         # the number that a symbol has for it -> (library, version)
    if DT_VERNEED in values:
        o = offset(values[DT_VERNEED])
        for _ in range(values.get(DT_VERNEEDNUM, 0)):
            _, cnt, library, aux, nxt = struct.unpack_from(order + 'HHIII', data, o)
            a = o + aux
            for _ in range(cnt):
                _, _, other, name, anext = struct.unpack_from(order + 'IHHII', data, a)
                versions[other & 0x7fff] = (_cstr(data, strtab + library), _cstr(data, strtab + name))
                _add_floor(info, versions[other & 0x7fff][1])
                if not anext:
                    break
                a += anext
            if not nxt:
                break
            o += nxt
    if names:
        _read_elf_names(data, order, wide, info, versions)
    return info


def _read_elf_names(data, order, wide, info, versions):
    """The names, sections and compilers of an ELF file. versions: the
    symbol versions it needs, as _parse_elf reads them."""
    if wide:
        shoff = struct.unpack_from(order + 'Q', data, 40)[0]
        shentsize, shnum, shstrndx = struct.unpack_from(order + 'HHH', data, 58)
        header, symbol = struct.Struct(order + 'IIQQQQIIQQ'), struct.Struct(order + 'IBBHQQ')
    else:
        shoff = struct.unpack_from(order + 'I', data, 32)[0]
        shentsize, shnum, shstrndx = struct.unpack_from(order + 'HHH', data, 46)
        header, symbol = struct.Struct(order + 'IIIIIIIIII'), struct.Struct(order + 'IIIBBH')
    if not shoff or not shnum:
        raise FormatError('no section table')
    # (name, type, flags, address, offset, size, link, ...)
    sections = [header.unpack_from(data, shoff + i * shentsize) for i in range(shnum)]
    names = [_cstr(data, sections[shstrndx][4] + section[0]) for section in sections]
    info.sections = [name for name in names if name]
    if '.comment' in names:
        # The words that each compiler leaves in what it compiles
        _, _, _, _, start, size = sections[names.index('.comment')][:6]
        for text in sorted(set(data[start:start + size].decode('utf-8', 'replace').split('\0'))):
            found = re.match(r'(GCC): \(.*\) ([0-9.]+)|.*\b(clang) version ([0-9.]+)', text)
            if found:
                info.made_by.append(' '.join(part for part in found.groups() if part))

    for library in info.needed:
        info.imports[library] = set()
    numbers = next((section for section in sections if section[1] == SHT_GNU_VERSYM), None)
    for section in sections:
        if section[1] != SHT_DYNSYM:
            continue
        strings = sections[section[6]][4]
        for i in range(1, section[5] // symbol.size):
            fields = symbol.unpack_from(data, section[4] + i * symbol.size)
            name = _cstr(data, strings + fields[0])
            kind, visibility, where = fields[1:4] if wide else fields[3:6]
            bind = kind >> 4
            if not name or bind not in (STB_GLOBAL, STB_WEAK, STB_GNU_UNIQUE):
                continue
            if where:
                if visibility & 3 in (STV_DEFAULT, STV_PROTECTED):
                    info.exports.add(name)
                continue
            number = struct.unpack_from(order + 'H', data, numbers[4] + 2 * i)[0] & 0x7fff if numbers else 0
            library, version = versions.get(number, ('', ''))
            info.imports.setdefault(library, set()).add(name + ('@' + version if version else '')
                                                        + (WEAK if bind == STB_WEAK else ''))


def _add_floor(info, symver):
    # GLIBC_2.38, GLIBCXX_3.4.30, CXXABI_1.3.13, GCC_7.0.0, OPENSSL_3.0.0;
    # GLIBC_PRIVATE and other names without a number say nothing
    prefix, _, number = symver.rpartition('_')
    version = _version_tuple(number)
    if not prefix or version is None:
        return
    if version > info.floors.get(prefix, ()):
        info.floors[prefix] = version


# ---------------------------------------------------------------------------
# Mach-O

def parse_macho(data, names=False):
    try:
        return _parse_macho(data, names)
    except (struct.error, IndexError) as e:
        raise FormatError('truncated or malformed Mach-O file: %s' % e)


def _fat_slices(data):
    """[(cputype, offset, size, alignment)] of a universal Mach-O file, or
    None for a thin one."""
    be = struct.unpack_from('>I', data, 0)[0]
    if be not in (FAT_MAGIC, FAT_MAGIC_64):
        return None
    slices = []
    for i in range(struct.unpack_from('>I', data, 4)[0]):
        if be == FAT_MAGIC:
            cpu, _, off, size, align = struct.unpack_from('>iiIII', data, 8 + 20 * i)
        else:
            cpu, _, off, size, align, _ = struct.unpack_from('>iiQQII', data, 8 + 32 * i)
        slices.append((cpu & 0xffffffff, off, size, 1 << align))
    return slices


def macho_slices(data):
    """[(cputype, offset, size)] of a thin or universal Mach-O file."""
    slices = _fat_slices(data)
    if slices is None:
        return [(None, 0, len(data))]
    return [one[:3] for one in slices]


def universal_problems(data):
    """What macOS does not accept in how a universal Mach-O program is put
    together, as lines; none for one that it takes, and for a thin one.
    codesign says of such a program only that the "main executable failed
    strict validation", and does not sign it. The rules are those of Apple's
    Security framework (Universal and MachO::validateStructure in its
    macho++.cpp): between two slices there is less empty space than the
    alignment of the second, all of it zeros; nothing follows the last
    slice; and each slice ends where its __LINKEDIT does. That a slice
    begins at a multiple of its alignment is what the kernel wants."""
    problems, end = [], None
    for cpu, offset, size, alignment in sorted(_fat_slices(data) or [], key=lambda one: one[1]):
        name = MACHO_CPUS.get(cpu, 'cpu-0x%x' % cpu)
        if offset % alignment:
            problems.append('%s begins at %d, which is no multiple of %d' % (name, offset, alignment))
        if end is not None:
            if not 0 <= offset - end < alignment:
                problems.append('%s has %d bytes of empty space before it, and %d are too many'
                                % (name, offset - end, alignment))
            if data[end:offset].strip(b'\0'):
                problems.append('the space before %s is not empty' % name)
        end = offset + size
        linkedit = _segment_end(data[offset:end], '__LINKEDIT')
        if linkedit != size:
            problems.append('%s is %d bytes long, and its __LINKEDIT ends at %s' % (name, size, linkedit))
    if end is not None and end != len(data):
        problems.append('%d bytes follow the last slice' % (len(data) - end))
    return problems


def _segment_end(s, segment):
    """Where the segment of that name of a thin Mach-O image ends in the
    file, or None when it has none."""
    for order, cmd, o in load_commands(s):
        if cmd in (LC_SEGMENT, LC_SEGMENT_64) and s[o + 8:o + 24].rstrip(b'\0') == segment.encode('ascii'):
            return sum(struct.unpack_from(order + 'QQ', s, o + 40) if cmd == LC_SEGMENT_64
                       else struct.unpack_from(order + 'II', s, o + 32))
    return None


def load_commands(s):
    """(byte order, command, its offset) for each load command of a thin
    Mach-O image."""
    order = '<' if struct.unpack_from('<I', s, 0)[0] in (MH_MAGIC, MH_MAGIC_64) else '>'
    o = 32 if struct.unpack_from(order + 'I', s, 0)[0] == MH_MAGIC_64 else 28
    for _ in range(struct.unpack_from(order + 'I', s, 16)[0]):
        cmd, size = struct.unpack_from(order + 'II', s, o)
        if size < 8:
            raise FormatError('load command of size %d' % size)
        yield order, cmd, o
        o += size


def _parse_macho(data, names):
    slices = [_parse_macho_slice(data[off:off + size], off, names) for _, off, size in macho_slices(data)]
    if len(slices) == 1:
        return slices[0]
    info = Binary('macho')
    info.slices = slices
    info.filetype = slices[0].filetype
    for sl in slices:
        info.archs.extend(sl.archs)
        for name in sl.needed:
            if name not in info.needed:
                info.needed.append(name)
        for path in sl.rpaths:
            if path not in info.rpaths:
                info.rpaths.append(path)
        if sl.own_name is not None:
            info.own_name = sl.own_name
        for key, version in sl.floors.items():
            if version > info.floors.get(key, ()):
                info.floors[key] = version
        info.chained_fixups = info.chained_fixups or sl.chained_fixups
    return info


def _parse_macho_slice(s, off, names):
    """Binary for one thin Mach-O image (off: its offset in the file, for
    messages)."""
    info = Binary('macho')
    magic_le = struct.unpack_from('<I', s, 0)[0]
    if magic_le in (MH_MAGIC, MH_MAGIC_64):
        order = '<'
    elif struct.unpack_from('>I', s, 0)[0] in (MH_MAGIC, MH_MAGIC_64):
        order = '>'
    else:
        raise FormatError('slice at 0x%x has no Mach-O header' % off)
    magic, cputype, _, filetype, ncmds, _, flags = struct.unpack_from(order + 'IiiIIII', s, 0)
    cputype &= 0xffffffff
    if flags & MH_PIE:
        info.marks.append('PIE')
    libraries = []        # as LC_SYMTAB's symbols count them, from 1
    symtab = trie = None
    info.archs.append(MACHO_CPUS.get(cputype, 'cpu-0x%x' % cputype))
    info.filetype = filetype
    o = 32 if magic == MH_MAGIC_64 else 28
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from(order + 'II', s, o)
        if cmdsize < 8:
            raise FormatError('load command of size %d' % cmdsize)
        if cmd in LC_DYLIB_LOADS:
            name = _cstr(s, o + struct.unpack_from(order + 'I', s, o + 8)[0])
            if name not in info.needed:
                info.needed.append(name)
            libraries.append(name + (WEAK if LC_DYLIB_LOADS[cmd] == 'weak' else ''))
        elif cmd == LC_ID_DYLIB:
            info.own_name = _cstr(s, o + struct.unpack_from(order + 'I', s, o + 8)[0])
        elif cmd == LC_RPATH:
            path = _cstr(s, o + struct.unpack_from(order + 'I', s, o + 8)[0])
            if path not in info.rpaths:
                info.rpaths.append(path)
        elif cmd == LC_BUILD_VERSION:
            platform, minos, _, ntools = struct.unpack_from(order + 'IIII', s, o + 8)
            if platform == PLATFORM_MACOS:
                _add_macos_floor(info, minos)
            for i in range(ntools):
                tool, version = struct.unpack_from(order + 'II', s, o + 24 + 8 * i)
                if tool == TOOL_LD:
                    info.made_by.append('ld ' + version_text(_unpacked(version)))
        elif cmd == LC_VERSION_MIN_MACOSX:
            _add_macos_floor(info, struct.unpack_from(order + 'I', s, o + 8)[0])
        elif cmd == LC_DYLD_CHAINED_FIXUPS:
            info.chained_fixups = True
        elif cmd in (LC_SEGMENT, LC_SEGMENT_64):
            info.sections.append(s[o + 8:o + 24].rstrip(b'\0').decode('utf-8', 'replace'))
        elif cmd == LC_SYMTAB:
            symtab = struct.unpack_from(order + 'IIII', s, o + 8)
        elif cmd in (LC_DYLD_INFO, LC_DYLD_INFO_ONLY):
            trie = struct.unpack_from(order + 'II', s, o + 40)
        elif cmd == LC_DYLD_EXPORTS_TRIE:
            trie = struct.unpack_from(order + 'II', s, o + 8)
        o += cmdsize
    if names:
        _read_macho_names(s, order, magic == MH_MAGIC_64, info, libraries, symtab, trie)
    return info


def _read_macho_names(s, order, wide, info, libraries, symtab, trie):
    """The names of a Mach-O image. libraries: those it needs, in the order
    of their load commands; symtab, trie: where LC_SYMTAB's symbols and the
    names that dyld finds in it are, or None."""
    for library in libraries:
        info.imports[library] = set()
    if trie is not None and trie[1]:
        info.exports.update(_c_name(name) for name in _trie_names(s, trie[0], trie[1]))
    if symtab is None:
        return
    start, count, strings, _ = symtab
    symbol = struct.Struct(order + ('IBBHQ' if wide else 'IBBHI'))
    for i in range(count):
        name, kind, _, desc, value = symbol.unpack_from(s, start + i * symbol.size)
        if kind & N_STAB or not kind & N_EXT:
            continue
        if kind & N_TYPE:
            if trie is None and not kind & N_PEXT:
                info.exports.add(_c_name(_cstr(s, strings + name)))
        elif not value:
            # The library's number; there is none for the special ones
            # (dynamic lookup, the program itself)
            number = desc >> 8
            if number == SELF_LIBRARY_ORDINAL:
                continue
            library = libraries[number - 1] if number <= len(libraries) else ''
            info.imports.setdefault(library, set()).add(_c_name(_cstr(s, strings + name))
                                                        + (WEAK if desc & N_WEAK_REF else ''))


def _c_name(name):
    """A symbol's name as C and dlsym() know it: Mach-O has a _ before it."""
    return name[1:] if name.startswith('_') else name


def _trie_names(s, start, size):
    """The names of a Mach-O image's exports: a tree whose branches are the
    beginnings that they share."""
    data = s[start:start + size]

    def number(at):
        value = shift = 0
        while True:
            byte = data[at]
            at += 1
            value |= (byte & 0x7f) << shift
            if not byte & 0x80:
                return value, at
            shift += 7

    names, todo, seen = [], [(0, b'')], set()
    while todo:
        at, name = todo.pop()
        if at in seen:
            raise FormatError('the names it exports go round in a circle')
        seen.add(at)
        length, at = number(at)
        if length:
            names.append(name.decode('utf-8', 'replace'))
        at += length
        branches = data[at]
        at += 1
        for _ in range(branches):
            end = data.index(b'\0', at)
            child, after = number(end + 1)
            todo.append((child, name + data[at:end]))
            at = after
    return names


def _unpacked(packed):
    """(11, 0) or (15, 0, 1) of a version that is one number of 32 bits."""
    return (packed >> 16, (packed >> 8) & 0xff) + (((packed & 0xff),) if packed & 0xff else ())


def _add_macos_floor(info, packed):
    version = _unpacked(packed)
    if version > info.floors.get('macOS', ()):
        info.floors['macOS'] = version


def macho_archs(path):
    """lipo -archs of a Mach-O file (read from the headers only), or None
    when it is not one."""
    data = read_file(path, 4096)
    if sniff(data) != 'macho':
        return None
    try:
        slices = macho_slices(data)
        if slices[0][0] is None:
            # thin: the cputype follows the magic, in the file's byte order
            order = '<' if struct.unpack_from('<I', data, 0)[0] in (MH_MAGIC, MH_MAGIC_64) else '>'
            slices = [(struct.unpack_from(order + 'i', data, 4)[0] & 0xffffffff, 0, 0)]
        return [MACHO_CPUS.get(c, 'cpu-0x%x' % c) for c, _, _ in slices]
    except (struct.error, IndexError):
        return None


def elf_arch(path):
    """Architecture of an ELF file from its header, or None."""
    data = read_file(path, 64)
    if data[:4] != ELF_MAGIC or len(data) < 20:
        return None
    order = {1: '<', 2: '>'}.get(data[5], '<')
    machine = struct.unpack_from(order + 'H', data, 18)[0]
    return ELF_MACHINES.get(machine, 'machine-%d' % machine)


def pe_arch(path):
    """Architecture of a Windows PE file (an .exe or .dll) from its COFF
    header, or None when it is not one: the "MZ" header's e_lfanew leads
    to "PE\0\0" and the Machine field after it."""
    data = read_file(path, 4096)
    if data[:2] != b'MZ' or len(data) < 64:
        return None
    off = struct.unpack_from('<I', data, 0x3c)[0]
    if off + 6 > len(data):
        data = read_file(path, off + 6)
    if len(data) < off + 6 or data[off:off + 4] != b'PE\0\0':
        return None
    machine = struct.unpack_from('<H', data, off + 4)[0]
    return PE_MACHINES.get(machine, 'machine-0x%x' % machine)


def arch_of(path):
    """(format, architectures) of an ELF, Mach-O or PE file, from its
    headers; (None, []) for anything else."""
    kind = sniff(read_file(path, 64))
    if kind == 'elf':
        return kind, [elf_arch(path)]
    if kind == 'macho':
        return kind, macho_archs(path) or []
    if kind == 'pe':
        a = pe_arch(path)
        return (kind, [a]) if a else (None, [])
    return None, []


def main(argv=None):
    paths = sys.argv[1:] if argv is None else argv
    if not paths:
        sys.stderr.write('usage: binfmt.py FILE...\n')
        return 2
    status = 0
    for p in paths:
        try:
            b = parse(p)
        except (OSError, FormatError) as e:
            print('%s: %s' % (p, e))
            status = 1
            continue
        print('%s: %s %s' % (p, b.format, ' '.join(b.archs)))
        if b.own_name:
            print('  name     %s' % b.own_name)
        for n in b.needed:
            print('  needs    %s' % n)
        for r in b.rpaths:
            print('  rpath    %s' % r)
        for k, v in b.floors.items():
            print('  floor    %s %s' % (k, version_text(v)))
        if b.chained_fixups:
            print('  chained fixups (LC_DYLD_CHAINED_FIXUPS)')
    return status


if __name__ == '__main__':
    sys.exit(main())
