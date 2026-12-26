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

"""Old stacks, read and saved by two engines: what a new build reads in real
stack files and writes for them, compared with what the newest release does
with the same files.

  python3 tools/ci/stack_compat.py --before BIN --after BIN
      [--corpus DIR ...] [--no-repo-stacks] [--no-made-stacks]
      [--leave-out PATH ...] [--formats LIST] [--screen] [--jobs N] [--timeout SECONDS]
      [--title TEXT] [--fail-on-regression] [--fail-on-difference]
  python3 tools/ci/stack_compat.py --before-livecode [--cache DIR] --after BIN ...

BEFORE and AFTER are build output folders, usually the newest release's
linux-x86_64 binaries and this build's, or an engine's own file. In a folder
it is the development engine (LiveCode-Community), or with --screen the one
of standalones: on a desktop the development engine starts its IDE, and not
a script that it is given. CLAUDE.md asks that a change that could alter
what a script sees be run before and after and the results compared; the
engine tests do that for the behaviours they test, and this does it for real
stacks: legacy stacks must keep opening, and keep what they hold, and what
is saved must open in older versions too.

--before-livecode takes LiveCode Community 9.6.3 for BEFORE, the last one
that LiveCode released: its 32-bit engine for the system, from the package
that the check of old externals downloads (tools/ci/old_externals_check.py),
so AFTER must be a 32-bit build. It is the engine of standalones. On Windows
both engines then run without -ui, as with --screen: with it, LiveCode takes
the name of the font that an object has when it names none from memory that
is not its own, and saves random characters (OXT-Beyond has had that repaired
since October 2026).

The stacks are every binary stack file in the repository (stacks saved by
Revolution 2.7 and 5.5, LiveCode 7, 8 and 9 and OXT-Beyond, in ide/,
ide-support/, tests/ and elsewhere), the stack files in each --corpus
folder (a collection of old stacks from anywhere), and those that BEFORE
makes for this (tools/ci/stack-compat-make.livecodescript, unless
--no-made-stacks): one with everything that a stack file can hold, saved in
each format that is written, and one of each format of MetaCard's that is
only read. So the old engine itself says what is in them. Each one is read by
each engine in an engine of its own, started with -ui, by
tools/ci/stack-compat.livecodescript: loaded with messages locked (none of
its handlers runs; it is never opened, and nothing is saved over it), every
object written as text with its properties, custom properties, text and script
(tools/oxt/ide-stack-dump.livecodescript), and each script compiled. Then it
is saved, into files that are deleted afterwards, in every format that the
engine writes (--formats) and as it is when a script names no format.

The report, in Markdown, goes to standard output and, in GitHub Actions,
to the job's summary (how far the work has got goes to standard error). It
lists, for each stack:

- one engine read it and the other did not, crashed or ran out of time;
- a property, custom property, text or script line that differs, or that
  the new build no longer has;
- a script that compiled before and does not now, or the other way round;
- one engine saved it in a format and the other did not, or the two files
  are not the same, byte for byte. Each engine then reads both files, and
  the report says what each finds in the new build's that is not in the
  other: the release's answer is what people see who open the stack in an
  older version.

A property that only the new build has (a property added since the
release) is not a difference; the report counts them. A difference may be
intended (a fix): list it in the pull request and the release notes, as
CLAUDE.md asks. A regression is a stack that the release reads or saves and
this build does not (refused, crashed, ran out of time), or a file that this
build saved and the release cannot read, though it reads its own of that
stack: with --fail-on-regression the exit status is then 1. With
--fail-on-difference any difference gives 1. The status is 2 when no stack
could be compared.
"""

import argparse
import collections
import concurrent.futures
import filecmp
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
PROBE = os.path.join(HERE, 'stack-compat.livecodescript')
DUMPER = os.path.join(REPO, 'tools', 'oxt', 'ide-stack-dump.livecodescript')
MAKER = os.path.join(HERE, 'stack-compat-make.livecodescript')
# Where the script libraries of MAKER are, and the pictures and sounds that they use
MAKER_LIBRARIES = os.path.join(REPO, 'tests', 'lcs-input-files')

# The extensions of stack files, binary or script-only, as the IDE opens them
STACK_EXTENSIONS = ('.rev', '.livecode', '.oxtstack', '.mc', '.stack', '.hxtstack')
# Stack files start with one of these: "REVO" and a format version, the
# shell header of a MetaCard or early Revolution stack ("#!/bin/sh"), or
# "script" for a script-only stack, and a HyperCard stack's data fork
# ("STAK" after its length). Anything else (a MacBinary file, a text file)
# is left out
MAGIC = (b'REVO', b'#!', b'script ', b'\xef\xbb\xbfscript ')
MAX_SHOWN = 40
WINDOWS = os.name == 'nt'

# The engines of a build output folder, by whether they are to run as on a
# desktop: the IDE's, and the one of standalones
ENGINES = {
    False: ('LiveCode-Community', 'LiveCode-Community.exe',
            os.path.join('LiveCode-Community.app', 'Contents', 'MacOS', 'LiveCode-Community')),
    True: ('standalone-community', 'standalone-community.exe',
           os.path.join('Standalone-Community.app', 'Contents', 'MacOS', 'Standalone-Community')),
}

# How far it has got is said after each so many stacks, and an engine that got
# to the end with none of so many first ones is not tried with the others
SAY_EVERY = 20
GIVE_UP_AFTER = 8

# The formats of stack files that an engine writes, all those that "save stack
# ... with format" takes, and "default" for a script that names none
FORMATS = ('default', '2.4', '2.7', '5.5', '7.0', '8.0', '8.1')

# The two engines, and what the report calls them
SIDES = ('before', 'after')
RELEASE = {'before': 'the release', 'after': 'this build'}
LIVECODE = {'before': 'LiveCode 9.6.3', 'after': 'this build'}

# What an engine made of a stack: the status and the text of read_stack, and
# how saving it went, by format ("saved", or what the engine said or did
# instead; a format that it did not get to is not there)
Read = collections.namedtuple('Read', 'status text saved')

# A format in which the two engines do not save a stack alike: how so, whether
# that is a regression, and what each of them (by side) reads differently in
# the new build's file, as compare() gives it
Save = collections.namedtuple('Save', 'format how regression differences')


def command(engine, screen=False):
    """How to start an engine, before the name of a script: with no windows
    and no screen, or as on a desktop."""
    return [engine] if screen else [engine, '-ui']


def engine_in(bin_dir, screen=False):
    if os.path.isfile(bin_dir):
        return os.path.abspath(bin_dir)
    for name in ENGINES[screen]:
        path = os.path.join(bin_dir, name)
        if os.path.isfile(path):
            return os.path.abspath(path)
    raise SystemExit('no %s engine (%s) in %s' % (
        'standalone' if screen else 'development', ENGINES[screen][0], bin_dir))


def livecode_engine(after, folder, cache):
    """LiveCode 9.6.3's engine for the system and the processor of a build's
    engine."""
    import old_externals_check as old   # (nothing else here needs it)
    kind, has = old.binfmt.arch_of(after)
    for system in (old.WINDOWS, old.LINUX):
        if system.format == kind:
            try:
                return old.fetch_livecode(system, has[0], os.path.join(folder, 'livecode'),
                                          cache or os.path.join(folder, 'cache'))
            except old.CheckError as e:
                raise SystemExit(str(e))
    raise SystemExit('%s is for no system that there is an engine of LiveCode for here' % after)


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


def environment(engine, **variables):
    """The environment for an engine (as command() has it), with some
    variables more; a path is as a script has it."""
    env = dict(os.environ)
    if '-ui' in engine:
        for var in ('DISPLAY', 'WAYLAND_DISPLAY'):
            env.pop(var, None)
    env.update((name, value.replace('\\', '/')) for name, value in variables.items())
    return env


def make_stacks(engine, folder, timeout):
    """Has an engine (as command() has it) make the stacks of MAKER in a new
    folder: their paths."""
    os.makedirs(folder)
    env = environment(engine, OXT_COMPAT_LIBRARIES=MAKER_LIBRARIES, OXT_COMPAT_MAKE_IN=os.path.abspath(folder),
                      OXT_COMPAT_FORMATS=','.join(form for form in FORMATS if form != 'default'))
    try:
        p = subprocess.run(engine + [MAKER.replace('\\', '/')], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           env=env, timeout=timeout, cwd=folder)
        ended, said = ending(p), p.stdout.decode('utf-8', 'replace').strip().splitlines()[-1:]
    except subprocess.TimeoutExpired:
        ended, said = 'timed out', []
    if ended != 'exit 0':
        raise SystemExit('%s could not make the stacks of %s: %s' % (
            engine[0], os.path.basename(MAKER), ', '.join([ended] + said)))
    return corpus_stacks(folder)


def ending(p):
    """How an engine ended: "crashed (signal N)" ("crashed (0xC0000005)" on
    Windows) or "exit N"."""
    if p.returncode < 0:
        return 'crashed (signal %d)' % -p.returncode
    if p.returncode >= 0xC0000000:
        return 'crashed (0x%08X)' % p.returncode   # a Windows exception
    # (an engine that crashes on Linux says so, and exits with -1)
    said = re.search(rb'exiting on signal (\d+)', p.stdout or b'')
    if said and p.returncode == 255:
        return 'crashed (signal %d)' % int(said.group(1))
    if 128 < p.returncode < 255:
        return 'crashed (signal %d)' % (p.returncode - 128)
    return 'exit %d' % p.returncode


def read_stack(engine, stack, out_file, timeout, save_in=None, formats=()):
    """What an engine (as command() has it) reads in a stack file and, with a
    folder to save it in, how saving it went in each of the formats: a Read.
    Its status is "ok", "refused" (the engine could not read it; the text is
    its error), "timed out" or as ending() has it."""
    env = environment(engine, OXT_COMPAT_FILE=os.path.abspath(stack), OXT_COMPAT_OUT=os.path.abspath(out_file),
                      OXT_COMPAT_DUMPER=DUMPER)
    if save_in and formats:
        os.makedirs(save_in, exist_ok=True)
        env['OXT_COMPAT_SAVE_IN'] = os.path.abspath(save_in).replace('\\', '/')
        env['OXT_COMPAT_FORMATS'] = ','.join(formats)
    if os.path.exists(out_file):
        os.remove(out_file)
    try:
        p = subprocess.run(engine + [PROBE.replace('\\', '/')], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, env=env, timeout=timeout, cwd=os.path.dirname(out_file))
    except subprocess.TimeoutExpired:
        p = None
    text = ''
    if os.path.exists(out_file):
        with open(out_file, encoding='utf-8', errors='replace') as f:
            text = f.read()
    ended = 'timed out' if p is None else ending(p)
    text, saving, lines = text.partition('\n== save\n')
    if ended == 'exit 0' and text:
        return Read('ok', text, parse_saved(lines))
    if saving:
        # It has read the stack, and ended in the first format that the text
        # does not name (or as it quit, when there is none)
        saved = parse_saved(lines)
        left = [form for form in formats if form not in saved]
        if left:
            saved[left[0]] = ended
            return Read('ok', text, saved)
    if ended == 'exit 2' and text.startswith('FATAL '):
        return Read('refused', text[6:].strip(), {})
    said = ' '.join(p.stdout.decode('utf-8', 'replace').split())[-300:] if ended.startswith('exit ') else ''
    return Read(ended, said, {})


def parse_saved(text):
    """{format: "saved", or the engine's error}"""
    saved = {}
    for line in text.splitlines():
        form, _, how = line.partition(': ')
        saved[form] = how
    return saved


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


def compare(before, after, one_engine=False):
    """(differences, added): differences is a list of (label, key, before,
    after), None for a side that has no such key; added counts the keys
    only the new build has on objects both have (new properties). When one
    engine read both, such a key is a difference too."""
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
                if one_engine or key == 'compile' or key.startswith('script line '):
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


def short_pair(before, after, width=100):
    """Two values that differ, each cut to a part that shows where."""
    if before is None or after is None:
        return short(before, width), short(after, width)
    at = next((i for i, (b, a) in enumerate(zip(before, after)) if b != a), min(len(before), len(after)))
    start = at - 20 if at > width - 20 else 0
    return tuple(('...' if start else '') + short(value[start:], width) for value in (before, after))


def saved_file(base, side, form):
    return os.path.join(base, side, form + '.livecode')


def compare_saves(engines, base, saved, formats, timeout, names):
    """(the number of files that are the same, [Save, ...], what neither
    engine saves: "7.0 (error ...)", ...) for one stack that both read:
    engines and saved (what a Read has of it) by side."""
    same = 0
    found = []
    neither = []
    for form in formats:
        hows = [saved[side].get(form, 'not tried, it had ended') for side in SIDES]
        if hows[0] != hows[1]:
            found.append(Save(form, '%s: %s; %s: %s' % (names['before'], short(hows[0]), names['after'], short(hows[1])),
                              hows[0] == 'saved', {}))
        elif hows[0] == 'saved':
            files = [saved_file(base, side, form) for side in SIDES]
            if filecmp.cmp(files[0], files[1], shallow=False):
                same += 1
            else:
                found.append(compare_files(engines, base, form, files, timeout, names))
        else:
            neither.append('%s (%s)' % (form, short(hows[0])))
    return same, found, neither


def compare_files(engines, base, form, files, timeout, names):
    """The Save for two files that are not the same: each engine reads both."""
    with open(files[0], 'rb') as f, open(files[1], 'rb') as g:
        data = [f.read(), g.read()]
    at = next((i for i, (x, y) in enumerate(zip(*data)) if x != y), min(len(data[0]), len(data[1])))
    how = 'the files differ, from byte %d on (%d and %d bytes)' % (at + 1, len(data[0]), len(data[1]))
    regression = False
    differences = {}
    for side in SIDES:
        reads = [read_stack(engines[side], path, os.path.join(base, 'again.txt'), timeout) for path in files]
        if reads[0].status == reads[1].status == 'ok':
            changed, _ = compare(parse(reads[0].text), parse(reads[1].text), one_engine=True)
            if changed:
                differences[side] = changed
        elif reads[0][:2] != reads[1][:2]:
            how += '; %s reads the first (%s) and not the second (%s) as it should' % (
                names[side], reads[0].status, reads[1].status)
            regression = regression or reads[0].status == 'ok'
    return Save(form, how, regression, differences)


def compare_stack(before_engine, after_engine, stack, work, timeout, formats=(), names=RELEASE):
    """A dict with the stack's outcome on each engine and its differences."""
    base = tempfile.mkdtemp(dir=work)
    engines = {'before': before_engine, 'after': after_engine}
    reads = {side: read_stack(engines[side], stack, os.path.join(base, side + '.txt'), timeout,
                              os.path.join(base, side), formats) for side in SIDES}
    rb, ra = reads['before'], reads['after']
    result = {'stack': stack, 'before': rb.status, 'after': ra.status, 'differences': [], 'added': 0,
              'objects': 0, 'scripts': 0, 'detail': '', 'same': 0, 'saves': [], 'unsaved': []}
    if rb.status == 'ok' and ra.status == 'ok':
        pb, pa = parse(rb.text), parse(ra.text)
        result['objects'] = len(pb)
        result['scripts'] = sum(1 for o in pb.values() if 'compile' in o)
        result['differences'], result['added'] = compare(pb, pa)
        result['same'], result['saves'], result['unsaved'] = compare_saves(
            engines, base, {side: reads[side].saved for side in SIDES}, formats, timeout, names)
    elif rb[:2] != ra[:2]:
        result['detail'] = '%s; %s' % tuple(
            '%s: %s%s' % (names[side], reads[side].status,
                          ' (%s)' % short(reads[side].text) if reads[side].status != 'ok' and reads[side].text else '')
            for side in SIDES)
    # (what is saved of all stacks together is more than half a gigabyte)
    shutil.rmtree(base, ignore_errors=True)
    return result


def compare_all(stacks, compare, jobs, names=RELEASE):
    """What compare(stack) has of each stack, several at a time. When one of
    the engines runs out of time or crashes with each of the first stacks, it
    is not the stacks (it may be waiting for someone to close a window, say),
    and the others, which could take hours, are left out."""
    results = []
    started = time.monotonic()
    first, others = stacks[:GIVE_UP_AFTER], stacks[GIVE_UP_AFTER:]
    with concurrent.futures.ThreadPoolExecutor(max(1, jobs)) as pool:
        for some in (first, others):
            for result in pool.map(compare, some):
                results.append(result)
                if len(results) % SAY_EVERY == 0:
                    say('%d of %d stacks, %d seconds' % (len(results), len(stacks), time.monotonic() - started))
            stuck = [side for side in SIDES if all(r[side] not in ('ok', 'refused') for r in results)]
            if some is first and others and stuck:
                say('%s got to the end with none of the first %d stacks (%s): the others are not tried'
                    % (names[stuck[0]], len(first), results[-1][stuck[0]]))
                break
    return results


def say(text):
    sys.stderr.write(text + '\n')
    sys.stderr.flush()


def differs(result):
    return result['before'] != result['after'] or bool(result['differences'] or result['saves'])


def regression(result):
    """What this build cannot do with the stack that the release can, or ''."""
    if result['before'] == 'ok' and result['after'] != 'ok':
        return 'this build cannot read it'
    worse = [save.format for save in result['saves'] if save.regression]
    return 'saving it in format %s' % ', '.join(worse) if worse else ''


def report(results, title, names=RELEASE):
    lines = ['### %s' % title, '']
    compared = [r for r in results if r['before'] == 'ok' and r['after'] == 'ok']
    changed = [r for r in results if differs(r)]
    unlike = sum(1 for r in compared if r['differences'])
    lines.append('%d stack files: %d read by both engines (%d objects, %d scripts), %s.'
                 % (len(results), len(compared), sum(r['objects'] for r in compared),
                    sum(r['scripts'] for r in compared), '%d of them not alike' % unlike if unlike else 'all alike'))
    same, saves = sum(r['same'] for r in compared), sum(len(r['saves']) for r in compared)
    if same or saves:
        lines.append('Saved by both engines in every format: %d files, %s.' % (
            same + saves, '%d of them not alike' % saves if saves else 'all the same, byte for byte'))
    unsaved = [r for r in compared if r['unsaved']]
    if unsaved:
        lines.append('Not saved by either engine, alike: %s.' % (
            '; '.join('`%s` in %s' % (r['stack'], ', '.join(r['unsaved'])) for r in unsaved)))
    neither = [r for r in results if r['before'] != 'ok' and r['before'] == r['after']]
    if neither:
        lines.append('%d read by neither engine, alike: %s.' % (
            len(neither), ', '.join('`%s`' % r['stack'] for r in neither)))
    gained = [r for r in results if r['before'] != 'ok' and r['after'] == 'ok']
    if gained:
        lines.append('%d read by %s and not by %s: %s.' % (
            len(gained), names['after'], names['before'],
            ', '.join('`%s` (%s)' % (r['stack'], r['before']) for r in gained)))
    added = sum(r['added'] for r in compared)
    if added:
        lines.append('%d property values that only %s has (properties added since %s) '
                     'are not differences.' % (added, names['after'], names['before']))
    lines.append('')
    if not changed:
        lines.append('Every stack is the same in both engines.')
    for r in changed:
        if r['before'] != 'ok' and r['after'] == 'ok':
            continue
        lines.append('#### `%s`%s' % (r['stack'], ' (REGRESSION: %s)' % regression(r) if regression(r) else ''))
        if r['before'] != r['after']:
            lines.append('- %s' % (r['detail'] or '%s: %s; %s: %s' % (
                names['before'], r['before'], names['after'], r['after'])))
        lines += describe(r['differences'], '')
        shown = None
        for save in r['saves']:
            lines.append('- saved in format %s: %s' % (save.format, save.how))
            if save.differences and shown and save.differences == shown.differences:
                lines.append('  - read as in format %s' % shown.format)
                continue
            for side in SIDES:
                if side in save.differences:
                    lines.append('  - what %s reads in the file of %s, in place of that of %s:' % (
                        names[side], names['after'], names['before']))
                    lines += describe(save.differences[side], '    ')
            shown = save
        lines.append('')
    return '\n'.join(lines) + '\n'


def describe(differences, indent):
    lines = ['%s- %s: `%s`: `%s` -> `%s`' % ((indent, label, key) + short_pair(b, a))
             for label, key, b, a in differences[:MAX_SHOWN]]
    if len(differences) > MAX_SHOWN:
        lines.append('%s- ... and %d more' % (indent, len(differences) - MAX_SHOWN))
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    before = ap.add_mutually_exclusive_group(required=True)
    before.add_argument('--before', metavar='BIN', help='the release\'s build output folder, or an engine')
    before.add_argument('--before-livecode', action='store_true',
                        help='LiveCode Community 9.6.3 in its place, for a 32-bit build')
    ap.add_argument('--after', required=True, metavar='BIN', help='this build\'s build output folder, or an engine')
    ap.add_argument('--corpus', action='append', default=[], metavar='DIR',
                    help='also every stack file in DIR (repeatable)')
    ap.add_argument('--no-repo-stacks', action='store_true', help='leave out the repository\'s own stacks')
    ap.add_argument('--no-made-stacks', action='store_true', help='leave out the stacks that BEFORE makes for this')
    ap.add_argument('--leave-out', action='append', default=[], metavar='PATH',
                    help='leave out a stack of the repository, or those of a folder (repeatable)')
    ap.add_argument('--formats', default=','.join(FORMATS), metavar='LIST',
                    help='the formats to save each stack in, or nothing to only read them (%(default)s)')
    ap.add_argument('--screen', action='store_true',
                    help='run the engines (those of standalones) as on a desktop, not with -ui '
                         '(on Linux an X server must be there)')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    ap.add_argument('--timeout', type=int, default=120, help='seconds for one engine and stack')
    ap.add_argument('--cache', metavar='DIR', help='keep the package with LiveCode\'s engine here')
    ap.add_argument('--title', help='the heading of the report')
    ap.add_argument('--fail-on-difference', action='store_true')
    ap.add_argument('--fail-on-regression', action='store_true',
                    help='exit 1 when this build cannot read or save a stack that the release does, or '
                         'saves one so that the release cannot read it')
    args = ap.parse_args(argv)
    # (the report can have a text of a stack, in letters that Windows' code page has not)
    if isinstance(sys.stdout, io.TextIOWrapper):
        sys.stdout.reconfigure(encoding='utf-8', errors='replace')

    stacks = [] if args.no_repo_stacks else [
        os.path.join(REPO, p) for p in repo_stacks()
        if not any(p == out or p.startswith(out.rstrip('/') + '/') for out in args.leave_out)]
    for folder in args.corpus:
        stacks += corpus_stacks(folder)
    if not stacks and args.no_made_stacks:
        print('no stack files')
        return 2
    names = LIVECODE if args.before_livecode else RELEASE
    formats = [f for f in args.formats.split(',') if f]
    screen = args.screen or args.before_livecode and WINDOWS
    after = engine_in(args.after, screen)
    work = tempfile.mkdtemp(prefix='stack-compat-')
    made = []
    try:
        before = livecode_engine(after, work, args.cache) if args.before_livecode else engine_in(args.before, screen)
        engines = command(before, screen), command(after, screen)
        if not args.no_made_stacks:
            made = make_stacks(engines[0], os.path.join(work, 'made'), args.timeout)
        results = compare_all(
            stacks + made, lambda s: compare_stack(engines[0], engines[1], s, work, args.timeout, formats, names),
            args.jobs, names)
    finally:
        # (Windows keeps the file of an engine that has only just ended)
        shutil.rmtree(work, ignore_errors=True)
    for r in results:
        if r['stack'].startswith(REPO + os.sep):
            r['stack'] = os.path.relpath(r['stack'], REPO).replace('\\', '/')
        elif r['stack'] in made:
            r['stack'] = '%s, made by %s' % (os.path.splitext(os.path.basename(r['stack']))[0], names['before'])
    text = report(results, args.title or 'Old stacks: %s, then this build' % (
        'the newest release' if names is RELEASE else names['before']), names)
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
    worse = [r for r in results if regression(r)]
    if args.fail_on_regression and worse:
        print('error: %d stacks that %s reads and saves, and this build does not (REGRESSION, above)'
              % (len(worse), names['before']))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
