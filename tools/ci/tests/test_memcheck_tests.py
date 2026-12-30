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

"""tools/ci/memcheck_tests.py: memcheck's reports, when a test failed, and
which engines run. The log below is the shape of memcheck's on
0.2.7-rc.6.9's engine for TestDeleteGroupOfTarget (shortened): an invalid
read and write of a control freed under its message, and a mismatched
delete, of which the engine had some then.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import unittest

import yaml

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import memcheck_tests  # noqa: E402

LOG = '''==2744== Mismatched free() / delete / delete []
==2744==    at 0x484A164: operator delete(void*) (in vgpreload_memcheck-amd64-linux.so)
==2744==    by 0x4942D8: ??? (in Standalone)
==2744==  Address 0x5a0 is 0 bytes inside a block of size 16 alloc'd
==2744==    at 0x4846828: operator new[](unsigned long) (in vgpreload_memcheck-amd64-linux.so)
==2744== 
==2744== Invalid read of size 8
==2744==    at 0x4FC267: ??? (in Standalone)
==2744==    by 0x4FC976: ??? (in Standalone)
==2744==  Address 0x79d50e8 is 200 bytes inside a block of size 376 free'd
==2744==    at 0x484A164: operator delete(void*) (in vgpreload_memcheck-amd64-linux.so)
==2744==  Block was alloc'd at
==2744==    at 0x48479E8: operator new(unsigned long, std::nothrow_t const&) (in vgpreload_memcheck-amd64-linux.so)
==2744== 
==2744== Invalid write of size 8
==2744==    at 0x4FC280: ??? (in Standalone)
==2744==  Address 0x79d50e8 is 200 bytes inside a block of size 376 free'd
==2744== 
==2744== Invalid read of size 1
==2744==    at 0x4FC2C8: ??? (in Standalone)
==2744== 
'''


class Reports(unittest.TestCase):
    def test_each_report_is_found(self):
        reports = memcheck_tests.memcheck_reports(LOG)
        self.assertEqual([r[0] for r in reports], [
            'Mismatched free() / delete / delete []',
            'Invalid read of size 8',
            'Invalid write of size 8',
            'Invalid read of size 1'])

    def test_a_report_keeps_its_lines(self):
        reports = memcheck_tests.memcheck_reports(LOG)
        read = reports[1][1].split('\n')
        self.assertEqual(read[0], 'Invalid read of size 8')
        self.assertIn('   at 0x4FC267: ??? (in Standalone)', read)
        self.assertIn(" Address 0x79d50e8 is 200 bytes inside a block of size 376 free'd", read)
        self.assertIn(' Block was alloc\'d at', read)
        self.assertNotIn('Invalid write of size 8', read)

    def test_a_value_that_was_never_set(self):
        # (the shape of memcheck's on 0.2.9's engine for a "repeat" with a
        # count that is no number)
        log = ('==9== Conditional jump or move depends on uninitialised value(s)\n'
               '==9==    at 0x78D9F1: ??? (in Standalone)\n'
               '==9==  Uninitialised value was created by a stack allocation\n'
               '==9==    at 0x78D8E0: ??? (in Standalone)\n==9== \n'
               '==9== Use of uninitialised value of size 8\n==9==    at 0x2: g\n==9== \n')
        reports = memcheck_tests.memcheck_reports(log)
        self.assertEqual([r[0] for r in reports], [
            'Conditional jump or move depends on uninitialised value(s)',
            'Use of uninitialised value of size 8'])
        self.assertIn(' Uninitialised value was created by a stack allocation', reports[0][1])

    def test_the_number_of_a_signal_on_an_arm_processor(self):
        # (what the server engine's own function for signals gave, for an alarm
        # that came while a request was read)
        report = ('==9== Conditional jump or move depends on uninitialised value(s)\n'
                  '==9==    at 0x44F510: ??? (in /tmp/kit/server/oxt-beyond-server)\n'
                  '==9==    by 0x580C3D4F: ??? (in /usr/libexec/valgrind/memcheck-arm64-linux)\n%s==9== \n')
        read = '==9== Invalid read of size 4\n==9==    at 0x2: g\n==9== \n'
        self.assertEqual([r[0] for r in memcheck_tests.memcheck_reports(report % '' + read + report % '')],
                         ['Invalid read of size 4'])
        # (--track-origins=yes)
        self.assertEqual(memcheck_tests.memcheck_reports(
            report % '==9==  Uninitialised value was created by a stack allocation\n==9==    at 0x44F100: f\n'), [])
        # Anything else in it is reported, and so is this on another processor
        # and in a function that is called from the engine
        for other in (report % '==9==    by 0x44F511: ??? (in /tmp/kit/server/oxt-beyond-server)\n',
                      (report % '').replace('arm64', 'amd64'),
                      (report % '').replace('==9==    by', '==9==    by 0x44F500: main (main.c:1)\n==9==    by'),
                      (report % '').replace('Conditional jump or move depends on uninitialised value(s)',
                                            'Invalid read of size 4')):
            self.assertEqual(len(memcheck_tests.memcheck_reports(other)), 1, other)

    def test_what_it_says_between_them(self):
        log = ('==9== Thread 7 Compiler:\n==9== Invalid write of size 4\n==9==    at 0x1: f\n==9== \n'
               '==9== \n==9== More than 100 errors detected.  Subsequent errors\n'
               '==9== will still be recorded, but in less detail than before.\n'
               '==9== Thread 1:\n==9== Invalid read of size 4\n==9==    at 0x2: g\n==9== \n')
        self.assertEqual(memcheck_tests.memcheck_reports(log), [
            ('Invalid write of size 4', 'Invalid write of size 4\n   at 0x1: f'),
            ('Invalid read of size 4', 'Invalid read of size 4\n   at 0x2: g')])

    def test_a_clean_log(self):
        self.assertEqual(memcheck_tests.memcheck_reports(''), [])
        self.assertEqual(memcheck_tests.memcheck_reports('==1== \n'), [])


class TestFailed(unittest.TestCase):
    def test_passed(self):
        self.assertFalse(memcheck_tests.test_failed(0, 'ok - script compiles\nok - the group is gone\n'))

    def test_a_not_ok(self):
        self.assertTrue(memcheck_tests.test_failed(0, 'ok - script compiles\nnot ok - the group is gone\n'))

    def test_an_expected_failure(self):
        self.assertFalse(memcheck_tests.test_failed(0, 'ok - a\nnot ok - b # TODO later\n'))

    def test_exit_status_and_timeout(self):
        self.assertTrue(memcheck_tests.test_failed(1, 'ok - a\n'))
        self.assertTrue(memcheck_tests.test_failed(None, 'ok - a\n'))

    def test_no_output(self):
        self.assertTrue(memcheck_tests.test_failed(0, ''))


class WithoutValgrind(unittest.TestCase):
    """main() with neither valgrind nor an engine: self.calls has what it
    would have run, and self.status, self.out, self.err and self.vg_log are
    what that gave, or self.engine(names, display) tells it."""

    engine = None

    def setUp(self):
        import shutil
        import tempfile
        self.top = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.top)
        bin_dir = os.path.join(self.top, 'linux-x86_64-bin')
        os.makedirs(os.path.join(bin_dir, 'modules', 'lci'))
        for name in ('standalone-community', 'lc-compile', 'lc-run'):
            open(os.path.join(bin_dir, name), 'w').close()
        self.bin_dir = bin_dir
        self.calls = []
        saved = (memcheck_tests.shutil.which, memcheck_tests.run_engine_tests.run_process, os.getcwd(),
                 memcheck_tests.prepare, memcheck_tests.run_engine_tests.decide_internet)

        def restore():
            memcheck_tests.shutil.which = saved[0]
            memcheck_tests.run_engine_tests.run_process = saved[1]
            os.chdir(saved[2])
            memcheck_tests.prepare = saved[3]
            memcheck_tests.run_engine_tests.decide_internet = saved[4]
        self.addCleanup(restore)
        memcheck_tests.shutil.which = lambda name: '/usr/bin/valgrind'
        memcheck_tests.prepare = lambda tools, repo: None
        memcheck_tests.run_engine_tests.decide_internet = lambda environ: True

        def run_process(cmd, cwd, env, timeout):
            self.calls.append((cmd, cwd))
            log = [a for a in cmd if a.startswith('--log-file=')][0][len('--log-file='):]
            status, out, vg_log = self.status, self.out, self.vg_log
            if self.engine:
                verb = 'invoke' if 'invoke' in cmd else 'run'
                status, out, vg_log = self.engine(cmd[cmd.index(verb) + 2:], '-ui' not in cmd and env['DISPLAY'])
            with open(log, 'w') as f:
                f.write(vg_log)
            return status, out, self.err
        memcheck_tests.run_engine_tests.run_process = run_process
        self.vg_log, self.status, self.out, self.err = '', 0, 'ok - script compiles\n', ''

    def run_main(self, *extra, tests=('core/interface/delete.livecodescript:TestDeleteGroupOfTarget',)):
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = memcheck_tests.main(['--bin', 'linux-x86_64-bin'] + list(extra) + list(tests))
        return code, printed.getvalue()


class Running(WithoutValgrind):
    """How main() starts valgrind: a relative --bin, as build-linux.yml
    passes (linux-x86_64-bin), names the engine by its absolute path, since
    the tests run in tests/. On the first CI run valgrind was given
    linux-x86_64-bin/standalone-community from tests/ and stopped at once."""

    def test_a_relative_bin_names_the_engine_absolutely(self):
        os.chdir(self.top)
        code, printed = self.run_main()
        self.assertEqual(code, 0, printed)
        cmd, cwd = self.calls[0]
        engine = cmd[cmd.index('-ui') - 1]
        self.assertTrue(os.path.isabs(engine), engine)
        self.assertEqual(os.path.realpath(engine),
                         os.path.realpath(os.path.join(self.bin_dir, 'standalone-community')))
        self.assertTrue(os.path.isabs(cmd[cmd.index('-ui') + 1]))

    def test_a_test_that_never_ran_says_why(self):
        os.chdir(self.top)
        self.status, self.out = 1, ''
        self.vg_log = 'valgrind: linux-x86_64-bin/standalone-community: No such file or directory\n'
        self.err = 'something on stderr\n'
        code, printed = self.run_main()
        self.assertEqual(code, 1)
        self.assertIn('no test output; exit status 1', printed)
        self.assertIn('No such file or directory', printed)
        self.assertIn('something on stderr', printed)

    def test_any_report_fails_its_test(self):
        os.chdir(self.top)
        for first in ('Invalid read of size 8', 'Invalid free() / delete / delete[] / realloc()',
                      'Conditional jump or move depends on uninitialised value(s)',
                      'Syscall param write(buf) points to uninitialised byte(s)',
                      'Mismatched free() / delete / delete []',
                      'Source and destination overlap in memcpy(0x1, 0x2, 3)'):
            self.vg_log = '==9== %s\n==9==    at 0x1: f\n==9== \n' % first
            code, printed = self.run_main()
            self.assertEqual(code, 1, first)
            self.assertIn('FAIL  core/interface/delete.livecodescript:TestDeleteGroupOfTarget  '
                          '(test passed; 1 report(s) by memcheck)\n      %s\n         at 0x1: f\n' % first, printed)

    def test_why_not_run_leaves_out_reports(self):
        self.assertEqual(memcheck_tests.why_not_run(LOG, ''), [])

    def test_several_files_at_a_time(self):
        """Each test runs once, those of a file one after the other, and the
        lines come in the order of the command line."""
        import threading
        import time
        os.chdir(self.top)
        lock, now, most, clashes = threading.Lock(), [], [0], []
        inner = memcheck_tests.run_engine_tests.run_process

        def run_process(cmd, cwd, env, timeout):
            path = cmd[-2]
            with lock:
                clashes.extend(p for p in now if p == path)
                now.append(path)
                most[0] = max(most[0], len(now))
            time.sleep(0.05)
            with lock:
                now.remove(path)
            return inner(cmd, cwd, env, timeout)
        memcheck_tests.run_engine_tests.run_process = run_process
        tests = ('core/interface/delete.livecodescript:TestDeleteGroupOfTarget',
                 'core/interface/delete.livecodescript:TestDeleteStackOfTarget',
                 'core/execution/handler-frames.livecodescript:TestBigFrame')
        code, printed = self.run_main('--jobs', '3', tests=tests)
        self.assertEqual(code, 0, printed)
        self.assertEqual((most[0], clashes), (2, []))
        self.assertEqual(re.findall(r'^PASS  (\S+)', printed, re.M), list(tests))
        self.assertIn('3 test(s) under memcheck, 0 with a failure', printed)

        self.vg_log = LOG
        code, printed = self.run_main('--jobs', '3', tests=tests)
        self.assertEqual(code, 1)
        self.assertIn('3 test(s) under memcheck, 3 with a failure', printed)

    def test_a_test_that_there_is_not(self):
        os.chdir(self.top)
        for wrong in ('core/interface/none.livecodescript', 'core/interface/none.livecodescript:TestX',
                      'core/interface/delete.livecodescript:', 'TestDeleteGroupOfTarget', ':TestX',
                      'core/none/', 'core/interface', '/'):
            code, printed = self.run_main(tests=(wrong,))
            self.assertEqual((code, self.calls), (2, []), wrong)
            self.assertTrue(printed.startswith('memcheck: '), printed)

    def test_the_serial_files_run_beside_no_other_of_them(self):
        import threading
        import time
        os.chdir(self.top)
        lock, now, clashes, beside = threading.Lock(), [], [], []
        inner = memcheck_tests.run_engine_tests.run_process

        def run_process(cmd, cwd, env, timeout):
            path = cmd[-2]
            serial = 'core/execution/deletion-in-' in path
            with lock:
                if serial:
                    clashes.extend(p for p in now if 'core/execution/deletion-in-' in p)
                beside.append(len(now))
                now.append(path)
            time.sleep(0.05)
            with lock:
                now.remove(path)
            return inner(cmd, cwd, env, timeout)
        memcheck_tests.run_engine_tests.run_process = run_process
        tests = ('core/execution/deletion-in-messages.livecodescript:TestCutTheSelection',
                 'core/interface/delete.livecodescript:TestDeleteGroupOfTarget',
                 'core/execution/deletion-in-functions.livecodescript:TestSeveral')
        code, printed = self.run_main('--jobs', '3', tests=tests)
        self.assertEqual((code, clashes, max(beside)), (0, [], 1), printed)
        self.assertEqual(re.findall(r'^PASS  (\S+)', printed, re.M), list(tests))

    def test_a_test_that_skips_itself_says_so(self):
        os.chdir(self.top)
        self.out = 'ok - script compiles\nok - TestX # SKIP test requires ui\n'
        code, printed = self.run_main()
        self.assertEqual(code, 0)
        self.assertIn('SKIP  core/interface/delete.livecodescript:TestDeleteGroupOfTarget  (test requires ui)', printed)
        self.assertIn('1 test(s) under memcheck, 0 with a failure, 1 skipped', printed)
        self.vg_log = LOG
        code, printed = self.run_main()
        self.assertEqual(code, 1)
        self.assertIn('FAIL  core/interface/delete.livecodescript:TestDeleteGroupOfTarget', printed)


class Together(WithoutValgrind):
    """--together: the tests of a file in one engine, and --xvfb: those that
    need windows, in an engine with windows. (What an engine prints that runs
    several is in tests/lcs/testrunner/several.livecodescript.)"""

    TESTS = ('core/interface/delete.livecodescript:TestA', 'core/interface/delete.livecodescript:TestB',
             'core/interface/delete.livecodescript:TestC')

    def setUp(self):
        super().setUp()
        os.chdir(self.top)
        # What each test prints, and the reports it has alone
        self.says = {}
        self.has = {}
        # The number of tests in one engine from which on there is a report,
        # and the test in which an engine with others ends
        self.crowd = 99
        self.last = None
        # Whether an engine runs out of time with more than one
        self.slow = False
        screen = memcheck_tests.run_engine_tests.Screen
        self.addCleanup(setattr, memcheck_tests.run_engine_tests, 'Screen', screen)
        self.screens = 0
        test = self

        class Screen:
            def __enter__(self):
                test.screens += 1
                return ':%d' % test.screens

            def __exit__(self, *exception):
                pass
        memcheck_tests.run_engine_tests.Screen = Screen

    def engine(self, names, display):
        def said(name):
            says = self.says.get(name, 'ok - it works\n')
            if says == 'windows':
                says = 'ok - it works\n' if display else 'ok - x # SKIP test requires ui\n'
            return 'ok - script compiles\n' + says
        log = ''.join(self.has.get(name, '') for name in names)
        if len(names) == 1:
            return 0, said(names[0]), log
        if len(names) >= self.crowd:
            log += LOG
        out = ''
        for name in names:
            out += '\n### %s\n' % name
            if name == self.last:
                return 1, out, log
            if self.slow:
                return None, out, log
            out += said(name)
        return 0, out + '\n###\n', log

    def ran(self):
        """The tests of each engine that ran, and whether it had windows"""
        return [(' '.join(name[4:] for name in cmd[cmd.index('invoke') + 2:]), '-ui' not in cmd)
                for cmd, cwd in self.calls]

    def test_the_tests_of_a_file_in_one_engine(self):
        other = 'core/execution/handler-frames.livecodescript:TestD'
        code, printed = self.run_main('--together', '25', tests=self.TESTS + (other,))
        self.assertEqual(code, 0, printed)
        self.assertEqual(sorted(self.ran()), [('A B C', False), ('D', False)])
        self.assertEqual(re.findall(r'^PASS  (\S+)', printed, re.M),
                         list(self.TESTS) + [other])
        self.assertIn('4 test(s) under memcheck, 0 with a failure', printed)

    def test_at_most_so_many(self):
        code, printed = self.run_main('--together', '2', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (0, [('A B', False), ('C', False)]), printed)

    def test_as_before_each_has_its_own(self):
        code, printed = self.run_main(tests=self.TESTS)
        self.assertEqual((code, self.ran()), (0, [('A', False), ('B', False), ('C', False)]), printed)

    def test_one_that_fails_among_others_is_run_alone(self):
        self.says['TestB'] = 'not ok - it works\n'
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (1, [('A B C', False), ('B', False)]), printed)
        self.assertRegex(printed, r'(?m)^PASS  \S+:TestA .*\nFAIL  \S+:TestB .*test failed.*\n +not ok - it works\n'
                                  r'PASS  \S+:TestC')

    def test_a_report_is_put_to_its_test(self):
        self.has['TestC'] = LOG
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (1, [('A B C', False), ('A', False), ('B', False), ('C', False)]), printed)
        self.assertRegex(printed, r'(?m)^PASS  \S+:TestA .*\nPASS  \S+:TestB .*\nFAIL  \S+:TestC .*4 report\(s\)')
        self.assertIn('3 test(s) under memcheck, 1 with a failure', printed)
        # (where a value that was never set comes from is asked only there)
        self.assertEqual(['--track-origins=yes' in cmd for cmd, cwd in self.calls], [False, True, True, True])

    def test_a_report_that_none_of_them_has_alone(self):
        self.crowd = 3
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, len(self.calls)), (1, 4), printed)
        self.assertEqual(len(re.findall(r'^PASS  ', printed, re.M)), 3)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:TestA TestB TestC \(only together\)  .*4 report\(s\)')
        self.assertIn('3 test(s) under memcheck, 1 with a failure', printed)

    def test_an_engine_that_ends_before_its_time(self):
        self.last = 'TestB'
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (1, [('A B C', False), ('A', False), ('B', False), ('C', False)]), printed)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:TestA TestB TestC \(only together\)  \(test failed')

    def test_an_engine_that_the_x_library_ends(self):
        """It runs again, but not for ever, and not when there is a report"""
        words = '[xcb] Unknown sequence number while processing queue\n[xcb] Aborting, sorry about that.\n'
        engine = self.engine

        def ended(times, log=''):
            def an_engine(names, display):
                self.err = words if len(self.calls) <= times else ''
                return (-6, '\n### TestA\n', log) if self.err else engine(names, display)
            self.calls.clear()
            self.engine = an_engine
            return self.run_main('--together', '25', tests=self.TESTS)
        code, printed = ended(2)
        self.assertEqual((code, self.ran()), (0, [('A B C', False)] * 3), printed)
        self.assertIn('3 test(s) under memcheck, 0 with a failure', printed)
        most = memcheck_tests.run_engine_tests.MOST_RUNS_FOR_THE_X_LIBRARY
        code, printed = ended(most)
        self.assertEqual((code, self.ran()[:most + 1]), (1, [('A B C', False)] * most + [('A', False)]), printed)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:TestA TestB TestC \(only together\)  \(test failed')
        code, printed = ended(1, LOG)
        self.assertEqual((code, self.ran()[:2]), (1, [('A B C', False), ('A', False)]), printed)

    def test_one_that_is_left_out(self):
        code, printed = self.run_main('--together', '25', '--without', self.TESTS[1], '--without', self.TESTS[2],
                                      tests=self.TESTS)
        self.assertEqual((code, self.ran()), (0, [('A', False)]), printed)
        self.assertIn('1 test(s) under memcheck, 0 with a failure', printed)
        code, printed = self.run_main('--without', self.TESTS[0], tests=self.TESTS[:1])
        self.assertEqual((code, printed), (2, 'memcheck: no tests are left\n'))

    def test_one_that_does_not_run_under_memcheck(self):
        self.addCleanup(setattr, memcheck_tests, 'NOT_UNDER_MEMCHECK', memcheck_tests.NOT_UNDER_MEMCHECK)
        memcheck_tests.NOT_UNDER_MEMCHECK = {self.TESTS[1]: 'for a reason'}
        self.says['TestB'] = 'not ok - under memcheck\n'
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (0, [('A C', False)]), printed)
        self.assertRegex(printed, r'(?m)^SKIP  \S+:TestB  \(not under memcheck: for a reason\)$')
        self.assertIn('3 test(s) under memcheck, 0 with a failure, 1 skipped', printed)
        # and alone it starts no engine
        self.calls.clear()
        self.assertEqual((self.run_main(tests=self.TESTS[1:2])[0], self.calls), (0, []))

    def test_one_that_is_bound_to_time(self):
        self.addCleanup(setattr, memcheck_tests, 'BY_TIME', memcheck_tests.BY_TIME)
        memcheck_tests.BY_TIME = {self.TESTS[1]}
        self.says['TestB'] = 'not ok - in time\n'
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (0, [('A B C', False), ('B', False)]), printed)
        self.assertRegex(printed, r'(?m)^SLOW  \S+:TestB .*test failed.*\n +not ok - in time\n')
        self.assertIn('3 test(s) under memcheck, 0 with a failure, 1 that failed by their time alone', printed)
        # a report fails it, as it does any other
        self.has['TestB'] = LOG
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual(code, 1, printed)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:TestB .*4 report\(s\)')
        # and one that is not
        self.says['TestB'], self.has['TestB'], self.says['TestC'] = 'ok - in time\n', '', 'not ok - in time\n'
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual(code, 1, printed)
        self.assertRegex(printed, r'(?m)^PASS  \S+:TestB .*\nFAIL  \S+:TestC ')

    def test_those_that_took_too_long_together(self):
        self.slow = True
        code, printed = self.run_main('--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()), (0, [('A B C', False), ('A', False), ('B', False), ('C', False)]), printed)
        self.assertRegex(printed, r'(?m)^SLOW  \S+:TestA TestB TestC \(only together\)  \(timed out; 0 report')

    def test_one_that_needs_windows(self):
        self.says['TestB'] = 'windows'
        code, printed = self.run_main(tests=self.TESTS)
        self.assertEqual((code, len(self.calls), self.screens), (0, 3, 0))
        self.assertRegex(printed, r'(?m)^SKIP  \S+:TestB  \(test requires ui\)$')
        self.calls = []
        code, printed = self.run_main('--xvfb', tests=self.TESTS)
        self.assertEqual((code, self.ran(), self.screens),
                         (0, [('A', False), ('B', False), ('B', True), ('C', False)], 1), printed)
        self.assertIn('3 test(s) under memcheck, 0 with a failure\n', printed)

    def test_those_that_need_windows_in_one_engine(self):
        self.says['TestA'] = self.says['TestC'] = 'windows'
        code, printed = self.run_main('--xvfb', '--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran(), self.screens), (0, [('A B C', False), ('A C', True)], 1), printed)
        self.assertEqual(len(re.findall(r'^PASS  ', printed, re.M)), 3)
        self.calls = []
        self.has['TestC'] = LOG
        code, printed = self.run_main('--xvfb', '--together', '25', tests=self.TESTS)
        self.assertEqual((code, self.ran()[0], self.ran()[-1]), (1, ('A B C', False), ('C', True)), printed)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:TestC .*4 report\(s\)')

    def test_what_each_printed(self):
        out = 'before\n\n### TestA\nok - a\n### no mark\n\n### TestB\nok - b\n\n###\nafter\n'
        self.assertEqual(memcheck_tests.output_by_test(out),
                         {'TestA': '\nok - a\n### no mark\n\n', 'TestB': '\nok - b\n\n'})
        self.assertEqual(memcheck_tests.output_by_test(out[:out.index('\n\n###\nafter')]),
                         {'TestA': '\nok - a\n### no mark\n\n'})
        self.assertEqual(memcheck_tests.output_by_test('ok - a\n'), {})


class TheParsers(WithoutValgrind):
    """The parser's tests, which a runner of their own runs: one test of a
    file, or all of them."""

    FILE = 'parser/define.parsertest'
    TESTS = ['DefineANameOfAnObject', 'DefineWithNoName', 'DefineWithNoObject']

    def setUp(self):
        super().setUp()
        os.chdir(self.top)
        self.fails = ()
        self.has = {}
        self.ends = True

    def engine(self, names, display):
        self.assertFalse(display)
        ran = names or self.TESTS
        out = ''
        for name in ran:
            passed = name not in self.fails
            out += '\x1b[32m%s\x1b[m:  : %s [%d/1]\n' % ('PASS' if passed else 'FAIL', name, passed)
            out += '' if passed else 'not ok - error PE_DEFINE_INVALIDNAME at line 2\n\n'
        log = ''.join(self.has.get(name, '') for name in ran)
        if not self.ends and len(ran) > 1:
            return 1, out, log
        rule = '=' * 64 + '\n'
        failed = sum(name in self.fails for name in ran)
        return int(failed > 0), out + rule + (
            '%d OF %d TESTS FAILED\n' % (failed, len(ran)) if failed else 'All %d tests passed\n' % len(ran)) + rule, log

    def ran(self):
        for cmd, cwd in self.calls:
            self.assertEqual(os.path.basename(cmd[cmd.index('run') - 1]), '_parsertestrunner.livecodescript')
            self.assertTrue(cmd[cmd.index('run') + 1].endswith('/tests/lcs/' + self.FILE))
        return [cmd[cmd.index('run') + 2:] for cmd, cwd in self.calls]

    def test_each_alone(self):
        code, printed = self.run_main(tests=(self.FILE,))
        self.assertEqual((code, self.ran()), (0, [[t] for t in self.TESTS]), printed)
        self.assertEqual(re.findall(r'^PASS  (\S+)', printed, re.M), ['%s:%s' % (self.FILE, t) for t in self.TESTS])
        self.calls = []
        code, printed = self.run_main(tests=(self.FILE + ':DefineWithNoName',))
        self.assertEqual((code, self.ran()), (0, [['DefineWithNoName']]), printed)

    def test_all_of_a_file_in_one_engine(self):
        code, printed = self.run_main('--together', '2', tests=(self.FILE,))
        self.assertEqual((code, self.ran()), (0, [[]]), printed)
        self.assertIn('3 test(s) under memcheck, 0 with a failure', printed)
        # (not some of them, which it can't)
        self.calls = []
        code, printed = self.run_main('--together', '25', tests=[self.FILE + ':' + t for t in self.TESTS[:2]])
        self.assertEqual((code, self.ran()), (0, [[t] for t in self.TESTS[:2]]), printed)

    def test_a_report_is_put_to_its_test(self):
        self.has['DefineWithNoName'] = LOG
        code, printed = self.run_main('--together', '25', tests=(self.FILE,))
        self.assertEqual((code, self.ran()), (1, [[]] + [[t] for t in self.TESTS]), printed)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:DefineWithNoName  \(test passed; 4 report\(s\) by memcheck\)')
        self.assertIn('3 test(s) under memcheck, 1 with a failure', printed)

    def test_one_that_fails(self):
        self.fails = ('DefineWithNoName',)
        code, printed = self.run_main(tests=(self.FILE,))
        self.assertEqual(code, 1, printed)
        self.assertRegex(printed, r'(?m)^PASS  \S+:DefineANameOfAnObject .*\nFAIL  \S+:DefineWithNoName .*test failed.*\n'
                                  r' +not ok - DefineWithNoName\n +not ok - error PE_DEFINE_INVALIDNAME at line 2\n'
                                  r'PASS  \S+:DefineWithNoObject')

    def test_an_engine_that_ends_before_its_time(self):
        self.ends = False
        code, printed = self.run_main('--together', '25', tests=(self.FILE,))
        self.assertEqual((code, self.ran()), (1, [[]] + [[t] for t in self.TESTS]), printed)
        self.assertRegex(printed, r'(?m)^FAIL  \S+:DefineANameOfAnObject .* \(only together\)  \(test failed')


class TestsNamed(unittest.TestCase):
    """The tests that the command line names: a file alone is each of its
    tests, and none runs twice."""

    def setUp(self):
        import shutil
        import tempfile
        self.repo = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.repo)
        for name, text in (('tests/lcs/core/a', 'on TestSetup\nend TestSetup\n\non TestOne\nend TestOne\n\n'
                                                'private command _Other\nend _Other\n\non TestTwo\nend TestTwo\n'),
                           ('tests/lcs/core/a-b', 'on TestThree\nend TestThree\n'),
                           ('tests/lcs/core/more/c', 'on TestFour\nend TestFour\n'),
                           ('tests/lcs/core/_d', 'on TestFive\nend TestFive\n'),
                           ('extensions/one/tests/a', 'on TestSix\nend TestSix\n\non TestSeven\nend TestSeven\n'),
                           ('extensions/one/one', 'on TestEight\nend TestEight\n'),
                           ('extensions/two/test/b', 'on TestNine\nend TestNine\n')):
            path = os.path.join(self.repo, name + '.livecodescript')
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write('script "%s"\n%s' % (os.path.basename(name), text))
        os.makedirs(os.path.join(self.repo, 'tests', 'lcs', 'parser'))
        with open(os.path.join(self.repo, 'tests', 'lcs', 'parser', 'p.parsertest'), 'w') as f:
            f.write('%% about them\n%TEST One\non a\nend a\n%EXPECT PASS\n%SUCCESS\n%ENDTEST\n\n%TEST Two\n%ENDTEST\n')

    def named(self, *names):
        files = memcheck_tests.tests_named(names, self.repo)
        for path, full, handlers in files:
            self.assertTrue(os.path.isfile(full), full)
        return [(path, handlers) for path, full, handlers in files]

    def test_a_file_alone_is_all_its_tests(self):
        self.assertEqual(self.named('core/a.livecodescript'), [('core/a.livecodescript', ['TestOne', 'TestTwo'])])

    def test_one_test(self):
        self.assertEqual(self.named('core/a.livecodescript:TestTwo'), [('core/a.livecodescript', ['TestTwo'])])

    def test_each_file_and_each_test_is_named_once(self):
        self.assertEqual(self.named('core/a.livecodescript:TestTwo', 'core/a-b.livecodescript:TestThree',
                                    'core/a.livecodescript'),
                         [('core/a.livecodescript', ['TestTwo', 'TestOne']),
                          ('core/a-b.livecodescript', ['TestThree'])])

    def test_a_folder_is_all_its_files(self):
        self.assertEqual(self.named('core/more/'), [('core/more/c.livecodescript', ['TestFour'])])
        everything = [('core/a-b.livecodescript', ['TestThree']), ('core/a.livecodescript', ['TestOne', 'TestTwo']),
                      ('core/more/c.livecodescript', ['TestFour'])]
        self.assertEqual(self.named('core/'), everything)
        self.assertEqual(self.named('./'), everything + [('parser/p.parsertest', ['One', 'Two'])])
        self.assertEqual(self.named('core/more/', 'core/')[0], ('core/more/c.livecodescript', ['TestFour']))

    def test_some_are_left_out(self):
        def named(names, *left_out):
            files = memcheck_tests.without(memcheck_tests.tests_named(names, self.repo),
                                           memcheck_tests.tests_named(left_out, self.repo))
            return [(path, handlers) for path, full, handlers in files]
        self.assertEqual(named(['core/'], 'core/a.livecodescript'),
                         [('core/a-b.livecodescript', ['TestThree']), ('core/more/c.livecodescript', ['TestFour'])])
        self.assertEqual(named(['core/'], 'core/more/', 'core/a.livecodescript:TestOne'),
                         [('core/a-b.livecodescript', ['TestThree']), ('core/a.livecodescript', ['TestTwo'])])
        self.assertEqual(named(['core/']), self.named('core/'))
        # one that is not among them
        self.assertEqual(named(['core/'], 'parser/'), self.named('core/'))
        with self.assertRaises(memcheck_tests.Unknown):
            named(['core/'], 'core/none.livecodescript')
        # nothing to run is not a clean run
        with self.assertRaises(memcheck_tests.Unknown):
            named(['core/more/'], 'core/')

    def test_the_parsers(self):
        self.assertEqual(self.named('parser/'), [('parser/p.parsertest', ['One', 'Two'])])
        self.assertEqual(self.named('parser/p.parsertest'), [('parser/p.parsertest', ['One', 'Two'])])
        self.assertEqual(self.named('parser/p.parsertest:Two'), [('parser/p.parsertest', ['Two'])])
        for wrong in ('parser/none.parsertest', 'ext:parser/', 'parser/p.parsertest:'):
            with self.assertRaises(memcheck_tests.Unknown):
                self.named(wrong)

    def test_the_extensions_own(self):
        one = ('ext:one/tests/a.livecodescript', ['TestSix', 'TestSeven'])
        two = ('ext:two/test/b.livecodescript', ['TestNine'])
        self.assertEqual(self.named('ext:./'), [one, two])
        self.assertEqual(self.named('ext:one/'), [one])
        self.assertEqual(self.named('ext:one/tests/a.livecodescript'), [one])
        self.assertEqual(self.named('ext:one/tests/a.livecodescript:TestSeven'), [(one[0], ['TestSeven'])])
        self.assertEqual(self.named('ext:./', './'), [one, two] + self.named('./'))
        for wrong in ('ext:core/', 'one/', 'ext:one/one.livecodescript:', 'ext:', 'ext:none/tests/a.livecodescript'):
            with self.assertRaises(memcheck_tests.Unknown):
                self.named(wrong)


class Prepare(unittest.TestCase):
    """The modules that tests load are made once, by run_engine_tests.py or
    by this."""

    def test_they_are_made_unless_they_are_there(self):
        import shutil
        import tempfile
        repo = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, repo)
        made = []

        def make(tools, its_repo, log):
            made.append((tools, its_repo))
            os.makedirs(os.path.join(its_repo, '_tests', '_build'))
            log.append('what the compiler said of it')
            return ['a.lcb']
        self.addCleanup(setattr, memcheck_tests.run_engine_tests, 'compile_test_modules',
                        memcheck_tests.run_engine_tests.compile_test_modules)
        memcheck_tests.run_engine_tests.compile_test_modules = make
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            memcheck_tests.prepare('the tools', repo)
            memcheck_tests.prepare('the tools', repo)
        self.assertEqual(made, [('the tools', repo)])
        self.assertIn('a.lcb\nwhat the compiler said of it', printed.getvalue())


class LeftOut(unittest.TestCase):
    """What the check knows not to be a fault: the tests that are bound to
    time, those that do not run, and valgrind's own mistakes."""

    def test_every_test_that_is_named_is_there(self):
        repo = os.path.dirname(os.path.dirname(CI))
        for name in sorted(memcheck_tests.BY_TIME) + sorted(memcheck_tests.NOT_UNDER_MEMCHECK):
            path, handler = name.rsplit(':', 1)
            self.assertIn(handler, memcheck_tests.tests_named([path], repo)[0][2])

    def test_every_report_that_is_left_out_has_its_reason_and_its_place(self):
        path = os.path.join(CI, 'memcheck.supp')
        self.assertIn('--suppressions=' + path, memcheck_tests.Checker.MEMCHECK)
        with open(path, encoding='utf-8') as f:
            parts = re.split(r'(?m)^\{\n(.*?)^\}\n', f.read(), flags=re.S)
        self.assertGreater(len(parts), 1)
        self.assertEqual(parts[-1].strip(), '')
        for why, entry in zip(parts[0::2], parts[1::2]):
            name, kind, *frames = [line.strip() for line in entry.splitlines()]
            self.assertRegex(why, r'(\A|\n)(# .*\n)+\Z', name)
            self.assertRegex(kind, r'^Memcheck:\w+$', name)
            # (the first is valgrind's own memcpy or malloc, in any place)
            self.assertTrue([f for f in frames[1:] if re.match(r'(fun|obj):[^*?]+$', f)], name)


class TheLinuxBuildsList(unittest.TestCase):
    """The tests the Linux build runs under memcheck are tests: a folder, a
    file and a handler that were renamed would make the step fail, but only
    in CI."""

    def test_every_test_it_names_is_a_test(self):
        repo = os.path.dirname(os.path.dirname(CI))
        with open(os.path.join(repo, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Memory check (valgrind)'):]
        step = step[:step.index('\n      - name:')]
        words = step[step.index('memcheck_tests.py'):].replace('\\\n', ' ').split()
        left_out = [words[i + 1] for i, word in enumerate(words) if word == '--without']
        named = [word for word in words if re.search(r'^\w\S*(/|\.livecodescript(:\w+)?)$', word)
                 and word not in left_out]

        # (these two say so of a name that there is not)
        everything = memcheck_tests.tests_named(named, repo)
        files = memcheck_tests.without(everything, memcheck_tests.tests_named(left_out, repo))
        tests = dict((path, handlers) for path, full, handlers in files)

        # one that is left out is in one of the folders
        self.assertEqual(sorted(left_out), sorted(set(f[0] for f in everything) - set(tests)))
        self.assertIn('TestReplaceInField', tests['core/field/replace-in-field.livecodescript'])
        self.assertIn('TestCutTheSelection', tests['core/execution/deletion-in-messages.livecodescript'])
        self.assertGreater(sum(len(handlers) for handlers in tests.values()), 1000)


class TheNightlyRun(unittest.TestCase):
    """.github/workflows/memcheck.yml: every test, on the engine of a Linux
    build, in the container that made it."""

    def setUp(self):
        self.repo = os.path.dirname(os.path.dirname(CI))
        self.workflow = self.load('memcheck.yml')
        # PyYAML reads the key "on" as True
        self.on = self.workflow.get('on', self.workflow.get(True))
        self.job = self.workflow['jobs']['memcheck']
        self.steps = dict((s['name'], s) for s in self.job['steps'])

    def load(self, name):
        with open(os.path.join(self.repo, '.github', 'workflows', name), encoding='utf-8') as f:
            return yaml.safe_load(f)

    def test_it_runs_every_night_by_hand_and_on_a_change_to_itself(self):
        self.assertTrue(self.on['schedule'][0]['cron'])
        self.assertEqual(sorted(self.on['workflow_dispatch']['inputs']), ['run_id', 'tests'])
        self.assertEqual(self.on['pull_request']['paths'], ['.github/workflows/memcheck.yml'])
        self.assertEqual(self.workflow['permissions'], {'contents': 'read'})
        self.assertEqual(self.job['permissions'], {'actions': 'read'})

    def test_it_takes_a_linux_builds_engine_and_that_builds_tests(self):
        self.assertEqual([s['name'] for s in self.job['steps']][:3],
                         ['Find the build', "Limit git's fetches", 'Check out'])
        self.assertEqual(self.steps['Check out']['with']['ref'],
                         "${{ github.event_name != 'pull_request' && steps.find.outputs.sha || '' }}")
        download = self.steps['Download the build']['with']
        self.assertEqual((download['name'], download['run-id']),
                         ('OXT-Beyond-linux-x86_64-bin', '${{ steps.find.outputs.run_id }}'))
        self.assertIn('--bin linux-x86_64-bin ', self.steps['Tests under memcheck']['run'])

    def test_it_runs_every_test(self):
        step = self.steps['Tests under memcheck']
        some, all_of_them = re.search(r"'pull_request' && '([^']*)' \|\| inputs\.tests \|\| '([^']*)' }}",
                                      step['env']['TESTS']).groups()
        self.assertEqual(all_of_them, './ ext:./')
        self.assertTrue(memcheck_tests.tests_named(some.split(), self.repo))
        self.assertIn(' $TESTS', step['run'])
        for option in ('--xvfb', '--jobs 4', '--together 25'):
            self.assertIn(option + ' ', step['run'])

    def test_it_runs_them_where_the_linux_build_runs_them(self):
        build = self.load('build-linux.yml')['jobs']['build']
        self.assertEqual(self.job['env']['IMAGE'], build['container']['image'])
        self.assertEqual(self.job['env']['PACKAGES'].split(), build['env']['BUILD_PKGS'].split() + ['valgrind'])


if __name__ == '__main__':
    unittest.main()
