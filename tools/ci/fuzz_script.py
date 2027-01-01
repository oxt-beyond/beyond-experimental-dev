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

"""Gives the script compiler scripts that are damaged at random.

A script that somebody is still writing, or that a damaged stack brings,
may be anything, and the engine compiles it all the same. It must not
crash, or write where it should not.

This takes every handler from the scripts of the repository and lets the
engine's own C++ test, engine/test/test_damaged_scripts.cpp, damage them
and compile them, some thousands each second, in an engine that is built
with the compiler's address checks (.github/workflows/asan.yml, every
night). Nothing is run, only compiled.

A script that ends the test program, or that it does not end with, is a
finding, and so is one that does not compile without a word of why. The
script and what the program printed are written to --out, and the run
exits 1. To compile a finding once more:

  OXT_DAMAGED_ONLY=findings/x.livecodescript test-kernel-standalone --gtest_filter=damaged_scripts.are_*

  python3 tools/ci/fuzz_script.py test-kernel-standalone --minutes 10 --jobs 4 --out findings
"""

import argparse
import concurrent.futures
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))

TEST = 'damaged_scripts.are_compiled_or_refused'
FOLDERS = ('tests', 'ide', 'ide-support', 'extensions')
ENDINGS = ('.livecodescript', '.lc', '.parsertest')
START = re.compile(r'^\s*(?:private\s+)?(?:on|command|function|getprop|setprop|before|after)\s+(\w+)', re.I)
# What gives a script's handlers other names
ALIAS = re.compile(r'^\s*alias\s*"', re.I)
# A longer handler is a list of data, more often than not
LONGEST = 6000
# What the test program starts from; it adds 1 for each 1,000 scripts
SEEDS_OF_A_ROUND = 1000000
# A worker that has found this much has found what there is, again and again
ENOUGH = 20
COUNT = re.compile(r'^(\d+) damaged scripts, (\d+) of them compile$', re.M)


def handlers_of(text):
    """Every handler of a script, from its first line to its last. A line that gives the script's
    handlers other names goes with the handler after it"""
    lines = text.replace('\r\n', '\n').replace('\r', '\n').split('\n')
    found = []
    aliases = []
    i = 0
    while i < len(lines):
        if ALIAS.match(lines[i]):
            aliases.append(lines[i])
        start = START.match(lines[i])
        if start:
            end = re.compile(r'^\s*end\s+%s\b' % re.escape(start.group(1)), re.I)
            last = next((j for j in range(i + 1, len(lines)) if end.match(lines[j])), None)
            if last is not None:
                found.append('\n'.join(aliases + lines[i:last + 1]))
                aliases = []
                i = last
        i += 1
    return found


def scripts_of(repo):
    """The handlers of the repository's scripts, each once, in the same order everywhere"""
    found = {}
    for folder in FOLDERS:
        for path, folders, files in os.walk(os.path.join(repo, folder)):
            folders.sort()
            for name in sorted(files):
                if name.lower().endswith(ENDINGS):
                    with open(os.path.join(path, name), encoding='utf-8', errors='replace') as f:
                        for handler in handlers_of(f.read()):
                            if len(handler) < LONGEST and '\x01' not in handler:
                                found[handler] = None
    return list(found)


def run_round(program, scripts, last, seed, seconds, late):
    """One start of the test program: (how many scripts, how many of them compile, None or
    what went wrong, what the program printed)"""
    if os.path.exists(last):
        os.remove(last)
    env = dict(os.environ, OXT_DAMAGED_SCRIPTS=scripts, OXT_DAMAGED_LAST=last, OXT_DAMAGED_SEED=str(seed),
               OXT_DAMAGED_SECONDS=str(max(1, int(seconds))))
    env.setdefault('ASAN_OPTIONS', 'detect_leaks=0:detect_stack_use_after_return=0:allocator_may_return_null=1')
    # (UndefinedBehaviorSanitizer would go on after a report)
    env.setdefault('UBSAN_OPTIONS', 'halt_on_error=1:print_stacktrace=1:print_summary=1')
    env.pop('OXT_DAMAGED_ONLY', None)
    try:
        result = subprocess.run([program, '--gtest_filter=' + TEST], stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, timeout=seconds + late)
        output, status = result.stdout, result.returncode
    except subprocess.TimeoutExpired as e:
        return 0, 0, 'does not end', (e.stdout or b'').decode('utf-8', 'replace')
    output = output.decode('utf-8', 'replace')
    count = COUNT.search(output)
    done, compiled = (int(count.group(1)), int(count.group(2))) if count else (0, 0)
    if status == 0 and count:
        return done, compiled, None, output
    summary = re.search(r'^SUMMARY: .*$', output, re.M)
    if summary:
        wrong = summary.group(0).strip()
    elif status < 0:
        wrong = 'killed by signal %d' % -status
    elif status == 0:
        wrong = 'the program has no such test'
    else:
        wrong = 'the test failed' if '[  FAILED  ]' in output else 'exit status %d' % status
    return done, compiled, wrong, output


def worker(program, scripts, run_seed, number, deadline, args):
    """Rounds until the deadline: (how many scripts, how many compile, [(name, what went wrong)])"""
    folder = tempfile.mkdtemp(prefix='fuzz-script-')
    done = compiled = 0
    findings = []
    try:
        last = os.path.join(folder, 'last')
        for number_of_round in range(10 ** 6):
            seconds = min(args.round, deadline - time.time())
            if (seconds < 1 and number_of_round > 0) or len(findings) >= ENOUGH:
                break
            seed = (run_seed + (number_of_round * args.jobs + number) * SEEDS_OF_A_ROUND) % 2 ** 32
            count, good, wrong, output = run_round(program, scripts, last, seed, seconds, args.timeout)
            done += count
            compiled += good
            if wrong is not None:
                name = 'script-%d' % seed
                os.makedirs(args.out, exist_ok=True)
                if os.path.exists(last):
                    shutil.copyfile(last, os.path.join(args.out, name + '.livecodescript'))
                with open(os.path.join(args.out, name + '.report'), 'w', encoding='utf-8', newline='\n') as f:
                    f.write('%s\n\n%s' % (wrong, output[-200000:]))
                findings.append((name, wrong))
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    return done, compiled, findings


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('program', help="the engine's C++ tests, such as test-kernel-standalone")
    ap.add_argument('--minutes', type=float, default=10.0, help='how long each worker goes on')
    ap.add_argument('--round', type=float, default=60.0, help='seconds before the program is started anew')
    ap.add_argument('--timeout', type=float, default=120.0,
                    help='seconds that it may need longer than that, before its last script is a finding')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1, help='workers')
    ap.add_argument('--seed', type=int, help='the run seed (default: a new one, printed)')
    ap.add_argument('--out', default='fuzz-findings', help='the folder for what is found')
    ap.add_argument('--repo', default=REPO, help='the checkout with the scripts')
    return ap.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    scripts = scripts_of(args.repo)
    if not scripts:
        print('no script in %s' % args.repo, file=sys.stderr)
        return 2
    run_seed = args.seed if args.seed is not None else random.SystemRandom().getrandbits(32)
    folder = tempfile.mkdtemp(prefix='fuzz-script-')
    try:
        corpus = os.path.join(folder, 'scripts')
        with open(corpus, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\x01'.join(scripts))
        print('Run seed %d: %d handlers, %d worker(s)' % (run_seed, len(scripts), args.jobs))
        sys.stdout.flush()
        deadline = time.time() + args.minutes * 60
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = [pool.submit(worker, os.path.abspath(args.program), corpus, run_seed, n, deadline, args)
                       for n in range(args.jobs)]
            results = [future.result() for future in futures]
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    findings = [finding for _, _, found in results for finding in found]
    print('%d damaged scripts, %d of them compile, %d finding(s)'
          % (sum(r[0] for r in results), sum(r[1] for r in results), len(findings)))
    seen = set()
    for name, what in findings:
        print('%s  %s  %s' % ('FOUND' if what not in seen else 'again', name, what))
        seen.add(what)
    if findings:
        print('The scripts and the reports are in %s.' % args.out)
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
