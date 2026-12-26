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

"""What the programs and libraries of two Windows builds offer and need,
compared.

  python3 tools/ci/binary_compare.py --before DIR --after DIR
      [--title TEXT] [--removed FILE] [--fail-on-missing]

An xTalk Builder extension finds the engine's functions by the names that
the engine's .exe exports, and the engine finds an external's, and revDB a
database driver's, by the names that their .dll exports. A name that a new
build no longer exports breaks what was made to use it, and nothing says so
until someone loads it. What a program needs of Windows matters as much: a
function that an older Windows does not have keeps it from starting there
at all.

BEFORE and AFTER are build output folders (win-x86_64-bin, win-x86-bin).
For every .exe and .dll in them the report, in Markdown, lists:

- a file that only one of them has;
- names it no longer exports, or that are new;
- libraries it needs, and functions of them that it calls, that it did not
  before, or no longer;
- the oldest Windows it says it runs on, and how it asks to be loaded (its
  address moved about, large addresses, and so on), where they changed;
- its sections, where their names or their order changed: a standalone is
  made from the engine by writing over .project and .rsrc, which have to be
  the last (engine/src/deploy_windows.cpp).

The linker's version is told once for each pair of builds, since a new
compiler changes it everywhere. The report goes to standard output and, in
GitHub Actions, to the job's summary. With --fail-on-missing the exit status
is 1 when a file is gone or no longer exports a name. It is 2 when a folder
has no programs or a file cannot be read.

Two kinds of missing name are reported and do not count. FILE (--removed;
tools/ci/removed-exports.txt is CI's) lists the names, and the files, that
were taken out on purpose, one a line ("*" stands for any characters, "#"
starts a comment that says why). And the browser engine's own files
(CHROMIUM below) come from the CEF project as they are: only each other call
them, and a new CEF changes what they export.

Only the Python 3 standard library is used, and the files are read, not
run: this works on any computer.
"""

import argparse
import collections
import fnmatch
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import xtalk_extensions  # noqa: E402

MAX_NAMES = 12

# The files of a CEF download that are not built here (prebuilt/cef.gyp)
CHROMIUM = ('chrome_elf.dll', 'd3dcompiler_47.dll', 'dxcompiler.dll', 'dxil.dll', 'libcef.dll', 'libegl.dll',
            'libglesv2.dll', 'vk_swiftshader.dll', 'vulkan-1.dll')


class CompareError(Exception):
    pass


def binaries(folder):
    """{relative path: PeInfo} of the programs and libraries below folder."""
    found = {}
    for root, dirs, files in os.walk(folder):
        dirs.sort()
        for name in sorted(files):
            if not name.lower().endswith(('.exe', '.dll')):
                continue
            path = os.path.join(root, name)
            relative = os.path.relpath(path, folder).replace(os.sep, '/')
            with open(path, 'rb') as f:
                try:
                    found[relative] = xtalk_extensions.pe_info(f.read(), path)
                except xtalk_extensions.XtalkError as e:
                    raise CompareError(str(e))
    if not found:
        raise CompareError('no .exe or .dll in %s' % folder)
    return found


def read_removed(path):
    """The names and patterns of a --removed file."""
    with open(path, encoding='utf-8') as f:
        lines = [line.split('#')[0].strip() for line in f]
    return [line for line in lines if line]


def unexpected(names, removed):
    """The names that no pattern of removed stands for."""
    return set(n for n in names if not any(fnmatch.fnmatchcase(n, pattern) for pattern in removed))


def names_text(names):
    names = sorted(names)
    shown = ', '.join('`%s`' % n for n in names[:MAX_NAMES])
    return shown + (' and %d more' % (len(names) - MAX_NAMES) if len(names) > MAX_NAMES else '')


def version(pair):
    return '%d.%d' % pair if pair else '?'


def imported(info):
    """{library: set of functions}, the library's name in lower case."""
    return dict((dll.lower(), set(names)) for dll, names in info.imports.items())


def compare_file(before, after):
    """(missing, lines): the exported names that are gone, and what differs."""
    lines = []
    gone, new = before.exports - after.exports, after.exports - before.exports
    if gone:
        lines.append('no longer exports %d: %s' % (len(gone), names_text(gone)))
    if new:
        lines.append('exports %d more: %s' % (len(new), names_text(new)))
    old_needs, new_needs = imported(before), imported(after)
    for dll in sorted(set(old_needs) | set(new_needs)):
        if dll not in old_needs:
            lines.append('needs %s, which it did not: %s' % (dll, names_text(new_needs[dll])))
        elif dll not in new_needs:
            lines.append('no longer needs %s' % dll)
        else:
            more, fewer = new_needs[dll] - old_needs[dll], old_needs[dll] - new_needs[dll]
            if more:
                lines.append('calls %d more of %s: %s' % (len(more), dll, names_text(more)))
            if fewer:
                lines.append('calls %d fewer of %s: %s' % (len(fewer), dll, names_text(fewer)))
    if before.system != after.system:
        lines.append('says it needs Windows %s, before %s' % (version(after.system), version(before.system)))
    for flag in before.flags:
        if flag not in after.flags:
            lines.append('is no longer marked: %s' % flag)
    for flag in after.flags:
        if flag not in before.flags:
            lines.append('is now marked: %s' % flag)
    if before.sections != after.sections:
        lines.append('its sections are %s, before %s' % (' '.join(after.sections), ' '.join(before.sections)))
    return gone, lines


def compare(before, after, removed=()):
    """(missing, lines) for two results of binaries(): missing says that a
    file or a name is gone that removed does not list; the lines are the
    report's list."""
    missing = False
    lines = []
    linkers = collections.Counter()
    same = collections.OrderedDict()
    for name in sorted(set(before) | set(after)):
        base = name.rsplit('/', 1)[-1]
        counts = base.lower() not in CHROMIUM
        if name not in after:
            missing = missing or (counts and bool(unexpected([base], removed)))
            lines.append('- **%s** is gone' % name)
            continue
        if name not in before:
            lines.append('- **%s** is new' % name)
            continue
        linkers[(before[name].linker, after[name].linker)] += 1
        gone, found = compare_file(before[name], after[name])
        missing = missing or (counts and bool(unexpected(gone, removed)))
        if found:
            # A change that many files share is written once, with its files
            same.setdefault(tuple(found), []).append(name)
    for found, files in same.items():
        lines.append('- **%s**' % ', '.join(files))
        lines += ['  - ' + line for line in found]
    for (old, new), count in sorted(linkers.items()):
        if old != new:
            lines.append('- %d file%s linked by version %s, before by %s'
                         % (count, '' if count == 1 else 's', version(new), version(old)))
    return missing, lines


def report(title, before, after, missing, lines):
    both = [n for n in before if n in after]
    text = ['### ' + title, '', '%d programs and libraries in both, %d exported names.'
            % (len(both), sum(len(after[n].exports) for n in both)), '']
    text += lines or ['Nothing they export, need or ask for differs.']
    if missing:
        text += ['', '**A file or an exported name is gone: what was made to use it no longer works.**']
    return '\n'.join(text) + '\n'


def main(argv=None):
    ap = argparse.ArgumentParser(description='What two Windows builds export and need, compared.')
    ap.add_argument('--before', required=True)
    ap.add_argument('--after', required=True)
    ap.add_argument('--title', default='Exported names, and what the programs need')
    ap.add_argument('--removed', metavar='FILE')
    ap.add_argument('--fail-on-missing', action='store_true')
    args = ap.parse_args(argv)
    try:
        before, after = binaries(args.before), binaries(args.after)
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
