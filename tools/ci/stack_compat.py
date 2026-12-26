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

"""Old stacks, read by two engines: what a new build reads in real stack
files, compared with what the newest release reads in the same files.

  python3 tools/ci/stack_compat.py --before BIN --after BIN
      [--corpus DIR ...] [--no-repo-stacks] [--jobs N] [--timeout SECONDS]
      [--title TEXT] [--fail-on-difference]

BEFORE and AFTER are build output folders with the development engine
(LiveCode-Community), usually the newest release's linux-x86_64 binaries
and this build's. CLAUDE.md asks that a change that could alter what a
script sees be run before and after and the results compared; the engine
tests do that for the behaviours they test, and this does it for real
stacks: legacy stacks must keep opening, and keep what they hold.

The stacks are every binary stack file in the repository (stacks saved by
Revolution 2.7 and 5.5, LiveCode 7, 8 and 9 and OXT-Beyond, in ide/,
ide-support/, tests/ and elsewhere), and the stack files in each --corpus
folder (a collection of old stacks from anywhere). Each one is read by
each engine in an engine of its own, started with -ui, by
tools/ci/stack-compat.livecodescript: loaded with messages locked (none of
its handlers runs; it is never opened or saved), every object written as
text with its properties, custom properties, text and script
(tools/oxt/ide-stack-dump.livecodescript), and each script compiled.

The report, in Markdown, goes to standard output and, in GitHub Actions,
to the job's summary. It lists, for each stack:

- one engine read it and the other did not, crashed or ran out of time;
- a property, custom property, text or script line that differs, or that
  the new build no longer has;
- a script that compiled before and does not now, or the other way round.

A property that only the new build has (a property added since the
release) is not a difference; the report counts them. A difference may be
intended (a fix): list it in the pull request and the release notes, as
CLAUDE.md asks. A stack that the release reads and this build does not
(refused, crashed, ran out of time) is a regression: with
--fail-on-regression the exit status is then 1. With --fail-on-difference
any difference gives 1. The status is 2 when no stack could be compared.
"""

import argparse
import concurrent.futures
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
PROBE = os.path.join(HERE, 'stack-compat.livecodescript')
DUMPER = os.path.join(REPO, 'tools', 'oxt', 'ide-stack-dump.livecodescript')

# The extensions of stack files, binary or script-only, as the IDE opens them
STACK_EXTENSIONS = ('.rev', '.livecode', '.oxtstack', '.mc', '.stack', '.hxtstack')
# Stack files start with one of these: "REVO" and a format version, the
# shell header of a MetaCard or early Revolution stack ("#!/bin/sh"), or
# "script" for a script-only stack, and a HyperCard stack's data fork
# ("STAK" after its length). Anything else (a MacBinary file, a text file)
# is left out
MAGIC = (b'REVO', b'#!', b'script ', b'\xef\xbb\xbfscript ')
MAX_SHOWN = 40


def engine_in(bin_dir):
    for name in ('LiveCode-Community', 'LiveCode-Community.exe',
                 os.path.join('LiveCode-Community.app', 'Contents', 'MacOS', 'LiveCode-Community')):
        path = os.path.join(bin_dir, name)
        if os.path.isfile(path):
            return os.path.abspath(path)
    raise SystemExit('no development engine (LiveCode-Community) in %s' % bin_dir)


def is_stack(path):
    try:
        with open(path, 'rb') as f:
            head = f.read(16)
    except OSError:
        return False
    # a HyperCard stack (its data fork), which the engine imports
    return any(head.startswith(m) for m in MAGIC) or head[4:8] == b'STAK'


def repo_stacks(repo=REPO):
    """The binary stack files that git tracks, as paths in the checkout."""
    out = subprocess.run(['git', 'ls-files', '-z'] + ['*' + e for e in STACK_EXTENSIONS],
                         cwd=repo, stdout=subprocess.PIPE, check=True).stdout.decode('utf-8')
    paths = [p for p in out.split('\0') if p]
    return sorted(p for p in paths if is_stack(os.path.join(repo, p)))


def corpus_stacks(folder):
    found = []
    for root, dirs, files in os.walk(folder):
        dirs.sort()
        for f in sorted(files):
            path = os.path.join(root, f)
            if f.lower().endswith(STACK_EXTENSIONS) and is_stack(path):
                found.append(path)
    return found


def read_stack(engine, stack, out_file, timeout):
    """(status, text): status is "ok", "refused" (the engine could not read
    it; text is its error), "crashed (signal N)" ("crashed (0xC0000005)" on
    Windows), "exit N" or "timed out"."""
    env = dict(os.environ)
    for var in ('DISPLAY', 'WAYLAND_DISPLAY'):
        env.pop(var, None)
    env['OXT_COMPAT_FILE'] = os.path.abspath(stack).replace('\\', '/')
    env['OXT_COMPAT_OUT'] = os.path.abspath(out_file).replace('\\', '/')
    env['OXT_COMPAT_DUMPER'] = DUMPER.replace('\\', '/')
    if os.path.exists(out_file):
        os.remove(out_file)
    try:
        p = subprocess.run([engine, '-ui', PROBE.replace('\\', '/')], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, env=env, timeout=timeout, cwd=os.path.dirname(out_file))
    except subprocess.TimeoutExpired:
        return 'timed out', ''
    text = ''
    if os.path.exists(out_file):
        with open(out_file, encoding='utf-8', errors='replace') as f:
            text = f.read()
    if p.returncode == 0 and text:
        return 'ok', text
    if p.returncode == 2 and text.startswith('FATAL '):
        return 'refused', text[6:].strip()
    if p.returncode < 0:
        return 'crashed (signal %d)' % -p.returncode, ''
    if p.returncode >= 0xC0000000:
        return 'crashed (0x%08X)' % p.returncode, ''   # a Windows exception
    if 128 < p.returncode < 256:
        return 'crashed (signal %d)' % (p.returncode - 128), ''
    return 'exit %d' % p.returncode, p.stdout.decode('utf-8', 'replace').strip()[-300:]


def parse(text):
    """{object label: {key: value}}: the dump's lines of each object, each
    under a key (the property's name, or "script line N"), and the compile
    lines under "compile"."""
    objects = {}
    current = None
    compiling = False
    script_line = 0
    for line in text.splitlines():
        if line == '== compile':
            compiling = True
            continue
        if compiling:
            m = re.match(r'^(.*): (compiles|error .*)$', line)
            if m:
                objects.setdefault(m.group(1), {})['compile'] = m.group(2)
            continue
        if line.startswith('== '):
            current = objects.setdefault(line[3:], {})
            script_line = 0
            continue
        if current is None:
            continue
        if line.startswith('|'):
            script_line += 1
            current['script line %d' % script_line] = line[2:] if line.startswith('| ') else line[1:]
            continue
        key, sep, value = line.partition(': ')
        if not sep:
            key, value = line.rstrip(':'), ''
        current[key] = value
    return objects


def compare(before, after):
    """(differences, added): differences is a list of (label, key, before,
    after), None for a side that has no such key; added counts the keys
    only the new build has on objects both have (new properties)."""
    differences = []
    added = 0
    for label in before:
        if label not in after:
            differences.append((label, '(the object)', 'present', None))
            continue
        b, a = before[label], after[label]
        for key in b:
            if key not in a:
                differences.append((label, key, b[key], None))
            elif a[key] != b[key]:
                differences.append((label, key, b[key], a[key]))
        for key in a:
            if key not in b:
                if key == 'compile' or key.startswith('script line '):
                    differences.append((label, key, None, a[key]))
                else:
                    added += 1
    for label in after:
        if label not in before:
            differences.append((label, '(the object)', None, 'present'))
    return differences, added


def short(value, width=100):
    if value is None:
        return '(none)'
    return value if len(value) <= width else value[:width] + '...'


def compare_stack(before_engine, after_engine, stack, work, timeout):
    """A dict with the stack's outcome on each engine and its differences."""
    base = os.path.join(work, re.sub(r'[^A-Za-z0-9._-]', '_', stack)[-120:])
    os.makedirs(base, exist_ok=True)
    rb = read_stack(before_engine, stack, os.path.join(base, 'before.txt'), timeout)
    ra = read_stack(after_engine, stack, os.path.join(base, 'after.txt'), timeout)
    result = {'stack': stack, 'before': rb[0], 'after': ra[0], 'differences': [], 'added': 0,
              'objects': 0, 'scripts': 0, 'detail': ''}
    if rb[0] == 'ok' and ra[0] == 'ok':
        pb, pa = parse(rb[1]), parse(ra[1])
        result['objects'] = len(pb)
        result['scripts'] = sum(1 for o in pb.values() if 'compile' in o)
        result['differences'], result['added'] = compare(pb, pa)
    elif rb != ra:
        result['detail'] = 'release: %s%s; this build: %s%s' % (
            rb[0], ' (%s)' % short(rb[1]) if rb[0] != 'ok' and rb[1] else '',
            ra[0], ' (%s)' % short(ra[1]) if ra[0] != 'ok' and ra[1] else '')
    return result


def differs(result):
    return result['before'] != result['after'] or bool(result['differences'])


def regressed(result):
    """The release read the stack and this build did not."""
    return result['before'] == 'ok' and result['after'] != 'ok'


def report(results, title):
    lines = ['### %s' % title, '']
    compared = [r for r in results if r['before'] == 'ok' and r['after'] == 'ok']
    changed = [r for r in results if differs(r)]
    lines.append('%d stack files: %d read by both engines (%d objects, %d scripts), %d that differ.'
                 % (len(results), len(compared), sum(r['objects'] for r in compared),
                    sum(r['scripts'] for r in compared), len(changed)))
    neither = [r for r in results if r['before'] != 'ok' and r['before'] == r['after']]
    if neither:
        lines.append('%d read by neither engine, alike: %s.' % (
            len(neither), ', '.join('`%s`' % r['stack'] for r in neither)))
    added = sum(r['added'] for r in compared)
    if added:
        lines.append('%d property values that only this build has (properties added since the release) '
                     'are not differences.' % added)
    lines.append('')
    if not changed:
        lines.append('Every stack reads the same in both engines.')
    for r in changed:
        lines.append('#### `%s`%s' % (r['stack'], ' (REGRESSION: this build cannot read it)' if regressed(r) else ''))
        if r['before'] != r['after']:
            lines.append('- %s' % (r['detail'] or 'release: %s; this build: %s' % (r['before'], r['after'])))
        for label, key, b, a in r['differences'][:MAX_SHOWN]:
            lines.append('- %s: `%s`: `%s` -> `%s`' % (label, key, short(b), short(a)))
        if len(r['differences']) > MAX_SHOWN:
            lines.append('- ... and %d more' % (len(r['differences']) - MAX_SHOWN))
        lines.append('')
    return '\n'.join(lines) + '\n'


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--before', required=True, metavar='BIN', help='the release\'s build output folder')
    ap.add_argument('--after', required=True, metavar='BIN', help='this build\'s build output folder')
    ap.add_argument('--corpus', action='append', default=[], metavar='DIR',
                    help='also every stack file in DIR (repeatable)')
    ap.add_argument('--no-repo-stacks', action='store_true', help='leave out the repository\'s own stacks')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    ap.add_argument('--timeout', type=int, default=120, help='seconds for one engine and stack')
    ap.add_argument('--title', default='Old stacks: the newest release, then this build')
    ap.add_argument('--fail-on-difference', action='store_true')
    ap.add_argument('--fail-on-regression', action='store_true',
                    help='exit 1 when this build cannot read a stack that the release reads')
    args = ap.parse_args(argv)

    before, after = engine_in(args.before), engine_in(args.after)
    stacks = [] if args.no_repo_stacks else [os.path.join(REPO, p) for p in repo_stacks()]
    for folder in args.corpus:
        stacks += corpus_stacks(folder)
    if not stacks:
        print('no stack files')
        return 2
    with tempfile.TemporaryDirectory(prefix='stack-compat-') as work:
        with concurrent.futures.ThreadPoolExecutor(max(1, args.jobs)) as pool:
            results = list(pool.map(lambda s: compare_stack(before, after, s, work, args.timeout), stacks))
    for r in results:
        if r['stack'].startswith(REPO + os.sep):
            r['stack'] = os.path.relpath(r['stack'], REPO).replace('\\', '/')
    text = report(results, args.title)
    sys.stdout.write(text)
    summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if summary:
        with open(summary, 'a', encoding='utf-8') as f:
            f.write(text)
    if not any(r['before'] == 'ok' and r['after'] == 'ok' for r in results):
        print('error: no stack was read by both engines')
        return 2
    if args.fail_on_difference and any(differs(r) for r in results):
        return 1
    if args.fail_on_regression and any(regressed(r) for r in results):
        print('error: this build cannot read a stack that the release reads')
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
