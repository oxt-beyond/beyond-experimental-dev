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

"""How long the IDE's standalone builder takes, and how many commands it
starts, for a build for Mac Intel, Windows and Linux 64 at once.

  python3 tools/ci/standalone_speed_check.py (--install DIR | --package FILE)
      --out DIR [--platform P] [--timeout SECONDS]

A build for those three targets at once took a very long time on an Intel
Mac with macOS 12 (openxtalk.org, Richmond, 2026-11-29). On macOS and
Linux the builder gave each file it copied its permissions and owner, and
looked for a symbolic link, with three shell commands of its own
(revsblibrary __revSBCopyFile), and every shell() starts a process from
the IDE: a build with revBrowser copies some 230 CEF files into each
Windows and Linux standalone, so it started about 700 for each. Since
then a folder copy, and the copy of the CEF files, run those commands
together (revSBBeginShellBatch).

This starts the installed IDE with tools/ci/standalone-speed-check
.livecodescript (through tools/ci/ui_tour.py --script), which builds a
one-button stack, with the builder's progress window on, for each of the
three targets the IDE has an engine for: alone ("plain"), with 200
buttons with scripts for its search for inclusions to read ("scripts"),
and with revBrowser ("browser"). Before it starts, a folder of stand-ins for the
commands the builder runs (STAND_INS) is put first in PATH; each writes
its name into a log and runs the real one, so the commands each build
starts are counted (macOS and Linux; the Windows builder runs none).

It prints how long each build took, its slowest steps and the commands it
ran, and fails when a build fails or writes nothing, when the browser
build ran more than MAX_COMMANDS_PER_TARGET commands for each target (it
ran about 700 before), or when a build took longer than MAX_SECONDS (a
ceiling for a build that hangs, not a measure of speed: the times are
reported for a person to compare). Under GitHub Actions it writes a job
summary. Exit status 0 when every check passes. Only the Python 3
standard library is used (3.8 or later).
"""

import argparse
import collections
import os
import re
import shutil
import stat
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ui_tour  # noqa: E402

SCRIPT = os.path.join(HERE, 'standalone-speed-check.livecodescript')
CASES = ('plain', 'scripts', 'browser')
# the commands the builder starts through shell() on macOS and Linux
# (revsblibrary, revsaveasstandalone): its copies' readlink, chmod, chown
# and cp, the Mac standalone's xattr, codesign, lipo and mv, and the batch
# test [ -L ] runs in the shell itself, so it is not one of them
STAND_INS = ('readlink', 'chmod', 'chown', 'cp', 'mv', 'xattr', 'codesign', 'lipo')
# commands a target's build may start in the browser case: a few for each
# batch and each Mac step, against about 700 for each Windows or Linux
# target when each file took three
MAX_COMMANDS_PER_TARGET = 60
# a build that takes longer than this has hung
MAX_SECONDS = 600

LINE_RE = re.compile(r'^(CASE|PROGRESS|FILES|TARGETS|STEP)\s+(.*)$')


def log(msg=''):
    print(msg, flush=True)


def make_stand_ins(folder, shell_log, path):
    """A folder of stand-ins, one for each of STAND_INS that is on path:
    a shell script that writes its name into shell_log and runs the real
    one with its arguments. Returns the names it made."""
    os.makedirs(folder, exist_ok=True)
    made = []
    for name in STAND_INS:
        real = shutil.which(name, path=path)
        if not real:
            continue
        stand_in = os.path.join(folder, name)
        with open(stand_in, 'w') as f:
            f.write('#!/bin/sh\n'
                    'echo %s >> "$OXT_SPEED_SHELL_LOG"\n'
                    'exec %s "$@"\n' % (name, sh_quote(real)))
        os.chmod(stand_in, os.stat(stand_in).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        made.append(name)
    return made


def sh_quote(text):
    return "'" + text.replace("'", "'\\''") + "'"


def commands_by_case(shell_log):
    """{case: Counter of command names} from the stand-ins' log, between
    the script's "CASE <case> start" and "CASE <case> end" lines."""
    counts = collections.OrderedDict()
    case = None
    try:
        with open(shell_log, encoding='utf-8', errors='replace') as f:
            lines = f.read().splitlines()
    except OSError:
        return counts
    for line in lines:
        words = line.split()
        if len(words) == 3 and words[0] == 'CASE':
            case = words[1] if words[2] == 'start' else None
            if case:
                counts.setdefault(case, collections.Counter())
        elif case and words:
            counts[case][words[0]] += 1
    return counts


def parse_results(lines):
    """What the script wrote: {'targets': [...], 'cases': {case: {...}}}"""
    res = {'targets': [], 'cases': collections.OrderedDict()}
    for line in lines:
        m = LINE_RE.match(line)
        if not m:
            continue
        kind, rest = m.groups()
        if kind == 'TARGETS':
            res['targets'] = [t for t in rest.split(',') if t]
            continue
        words = rest.split(None, 1)
        if not words:
            continue
        case = res['cases'].setdefault(words[0], {'progress': [], 'ms': None, 'files': None, 'step': None})
        tail = words[1] if len(words) > 1 else ''
        if kind == 'CASE' and tail.startswith('end '):
            case['ms'] = int(tail.split()[1])
        elif kind == 'PROGRESS':
            ms, _, step = tail.partition(' ')
            case['progress'].append((int(ms), step))
        elif kind == 'FILES':
            n, size = tail.split()[:2]
            case['files'] = (int(n), int(size))
        elif kind == 'STEP':
            case['step'] = tail
    return res


def slowest_steps(progress, total_ms, n=5):
    """The n steps that took longest: (ms, step), each until the next step
    or the end of the build. A step the builder names again and again
    (it names "Auto detecting library inclusions..." for every object it
    reads) is one step, until the next it names."""
    runs = []
    for ms, step in progress:
        if not runs or runs[-1][1] != step:
            runs.append((ms, step))
    spans = []
    for i, (ms, step) in enumerate(runs):
        end = runs[i + 1][0] if i + 1 < len(runs) else total_ms
        if end is not None:
            spans.append((end - ms, step))
    return sorted(spans, reverse=True)[:n]


def check(res, counts, posix):
    """(report lines, problems)"""
    report, problems = [], []
    targets = res['targets']
    report.append('Targets: %s' % (', '.join(targets) or '(none)'))
    if not targets:
        problems.append('the IDE has an engine for none of MacOSX x86-64, Windows x86-64 and Linux x64')
    for name in CASES:
        case = res['cases'].get(name)
        if not case or case['step'] is None:
            problems.append('the %s build did not run to its end' % name)
            continue
        if case['step'] != 'ok':
            problems.append('the %s build: %s' % (name, case['step']))
        ms = case['ms']
        files = case['files'] or (0, 0)
        cmds = counts.get(name, collections.Counter())
        total = sum(cmds.values())
        report.append('')
        report.append('%s: %s for %d target(s), %d files (%.1f MB), %s' % (
            name, '%.1f s' % (ms / 1000.0) if ms is not None else '?', len(targets), files[0],
            files[1] / 1e6, ('%d commands started (%s)' % (total, ', '.join(
                '%s %d' % kv for kv in sorted(cmds.items()))) if posix else 'no commands counted (Windows)')))
        for span, step in slowest_steps(case['progress'], ms):
            report.append('    %7.1f s  %s' % (span / 1000.0, step))
        if ms is not None and ms > MAX_SECONDS * 1000:
            problems.append('the %s build took %.0f s, more than %d s' % (name, ms / 1000.0, MAX_SECONDS))
        if name == 'browser' and posix and targets and total > MAX_COMMANDS_PER_TARGET * len(targets):
            problems.append('the browser build started %d commands for %d target(s), more than %d for each: '
                            'its copies run a command or more for each file again (%s)' % (
                                total, len(targets), MAX_COMMANDS_PER_TARGET,
                                ', '.join('%s %d' % kv for kv in cmds.most_common(4))))
    return report, problems


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--install', help='an installed layout')
    ap.add_argument('--package', help='a package to extract first')
    ap.add_argument('--platform', help='the layout (default: this machine\'s)')
    ap.add_argument('--out', required=True, help='a folder for the run (emptied first)')
    ap.add_argument('--timeout', type=int, default=1500, help='seconds for the whole run')
    args = ap.parse_args(argv)
    if not args.install and not args.package:
        ap.error('pass --install or --package')

    out = os.path.abspath(args.out)
    tour_out = os.path.join(out, 'ide')
    os.makedirs(out, exist_ok=True)
    shell_log = os.path.join(out, 'commands.txt')
    open(shell_log, 'w').close()
    posix = os.name != 'nt'
    old_path = os.environ.get('PATH', '')
    if posix:
        stand_ins = os.path.join(out, 'stand-ins')
        made = make_stand_ins(stand_ins, shell_log, old_path)
        log('Counting   : %s' % ', '.join(made))
        os.environ['PATH'] = stand_ins + os.pathsep + old_path
    os.environ['OXT_SPEED_SHELL_LOG'] = shell_log
    tour_args = ['--script', SCRIPT, '--out', tour_out, '--timeout', str(args.timeout)]
    if args.install:
        tour_args += ['--install', args.install]
    if args.package:
        tour_args += ['--package', args.package]
    if args.platform:
        tour_args += ['--platform', args.platform]
    try:
        tour_status = ui_tour.main(tour_args)
    finally:
        os.environ['PATH'] = old_path

    lines = ui_tour.read_lines(os.path.join(tour_out, 'tour.txt'))
    res = parse_results(lines)
    report, problems = check(res, commands_by_case(shell_log), posix)
    if tour_status != 0:
        problems.append('the IDE run did not finish cleanly (see the lines above)')
    log('')
    for line in report:
        log(line)
    for msg in problems:
        log('::error title=Standalone build speed::%s' % msg if os.environ.get('GITHUB_ACTIONS')
            else 'problem: %s' % msg)
    summary = os.environ.get('GITHUB_STEP_SUMMARY')
    if summary:
        with open(summary, 'a', encoding='utf-8') as f:
            f.write('### Standalone build speed\n\n```\n%s\n```\n\n%s\n' % (
                '\n'.join(report), '\n'.join('- %s' % p for p in problems) or 'Every check passed.'))
    log('Standalone build speed: %s.' % ('every check passed' if not problems else '%d problems' % len(problems)))
    return 0 if not problems else 1


if __name__ == '__main__':
    sys.exit(main())
