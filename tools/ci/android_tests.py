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

"""Run the LiveCode Script tests of tests/lcs in an Android standalone, on
an Android device or emulator, and compare the failures with a baseline of
known ones, one for each engine.

  python3 tools/ci/android_tests.py prepare --work DIR --ide DIR [--engine NAME] [--filter REGEX]
  python3 tools/ci/android_check.py ide --install DIR --work DIR --sdk SDK --jdk JDK \\
      --no-units --builds debug --probe tests [--android-engine beyond]
  python3 tools/ci/android_tests.py run --work DIR --serial SERIAL --sdk SDK --engine NAME \\
      [--timeout SECONDS] [--again-check] [--memory-check] [--check-jni] [--language TAG]
      [--only REGEX] [--baseline FILE] [--update-baseline] [--results FILE]
  python3 tools/ci/android_tests.py compare --old FILE --new FILE

prepare puts into --work what the standalone is built from, beside the
stack file that android_check.py ide --probe tests makes there
(StandaloneTestRunnerMainstack.livecode): the stack's script,
android-tests.livecodescript (from tools/ci, whose header says how it runs
the tests and what it writes to the device's log), and its copy files,
two folders:

  oxt-tests/            the checkout's tests/ folder; _tests/_build/, the
                        LiveCode Builder modules of tests/ compiled by the
                        lc-compile of the IDE of --ide (its Toolchain), as
                        tools/ci/run_engine_tests.py compiles them; the
                        engine's lists of errors and the files of the
                        checkout that tests read (TestGetEngineRepositoryPath()
                        & "/<path>", TestGetIDERepositoryPath() &
                        "/<path>"), as tools/ci/web_tests.py finds them;
                        android-tests.txt, the tests to run, and files.txt,
                        every file of the folder
  packaged_extensions/  the extensions that the tests load
                        (TestLoadExtension), from the IDE's Extensions
                        folder

The tests are the "on Test..." handlers of tests/lcs, as run_engine_tests.py
finds them (--filter: only those whose "lcs: <test>" matches), and prepare
writes their names to android-tests.json in --work for run. With --engine,
the engine the package will be built with, those that its baseline marks
"- " are left out: tests that make that engine write past its memory and go
on, after which the app can stop in any later test (LiveCode 9.6.3's did in
run 51870063763, in a test that it passes otherwise), and tests that it never
ends, each of which would be waited for until --timeout.

run installs the package that ide built (--apk, default
<work>/out/debug.apk) on the device, starts it, and reads its lines in the
device's log, where each test has its result as in web_tests.py: its worst
TAP result, and FAIL when it does not end within --timeout seconds (the
app is stopped), stops the app (a crash, or a quit the runner could not
cancel), or never begins. The app is then started again, and goes on with
the test after the last one that began (its progress file), at most
--restarts times after a stop in a test that the baseline does not list; a
stop in one that it lists (the engine's known crashes and hangs, which grow
with each crash fixed since 9.6.3, its test added there) is not counted. The device's log is not lossless (Android can drop
a burst of lines while the app goes on), so a test that said nothing, or
fewer lines of output than its DONE says, while the app went on past it,
its lines lost, is run again: the app is started
with those tests' lines in the launch's extra oxttests_again, runs them
alone and says END, at most --again-starts times (3), each time with those
still lost, and their results are those of that run, the log saying that
they were run again. An app that does not take the extra (it resumes, or
begins another test) stops the run. With --again-check, when no test was lost the app is still
started once to run again the first test that passed (its result stays
that of its first run), so that every run shows that the way back in
works. --engine names the engine the package was built
with (9.6.3 or beyond: android_check.py ide --android-engine), and with it
the baseline, tools/ci/android-tests-baseline-<engine>.txt (lines as
run_engine_tests.py's baselines have them: "lcs: <test>", "? " before one
that fails only sometimes, comments after " #"; and "- " before one that
prepare leaves out with this engine). A failure not in it fails
the check; baseline entries that passed are reported, so that they can be
removed, and --update-baseline rewrites the baseline with the failures,
keeping the comments of the entries that it had. The output says of each
failure in the baseline the first line it gave, and of a new one what it
said, once as it happens and again at the end. The results go to
--results (default <work>/android-tests-<engine>.json), the log of every
failed test's output and what the device said as the app stopped to --log
(default <work>/android-tests-<engine>.log), with the tests run again and
what the device's log says of the lines it dropped (liblog's entries in its
events buffer), and under GitHub Actions a summary to the job summary.
With --memory-check Android's C library checks the app's memory as it runs,
and with --check-jni its Java each call that the app makes into it: a wrong
one stops the app at once. Both need an emulator whose adb can be root.
With --language the app is in that language, as on a phone that is set to
it: Java's String.format then writes its digits (Arabic's in ar-EG), and the
engine has to read what its Java layer tells it all the same. The run fails
when the app itself does not say that it is in that language. With --only,
only those of the package's tests are run whose "lcs: <test>" matches: the
app is started with them as with tests to run again. The two together run a
few tests a second time in another language, with the package of the first.

compare reads two runs' results (LiveCode 9.6.3's engine and OXT-Beyond's,
say) and says which tests fail with the second engine and not with the
first, and which pass with the second and fail with the first: what a
stack would see differently were it built with the other engine. It
decides nothing (exit status 0), unless --strict, when a test that passes
with the first engine and fails with the second fails it.

Exit status: 0 when no test failed that is not in the baseline, 1 when one
did, 2 when the tests could not be run. Needs Python 3.8 or later, and the
Android SDK's adb for run.
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import run_engine_tests  # noqa: E402
from android_check import CheckError, adb_path, annotate, log, run  # noqa: E402
from run_engine_tests import RESULT_ORDER, analyse_tap, outcome_of  # noqa: E402

REPO = os.path.dirname(os.path.dirname(HERE))
RUNNER_SCRIPT = os.path.join(HERE, 'android-tests.livecodescript')
# What prepare writes into --work (android-check.livecodescript's
# kTestsScript and kTestsFiles name the first three)
SCRIPT_NAME = 'android-tests.livecodescript'
TESTS_FOLDER = 'oxt-tests'
EXTENSIONS_FOLDER = 'packaged_extensions'
TESTS_JSON = 'android-tests.json'
# The app (kTestsIdentifier in android-check.livecodescript) and its
# activity, as the builder names it
IDENTIFIER = 'org.openxtalk.check.androidtests'
ACTIVITY = IDENTIFIER + '/.mblandroid'
ENGINES = ('9.6.3', 'beyond')
# The engine's lists of errors, from which the test library names the
# errors that a test expects (TestBuildErrorMap)
ERROR_FILES = ('engine/src/executionerrors.h', 'engine/src/parseerrors.h')

# A line of the runner in the device's log: a put with no container, the
# engine's log line, tag LiveCode (as the probes' lines, PROBE_SAYS in
# android_check.py)
SAYS = re.compile(r'^[VDIWEF]/LiveCode\(\s*\d+\): OXTTESTS (.*?)\s*$')
# The time the app is given to start and copy its tests (the first start
# after an install copies every file into its documents folder), and how
# often the check asks whether its process is still there
START_TIMEOUT = 300
POLL = 0.5
ALIVE_EVERY = 5
# The device's log buffer for the app's lines (logcat -G): several
# thousand lines a run, read as they come
LOG_BUFFER = '16M'
# What Android's C library checks with --memory-check (its malloc debug's
# options): memory that is freed is filled with 0xef and kept until 2000 more
# blocks are, so that a use of it stops the app there and then, not once in
# many runs in some later test, and a write into it, or just before or after
# a block, is said in the device's log. (The functions that freed a block
# would take most of the time.)
MEMORY_CHECK = 'guard free_track=2000 free_track_backtrace_num_frames=0'
# What has Android check the app's calls into Java with --check-jni (CheckJNI
# of its Java), and what its log says of a process it does this for. The app
# has the first when Android starts it. With --memory-check it has a Java of
# its own, begun by the program that wraps it, which asks for the second
JNI_CHECK = (('debug.checkjni', '1'), ('dalvik.vm.checkjni', 'true'))
JNI_CHECKED = r'(?m)^\w/[^(]*\(\s*(\d+)\): (?:CheckJNI is ON|Late-enabling .*(?:-Xcheck:jni|CheckJNI))'
# The launch's extra that gives the app the tests to run again (the runner
# script's kAgainExtra): their lines, comma-separated, or AGAIN_NONE for
# none. The device's log is not lossless: on Android 13 liblog does not
# wait for logd, and a burst of lines can be dropped while the app goes on
# (run 43093019217 lost every line of four tests and the DONE of a fifth
# among ~1,600 tests in four minutes). A test that said nothing, or fewer
# lines of output than its DONE says (a lost failure would pass), while the
# app went on past it is run again, alone, in at most AGAIN_STARTS starts
AGAIN_EXTRA = 'oxttests_again'
AGAIN_NONE = 'none'
AGAIN_STARTS = 3
AGAIN_NOTE = "run again: the device's log lost its lines while the app went on past it"

BASELINE_HEADER = (
    '# Android test suite (tools/ci/android_tests.py): LiveCode Script tests known\n'
    '# to fail in an Android standalone built with the %s engine, run on an\n'
    '# Android emulator. One "lcs: <test>" per line; "? " before it: fails only\n'
    '# sometimes; "- " before it: not run with this engine (it writes past its\n'
    '# memory in that test and can go on, and the app then stops in a later one,\n'
    '# or it never ends that test, which costs a minute each time);\n'
    '# text after " #" is a comment. A test that needs what a standalone cannot\n'
    '# have (the IDE, the documentation, the LiveCode Builder compiler) skips\n'
    '# there, through the test library\'s requirements\n'
    '# (tests/_testlib.livecodescript), and is not here.\n')
# Before a line of a baseline: a test that is not run with its engine
LEFT_OUT = '- '


def baseline_path(engine):
    return os.path.join(HERE, 'android-tests-baseline-%s.txt' % engine)


def left_out(path):
    """{"lcs: <test>": why} of the tests that the baseline at path marks
    "- ", which are not run with its engine."""
    return dict((ident[len(LEFT_OUT):].strip(), comment)
                for ident, (_, comment) in run_engine_tests.baseline_entries(path).items()
                if ident.startswith(LEFT_OUT))


def read_baseline(path):
    """{"lcs: <test>": may it pass} of the baseline at path, as
    run_engine_tests.read_baseline. A test that it leaves out may pass or
    fail: a package that prepare made without its engine's name has it."""
    known = dict((k, v) for k, v in run_engine_tests.read_baseline(path).items() if not k.startswith(LEFT_OUT))
    known.update((k, True) for k in left_out(path))
    return known


# ---------------------------------------------------------------------------
# prepare

def tree_files(folder, prefix):
    """(path under the copy files, file) of every file under folder, but
    those whose names, or the names of whose folders, start with "."."""
    found = []
    for root, dirs, files in os.walk(folder):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.'))
        for name in sorted(files):
            if not name.startswith('.'):
                path = os.path.join(root, name)
                found.append((prefix + os.path.relpath(path, folder).replace(os.sep, '/'), path))
    return found


def tests_text(root):
    for folder, dirs, files in os.walk(root):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.'))
        for name in sorted(files):
            if name.endswith('.livecodescript'):
                with open(os.path.join(folder, name), encoding='utf-8-sig', errors='replace') as f:
                    yield f.read()


def find_ide_tools(ide):
    """{'lc-compile', 'modules', 'extensions'} of an installed IDE: its
    Toolchain's lc-compile and modules/lci, and its Extensions folder (each
    None when it has none)."""
    found = {'lc-compile': None, 'modules': None, 'extensions': None}
    for root, dirs, files in os.walk(ide):
        dirs.sort()
        base = os.path.basename(root)
        if base == 'Toolchain':
            for name in ('lc-compile', 'lc-compile.exe'):
                if name in files and not found['lc-compile']:
                    found['lc-compile'] = os.path.join(root, name)
            lci = os.path.join(root, 'modules', 'lci')
            if os.path.isdir(lci) and not found['modules']:
                found['modules'] = lci
        if base == 'Extensions' and not found['extensions'] and \
                any(os.path.isfile(os.path.join(root, d, 'module.lcm')) for d in dirs):
            found['extensions'] = root
    return found


def revsblibrary_is_font(path):
    """Whether the standalone builder takes path for a font
    (revsblibrary's test: .ttf, .ttc or .otf)."""
    return path.endswith(('.ttf', '.ttc', '.otf'))


# How a test names a file of the checkout (engine, IDE): the path after it
ENGINE_PATH = re.compile(r'TestGetEngineRepositoryPath\(\)\s*&\s*"/([^"]+)"')
IDE_PATH = re.compile(r'TestGetIDERepositoryPath\(\)\s*&\s*"/([^"]+)"')


def named_paths(repo):
    """Every path of the checkout that the tests name, whether it is there
    or not (a change that deletes or moves one changes what they read:
    #595's review), as copy_files would take it: a font file is left out,
    an IDE path is under ide/, and one that ends in / is a folder that a
    test names a file of as it runs."""
    paths = set()
    for text in tests_text(os.path.join(repo, 'tests', 'lcs')):
        paths.update(p for p in ENGINE_PATH.findall(text) if not revsblibrary_is_font(p))
        paths.update('ide/' + p for p in IDE_PATH.findall(text))
    return sorted(paths)


def copy_files(repo, extensions_folder):
    """(files, extensions, missing, repo files): the copy files, as (path
    under --work, source) pairs, the names of the extensions among them, of
    those that the tests load and the IDE does not have (the tests that load
    them fail: a package does not install com.livecode.library.ini, for
    one), and of the checkout's files among them."""
    files = tree_files(os.path.join(repo, 'tests'), TESTS_FOLDER + '/tests/')
    files += tree_files(os.path.join(repo, '_tests', '_build'), TESTS_FOLDER + '/_tests/_build/')
    texts = list(tests_text(os.path.join(repo, 'tests', 'lcs')))
    repo_files = set(ERROR_FILES)
    for text in texts:
        for path in ENGINE_PATH.findall(text):
            # not a font file: the Android builder takes those out of the
            # copy files into assets/fonts/ (revsaveasandroidstandalone,
            # "Custom fonts"), and the app then could not find it in
            # oxt-tests and stopped before the first test. The one test that
            # reads one (web-desktop-fonts) runs only in the web engine
            if revsblibrary_is_font(path):
                continue
            if os.path.isfile(os.path.join(repo, path)):
                repo_files.add(path)
    for path in sorted(repo_files):
        files.append((TESTS_FOLDER + '/' + path, os.path.join(repo, path)))
    # what tests read from the IDE's folder of the checkout (the plugins
    # whose scripts they test): a folder whole
    for path in sorted(set(p for text in texts
                           for p in IDE_PATH.findall(text))):
        source = os.path.join(repo, 'ide', path)
        if os.path.isdir(source):
            files += tree_files(source, '%s/ide/%s/' % (TESTS_FOLDER, path))
            repo_files.add('ide/%s/' % path)
        elif os.path.isfile(source):
            files.append(('%s/ide/%s' % (TESTS_FOLDER, path), source))
            repo_files.add('ide/' + path)
    # once each: a file in a folder that is also there whole
    files = list(dict(files).items())
    extensions = set()
    for text in texts:
        extensions.update(re.findall(r'TestLoadExtension\s+"([^"]+)"', text))
    missing = []
    for name in sorted(extensions):
        folder = os.path.join(extensions_folder or '', name)
        if not extensions_folder or not os.path.isfile(os.path.join(folder, 'module.lcm')):
            missing.append(name)
            continue
        files += tree_files(folder, '%s/%s/' % (EXTENSIONS_FOLDER, name))
    return files, sorted(set(extensions) - set(missing)), missing, sorted(repo_files)


def listing(repo, tests):
    """android-tests.txt: a test file (a path in oxt-tests), a tab and its
    test command, a line each."""
    tests_dir = os.path.join(repo, 'tests')
    return ''.join('tests/%s\t%s\n' % (os.path.relpath(path, tests_dir).replace(os.sep, '/'), name)
                   for path, name, _ in tests)


def prepare(args):
    repo = os.path.abspath(args.repo)
    work = os.path.abspath(args.work)
    os.makedirs(work, exist_ok=True)
    tests = run_engine_tests.lcs_tests(os.path.join(repo, 'tests', 'lcs'), args.filter)
    out = left_out(baseline_path(args.engine)) if args.engine else {}
    for _, _, ident in tests:
        if 'lcs: ' + ident in out:
            log('Left out with the %s engine: %s%s' % (
                args.engine, ident, '  # ' + out['lcs: ' + ident] if out['lcs: ' + ident] else ''))
    tests = [test for test in tests if 'lcs: ' + test[2] not in out]
    if not tests:
        raise CheckError('no test matches')
    tools = find_ide_tools(os.path.abspath(args.ide))
    log_lines = []
    if tools['lc-compile'] and tools['modules']:
        failed = run_engine_tests.compile_test_modules(tools, repo, log_lines)
        log('Compiled the test modules with %s to %s%s' % (
            tools['lc-compile'], os.path.join(repo, '_tests', '_build'),
            '' if not failed else '; %d did not compile: %s' % (len(failed), ', '.join(failed))))
        for line in log_lines:
            log('  %s' % line)
    else:
        log('NOTE: the IDE has no Toolchain lc-compile and modules: the tests that load a module of '
            'tests/ fail')
    files, extensions, missing, repo_files = copy_files(repo, tools['extensions'])
    if missing:
        log('NOTE: the tests load extensions that the IDE does not have (%s), so the tests that load them '
            'fail: %s' % (tools['extensions'] or 'no Extensions folder', ', '.join(missing)))
    for folder in (TESTS_FOLDER, EXTENSIONS_FOLDER):
        shutil.rmtree(os.path.join(work, folder), ignore_errors=True)
    for dest, source in files:
        target = os.path.join(work, *dest.split('/'))
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copyfile(source, target)
    folder = os.path.join(work, TESTS_FOLDER)
    with open(os.path.join(folder, 'android-tests.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(listing(repo, tests))
    # (a font is not where its path says: the builder makes it one of the
    # app's own, in assets/fonts/, which is what tests/lcs/core/interface/
    # font-names.livecodescript needs)
    names = sorted(d[len(TESTS_FOLDER) + 1:] for d, _ in files
                   if d.startswith(TESTS_FOLDER + '/') and not revsblibrary_is_font(d))
    names.append('android-tests.txt')
    with open(os.path.join(folder, 'files.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(names) + '\n')
    shutil.copyfile(RUNNER_SCRIPT, os.path.join(work, SCRIPT_NAME))
    with open(os.path.join(work, TESTS_JSON), 'w', encoding='utf-8') as f:
        json.dump([ident for _, _, ident in tests], f, indent=0)
    log('Prepared %d tests in %s: %d files in %s (from the checkout: %s), the extensions %s' % (
        len(tests), work, len(names), TESTS_FOLDER, ', '.join(repo_files), ', '.join(extensions) or 'none'))
    return []


# ---------------------------------------------------------------------------
# run: the app's lines

class Run:
    """What the app said in the device's log, line by line (see the header
    of android-tests.livecodescript), over every start of it."""

    def __init__(self):
        self.count = None
        self.current = None      # the line of the test that began and has not ended
        self.began = None        # when (time.monotonic())
        self.tap = {}            # line: [TAP line]
        self.places = {}         # line: {the place in its output of each TAP line that came}
        self.told = {}           # line: how many lines of output it gave, as its DONE says
        self.details = {}        # line: [what else is known of it]
        self.done = set()
        self.quit = set()
        self.started = set()     # every line that began, over every start
        self.resumed = []        # the RESUME lines
        self.again = []          # the lines run again (their lines were lost)
        self.pids = set()        # the app's processes, as pidof saw them
        self.languages = set()   # what the app said it is in (LANGUAGE), over every start
        self.again_said = None   # the lines the app said it runs again (AGAIN), this start
        self.begun = []          # the lines that began, this start
        self.finished = []       # the lines that said DONE, this start
        self.ended = False
        self.error = None
        self.last = time.monotonic()

    def said(self, text, now=None):
        """Takes one of the app's lines (without "OXTTESTS ")."""
        now = time.monotonic() if now is None else now
        self.last = now
        words = text.split(' ', 3)
        kind = words[0]
        number = int(words[1]) if len(words) > 1 and words[1].isdigit() else None
        if kind == 'COUNT' and number is not None:
            self.count = number
        elif kind == 'RESUME' and number is not None:
            self.resumed.append(number)
        elif kind == 'LANGUAGE' and len(words) > 1:
            # (Java's own name for it, ar_EG, as mobileCurrentLocale() has it)
            self.languages.add(words[1].replace('_', '-'))
        elif kind == 'AGAIN':
            # AGAIN <line>,<line>,...: started with tests to run again, the
            # app runs those alone (none: no test, then END)
            listed = words[1] if len(words) > 1 else ''
            self.again_said = [int(x) for x in listed.split(',') if x.strip().isdigit()]
        elif kind == 'BEGIN' and number is not None:
            self.current = number
            self.began = now
            self.started.add(number)
            self.begun.append(number)
            # its output is that of its last run (a test run again)
            self.tap[number] = []
            self.places[number] = set()
        elif kind == 'TAP' and number is not None:
            # TAP <line> <n> <TAP line>: n, the line's place in the test's
            # output, keeps two lines that are the same apart (the log
            # folds lines it takes as the same)
            self.tap.setdefault(number, []).append(words[3] if len(words) > 3 else '')
            if len(words) > 2 and words[2].isdigit():
                self.places.setdefault(number, set()).add(int(words[2]))
        elif kind == 'QUIT':
            self.quit.add(number if number is not None else self.current)
        elif kind == 'DONE' and number is not None:
            # DONE <line> <n>: n, how many lines of output it gave (an
            # app that says none is taken to have lost none)
            if len(words) > 2 and words[2].isdigit():
                self.told[number] = int(words[2])
            self.done.add(number)
            self.finished.append(number)
            if self.current == number:
                self.current = None
        elif kind == 'END':
            self.ended = True
        elif kind == 'ERROR':
            self.error = text[len('ERROR '):]

    def stopped(self, why):
        """The app stopped, or was stopped (why), during the current test."""
        if self.current is not None:
            self.details.setdefault(self.current, []).append(why)
            self.current = None

    def missing(self, line):
        """How many of the lines of output of the test on line the device's
        log lost: its DONE says how many it gave."""
        return max(0, self.told.get(line, 0) - len(self.places.get(line, ())))

    def whole(self, line):
        """The test on line said DONE, and every line of its output came."""
        return line in self.done and not self.missing(line)

    def forget(self, line):
        """Forgets all that makes the result of the test on line (to run it
        again), and returns it for keep."""
        kept = dict((name, getattr(self, name).pop(line, None)) for name in ('tap', 'places', 'told', 'details'))
        for name in ('done', 'quit'):
            kept[name] = line in getattr(self, name)
            getattr(self, name).discard(line)
        return kept

    def keep(self, line, kept):
        """Puts back what forget(line) returned, in place of what was said
        of the test on line since."""
        self.forget(line)
        for name in ('tap', 'places', 'told', 'details'):
            if kept[name] is not None:
                getattr(self, name)[line] = kept[name]
        for name in ('done', 'quit'):
            if kept[name]:
                getattr(self, name).add(line)


def says(line):
    """The app's line of a device log line (without "OXTTESTS "), or None."""
    m = SAYS.match(line.rstrip('\r\n'))
    return m.group(1) if m else None


def result_of(run_, line):
    """(outcome, counts, TAP text, details, failure lines) of the test on
    line: as web_tests.py's."""
    text = '\n'.join(run_.tap.get(line, []))
    counts, failures = analyse_tap(text)
    details = list(run_.details.get(line, []))
    if line in run_.done:
        outcome = outcome_of(counts, text)
        missing = run_.missing(line)
        if missing:
            outcome = 'fail'
            details.insert(0, "the device's log lost %d of its %d lines of output" % (missing, run_.told[line]))
    else:
        outcome = 'fail'
        if line not in run_.started:
            details.insert(0, 'the test did not begin')
        elif not details:
            details.insert(0, 'the test did not end')
    if line in run_.quit:
        outcome = 'fail'
        details.insert(0, 'the test quit (the runner cancelled the quit)')
    if line in run_.again:
        details.append(AGAIN_NOTE)
    return outcome, counts, text, details, failures


def first_line(row, limit=300):
    """In a line, why the test of row (ident, outcome, TAP text, details,
    failure lines) failed: its first failed assertion, with the diagnostic
    line the test library put under it (the error a handler threw, for
    one), or else what the harness says of it."""
    text, details, failures = row[2], row[3], row[4]
    if failures:
        said = failures[0]
        lines = [x.strip() for x in text.splitlines()]
        at = lines.index(said) if said in lines else -1
        if 0 <= at < len(lines) - 1 and lines[at + 1].startswith('#'):
            said += ' ' + lines[at + 1]
    elif details:
        said = details[0]
    else:
        said = '(it said nothing)'
    said = ' '.join(said.split())
    return said if len(said) <= limit else said[:limit - 3] + '...'


def what_it_said(row, lines=80, limit=400):
    """What the test of row (as first_line's) printed, from its first
    diagnostic line or failed assertion on, for the job's log: a failure
    that comes only now and then can be read there, where the --log file,
    an artifact, is not at hand. Of more than that many lines, the first
    and the last."""
    said = [x.rstrip() for x in row[2].splitlines() if x.strip()]
    while said and said[0].startswith('ok'):
        said.pop(0)
    if len(said) > lines:
        half = lines // 2
        said = said[:half] + ['... %d lines ...' % (len(said) - 2 * half)] + said[-half:]
    return [x if len(x) <= limit else x[:limit - 3] + '...' for x in said]


def mark_app(lines, pids):
    """liblog's lines of the device's log (Device.dropped), those of the
    app's processes (pids) marked."""
    marked = []
    for x in lines:
        m = re.search(r'\(\s*(\d+)\)', x)
        marked.append(x + ' (the app)' if m and m.group(1) in pids else x)
    return marked


def unfinished(run_, lines):
    """Those of the tests on lines that have no result yet: with no DONE
    that no stop of the app accounts for, or whose output the device's log
    lost in part."""
    return [n for n in lines if not run_.whole(n) and not run_.details.get(n)]


def lost_lines(run_, count, only=None):
    """The tests that said nothing, or not all they said, while the app
    went on past them, the lines of which the device's log lost: those with
    no DONE that no stop of the app accounts for, or with a DONE and fewer
    lines of output than it says, below a test that began after them (or
    all, once the app said END). A test after the last one that began did
    not run. only: the tests that the app was to run, when not all."""
    if run_.ended:
        past = count + 1
    else:
        past = max(run_.started) if run_.started else 0
    return [n for n in unfinished(run_, range(1, count + 1) if only is None else only) if n < past]


# ---------------------------------------------------------------------------
# run: the device

def crash_lines(lines, most=60, last=10):
    """The lines of the device's log to show of an app's end. A crash's
    account begins with its signal and the functions that the engine was in,
    the innermost first, and can be longer than what is shown: then its
    beginning is, with the last lines of all."""
    if len(lines) <= most:
        return lines
    begin = max([n for n, line in enumerate(lines) if '*** *** ***' in line], default=None)
    if begin is None or len(lines) - begin <= most:
        return lines[-most:]
    # (the registers and the memory around them say nothing without the engine)
    crash = [line for line in lines[begin:] if not re.search(r'\):\s+(r[a-d]x|r[bs]p|r[0-9]+|rip|x[0-9]+|sp|lr)\s+[0-9a-f]{8}', line)]
    if len(crash) <= most:
        return crash
    return crash[:most - last] + ['(%d lines left out)' % (len(crash) - most)] + crash[-last:]


class Device:
    """The app on a device through adb: what run_tests asks of it (a stand-in
    in the tests)."""

    def __init__(self, adb, serial):
        self.adb = adb
        self.serial = serial
        self.reader = None
        self.lines = []
        self.lock = threading.Lock()
        self.memory = []

    def a(self, *cmd, timeout=180):
        return run([self.adb, '-s', self.serial] + list(cmd), timeout=timeout)

    def install(self, apk):
        self.a('uninstall', IDENTIFIER)
        status, out = self.a('install', '-r', apk, timeout=900)
        if 'Success' not in out:
            raise CheckError('%s does not install on %s: %s' % (os.path.basename(apk), self.serial,
                                                                out.strip()[-800:]))

    def check_memory(self, wait=60, sleep=time.sleep):
        """Has the device check the app's memory (MEMORY_CHECK), each time it
        starts. It takes an emulator, or a device whose adb can be root."""
        self.have('memory', [('wrap.' + IDENTIFIER, "LIBC_DEBUG_MALLOC_OPTIONS='%s'" % MEMORY_CHECK)], wait, sleep)
        log('The device checks the memory of the app: %s' % MEMORY_CHECK)

    def check_jni(self, wait=60, sleep=time.sleep):
        """Has the device check each call of the app into Java, each time it
        starts: one with the Java environment of another thread, or with an
        object that is gone, stops the app there and then, not once in many
        runs somewhere else. It takes what check_memory does."""
        self.have('JNI', JNI_CHECK, wait, sleep)
        log("The device checks the app's calls into Java (CheckJNI)")

    def have(self, what, properties, wait, sleep):
        """Gives the device these properties, as root."""
        _, said = self.a('root')
        # (adb goes away for a moment and comes back as root)
        for _ in range(wait):
            _, user = self.a('shell', 'id', '-u')
            if user.strip() == '0':
                break
            sleep(1)
        else:
            raise CheckError('no %s check: adb is not root on %s (%s)' % (what, self.serial, said.strip()))
        for name, value in properties:
            self.a('shell', 'setprop %s "%s"' % (name, value))
            _, got = self.a('shell', 'getprop', name)
            if got.strip() != value:
                raise CheckError('no %s check: %s is "%s" on %s' % (what, name, got.strip(), self.serial))

    def speak(self, language):
        """Gives the app that language, as its user does in Android's
        settings (Android 13 and newer), until it is uninstalled. Its Java
        has it as the default one from its next start on."""
        self.a('shell', 'cmd', 'locale', 'set-app-locales', IDENTIFIER, '--user', '0', '--locales', language)
        _, got = self.a('shell', 'cmd', 'locale', 'get-app-locales', IDENTIFIER, '--user', '0')
        if '[%s]' % language not in got:
            raise CheckError('the app is not in %s on %s: %s' % (language, self.serial, got.strip()[-300:]))
        log('The app is in %s' % language)

    def jni_checked(self, pids):
        """Whether the device's log says of one of these processes of the app
        that its calls into Java were checked. (The log may have lost what it
        said of the first, but with --again-check there is one at the end)"""
        _, out = self.a('logcat', '-d', '-v', 'brief', timeout=120)
        return bool(set(pids).intersection(re.findall(JNI_CHECKED, out)))

    def listen(self):
        """Clears the device's log and reads the app's lines from now on, and
        those of the memory check."""
        self.a('logcat', '-G', LOG_BUFFER)
        self.a('logcat', '-c')
        # and the events buffer, so that liblog's counts of the lines it
        # dropped (dropped()) are this run's
        self.a('logcat', '-b', 'events', '-c')
        proc = subprocess.Popen([self.adb, '-s', self.serial, 'logcat', '-v', 'brief', 'LiveCode:V',
                                 'malloc_debug:E', '*:S'],
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)

        def read():
            for raw in proc.stdout:
                with self.lock:
                    self.lines.append(raw.decode('utf-8', 'replace'))
        threading.Thread(target=read, daemon=True).start()
        self.reader = proc

    def take(self):
        with self.lock:
            lines, self.lines = self.lines, []
        for line in lines:
            if line.startswith('E/malloc_debug'):
                # (at once: it is said near the test that did it)
                log('        %s' % line.rstrip())
                self.memory.append(line.rstrip())
        return lines

    def start(self, again=None):
        """Starts the app; again: the lines of the tests to run again (a
        list, which may be empty), given to it as the launch's extra."""
        extra = []
        if again is not None:
            extra = ['--es', AGAIN_EXTRA, ','.join(str(n) for n in again) or AGAIN_NONE]
        _, out = self.a('shell', 'am', 'start', '-n', ACTIVITY, *extra)
        if 'Error' in out:
            raise CheckError('the app does not start: %s' % out.strip()[-500:])

    def pid(self):
        _, out = self.a('shell', 'pidof', IDENTIFIER, timeout=60)
        return out.strip() if re.match(r'^\d+(\s+\d+)*$', out.strip()) else ''

    def stop(self):
        self.a('shell', 'am', 'force-stop', IDENTIFIER)

    def last_words(self, pid):
        """The lines of the device's log that say why the app's process pid
        ended (its crash, the signal, Android's account of its death)."""
        _, out = self.a('logcat', '-d', '-v', 'brief', '-t', '400', '*:W', timeout=120)
        keep = []
        for line in out.splitlines():
            if (pid and '(%s)' % pid in line.replace(' ', '') and re.match(r'^[EFA]/', line)) or \
                    re.search(r'\b(DEBUG|libc|AndroidRuntime)\s*\(', line) or \
                    (IDENTIFIER in line and re.search(r'died|crash|ANR|has died|Killing', line)):
                keep.append(line.rstrip())
        return crash_lines(keep)

    def dropped(self):
        """What the device's log says of the lines it dropped: liblog's
        entries in the events buffer (a count of lines a process could not
        write), for the log of the run; never decides anything."""
        _, out = self.a('logcat', '-b', 'events', '-d', '-v', 'brief', 'liblog:V', '*:S', timeout=120)
        return [x.rstrip() for x in out.splitlines() if 'liblog' in x][-20:]

    def close(self):
        if self.reader:
            self.reader.kill()


def run_tests(device, count, timeout, restarts, start_timeout=START_TIMEOUT, clock=time.monotonic,
              sleep=time.sleep, report=None, again_starts=AGAIN_STARTS, again_check=False, expected=(), only=None):
    """Starts the app and follows it until it has said END, starting it
    again after each stop (a crash, a quit, or a test that did not end
    within timeout seconds, when it is stopped), at most restarts times
    after the first, not counting the starts after a stop in a test that
    expected has (the numbers of the tests the baseline lists: an engine's
    known crashes are not what the limit is for, and 9.6.3's grow with
    every crash fixed since). count: the number of tests. Then the tests whose lines
    (or some of whose lines of output) the device's log lost (lost_lines)
    are run again: the app is started
    with them (the launch's extra AGAIN_EXTRA), runs them alone and says
    END, at most again_starts times, each time with those still lost. With
    again_check and none lost, it is started once to run again the first
    test that passed, whose result stays that of its first run, so that a
    run shows that the way back in works. With only, the numbers of some
    tests, those alone are run, as tests are run again: each start with
    those that are still to run. Returns the Run, with elapsed
    (seconds) and starts; report is called with each test's line and result
    as it ends."""
    r = Run()
    started_at = clock()
    state = {'starts': 0, 'idle': 0, 'expected': 0}
    expected = set(expected)
    reported = set()

    def finish(line):
        # (a test whose output the device's log lost is run again: its
        # result is that of the run again)
        if line not in reported and (line not in r.done or r.whole(line)):
            reported.add(line)
            if report:
                report(line, result_of(r, line))

    def drain():
        """Takes the app's new lines; True when one began a test."""
        began = False
        for raw in device.take():
            text = says(raw)
            if text is None:
                continue
            before = set(r.done)
            r.said(text, clock())
            began = began or text.startswith('BEGIN ')
            for line in sorted(r.done - before):
                finish(line)
        return began

    def follow(again=None):
        """Starts the app (again: with those tests to run again) and follows
        it until it says END (True) or stops, or is stopped (the test it
        stopped in, or None)."""
        r.ended = False
        r.again_said = None
        r.begun = []
        r.finished = []
        resumed = len(r.resumed)
        # a test that began before an END, its DONE lost, is not this
        # start's (a stop resets it otherwise)
        r.current = None
        if again is None:
            device.start()
        else:
            # their result is that of their run again alone (their BEGIN,
            # which resets their output, can be lost as well)
            for line in again:
                r.forget(line)
            # after its END the app is still running, and am start would
            # only bring it to the front: its script would not start again
            device.stop()
            device.start(again)
        state['starts'] += 1
        start = r.last = alive_at = clock()
        log('Started the app (%d)%s' % (state['starts'], '' if again is None else ', to run again: %s' % (
            ', '.join(str(n) for n in again) or 'none')))
        pid = ''
        began = False
        asked = False
        why = None
        while why is None and not r.ended:
            sleep(POLL)
            began = drain() or began
            if began and not asked:
                # its process, once it runs a test (to know liblog's
                # counts of the lines it dropped from those of others)
                asked = True
                pid = device.pid()
                r.pids.update(pid.split())
            if r.ended:
                break
            if r.error:
                raise CheckError('the app says: %s' % r.error)
            now = clock()
            if r.current is not None:
                if now - r.began > timeout:
                    why = 'did not end within %d seconds (the app was stopped)' % timeout
            elif now - r.last > (timeout if began else start_timeout):
                why = 'the app said nothing for %d seconds%s' % (
                    now - r.last, '' if began else ' after it started')
            if why is None and now - alive_at >= ALIVE_EVERY:
                alive_at = now
                current = device.pid()
                if current:
                    pid = current
                    r.pids.update(current.split())
                elif now - start >= ALIVE_EVERY:
                    # its last lines may still be on their way
                    began = drain() or began
                    if not r.ended:
                        why = 'the app stopped'
        if again is not None and (len(r.resumed) > resumed or set(r.begun) - set(again)):
            # an app that resumed instead (one built before the runner
            # took the extra, or a launch that lost it) is not taken for
            # one that ran them again. (Its AGAIN is not required: that
            # line can be lost too)
            raise CheckError('the app did not take the tests to run again (the launch\'s extra %s): it %s' % (
                AGAIN_EXTRA, 'resumed' if len(r.resumed) > resumed else
                'began test(s) %s' % ', '.join(str(n) for n in sorted(set(r.begun) - set(again)))))
        if r.ended:
            return True
        stopped_test = r.current
        details = [why]
        if why == 'the app stopped':
            # (its process, when the check saw it: a crash in the first
            # seconds has none, and the crash's own lines are kept anyway)
            details += ["the device's log as it stopped:"] + ['  ' + x for x in device.last_words(pid)]
        device.stop()
        r.stopped('\n'.join(details))
        if stopped_test is not None:
            log('  test %d: %s' % (stopped_test, why))
            finish(stopped_test)
        else:
            log('  between tests: %s' % why)
        state['idle'] = 0 if began else state['idle'] + 1
        if state['idle'] >= 2:
            raise CheckError('the app began no test in two starts in a row (%s)' % why)
        return stopped_test

    while True:
        # (only: those of them that are still to run, as tests are run again)
        stopped_test = follow(None if only is None else unfinished(r, only))
        if stopped_test is True:
            break
        if only is not None and not unfinished(r, only) or \
                only is None and count and r.started and max(r.started) >= count and stopped_test is None:
            # the last test ended, and the app stopped before its END
            break
        if stopped_test is not None and stopped_test in expected:
            # (9.6.3 stopped on 41 tests of its baseline in run 47604906921,
            # and the limit of 40 left 23 tests that never began)
            state['expected'] += 1
        if state['starts'] - state['expected'] > restarts:
            log('Gave up after %d starts (%d after a stop in a test the baseline lists)' % (
                state['starts'], state['expected']))
            break

    ended = r.ended
    lost = lost_lines(r, count or r.count or 0, only)
    r.again = list(lost)
    if lost:
        log("%d test(s) said nothing while the app went on past them (the device's log lost their lines), "
            'and are run again: %s' % (len(lost), ', '.join(str(n) for n in lost)))
    for _ in range(again_starts if lost else 0):
        todo = unfinished(r, lost)
        if not todo:
            break
        follow(todo)
    if again_check and not lost:
        # the first test that passed, run again to show that the way back
        # in works; its result stays that of its first run
        total = count or r.count or 0
        check = next((n for n in range(1, total + 1) if n in r.done and result_of(r, n)[0] == 'pass'), None)
        if check is None:
            follow([])
        else:
            # all that makes its result
            kept = r.forget(check)
            follow([check])
            # its BEGIN or its DONE says it ran (either can be lost)
            ran = check in r.begun or check in r.finished
            r.keep(check, kept)
            if not ran:
                raise CheckError('the app was started to run test %d again, and it did not run it' % check)
            log('Ran test %d again, as a check that the way back in works' % check)
    r.ended = ended
    r.elapsed = clock() - started_at
    r.starts = state['starts']
    r.expected_stops = state['expected']
    return r


# ---------------------------------------------------------------------------
# run: the results

def write_baseline(path, engine, failing, previous):
    """Rewrite the baseline: the failures, and the entries marked "?" (may
    pass) and "-" (not run) that it had, with their comments."""
    lines = (BASELINE_HEADER % engine).splitlines() + ['']
    out = set(k for k in previous if k.startswith(LEFT_OUT))
    keep = set(k for k in failing if LEFT_OUT + k not in out) | out | set(k for k, v in previous.items() if v[0])
    for ident in sorted(keep, key=lambda k: k[len(LEFT_OUT):] if k in out else k):
        sometimes, comment = previous.get(ident, (False, None))
        lines.append(('? ' if sometimes else '') + ident + ('  # ' + comment if comment else ''))
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')


def judge(results, known):
    """(failing, new, fixed) of a run's results ({ident: outcome}) against a
    baseline ({ident: may pass})."""
    failing = sorted(k for k, v in results.items() if v == 'fail')
    new = [k for k in failing if k not in known]
    passed = set(k for k, v in results.items() if v in ('pass', 'xpass', 'xfail'))
    fixed = sorted(k for k, sometimes in known.items() if k in passed and not sometimes)
    return failing, new, fixed


def run_command(args):
    work = os.path.abspath(args.work)
    engine = args.engine
    baseline = args.baseline or baseline_path(engine)
    apk = os.path.abspath(args.apk or os.path.join(work, 'out', 'debug.apk'))
    log_path = os.path.abspath(args.log or os.path.join(work, 'android-tests-%s.log' % engine))
    results_path = os.path.abspath(args.results or os.path.join(work, 'android-tests-%s.json' % engine))
    with open(os.path.join(work, TESTS_JSON), encoding='utf-8') as f:
        idents = json.load(f)
    known = read_baseline(baseline)
    not_run = sorted(k for k in left_out(baseline) if k[len('lcs: '):] not in idents)
    only = None
    if args.only:
        only = [n for n, name in enumerate(idents, 1) if re.search(args.only, 'lcs: ' + name)]
        if not only:
            raise CheckError('no test of the package matches --only %s' % args.only)
    adb = adb_path(args.sdk)
    if not adb:
        raise CheckError('no adb')
    if not os.path.isfile(apk):
        raise CheckError('no package %s (android_check.py ide --probe tests builds it)' % apk)
    # the engine built here, when the package is said to have it: as
    # android_check.py verify --engine checks the probes, so that the
    # setting picked it
    if args.check_engine:
        import android_check
        problems, said = android_check.verify_engine(os.path.basename(apk), apk, os.path.abspath(args.check_engine))
        if problems:
            raise CheckError('; '.join(problems))
        log('The package has %s' % ', '.join(said))
    device = Device(adb, args.serial)
    try:
        device.install(apk)
        log('Installed %s on %s (the %s engine); %d tests%s' % (
            os.path.basename(apk), args.serial, engine, len(idents),
            '' if only is None else ', of which %d are run' % len(only)))
        if args.language:
            device.speak(args.language)
        if args.memory_check:
            device.check_memory()
        if args.check_jni:
            device.check_jni()
        device.listen()

        def report(line, result):
            ident = 'lcs: ' + idents[line - 1] if 0 < line <= len(idents) else 'line %d' % line
            log('%-5s %s%s' % (result[0].upper(), ident[len('lcs: '):],
                               ' (in the baseline)' if result[0] == 'fail' and ident in known else ''))
            # what a new failure said, at once: a run that is cut off (its
            # step's time limit, a push) never comes to the list at its end
            if result[0] == 'fail' and ident not in known:
                for x in result[4][:10] + result[3][:20]:
                    log('        %s' % x)
        # the tests the baseline lists, whose stops the restart limit does
        # not count
        expected = set(n for n, name in enumerate(idents, 1) if 'lcs: ' + name in known)
        r = run_tests(device, len(idents), args.timeout, args.restarts, report=report,
                      again_starts=args.again_starts, again_check=args.again_check, expected=expected, only=only)
        # (never a run that says it checked, and did not)
        unchecked = args.check_jni and not device.jni_checked(r.pids)
        try:
            dropped = mark_app(device.dropped(), r.pids)
        except CheckError as e:
            dropped = ['(the events buffer could not be read: %s)' % e]
    finally:
        device.close()
    if r.count is not None and r.count != len(idents):
        raise CheckError('the app has %d tests, %s %d' % (r.count, TESTS_JSON, len(idents)))

    rows = []
    outcomes = {}
    for line, name in enumerate(idents, 1):
        if only is not None and line not in only:
            continue
        outcome, counts, text, details, failures = result_of(r, line)
        ident = 'lcs: ' + name
        outcomes[ident] = outcome
        rows.append((ident, outcome, text, details, failures))
    failing, new, fixed = judge(outcomes, known)
    totals = dict((k, sum(1 for v in outcomes.values() if v == k)) for k in RESULT_ORDER)
    with open(results_path, 'w', encoding='utf-8') as f:
        json.dump({'engine': engine, 'results': outcomes}, f, indent=0, sort_keys=True)
    with open(log_path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('Engine: %s\nPackage: %s\nDevice: %s\nBaseline: %s\nStarts: %d\n' % (
            engine, apk, args.serial, os.path.abspath(baseline), r.starts))
        f.write('Run again (the device\'s log lost their lines): %s\n' % (
            ', '.join(idents[n - 1] for n in r.again if 0 < n <= len(idents)) or 'none'))
        if dropped:
            f.write("The device's log on the lines it dropped:\n" + ''.join('  %s\n' % x for x in dropped))
        for ident, outcome, text, details, failures in rows:
            if outcome in ('fail', 'xpass') or args.log_all:
                f.write('\n### %s %s%s\n' % (outcome.upper(), ident, ' (in the baseline)' if ident in known else ''))
                for line in details:
                    f.write(line + '\n')
                if text:
                    f.write(text.rstrip() + '\n')
        f.write('\n%s\n' % ', '.join('%d %s' % (totals[k], k) for k in RESULT_ORDER))

    line = ', '.join('%d %s' % (totals[k], k) for k in RESULT_ORDER)
    log('')
    spoken = ', the app in %s' % args.language if args.language else ''
    log('%d tests with the %s engine%s in %.0f s, the app started %d time(s): %s' % (
        len(rows), engine, spoken, r.elapsed, r.starts, line))
    log('Failures: %d in the baseline, %d new' % (len(failing) - len(new), len(new)))
    if not_run:
        log('Not run with this engine, as its baseline says: %s' % ', '.join(k[len('lcs: '):] for k in not_run))
    again = ['lcs: ' + idents[n - 1] for n in r.again if 0 < n <= len(idents)]
    if again:
        log("Run again, as the device's log lost their lines while the app went on:")
        for ident in again:
            log('  AGAIN %s: %s' % (ident, outcomes[ident]))
    for x in dropped:
        log("The device's log on the lines it dropped: %s" % x)
    by_ident = dict((x[0], x) for x in rows)
    for ident in new:
        log('  NEW   %s' % ident)
        for x in by_ident[ident][4][:10] + by_ident[ident][3][:20]:
            log('        %s' % x)
        for x in what_it_said(by_ident[ident]):
            log('          | %s' % x)
    # and the baseline's failures, each with the first line it gave (the
    # --log file has the rest): what a baseline's comment says of a test
    # can then be read against what this run says of it, where the file,
    # an artifact, is not at hand
    known_failing = [ident for ident in failing if ident not in new]
    if known_failing:
        log('The failures in the baseline, each with its first line:')
        for ident in known_failing:
            log('  KNOWN %s: %s' % (ident, first_line(by_ident[ident])))
    if fixed:
        log('Baseline entries that passed (remove them from the baseline):')
        for ident in fixed:
            log('  FIXED %s' % ident)
    log('Results: %s' % results_path)
    log('Log: %s' % log_path)
    if args.update_baseline:
        write_baseline(baseline, engine, failing, run_engine_tests.baseline_entries(baseline))
        log('Wrote %s' % baseline)
    md = ['### Android script tests (the %s engine%s)' % (engine, spoken), '',
          '%d LiveCode Script tests in an Android standalone in %.0f s: %s.' % (len(rows), r.elapsed, line),
          '%d failure(s) in the baseline, **%d new**.' % (len(failing) - len(new), len(new))]
    if not_run:
        md += ['', 'Not run with this engine, as its baseline says: %s.' % ', '.join(
            '`%s`' % k[len('lcs: '):] for k in not_run)]
    if again:
        md += ['', "Run again, as the device's log lost their lines while the app went on:", '', '```text'] + \
            ['%s: %s' % (ident, outcomes[ident]) for ident in again] + ['```']
    if new:
        md += ['', 'New failures:', '', '```text']
        for ident in new:
            md.append(ident)
            md += ['    ' + x for x in (by_ident[ident][4][:5] + by_ident[ident][3][:8])]
        md.append('```')
    if fixed:
        md += ['', 'Baseline entries that passed (remove them from the baseline):', '', '```text'] + fixed + ['```']
    run_engine_tests.append_summary('\n'.join(md))
    problems = []
    if new and not args.update_baseline:
        annotate('error', '%d new failure(s) of the script tests with the %s engine%s: %s' % (
            len(new), engine, spoken, ', '.join(new[:10])))
        problems.append('%d new failure(s)' % len(new))
    if args.memory_check and device.memory:
        annotate('error', "the memory check found faults of the %s engine: %d line(s) of the log, the first: %s" % (
            engine, len(device.memory), device.memory[0]))
        problems.append('faults that the memory check found')
    if unchecked:
        problems.append("Android does not say that it checked the app's calls into Java")
    if args.language and r.languages != {args.language}:
        # (never a run that says it was in that language, and was not)
        problems.append('the app does not say that it is in %s: %s' % (
            args.language, ', '.join(sorted(r.languages)) or 'it says nothing of it'))
    return problems


# ---------------------------------------------------------------------------
# compare

def differences(old, new):
    """(worse, better): the tests that fail with new and not with old, and
    those that fail with old and pass with new (a skip is neither)."""
    worse = sorted(k for k, v in new.items() if v == 'fail' and old.get(k) in ('pass', 'xfail', 'xpass'))
    better = sorted(k for k, v in new.items() if v in ('pass', 'xfail', 'xpass') and old.get(k) == 'fail')
    return worse, better


def compare(args):
    with open(args.old, encoding='utf-8') as f:
        old = json.load(f)
    with open(args.new, encoding='utf-8') as f:
        new = json.load(f)
    worse, better = differences(old['results'], new['results'])
    only = sorted(set(old['results']) ^ set(new['results']))
    a, b = old.get('engine', 'old'), new.get('engine', 'new')
    log('The %s engine against the %s engine:' % (b, a))
    log('  %d test(s) fail with %s and pass with %s' % (len(worse), b, a))
    for ident in worse:
        log('    %s' % ident)
    log('  %d test(s) pass with %s and fail with %s' % (len(better), b, a))
    for ident in better:
        log('    %s' % ident)
    if only:
        log('  %d test(s) ran with one engine only' % len(only))
        for ident in only:
            log('    %s' % ident)
    md = ['### Android script tests: the %s engine against the %s engine' % (b, a), '',
          '%d test(s) fail with %s and pass with %s; %d pass with %s and fail with %s.' % (
              len(worse), b, a, len(better), b, a)]
    for title, idents in (('Fail with %s, pass with %s:' % (b, a), worse),
                          ('Pass with %s, fail with %s:' % (b, a), better)):
        if idents:
            md += ['', title, '', '```text'] + idents + ['```']
    run_engine_tests.append_summary('\n'.join(md))
    if args.strict and worse:
        return ['%d test(s) fail with the %s engine and pass with the %s engine' % (len(worse), b, a)]
    return []


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    sub = ap.add_subparsers(dest='command', required=True)
    p = sub.add_parser('prepare')
    p.add_argument('--work', required=True)
    p.add_argument('--ide', required=True, help='the installed IDE whose builder builds the standalone')
    p.add_argument('--repo', default=REPO)
    p.add_argument('--engine', choices=ENGINES,
                   help='the engine the package will be built with: leave out the tests that its baseline '
                        'marks "- "')
    p.add_argument('--filter', metavar='REGEX', help='only the tests whose "lcs: <test>" matches')
    r = sub.add_parser('run')
    r.add_argument('--work', required=True)
    r.add_argument('--serial', required=True)
    r.add_argument('--sdk', required=True)
    r.add_argument('--engine', required=True, choices=ENGINES)
    r.add_argument('--apk')
    r.add_argument('--timeout', type=int, default=120, metavar='SECONDS', help='time limit of one test')
    r.add_argument('--restarts', type=int, default=40,
                   help='starts of the app after the first, at most, not counting those after a stop in a test '
                        'that the baseline lists')
    r.add_argument('--again-starts', type=int, default=AGAIN_STARTS,
                   help='starts of the app to run again the tests whose lines the log lost, at most')
    r.add_argument('--again-check', action='store_true',
                   help='with no test lost, start the app once more to run again the first test that passed '
                        '(its result is kept), so that the run shows that the way back in works')
    r.add_argument('--baseline', help='default: tools/ci/android-tests-baseline-<engine>.txt')
    r.add_argument('--update-baseline', action='store_true')
    r.add_argument('--memory-check', action='store_true',
                   help="have the device check the app's memory (slow; an emulator without Google Play)")
    r.add_argument('--check-jni', action='store_true',
                   help="have the device check the app's calls into Java: a wrong one stops the app at once (an "
                        'emulator without Google Play)')
    r.add_argument('--language', metavar='TAG',
                   help='the app is in this language, such as ar-EG, as on a phone set to it (Android 13 and newer)')
    r.add_argument('--only', metavar='REGEX',
                   help='of the tests in the package, only those whose "lcs: <test>" matches')
    r.add_argument('--results')
    r.add_argument('--log')
    r.add_argument('--log-all', action='store_true', help='log the output of every test, not only the failed')
    r.add_argument('--check-engine', metavar='DIR',
                   help='the runtime of the engine built here (as android_check.py verify --engine): the '
                        'package must have its engine')
    c = sub.add_parser('compare')
    c.add_argument('--old', required=True)
    c.add_argument('--new', required=True)
    c.add_argument('--strict', action='store_true')
    args = ap.parse_args(argv)
    if args.command == 'run' and args.update_baseline and (args.only or args.language):
        # (it would lose the entries of the tests that were not run, or get
        # those of one language)
        r.error('--update-baseline goes with a run of every test in the device\'s own language')
    try:
        problems = {'prepare': prepare, 'run': run_command, 'compare': compare}[args.command](args)
    except CheckError as e:
        log('error: %s' % e)
        annotate('error', str(e))
        run_engine_tests.append_summary('### Android script tests\n\nThe tests could not be run: %s\n' % e)
        return 2
    for problem in problems:
        log('PROBLEM: %s' % problem)
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())
