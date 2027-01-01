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

"""Engine tests under valgrind's memcheck, on Linux: for a fix of a use of
freed memory, which need not crash, so that a test that passes can still
be wrong. The first were the tests of the crash of the Script Editor's
Breakpoints pane (mwieder, openxtalk.org, October 2026): a
control freed under its own message when a script deleted its group. On
0.2.7-rc.6.9 they pass as tests, and memcheck reports an invalid read and
an invalid write in each.

And for a fix of a use of a value that was never set: what the engine then
does is decided by what ran before it and by the compiler that built it, so
that a test of it passes in one build and fails in another. "repeat" with a
count that is no number took such a value: none in one build, a loop without
end in the next.

  python3 tools/ci/memcheck_tests.py --bin DIR [--log FILE] [--timeout S]
      [--jobs N] [--xvfb] [--together N] [--without TEST]...
      FILE[:HANDLER]... FOLDER/...

FILE is a test file under tests/lcs (core/interface/delete.livecodescript)
and HANDLER one of its tests (TestDeleteGroupOfTarget); a file alone is
every test in it, and a folder with a / at its end (core/interface/, or ./
for all of tests/lcs) every test of every file in it. The parser's tests are
files there too (parser/define.parsertest, parser/). With ext: before it,
FILE or FOLDER is one of the extensions' own, in extensions/
(ext:script-libraries/worker/tests/worker.livecodescript, or ext:./ for all
of those). --without leaves out one of them, named in the same ways: a file
of a folder that takes minutes. With --jobs the tests of N files run at a
time, those of one file one after the other, and so do those of the files
that run_engine_tests.py runs beside no others (SERIAL_FILES). Each runs as
tools/ci/run_engine_tests.py runs it (the build's standalone engine, -ui,
tests/_testrunner.livecodescript invoke, or for the parser's
tests/_parsertestrunner.livecodescript run), under valgrind --tool=memcheck.
The modules that some of them load are the ones that run_engine_tests.py
made in _tests/_build; without that folder they are made first.
A test that needs windows skips itself with -ui: with --xvfb it runs again
with windows, on a screen of its own.

An engine takes about five seconds to start under memcheck, and most tests
a fraction of one. With --together the tests of a file run in one engine,
at most N of them, as they do on Android and in the web engine. Those that
pass there without a report are clean. The others run as they do without
--together, each in an engine of its own, which says which test it is.

A test fails when it fails as a test (a "not ok" line, no "ok" line, or
an exit status other than 0) or when memcheck reports anything: a use of
memory that is freed or was never the program's, a decision that a value
that was never set made (a jump, or an address), such a value given to the
system, memory freed with the wrong function. What is a mistake of valgrind's
is left out by tools/ci/memcheck.supp, which gives the reason. A test that
skips itself says so, and is counted apart, and so are the tests of
NOT_UNDER_MEMCHECK, which do not run. So is one of the tests of BY_TIME that
fails with no report: what they say depends on how fast the engine is, and
under memcheck it is some twenty times slower. Exit status 0 when every test
is clean, 1 when one is not, 2 when the check cannot run (no valgrind, no
engine).
Only the Python 3 standard library is used.
"""

import argparse
import concurrent.futures
import os
import re
import shutil
import sys
import tempfile

CI = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import run_engine_tests  # noqa: E402


# What memcheck says between its reports: which thread the next ones are of,
# and that there are many.
NO_REPORT = re.compile(r'Thread \d+\b.*:$|More than \d+ errors detected\b|will still be recorded, but\b')

# On a 64-bit ARM processor valgrind gives a signal's number to the function
# that handles it, but does not tell memcheck that it is a value
# (sigframe-arm64-linux.c in valgrind 3.22). To memcheck it is what the
# register had where the signal came, and now and then that has no value. Then
# it is reported when the function looks at the number: the one function that
# valgrind itself calls. A fault of such a function's own is still seen on the
# other processors.
ARM_SIGNAL = re.compile(r'(Conditional jump or move depends on|Use of) uninitialised value.*\n'
                        r' +at 0x[0-9A-F]+: .*\n'
                        r' +by 0x[0-9A-F]+: .*\(in \S*/memcheck-arm64-linux\)'
                        r'(\n Uninitialised value was created .*(\n +(at|by) 0x.*)*)?$')


def memcheck_reports(text):
    """memcheck's reports in its log text: a list of (first line, whole
    report), the ==pid== prefixes taken off, without those of ARM_SIGNAL."""
    reports = []
    current = None
    for line in text.splitlines():
        m = re.match(r'^==\d+==( ?)(.*)$', line)
        if not m:
            continue
        body = m.group(2)
        if not body.strip():
            current = None
            continue
        if m.group(1) == ' ' and not body.startswith(' '):
            if NO_REPORT.match(body):
                continue
            current = [body]
            reports.append(current)
        elif current is not None:
            current.append(body)
    whole = [(lines[0], '\n'.join(lines)) for lines in reports]
    return [report for report in whole if not ARM_SIGNAL.match(report[1])]


def test_failed(status, out):
    """Whether the test failed as a test: its exit status, no "ok" line, or
    a "not ok" line (other than an expected failure, "# TODO")."""
    lines = out.splitlines()
    if status != 0:
        return True
    if not any(l.startswith('ok') for l in lines):
        return True
    return any(l.startswith('not ok') and '# TODO' not in l for l in lines)


def why_not_run(vg_text, err, count=12):
    """The lines that say why a test gave no output: valgrind's own (its
    log's lines that are not part of a report, such as "valgrind: ... No
    such file or directory") and the last of the engine's stderr."""
    lines = [l for l in vg_text.splitlines() if l.strip() and not re.match(r'^==\d+==', l)]
    lines += [l for l in err.splitlines() if l.strip()][-count:]
    return lines[:count * 2]


class Unknown(Exception):
    """A test on the command line that there is not."""


# Tests that time something, or that do something at a moment that has passed
# in an engine that is some twenty times slower. They run like all others, and
# a report fails them.
BY_TIME = {
    # (held down until a drag has ended, for a row of pages)
    'core/interface/scrollbar-mouse.livecodescript:TestAButtonHeldDown',
    # (20,000 calls in less than 20 seconds)
    'ext:script-libraries/worker/tests/worker.livecodescript:TestManyCallsAtOnce',
    # (a question is given up in less than a second and a half)
    'xtalkassistant/plugin.livecodescript:TestAskingAgainGivesUp',
    # (Stop is pressed after 400 milliseconds)
    'xtalkassistant/plugin.livecodescript:TestStopEndsTheWaitToAskAgain',
    'xtalkassistant/plugin.livecodescript:TestStopInTheLastToolSaysWhy',
}

# Tests that do not run under memcheck, and why.
TOO_SLOW = 'it takes a quarter of an hour and more there. It did run once, in December 2026, without a report'
NOT_UNDER_MEMCHECK = {
    'core/execution/nesting.livecodescript:TestEveryDepthOfStatements': TOO_SLOW,
    'core/field/emoji-drawn.livecodescript:TestAPictureIsAsLargeAsTheText': TOO_SLOW,
    'core/field/emoji-drawn.livecodescript:TestShapesAreWhereAPictureIs': TOO_SLOW,
    'core/field/emoji-drawn.livecodescript:TestShapesAreAsLargeAsTheText': TOO_SLOW,
    'extensions/libraries/javatest/tests/java.livecodescript:TestLoadJar':
        "Java's machine writes below the stack on purpose, from code that it makes as it runs",
}

PARSER_TESTS = '.parsertest'


def parser_tests(path):
    """The names of the tests in a file of the parser's."""
    with open(path, encoding='utf-8') as f:
        return re.findall(r'(?m)^%TEST\s+(\S+)', f.read())


def parser_files(root, start):
    """The files of the parser's tests whose paths in root begin with
    start."""
    found = []
    for at, dirs, files in os.walk(root):
        dirs.sort()
        found += [os.path.relpath(os.path.join(at, f), root).replace(os.sep, '/')
                  for f in sorted(files) if f.endswith(PARSER_TESTS)]
    return [path for path in found if path.startswith(start)]


def tests_named(names, repo):
    """The tests that the command line names, by file: a list of (path in
    tests/lcs, or ext: and the path in extensions, file, handlers), each
    file once, in the order in which they are named. A file without a
    handler is every test in it, and a folder every test of every file in
    it."""
    files = {}

    def add(path, full, handlers):
        kept = files.setdefault(path, (path, full, []))[2]
        kept += [h for h in handlers if h not in kept]

    for name in names:
        if name.startswith('ext:'):
            suite, mark, root = 'ext', 'ext:', os.path.join(repo, 'extensions')
            name = name[len(mark):]
        else:
            suite, mark, root = 'lcs', '', os.path.join(repo, 'tests', 'lcs')

        def those_in(start):
            pattern = '^' + re.escape('%s: %s' % (suite, start))
            if suite == 'ext':
                return run_engine_tests.ext_tests(repo, pattern)
            return run_engine_tests.lcs_tests(root, pattern)

        if name.endswith('/'):
            folder = '' if name == './' else name
            tests = those_in(folder)
            parser = parser_files(root, folder) if suite == 'lcs' else []
            if not tests and not parser:
                raise Unknown('no tests in %s' % os.path.join(root, folder))
            for full, handler, ident in tests:
                add(mark + ident.split(': ', 1)[0] + '.livecodescript', full, [handler])
            for path in parser:
                add(path, os.path.join(root, path), parser_tests(os.path.join(root, path)))
            continue
        path, sep, handler = name.rpartition(':')
        if not sep:
            path = name
        full = os.path.join(root, path)
        if not path or (sep and not handler) or not path.endswith(('.livecodescript', PARSER_TESTS)):
            raise Unknown('%s%s is not FILE, FILE:HANDLER or FOLDER/' % (mark, name))
        if not os.path.isfile(full):
            raise Unknown('no test file %s' % full)
        if sep:
            handlers = [handler]
        elif path.endswith(PARSER_TESTS):
            handlers = parser_tests(full)
        else:
            handlers = [t[1] for t in those_in(path[:-len('.livecodescript')] + ': ')]
        add(mark + path, full, handlers)
    return list(files.values())


def without(files, left_out):
    """The tests of files but for those of left_out, both as tests_named
    gives them."""
    names = dict((path, handlers) for path, full, handlers in left_out)
    rest = [(path, full, [h for h in handlers if h not in names.get(path, ())]) for path, full, handlers in files]
    rest = [f for f in rest if f[2]]
    if files and not rest:
        raise Unknown('no tests are left')
    return rest


def prepare(tools, repo):
    """Makes the modules that some tests load, as run_engine_tests.py does
    before it runs them, unless it has."""
    if os.path.isdir(os.path.join(repo, '_tests', '_build')):
        return
    log = []
    failed = run_engine_tests.compile_test_modules(tools, repo, log)
    if failed:
        print('memcheck: not made, for the tests that load them: %s\n%s' % (', '.join(failed), '\n'.join(log)))


def output_by_test(out):
    """What each test printed of those that one engine ran, by its name:
    _testrunner.livecodescript prints a line "### NAME" before each and
    "###" after the last. One in which the engine ended is left out."""
    parts = re.split(r'(?m)^###(?: (\S+))?$', out)
    return dict((parts[i], parts[i + 1]) for i in range(1, len(parts) - 2, 2))


def as_tests_print(out):
    """What the parser's test runner printed, as the tests of a script would
    have printed it: "### NAME" before each, its line of TAP, and "###" after
    the last."""
    lines = []
    ran = False
    for line in run_engine_tests.ANSI.sub('', out).splitlines():
        m = run_engine_tests.RUNNER_LINE.match(line)
        if m:
            name = m.group(2).rpartition(': ')[2]
            lines += ['### ' + name, ('ok - ' if m.group(1) == 'PASS' else 'not ok - ') + name]
            ran = True
        elif ran and run_engine_tests.SUMMARY_LINE.match(line):
            lines.append('###')
        else:
            lines.append(line)
    return '\n'.join(lines) + '\n'


class Checker:
    """Runs tests under memcheck. What it says of a test is (its outcome,
    'PASS', 'FAIL', 'SKIP' or 'SLOW', the lines about it, its part of the
    log)."""

    # valgrind has the C and C++ libraries free what they keep to the end of
    # a program, so as not to report it. In the processes that the engine
    # forks to run a shell command, that wrote out once more what the engine
    # had yet to write (TestShellCommandProperty).
    #
    # It runs one thread at a time, and has them take turns only when asked:
    # one that never sleeps kept the others from running for ten seconds and
    # more, so that no message came from a socket while a script waited for it
    # with "wait 0" (TestManyMessagesWithoutASleep).
    MEMCHECK = ('--tool=memcheck', '-q', '--error-limit=no', '--run-libc-freeres=no', '--run-cxx-freeres=no',
                '--fair-sched=try', '--suppressions=' + os.path.join(CI, 'memcheck.supp'))

    def __init__(self, valgrind, engine, tests_dir, env, timeout, together=1, xvfb=False):
        self.valgrind = valgrind
        self.engine = engine
        self.tests_dir = tests_dir
        self.runner = run_engine_tests.lc_path(os.path.join(tests_dir, '_testrunner.livecodescript'))
        self.parser_runner = run_engine_tests.lc_path(os.path.join(tests_dir, '_parsertestrunner.livecodescript'))
        self.env = env
        self.timeout = timeout
        self.together = together
        self.xvfb = xvfb

    def run(self, options, full, names, display=None):
        """Tests of a file in one engine under memcheck, with windows on
        display when that is given: (its exit status, what it printed, its
        stderr, memcheck's log). A run that the X library ended is made again,
        as run_engine_tests.py makes it, unless memcheck has something to
        report."""
        for _ in range(run_engine_tests.MOST_RUNS_FOR_THE_X_LIBRARY):
            ran = self.run_once(options, full, names, display)
            if run_engine_tests.X_LIBRARY_ENDED_IT not in ran[2] or memcheck_reports(ran[3]):
                break
        return ran

    def run_once(self, options, full, names, display):
        with tempfile.NamedTemporaryFile(prefix='memcheck-', suffix='.txt', delete=False) as f:
            vg_log = f.name
        cmd = [self.valgrind] + list(self.MEMCHECK) + options + ['--log-file=' + vg_log, self.engine]
        env = self.env
        if display is None:
            cmd.append('-ui')
        else:
            env = dict(env, DISPLAY=display)
        parser = full.endswith(PARSER_TESTS)
        if parser:
            # (it runs one test of a file, or all of them)
            cmd += [self.parser_runner, 'run', run_engine_tests.lc_path(full)] + (names if len(names) == 1 else [])
        else:
            cmd += [self.runner, 'invoke', run_engine_tests.lc_path(full)] + names
        status, out, err = run_engine_tests.run_process(cmd, self.tests_dir, env, self.timeout)
        if parser:
            out = as_tests_print(out)
        with open(vg_log, encoding='utf-8', errors='replace') as f:
            vg_text = f.read()
        os.unlink(vg_log)
        return status, out, err, vg_text

    def needs_windows(self, out):
        return self.xvfb and run_engine_tests.NEEDS_WINDOWS.search(out)

    def one(self, path, full, name):
        """A test in an engine of its own."""
        options = ['--track-origins=yes']
        ran = self.run(options, full, [name])
        if self.needs_windows(ran[1]):
            with run_engine_tests.Screen() as display:
                ran = self.run(options, full, [name], display)
        what = '%s:%s' % (path, name)
        return self.judge(what, *ran, by_time=what in BY_TIME)

    def several(self, path, full, names, display=None):
        """Tests of a file in one engine, by name. One that does not pass
        there runs again alone, and so does each of them when memcheck
        reports something, or when the engine does not come to its end. What
        none of them shows alone is a failure of its own."""
        status, out, err, vg_text = self.run(['--read-inline-info=no'], full, names, display)
        printed = output_by_test(out)
        reports = memcheck_reports(vg_text)
        clean = status == 0 and not reports
        results = {}
        windows = []
        for name in names:
            if not clean or name not in printed or test_failed(0, printed[name]):
                results[name] = self.one(path, full, name)
            elif display is None and self.needs_windows(printed[name]):
                windows.append(name)
            else:
                results[name] = self.judge('%s:%s' % (path, name), 0, printed[name], '', '')
        if windows:
            with run_engine_tests.Screen() as display:
                results.update(self.several(path, full, windows, display))
        if not clean and all(r[0] != 'FAIL' for r in results.values()):
            # (where they only took too long together, time is all it was)
            results[' '.join(names)] = self.judge('%s:%s (only together)' % (path, ' '.join(names)),
                                                  status, out, err, vg_text, by_time=status is None)
        return results

    def file(self, path, full, names):
        """Tests of a file, one after the other or --together."""
        results = []
        for name in names:
            why = NOT_UNDER_MEMCHECK.get('%s:%s' % (path, name))
            if why:
                results.append(('SKIP', ['SKIP  %s:%s  (not under memcheck: %s)' % (path, name, why)], []))
        names = [name for name in names if '%s:%s' % (path, name) not in NOT_UNDER_MEMCHECK]
        together = self.together
        if together > 1 and full.endswith(PARSER_TESTS):
            # (its runner runs one test of a file, or all of them)
            together = len(names) if names == parser_tests(full) else 1
        for at in range(0, len(names), together):
            some = names[at:at + together]
            if len(some) == 1:
                results.append(self.one(path, full, some[0]))
            else:
                results += self.several(path, full, some).values()
        return results

    def judge(self, what, status, out, err, vg_text, by_time=False):
        """What an engine did that ran one test (or several, "only
        together"). With by_time a test that fails is no failure, but a
        report is."""
        reports = memcheck_reports(vg_text)
        failed = test_failed(status, out)
        log = ['== %s (exit status %s)' % (what, status), out, err, '-- memcheck', vg_text]
        if not failed and not reports and \
                run_engine_tests.outcome_of(run_engine_tests.analyse_tap(out)[0], out) == 'skip':
            why = re.findall(r'(?m)^ok\b.*# SKIP\s*(.*?)\s*$', out)
            return 'SKIP', ['SKIP  %s  (%s)' % (what, why[0] if why else 'nothing to test')], log
        outcome = 'FAIL' if failed or reports else 'PASS'
        if by_time and failed and not reports:
            outcome = 'SLOW'
        lines = ['%s  %s  (%s; %d report(s) by memcheck)' % (
            outcome, what,
            'timed out' if status is None else
            ('test failed' if failed else 'test passed'),
            len(reports))]
        # (the first lines of each: where it was used, and where freed or
        # left without a value)
        for first, whole in reports[:4]:
            lines.append('      ' + '\n      '.join(whole.split('\n')[:16]))
        if failed:
            for line in out.splitlines():
                if line.startswith('not ok') or re.match(r'#(?!##)', line):
                    lines.append('      ' + line)
            if not any(l.startswith('ok') or l.startswith('not ok') for l in out.splitlines()):
                # the test never ran: why, from valgrind and the engine
                lines.append('      no test output; exit status %s' % status)
                for line in why_not_run(vg_text, err):
                    lines.append('      ' + line)
        return outcome, lines, log


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--bin', required=True, help='the build output (linux-<arch>-bin)')
    parser.add_argument('--log', help='write every test\'s output and memcheck\'s log here')
    parser.add_argument('--timeout', type=int, default=900, help='seconds for each engine (default: 900)')
    parser.add_argument('--jobs', type=int, default=1, help='how many files\' tests run at a time (default: 1)')
    parser.add_argument('--together', type=int, default=1, metavar='N',
                        help='how many tests of a file run in one engine (default: 1)')
    parser.add_argument('--xvfb', action='store_true',
                        help='run the tests that need windows, each engine on a screen of its own')
    parser.add_argument('--without', action='append', default=[], metavar='TEST',
                        help='leave out this one of them, named in the same way (repeatable)')
    parser.add_argument('tests', nargs='+', metavar='TEST',
                        help='FILE, FILE:HANDLER or FOLDER/, in tests/lcs, or with ext: before it in extensions')
    args = parser.parse_args(argv)

    valgrind = shutil.which('valgrind')
    if valgrind is None:
        print('memcheck: valgrind is not installed')
        return 2
    tests_dir = os.path.join(REPO, 'tests')
    try:
        # (absolute, as run_engine_tests.py makes it: the tests run in
        # tests/, where a relative path such as CI's linux-x86_64-bin
        # names nothing, and valgrind stopped at once)
        tools = run_engine_tests.tools_in(os.path.abspath(args.bin), 'linux')
        files = without(tests_named(args.tests, REPO), tests_named(args.without, REPO))
    except (run_engine_tests.SuiteError, Unknown) as e:
        print('memcheck: %s' % e)
        return 2
    # (without the internet, the tests that need it skip themselves)
    run_engine_tests.decide_internet(os.environ)
    prepare(tools, REPO)

    env = run_engine_tests.child_env()
    env['HOME'] = tempfile.mkdtemp(prefix='memcheck-home-')
    checker = Checker(valgrind, tools['engine'], tests_dir, env, args.timeout,
                      max(1, args.together), args.xvfb)

    # The files of SERIAL_FILES run one after the other in one of the workers.
    # The files with the most tests start first, so that none of them is left
    # to run by itself at the end.
    serial = [f for f in files if f[0].startswith(run_engine_tests.SERIAL_FILES)]
    batches = [[f] for f in files if f not in serial] + ([serial] if serial else [])
    batches.sort(key=lambda batch: -sum(len(f[2]) for f in batch))
    done = dict((f[0], concurrent.futures.Future()) for f in files)

    def run_batch(batch):
        for f in batch:
            try:
                done[f[0]].set_result(checker.file(*f))
            except Exception as e:
                done[f[0]].set_exception(e)

    log_lines = []
    outcomes = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        for batch in batches:
            pool.submit(run_batch, batch)
        for f in files:
            for outcome, lines, log in done[f[0]].result():
                outcomes.append(outcome)
                print('\n'.join(lines), flush=True)
                log_lines += log
    if args.log:
        with open(args.log, 'w', encoding='utf-8') as f:
            f.write('\n'.join(log_lines))
    bad = outcomes.count('FAIL')
    print('%d test(s) under memcheck, %d with a failure%s' % (sum(len(f[2]) for f in files), bad, ''.join(
        ', %d %s' % (outcomes.count(outcome), words) for outcome, words in
        (('SKIP', 'skipped'), ('SLOW', 'that failed by their time alone')) if outcome in outcomes)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
