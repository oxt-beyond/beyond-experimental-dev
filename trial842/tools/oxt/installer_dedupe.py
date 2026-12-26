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

"""The Windows installer's files that are byte for byte the same as another
staged file, so that the installer stores each one once and installs the
copies as hard links (the Linux tarball has done both since 0.2.8-dp.2,
tools/oxt/package_dist.py hardlink_plan, which this uses).

  python tools/oxt/installer_dedupe.py STAGE OUTDIR [--shared-cef REL]

writes two files into OUTDIR for tools/ci/build-installer.ps1:

  stored-once.iss  included at the top of [Files] of
                   Installer/oxt-beyond/oxt-beyond.iss (define StoredOnce):
                   StoredOnceExclude, a list of Excludes patterns, one for
                   each copy, which the main entry leaves out, and one
                   entry for each copy whose Source is the first file with
                   the same bytes. Inno Setup compresses a source file
                   named by several entries once (MergeDuplicateFiles, on
                   by default), so the setup program is smaller; every file
                   is installed where it was, with the same bytes.
  hardlinks.txt    "<copy>\\t<first file>" per line, relative to {app}:
                   after installing, Setup replaces each copy with a hard
                   link to the first file (LinkIdenticalFiles in the
                   script's [Code]), so the bytes are on the disk once.
                   Where it cannot (a FAT or exFAT drive, a network share
                   that has no hard links), the copy stays, as before.

Which copies are linked (LINK_ROOTS): only those under Runtime, which
[InstallDelete] removes before every install. An install over an older
version therefore never writes into a file that is linked to another, and
uninstalling removes a link as it removes a file. Every copy found is
stored once, wherever it is, except the files that [Files] installs with
entries of their own (OWN_ENTRIES).

--shared-cef REL is the SharedCefSource that build-installer.ps1 defines
when Externals\\CEF is the runtime's CEF folder REL file for file: the
script then installs Externals\\CEF from REL. A copy whose first file is
in Externals\\CEF is stored from REL's file of the same name, the one the
setup program holds, and a copy in REL of a file in Externals\\CEF needs no
entry (the two are one source already); it is linked all the same.

Nothing that a script sees changes: every file is where it was, with the
bytes it had. A hard-linked file has the date of the file it is linked to,
as in the Linux package.
"""

import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import package_dist  # noqa: E402

# Copies under these folders become hard links (see the module's doc)
LINK_ROOTS = ('Runtime/',)
# Installed by entries of their own in the script's [Files] (with extra
# permissions): never left out of the main entry
OWN_ENTRIES = ('Toolset/palettes/updates/',)
EXTERNALS_CEF = 'Externals/CEF/'


def staged_files(stage):
    """Every file of the stage, as relative paths with forward slashes."""
    out = []
    for dirpath, dirnames, filenames in os.walk(stage):
        dirnames.sort()
        for name in sorted(filenames):
            out.append(os.path.relpath(os.path.join(dirpath, name), stage).replace(os.sep, '/'))
    return out


def plan(stage, shared_cef=None, min_size=package_dist.HARDLINK_MIN_SIZE):
    """(stored, linked): stored is [(copy, source)] for the setup program,
    source the staged file it is compressed from; linked is [(copy,
    first)] for hard links after installing. Paths are relative, with
    forward slashes."""
    shared = shared_cef.replace('\\', '/').strip('/') + '/' if shared_cef else None
    same = package_dist.hardlink_plan(stage, staged_files(stage), min_size)
    stored, linked = [], []
    for copy in sorted(same):
        first = same[copy]
        if copy.startswith(LINK_ROOTS):
            linked.append((copy, first))
        if copy.startswith(OWN_ENTRIES) or first.startswith(OWN_ENTRIES):
            continue
        source = first
        if shared:
            if copy.startswith(EXTERNALS_CEF):
                # Externals\CEF is installed from the shared folder: leave
                # its files to that entry
                continue
            if first.startswith(EXTERNALS_CEF):
                source = shared + first[len(EXTERNALS_CEF):]
                if copy == source:
                    # already one source with its Externals\CEF twin
                    continue
        stored.append((copy, source))
    return stored, linked


def win(rel):
    return rel.replace('/', '\\')


def iss_text(stored):
    """stored-once.iss for plan()'s stored list."""
    for copy, source in stored:
        for path in (copy, source):
            if '"' in path or ',' in path:
                # neither can be written in an Inno Setup string or an
                # Excludes list
                raise ValueError('cannot store %s once: its name has a quote or a comma' % path)
    lines = ['; Generated by tools/oxt/installer_dedupe.py for tools/ci/build-installer.ps1:',
             '; staged files that are byte for byte the same as another, each',
             '; installed from that one so that the setup program stores it once.',
             '#define StoredOnceExclude "%s"' % ''.join(',\\' + win(c) for c, _ in stored)]
    for copy, source in stored:
        folder, name = win(copy).rsplit('\\', 1) if '/' in copy else ('', copy)
        dest = '{app}\\' + folder if folder else '{app}'
        lines.append('Source: "{#StageDir}\\%s"; DestDir: "%s"; DestName: "%s"; Flags: ignoreversion'
                     % (win(source), dest, name))
    return '\n'.join(lines) + '\n'


def links_text(linked):
    return ''.join('%s\t%s\n' % (win(c), win(f)) for c, f in linked)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('stage')
    ap.add_argument('outdir')
    ap.add_argument('--shared-cef', help='SharedCefSource, when build-installer.ps1 defines it')
    args = ap.parse_args(argv)
    stored, linked = plan(args.stage, args.shared_cef)
    os.makedirs(args.outdir, exist_ok=True)
    # CRLF and no BOM: Inno Setup reads both files on Windows
    with open(os.path.join(args.outdir, 'stored-once.iss'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write(iss_text(stored))
    with open(os.path.join(args.outdir, 'hardlinks.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write(links_text(linked))

    def size(rel):
        return os.path.getsize(os.path.join(args.stage, *rel.split('/')))
    print('stored once: %d copies (%s bytes); hard links after installing: %d copies (%s bytes)'
          % (len(stored), '{:,}'.format(sum(size(c) for c, _ in stored)),
             len(linked), '{:,}'.format(sum(size(c) for c, _ in linked))))
    return 0


if __name__ == '__main__':
    sys.exit(main())
