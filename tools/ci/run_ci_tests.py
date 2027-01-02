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

"""Runs the CI scripts' tests (tools/ci/tests) in several processes at
once: the tests that `python3 -m unittest discover -s tools/ci/tests -v`
runs in one, with the same results.

  python3 tools/ci/run_ci_tests.py [--jobs N] [--start-dir DIR] [--pattern P]

Most of their time is spent waiting: a fake device or engine that answers
late, a time limit run out on purpose. In December 2026 they took 19
minutes on Linux and 27 on the macOS runner, one after another, and
test_android_check.py alone 11 of the 19; run 8 at a time, 5 minutes on
Linux.

The tests are found as unittest's discover finds them (the start folder
first on sys.path, the current folder unchanged), and each worker process
runs one unit after another: a test on its own, except where tests share
a fixture. A class with setUpClass or tearDownClass of its own is one
unit, and so is a module with setUpModule or tearDownModule, so that a
fixture is made and undone once for its tests, as in one process. A test
module that cannot be imported is an error, as it is for unittest.

Each test's line (unittest -v's: "test_x (module.Class.test_x) ... ok") is
printed when its unit ends, then every failure and error in full, then
unittest's last lines ("Ran N tests in S s", "OK" or "FAILED (...)").
A worker that ends while it runs a unit (a test that ends its own
process, or a crash) is a failure that names the unit, not a hang.

Exit status: 0 when every test passed, was skipped or failed as expected;
1 otherwise; 2 when the start folder has no tests.
"""

import argparse
import concurrent.futures
import io
import multiprocessing
import os
import sys
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_START = os.path.join(HERE, 'tests')

SEPARATOR_1 = '=' * 70
SEPARATOR_2 = '-' * 70


def iter_tests(suite):
    """Every test case of a suite, in order."""
    for test in suite:
        if isinstance(test, unittest.TestSuite):
            yield from iter_tests(test)
        else:
            yield test


def _own(owner, name, base):
    """Whether owner (a class or a module) has a fixture of its own."""
    if isinstance(owner, type):
        mine = getattr(owner, name, None)
        theirs = getattr(base, name, None)
        return getattr(mine, '__func__', mine) is not getattr(theirs, '__func__', theirs)
    return callable(getattr(owner, name, None))


def unit_key(test):
    """What a test is run with: ('module', name), ('class', name) or
    ('test', id). None for the stand-in of a module that could not be
    imported (unittest.loader._FailedTest), which is run where it was
    found."""
    if type(test).__module__ == 'unittest.loader':
        return None
    cls = type(test)
    module = sys.modules.get(cls.__module__)
    if module is not None and (_own(module, 'setUpModule', None) or _own(module, 'tearDownModule', None)):
        return ('module', cls.__module__)
    if _own(cls, 'setUpClass', unittest.TestCase) or _own(cls, 'tearDownClass', unittest.TestCase):
        return ('class', '%s.%s' % (cls.__module__, cls.__qualname__))
    return ('test', test.id())


def plan(suite):
    """(units, broken): units are lists of test ids, the ones that hold
    more than one test first (the largest first), then single tests in the
    order found; broken are the tests that stand for modules that could
    not be imported."""
    groups = {}
    order = []
    broken = []
    for test in iter_tests(suite):
        key = unit_key(test)
        if key is None:
            broken.append(test)
            continue
        if key not in groups:
            groups[key] = []
            order.append(key)
        groups[key].append(test.id())
    shared = [groups[k] for k in order if k[0] != 'test']
    shared.sort(key=len, reverse=True)
    single = [groups[k] for k in order if k[0] == 'test']
    return shared + single, broken


class _Result(unittest.TextTestResult):
    """unittest -v's lines, and failures and errors as text."""


def run_suite(suite):
    """Runs a suite as unittest's runner does, with -v's lines. Returns a
    dict of plain values (it crosses from a worker to the parent)."""
    text = io.StringIO()
    stream = unittest.runner._WritelnDecorator(text)
    result = _Result(stream, True, 2)
    result.startTestRun()
    try:
        suite(result)
    finally:
        result.stopTestRun()
    return {
        'lines': text.getvalue(),
        'run': result.testsRun,
        'failures': [(result.getDescription(t) if hasattr(t, 'shortDescription') else str(t), tb)
                     for t, tb in result.failures],
        'errors': [(result.getDescription(t) if hasattr(t, 'shortDescription') else str(t), tb)
                   for t, tb in result.errors],
        'skipped': len(result.skipped),
        'expected_failures': len(result.expectedFailures),
        'unexpected_successes': [str(t) for t in result.unexpectedSuccesses],
    }


def _worker_start(start_dir):
    # (as discover does with its top-level folder)
    if start_dir not in sys.path:
        sys.path.insert(0, start_dir)


def _run_unit(ids):
    suite = unittest.defaultTestLoader.loadTestsFromNames(ids)
    return run_suite(suite)


class Tally:
    def __init__(self):
        self.run = 0
        self.failures = []
        self.errors = []
        self.skipped = 0
        self.expected_failures = 0
        self.unexpected_successes = []

    def add(self, part):
        self.run += part['run']
        self.failures += part['failures']
        self.errors += part['errors']
        self.skipped += part['skipped']
        self.expected_failures += part['expected_failures']
        self.unexpected_successes += part['unexpected_successes']

    def ok(self):
        return not (self.failures or self.errors or self.unexpected_successes)

    def summary(self, seconds):
        """unittest's last lines."""
        lines = []
        for flavour, items in (('ERROR', self.errors), ('FAIL', self.failures)):
            for what, tb in items:
                lines += [SEPARATOR_1, '%s: %s' % (flavour, what), SEPARATOR_2, tb.rstrip('\n'), '']
        for what in self.unexpected_successes:
            lines += [SEPARATOR_1, 'UNEXPECTED SUCCESS: %s' % what, '']
        lines.append(SEPARATOR_2)
        lines.append('Ran %d test%s in %.3fs' % (self.run, '' if self.run == 1 else 's', seconds))
        lines.append('')
        infos = []
        if self.failures:
            infos.append('failures=%d' % len(self.failures))
        if self.errors:
            infos.append('errors=%d' % len(self.errors))
        if self.skipped:
            infos.append('skipped=%d' % self.skipped)
        if self.expected_failures:
            infos.append('expected failures=%d' % self.expected_failures)
        if self.unexpected_successes:
            infos.append('unexpected successes=%d' % len(self.unexpected_successes))
        word = 'OK' if self.ok() else 'FAILED'
        lines.append('%s (%s)' % (word, ', '.join(infos)) if infos else word)
        return '\n'.join(lines)


def _ended(ids, e):
    """The result of a unit whose process ended, or that no process took."""
    what = ids[0] if len(ids) == 1 else '%s and %d more' % (ids[0], len(ids) - 1)
    return {'lines': '%s ... ERROR (its process ended)\n' % what, 'run': len(ids),
            'failures': [], 'errors': [(what, 'the process that ran it ended: %r\n' % (e,))],
            'skipped': 0, 'expected_failures': 0, 'unexpected_successes': []}


def main(argv=None):
    ap = argparse.ArgumentParser(description='Run the CI scripts\' tests in several processes at once.')
    ap.add_argument('--start-dir', default=DEFAULT_START,
                    help='the folder of the tests, as discover -s (default: tools/ci/tests)')
    ap.add_argument('--pattern', default='test*.py', help='the test files, as discover -p (default: %(default)s)')
    ap.add_argument('--jobs', type=int, default=0,
                    help='processes at once (default: twice the processors, at most 8; the tests mostly wait)')
    args = ap.parse_args(argv)

    # Windows' own encoding has no place for some of the letters in the tests'
    # words, and the run ended there without the errors it had to tell of
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, 'reconfigure'):
            stream.reconfigure(encoding='utf-8', errors='backslashreplace')

    start_dir = os.path.abspath(args.start_dir)
    jobs = args.jobs or min(8, 2 * (os.cpu_count() or 1))
    started = time.time()
    suite = unittest.defaultTestLoader.discover(start_dir, pattern=args.pattern, top_level_dir=start_dir)
    units, broken = plan(suite)
    count = sum(len(u) for u in units) + len(broken)
    if not count:
        print('run_ci_tests: no tests in %s' % start_dir, file=sys.stderr)
        return 2
    print('%d tests in %d units, %d processes at once' % (count, len(units), jobs), flush=True)

    tally = Tally()
    if broken:
        part = run_suite(unittest.TestSuite(broken))
        sys.stdout.write(part['lines'])
        tally.add(part)

    context = multiprocessing.get_context('spawn')
    with concurrent.futures.ProcessPoolExecutor(jobs, mp_context=context, initializer=_worker_start,
                                                initargs=(start_dir,)) as pool:
        futures, unsent = {}, []
        for ids in units:
            # A worker that ended while the units were still being handed
            # out leaves a pool that takes no more (BrokenProcessPool from
            # submit itself, seen on macOS, where the first unit's process
            # had ended by then): the units not handed out are errors of
            # the run, as the ones a broken pool gives back are
            try:
                futures[pool.submit(_run_unit, ids)] = ids
            except Exception as e:
                unsent.append((ids, e))
        for ids, e in unsent:
            part = _ended(ids, e)
            sys.stdout.write(part['lines'])
            tally.add(part)
        for future in concurrent.futures.as_completed(futures):
            ids = futures[future]
            try:
                part = future.result()
            except Exception as e:  # a worker that ended (BrokenProcessPool), or a unit that could not be sent
                part = _ended(ids, e)
            sys.stdout.write(part['lines'])
            sys.stdout.flush()
            tally.add(part)

    print()
    print(tally.summary(time.time() - started))
    return 0 if tally.ok() else 1


if __name__ == '__main__':
    sys.exit(main())
