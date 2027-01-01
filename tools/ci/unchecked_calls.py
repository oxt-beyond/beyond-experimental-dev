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
"""The calls whose failure nobody looks at only get fewer.

  python3 tools/ci/unchecked_calls.py count
  python3 tools/ci/unchecked_calls.py check --base REF

The note /* UNCHECKED */ stands in front of a call that can fail, mostly for want
of memory, where the code goes on as if it had not.
docs/development/memory-and-failures.md says what to write instead.

count   prints how many of them each part of the repository has.
check   fails when there are more than REF has, and names the files that have got
        more. CI runs it on every pull request, with the main it finds. Code that
        moves to another file takes its notes along: only the sum counts.
"""

import argparse
import collections
import os
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCES = ('*.cpp', '*.h', '*.c', '*.mm', '*.m', '*.hpp', '*.lcb')
# Code of others, which is not for us to change
NOT_OURS = (':!thirdparty', ':!prebuilt', ':!libcpptest/googletest')
# (the second was written in haste, once)
NOTES = ('UNCHECKED', 'UNCKECKED')


class GitError(Exception):
    pass


def count(repo, ref=None):
    """How many notes each file has, in the checkout or at ref."""
    command = ['git', '-C', repo, 'grep', '-o', '-I', '-w']
    for note in NOTES:
        command += ['-e', note]
    if ref is not None:
        command.append(ref)
    r = subprocess.run(command + ['--'] + list(SOURCES) + list(NOT_OURS),
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
    # (1 says that there are none)
    if r.returncode not in (0, 1):
        raise GitError(r.stderr.strip() or 'git grep failed')
    found = collections.Counter()
    for line in r.stdout.splitlines():
        if ref is not None:
            line = line[len(ref) + 1:]
        found[line.rsplit(':', 1)[0]] += 1
    return found


def annotate(text):
    if os.environ.get('GITHUB_ACTIONS') == 'true':
        print('::error::%s' % text)


def main(argv=None, repo=REPO):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest='command', required=True)
    sub.add_parser('count')
    sub.add_parser('check').add_argument('--base', required=True)
    args = parser.parse_args(argv)
    try:
        now = count(repo)
        before = count(repo, args.base) if args.command == 'check' else None
    except GitError as e:
        print('error: %s' % e, file=sys.stderr)
        return 2

    if args.command == 'count':
        parts = collections.Counter()
        for name, notes in now.items():
            parts[name.split('/')[0]] += notes
        for part, notes in sorted(parts.items()):
            print('%6d  %s' % (notes, part))
        print('%6d  in all' % sum(now.values()))
        return 0

    print('%d calls whose failure nobody looks at, and %d at %s' % (
        sum(now.values()), sum(before.values()), args.base))
    if sum(now.values()) <= sum(before.values()):
        return 0
    for name in sorted(now):
        if now[name] > before[name]:
            text = '%s has %d /* UNCHECKED */, and had %d' % (name, now[name], before[name])
            print('MORE ' + text)
            annotate(text)
    print('What to write instead: docs/development/memory-and-failures.md')
    return 1


if __name__ == '__main__':
    sys.exit(main())
