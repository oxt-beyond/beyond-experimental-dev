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

"""Run LiveCode Community's engine test suites (tests/) against a build,
headless, on Windows, Linux or macOS, and compare the failures with a
baseline of known ones.

  python tools/ci/run_engine_tests.py --bin DIR [--repo DIR]
      [--suite lcs|ext|lcb|compiler|parser|ide]... [--filter REGEX]
      [--baseline FILE] [--arch ARCH] [--update-baseline] [--timeout SECONDS]
      [--symbols DIR]... [--log FILE] [--xvfb] [--on-screen]
      [--with-windows REGEX]

--bin is a build output folder (win-x86_64-bin, linux-<arch>-bin, or on
macOS the Release folder of _build/mac): the standalone engine
(standalone-community, on macOS Standalone-Community.app), lc-compile,
lc-run and modules/lci, and for the ide suite the development engine
(LiveCode-Community, on macOS LiveCode-Community.app). The tests come from
the source checkout --repo (default: this one).

The suites, as tests/Makefile names them:

  lcs       (lcs-check) every "on Test..." handler of the LiveCode Script
            tests in tests/lcs, each run on its own by the standalone engine
            with -ui through tests/_testrunner.livecodescript (invoke), as
            the test runner's own "run" does, but started from here (with
            --jobs N, the tests of N files at a time, those of the files in
            SERIAL_FILES one file after the other): the
            output is read from the engine's standard output directly (on
            Windows the runner's shell() through cmd.exe gets nothing from
            the engine, a GUI program), and each test has a time limit
            (--timeout). The LiveCode Builder modules the tests load are
            compiled first, in dependency order, to _tests/_build in the
            checkout, as the Makefile's lcm_compile does.
  ext       (extensions/Makefile's extensions-check) the LiveCode Script
            tests of the extensions themselves: the "on Test..." handlers of
            the .livecodescript files in a folder named tests or test of an
            extension in extensions/ (the JSON library's, the widgets'...),
            run as those of lcs are, each named by its file's path in
            extensions/ ("ext: libraries/json/tests/basic: TestImportArray").
            They load the extensions they test from the build's
            packaged_extensions, as the tests of tests/lcs that load one do.
  exec      (asked for: --suite exec) the legacy engine tests of
            engine/exec-tests, written for LiveCode 5.5's test framework
            and never run until 2026-12-20: tools/ci/exec_tests.py makes
            each .test file a LiveCode Script test in _tests/_exec, which
            runs as those of lcs do, named by its path in
            engine/exec-tests ("exec: math/EvalAdd: TestBlock1").
            build-linux.yml and build-windows.yml run it with a baseline of
            its own, tools/ci/exec-tests-baseline.txt with its supplements.
  lcb       (lcb-check) the LiveCode Builder tests of tests/lcb (the
            virtual machine, the standard library and compiled code): each
            "Test..." handler of each module, run on its own by lc-run with
            the test library tests/_testlib.lcb, as tests/_testrunner.lcb
            does (which does not run on Windows).
  compiler  (compiler-check) tests/_compilertestrunner.livecodescript run:
            the LiveCode Builder compiler tests of tests/lcb/compiler.
  parser    (lcs-parser-check) tests/_parsertestrunner.livecodescript run:
            the LiveCode Script parser tests.
  ide       (ide/tests/Makefile's ide-check, which the top Makefile's
            check runs) ide/tests/_testrunner.livecodescript run by the
            development engine with -ui, in ide/tests: it loads the IDE
            from the checkout (ide/Toolset/home.livecodescript) and runs
            the tests of ide/tests and of tests/ide-support, all in that
            one engine, each named by its file's path in the checkout
            ("ide: ide/tests/projectbrowser/hilite: TestHilite"). Not run
            unless asked for (--suite ide), with its own baseline
            (--baseline tools/ci/ide-tests-baseline.txt): the build
            workflows run it as a step of its own.

A test's result is its worst TAP result, as the test runner counts them:
FAIL (a "not ok", or the engine ending with a non-zero status, crashing or
running out of time), XPASS, XFAIL, PASS, SKIP; a LiveCode Script test
that skipped all but the test runner's check that its script compiles is
SKIP. Each failed test is named
"<suite>: <test>", for example "lcs: core/engine/put:
TestPutBeforeIntoAfterInvalidContainer", and looked up in the baseline:
tools/ci/engine-tests-baseline.txt (failures on every platform), the
platform family's engine-tests-baseline-<windows|linux|mac>.txt next to
it, and engine-tests-baseline-<family>-<arch>.txt for the failures on one
processor architecture, x86_64, arm64 or x86 (--arch, by default this
computer's). A failure in none of them is new, and fails the check (exit
status 1); a baseline entry that passed is reported, so that it can be
removed, but is not an error (some tests depend on timing); an entry
marked "? " fails only sometimes, and its passing is not reported. A
LiveCode Script test that fails and is not in the baseline is run again
(--retries, default once); when it passes then, it is reported as flaky
and does not fail the check. --update-baseline rewrites the family's file
with the failures that are in neither the shared one nor the
architecture's.

Some tests act on the desktop of the computer they run on: they launch
Notepad or TextEdit and then end every running copy of it, write a file to
the Desktop, or replace what is on the system clipboard (INTRUSIVE). They
run in CI (when the environment variable CI is "true", as in GitHub
Actions) or with --desktop-tests, and are reported as skipped elsewhere, so
that running the suites on a developer's computer leaves their work alone.

Some tests need windows, a mouse, a keyboard or the clipboard, which the
engine has not with -ui: they skip themselves (TestSkipIfNot "ui" in
tests/_testlib.livecodescript). With --xvfb, on Linux, each of these is run
again by an engine with windows, on a screen of its own: an X server (Xvfb)
that starts for this one test, so that no other test, and nobody at this
computer, shares its mouse and its clipboard. That is then the test's
result. The tests of the clipboard run so without --desktop-tests too.
With --on-screen, on Windows and macOS, each of these is run again in the
same way, but on this computer's own screen and so one after the other,
however many files --jobs has side by side: leave the mouse and the
keyboard alone while they run. The mouse is in the middle of the screen
when one begins, as on a screen that has just started.

A socket works in another way in a Windows engine with windows: a message to
one of them tells of what can be done with it. --with-windows REGEX runs the
tests whose "<suite>: <test>" matches a second time, by an engine with
windows on this computer's own screen. That is a result of its own, and so
is its entry in a baseline: the name ends with " (with windows)". One that
--on-screen ran there is not run a third time.

Some tests reach the internet: they look up livecode.com and google.com and
connect to them, or ask web servers for files. They skip themselves when
the engine runs with OXT_TEST_NO_INTERNET=1 (tests/_testlib.livecodescript,
"internet"), which the runner sets when this computer cannot look up
livecode.com and connect to it (INTERNET_PROBE). The runner asks the
operating system, not the engine, whose own lookups and connections are
what those tests check: where the computer is online, an engine that broke
them still fails them, and a sandbox or a container with no way out reports
them as skipped instead of as failures that are not the engine's. Set the
variable beforehand to decide: 1 skips them, 0 runs them whatever the probe
finds. In GitHub Actions a run that skipped them says so in a warning.

When the engine (or lc-run) crashes, the test is run once more under a
debugger to log
a stack trace: on Windows with tools/ci/win_crashtrace.py and the .pdb
files of --symbols (default: --bin), on Linux with gdb and on macOS with
lldb when they are installed (the .dbg files or .dSYM bundles next to the
binaries name the frames). On Windows a test that runs out of time is run
again under win_crashtrace.py too, which then prints the stack of every
thread: where a test that hangs is waiting or going round.

The log (--log, default _tests/engine-tests.log in the checkout) has every
failed test's output. In GitHub Actions new failures also appear in check
annotations and the job summary. Exit status: 0 when no test failed that is not in the baseline,
1 when one did, 2 when the suites could not be run.
"""

import argparse
import atexit
import concurrent.futures
import contextlib
import ctypes
import functools
import os
import platform
import re
import select
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
BASELINE = os.path.join(HERE, 'engine-tests-baseline.txt')
SUITES = ('lcs', 'ext', 'exec', 'lcb', 'compiler', 'parser', 'ide')
# the suites run when none is named: ide has its own step and baseline
DEFAULT_SUITES = ('lcs', 'ext', 'lcb', 'compiler', 'parser')
RESULT_ORDER = ('fail', 'xpass', 'xfail', 'pass', 'skip')
ANSI = re.compile(r'\x1b\[[0-9;]*[A-Za-z]|\x1b\(B')
RUNNER_LINE = re.compile(r'^(PASS|FAIL|XFAIL|XPASS|SKIP):\s+(.*?)\s+\[\d+/\d+\]\s*$')
TEST_HANDLER = re.compile(r'^\s*on\s+([^\s,;()"\[\]]+)', re.IGNORECASE)

# LiveCode Script test files whose tests must not run beside other tests
# with --jobs: they use fixed ports, the system clipboard, programs that they
# start and end, or files and registry keys of fixed names. (prefixes of
# the file's name in tests/lcs)
SERIAL_FILES = (
    'core/network/',        # ports 8001 and 8008 to 8010
    'liburl/',              # outside hosts, and their time limits
    'core/engine/clipboard',
    'core/chunks/cut',      # the clipboard
    'core/execution/deletion-in-messages',  # the clipboard, in TestCutTheSelection
    'core/execution/deletion-in-functions',  # the clipboard, in TestSeveral
    'core/interface/hypercard-scripts',  # the clipboard, in two of them
    'xtalkassistant/plugin',  # the clipboard, in four of them
    'core/files/files',     # Notepad or TextEdit, Test.txt on the Desktop, the registry
    'core/files/process-list',  # programs it starts and the list of them
    # exec: the legacy file tests make, rename and delete the same test.tmp
    # and folders in the one working folder all the tests share
    'files/',
    # exec: the legacy clipboard tests cut, copy and paste through the one
    # system clipboard; beside each other, one replaced what another had
    # put there before that one pasted it back
    'pasteboard/',
)

# Tests that act on the desktop of the computer they run on (see the
# docstring), as patterns matched against "<suite>: <test>".
INTRUSIVE = (
    # launch "notepad.exe" (TextEdit on macOS), then taskkill /IM notepad.exe:
    # ends every Notepad, the user's too; TestLaunchWith writes Test.txt on
    # the Desktop
    r'^lcs: core/files/files: TestLaunch(With)?$',
    # the legacy engine tests (engine/exec-tests): taskkill /IM notepad.exe
    # and cmd.exe, and the registry under HKEY_CURRENT_USER
    r'^exec: files/(ExecLaunch|ExecCloseProcess|ExecOpenProcess|Eval\w*Registry)',
)

# Those that act on the clipboard alone, which is a test's own with --xvfb
CLIPBOARD = (
    # set the clipboardData and the fullClipboardData
    r'^lcs: core/engine/clipboards?: ',
    # copy and paste objects and cards
    r'^lcs: core/engine/clipboard-objects: ',
    r'^lcs: core/chunks/cut: TestCutVar$',
    # cut, copy and paste a button
    r'^lcs: core/execution/deletion-in-messages: Test(CutTheSelection|CutTwoThings|DeleteWhatIsPasted)$',
    # copy and cut a button, with others that are not there
    r'^lcs: core/execution/deletion-in-functions: TestSeveral$',
    r'^lcs: core/network/socket-of-deleted-object: TestCut$',
    r'^exec: pasteboard/',
    # copy a text or a picture, and put back only the text of what was there, or
    # nothing
    r'^ext: script-libraries/mobileweb/tests/mobileweb: TestShareOffTheWeb$',
    r'^lcs: core/interface/hypercard-scripts: TestHyperCardScripts(PICTWriters|CorpusExternals)$',
    r'^lcs: xtalkassistant/plugin: Test(ACutOffAnswerIsShown|AnAllowanceIsForCodeTheCheckCanSee|'
    r'AnAnswerIsLaidOut|CopyTheConversation)$',
)


class SuiteError(Exception):
    pass


def log(msg=''):
    print(msg)
    sys.stdout.flush()


def host_family():
    if sys.platform.startswith('win'):
        return 'windows'
    if sys.platform == 'darwin':
        return 'mac'
    return 'linux'


def host_arch():
    """This computer's processor architecture, as the builds name it."""
    machine = platform.machine().lower()
    if machine in ('amd64', 'x86_64', 'x64'):
        return 'x86_64'
    if machine in ('arm64', 'aarch64'):
        return 'arm64'
    if machine in ('i386', 'i486', 'i586', 'i686', 'x86'):
        return 'x86'
    return machine


def tools_in(bin_dir, family):
    exe = '.exe' if family == 'windows' else ''
    if family == 'mac':
        engine = os.path.join(bin_dir, 'Standalone-Community.app', 'Contents', 'MacOS', 'Standalone-Community')
    else:
        engine = os.path.join(bin_dir, 'standalone-community' + exe)
    tools = {'engine': engine,
             'lc-compile': os.path.join(bin_dir, 'lc-compile' + exe),
             'lc-run': os.path.join(bin_dir, 'lc-run' + exe),
             'modules': os.path.join(bin_dir, 'modules', 'lci')}
    missing = [p for p in tools.values() if not os.path.exists(p)]
    if missing:
        raise SuiteError('not in the build output: %s' % ', '.join(missing))
    # the ide suite's engine, looked for only when that suite runs
    if family == 'mac':
        tools['development'] = os.path.join(bin_dir, 'LiveCode-Community.app', 'Contents', 'MacOS',
                                            'LiveCode-Community')
    else:
        tools['development'] = os.path.join(bin_dir, 'LiveCode-Community' + exe)
    # the server engine, which packages the test extensions for the ide suite
    tools['server'] = os.path.join(bin_dir, 'server-community' + exe)
    return tools


def lc_path(path):
    """A path as LiveCode scripts write it (forward slashes)."""
    return os.path.abspath(path).replace('\\', '/')


def linux_jvm_dir():
    """The folder of a JDK's libjvm.so on Linux (from JAVA_HOME, else from
    javac on the PATH), or None."""
    home = os.environ.get('JAVA_HOME')
    if not home:
        javac = shutil.which('javac')
        if javac is None:
            return None
        # <home>/bin/javac
        home = os.path.dirname(os.path.dirname(os.path.realpath(javac)))
    # lib/server since Java 9, jre/lib/<arch>/server in Java 8
    for sub in [os.path.join('lib', 'server')] + \
            [os.path.join('jre', 'lib', a, 'server') for a in ('amd64', 'aarch64', 'arm', 'i386')]:
        folder = os.path.join(home, sub)
        if os.path.isfile(os.path.join(folder, 'libjvm.so')):
            return folder
    return None


def child_env():
    env = dict(os.environ)
    # Headless: -ui needs no display, and a test must not reach one.
    for var in ('DISPLAY', 'WAYLAND_DISPLAY'):
        env.pop(var, None)
    # On Linux the engine loads Java as "libjvm.so", which it finds only on
    # the library path (libfoundation/src/foundation-java-jvm.cpp), as a
    # user of the engine's Java support sets it up: without it the Java
    # tests fail with "Could not initialise Java Runtime Environment"
    if sys.platform.startswith('linux'):
        jvm = linux_jvm_dir()
        if jvm is not None:
            env['LD_LIBRARY_PATH'] = os.pathsep.join(
                [jvm] + [x for x in env.get('LD_LIBRARY_PATH', '').split(os.pathsep) if x])
    return env


# The variable that makes the tests that need the internet skip themselves
# (tests/_testlib.livecodescript, "internet"), and the host and port the
# runner tries to reach before it decides (the host those tests use most).
NO_INTERNET = 'OXT_TEST_NO_INTERNET'
INTERNET_PROBE = ('livecode.com', 80)


def internet_reachable(address=INTERNET_PROBE, timeout=15):
    """Whether this computer can look up address's host and connect to its
    port, within about timeout seconds. The lookup and the connection run
    in a thread of their own: a lookup has no time limit, and a resolver
    that never answers must not hold the run."""
    reached = []

    def probe():
        try:
            socket.create_connection(address, timeout=timeout).close()
            reached.append(True)
        except (OSError, UnicodeError):
            pass

    thread = threading.Thread(target=probe, daemon=True)
    thread.start()
    thread.join(timeout)
    return bool(reached)


def decide_internet(environ, reachable=internet_reachable):
    """Sets NO_INTERNET in environ (the runner's own, which the engines it
    starts inherit through child_env) to "1" when it is not set and this
    computer cannot reach the internet, or to "0" when it can; a value
    already set is kept. Answers whether the tests that need the internet
    run."""
    if environ.get(NO_INTERNET, '') == '':
        environ[NO_INTERNET] = '0' if reachable() else '1'
    return environ[NO_INTERNET] != '1'


def kill_tree(proc):
    try:
        if os.name == 'nt':
            subprocess.run(['taskkill', '/F', '/T', '/PID', str(proc.pid)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            os.killpg(proc.pid, signal.SIGKILL)
    except (OSError, ProcessLookupError):
        pass
    try:
        proc.kill()
    except OSError:
        pass


@functools.lru_cache(maxsize=None)
def output_folder():
    """The folder for what the programs print: one for the whole run, in the
    temporary folder. In the temporary folder itself those files would come
    and go, on Windows, while a test that runs beside others goes through the
    files there (files/EvalFiles of the legacy engine tests)."""
    folder = tempfile.mkdtemp(prefix='engine-tests-')
    atexit.register(shutil.rmtree, folder, ignore_errors=True)
    return folder


def run_process(cmd, cwd, env, timeout):
    """(exit status or None after a timeout, stdout text, stderr text).

    The output goes to temporary files, not pipes: a program the test starts
    (launch, open process) inherits the engine's handles and can outlive it,
    and a pipe would then never reach its end."""
    kwargs = {}
    if os.name == 'nt':
        kwargs['creationflags'] = subprocess.CREATE_NEW_PROCESS_GROUP
    else:
        kwargs['start_new_session'] = True
    folder = output_folder()
    with tempfile.TemporaryFile(dir=folder) as out_file, tempfile.TemporaryFile(dir=folder) as err_file:
        try:
            proc = subprocess.Popen(cmd, cwd=cwd, env=env, stdin=subprocess.DEVNULL,
                                    stdout=out_file, stderr=err_file, **kwargs)
        except OSError as e:
            raise SuiteError('cannot run %s: %s' % (cmd[0], e))
        try:
            status = proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            kill_tree(proc)
            proc.wait()
            status = None
        out_file.seek(0)
        err_file.seek(0)
        return (status, out_file.read().decode('utf-8', 'replace'),
                err_file.read().decode('utf-8', 'replace'))


# libX11 before 1.7 ends a program now and then with these words, for a fault
# of its own: when an event and the answer to a request come in between its
# look for the one and its look for the other, it takes the event for one from
# a request that is still to be made (https://bugs.launchpad.net/bugs/1782984).
# Ubuntu 20.04, in whose container CI builds, has 1.6.9 without the repair, and
# a slow program meets it more often. In December 2026 it ended the first run
# of the GTK 3 build's TestAHandlerWhileAStackOpensAsTheMenu in 4 of 18 builds.
# With that moment made longer by 0.3 ms it did so in 24 of 24 runs, and in none
# with the library's own repair added to 1.6.9, or with 1.7.5 or 1.8.7. So such
# a run counts for nothing, and is made again: a fault of the engine's own is
# there each time. (Three runs were too few: on a slow ARM machine it ended all
# three of them on 2026-12-30.)
X_LIBRARY_ENDED_IT = 'Unknown sequence number while processing queue'
MOST_RUNS_FOR_THE_X_LIBRARY = 10


# What a LiveCode Script test prints when it skips itself because the engine
# has no windows (TestSkipIfNot "ui")
NEEDS_WINDOWS = re.compile(r'(?m)^ok\b.*# SKIP test requires ui\s*$')


# What the name of a test ends with that an engine with windows ran a second
# time (--with-windows)
WITH_WINDOWS = ' (with windows)'

# This computer's own screen, with its mouse and its clipboard (--on-screen): one test at a
# time has it
THIS_SCREEN = threading.Lock()


def mouse_to_the_middle():
    """Moves the mouse of this computer to the middle of its screen (Windows and macOS)."""
    if sys.platform == 'win32':
        user = ctypes.windll.user32
        user.SetCursorPos(user.GetSystemMetrics(0) // 2, user.GetSystemMetrics(1) // 2)
    elif sys.platform == 'darwin':
        class Point(ctypes.Structure):
            _fields_ = [('x', ctypes.c_double), ('y', ctypes.c_double)]

        graphics = ctypes.CDLL('/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics')
        graphics.CGMainDisplayID.restype = ctypes.c_uint32
        for size in (graphics.CGDisplayPixelsWide, graphics.CGDisplayPixelsHigh):
            size.argtypes, size.restype = [ctypes.c_uint32], ctypes.c_size_t
        graphics.CGWarpMouseCursorPosition.argtypes = [Point]
        display = graphics.CGMainDisplayID()
        graphics.CGWarpMouseCursorPosition(Point(graphics.CGDisplayPixelsWide(display) // 2,
                                                 graphics.CGDisplayPixelsHigh(display) // 2))


@contextlib.contextmanager
def this_screen():
    """This computer's own screen for one test (--on-screen). The mouse begins in its middle, as
    on a screen that Xvfb has just made: a test leaves it where it needed it, and the windows of
    the next one can be there."""
    with THIS_SCREEN:
        mouse_to_the_middle()
        yield


# How long a program that was asked to end may take, in seconds
END_TIME = 10


def end_process(process):
    """Ends a program that was started here. One that does not end when it is asked to is
    killed: an Xvfb missed the signal once, and the run waited for it without an end."""
    process.terminate()
    try:
        process.wait(END_TIME)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


class Screen:
    """A screen for one test (--xvfb): an X server that starts for it and ends
    with it. "with Screen() as display" gives its DISPLAY."""

    def __enter__(self):
        ready, number_out = os.pipe()
        try:
            self.server = subprocess.Popen(
                ['Xvfb', '-displayfd', str(number_out), '-screen', '0', '1280x1024x24', '-nolisten', 'tcp'],
                pass_fds=(number_out,), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL)
        except OSError as e:
            os.close(ready)
            raise SuiteError('cannot run Xvfb: %s' % e)
        finally:
            os.close(number_out)
        # It takes the first number that is free, and says which when it is
        # ready
        number = b''
        try:
            while not number.endswith(b'\n'):
                some = select.select([ready], [], [], 30)[0] and os.read(ready, 16)
                if not some:
                    self.__exit__()
                    raise SuiteError('Xvfb did not start (its status: %s)' % self.server.returncode)
                number += some
        finally:
            os.close(ready)
        return ':' + number.decode('ascii').strip()

    def __exit__(self, *exception):
        end_process(self.server)


def describe_status(status):
    if status is None:
        return 'ran out of time'
    if status < 0:
        try:
            name = signal.Signals(-status).name
        except ValueError:
            name = 'signal %d' % -status
        return 'killed by %s' % name
    if os.name == 'nt' and status >= 0xC0000000:
        return 'crashed with exception 0x%08X' % status
    return 'exited with status %d' % status


# The signals of a crash; Python has no SIGBUS on Windows
CRASH_SIGNALS = tuple(getattr(signal, name) for name in ('SIGSEGV', 'SIGABRT', 'SIGBUS', 'SIGILL', 'SIGFPE')
                      if hasattr(signal, name))


def crashed(status):
    if status is None:
        return False
    if status < 0:
        return -status in CRASH_SIGNALS
    return os.name == 'nt' and status >= 0xC0000000


def analyse_tap(text):
    """Count the TAP results of text as _testerlib.livecodescript's
    TesterTapAnalyse does; returns (counts, failure lines)."""
    counts = dict((k, 0) for k in RESULT_ORDER)
    failures = []
    for line in text.splitlines():
        words = line.split()
        if not words:
            continue
        if words[0].lower() == 'ok' or words[0].lower().startswith('ok-'):
            okay = True
        elif words[0].lower() == 'not' and len(words) > 1 and words[1].lower().startswith('ok'):
            okay = False
        else:
            continue
        tail = line[line.index('#') + 1:] if '#' in line else line
        directive = (tail.split() or [''])[0].upper()
        todo, skip = directive == 'TODO', directive == 'SKIP'
        if okay:
            counts['xpass' if todo else 'skip' if skip else 'pass'] += 1
        elif todo:
            counts['xfail'] += 1
        else:
            counts['fail'] += 1
            failures.append(line.strip())
    return counts, failures


# How many diagnostic lines a failure line is given, and how much of each: the
# log file has all of them. (A test of a table of cases has one line for each
# case that differs)
DIAGNOSTICS = 12
DIAGNOSTIC_LENGTH = 200


def explain_failures(text, failures):
    """The failure lines that analyse_tap found in text, each with the
    diagnostic lines right below it: what a TestAssertIs expected and got, or
    the error that a handler threw. The console of a build says why a test
    failed then, and not only which one."""
    lines = [line.strip() for line in text.splitlines()]
    explained = []
    at = 0
    for failure in failures:
        at = lines.index(failure, at) + 1
        said = [failure]
        while at < len(lines) and lines[at].startswith('#') and len(said) <= DIAGNOSTICS:
            shown = ' '.join(lines[at].split())
            said.append(shown if len(shown) <= DIAGNOSTIC_LENGTH else shown[:DIAGNOSTIC_LENGTH - 3] + '...')
            at += 1
        explained.append(' '.join(said))
    return explained


def worst(counts):
    for key in RESULT_ORDER:
        if counts.get(key):
            return key
    return 'pass'


def outcome_of(counts, text):
    """The result of a test that printed text: its worst TAP result, but
    SKIP for a LiveCode Script test whose only pass is the test runner's
    own check that the script compiles (a TestSkipIf in the TestSetup,
    for example, skips all of the test after that)."""
    outcome = worst(counts)
    if outcome == 'pass' and counts['skip'] and \
            counts['pass'] == len(re.findall(r'(?m)^ok - script compiles\s*$', text)):
        return 'skip'
    return outcome


class Result:
    def __init__(self, suite, name, outcome, counts=None, output='', details=None):
        self.suite = suite
        self.name = name
        self.outcome = outcome      # one of RESULT_ORDER
        self.counts = counts or {}
        self.output = output
        self.details = details or []

    @property
    def ident(self):
        return '%s: %s' % (self.suite, self.name)


# ---------------------------------------------------------------------------
# Preparation: the LiveCode Builder modules the tests load

def compile_test_modules(tools, repo, log_lines):
    """Compile every .lcb under tests/ to _tests/_build/<path>.lcm, in
    dependency order, as tests/Makefile's lcm_compile does. Returns the
    sources that did not compile."""
    tests = os.path.join(repo, 'tests')
    build = os.path.join(repo, '_tests', '_build')
    os.makedirs(build, exist_ok=True)
    sources = []
    for root, dirs, files in os.walk(tests):
        dirs.sort()
        for f in sorted(files):
            if f.endswith('.lcb'):
                sources.append(os.path.relpath(os.path.join(root, f), tests).replace('\\', '/'))
    base = [tools['lc-compile'], '--modulepath', build, '--modulepath', tools['modules']]
    status, out, err = run_process(base + ['--deps', 'order', '--'] + sources, tests, child_env(), 300)
    order = [x.strip().replace('\\', '/') for x in out.splitlines() if x.strip()]
    if status != 0 or not order:
        log_lines.append('lc-compile --deps order failed (%s): %s' % (describe_status(status), err.strip()))
        order = sources
    # --deps order names the files as given; keep any it left out at the end
    order += [s for s in sources if s not in order]
    failed = []
    for src in order:
        if src not in sources:
            continue
        out_file = os.path.join(build, os.path.splitext(src)[0] + '.lcm')
        os.makedirs(os.path.dirname(out_file), exist_ok=True)
        status, out, err = run_process(base + ['--output', out_file, '--', src], tests, child_env(), 300)
        if status != 0:
            failed.append(src)
            log_lines.append('lc-compile %s: %s' % (src, describe_status(status)))
            log_lines.extend('    ' + x for x in (out + err).splitlines() if x.strip())
    return failed


def package_test_extensions(tools, repo, log_lines):
    """Package the test extensions of tests/lcs/extensions into
    _tests/_build/packaged_extensions, as tests/Makefile's extensions_compile
    does before LiveCode's runs: the standalone builder's tests in
    tests/ide-support (assembly, java, resources, androidpermissions) load
    them from there. The modules' interfaces are copied beside them first,
    as the Makefile does, so that lc-compile finds com.livecode.foreign and
    the rest. Returns the extensions that were not packaged. The extensions
    have no documentation, so extension-utils reports "Required
    documentation not found" for each, as it does in LiveCode's runs; those
    lines are kept in the log only when an extension was not packaged."""
    tests = os.path.join(repo, 'tests')
    build = os.path.join(repo, '_tests', '_build')
    packaged = os.path.join(build, 'packaged_extensions')
    sources = []
    for root, dirs, files in os.walk(os.path.join(tests, 'lcs', 'extensions')):
        dirs.sort()
        for f in sorted(files):
            if f.endswith('.lcb'):
                sources.append(os.path.relpath(os.path.join(root, f), tests).replace('\\', '/'))
    if not sources:
        return []
    if not os.path.exists(tools['server']):
        log_lines.append('not in the build output: %s: the test extensions were not packaged' % tools['server'])
        return sources
    os.makedirs(build, exist_ok=True)
    for f in os.listdir(tools['modules']):
        src = os.path.join(tools['modules'], f)
        if os.path.isfile(src):
            shutil.copyfile(src, os.path.join(build, f))
    shutil.rmtree(packaged, ignore_errors=True)
    utils = os.path.join(repo, 'extensions', 'script-libraries', 'extension-utils', 'resources',
                         'extension-utils.lc')
    cmd = [tools['server'], utils, 'buildlcbextensions',
           os.path.join(repo, 'ide-support', 'revdocsparser.livecodescript'), packaged, 'false',
           os.path.abspath(tools['lc-compile']), build, ''] + sources
    status, out, err = run_process(cmd, tests, child_env(), 600)
    # an extension is packaged when its folder has its module
    names = set()
    if os.path.isdir(packaged):
        names = set(n for n in os.listdir(packaged)
                    if os.path.isfile(os.path.join(packaged, n, 'module.lcm')))
    failed = []
    for src in sources:
        with open(os.path.join(tests, src), encoding='utf-8', errors='replace') as f:
            m = re.search(r'^\s*(?:library|widget|module)\s+([\w.]+)', f.read(), re.M)
        # a support module is packaged inside its library's folder
        if m and not m.group(1).endswith('.support') and m.group(1) not in names:
            failed.append(src)
    if failed or status != 0:
        log_lines.append('extension-utils buildlcbextensions (%s): not packaged: %s'
                         % (describe_status(status), ', '.join(failed) or 'none'))
        log_lines.extend('    ' + x for x in (out + err).splitlines() if x.strip())
    return failed


# ---------------------------------------------------------------------------
# The suites

def lcs_tests(root, pattern, suite='lcs', base=None):
    """(test file, handler) pairs in the order the test runner finds them:
    .livecodescript files whose names do not start with "_" or ".", in
    folders not starting with ".", and in each the "on Test..." handlers
    except TestSetup and TestTearDown (TesterParseTestCommandNames). A test
    is named by its file's path in base (default: root), without the
    extension, and its handler."""
    tests = []
    for folder, dirs, files in os.walk(root):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.'))
        for f in sorted(files):
            if not f.endswith('.livecodescript') or f.startswith(('_', '.')):
                continue
            path = os.path.join(folder, f)
            pretty = os.path.relpath(path, base or root).replace('\\', '/')[:-len('.livecodescript')]
            seen = set()
            with open(path, encoding='utf-8-sig', errors='replace') as fh:
                for line in fh:
                    m = TEST_HANDLER.match(line)
                    if not m or not m.group(1).lower().startswith('test'):
                        continue
                    name = m.group(1)
                    if name.lower() in ('testsetup', 'testteardown'):
                        continue
                    if name.lower() in seen:
                        raise SuiteError('duplicate test name %s in %s' % (name, path))
                    seen.add(name.lower())
                    ident = '%s: %s' % (pretty, name)
                    if pattern and not re.search(pattern, suite + ': ' + ident):
                        continue
                    tests.append((path, name, ident))
    return tests


def exec_suite_tests(repo, pattern):
    """The exec suite's tests: the .test files of engine/exec-tests, made
    into LiveCode Script tests in _tests/_exec by tools/ci/exec_tests.py,
    named by their path in engine/exec-tests ("exec: math/EvalAbs:
    TestBlock1")."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import exec_tests
    out = os.path.join(repo, '_tests', '_exec')
    shutil.rmtree(out, ignore_errors=True)
    written, errors, empty = exec_tests.write_all(os.path.join(repo, 'engine', 'exec-tests'), out)
    if errors:
        raise SuiteError('engine/exec-tests: not converted: %s'
                         % '; '.join('%s (%s)' % e for e in errors))
    return lcs_tests(out, pattern, 'exec', out)


def ext_tests(repo, pattern):
    """The ext suite's tests: those lcs_tests finds in each folder named
    tests or test of extensions/ (an extension's own), named by their path
    in extensions/."""
    root = os.path.join(repo, 'extensions')
    tests = []
    for folder, dirs, files in os.walk(root):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.'))
        if os.path.basename(folder) in ('tests', 'test'):
            tests += lcs_tests(folder, pattern, 'ext', root)
            dirs[:] = []
    return tests


def crash_trace(cmd, cwd, env, family, symbol_dirs, timeout):
    """Run cmd again under a debugger and return its report lines."""
    if family == 'windows':
        tracer = [sys.executable, os.path.join(HERE, 'win_crashtrace.py'), '--timeout', str(timeout)]
        for d in symbol_dirs:
            tracer += ['--symbols', d]
        full = tracer + ['--'] + cmd
    elif family == 'linux' and shutil.which('gdb'):
        full = ['gdb', '-batch', '-q', '-nx', '-ex', 'set pagination off', '-ex', 'run',
                '-ex', 'bt 40', '--args'] + cmd
    elif family == 'mac' and shutil.which('lldb'):
        full = ['lldb', '--batch', '-o', 'run', '-k', 'bt 40', '-k', 'quit 1', '--'] + cmd
    else:
        return ['(no debugger to trace the crash with)']
    status, out, err = run_process(full, cwd, env, timeout + 60)
    text = err if family == 'windows' else out + err
    keep = []
    for line in text.splitlines():
        s = line.rstrip()
        if family == 'windows' and not (s.startswith('win_crashtrace:') or s.startswith('  #')):
            continue
        if family != 'windows' and not re.match(r'\s*(#\d+|\*?\s*frame #\d+|thread #|Program received|'
                                                 r'Process \d+ stopped|stop reason)', s):
            continue
        keep.append(s)
    return keep or ['(the crash did not happen again under the debugger: %s)' % describe_status(status)]


# A test that ran out of time is run again under the debugger for at most
# this long, and at most this often while it ends by itself instead.
HANG_TRACE_SECONDS = 120
HANG_TRACE_TRIES = 3


def hang_trace(cmd, cwd, symbol_dirs, timeout):
    """Run cmd (a test that ran out of time) again under win_crashtrace.py,
    which prints the stack of every thread when it is still running after
    the timeout; returns the report lines. A hang that comes only sometimes
    may not come again: the test is then run again, HANG_TRACE_TRIES in
    all."""
    seconds = min(timeout, HANG_TRACE_SECONDS)
    tracer = [sys.executable, os.path.join(HERE, 'win_crashtrace.py'), '--timeout', str(seconds),
              '--hang-trace']
    for d in symbol_dirs:
        tracer += ['--symbols', d]
    for _ in range(HANG_TRACE_TRIES):
        status, out, err = run_process(tracer + ['--'] + cmd, cwd, child_env(), seconds + 60)
        keep = [line.rstrip() for line in err.splitlines()
                if line.startswith('win_crashtrace:') or line.startswith('  #')]
        if status == 4 or status is None:
            return keep or ['(the debugger printed nothing)']
    return ['(the test ended by itself each of the %d times it was run again: %s)'
            % (HANG_TRACE_TRIES, describe_status(status))]


def run_test_process(cmd, tests_dir, env, timeout):
    """Run one test command; returns (status, TAP text, details, seconds). It
    runs again when the X library ended it (X_LIBRARY_ENDED_IT)."""
    for _ in range(MOST_RUNS_FOR_THE_X_LIBRARY):
        started = time.monotonic()
        status, out, err = run_process(cmd, tests_dir, env, timeout)
        took = time.monotonic() - started
        if not crashed(status) or X_LIBRARY_ENDED_IT not in err:
            break
    text = out
    details = []
    if status != 0:
        text += '\nnot ok # Subprocess %s\n' % describe_status(status)
        details.append('the engine %s after %.0f s' % (describe_status(status), took))
        if err.strip():
            details.append('stderr:')
            details.extend('    ' + x for x in err.splitlines() if x.strip())
    return status, text, details, took


def run_test(suite, ident, cmd, cwd, env, args, known, family, symbol_dirs, out=None, where=''):
    """Run one test (a process that prints TAP) and return its Result. A
    failure that is not known, unless the test ran out of time, is run
    again (--retries): one that passes then is reported as flaky, with the
    first run's output, and does not fail the check. A crash that stays is
    run under a debugger. The result line goes to out (a list) when given,
    else to the console, with where it ran."""
    status, text, details, took = run_test_process(cmd, cwd, env, args.timeout)
    counts, failures = analyse_tap(text)
    outcome = outcome_of(counts, text)
    flaky = None
    # (not one that ran out of time: that would most likely take as long again)
    if outcome == 'fail' and status is not None and '%s: %s' % (suite, ident) not in known:
        first = (text, details, failures)
        for _ in range(args.retries):
            status, text, details, took = run_test_process(cmd, cwd, env, args.timeout)
            counts, failures = analyse_tap(text)
            outcome = outcome_of(counts, text)
            if outcome != 'fail':
                flaky = first
                break
    if outcome == 'fail' and crashed(status):
        details.append('stack trace (run again under a debugger):')
        details.extend('    ' + x for x in crash_trace(cmd, cwd, env, family, symbol_dirs, args.timeout))
    if outcome == 'fail' and status is None and family == 'windows':
        details.append('where it was when it ran out of time (run again under a debugger, every thread):')
        details.extend('    ' + x for x in hang_trace(cmd, cwd, symbol_dirs, args.timeout))
    result = Result(suite, ident, outcome, counts, text, details)
    result.failures = explain_failures(text, failures)
    if flaky is not None:
        result.flaky = True
        result.details = ['failed on the first run, passed on the second; the first run:'] + \
            flaky[1] + [flaky[0].rstrip()]
        result.failures = explain_failures(flaky[0], flaky[2])
    tally = sum(counts.values())
    line = '%-5s %s%s [%d/%d]%s%s%s' % (outcome.upper(), '' if suite == 'lcs' else suite + ': ', ident,
                                        counts['pass'] + counts['xfail'] + counts['skip'], tally,
                                        where,
                                        '' if took < 30 else ' (%.0f s)' % took,
                                        ' (flaky: failed the first time)' if flaky is not None else '')
    if out is None:
        log(line)
    else:
        out.append(line)
    return result


def run_lcs(tools, repo, family, args, symbol_dirs, known, suite='lcs'):
    """The lcs suite, or with suite "ext" the ext suite, which runs the same
    way."""
    tests_dir = os.path.join(repo, 'tests')
    runner = lc_path(os.path.join(tests_dir, '_testrunner.livecodescript'))
    if suite == 'ext':
        tests = ext_tests(repo, args.filter)
        log('Extension tests: %d in %s' % (len(tests), lc_path(os.path.join(repo, 'extensions'))))
    elif suite == 'exec':
        tests = exec_suite_tests(repo, args.filter)
        log('Legacy engine tests (engine/exec-tests): %d, made into %s'
            % (len(tests), lc_path(os.path.join(repo, '_tests', '_exec'))))
    else:
        tests = lcs_tests(os.path.join(tests_dir, 'lcs'), args.filter)
        log('LiveCode Script tests: %d in %s' % (len(tests), lc_path(os.path.join(tests_dir, 'lcs'))))
    env = child_env()
    # (Notepad comes in front of the window of another test)
    need_this_screen = INTRUSIVE + CLIPBOARD if args.on_screen else ()
    intrusive = INTRUSIVE if args.xvfb else INTRUSIVE + CLIPBOARD
    if args.desktop_tests or os.environ.get('CI', '').lower() == 'true':
        intrusive = ()

    def run_file(file_tests, out):
        file_results = []
        for path, name, ident in file_tests:
            if any(re.search(x, suite + ': ' + ident) for x in intrusive):
                result = Result(suite, ident, 'skip', {'skip': 1},
                                'ok # SKIP acts on this computer\'s desktop (run with --desktop-tests)\n')
                result.failures = []
                file_results.append(result)
                line = 'SKIP  %s (acts on the desktop; --desktop-tests runs it)' % ident
                if out is None:
                    log(line)
                else:
                    out.append(line)
                continue
            invoke = [runner, 'invoke', lc_path(path), name]
            lines = []
            alone = any(re.search(x, suite + ': ' + ident) for x in need_this_screen)
            with THIS_SCREEN if alone else contextlib.nullcontext():
                result = run_test(suite, ident, [tools['engine'], '-ui'] + invoke, tests_dir, env, args, known,
                                  family, symbol_dirs, lines)
            on_a_screen = (args.xvfb or args.on_screen) and NEEDS_WINDOWS.search(result.output)
            if on_a_screen:
                lines = []
                with Screen() if args.xvfb else this_screen() as display:
                    result = run_test(suite, ident, [tools['engine']] + invoke, tests_dir,
                                      dict(env, DISPLAY=display) if args.xvfb else env, args, known, family,
                                      symbol_dirs, lines, ' (on a screen)')
                result.on_a_screen = True
            file_results.append(result)
            if args.with_windows and not on_a_screen and re.search(args.with_windows, suite + ': ' + ident):
                # (its windows do not come in front of those of another)
                with this_screen() if args.on_screen else contextlib.nullcontext():
                    file_results.append(run_test(suite, ident + WITH_WINDOWS, [tools['engine']] + invoke, tests_dir,
                                                 env, args, known, family, symbol_dirs, lines))
            for line in lines:
                if out is None:
                    log(line)
                else:
                    out.append(line)
        return file_results

    if args.jobs <= 1:
        return run_file(tests, None)

    # With --jobs, the files run side by side, the tests of a file one after
    # the other; the files of SERIAL_FILES run one after the other in one of
    # the workers, so that none of them runs beside another. A file's lines
    # are printed when it is done, and the results keep the order of a run
    # without --jobs.
    files = []
    for test in tests:
        name = test[2].split(': ', 1)[0]
        if not files or files[-1][0] != name:
            files.append((name, []))
        files[-1][1].append(test)
    serial = [f for f in files if f[0].startswith(SERIAL_FILES)]

    def run_serial(out):
        return dict((name, run_file(file_tests, out)) for name, file_tests in serial)

    by_file = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        running = {}
        if serial:
            out = []
            running[pool.submit(run_serial, out)] = (None, out)
        for name, file_tests in files:
            if not name.startswith(SERIAL_FILES):
                out = []
                running[pool.submit(run_file, file_tests, out)] = (name, out)
        for future in concurrent.futures.as_completed(running):
            name, out = running[future]
            if name is None:
                by_file.update(future.result())
            else:
                by_file[name] = future.result()
            for line in out:
                log(line)
    return [r for name, _ in files for r in by_file[name]]


def run_lcb(tools, repo, family, args, symbol_dirs, known):
    """The LiveCode Builder tests of tests/lcb, as tests/Makefile's
    lcb-check runs them, but each handler in its own lc-run from here:
    tests/_testrunner.lcb does the same but refuses to run on Windows."""
    tests_dir = os.path.join(repo, 'tests')
    build = os.path.join(repo, '_tests', '_build')
    testlib = os.path.join(build, '_testlib.lcm')
    root = os.path.join(tests_dir, 'lcb')
    env = child_env()
    modules = []
    for folder, dirs, files in os.walk(root):
        dirs.sort()
        for f in sorted(files):
            if f.endswith('.lcb'):
                modules.append(os.path.relpath(os.path.join(folder, f), tests_dir).replace('\\', '/')[:-4])
    log('LiveCode Builder tests: %d modules in %s' % (len(modules), lc_path(root)))
    results = []
    for module in modules:
        lcm = os.path.join(build, module + '.lcm')
        if not os.path.isfile(lcm) or not os.path.isfile(testlib):
            ident = '%s: (the module)' % module
            if not args.filter or re.search(args.filter, 'lcb: ' + ident):
                results.append(Result('lcb', ident, 'fail', {'fail': 1}, 'not ok # the module did not compile\n'))
                results[-1].failures = ['not ok # the module did not compile']
                log('FAIL  lcb: %s' % ident)
            continue
        status, out, err = run_process([tools['lc-run'], '-l', testlib, '--list-handlers', lcm],
                                       tests_dir, env, args.timeout)
        handlers = [h.strip() for h in out.splitlines() if h.strip().lower().startswith('test')]
        if status != 0:
            ident = '%s: (the module)' % module
            if not args.filter or re.search(args.filter, 'lcb: ' + ident):
                text = 'not ok # lc-run --list-handlers %s\n' % describe_status(status)
                results.append(Result('lcb', ident, 'fail', {'fail': 1}, text + err))
                results[-1].failures = [text.strip()]
                log('FAIL  lcb: %s' % ident)
            continue
        for handler in handlers:
            ident = '%s: %s' % (module, handler)
            if args.filter and not re.search(args.filter, 'lcb: ' + ident):
                continue
            cmd = [tools['lc-run'], '-l', testlib, '--handler', handler, lcm]
            results.append(run_test('lcb', ident, cmd, tests_dir, env, args, known, family, symbol_dirs))
    return results


# The line the test runners end with (TesterRunPrintSummary): the ide
# suite's runner quits with 0 whatever the tests did, so only this line
# shows that it got to the end
SUMMARY_LINE = re.compile(r'^(All \d+ tests (passed|behaved as expected)|\d+ OF \d+ TESTS FAILED)\s*$', re.M)


def run_runner_suite(suite, tools, repo, args):
    tests_dir = os.path.join(repo, 'tests')
    env = child_env()
    env['TEST_SUITE_LOG_FILE'] = os.path.join(repo, '_tests', '_%s_test_suite.log' % suite)
    if suite == 'ide':
        # In the development environment the runner runs every test itself
        # (TestRunnerImpl_DoInvoke), with no "run" argument; names are
        # given relative to the checkout (ide/tests/..., tests/ide-support/...)
        engine = tools['development']
        if not os.path.exists(engine):
            raise SuiteError('not in the build output: %s (the ide suite\'s development engine)' % engine)
        cwd = os.path.join(repo, 'ide', 'tests')
        cmd = [engine, '-ui', lc_path(os.path.join(cwd, '_testrunner.livecodescript'))]
        names_in = repo
    else:
        script = {'compiler': '_compilertestrunner.livecodescript',
                  'parser': '_parsertestrunner.livecodescript'}[suite]
        if suite == 'compiler':
            env['LC_COMPILE'] = os.path.abspath(tools['lc-compile'])
        cwd = tests_dir
        cmd = [tools['engine'], '-ui', lc_path(os.path.join(tests_dir, script)), 'run']
        names_in = tests_dir
    # (the ide suite opens each window of the IDE many times, and builds and
    # runs standalones: about 15 minutes on a four-processor Linux computer,
    # 2027-01-01; a dialog that waits for an answer with -ui would wait for
    # ever)
    status, out, err = run_process(cmd, cwd, env, max(args.timeout, 2400 if suite == 'ide' else 600))
    results = []
    current = None
    for line in ANSI.sub('', out).splitlines():
        m = RUNNER_LINE.match(line.strip())
        if not m:
            # The runner prints a failed test's TAP lines after its result
            if current is not None and line.strip():
                current.output += line.rstrip() + '\n'
                if line.lstrip().startswith('not ok'):
                    current.failures.append(line.strip())
            continue
        current = None
        name = m.group(2).strip()
        # The runner names a test "<file without extension>: <test>", the
        # file as given: make it relative to tests/ (the ide suite: to the
        # checkout)
        prefix = lc_path(names_in) + '/'
        if name.startswith(prefix):
            name = name[len(prefix):]
        if name.startswith(': '):
            name = name[2:]
        if args.filter and not re.search(args.filter, '%s: %s' % (suite, name)):
            continue
        outcome = m.group(1).lower()
        result = Result(suite, name, outcome)
        result.failures = []
        results.append(result)
        if outcome in ('fail', 'xpass'):
            current = result
        log('%-5s %s: %s' % (outcome.upper(), suite, name))
    # The runner exits with 1 when a test failed; anything else, or no
    # results at all, is the runner itself failing. So is a run that never
    # printed its summary: an ide run quits with 0 either way, and the others
    # stop with 1 at a test that they cannot read (a word after "%" that they
    # do not know, two tests of one name), so that no test after it runs
    if status not in (0, 1) or not results or not SUMMARY_LINE.search(ANSI.sub('', out)):
        details = ['the %s test runner %s with %d result(s)' % (suite, describe_status(status), len(results))]
        details += ['    ' + x for x in (out + err).splitlines() if x.strip()][-40:]
        results.append(Result(suite, '(the test runner)', 'fail', details=details))
        log('FAIL  %s: (the test runner) %s' % (suite, describe_status(status)))
    return results


# ---------------------------------------------------------------------------
# Baselines and reports

def read_baseline(path):
    """{"<suite>: <test>": may it pass} of a baseline file: a line is a
    test, "? " before it marks one that fails only sometimes (its passing is
    not reported), text after " #" is a comment."""
    entries = {}
    if not os.path.isfile(path):
        return entries
    with open(path, encoding='utf-8') as f:
        for line in f:
            text = line.split(' #', 1)[0].strip()
            if not text or text.startswith('#'):
                continue
            sometimes = text.startswith('?')
            if sometimes:
                text = text[1:].strip()
            entries[text] = sometimes
    return entries


def family_baseline(baseline, family):
    stem, ext = os.path.splitext(baseline)
    return '%s-%s%s' % (stem, family, ext)


def write_family_baseline(path, family, failing, shared, previous):
    """Rewrite the family's baseline: the failures not in the shared one,
    and the entries marked "?" (may pass) that it had, with their comments."""
    lines = ['# Engine test suite (tools/ci/run_engine_tests.py): tests known to fail on %s' % family,
             '# that are not in engine-tests-baseline.txt (the failures on every platform).',
             '# One "<suite>: <test>" per line; "? " before it: fails only sometimes;',
             '# text after " #" is a comment.', '']
    keep = set(failing) | set(k for k, v in previous.items() if v[0])
    for ident in sorted(keep - set(shared)):
        sometimes, comment = previous.get(ident, (False, None))
        lines.append(('? ' if sometimes else '') + ident + ('  # ' + comment if comment else ''))
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')


def baseline_entries(path):
    """{"<suite>: <test>": (sometimes, comment)} of a baseline file."""
    entries = {}
    if os.path.isfile(path):
        with open(path, encoding='utf-8') as f:
            for line in f:
                if not line.strip() or line.lstrip().startswith('#'):
                    continue
                ident, _, comment = line.partition(' #')
                ident = ident.strip()
                sometimes = ident.startswith('?')
                if sometimes:
                    ident = ident[1:].strip()
                entries[ident] = (sometimes, comment.strip() or None)
    return entries


def append_summary(markdown):
    path = os.environ.get('GITHUB_STEP_SUMMARY')
    if path:
        with open(path, 'a', encoding='utf-8', newline='\n') as f:
            f.write(markdown + '\n')


OUTPUT_HEADER = '### TEST '


def write_output(path, engine, results):
    """Every test's result and what it printed, in the form
    tools/ci/compare_test_output.py reads: a "### TEST <outcome> <suite>:
    <test>" line, then the test's TAP output and details."""
    os.makedirs(os.path.dirname(path) or '.', exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('# Engine: %s\n' % engine)
        for r in results:
            f.write('%s%s %s\n' % (OUTPUT_HEADER, r.outcome, r.ident))
            if r.output:
                f.write(r.output.rstrip() + '\n')
            for line in r.details:
                f.write(line + '\n')


def main(argv=None):
    ap = argparse.ArgumentParser(description='Run the engine test suites of tests/ against a build and compare '
                                             'the failures with a baseline.')
    ap.add_argument('--bin', dest='bin_dir', required=True, metavar='DIR', help='build output folder')
    ap.add_argument('--repo', default=REPO, metavar='DIR', help='source checkout (default: %(default)s)')
    ap.add_argument('--suite', action='append', choices=SUITES,
                    help='suite to run (repeatable; default: all but ide)')
    ap.add_argument('--filter', metavar='REGEX', help='run only the tests whose "<suite>: <test>" matches')
    ap.add_argument('--baseline', default=BASELINE, metavar='FILE', help='default: %(default)s')
    ap.add_argument('--update-baseline', action='store_true',
                    help='rewrite the platform family\'s baseline with the failures not in the shared one')
    ap.add_argument('--timeout', type=int, default=300, metavar='SECONDS',
                    help='time limit of one test (default: %(default)s)')
    ap.add_argument('--symbols', action='append', default=[], metavar='DIR',
                    help='Windows: folders with the .pdb files for crash traces (default: --bin)')
    ap.add_argument('--log', metavar='FILE', help='default: _tests/engine-tests.log in the checkout')
    ap.add_argument('--output', metavar='FILE',
                    help='also write every test\'s result and its whole TAP output to FILE, for '
                         'tools/ci/compare_test_output.py to compare two builds\' runs')
    ap.add_argument('--jobs', type=int, default=1, metavar='N',
                    help='run the LiveCode Script tests of N files at a time (default: %(default)s)')
    ap.add_argument('--retries', type=int, default=1, metavar='N',
                    help='run a failed test that is not in the baseline again, at most N times '
                         '(default: %(default)s; 0 never)')
    ap.add_argument('--desktop-tests', action='store_true',
                    help='also run the tests that act on this computer\'s desktop (always run in CI)')
    ap.add_argument('--xvfb', action='store_true',
                    help='on Linux: also run the tests that need windows, a mouse or the clipboard, each on a '
                         'screen of its own (needs Xvfb and the libraries that the engine draws with)')
    ap.add_argument('--on-screen', action='store_true',
                    help='on Windows and macOS: also run the tests that need windows, a mouse or a keyboard, one '
                         'after the other on this computer\'s own screen')
    ap.add_argument('--with-windows', metavar='REGEX',
                    help='run the LiveCode Script tests whose "<suite>: <test>" matches a second time, by an engine '
                         'with windows on this computer\'s screen')
    ap.add_argument('--arch', default=host_arch(), metavar='ARCH',
                    help='processor architecture of the build, which picks its baseline '
                         '(default: this computer\'s, %(default)s)')
    args = ap.parse_args(argv)

    family = host_family()
    repo = os.path.abspath(args.repo)
    suites = args.suite or list(DEFAULT_SUITES)
    title = 'IDE tests' if suites == ['ide'] else 'Engine tests'
    log_path = os.path.abspath(args.log or os.path.join(repo, '_tests', 'engine-tests.log'))
    os.makedirs(os.path.dirname(log_path), exist_ok=True)
    symbol_dirs = [os.path.abspath(d) for d in args.symbols] or [os.path.abspath(args.bin_dir)]
    log_lines = []
    started = time.monotonic()
    shared_path = os.path.abspath(args.baseline)
    family_path = family_baseline(shared_path, family)
    arch_path = family_baseline(shared_path, '%s-%s' % (family, args.arch))
    shared = read_baseline(shared_path)
    arch_known = read_baseline(arch_path)
    known = dict(shared)
    known.update(read_baseline(family_path))
    known.update(arch_known)
    try:
        tools = tools_in(os.path.abspath(args.bin_dir), family)
        if args.xvfb and (family != 'linux' or shutil.which('Xvfb') is None):
            raise SuiteError('--xvfb is for Linux, with Xvfb installed')
        for option, given in (('--with-windows', args.with_windows), ('--on-screen', args.on_screen)):
            if given and family == 'linux':
                raise SuiteError('%s is not for Linux, which has --xvfb' % option)
        log('Engine   : %s' % tools['engine'])
        log('Checkout : %s' % repo)
        log('Platform : %s %s' % (family, args.arch))
        preset = os.environ.get(NO_INTERNET, '')
        online = decide_internet(os.environ)
        if preset:
            log('Internet : not tried, %s is %s: the tests that need it %s'
                % (NO_INTERNET, preset, 'run' if online else 'skip themselves'))
        else:
            log('Internet : %s' % ('%s:%d reached' % INTERNET_PROBE if online else
                                   'none (%s:%d not reached): the tests that need it skip themselves'
                                   % INTERNET_PROBE))
        if not online and os.environ.get('GITHUB_ACTIONS') == 'true':
            log('::warning::The engine tests that need the internet were skipped (%s is 1)' % NO_INTERNET)
        results = []
        # (tests/ide-support has a widget module of its own too)
        if 'lcs' in suites or 'lcb' in suites or 'ide' in suites:
            failed = compile_test_modules(tools, repo, log_lines)
            log('Compiled the test modules to %s%s' % (
                lc_path(os.path.join(repo, '_tests', '_build')),
                '' if not failed else '; %d did not compile: %s' % (len(failed), ', '.join(failed))))
        if 'ide' in suites:
            failed = package_test_extensions(tools, repo, log_lines)
            log('Packaged the test extensions to %s%s' % (
                lc_path(os.path.join(repo, '_tests', '_build', 'packaged_extensions')),
                '' if not failed else '; %d not packaged: %s' % (len(failed), ', '.join(failed))))
        if 'lcs' in suites:
            results += run_lcs(tools, repo, family, args, symbol_dirs, known)
        if 'ext' in suites:
            results += run_lcs(tools, repo, family, args, symbol_dirs, known, 'ext')
        if 'exec' in suites:
            results += run_lcs(tools, repo, family, args, symbol_dirs, known, 'exec')
        if 'lcb' in suites:
            results += run_lcb(tools, repo, family, args, symbol_dirs, known)
        for suite in ('compiler', 'parser', 'ide'):
            if suite in suites:
                results += run_runner_suite(suite, tools, repo, args)
    except SuiteError as e:
        log('error: %s' % e)
        append_summary('### %s\n\nThe suites could not be run: %s' % (title, e))
        return 2

    failing = [r for r in results if r.outcome == 'fail']
    flaky = [r for r in results if getattr(r, 'flaky', False)]
    passed = set(r.ident for r in results if r.outcome in ('pass', 'xpass', 'xfail'))
    new = [r for r in failing if r.ident not in known]
    fixed = sorted(k for k, sometimes in known.items() if k in passed and not sometimes)
    totals = dict((k, sum(1 for r in results if r.outcome == k)) for k in RESULT_ORDER)

    with open(log_path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('Engine: %s\nCheckout: %s\nBaselines: %s, %s, %s\n\n' % (tools['engine'], repo, shared_path,
                                                                         family_path, arch_path))
        for line in log_lines:
            f.write(line + '\n')
        for r in results:
            if r.outcome in ('fail', 'xpass') or getattr(r, 'flaky', False):
                f.write('\n### %s %s%s\n' % ('FLAKY' if getattr(r, 'flaky', False) else r.outcome.upper(),
                                              r.ident, '' if r.ident not in known else ' (in the baseline)'))
                for line in r.details:
                    f.write(line + '\n')
                if r.output:
                    f.write(r.output.rstrip() + '\n')
        f.write('\n%s\n' % ', '.join('%d %s' % (totals[k], k) for k in RESULT_ORDER))

    if args.output:
        write_output(os.path.abspath(args.output), tools['engine'], results)

    elapsed = time.monotonic() - started
    tally = '%d tests in %.0f s: %s' % (len(results), elapsed,
                                        ', '.join('%d %s' % (totals[k], k) for k in RESULT_ORDER))
    if args.xvfb or args.on_screen:
        tally += '; %d of them on a screen' % sum(1 for r in results if getattr(r, 'on_a_screen', False))
    log('')
    log(tally)
    log('Failures: %d in the baseline, %d new' % (len(failing) - len(new), len(new)))
    for r in new:
        log('  NEW   %s' % r.ident)
        failures = getattr(r, 'failures', [])
        for line in failures[:10] + r.details[:30]:
            log('        %s' % line)
        if os.environ.get('GITHUB_ACTIONS') == 'true' and not args.update_baseline:
            detail = (failures or r.details or [''])[0]
            message = ('%s: %s' % (r.ident, detail) if detail else r.ident)[:1000]
            message = message.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')
            log('::error title=Engine tests::%s' % message)
    # what a "? " entry failed with: without it a test that fails every time
    # behind its "sometimes" mark goes unnoticed, and so does how it failed
    sometimes = [r for r in failing if known.get(r.ident)]
    if sometimes:
        log('Failed, in the baseline as failing only sometimes:')
        for r in sometimes:
            log('  ?     %s' % r.ident)
            for line in getattr(r, 'failures', [])[:5]:
                log('        %s' % line)
    if flaky:
        log('Flaky (failed, then passed when run again; not counted as failures):')
        for r in flaky:
            log('  FLAKY %s' % r.ident)
            for line in r.failures[:5]:
                log('        %s' % line)
    if fixed:
        log('Baseline entries that passed (remove them from the baseline):')
        for ident in fixed:
            log('  FIXED %s' % ident)
    log('Log: %s' % log_path)

    if args.update_baseline:
        # The failures of one architecture stay in its own file.
        write_family_baseline(family_path, family, [r.ident for r in failing],
                              list(shared) + list(arch_known), baseline_entries(family_path))
        log('Wrote %s' % family_path)

    md = ['### %s (%s %s)' % (title, family, args.arch), '',
          tally + '.',
          '%d failure(s) in the baseline, **%d new**.' % (len(failing) - len(new), len(new))]
    if new:
        md += ['', 'New failures:', '', '```text']
        for r in new:
            md.append(r.ident)
            md += ['    ' + x for x in (getattr(r, 'failures', [])[:5] + r.details[:12])]
        md.append('```')
    if flaky:
        md += ['', 'Flaky (failed, then passed when run again):', '', '```text']
        for r in flaky:
            md.append(r.ident)
            md += ['    ' + x for x in r.failures[:5]]
        md.append('```')
    if fixed:
        md += ['', 'Baseline entries that passed (remove them from the baseline):', '', '```text'] + fixed + ['```']
    append_summary('\n'.join(md))
    return 1 if new and not args.update_baseline else 0


if __name__ == '__main__':
    sys.exit(main())
