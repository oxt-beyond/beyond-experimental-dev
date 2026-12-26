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

"""What the programs and libraries of two builds offer and need, compared.

  python3 tools/ci/binary_compare.py --before DIR --after DIR
      [--title TEXT] [--removed FILE] [--processor NAME] [--runtime]
      [--fail-on-missing]

An xTalk Builder extension finds the engine's functions by the names that
the engine's program exports, and the engine finds an external's, and revDB
a database driver's, by the names that their library exports. A name that a
new build no longer exports breaks what was made to use it, and nothing says
so until someone loads it. What a program needs of the system matters as
much: a function that an older Windows, macOS or Linux does not have keeps
it from starting there at all.

BEFORE and AFTER are build output folders (win-x86_64-bin, linux-x86_64-bin,
_build/mac/Release). For every program and library in them the report, in
Markdown, lists:

- a file that only one of them has;
- names it no longer exports, or that are new;
- libraries it needs, and functions of them that it calls, that it did not
  before, or no longer ("(weak)" after a name: it runs without it);
- the oldest system it says it runs on (Windows, macOS; on Linux the
  versions of the C and C++ libraries), and how it asks to be loaded (its
  address moved about, large addresses, and so on), where they changed;
- the name that it gives itself as a library, and the folders in which it
  has its libraries looked for;
- its sections, where their names or their order changed: a standalone is
  made from the engine by writing over .project and what follows it, which
  has to be the last (engine/src/deploy_windows.cpp, deploy_linux.cpp), or
  __PROJECT just before __LINKEDIT (deploy_macosx.cpp).

Of a Mac program that holds the code for two processors, each is compared
by itself, as "name (arm64)" and "name (x86_64)": one that is gone is a
Mac that no longer runs it. --processor compares the code for one of them
only: a build for one with a release for both.

--runtime says that BEFORE is a runtime for standalones, as a package has it
(Runtime/Windows/x86-32): the files of a build in folders of their own, the
engine as "Standalone". Each is compared with the file of AFTER that has its
name, wherever that is, and what else AFTER has is not told.

The version of the linker or compiler is told once for each pair of builds,
since a new one changes it everywhere. The report goes to standard output
and, in GitHub Actions, to the job's summary. With --fail-on-missing the
exit status is 1 when a file is gone or no longer exports a name. It is 2
when a folder has no programs or a file cannot be read.

Three kinds of missing name are reported and do not count:

- FILE (--removed; tools/ci/removed-exports.txt is CI's) lists the names,
  and the files, that were taken out on purpose, one a line ("*" stands for
  any characters, "#" starts a comment that says why).
- The browser engine's own files (CHROMIUM below) come from the CEF project
  as they are: only each other call them, and a new CEF changes what they
  export.
- On Linux and macOS a program exports whatever nobody hid. What the
  compiler and the C++ library put into it begins with an underscore
  (_ZNSt6vectorI..., __cxa_throw) and changes with the compiler, and every
  name of ICU's ends in its version (u_charName_78).

The build's own tools and its debug symbols are left out: no archive of a
release has them.

Only the Python 3 standard library is used, and the files are read, not
run: this works on any computer.
"""

import argparse
import collections
import fnmatch
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import binfmt  # noqa: E402
import package_dist  # noqa: E402
import xtalk_extensions  # noqa: E402

MAX_NAMES = 12

# The files of a CEF download that are not built here (prebuilt/cef.gyp)
CHROMIUM = ('chrome_elf.dll', 'd3dcompiler_47.dll', 'dxcompiler.dll', 'dxil.dll', 'libcef.dll', 'libegl.dll',
            'libglesv2.dll', 'vk_swiftshader.dll', 'vulkan-1.dll',
            'chrome-sandbox', 'libcef.so', 'libegl.so', 'libglesv2.so', 'libvk_swiftshader.so', 'libvulkan.so.1')

# What is no program or library, though it has the format of one: object
# files, and the Mac's debug symbols
NOT_LOADED = {'elf': (1,), 'macho': (1, 0xa)}

# The name of ICU's data, which says what its other names end in
ICU_DATA = re.compile(r'^icudt([0-9]+)_dat$')

# Where the Mac's own libraries are, which the report leaves out
MAC_SYSTEM = re.compile(r'^(/System/Library/Frameworks/([^/]+/)*|/usr/lib/)')


class CompareError(Exception):
    pass


class Image(object):
    """What a program or library offers and needs, whatever its format."""

    def __init__(self, format, exports, imports, system, marks, sections, made_by, own_name=None, rpaths=()):
        self.format = format        # 'pe', 'elf' or 'macho'
        self.exports = exports      # names
        self.imports = imports      # library -> names
        self.system = system        # what it needs at least: 'Windows' or 'GLIBC' -> version
        self.marks = marks          # how it asks to be loaded
        self.sections = sections
        self.made_by = made_by
        self.own_name = own_name
        self.rpaths = list(rpaths)


def windows_image(path):
    with open(path, 'rb') as f:
        try:
            info = xtalk_extensions.pe_info(f.read(), path)
        except xtalk_extensions.XtalkError as e:
            raise CompareError(str(e))
    return Image('pe', info.exports, dict((dll.lower(), set(names)) for dll, names in info.imports.items()),
                 {'Windows': info.system} if info.system else {}, info.flags, info.sections,
                 'linker ' + binfmt.version_text(info.linker) if info.linker else '')


def other_images(path):
    """[(processor of a Mac file or '', Image)] of an ELF or Mach-O file."""
    try:
        whole = binfmt.parse(path, names=True)
    except binfmt.FormatError as e:
        raise CompareError('%s: %s' % (path, e))
    return [(part.archs[0] if part.format == 'macho' else '',
             Image(part.format, part.exports,
                   dict((MAC_SYSTEM.sub('', library), names) for library, names in part.imports.items()),
                   part.floors, part.marks, part.sections, ' and '.join(part.made_by), part.own_name, part.rpaths))
            for part in whole.slices if part.filetype not in NOT_LOADED[part.format]]


def binaries(folder, processor=None):
    """{relative path: Image} of the programs and libraries below folder;
    of a Mac file one for each processor, or for the one asked for, as
    'path (arm64)'."""
    found = {}
    for root, dirs, files in os.walk(folder):
        dirs.sort()
        for name in sorted(files):
            path = os.path.join(root, name)
            relative = os.path.relpath(path, folder).replace(os.sep, '/')
            if os.path.islink(path) or name.endswith('.dbg') or package_dist.build_tool(relative):
                continue
            kind = binfmt.sniff(binfmt.read_file(path, 64))
            if name.lower().endswith(('.exe', '.dll')) or kind == 'pe' and binfmt.pe_arch(path):
                found[relative] = windows_image(path)
            elif kind in ('elf', 'macho'):
                for its, image in other_images(path):
                    if not its:
                        found[relative] = image
                    elif processor in (None, its):
                        found['%s (%s)' % (relative, its)] = image
    if not found:
        raise CompareError('no program or library in %s' % folder)
    return found


def file_name(name):
    """The name of the file, without its folders, of a name in binaries()."""
    return name.rsplit(' (', 1)[0].rsplit('/', 1)[-1]


def by_name(found, folder):
    """binaries(folder) by the files' own names, and a runtime's engine by
    the name that the build gives it."""
    named = {}
    for path, image in found.items():
        name = path.rsplit('/', 1)[-1]
        if name == 'Standalone':
            name = 'standalone-community' + ('.exe' if image.format == 'pe' else '')
        # (a build has some files twice, the same in both places)
        if vars(named.setdefault(name, image)) != vars(image):
            raise CompareError('two files in %s are named %s and differ' % (folder, name))
    return named


def read_removed(path):
    """The names and patterns of a --removed file."""
    with open(path, encoding='utf-8') as f:
        lines = [line.split('#')[0].strip() for line in f]
    return [line for line in lines if line]


def unexpected(names, removed):
    """The names that no pattern of removed stands for."""
    return set(n for n in names if not any(fnmatch.fnmatchcase(n, pattern) for pattern in removed))


def offered(names, image):
    """Those of the names, which the image exports, that others can use."""
    if image.format == 'pe':
        return names
    versions = tuple('_' + m.group(1) for m in map(ICU_DATA.match, image.exports) if m)
    return set(n for n in names if not (n.startswith('_') or n.endswith(versions) or ICU_DATA.match(n)))


def names_text(names):
    names = sorted(names)
    shown = ', '.join('`%s`' % n for n in names[:MAX_NAMES])
    return shown + (' and %d more' % (len(names) - MAX_NAMES) if len(names) > MAX_NAMES else '')


def compare_file(before, after):
    """(missing, lines): the exported names that are gone, and what differs."""
    lines = []
    gone, new = before.exports - after.exports, after.exports - before.exports
    if gone:
        lines.append('no longer exports %d: %s' % (len(gone), names_text(gone)))
    if new:
        lines.append('exports %d more: %s' % (len(new), names_text(new)))
    old_needs, new_needs = before.imports, after.imports
    for library in sorted(set(old_needs) | set(new_needs)):
        # (what an ELF file calls without saying whose it is)
        of = library or 'other libraries'
        more = new_needs.get(library, set()) - old_needs.get(library, set())
        fewer = old_needs.get(library, set()) - new_needs.get(library, set())
        if library and library not in old_needs:
            lines.append('needs %s, which it did not%s' % (library, ': ' + names_text(more) if more else ''))
        elif library and library not in new_needs:
            lines.append('no longer needs %s' % library)
        else:
            if more:
                lines.append('calls %d more of %s: %s' % (len(more), of, names_text(more)))
            if fewer:
                lines.append('calls %d fewer of %s: %s' % (len(fewer), of, names_text(fewer)))
    for name in sorted(set(before.system) | set(after.system)):
        old, now = (binfmt.version_text(image.system.get(name)) or 'none' for image in (before, after))
        if old != now:
            lines.append('says it needs %s %s, before %s' % (name, now, old))
    for mark in before.marks:
        if mark not in after.marks:
            lines.append('is no longer marked: %s' % mark)
    for mark in after.marks:
        if mark not in before.marks:
            lines.append('is now marked: %s' % mark)
    if before.own_name != after.own_name:
        lines.append('calls itself %s, before %s' % (after.own_name, before.own_name))
    if before.rpaths != after.rpaths:
        lines.append('has its libraries looked for in %s, before in %s'
                     % tuple(' '.join(image.rpaths) or 'no folder of its own' for image in (after, before)))
    if before.sections != after.sections:
        more = [name for name in after.sections if name not in before.sections]
        fewer = [name for name in before.sections if name not in after.sections]
        if len(after.sections) <= MAX_NAMES or not (more or fewer):
            lines.append('its sections are %s, before %s' % (' '.join(after.sections), ' '.join(before.sections)))
        else:
            # Of the thirty of an ELF file only what is new or gone
            lines.append('its sections changed:' + ''.join(' +' + name for name in more)
                         + ''.join(' -' + name for name in fewer))
    return gone, lines


def compare(before, after, removed=()):
    """(missing, lines) for two results of binaries(): missing lists the
    files and the names that are gone and that removed does not list; the
    lines are the report's list."""
    missing = []
    lines = []
    makers = collections.Counter()
    same = collections.OrderedDict()
    for name in sorted(set(before) | set(after)):
        base = file_name(name)
        counts = base.lower() not in CHROMIUM
        if name not in after:
            if counts and unexpected([base], removed):
                missing.append('- **%s**' % name)
            lines.append('- **%s** is gone' % name)
            continue
        if name not in before:
            lines.append('- **%s** is new' % name)
            continue
        makers[(before[name].made_by, after[name].made_by)] += 1
        gone, found = compare_file(before[name], after[name])
        lost = unexpected(offered(gone, before[name]), removed) if counts else ()
        if lost:
            missing.append('- **%s**: %s' % (name, names_text(lost)))
        if found:
            # A change that many files share is written once, with its files
            same.setdefault(tuple(found), []).append(name)
    for found, files in same.items():
        lines.append('- **%s**' % ', '.join(files))
        lines += ['  - ' + line for line in found]
    for (old, new), count in sorted(makers.items()):
        if old != new:
            lines.append('- %d file%s made by %s, before by %s'
                         % (count, '' if count == 1 else 's', new or 'another compiler', old or 'another'))
    return missing, lines


def report(title, before, after, missing, lines):
    both = [n for n in before if n in after]
    text = ['### ' + title, '', '%d programs and libraries in both, %d exported names.'
            % (len(set(n.rsplit(' (', 1)[0] for n in both)), sum(len(after[n].exports) for n in both)), '']
    text += lines or ['Nothing they export, need or ask for differs.']
    if missing:
        text += ['', '**A file or an exported name is gone: what was made to use it no longer works.**', ''] + missing
    return '\n'.join(text) + '\n'


def main(argv=None):
    ap = argparse.ArgumentParser(description='What two builds export and need, compared.')
    ap.add_argument('--before', required=True)
    ap.add_argument('--after', required=True)
    ap.add_argument('--title', default='Exported names, and what the programs need')
    ap.add_argument('--removed', metavar='FILE')
    ap.add_argument('--processor', metavar='NAME', help='of Mac files the code for this one only: arm64 or x86_64')
    ap.add_argument('--runtime', action='store_true', help='BEFORE is a runtime for standalones, as a package has it')
    ap.add_argument('--fail-on-missing', action='store_true')
    args = ap.parse_args(argv)
    try:
        before, after = binaries(args.before, args.processor), binaries(args.after, args.processor)
        if args.runtime:
            before, after = by_name(before, args.before), by_name(after, args.after)
            after = dict((name, image) for name, image in after.items() if name in before)
        removed = read_removed(args.removed) if args.removed else []
    except (CompareError, OSError) as e:
        print('error: %s' % e)
        return 2
    missing, lines = compare(before, after, removed)
    text = report(args.title, before, after, missing, lines)
    print(text)
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a', encoding='utf-8') as f:
            f.write(text + '\n')
    return 1 if missing and args.fail_on_missing else 0


if __name__ == '__main__':
    sys.exit(main())
