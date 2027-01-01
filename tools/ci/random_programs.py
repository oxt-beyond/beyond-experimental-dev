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

"""Runs programs of the script language that are made at random.

No list of tests has every order in which a script may do things, and what
a value has gone through before decides which way the engine takes with it.
So this makes programs that nobody would write, runs them in the engine,
and looks at how that ends. Each of them ends by itself and tells what its
variables hold then. The same seed and number make the same program again.

With one engine, a program that ends the engine, or does not end, is a
finding. An engine that is built with the compiler's address checks also
stops where another one would go on with memory that is not its own: that
is how .github/workflows/asan.yml runs this every night.

  python3 tools/ci/random_programs.py linux-x86_64-bin/standalone-community --minutes 10

With --against, another engine runs the same programs, and what gives
something else there is a finding too. A change to the language needs such a
comparison with the engine before it ("Keeping old stacks working" in
CONTRIBUTING.md):

  python3 tools/ci/random_programs.py NEW/standalone-community --against OLD/standalone-community --programs 5000

There are programs of five kinds. "language" (random_language.py) changes the
values of variables with all that the language has for it. "behaviors"
(random_behaviors.py) changes objects and their behaviors in the middle of
their handlers. "files" (random_files.py) opens, reads, writes, renames and
deletes a few files and folders in every order, each program in a folder of
its own. "pictures" (random_pictures.py) gives images damaged pictures, turns
and crops these, writes them in other formats, and shows them in fields,
buttons and graphics. "objects" (random_objects.py) changes groups, fields,
pictures, menus and windows. An engine has no windows here, but with --xvfb
(on Linux) it has a screen of its own for them.

Each finding is written to --out as the shortest program that still shows
it, with what the engines gave, and the run exits 1. To run one program
again and see what it gives:

  python3 tools/ci/random_programs.py ENGINE --only SEED:NUMBER
"""

import argparse
import concurrent.futures
import contextlib
import itertools
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time

import random_behaviors
import random_files
import random_language
import random_objects
import random_pictures
import run_engine_tests

CI = os.path.dirname(os.path.abspath(__file__))

KINDS = {'language': random_language, 'behaviors': random_behaviors, 'files': random_files,
         'pictures': random_pictures, 'objects': random_objects}

# What an engine with address checks needs (.github/workflows/asan.yml says why), and
# two for this: the checks report a signal themselves, before the engine's own handler
# ends it, and a block of more than two gigabytes is refused like any other that the
# system has no room for
ASAN_OPTIONS = ('detect_leaks=0:detect_stack_use_after_return=0:allocator_may_return_null=1:'
                'verify_asan_link_order=0:exitcode=86:handle_segv=2:max_allocation_size_mb=2000')

# And one with UndefinedBehaviorSanitizer, which would go on after a report: it ends there,
# so that the program it was in is a finding
UBSAN_OPTIONS = 'halt_on_error=1:print_stacktrace=1:print_summary=1:exitcode=86'

# As many findings as are made shorter and written down. One cause has many, as a rule
MOST = 20


class Given:
    """What a program gave: the text, and None or how the engine ended in it, with what it said"""

    def __init__(self, text, ended=None, said=''):
        self.text = text
        self.ended = ended
        self.said = said


def how_it_ended(status, said):
    """One line for the way in which an engine has ended, the same for the same cause"""
    summary = re.search(r'^SUMMARY: (.*)$', said, re.M)
    if summary:
        return re.sub(r'0x[0-9a-f]+', '0x', summary.group(1)).strip()
    last = said.strip().split('\n')[-1] if status else ''
    what = 'killed by signal %d' % -status if status < 0 else 'exit status %d' % status
    return what + (': ' + re.sub(r'\S*/', '', last)[:200] if last else '')


def run(engine, kind, programs, args):
    """{name: Given} for [(name, how, lines)]

    The engine runs them one after another, and writes the name of each to a file before it
    starts it: so the one that it has ended in is known, and another engine goes on behind it."""
    given = {}
    todo = list(programs)
    environment = dict(os.environ, TZ='UTC', LANG='C.UTF-8', LC_ALL='C.UTF-8')
    environment.setdefault('ASAN_OPTIONS', ASAN_OPTIONS)
    environment.setdefault('UBSAN_OPTIONS', UBSAN_OPTIONS)
    environment.pop('DISPLAY', None)
    environment.pop('RANDOM_PROGRAMS_FORMS', None)
    if args.forms:
        environment['RANDOM_PROGRAMS_FORMS'] = '1'
    while todo:
        folder = tempfile.mkdtemp(prefix='random-programs-')
        path = os.path.join(folder, 'programs')
        status = None
        try:
            with open(path, 'w', encoding='utf-8', newline='\n') as f:
                f.write('\n' + ''.join('@@@ %s %s\n%s\n' % (name, how, kind.text_of(how, lines))
                                       for name, how, lines in todo))
            with run_engine_tests.Screen() if args.xvfb else contextlib.nullcontext() as screen:
                own = {'RANDOM_PROGRAMS': path}
                if screen:
                    own['DISPLAY'] = screen
                try:
                    result = subprocess.run([engine] + ([] if screen else ['-ui']) + [os.path.join(CI, kind.RUNNER)],
                                            stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                            cwd=folder, env=dict(environment, **own), timeout=args.timeout)
                    output, said, status = result.stdout, result.stderr, result.returncode
                except subprocess.TimeoutExpired as e:
                    output, said = e.stdout or b'', e.stderr or b''
            at = ''
            if os.path.exists(path + '.at'):
                with open(path + '.at', encoding='utf-8') as f:
                    at = f.read()
        finally:
            shutil.rmtree(folder)
        output = output.decode('utf-8', 'backslashreplace').replace('\r\n', '\n')
        # (The folder has another name each time, and a program can write it: it is in the long id of
        # an object. That is no difference between two engines)
        output = output.replace(os.path.basename(folder), 'random-programs')
        said = said.decode('utf-8', 'backslashreplace')
        parts = re.split(r'(?m)^### (\S+)\n', output)
        if status != 0:
            # (What the last one has written may be cut off)
            parts = parts[:-2]
        for name, text in zip(parts[1::2], parts[2::2]):
            given[name] = Given(text.strip('\n'))
        if status == 0:
            break
        names = [name for name, _, _ in todo]
        if at not in names:
            raise SystemExit('%s did not start: %s\n%s' % (engine, how_it_ended(status or 0, said), said[-2000:]))
        given[at] = Given('', 'does not end' if status is None else how_it_ended(status, said), said)
        # What the engine had not written yet when it ended is run once more
        behind = names.index(at) + 1
        lost = [one for one in todo[:behind - 1] if one[0] not in given]
        if lost and len(lost) < len(todo):
            given.update(run(engine, kind, lost, args))
        todo = todo[behind:]
    return given


def wrong_with(new, old):
    """None, or what is wrong with what a program gave: in the engine, and in the one that it is
    compared with, or None"""
    if new is None:
        return 'nothing was given'
    if new.ended and not (old and old.ended):
        return new.ended
    if old and (old.ended or old.text != new.text):
        return None if new.ended else 'the other engine: ' + (old.ended or 'something else')
    return None


def try_programs(kind, programs, args):
    """(what is wrong with the last one of these programs, what it gave, what it gave in the
    other engine)"""
    name = programs[-1][0]
    new = run(args.engine, kind, programs, args).get(name)
    old = run(args.against, kind, programs, args).get(name) if args.against else None
    return wrong_with(new, old), new, old


def shortest(parts, still, pool, least=0, until=None):
    """What is left of a list when everything is taken out without which it is still so, or
    as much of it as there is time for"""
    size = len(parts)
    while size > 0:
        at = 0
        while at < len(parts):
            if until and time.time() > until:
                return parts
            # A few at a time: once one can be taken out, the others are tried without it
            places = range(at, len(parts), size)[:4]
            shorter = [parts[:place] + parts[place + size:] for place in places]
            good = [len(some) >= least and pool.submit(still, some) for some in shorter]
            good = [answer and answer.result() for answer in good]
            if True in good:
                at = places[good.index(True)]
                parts = shorter[good.index(True)]
            else:
                at = places[-1] + size
        size //= 2
    return parts


class Finding:
    """A program that something is wrong with, and those that the engine ran before it"""

    def __init__(self, wrong, program, before):
        self.wrong = wrong
        self.program = program
        self.before = before

    def still(self, kind, before, program, args):
        wrong, new, _ = try_programs(kind, before + [program], args)
        return wrong == self.wrong and 'does not compile' not in new.text

    def shorten(self, kind, pool, args):
        """Takes out all that is not needed for it. False if it was so only once."""
        # (Each try of a program without end takes as long as --timeout)
        until = time.time() + args.shorten_minutes * 60
        # Without the line that holds it back, a loop can go on for ever, and that would be taken
        # for what was found
        ends = getattr(kind, 'every_loop_ends', lambda lines: True)
        if self.still(kind, [], self.program, args):
            self.before = []
        elif self.still(kind, self.before, self.program, args):
            self.before = shortest(self.before, lambda some: self.still(kind, some, self.program, args), pool,
                                   until=until)
        else:
            return False
        for index in range(len(self.before)):
            name, how, lines = self.before[index]

            def still_after(some):
                return ends(some) and self.still(
                    kind, self.before[:index] + [(name, how, some)] + self.before[index + 1:], self.program, args)
            self.before[index] = (name, how, shortest(lines, still_after, pool, until=until))
        name, how, lines = self.program
        self.program = (name, how, shortest(
            lines, lambda some: ends(some) and self.still(kind, self.before, (name, how, some), args), pool, least=1,
            until=until))
        return True

    def text(self, seed, kind_name, new, old):
        """What is written of it"""
        parts = [self.wrong]
        for title, programs in (('After', self.before), ('Program', [self.program])):
            for name, how, lines in programs:
                parts += ['', '%s %s:%s, of the kind "%s" (%s):' % (title, seed, name, kind_name, how), '']
                parts += lines
        for title, given in (('What it gave', new), ('What it gave in the other engine', old)):
            if given is not None:
                parts += ['', title + ':', '', given.ended + '\n\n' + given.said[-20000:] if given.ended
                          else given.text]
        return '\n'.join(parts) + '\n'


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('engine', help='the engine, such as linux-x86_64-bin/standalone-community')
    ap.add_argument('--against', help='another engine, which has to give the same')
    ap.add_argument('--kind', choices=sorted(KINDS), default='language')
    ap.add_argument('--programs', type=int, help='how many (default: 2000, or what the --minutes have room for)')
    ap.add_argument('--minutes', type=float, help='how long')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 1, help='engines at the same time')
    ap.add_argument('--batch', type=int, default=100, help='programs that one start of the engine runs')
    ap.add_argument('--timeout', type=float, default=60.0, help='seconds before a start of the engine is stopped')
    ap.add_argument('--shorten-minutes', type=float, default=10.0, help='how long what is found is made shorter')
    ap.add_argument('--seed', help='the run seed (default: a new one, printed)')
    ap.add_argument('--only', metavar='SEED:NUMBER', help='run this program alone, and print what it gives')
    ap.add_argument('--forms', action='store_true', help='tell also whether a text is held as native characters '
                    'or as Unicode, which a script can notice in a few places')
    ap.add_argument('--xvfb', action='store_true', help='with windows, each start of the engine on a screen of its own '
                    '(Linux)')
    ap.add_argument('--out', default='random-programs-findings', help='the folder for what is found')
    args = ap.parse_args(argv)
    args.engine = os.path.abspath(args.engine)
    args.against = args.against and os.path.abspath(args.against)
    return args


def programs_of(kind, seed, numbers):
    return [(str(number),) + kind.program(seed, number) for number in numbers]


def main(argv=None):
    args = parse_args(argv)
    kind = KINDS[args.kind]
    if args.only:
        seed, _, number = args.only.rpartition(':')
        one = programs_of(kind, seed, [int(number)])
        wrong, new, old = try_programs(kind, one, args)
        print(Finding(wrong or 'Nothing is wrong', one[0], []).text(seed, args.kind, new, old))
        return 1 if wrong else 0
    seed = args.seed or str(random.SystemRandom().getrandbits(32))
    print('Run seed %s: programs of the kind "%s"' % (seed, args.kind))
    sys.stdout.flush()
    until = time.time() + args.minutes * 60 if args.minutes else None
    count = args.programs or (None if until else 2000)

    def batch(first):
        if until and time.time() > until:
            return []
        made = programs_of(kind, seed, range(first, first + args.batch if count is None
                                             else min(first + args.batch, count)))
        new = run(args.engine, kind, made, args)
        old = run(args.against, kind, made, args) if args.against else {}
        return [(made, index, new.get(one[0]), old.get(one[0])) for index, one in enumerate(made)]

    done = failed = refused = more = 0
    findings = {}
    # (Two pools: those who shorten a program wait for what they have given to another one)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool, \
            concurrent.futures.ThreadPoolExecutor(args.jobs) as others:
        firsts = itertools.count(0, args.batch) if count is None else iter(range(0, count, args.batch))
        while True:
            results = list(pool.map(batch, itertools.islice(firsts, args.jobs * 2)))
            if not any(results):
                break
            for made, index, new, old in itertools.chain.from_iterable(results):
                done += 1
                refused += new is not None and 'does not compile' in new.text
                failed += new is not None and '\nerror: ' in '\n' + new.text
                wrong = wrong_with(new, old)
                if wrong is None:
                    continue
                # Two programs that end the engine in the same place are one finding
                same = made[index][0] if args.against else wrong
                if same in findings or len(findings) == MOST:
                    more += 1
                else:
                    findings[same] = Finding(wrong, made[index], made[:index])
                    # (At once: a step of a workflow can be out of time before it is made shorter)
                    print('Found in %s:%s: %s' % (seed, made[index][0], wrong))
                    sys.stdout.flush()
        left = list(findings.values())
        again = pool.map(lambda finding: finding.shorten(kind, others, args), left)
        written = set()
        for finding, is_so in zip(left, again):
            lines = '\n'.join(finding.program[2])
            if is_so and lines in written:
                more += 1
                continue
            written.add(lines)
            _, new, old = try_programs(kind, finding.before + [finding.program], args)
            text = finding.text(seed, args.kind, new, old)
            if not is_so:
                text = 'Only once, and not again when the same programs ran once more: ' + text
            os.makedirs(args.out, exist_ok=True)
            path = os.path.join(args.out, '%s-%s-%s.txt' % (args.kind, re.sub(r'\W', '_', seed), finding.program[0]))
            with open(path, 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
            print('\nFOUND  %s\n%s' % (path, text[:4000]))
            sys.stdout.flush()
    print('%d programs, of which %d had an error and %d do not compile: %d finding(s)%s'
          % (done, failed, refused, len(written), ', and %d more that look the same' % more if more else ''))
    return 1 if written else 0


if __name__ == '__main__':
    sys.exit(main())
