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

"""tools/ci/run_engine_tests.py --xvfb: a test that skips itself because it
needs windows (TestSkipIfNot "ui") is run again by an engine with windows, on
a screen that starts for it and ends with it, and that is then its result.

  python3 -m unittest tools/ci/tests/test_xvfb_tests.py
"""

import contextlib
import io
import json
import os
import re
import stat
import sys
import tempfile
import unittest
from unittest import mock

import yaml

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import exec_tests  # noqa: E402
import run_engine_tests  # noqa: E402

# Stands in for the engine: "invoke" runs a handler of a test file, which
# here says by its name what happens to it. Every run is a line in the log.
ENGINE = '''#!%(python)s
import json, os, signal, sys, time
args = sys.argv[1:]
ui = args[0] != "-ui"
name = args[-1]
display = os.environ.get("DISPLAY")
log = os.path.join(os.path.dirname(os.path.abspath(sys.argv[0])), "runs")
with open(log, "a") as f:
    f.write(json.dumps(["run", name, ui, display]) + "\\n")
if "Slow" in name and (ui or "Launch" in name):
    time.sleep(0.2)
    with open(log, "a") as f:
        f.write(json.dumps(["ends", name, ui, display]) + "\\n")
if "Skips" in name:
    print("ok # SKIP test requires internet")
elif "Window" in name and not ui:
    print("ok - script compiles\\nok # SKIP test requires ui")
elif "Crashes" in name:
    os.kill(os.getpid(), signal.SIGSEGV)
elif "Fails" in name:
    print("not ok - on a screen")
else:
    print("ok - ran")
'''
# ... and for the X server: it takes a number that no other has
XVFB = '''#!%(python)s
import json, os, signal, sys, time
log = os.path.join(os.path.dirname(os.path.abspath(sys.argv[0])), "runs")
def say(what):
    with open(log, "a") as f:
        f.write(json.dumps([what, ":%%d" %% os.getpid()]) + "\\n")
def end(*args):
    say("screen ends")
    os._exit(0)
signal.signal(signal.SIGTERM, end)
say("screen")
os.write(int(sys.argv[sys.argv.index("-displayfd") + 1]), b"%%d\\n" %% os.getpid())
time.sleep(60)
'''
TESTS = '''script "Some"
on TestPlain
end TestPlain
on TestInAWindow
end TestInAWindow
on TestSkips
end TestSkips
on TestWindowFails
end TestWindowFails
on TestWindowCrashes
end TestWindowCrashes
'''


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8-sig') as f:
        return f.read()


def write_program(path, text):
    with open(path, 'w', encoding='utf-8') as f:
        f.write(text % {'python': sys.executable})
    os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)


@unittest.skipUnless(sys.platform.startswith('linux'), '--xvfb is for Linux')
class Runs(unittest.TestCase):
    """Runs a small checkout's tests with the programs above."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = folder.name
        self.programs = os.path.join(self.root, 'bin')
        os.mkdir(self.programs)
        write_program(os.path.join(self.programs, 'engine'), ENGINE)
        write_program(os.path.join(self.programs, 'Xvfb'), XVFB)
        self.write_tests('some', TESTS)
        environment = {'PATH': self.programs + os.pathsep + os.environ['PATH'], 'DISPLAY': ':the desktop',
                       'CI': '', run_engine_tests.NO_INTERNET: '1'}
        for patch in (mock.patch.dict(os.environ, environment),
                      mock.patch.object(run_engine_tests, 'tools_in',
                                        lambda *args: {'engine': os.path.join(self.programs, 'engine')}),
                      mock.patch.object(run_engine_tests, 'compile_test_modules', lambda *args: []),
                      mock.patch.object(run_engine_tests, 'host_family', lambda: 'linux')):
            patch.start()
            self.addCleanup(patch.stop)

    def write_tests(self, name, text):
        path = os.path.join(self.root, 'tests', 'lcs', name + '.livecodescript')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8') as f:
            f.write(text)

    def run_tests(self, *arguments):
        """(exit status, what it printed, what the engine and the screens
        logged)"""
        log = os.path.join(self.programs, 'runs')
        with contextlib.suppress(OSError):
            os.remove(log)
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed), \
                mock.patch.object(run_engine_tests, 'crash_trace',
                                  lambda cmd, cwd, env, *more: ['traced on %s' % env.get('DISPLAY')]):
            status = run_engine_tests.main(['--bin', self.programs, '--repo', self.root, '--suite', 'lcs',
                                            '--retries', '0', '--baseline', os.path.join(self.root, 'none.txt')]
                                           + list(arguments))
        runs = []
        with contextlib.suppress(OSError), open(log, encoding='utf-8') as f:
            runs = [json.loads(line) for line in f]
        return status, printed.getvalue(), runs

    def test_a_test_that_needs_windows_runs_again_on_a_screen(self):
        status, printed, runs = self.run_tests('--xvfb', '--filter', 'Plain|InAWindow|Skips')
        self.assertEqual(status, 0, printed)
        screen = runs[2][1]
        self.assertEqual(runs, [
            ['run', 'TestPlain', False, None],
            ['run', 'TestInAWindow', False, None],
            ['screen', screen],
            ['run', 'TestInAWindow', True, screen],
            ['screen ends', screen],
            # (one that lacks something else has had its say)
            ['run', 'TestSkips', False, None]])
        self.assertIn('PASS  some: TestPlain [1/1]\n', printed)
        self.assertIn('PASS  some: TestInAWindow [1/1] (on a screen)\n', printed)
        self.assertIn('SKIP  some: TestSkips [1/1]\n', printed)
        self.assertRegex(printed, r'\n3 tests in \d+ s: 0 fail, 0 xpass, 0 xfail, 2 pass, 1 skip; '
                                  r'1 of them on a screen\n')

    def test_what_it_does_there_is_the_result(self):
        status, printed, runs = self.run_tests('--xvfb', '--filter', 'WindowFails')
        self.assertEqual(status, 1)
        self.assertIn('FAIL  some: TestWindowFails [0/1] (on a screen)\n', printed)
        self.assertNotIn('SKIP  ', printed)
        self.assertEqual([x[0] for x in runs], ['run', 'screen', 'run', 'screen ends'])

    def test_a_crash_there_is_traced_there(self):
        status, printed, runs = self.run_tests('--xvfb', '--filter', 'WindowCrashes')
        self.assertEqual(status, 1)
        with open(os.path.join(self.root, '_tests', 'engine-tests.log'), encoding='utf-8') as f:
            self.assertIn('traced on %s\n' % runs[1][1], f.read())
        self.assertEqual(runs[-1], ['screen ends', runs[1][1]])

    def test_each_has_a_screen_of_its_own(self):
        for i in range(3):
            self.write_tests('more%d' % i, 'on TestWindow\nend TestWindow\non TestOtherWindow\nend TestOtherWindow\n')
        for jobs in ('1', '4'):
            status, printed, runs = self.run_tests('--xvfb', '--jobs', jobs, '--filter', 'more')
            self.assertEqual(status, 0, printed)
            shown = [x[3] for x in runs if x[0] == 'run' and x[2]]
            self.assertEqual(len(shown), 6)
            self.assertEqual(len(set(shown)), 6)
            self.assertEqual(sorted(x[1] for x in runs if x[0] == 'screen ends'), sorted(shown))

    def test_not_without_the_option(self):
        status, printed, runs = self.run_tests('--filter', 'Window')
        self.assertEqual(status, 0, printed)
        self.assertEqual([x[:3] for x in runs], [['run', 'TestInAWindow', False], ['run', 'TestWindowFails', False],
                                                 ['run', 'TestWindowCrashes', False]])
        self.assertEqual(printed.count('SKIP  '), 3)
        self.assertNotIn('on a screen', printed)

    def test_the_clipboard_of_a_screen_is_nobody_elses(self):
        """The tests of the clipboard run with --xvfb on a developer's
        computer too: they never see its own."""
        self.write_tests('core/engine/clipboard', 'on TestWindow\nend TestWindow\n')
        status, printed, runs = self.run_tests('--filter', 'clipboard')
        self.assertEqual((status, runs), (0, []))
        self.assertIn('acts on the desktop', printed)
        status, printed, runs = self.run_tests('--filter', 'clipboard', '--xvfb')
        self.assertEqual(status, 0, printed)
        self.assertEqual([x[0] for x in runs], ['run', 'screen', 'run', 'screen ends'])
        self.assertIn('PASS  core/engine/clipboard: TestWindow [1/1] (on a screen)\n', printed)

    def test_what_launches_programs_does_not_run_there_either(self):
        self.write_tests('core/files/files', 'on TestLaunch\nend TestLaunch\n')
        status, printed, runs = self.run_tests('--filter', 'TestLaunch', '--xvfb')
        self.assertEqual((status, runs), (0, []))
        self.assertIn('acts on the desktop', printed)

    def test_no_screen_is_an_error_and_not_a_skip(self):
        for server in ('import sys; sys.exit(3)', 'import os; os.closerange(3, 256); import time; time.sleep(60)'):
            write_program(os.path.join(self.programs, 'Xvfb'), '#!%(python)s\n' + server + '\n')
            status, printed, runs = self.run_tests('--xvfb', '--filter', 'InAWindow')
            self.assertEqual(status, 2)
            self.assertIn('error: Xvfb did not start', printed)

    def test_it_says_what_it_needs(self):
        with mock.patch.object(run_engine_tests.shutil, 'which', lambda name: None):
            status, printed, runs = self.run_tests('--xvfb')
        self.assertEqual((status, runs), (2, []))
        self.assertIn('error: --xvfb is for Linux, with Xvfb installed', printed)
        for family in ('mac', 'windows'):
            with mock.patch.object(run_engine_tests, 'host_family', lambda: family):
                status, printed, runs = self.run_tests('--xvfb')
            self.assertEqual((status, runs), (2, []))


    def test_a_second_run_with_windows(self):
        """--with-windows, for what works in another way in such an engine:
        a result of its own."""
        with mock.patch.object(run_engine_tests, 'host_family', lambda: 'windows'):
            status, printed, runs = self.run_tests('--with-windows', '^lcs: some: Test(Plain|WindowFails)$')
            self.assertEqual(status, 1, printed)
            self.assertEqual([x[1:3] for x in runs], [
                ['TestPlain', False], ['TestPlain', True], ['TestInAWindow', False], ['TestSkips', False],
                ['TestWindowFails', False], ['TestWindowFails', True], ['TestWindowCrashes', False]])
            for line in ('PASS  some: TestPlain [1/1]\n', 'PASS  some: TestPlain (with windows) [1/1]\n',
                         'SKIP  some: TestWindowFails [2/2]\n', 'FAIL  some: TestWindowFails (with windows) [0/1]\n',
                         'Failures: 0 in the baseline, 1 new\n  NEW   lcs: some: TestWindowFails (with windows)\n'):
                self.assertIn(line, printed)
            self.assertRegex(printed, r'\n7 tests in \d+ s: 1 fail, 0 xpass, 0 xfail, 2 pass, 4 skip\n')

            with open(os.path.join(self.root, 'none-windows.txt'), 'w', encoding='utf-8') as f:
                f.write('lcs: some: TestWindowFails (with windows)\n')
            status, printed, runs = self.run_tests('--with-windows', 'WindowFails', '--jobs', '2')
            self.assertEqual(status, 0, printed)
            self.assertIn('Failures: 1 in the baseline, 0 new\n', printed)
        status, printed, runs = self.run_tests('--with-windows', 'Plain')
        self.assertEqual((status, runs), (2, []))
        self.assertIn('error: --with-windows is not for Linux', printed)

    def test_on_this_computers_own_screen(self):
        """--on-screen, for the systems that have no Xvfb."""
        for family in ('windows', 'mac'):
            with mock.patch.object(run_engine_tests, 'host_family', lambda: family):
                status, printed, runs = self.run_tests('--on-screen', '--filter', 'Plain|InAWindow|WindowFails|Skips',
                                                       '--with-windows', 'Plain|InAWindow')
            self.assertEqual(status, 1, printed)
            self.assertEqual([x[1:3] for x in runs], [
                ['TestPlain', False], ['TestPlain', True],
                # (that was with windows already)
                ['TestInAWindow', False], ['TestInAWindow', True],
                ['TestSkips', False], ['TestWindowFails', False], ['TestWindowFails', True]])
            for line in ('PASS  some: TestPlain [1/1]\n', 'PASS  some: TestPlain (with windows) [1/1]\n',
                         'PASS  some: TestInAWindow [1/1] (on a screen)\n', 'SKIP  some: TestSkips [1/1]\n',
                         'FAIL  some: TestWindowFails [0/1] (on a screen)\n', '; 2 of them on a screen\n',
                         'Failures: 0 in the baseline, 1 new\n  NEW   lcs: some: TestWindowFails\n'):
                self.assertIn(line, printed)
            self.assertNotIn('SKIP  some: TestInAWindow', printed)
        status, printed, runs = self.run_tests('--on-screen')
        self.assertEqual((status, runs), (2, []))
        self.assertIn('error: --on-screen is not for Linux', printed)

    def test_the_mouse_begins_in_the_middle_of_this_computers_screen(self):
        """A test leaves it where it needed it, which can be on a button of the next one."""
        def move():
            with open(os.path.join(self.programs, 'runs'), 'a', encoding='utf-8') as f:
                f.write(json.dumps(['the mouse moves']) + '\n')

        with mock.patch.object(run_engine_tests, 'host_family', lambda: 'mac'), \
                mock.patch.object(run_engine_tests, 'mouse_to_the_middle', move):
            for with_windows, plain in ((('--with-windows', 'Plain'), [['the mouse moves'], ['TestPlain', True]]),
                                        ((), [])):
                status, printed, runs = self.run_tests('--on-screen', '--filter', 'Plain|InAWindow', *with_windows)
                self.assertEqual(status, 0, printed)
                self.assertEqual([x[1:3] or x for x in runs], [
                    ['TestPlain', False], *plain,
                    ['TestInAWindow', False], ['the mouse moves'], ['TestInAWindow', True]])
            # (the tests of --with-windows alone have their windows beside each other)
            status, printed, runs = self.run_tests('--filter', 'Plain', '--with-windows', 'Plain')
            self.assertEqual([x[1:3] or x for x in runs], [['TestPlain', False], ['TestPlain', True]])

    def test_how_the_mouse_is_moved(self):
        """(The systems' own functions, which are not here.)"""
        with mock.patch.object(run_engine_tests.sys, 'platform', 'win32'), \
                mock.patch.object(run_engine_tests.ctypes, 'windll', create=True) as windll:
            windll.user32.GetSystemMetrics.side_effect = lambda which: (1024, 768)[which]
            run_engine_tests.mouse_to_the_middle()
        windll.user32.SetCursorPos.assert_called_once_with(512, 384)
        with mock.patch.object(run_engine_tests.sys, 'platform', 'darwin'), \
                mock.patch.object(run_engine_tests.ctypes, 'CDLL') as library:
            graphics = library.return_value
            graphics.CGDisplayPixelsWide.return_value, graphics.CGDisplayPixelsHigh.return_value = 1920, 1080
            run_engine_tests.mouse_to_the_middle()
        (where,), _ = graphics.CGWarpMouseCursorPosition.call_args
        self.assertEqual((where.x, where.y), (960, 540))
        with mock.patch.object(run_engine_tests.ctypes, 'CDLL', side_effect=AssertionError):
            run_engine_tests.mouse_to_the_middle()

    def test_one_at_a_time_has_this_computers_screen(self):
        """Nothing else has the mouse or the clipboard then, or opens a program in front."""
        for i in range(3):
            self.write_tests('more%d' % i, 'on TestSlowWindow%d\nend TestSlowWindow%d\n' % (i, i))
        self.write_tests('core/files/files', 'on TestLaunch\nend TestLaunch\n')
        self.write_tests('core/engine/clipboard', 'on TestSlowLaunchNothing\nend TestSlowLaunchNothing\n')
        with mock.patch.object(run_engine_tests, 'host_family', lambda: 'windows'):
            status, printed, runs = self.run_tests('--on-screen', '--jobs', '4', '--desktop-tests',
                                                   '--filter', 'more|TestLaunch|clipboard')
        self.assertEqual(status, 0, printed)
        on_screen = [x for x in runs if x[2] or 'Launch' in x[1]]
        slow = [x for x in on_screen if x[1] != 'TestLaunch']
        self.assertEqual(len(slow), 8)
        for begins, ends in zip(slow[::2], slow[1::2]):
            self.assertEqual((begins[0], ends[0], begins[1]), ('run', 'ends', ends[1]), runs)
        # (and not in the middle of one of them)
        self.assertEqual(on_screen.index(['run', 'TestLaunch', False, None]) % 2, 0, runs)


class Words(unittest.TestCase):
    """What the runner looks for is what the tests say."""

    def test_the_test_library_says_it_so(self):
        library = read('tests', '_testlib.livecodescript')
        self.assertIn('throw "SKIP test requires" && pRequirement', library)
        # (tests/_testrunner.livecodescript makes a line of it)
        self.assertTrue(run_engine_tests.NEEDS_WINDOWS.search('ok - a\nok # SKIP test requires ui\n'))
        self.assertTrue(run_engine_tests.NEEDS_WINDOWS.search('ok - TestX # SKIP test requires ui'))
        for other in ('ok # SKIP test requires uint', 'ok # SKIP test requires internet',
                      '# SKIP test requires ui', 'not ok - a # SKIP test requires ui'):
            self.assertFalse(run_engine_tests.NEEDS_WINDOWS.search(other), other)

    def test_no_test_skips_itself_for_want_of_windows_in_other_words(self):
        """One that does is never run on a screen."""
        own = re.compile(r'(?im)^(?!\s*--).*(?:'
                         r'\bTestSkip\b.*\b(?:display|screen|x server|no windows?|command line)\b|'
                         r'\bthe environment (?:contains|ends with|is) "command line" then\s+'
                         r'(?:TestSkip\b|exit\b|return(?! "-ui")\b)).*$')
        self.assertTrue(own.search('   TestSkip "the mouse", "there is no display"'))
        self.assertTrue(own.search('if the environment ends with "command line" then\n      exit TestX'))
        found = []
        for folder in ('tests/lcs', 'extensions'):
            for path, folders, files in os.walk(os.path.join(REPO, *folder.split('/'))):
                for name in files:
                    if name.endswith('.livecodescript') and 'test' in os.path.relpath(path, REPO):
                        found += ['%s: %s' % (name, m.group(0).strip()) for m in own.finditer(read(path, name))]
        self.assertEqual(found, [])


class LegacyTests(unittest.TestCase):
    """The tests of engine/exec-tests that skip themselves for the runner."""

    def test_each_block_that_needs_windows_says_so(self):
        for names, line in ((exec_tests.NEEDS_WINDOWS, '   TestSkipIfNot "ui"\n'),
                            (exec_tests.NEEDS_CLIPBOARD,
                             '   if the platform is "Linux" then TestSkipIfNot "ui"\n')):
            for name in names:
                path, block = name.split(' ')
                module, test = path.split('/')
                script = exec_tests.convert(read('engine', 'exec-tests', module, test + '.test'), module, test)
                handler = script[script.index('\non TestBlock%s\n' % block):script.index('\nend TestBlock%s\n' % block)]
                self.assertIn(line, handler, name)
                # (before anything else that it does)
                self.assertLess(handler.index(line), handler.index('set the defaultStack'), name)

    def test_none_of_them_is_known_to_fail(self):
        for family in ('', '-linux'):
            known = run_engine_tests.read_baseline(os.path.join(CI, 'exec-tests-baseline%s.txt' % family))
            for name in exec_tests.NEEDS_WINDOWS + exec_tests.NEEDS_CLIPBOARD:
                self.assertNotIn('exec: %s: TestBlock%s' % tuple(name.split(' ')), known)


class Workflows(unittest.TestCase):
    """Every run of these tests on Linux's processors has the screens."""

    def test_the_linux_builds_run_them(self):
        for workflow, runs in (('build-linux.yml', 3), ('linux-gtk3.yml', 2)):
            job = yaml.safe_load(read('.github', 'workflows', workflow))['jobs']['build']
            steps = [x for x in job['steps'] if 'run_engine_tests.py' in x.get('run', '')
                     and '--suite ide' not in x['run']]
            self.assertEqual(len(steps), runs, workflow)
            for step in steps:
                self.assertIn(' --xvfb ', step['run'], (workflow, step['name']))
            self.assertIn('xvfb', job['env']['BUILD_PKGS'].split(), workflow)

    def test_the_windows_builds_run_those_of_sockets_stacks_and_fonts_with_windows_too(self):
        for job in ('build', 'build-x86'):
            steps = yaml.safe_load(read('.github', 'workflows', 'build-windows.yml'))['jobs'][job]['steps']
            step, = [x for x in steps if x.get('name') == 'Engine tests']
            pattern = re.search(r" --with-windows '([^']+)' ", step['run']).group(1)
            tests = [x[2] for x in run_engine_tests.lcs_tests(os.path.join(REPO, 'tests', 'lcs'), pattern)]
            for name in ('network/socket: TestTheOtherEndsCloseAtOnce', 'network/datagram: ', 'network/websocket: ',
                         'network/socket-timeout: ', 'interface/stack-windows: TestBlendLevelLeavesTheWindowWhereItIs',
                         'interface/font-names: TestAFontWithANameInAnotherAlphabet',
                         'engine/other-languages: TestJScript'):
                self.assertTrue(any(x.startswith('core/' + name) for x in tests), (job, name))

    def test_the_windows_and_mac_builds_run_them_on_their_own_screen(self):
        found = 0
        for workflow in ('build-windows.yml', 'build-macos.yml'):
            for name, job in yaml.safe_load(read('.github', 'workflows', workflow))['jobs'].items():
                for step in job.get('steps', []):
                    if step.get('name') == 'Engine tests':
                        found += 1
                        self.assertIn(' --on-screen ', step['run'], (workflow, name))
        self.assertEqual(found, 3)


if __name__ == '__main__':
    unittest.main()
