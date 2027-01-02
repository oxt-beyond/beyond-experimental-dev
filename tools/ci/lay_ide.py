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

"""Lay the IDE of a checkout over an installed OXT-Beyond.

  python3 tools/ci/lay_ide.py (--package FILE | --install DIR) --ide DIR
      [--platform P] [--github-env FILE]

The IDE is scripts and stacks: a change to it shows without a build, on a
Mac and on Windows too, when its files are put where an installed release
has them. This does that, for pictures of the change
(.github/workflows/ui-tour.yml, "ide"): the files of ide/ and ide-support/
that the installed Toolset, Plugins, Extensions and Resources are made of
(tools/oxt/layout.py says where each goes), and the Dictionary's pages,
which its window's scripts work with, with the line ends that a package
has. The engine, the extensions that a build makes and the dictionary's
data stay the release's, and what the checkout no longer has stays too: it
is a look at a change, not the version it will be.

A package is extracted first, into a folder of its own in the runner's
temporary folder. The folder to run is printed, and written to --github-env
as LAYOUT, the option that ui_tour.py and ui_tour_more.py take.
"""

import argparse
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'oxt'))

import layout  # noqa: E402
import package  # noqa: E402
import run_livecode_check as rlc  # noqa: E402

# The Dictionary's pages are the one part of Documentation that is the IDE's
# own; resources/data has what a build makes for them
PARTS = re.compile(r'(Toolset|Plugins|Extensions|Resources)/|Documentation/html_viewer/(?!resources/data/)')


def content(path, target):
    """The file's bytes as a package has them: text with LF line ends."""
    with open(path, 'rb') as f:
        data = f.read()
    return layout._normalise(data) if layout.is_text(target) else data


def lay(checkout, tools):
    """The checkout's IDE over the one in the folder tools: how many files
    it has, and the names of those that were not the same there."""
    pairs, problems = layout.plan_assemble(checkout)
    if problems:
        raise rlc.CheckError('layout.py: ' + '; '.join(problems[:5]))
    pairs = [(target, path) for target, path in pairs if PARTS.match(target)]
    changed = []
    for target, path in pairs:
        data = content(layout.native(checkout, path), target)
        there = layout.native(tools, target)
        if os.path.isfile(there):
            if content(there, target) == data:
                continue
            # (written anew, not into: a file may be linked from elsewhere)
            os.remove(there)
        os.makedirs(os.path.dirname(there), exist_ok=True)
        with open(there, 'wb') as f:
            f.write(data)
        shutil.copymode(layout.native(checkout, path), there)
        changed.append(target)
    return len(pairs), changed


def main(argv=None):
    ap = argparse.ArgumentParser(description='Lay the IDE of a checkout over an installed OXT-Beyond.')
    ap.add_argument('--install', metavar='DIR', help='installed layout')
    ap.add_argument('--package', metavar='FILE', help='a package to extract first')
    ap.add_argument('--ide', required=True, metavar='DIR', help='the checkout')
    ap.add_argument('--platform', choices=list(package.PLATFORMS),
                    help='the layout (default: this machine\'s, %s)' % rlc.default_platform())
    ap.add_argument('--github-env', metavar='FILE', help='where LAYOUT=--install=<folder> is added')
    args = ap.parse_args(argv)
    args.bin_dir = args.engine = None
    try:
        if not os.path.isdir(os.path.join(args.ide, 'ide', 'Toolset')):
            raise rlc.CheckError('%s has no ide/Toolset' % args.ide)
        found = rlc.find_layout(args, package.PLATFORMS[args.platform or rlc.default_platform()], [])
        if not os.path.isdir(os.path.join(found.tools, 'Toolset')):
            raise rlc.CheckError('%s has no Toolset' % found.tools)
        files, changed = lay(args.ide, found.tools)
    except (rlc.CheckError, OSError) as e:
        sys.stderr.write('%s: %s\n' % (os.path.basename(__file__), e))
        return 1
    print('%d of the IDE\'s %d files are not the ones of %s:' % (len(changed), files, os.path.basename(found.source)))
    for name in changed:
        print('  ' + name)
    print(found.root)
    if args.github_env:
        with open(args.github_env, 'a', encoding='utf-8') as f:
            f.write('LAYOUT=--install=%s\n' % found.root)
    return 0


if __name__ == '__main__':
    sys.exit(main())
