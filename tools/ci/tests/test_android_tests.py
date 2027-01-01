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

"""The script tests on Android (tools/ci/android_tests.py): what prepare
puts beside the tests' stack, the app's lines in the device's log, the run
that follows the app through a crash, a test that never ends and a lost
END (a stand-in device that plays the app's script), the results against
a baseline and the two engines' comparison; the tests' standalone in
tools/ci/android-check.livecodescript and its script,
tools/ci/android-tests.livecodescript; and the job in android-engine.yml.
No Android SDK, device or engine is needed.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import functools
import io
import json
import os
import re
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import android_check  # noqa: E402
import android_tests as at  # noqa: E402
import run_engine_tests  # noqa: E402


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8') as f:
        return f.read()


def line(text, pid=4321, level='I'):
    """A line of the device's log (logcat -v brief) of the app's put."""
    return '%s/LiveCode(%5d): OXTTESTS %s\n' % (level, pid, text)


class Says(unittest.TestCase):

    def test_the_apps_lines(self):
        self.assertEqual(at.says(line('BEGIN 3')), 'BEGIN 3')
        self.assertEqual(at.says(line('TAP 3 1 ok - script compiles  ')), 'TAP 3 1 ok - script compiles')
        self.assertEqual(at.says('W/LiveCode(  12): OXTTESTS END\r\n'), 'END')

    def test_not_the_apps(self):
        self.assertIsNone(at.says('I/LiveCode( 4321): OXT-Beyond probe: copy file x'))
        self.assertIsNone(at.says('I/ActivityManager( 500): OXTTESTS BEGIN 3'))
        self.assertIsNone(at.says('I/LiveCode( 4321): something OXTTESTS BEGIN 3'))


class RunLines(unittest.TestCase):

    def test_a_test_from_begin_to_done(self):
        r = at.Run()
        for text in ('COUNT 2', 'BEGIN 1', 'TAP 1 1 ok - script compiles', 'TAP 1 2 ok - it works',
                     'DONE 1'):
            r.said(text, 10)
        self.assertEqual(r.count, 2)
        self.assertEqual(r.done, {1})
        self.assertIsNone(r.current)
        self.assertEqual(r.tap[1], ['ok - script compiles', 'ok - it works'])
        outcome, counts, text, details, failures = at.result_of(r, 1)
        self.assertEqual(outcome, 'pass')
        self.assertEqual(counts['pass'], 2)
        self.assertEqual(details, [])

    def test_two_same_lines_are_both_counted(self):
        # the place in the output keeps them apart in the log, and both
        # count
        r = at.Run()
        for text in ('BEGIN 1', 'TAP 1 1 not ok - same', 'TAP 1 2 not ok - same', 'DONE 1'):
            r.said(text)
        outcome, counts, _, _, failures = at.result_of(r, 1)
        self.assertEqual((outcome, counts['fail']), ('fail', 2))
        self.assertEqual(failures, ['not ok - same', 'not ok - same'])

    def test_done_says_how_many_lines_of_output_it_gave(self):
        # DONE <line> <n>: the lines of output the device's log lost are
        # missing from the n that came
        r = at.Run()
        for text in ('BEGIN 1', 'TAP 1 1 ok - script compiles', 'DONE 1 2',
                     'BEGIN 2', 'TAP 2 1 ok - same', 'TAP 2 2 ok - same', 'DONE 2 2',
                     'BEGIN 3', 'TAP 3 1 ok - x', 'DONE 3'):
            r.said(text)
        self.assertEqual([r.missing(n) for n in (1, 2, 3)], [1, 0, 0])
        self.assertEqual([r.whole(n) for n in (1, 2, 3)], [False, True, True])
        outcome, _, _, details, _ = at.result_of(r, 1)
        self.assertEqual(outcome, 'fail')
        self.assertEqual(details, ["the device's log lost 1 of its 2 lines of output"])
        self.assertEqual(at.result_of(r, 2)[0], 'pass')
        # an app that does not say how many (a DONE with no number): none
        # are taken as lost
        self.assertEqual(at.result_of(r, 3)[0], 'pass')
        # the test whose output was lost is run again, below a later test
        # or after END
        self.assertEqual(at.lost_lines(r, 3), [1])
        r.said('END')
        self.assertEqual(at.lost_lines(r, 3), [1])

    def test_a_skip_and_a_quit(self):
        r = at.Run()
        for text in ('BEGIN 1', 'TAP 1 1 ok - script compiles', 'TAP 1 2 ok # SKIP needs the IDE', 'DONE 1',
                     'BEGIN 2', 'QUIT 2', 'TAP 2 1 ok - x', 'DONE 2'):
            r.said(text)
        self.assertEqual(at.result_of(r, 1)[0], 'skip')
        outcome, _, _, details, _ = at.result_of(r, 2)
        self.assertEqual(outcome, 'fail')
        self.assertIn('the test quit', details[0])

    def test_not_begun_and_not_ended(self):
        r = at.Run()
        r.said('BEGIN 1')
        self.assertEqual(at.result_of(r, 1)[3], ['the test did not end'])
        self.assertEqual(at.result_of(r, 2)[3], ['the test did not begin'])
        r.stopped('the app stopped')
        self.assertIsNone(r.current)
        self.assertEqual(at.result_of(r, 1), ('fail', at.result_of(r, 1)[1], '', ['the app stopped'], []))

    def test_the_language_it_is_in(self):
        r = at.Run()
        for text in ('LANGUAGE ar_EG', 'LANGUAGE', 'LANGUAGE ar_EG'):
            r.said(text)
        self.assertEqual(r.languages, {'ar-EG'})

    def test_resume_end_and_error(self):
        r = at.Run()
        for text in ('RESUME 7', 'END', 'ERROR cannot read oxt-tests/x'):
            r.said(text)
        self.assertEqual(r.resumed, [7])
        self.assertTrue(r.ended)
        self.assertEqual(r.error, 'cannot read oxt-tests/x')


class LastWords(unittest.TestCase):
    """What is shown of the device's log when the app stopped"""

    def crash(self, frames):
        at_ = 'F/DEBUG   ( 8347): '
        return ['F/libc    ( 8203): Fatal signal 11 (SIGSEGV), code 1 (SEGV_MAPERR)', at_ + '*** ' * 16,
                at_ + 'signal 11 (SIGSEGV), code 1 (SEGV_MAPERR), fault addr 0x0000000000000018'] + \
            [at_ + '    %s 0000000000000000  %s 00007ea495de2f90' % x for x in (('rax', 'rbx'), ('r8 ', 'r9 '), ('rip', 'rsp'))] + \
            [at_ + 'backtrace:'] + [at_ + '      #%02d pc 00000000003191ca  librevandroid.so' % n for n in range(frames)]

    def test_a_short_log_is_shown_whole(self):
        lines = ['W/libc    ( 1): Access denied'] * 5 + self.crash(20)
        self.assertEqual(at.crash_lines(lines), lines)

    def test_a_deep_crash_shows_where_it_was(self):
        shown = at.crash_lines(['W/libc    ( 1): Access denied'] * 90 + self.crash(20) + self.crash(200))
        self.assertEqual(len(shown), 61)
        self.assertIn('signal 11', shown[1])
        self.assertTrue(any('#00 pc' in line for line in shown))
        self.assertFalse(any(' rax ' in line or ' rip ' in line for line in shown))
        self.assertIn('(143 lines left out)', shown)
        self.assertIn('#199 pc', shown[-1])

    def test_a_log_without_a_crash_shows_its_end(self):
        lines = ['W/libc    ( 1): line %d' % n for n in range(100)]
        self.assertEqual(at.crash_lines(lines), lines[-60:])


class MemoryCheck(unittest.TestCase):
    """--memory-check: the device's C library checks the app's memory"""

    def device(self, users=('2000', '0'), keeps=True):
        d = at.Device('/adb', 'emulator-5554')
        d.asked, props, users = [], {}, list(users)

        def a(*cmd, timeout=180):
            d.asked.append(cmd)
            if cmd == ('shell', 'id', '-u'):
                return 0, (users.pop(0) if len(users) > 1 else users[0]) + '\n'
            if cmd[:2] == ('shell', 'getprop'):
                return 0, props.get(cmd[2], '') + '\n'
            m = re.match(r'setprop (\S+) "(.*)"$', cmd[1]) if cmd[0] == 'shell' else None
            if m and keeps:
                props[m.group(1)] = m.group(2)
            return 0, 'restarting adbd as root'
        d.a = a
        return d

    def check(self, d):
        waits = []
        with contextlib.redirect_stdout(io.StringIO()):
            d.check_memory(wait=5, sleep=waits.append)
        return waits

    def test_it_is_asked_of_the_app_alone(self):
        d = self.device()
        # (adb was not root at once)
        self.assertEqual(self.check(d), [1])
        self.assertEqual(d.asked[0], ('root',))
        asked = [x[1] for x in d.asked if x[1:2] and x[1].startswith('setprop')]
        self.assertEqual(asked, ['setprop wrap.%s "LIBC_DEBUG_MALLOC_OPTIONS=\'%s\'"' % (
            at.IDENTIFIER, at.MEMORY_CHECK)])

    def test_it_fits_a_property(self):
        # (Android's own limit is 91 characters: a longer value is not set)
        self.assertLessEqual(len("LIBC_DEBUG_MALLOC_OPTIONS='%s'" % at.MEMORY_CHECK), 91)

    def test_a_device_that_cannot_is_an_error(self):
        # never a run that says it checked, and did not
        with self.assertRaisesRegex(at.CheckError, 'adb is not root'):
            self.check(self.device(users=('2000',)))
        with self.assertRaisesRegex(at.CheckError, 'no memory check: wrap'):
            self.check(self.device(keeps=False))

    def test_what_it_says_is_kept_and_shown(self):
        d = at.Device('/adb', 'emulator-5554')
        fault = 'E/malloc_debug( 4321): +++ ALLOCATION 0x7b10 SIZE 24 HAS A CORRUPTED REAR GUARD\n'
        d.lines = [line('BEGIN 1'), fault]
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(d.take(), [line('BEGIN 1'), fault])
        self.assertEqual(d.memory, [fault.rstrip()])
        self.assertIn('CORRUPTED REAR GUARD', out.getvalue())
        self.assertIsNone(at.says(fault))

    def run_command(self, memory, *flags, says=''):
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, at.TESTS_JSON), 'w') as f:
                json.dump(['x: TestOne'], f)
            os.makedirs(os.path.join(tmp, 'out'))
            open(os.path.join(tmp, 'out', 'debug.apk'), 'wb').close()
            open(os.path.join(tmp, 'baseline.txt'), 'w').close()
            d = FakeDevice(1)
            d.memory = memory
            did = []
            d.install, d.listen, d.close = (lambda apk: did.append('install')), (lambda: did.append('listen')), lambda: None
            d.check_memory = lambda: did.append('check')
            d.check_jni = lambda: did.append('jni')
            d.a = lambda *cmd, **kw: (0, says)
            d.jni_checked = functools.partial(at.Device.jni_checked, d)
            real = at.run_tests

            def runs(device, count, timeout, restarts, report=None, **kw):
                return real(device, count, timeout, restarts, clock=d.clock, sleep=d.sleep, report=report, **kw)
            with mock.patch.object(at, 'Device', lambda adb, serial: d), \
                    mock.patch.object(at, 'adb_path', lambda sdk: '/adb'), \
                    mock.patch.object(at, 'run_tests', runs), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': '', 'GITHUB_ACTIONS': ''}), \
                    contextlib.redirect_stdout(io.StringIO()):
                status = at.main(['run', '--work', tmp, '--serial', 'emulator-5554', '--sdk', tmp, '--engine', 'beyond',
                                  '--baseline', os.path.join(tmp, 'baseline.txt')] + list(flags))
        return status, did

    def test_a_fault_fails_a_run_whose_tests_passed(self):
        fault = ['E/malloc_debug( 4321): +++ ALLOCATION 0x7b10 USED AFTER FREE']
        # (it is asked for after the app is there, before it starts)
        self.assertEqual(self.run_command(fault, '--memory-check'), (1, ['install', 'check', 'listen']))
        self.assertEqual(self.run_command([], '--memory-check'), (0, ['install', 'check', 'listen']))
        self.assertEqual(self.run_command([]), (0, ['install', 'listen']))

    def test_the_calls_into_java_are_checked_from_every_start(self):
        d = self.device()
        with contextlib.redirect_stdout(io.StringIO()):
            d.check_jni(wait=5, sleep=lambda s: None)
        self.assertEqual(d.asked[0], ('root',))
        asked = [x[1] for x in d.asked if x[1:2] and x[1].startswith('setprop')]
        # (the second is for the Java that the memory check's wrapper begins)
        self.assertEqual(asked, ['setprop debug.checkjni "1"', 'setprop dalvik.vm.checkjni "true"'])
        with self.assertRaisesRegex(at.CheckError, 'no JNI check: adb is not root'), contextlib.redirect_stdout(io.StringIO()):
            self.device(users=('2000',)).check_jni(wait=2, sleep=lambda s: None)
        with self.assertRaisesRegex(at.CheckError, 'no JNI check: debug.checkjni'), contextlib.redirect_stdout(io.StringIO()):
            self.device(keeps=False).check_jni(wait=2, sleep=lambda s: None)

    def test_a_run_says_that_the_calls_were_checked_only_where_they_were(self):
        # as Android 13 says it, of an app that it started and of one that the memory check did
        pid = '4321'
        started = 'W/tandalonetests(%s): Late-enabling -Xcheck:jni\n' % pid
        wrapped = 'D/AndroidRuntime( %s): CheckJNI is ON\n' % pid
        for said in (started, wrapped, 'I/other( 1): x\n' + started):
            self.assertEqual(re.findall(at.JNI_CHECKED, said), [pid])
            self.assertEqual(self.run_command([], '--check-jni', says=said), (0, ['install', 'jni', 'listen']))
        # nobody's, or another app's
        for said in ('', started.replace(pid, '77'), 'I/LiveCode( %s): CheckJNI\n' % pid):
            self.assertEqual(self.run_command([], '--check-jni', says=said), (1, ['install', 'jni', 'listen']))
        self.assertEqual(self.run_command([], '--memory-check', '--check-jni', says=wrapped),
                         (0, ['install', 'check', 'jni', 'listen']))


class FakeDevice:
    """The tests' app on a stand-in device: it plays the tests (behaviour:
    {line: 'pass', 'fail', 'crash', 'hang', 'quit' (the runner cancels it,
    the test passes) or 'quit-ends'}) as the runner
    script does, resuming after the last test that began, one test each
    time it is asked for its lines; a clock moves with the check's sleep.
    Started with tests to run again (start(again)), it says AGAIN and runs
    those alone (again_behaviour: how they go then), then END, unless it
    ignores_again. lose: {start: {line: 'all', 'after-begin', 'begin',
    'done' or 'tap'}}, the lines of a test that the device's log loses in
    that start (all of them, all but its BEGIN, its BEGIN, its DONE or its
    last line of output), while the app goes on. language: what it says it is
    in, as Java names it (None: nothing)."""

    def __init__(self, count, behaviour=None, lose_end=False, crash_at_start=0, lose=None,
                 again_behaviour=None, ignores_again=False, lose_again_said=False, language='en_US'):
        self.count = count
        self.language = language
        self.behaviour = behaviour or {}
        self.again_behaviour = again_behaviour or {}
        self.lose_end = lose_end
        self.crash_at_start = crash_at_start
        self.lose = lose or {}
        self.ignores_again = ignores_again
        self.lose_again_said = lose_again_said
        self.now = 0.0
        self.progress = None
        self.running = False
        self.next = None
        self.queue = None
        self.pending = []
        self.starts = 0
        self.stops = 0
        self.hung = False
        self.agains = []
        self.dropped_lines = []
        self.memory = []

    def clock(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds

    def start(self, again=None):
        if self.running:
            # am start brings a running app to the front: its script does
            # not start again (after its END, the app is still running)
            return
        self.starts += 1
        if again is not None:
            self.agains.append(list(again))
        if self.starts <= self.crash_at_start:
            self.running = False
            return
        self.running = True
        self.hung = False
        self.pending.append(line('COUNT %d' % self.count))
        if self.language:
            self.pending.append(line('LANGUAGE ' + self.language))
        self.queue = None
        if again is not None and not self.ignores_again:
            self.queue = list(again)
            if not self.lose_again_said:
                self.pending.append(line(('AGAIN ' + ','.join(str(n) for n in again)).rstrip()))
            return
        self.next = 1
        if self.progress is not None:
            self.pending.append(line('RESUME %d' % self.progress))
            self.next = self.progress + 1

    def take(self):
        out, self.pending = self.pending, []
        if not (self.running and not self.hung and not out):
            return out
        if self.queue is not None:
            if not self.queue:
                self.queue = None
                self.next = self.count + 2
                return [line('END')]
            n = self.queue.pop(0)
            what = self.again_behaviour.get(n, 'pass')
        else:
            if self.next > self.count:
                if not self.lose_end:
                    out.append(line('END'))
                self.running = self.running and not self.lose_end
                self.next += 1
                return out
            n = self.next
            what = self.behaviour.get(n, 'pass')
            self.next += 1
        self.progress = n
        said = [line('BEGIN %d' % n)]
        if what == 'crash':
            self.running = False
        elif what == 'hang':
            self.hung = True
        elif what == 'quit-ends':
            said.append(line('QUIT %d' % n))
            self.running = False
        else:
            if what == 'quit':
                said.append(line('QUIT %d' % n))
            said.append(line('TAP %d 1 ok - script compiles' % n))
            said.append(line('TAP %d 2 %s - test %d' % (n, 'ok' if what == 'pass' else 'not ok', n)))
            said.append(line('DONE %d %d' % (n, sum(1 for x in said if ' TAP ' in x))))
        lost = self.lose.get(self.starts, {}).get(n)
        if lost == 'all':
            said = []
        elif lost == 'after-begin':
            said = said[:1]
        elif lost == 'begin':
            said = said[1:]
        elif lost == 'done':
            said = [x for x in said if ' DONE ' not in x]
        elif lost == 'tap':
            last = [x for x in said if ' TAP ' in x][-1:]
            said = [x for x in said if x not in last]
        return out + said

    def pid(self):
        return '4321' if self.running else ''

    def stop(self):
        self.stops += 1
        self.running = False

    def last_words(self, pid):
        return ['F/libc    ( %s): Fatal signal 11 (SIGSEGV)' % pid]

    def dropped(self):
        return self.dropped_lines


def follow(device, count, timeout=60, restarts=5, start_timeout=120, **kw):
    reported = []
    with contextlib.redirect_stdout(io.StringIO()):
        r = at.run_tests(device, count, timeout, restarts, start_timeout=start_timeout, clock=device.clock,
                         sleep=device.sleep, report=lambda n, result: reported.append((n, result[0])), **kw)
    return r, reported


class RunTests(unittest.TestCase):

    def test_every_test_in_one_start(self):
        d = FakeDevice(3, {2: 'fail'})
        r, reported = follow(d, 3)
        self.assertTrue(r.ended)
        self.assertEqual(r.starts, 1)
        self.assertEqual(reported, [(1, 'pass'), (2, 'fail'), (3, 'pass')])
        self.assertEqual(d.stops, 0)

    def test_a_crash_is_a_failure_and_the_run_goes_on(self):
        d = FakeDevice(4, {2: 'crash'})
        r, reported = follow(d, 4)
        self.assertTrue(r.ended)
        self.assertEqual(r.starts, 2)
        self.assertEqual(r.resumed, [2])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'fail', 3: 'pass', 4: 'pass'})
        details = at.result_of(r, 2)[3]
        self.assertTrue(details[0].startswith('the app stopped'))
        self.assertIn('Fatal signal 11', details[0])

    def test_a_test_that_never_ends_is_stopped(self):
        d = FakeDevice(3, {1: 'hang'})
        r, reported = follow(d, 3, timeout=30)
        self.assertTrue(r.ended)
        self.assertEqual(d.stops, 1)
        self.assertEqual(dict(reported), {1: 'fail', 2: 'pass', 3: 'pass'})
        self.assertIn('did not end within 30 seconds', at.result_of(r, 1)[3][0])

    def test_a_quit_that_ends_the_app(self):
        d = FakeDevice(2, {1: 'quit-ends'})
        r, reported = follow(d, 2)
        self.assertTrue(r.ended)
        outcome, _, _, details, _ = at.result_of(r, 1)
        self.assertEqual(outcome, 'fail')
        self.assertIn('the test quit', details[0])
        self.assertEqual(dict(reported)[2], 'pass')

    def test_the_end_lost_after_the_last_test(self):
        d = FakeDevice(2, lose_end=True)
        r, reported = follow(d, 2)
        self.assertFalse(r.ended)
        self.assertEqual(r.starts, 1)
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass'})

    def test_an_app_that_begins_nothing_twice(self):
        d = FakeDevice(2, crash_at_start=5)
        with self.assertRaises(android_check.CheckError) as e:
            follow(d, 2)
        self.assertIn('began no test in two starts', str(e.exception))

    def test_one_start_that_begins_nothing_is_started_again(self):
        d = FakeDevice(2, crash_at_start=1)
        r, reported = follow(d, 2)
        self.assertTrue(r.ended)
        self.assertEqual(r.starts, 2)
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass'})

    def test_restarts_are_counted(self):
        d = FakeDevice(6, {1: 'crash', 2: 'crash', 3: 'crash', 4: 'crash'})
        r, reported = follow(d, 6, restarts=2)
        self.assertFalse(r.ended)
        self.assertEqual(r.starts, 3)
        self.assertEqual(dict(reported), {1: 'fail', 2: 'fail', 3: 'fail'})
        self.assertEqual(at.result_of(r, 5)[3], ['the test did not begin'])

    def test_a_stop_in_a_test_the_baseline_lists_is_not_counted(self):
        # run 47604906921: 9.6.3 stopped on 41 tests of its baseline (every
        # crash fixed since 9.6.3 adds one there), and the limit of 40 left
        # 23 tests that never began. A crash or a hang the baseline expects
        # costs a start, not the limit
        d = FakeDevice(6, {1: 'crash', 2: 'hang', 3: 'crash', 4: 'crash'})
        r, reported = follow(d, 6, restarts=2, expected={1, 2, 3, 4})
        self.assertTrue(r.ended)
        self.assertEqual(r.starts, 5)
        self.assertEqual(r.expected_stops, 4)
        self.assertEqual(dict(reported), {1: 'fail', 2: 'fail', 3: 'fail', 4: 'fail', 5: 'pass', 6: 'pass'})

    def test_a_stop_in_a_test_the_baseline_does_not_list_still_counts(self):
        # the limit is for an app that stops where it is not known to: two
        # stops the baseline expects are free, and then the limit is
        # reached as before
        d = FakeDevice(8, {1: 'crash', 2: 'crash', 3: 'crash', 4: 'crash', 5: 'crash', 6: 'crash'})
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            r = at.run_tests(d, 8, 60, 2, clock=d.clock, sleep=d.sleep, expected={1, 2})
        self.assertFalse(r.ended)
        self.assertEqual(r.starts, 5)
        self.assertEqual(r.expected_stops, 2)
        self.assertEqual(at.result_of(r, 6)[3], ['the test did not begin'])
        self.assertIn('Gave up after 5 starts (2 after a stop in a test the baseline lists)', out.getvalue())
        # with none expected, the limit is what it always was
        d = FakeDevice(8, {1: 'crash', 2: 'crash', 3: 'crash', 4: 'crash', 5: 'crash', 6: 'crash'})
        r, reported = follow(d, 8, restarts=2)
        self.assertEqual(r.starts, 3)
        self.assertEqual(r.expected_stops, 0)

    def test_lines_the_log_lost_are_run_again(self):
        # run 43093019217: BEGIN of a test, then nothing of it or of the
        # next three while the app went on, so the four "did not end" and
        # "did not begin" though they ran; they are run again, alone, and
        # their results are those of that run
        d = FakeDevice(7, lose={1: {2: 'after-begin', 3: 'all', 4: 'all', 5: 'all'}})
        r, reported = follow(d, 7)
        self.assertTrue(r.ended)
        self.assertEqual(r.starts, 2)
        self.assertEqual(d.agains, [[2, 3, 4, 5]])
        # stopped after its END, or am start would not start its script
        self.assertEqual(d.stops, 1)
        self.assertEqual(r.again, [2, 3, 4, 5])
        self.assertEqual(dict(reported), dict((n, 'pass') for n in range(1, 8)))
        for n in range(1, 8):
            outcome, counts, _, details, _ = at.result_of(r, n)
            self.assertEqual((n, outcome, counts['pass']), (n, 'pass', 2))
        self.assertIn('run again', at.result_of(r, 2)[3][0])
        self.assertEqual(at.result_of(r, 1)[3], [])

    def test_a_test_run_again_keeps_only_its_new_output(self):
        r = at.Run()
        for text in ('BEGIN 1', 'TAP 1 1 not ok - half of it', 'AGAIN 1', 'BEGIN 1', 'TAP 1 1 ok - all of it',
                     'DONE 1'):
            r.said(text)
        self.assertEqual(r.tap[1], ['ok - all of it'])
        self.assertEqual(r.again_said, [1])
        self.assertEqual(at.result_of(r, 1)[0], 'pass')

    def test_the_last_test_run_again_after_its_done_was_lost(self):
        # the app said END after it: the test it last began is not taken
        # for the one running when it is started again, whose time limit
        # would have run out long since
        d = FakeDevice(3, lose={1: {3: 'after-begin'}})
        r, reported = follow(d, 3, timeout=0)
        self.assertEqual(d.agains, [[3]])
        self.assertEqual(d.stops, 1)
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass', 3: 'pass'})
        self.assertEqual(at.result_of(r, 3)[3], [at.AGAIN_NOTE])

    def test_a_test_run_again_keeps_none_of_its_first_output(self):
        # the DONE of its first run was lost, and the BEGIN of its run
        # again: its output is that of the run again alone
        d = FakeDevice(3, {2: 'fail'}, lose={1: {2: 'done'}, 2: {2: 'begin'}})
        r, reported = follow(d, 3)
        self.assertEqual(d.agains, [[2]])
        self.assertEqual(r.tap[2], ['ok - script compiles', 'ok - test 2'])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass', 3: 'pass'})
        self.assertEqual(at.result_of(r, 2)[1], at.analyse_tap('ok\nok')[0])

    def test_a_test_whose_output_the_log_lost_is_run_again(self):
        # its BEGIN and its DONE came, its failure did not: it is not taken
        # for a pass
        d = FakeDevice(3, {2: 'fail'}, lose={1: {2: 'tap'}}, again_behaviour={2: 'fail'})
        r, reported = follow(d, 3)
        self.assertEqual(d.agains, [[2]])
        self.assertEqual(r.again, [2])
        self.assertEqual(reported, [(1, 'pass'), (3, 'pass'), (2, 'fail')])
        self.assertEqual(r.tap[2], ['ok - script compiles', 'not ok - test 2'])
        self.assertEqual(at.result_of(r, 2)[3], [at.AGAIN_NOTE])

    def test_output_lost_every_time_fails_with_why(self):
        d = FakeDevice(3, lose=dict((s, {2: 'tap'}) for s in range(1, 6)))
        r, reported = follow(d, 3)
        self.assertEqual(d.agains, [[2], [2], [2]])
        outcome, _, _, details, _ = at.result_of(r, 2)
        self.assertEqual(outcome, 'fail')
        self.assertEqual(details, ["the device's log lost 1 of its 2 lines of output", at.AGAIN_NOTE])
        self.assertNotIn(2, dict(reported))

    def test_the_check_of_the_way_back_in_takes_a_lost_begin(self):
        # the test the check runs again said DONE, its BEGIN lost: it ran
        d = FakeDevice(3, lose={2: {1: 'begin'}})
        r, reported = follow(d, 3, again_check=True)
        self.assertEqual(d.agains, [[1]])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass', 3: 'pass'})

    def test_a_test_run_again_keeps_no_quit_of_its_first_run(self):
        # it quit in its first run, whose DONE was lost, and not in its
        # run again: its result is that of the run again
        d = FakeDevice(3, {2: 'quit'}, lose={1: {2: 'done'}})
        r, reported = follow(d, 3)
        self.assertEqual(d.agains, [[2]])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass', 3: 'pass'})
        self.assertEqual(at.result_of(r, 2)[3], [at.AGAIN_NOTE])
        # and one that quits in its run again too fails
        d = FakeDevice(3, {2: 'quit'}, lose={1: {2: 'done'}}, again_behaviour={2: 'quit'})
        r, reported = follow(d, 3)
        self.assertEqual(dict(reported), {1: 'pass', 2: 'fail', 3: 'pass'})

    def test_the_check_of_the_way_back_in_keeps_the_first_result_of_a_quit(self):
        # the test the check runs again quits that time: its result is
        # still that of its first run
        d = FakeDevice(3, again_behaviour={1: 'quit-ends'})
        r, reported = follow(d, 3, again_check=True)
        self.assertEqual(d.agains, [[1]])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass', 3: 'pass'})
        self.assertEqual([at.result_of(r, n)[0] for n in (1, 2, 3)], ['pass'] * 3)
        self.assertEqual(at.result_of(r, 1)[3], [])

    def test_a_test_run_again_that_stops_the_app_fails_with_why(self):
        d = FakeDevice(4, lose={1: {2: 'all'}}, again_behaviour={2: 'crash'})
        r, reported = follow(d, 4)
        self.assertEqual(d.agains, [[2]])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'fail', 3: 'pass', 4: 'pass'})
        details = at.result_of(r, 2)[3]
        self.assertTrue(details[0].startswith('the app stopped'), details)
        self.assertEqual(r.starts, 2)

    def test_lines_lost_again_are_run_again_a_few_times_at_most(self):
        lose = dict((start, {2: 'all'}) for start in range(1, 10))
        d = FakeDevice(3, lose=lose)
        r, reported = follow(d, 3, again_starts=3)
        self.assertEqual(d.agains, [[2], [2], [2]])
        self.assertEqual(r.starts, 4)
        outcome, _, _, details, _ = at.result_of(r, 2)
        self.assertEqual(outcome, 'fail')
        self.assertEqual(details[0], 'the test did not begin')
        self.assertIn('run again', details[1])

    def test_an_app_that_ignores_the_tests_to_run_again(self):
        # the way back in must work: a run that cannot run them again says
        # so, rather than taking an app that resumed for one that ran them
        d = FakeDevice(3, lose={1: {2: 'all'}}, ignores_again=True)
        with self.assertRaises(android_check.CheckError) as e:
            follow(d, 3)
        self.assertIn('did not take the tests to run again', str(e.exception))
        self.assertIn('it resumed', str(e.exception))

    def test_a_lost_again_line_is_no_failure(self):
        # the app's AGAIN is a line of the log too: the tests it runs say
        # that it took them
        d = FakeDevice(3, lose={1: {2: 'all'}}, lose_again_said=True)
        r, reported = follow(d, 3)
        self.assertEqual(d.agains, [[2]])
        self.assertEqual(dict(reported), {1: 'pass', 2: 'pass', 3: 'pass'})

    def test_the_check_of_the_way_back_in(self):
        # again_check: with nothing lost, the app is started once more to
        # run again the first test that passed, which must begin and end;
        # the results stay those of the first run, even when it fails then
        d = FakeDevice(3, {1: 'fail'}, again_behaviour={2: 'fail'})
        r, reported = follow(d, 3, again_check=True)
        self.assertTrue(r.ended)
        self.assertEqual(r.starts, 2)
        self.assertEqual(d.agains, [[2]])
        self.assertEqual(r.again, [])
        self.assertEqual(dict(reported), {1: 'fail', 2: 'pass', 3: 'pass'})
        self.assertEqual([at.result_of(r, n)[0] for n in (1, 2, 3)], ['fail', 'pass', 'pass'])
        self.assertEqual(at.result_of(r, 2)[3], [])
        # it must take them
        d = FakeDevice(3, ignores_again=True)
        with self.assertRaises(android_check.CheckError):
            follow(d, 3, again_check=True)
        # and run the test
        d = FakeDevice(3, lose={2: {1: 'all'}})
        with self.assertRaises(android_check.CheckError) as e:
            follow(d, 3, again_check=True)
        self.assertIn('did not run it', str(e.exception))
        # a run with no test that passed: none to run, and END
        d = FakeDevice(2, {1: 'fail', 2: 'fail'})
        r, reported = follow(d, 2, again_check=True)
        self.assertEqual(d.agains, [[]])
        self.assertEqual(r.starts, 2)

    def test_tests_after_the_last_start_gave_up_are_not_run_again(self):
        # they did not run: no line of theirs was lost
        d = FakeDevice(6, {1: 'crash', 2: 'crash', 3: 'crash', 4: 'crash'})
        r, reported = follow(d, 6, restarts=2)
        self.assertEqual(d.agains, [])
        self.assertEqual(r.again, [])

    def test_only_some_of_the_tests(self):
        # as tests are run again, each start with those still to run
        d = FakeDevice(6, {}, again_behaviour={2: 'fail', 4: 'crash'})
        r, reported = follow(d, 6, only=[2, 4, 5])
        self.assertEqual(d.agains, [[2, 4, 5], [5]])
        self.assertEqual(reported, [(2, 'fail'), (4, 'fail'), (5, 'pass')])
        self.assertEqual((r.starts, r.again), (2, []))
        self.assertIn('the app stopped', at.result_of(r, 4)[3][0])
        # one whose lines the log lost is run again, and no other
        d = FakeDevice(6, {}, lose={1: {2: 'all'}})
        r, reported = follow(d, 6, only=[2, 4])
        self.assertEqual(d.agains, [[2, 4], [2]])
        self.assertEqual((sorted(reported), r.again), ([(2, 'pass'), (4, 'pass')], [2]))
        # one that stops the app each time ends the run
        d = FakeDevice(6, {}, again_behaviour=dict((n, 'crash') for n in range(1, 7)))
        r, reported = follow(d, 6, only=[1, 2, 3, 4, 5, 6], restarts=2)
        self.assertEqual(d.agains, [[1, 2, 3, 4, 5, 6], [2, 3, 4, 5, 6], [3, 4, 5, 6]])
        self.assertEqual(at.result_of(r, 6)[0], 'fail')

    def test_the_apps_error_stops_the_run(self):
        d = FakeDevice(2)
        d.take = lambda: [line('ERROR the package has no oxt-tests/files.txt')]
        with self.assertRaises(android_check.CheckError) as e:
            follow(d, 2)
        self.assertIn('files.txt', str(e.exception))


class Results(unittest.TestCase):

    def test_judge(self):
        results = {'lcs: a: TestA': 'fail', 'lcs: b: TestB': 'fail', 'lcs: c: TestC': 'pass',
                   'lcs: d: TestD': 'pass', 'lcs: e: TestE': 'skip'}
        known = {'lcs: a: TestA': False, 'lcs: c: TestC': False, 'lcs: d: TestD': True, 'lcs: e: TestE': False}
        failing, new, fixed = at.judge(results, known)
        self.assertEqual(failing, ['lcs: a: TestA', 'lcs: b: TestB'])
        self.assertEqual(new, ['lcs: b: TestB'])
        # a "?" entry that passed, and a skip, are not fixed
        self.assertEqual(fixed, ['lcs: c: TestC'])

    def test_write_baseline_keeps_comments_and_maybes(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'b.txt')
            with open(path, 'w', encoding='utf-8') as f:
                f.write('# old\nlcs: a: TestA  # why a\n? lcs: m: TestM  # sometimes\nlcs: gone: TestG\n')
            at.write_baseline(path, 'beyond', ['lcs: a: TestA', 'lcs: n: TestN'],
                              run_engine_tests.baseline_entries(path))
            text = open(path, encoding='utf-8').read()
        self.assertIn('built with the beyond engine', text)
        self.assertIn('lcs: a: TestA  # why a\n', text)
        self.assertIn('? lcs: m: TestM  # sometimes\n', text)
        self.assertIn('lcs: n: TestN\n', text)
        self.assertNotIn('TestG', text)

    def test_write_baseline_keeps_the_tests_that_are_not_run(self):
        # with why, in the order of the tests' names, once each: also when
        # one was run all the same (prepare without --engine) and failed
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, 'b.txt')
            with open(path, 'w', encoding='utf-8') as f:
                f.write('- lcs: m: TestM  # writes past its memory\n- lcs: o: TestO\nlcs: z: TestZ\n')
            at.write_baseline(path, '9.6.3', ['lcs: a: TestA', 'lcs: o: TestO', 'lcs: z: TestZ'],
                              run_engine_tests.baseline_entries(path))
            with open(path, encoding='utf-8') as f:
                lines = f.read().split('\n\n', 1)[1]
            self.assertEqual(lines, 'lcs: a: TestA\n- lcs: m: TestM  # writes past its memory\n'
                                    '- lcs: o: TestO\nlcs: z: TestZ\n')
            self.assertEqual(at.left_out(path), {'lcs: m: TestM': 'writes past its memory', 'lcs: o: TestO': None})
            # one that is there all the same may fail, and may pass
            self.assertEqual(at.read_baseline(path), {'lcs: a: TestA': False, 'lcs: m: TestM': True,
                                                      'lcs: o: TestO': True, 'lcs: z: TestZ': False})

    def test_each_list_begins_with_what_a_new_one_would(self):
        # so that a list says what its marks mean as android_tests.py does
        for engine in ('9.6.3', 'beyond'):
            with open(at.baseline_path(engine), encoding='utf-8') as f:
                self.assertTrue(f.read().startswith(at.BASELINE_HEADER % engine), engine)

    def test_differences(self):
        old = {'lcs: a: A': 'pass', 'lcs: b: B': 'fail', 'lcs: c: C': 'skip', 'lcs: d: D': 'fail',
               'lcs: e: E': 'pass'}
        new = {'lcs: a: A': 'fail', 'lcs: b: B': 'pass', 'lcs: c: C': 'fail', 'lcs: d: D': 'fail',
               'lcs: e: E': 'pass'}
        worse, better = at.differences(old, new)
        self.assertEqual(worse, ['lcs: a: A'])
        self.assertEqual(better, ['lcs: b: B'])

    def test_compare_decides_only_when_strict(self):
        with tempfile.TemporaryDirectory() as tmp:
            old, new = os.path.join(tmp, 'old.json'), os.path.join(tmp, 'new.json')
            with open(old, 'w') as f:
                json.dump({'engine': '9.6.3', 'results': {'lcs: a: A': 'pass'}}, f)
            with open(new, 'w') as f:
                json.dump({'engine': 'beyond', 'results': {'lcs: a: A': 'fail', 'lcs: b: B': 'pass'}}, f)
            out = io.StringIO()
            with contextlib.redirect_stdout(out), mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': ''}):
                self.assertEqual(at.main(['compare', '--old', old, '--new', new]), 0)
                self.assertEqual(at.main(['compare', '--old', old, '--new', new, '--strict']), 1)
        self.assertIn('1 test(s) fail with beyond and pass with 9.6.3', out.getvalue())
        self.assertIn('  1 test(s) ran with one engine only\n    lcs: b: B\n', out.getvalue())

    def test_run_command_judges_against_the_engines_baseline(self):
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, at.TESTS_JSON), 'w') as f:
                json.dump(['x: TestOne', 'x: TestTwo', 'x: TestThree'], f)
            os.makedirs(os.path.join(tmp, 'out'))
            open(os.path.join(tmp, 'out', 'debug.apk'), 'wb').close()
            baseline = os.path.join(tmp, 'baseline.txt')
            with open(baseline, 'w') as f:
                f.write('lcs: x: TestTwo\nlcs: x: TestThree\n')
            d = FakeDevice(3, {1: 'fail', 2: 'fail'})
            d.install = lambda apk: None
            d.listen = d.close = lambda: None

            real = at.run_tests

            def runs(device, count, timeout, restarts, report=None, **kw):
                return real(device, count, timeout, restarts, clock=d.clock, sleep=d.sleep, report=report, **kw)
            out = io.StringIO()
            with mock.patch.object(at, 'Device', lambda adb, serial: d), \
                    mock.patch.object(at, 'adb_path', lambda sdk: '/adb'), \
                    mock.patch.object(at, 'run_tests', runs), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': '', 'GITHUB_ACTIONS': ''}), \
                    contextlib.redirect_stdout(out):
                status = at.main(['run', '--work', tmp, '--serial', 'emulator-5554', '--sdk', tmp,
                                  '--engine', 'beyond', '--baseline', baseline])
            with open(os.path.join(tmp, 'android-tests-beyond.json')) as f:
                results = json.load(f)
            log = open(os.path.join(tmp, 'android-tests-beyond.log')).read()
        self.assertEqual(status, 1)
        self.assertEqual(results['engine'], 'beyond')
        self.assertEqual(results['results'], {'lcs: x: TestOne': 'fail', 'lcs: x: TestTwo': 'fail',
                                              'lcs: x: TestThree': 'pass'})
        text = out.getvalue()
        self.assertIn('  NEW   lcs: x: TestOne\n        not ok - test 1\n          | not ok - test 1\n', text)
        # and it says so at once
        self.assertIn('FAIL  x: TestOne\n        not ok - test 1\nFAIL  x: TestTwo (in the baseline)\nPASS', text)
        self.assertIn('FIXED lcs: x: TestThree', text)
        # a failure in the baseline says why in a line; a new one has its
        # lines under NEW, and is not said twice
        self.assertIn('The failures in the baseline, each with its first line:\n'
                      '  KNOWN lcs: x: TestTwo: not ok - test 2\n', text)
        self.assertEqual(text.count('KNOWN '), 1)
        self.assertIn('### FAIL lcs: x: TestOne\n', log)
        self.assertIn('### FAIL lcs: x: TestTwo (in the baseline)', log)

    def run_some(self, *flags, count=3, deaf=False, **device):
        """(exit status, output, results, what was asked of the device) of
        run with flags (deaf: the app is in the language it was in)"""
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, at.TESTS_JSON), 'w') as f:
                json.dump(['x: TestOne', 'phone: TestTwo', 'phone: TestThree'], f)
            os.makedirs(os.path.join(tmp, 'out'))
            open(os.path.join(tmp, 'out', 'debug.apk'), 'wb').close()
            baseline = os.path.join(tmp, 'baseline.txt')
            with open(baseline, 'w') as f:
                f.write('lcs: x: TestOne\n')
            d, asked = FakeDevice(count, **device), []
            d.install = lambda apk: asked.append('install')

            def speak(language):
                asked.append('speak ' + language)
                if not deaf:
                    d.language = language.replace('-', '_')
            d.speak = speak
            d.listen = d.close = lambda: None
            real = at.run_tests

            def runs(device, count, timeout, restarts, report=None, **kw):
                return real(device, count, timeout, restarts, clock=d.clock, sleep=d.sleep, report=report, **kw)
            out, results = io.StringIO(), os.path.join(tmp, 'results.json')
            with mock.patch.object(at, 'Device', lambda adb, serial: d), \
                    mock.patch.object(at, 'adb_path', lambda sdk: '/adb'), \
                    mock.patch.object(at, 'run_tests', runs), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': '', 'GITHUB_ACTIONS': ''}), \
                    contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                status = at.main(['run', '--work', tmp, '--serial', 'emulator-5554', '--sdk', tmp, '--engine', 'beyond',
                                  '--baseline', baseline, '--results', results] + list(flags))
            found = None
            if os.path.exists(results):
                with open(results) as f:
                    found = json.load(f)['results']
        return status, out.getvalue(), found, asked + d.agains

    def test_some_of_the_tests_in_another_language(self):
        flags = ('--language', 'ar-EG', '--only', '^lcs: phone: ')
        status, out, results, asked = self.run_some(*flags)
        self.assertEqual((status, asked), (0, ['install', 'speak ar-EG', [2, 3]]))
        self.assertEqual(results, {'lcs: phone: TestTwo': 'pass', 'lcs: phone: TestThree': 'pass'})
        self.assertIn('3 tests, of which 2 are run\n', out)
        self.assertIn('\n2 tests with the beyond engine, the app in ar-EG in ', out)
        # (the entry of a test that did not run is no matter)
        self.assertNotIn('FIXED', out)
        status, out, results, _ = self.run_some(*flags, again_behaviour={3: 'fail'})
        self.assertEqual((status, results['lcs: phone: TestThree']), (1, 'fail'))
        self.assertIn('  NEW   lcs: phone: TestThree\n', out)
        # the whole of them, in the device's language, as before
        self.assertEqual(self.run_some()[2:], ({'lcs: x: TestOne': 'pass', 'lcs: phone: TestTwo': 'pass',
                                                'lcs: phone: TestThree': 'pass'}, ['install']))
        # never a run of nothing
        status, out, results, _ = self.run_some('--only', 'no such test')
        self.assertEqual((status, results), (2, None))
        self.assertIn('no test of the package matches --only no such test', out)
        for more in (('--language', 'ar-EG'), ('--only', 'phone')):
            with self.assertRaises(SystemExit):
                self.run_some('--update-baseline', *more)

    def test_an_app_that_is_in_another_language(self):
        # never a run that says it was in Arabic, and was not
        for language, said in (('en_US', 'en-US'), (None, 'it says nothing of it')):
            status, out, results, _ = self.run_some('--language', 'ar-EG', deaf=True, language=language)
            self.assertEqual((status, set(results.values())), (1, {'pass'}))
            self.assertIn('PROBLEM: the app does not say that it is in ar-EG: %s\n' % said, out)
        # and nobody asks it in a run that is in the device's own
        self.assertEqual(self.run_some(language=None)[0], 0)

    def test_the_app_is_given_a_language(self):
        d = at.Device('/adb', 'emulator-5554')
        asked = []

        def a(*cmd, said='Locales for %s for user 0 are [ar-EG]\n' % at.IDENTIFIER, timeout=180):
            asked.append(cmd)
            return 0, said if 'get-app-locales' in cmd else ''
        d.a = a
        with contextlib.redirect_stdout(io.StringIO()):
            d.speak('ar-EG')
        self.assertEqual(asked, [
            ('shell', 'cmd', 'locale', 'set-app-locales', at.IDENTIFIER, '--user', '0', '--locales', 'ar-EG'),
            ('shell', 'cmd', 'locale', 'get-app-locales', at.IDENTIFIER, '--user', '0')])
        # Android 12 and older have no such command, and a run says so
        d.a = lambda *cmd, **kw: a(*cmd, said='cmd: Can\'t find service: locale\n', **kw)
        with self.assertRaisesRegex(at.CheckError, 'the app is not in ar-EG on emulator-5554: cmd: Can'):
            d.speak('ar-EG')

    def test_what_a_new_failure_said_is_in_the_log(self):
        def said(text, **kw):
            return at.what_it_said(('x: TestOne', 'fail', text, [], []), **kw)
        self.assertEqual(said('ok - a\nok - b\n# 3 requests\nnot ok - c\n\nok - d\n'),
                         ['# 3 requests', 'not ok - c', 'ok - d'])
        self.assertEqual(said(''), [])
        self.assertEqual(said('ok - a\n'), [])
        self.assertEqual(said('\n'.join('# %d' % n for n in range(10)), lines=4),
                         ['# 0', '# 1', '... 6 lines ...', '# 8', '# 9'])
        self.assertEqual(said('# ' + 'x' * 20, limit=10), ['# xxxxx...'])

    def test_run_command_says_which_tests_are_not_run(self):
        # TestLeft is not in the package; TestRan is, though the baseline
        # leaves it out as well (a package made without the engine's name),
        # and its failure is no new one
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, at.TESTS_JSON), 'w') as f:
                json.dump(['x: TestOne', 'x: TestRan'], f)
            os.makedirs(os.path.join(tmp, 'out'))
            open(os.path.join(tmp, 'out', 'debug.apk'), 'wb').close()
            baseline = os.path.join(tmp, 'baseline.txt')
            with open(baseline, 'w') as f:
                f.write('- lcs: x: TestLeft  # writes past its memory\n- lcs: x: TestRan\n')
            d = FakeDevice(2, {2: 'fail'})
            d.install = lambda apk: None
            d.listen = d.close = lambda: None

            real = at.run_tests

            def runs(device, count, timeout, restarts, report=None, **kw):
                return real(device, count, timeout, restarts, clock=d.clock, sleep=d.sleep, report=report, **kw)
            out = io.StringIO()
            with mock.patch.object(at, 'Device', lambda adb, serial: d), \
                    mock.patch.object(at, 'adb_path', lambda sdk: '/adb'), \
                    mock.patch.object(at, 'run_tests', runs), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': os.path.join(tmp, 'summary.md'),
                                                 'GITHUB_ACTIONS': ''}), \
                    contextlib.redirect_stdout(out):
                status = at.main(['run', '--work', tmp, '--serial', 'emulator-5554', '--sdk', tmp,
                                  '--engine', '9.6.3', '--baseline', baseline])
            with open(os.path.join(tmp, 'android-tests-9.6.3.json')) as f:
                results = json.load(f)
            with open(os.path.join(tmp, 'summary.md')) as f:
                summary = f.read()
        self.assertEqual(status, 0)
        self.assertEqual(results['results'], {'lcs: x: TestOne': 'pass', 'lcs: x: TestRan': 'fail'})
        self.assertIn('Not run with this engine, as its baseline says: `x: TestLeft`.\n', summary)
        text = out.getvalue()
        self.assertIn('Failures: 1 in the baseline, 0 new\n', text)
        self.assertIn('Not run with this engine, as its baseline says: x: TestLeft\n', text)
        self.assertNotIn('NEW ', text)
        self.assertNotIn('FIXED ', text)

    def test_run_command_does_not_count_the_stops_the_baseline_lists(self):
        # its tests, "?" ones too, are the run's expected stops: with a
        # limit of none, three known crashes still leave the fourth test
        # to run
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, at.TESTS_JSON), 'w') as f:
                json.dump(['x: TestOne', 'x: TestTwo', 'x: TestThree', 'x: TestFour'], f)
            os.makedirs(os.path.join(tmp, 'out'))
            open(os.path.join(tmp, 'out', 'debug.apk'), 'wb').close()
            baseline = os.path.join(tmp, 'baseline.txt')
            with open(baseline, 'w') as f:
                f.write('lcs: x: TestOne  # crashes\nlcs: x: TestTwo\n? lcs: x: TestThree  # sometimes crashes\n')
            d = FakeDevice(4, {1: 'crash', 2: 'crash', 3: 'crash'})
            d.install = lambda apk: None
            d.listen = d.close = lambda: None
            real = at.run_tests
            seen = {}

            def runs(device, count, timeout, restarts, report=None, **kw):
                seen.update(kw)
                return real(device, count, timeout, restarts, clock=d.clock, sleep=d.sleep, report=report, **kw)
            out = io.StringIO()
            with mock.patch.object(at, 'Device', lambda adb, serial: d), \
                    mock.patch.object(at, 'adb_path', lambda sdk: '/adb'), \
                    mock.patch.object(at, 'run_tests', runs), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': '', 'GITHUB_ACTIONS': ''}), \
                    contextlib.redirect_stdout(out):
                status = at.main(['run', '--work', tmp, '--serial', 'emulator-5554', '--sdk', tmp,
                                  '--engine', '9.6.3', '--baseline', baseline, '--restarts', '0'])
            with open(os.path.join(tmp, 'android-tests-9.6.3.json')) as f:
                results = json.load(f)
        self.assertEqual(seen['expected'], {1, 2, 3})
        self.assertEqual(status, 0)
        self.assertEqual(results['results']['lcs: x: TestFour'], 'pass')
        self.assertIn('the app started 4 time(s)', out.getvalue())

    def test_the_first_line_of_a_failure(self):
        # the first failed assertion, with the diagnostic under it (what a
        # handler threw, for one)
        tap = 'ok - script compiles\nnot ok - run the test command\n# 720,0,0\n# 573,12,1\nnot ok - later'
        row = ('lcs: x: T', 'fail', tap, [], ['not ok - run the test command', 'not ok - later'])
        self.assertEqual(at.first_line(row), 'not ok - run the test command # 720,0,0')
        # no diagnostic under it: the assertion alone
        row = ('lcs: x: T', 'fail', 'not ok - one\nok - two', [], ['not ok - one'])
        self.assertEqual(at.first_line(row), 'not ok - one')
        # no output: what the harness says (it did not end, the app stopped)
        row = ('lcs: x: T', 'fail', '', ['the app stopped', 'F/libc: signal 11'], [])
        self.assertEqual(at.first_line(row), 'the app stopped')
        self.assertEqual(at.first_line(('lcs: x: T', 'fail', '', [], [])), '(it said nothing)')
        # one line, and not an endless one
        row = ('lcs: x: T', 'fail', '', ['a\tb   c ' + 'x' * 400], [])
        said = at.first_line(row)
        self.assertTrue(said.startswith('a b c xxx'))
        self.assertEqual(len(said), 300)
        self.assertTrue(said.endswith('...'))


    def test_run_command_says_what_was_run_again(self):
        with tempfile.TemporaryDirectory() as tmp:
            with open(os.path.join(tmp, at.TESTS_JSON), 'w') as f:
                json.dump(['x: TestOne', 'x: TestTwo', 'x: TestThree'], f)
            os.makedirs(os.path.join(tmp, 'out'))
            open(os.path.join(tmp, 'out', 'debug.apk'), 'wb').close()
            baseline = os.path.join(tmp, 'baseline.txt')
            open(baseline, 'w').close()
            d = FakeDevice(3, lose={1: {2: 'after-begin'}})
            d.dropped_lines = ['I/liblog  (    0): 12', 'I/liblog  ( 4321): 7']
            d.install = lambda apk: None
            d.listen = d.close = lambda: None
            real = at.run_tests
            seen = {}

            def runs(device, count, timeout, restarts, report=None, **kw):
                seen.update(kw)
                return real(device, count, timeout, restarts, clock=d.clock, sleep=d.sleep, report=report, **kw)
            out = io.StringIO()
            summary = os.path.join(tmp, 'summary.md')
            with mock.patch.object(at, 'Device', lambda adb, serial: d), \
                    mock.patch.object(at, 'adb_path', lambda sdk: '/adb'), \
                    mock.patch.object(at, 'run_tests', runs), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': summary, 'GITHUB_ACTIONS': ''}), \
                    contextlib.redirect_stdout(out):
                status = at.main(['run', '--work', tmp, '--serial', 'emulator-5554', '--sdk', tmp,
                                  '--engine', 'beyond', '--baseline', baseline, '--again-check'])
            log = open(os.path.join(tmp, 'android-tests-beyond.log')).read()
            md = open(summary).read()
        self.assertEqual(status, 0)
        self.assertEqual(seen, {'again_starts': at.AGAIN_STARTS, 'again_check': True, 'expected': set(), 'only': None})
        self.assertEqual(d.agains, [[2]])
        text = out.getvalue()
        self.assertIn('  AGAIN lcs: x: TestTwo: pass', text)
        self.assertIn("The device's log on the lines it dropped: I/liblog  (    0): 12\n", text)
        # those of the app's process are marked
        self.assertIn("The device's log on the lines it dropped: I/liblog  ( 4321): 7 (the app)\n", text)
        self.assertIn('  I/liblog  ( 4321): 7 (the app)\n', log)
        self.assertIn("Run again (the device's log lost their lines): x: TestTwo\n", log)
        self.assertIn('I/liblog', log)
        self.assertIn('lcs: x: TestTwo: pass', md)


class RealDevice(unittest.TestCase):

    def test_listen_clears_the_events_buffer_too(self):
        # so that liblog's counts of the lines it dropped are this run's
        calls = []

        class Proc:
            stdout = []

            def kill(self):
                pass
        device = at.Device('/adb', 'emulator-5554')
        with mock.patch.object(at, 'run', lambda cmd, timeout=None: calls.append(cmd) or (0, '')), \
                mock.patch.object(at.subprocess, 'Popen', lambda *a, **k: Proc()):
            device.listen()
        self.assertIn(['/adb', '-s', 'emulator-5554', 'logcat', '-c'], calls)
        self.assertIn(['/adb', '-s', 'emulator-5554', 'logcat', '-b', 'events', '-c'], calls)

    def test_the_lines_of_the_apps_process_are_marked(self):
        self.assertEqual(at.mark_app(['I/liblog  (  115): 18', 'I/liblog  ( 9870): 19', '(no entries)'],
                                     {'9870', '9871'}),
                         ['I/liblog  (  115): 18', 'I/liblog  ( 9870): 19 (the app)', '(no entries)'])


class Prepare(unittest.TestCase):

    def make_ide(self, tmp, extensions=('com.livecode.library.json',), toolchain=False):
        ide = os.path.join(tmp, 'ide')
        for name in extensions:
            os.makedirs(os.path.join(ide, 'Extensions', name, 'resources'))
            with open(os.path.join(ide, 'Extensions', name, 'module.lcm'), 'wb') as f:
                f.write(b'lcm')
            with open(os.path.join(ide, 'Extensions', name, 'resources', 'r.txt'), 'w') as f:
                f.write('r')
        if toolchain:
            os.makedirs(os.path.join(ide, 'Toolchain', 'modules', 'lci'))
            open(os.path.join(ide, 'Toolchain', 'lc-compile'), 'w').close()
        return ide

    def make_repo(self, tmp):
        repo = os.path.join(tmp, 'repo')
        os.makedirs(os.path.join(repo, 'tests', 'lcs', 'core'))
        os.makedirs(os.path.join(repo, 'engine', 'src'))
        os.makedirs(os.path.join(repo, 'ide', 'Toolset', 'libraries'))
        for name in at.ERROR_FILES:
            with open(os.path.join(repo, *name.split('/')), 'w') as f:
                f.write('// errors\n')
        with open(os.path.join(repo, 'tests', '_testlib.livecodescript'), 'w') as f:
            f.write('script "_testlib"\n')
        with open(os.path.join(repo, 'tests', 'lcs', 'core', 'one.livecodescript'), 'w') as f:
            f.write('script "one"\non TestSetup\nend TestSetup\non TestOne\n'
                    '   TestLoadExtension "com.livecode.library.json"\n'
                    '   get TestGetIDERepositoryPath() & "/Toolset/libraries/lib a.livecodescript"\n'
                    'end TestOne\non TestTwo\nend TestTwo\n')
        with open(os.path.join(repo, 'ide', 'Toolset', 'libraries', 'lib a.livecodescript'), 'w') as f:
            f.write('script "lib a"\n')
        return repo

    def test_prepare(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo, ide = self.make_repo(tmp), self.make_ide(tmp)
            work = os.path.join(tmp, 'work')
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(at.main(['prepare', '--work', work, '--ide', ide, '--repo', repo]), 0)
            files = open(os.path.join(work, 'oxt-tests', 'files.txt')).read().splitlines()
            listing = open(os.path.join(work, 'oxt-tests', 'android-tests.txt')).read()
            tests = json.load(open(os.path.join(work, at.TESTS_JSON)))
            self.assertTrue(os.path.isfile(os.path.join(work, at.SCRIPT_NAME)))
            self.assertTrue(os.path.isfile(os.path.join(
                work, 'packaged_extensions', 'com.livecode.library.json', 'module.lcm')))
            self.assertTrue(os.path.isfile(os.path.join(
                work, 'packaged_extensions', 'com.livecode.library.json', 'resources', 'r.txt')))
            # every file listed is there, in oxt-tests
            for name in files:
                self.assertTrue(os.path.isfile(os.path.join(work, 'oxt-tests', *name.split('/'))), name)
        self.assertEqual(listing, 'tests/lcs/core/one.livecodescript\tTestOne\n'
                                  'tests/lcs/core/one.livecodescript\tTestTwo\n')
        self.assertEqual(tests, ['core/one: TestOne', 'core/one: TestTwo'])
        self.assertIn('tests/_testlib.livecodescript', files)
        self.assertIn('engine/src/executionerrors.h', files)
        self.assertIn('ide/Toolset/libraries/lib a.livecodescript', files)
        self.assertEqual(files[-1], 'android-tests.txt')
        self.assertNotIn('files.txt', files)

    def test_a_font_file_is_not_copied(self):
        # the Android builder moves a copied font into assets/fonts/, where
        # the runner does not look: the app stopped on it before any test. One
        # in tests/ goes into the package, as a font of the app
        with tempfile.TemporaryDirectory() as tmp:
            repo, ide = self.make_repo(tmp), self.make_ide(tmp)
            os.makedirs(os.path.join(repo, 'engine', 'rsrc', 'fonts'))
            for name in ('A.ttf', 'B.otf', 'C.ttc', 'D.txt'):
                with open(os.path.join(repo, 'engine', 'rsrc', 'fonts', name), 'w') as f:
                    f.write('x')
            with open(os.path.join(repo, 'tests', 'lcs', 'core', 'fonts.livecodescript'), 'w') as f:
                f.write('script "fonts"\non TestFonts\n' + ''.join(
                    '   get TestGetEngineRepositoryPath() & "/engine/rsrc/fonts/%s"\n' % n
                    for n in ('A.ttf', 'B.otf', 'C.ttc', 'D.txt')) + 'end TestFonts\n')
            os.makedirs(os.path.join(repo, 'tests', 'lcs-input-files', 'fonts'))
            for name in ('E.ttf', 'F.py'):
                with open(os.path.join(repo, 'tests', 'lcs-input-files', 'fonts', name), 'w') as f:
                    f.write('x')
            work = os.path.join(tmp, 'work')
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(at.main(['prepare', '--work', work, '--ide', ide, '--repo', repo]), 0)
            files = open(os.path.join(work, 'oxt-tests', 'files.txt')).read().splitlines()
            copied = os.listdir(os.path.join(work, 'oxt-tests', 'tests', 'lcs-input-files', 'fonts'))
        self.assertIn('engine/rsrc/fonts/D.txt', files)
        for name in ('A.ttf', 'B.otf', 'C.ttc'):
            self.assertNotIn('engine/rsrc/fonts/' + name, files)
        self.assertEqual(sorted(copied), ['E.ttf', 'F.py'])
        self.assertIn('tests/lcs-input-files/fonts/F.py', files)
        self.assertNotIn('tests/lcs-input-files/fonts/E.ttf', files)

    def test_the_font_test_is_the_builders(self):
        # the builder's own test, which the check follows
        source = open(os.path.join(at.REPO,
                                   'ide-support', 'revsblibrary.livecodescript'), encoding='utf-8').read()
        self.assertIn('return (pFile ends with ".ttf" or pFile ends with ".ttc" or pFile ends with ".otf")', source)

    def test_an_extension_the_ide_lacks(self):
        # said, and the tests that load it fail on the device
        with tempfile.TemporaryDirectory() as tmp:
            repo, ide = self.make_repo(tmp), self.make_ide(tmp, extensions=())
            work = os.path.join(tmp, 'w')
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(at.main(['prepare', '--work', work, '--ide', ide, '--repo', repo]), 0)
            self.assertFalse(os.path.exists(os.path.join(work, 'packaged_extensions', 'com.livecode.library.json')))
        self.assertIn('NOTE: the tests load extensions that the IDE does not have', out.getvalue())
        self.assertIn('com.livecode.library.json', out.getvalue())

    def test_the_filter(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo, ide = self.make_repo(tmp), self.make_ide(tmp)
            work = os.path.join(tmp, 'work')
            with contextlib.redirect_stdout(io.StringIO()):
                at.main(['prepare', '--work', work, '--ide', ide, '--repo', repo, '--filter', 'TestTwo'])
            self.assertEqual(json.load(open(os.path.join(work, at.TESTS_JSON))), ['core/one: TestTwo'])

    def test_the_tests_an_engine_is_not_run_with(self):
        # left out of the package that will have that engine, and said, with
        # why; every other test, and every file, is there as before
        with tempfile.TemporaryDirectory() as tmp:
            repo, ide = self.make_repo(tmp), self.make_ide(tmp)
            baseline = os.path.join(tmp, 'baseline-%s.txt')
            with open(baseline % '9.6.3', 'w') as f:
                f.write('lcs: core/one: TestTwo  # fails\n- lcs: core/one: TestOne  # writes past its memory\n')
            with open(baseline % 'beyond', 'w') as f:
                f.write('? lcs: core/one: TestOne\n')
            files, listings, tests, said = {}, {}, {}, {}
            for engine in (None, '9.6.3', 'beyond'):
                work = os.path.join(tmp, 'work-%s' % engine)
                out = io.StringIO()
                with contextlib.redirect_stdout(out), \
                        mock.patch.object(at, 'baseline_path', lambda name: baseline % name):
                    self.assertEqual(at.main(['prepare', '--work', work, '--ide', ide, '--repo', repo] +
                                             (['--engine', engine] if engine else [])), 0)
                with open(os.path.join(work, 'oxt-tests', 'files.txt')) as f:
                    files[engine] = f.read()
                with open(os.path.join(work, 'oxt-tests', 'android-tests.txt')) as f:
                    listings[engine] = f.read()
                with open(os.path.join(work, at.TESTS_JSON)) as f:
                    tests[engine] = json.load(f)
                said[engine] = out.getvalue()
            with contextlib.redirect_stdout(io.StringIO()), \
                    mock.patch.object(at, 'baseline_path', lambda name: baseline % name), \
                    mock.patch.dict(os.environ, {'GITHUB_STEP_SUMMARY': '', 'GITHUB_ACTIONS': ''}):
                # no test is left
                self.assertEqual(at.main(['prepare', '--work', os.path.join(tmp, 'none'), '--ide', ide, '--repo', repo,
                                          '--engine', '9.6.3', '--filter', 'TestOne']), 2)
        self.assertEqual(tests['9.6.3'], ['core/one: TestTwo'])
        self.assertEqual(listings['9.6.3'], 'tests/lcs/core/one.livecodescript\tTestTwo\n')
        self.assertIn('Left out with the 9.6.3 engine: core/one: TestOne  # writes past its memory\n', said['9.6.3'])
        self.assertIn('Prepared 1 tests in ', said['9.6.3'])
        self.assertEqual(files['9.6.3'], files[None])
        for engine in (None, 'beyond'):
            self.assertEqual(tests[engine], ['core/one: TestOne', 'core/one: TestTwo'])
            self.assertNotIn('Left out', said[engine])

    def test_find_ide_tools(self):
        with tempfile.TemporaryDirectory() as tmp:
            ide = self.make_ide(tmp, toolchain=True)
            found = at.find_ide_tools(ide)
            self.assertEqual(found['lc-compile'], os.path.join(ide, 'Toolchain', 'lc-compile'))
            self.assertEqual(found['modules'], os.path.join(ide, 'Toolchain', 'modules', 'lci'))
            self.assertEqual(found['extensions'], os.path.join(ide, 'Extensions'))
            self.assertEqual(at.find_ide_tools(os.path.join(tmp, 'nothing')),
                             {'lc-compile': None, 'modules': None, 'extensions': None})

    def test_the_tests_of_the_checkout(self):
        # the checkout's own tests: each listed once, and every file
        # files.txt names copied, with no IDE (no extensions)
        with tempfile.TemporaryDirectory() as tmp:
            work = os.path.join(tmp, 'work')
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(at.main(['prepare', '--work', work, '--ide', tmp]), 0)
            files = open(os.path.join(work, 'oxt-tests', 'files.txt')).read().splitlines()
            tests = json.load(open(os.path.join(work, at.TESTS_JSON)))
            for name in files:
                self.assertTrue(os.path.isfile(os.path.join(work, 'oxt-tests', *name.split('/'))), name)
        self.assertEqual(len(tests), len(set(tests)))
        self.assertGreater(len(tests), 1000)
        self.assertIn('tests/_testrunnerbehavior.livecodescript', files)
        self.assertIn('tests/_testlib.livecodescript', files)
        self.assertIn('tests/_inputlib.livecodescript', files)


class Standalone(unittest.TestCase):
    """The tests' standalone, as android-check.livecodescript makes it, and
    its script."""

    @classmethod
    def setUpClass(cls):
        cls.check = read('tools', 'ci', 'android-check.livecodescript')
        cls.runner = read('tools', 'ci', 'android-tests.livecodescript')

    def constant(self, name):
        m = re.search(r'(?m)^constant %s = "([^"]*)"' % name, self.check)
        self.assertTrue(m, name)
        return m.group(1)

    def test_names_agree(self):
        self.assertEqual(self.constant('kTestsScript'), at.SCRIPT_NAME)
        self.assertEqual(self.constant('kTestsFiles').split(','), [at.TESTS_FOLDER, at.EXTENSIONS_FOLDER])
        self.assertEqual(self.constant('kTestsIdentifier'), at.IDENTIFIER)
        self.assertEqual(android_check.PROBES['tests'], 'StandaloneTestRunnerMainstack.livecode')
        self.assertIn('return "StandaloneTestRunnerMainstack"', self.check)
        self.assertEqual(os.path.basename(at.RUNNER_SCRIPT), at.SCRIPT_NAME)
        # the stack's name tells the test library that it runs in a
        # standalone
        self.assertIn('"StandaloneTestRunnerMainstack" is among the lines of the mainstacks',
                      read('tests', '_testlib.livecodescript'))

    def test_the_build_settings(self):
        block = self.check[self.check.index('if probeName() is "StandaloneTestRunnerMainstack" then\n'
                                            '      put kTestsIdentifier'):]
        block = block[:block.index('\n   end if\n')]
        self.assertIn('["android,application permissions"]["INTERNET"]', block)
        # and the network's state, without which Android gives the
        # dnsServers nothing (core/network's tests)
        self.assertIn('put true into tSettings["android,application permissions"]["ACCESS_NETWORK_STATE"]', block)
        self.assertIn('put kTestsFiles into tSettings["files"]', block)
        # plain http (to the tests' own servers on 127.0.0.1)
        self.assertIn('put true into tSettings["android,allow http"]', block)
        # (and besides for the network probe alone: test_android_check.py)
        self.assertEqual(self.check.count('tSettings["android,allow http"]'), 2)
        network = self.check[self.check.index('   -- the network probe\'s permissions, and plain http'):]
        self.assertIn('put true into tSettings["android,allow http"]', network[:network.index('\n   end if\n')])
        # the security library, as Standalone Settings' "SSL & Encryption"
        # gives it, added once to whatever libraries the stack had
        self.assertIn('if "SSL & Encryption" is not among the lines of tSettings["scriptLibraries"] then', block)
        self.assertIn('put "SSL & Encryption" into tSettings["scriptLibraries"]', block)
        self.assertIn('put return & "SSL & Encryption" after tSettings["scriptLibraries"]', block)
        self.assertEqual(self.check.count('"SSL & Encryption"'), 3)
        # and the PDF printer, for the tests that print to a PDF: of
        # OXT-Beyond's engine alone, as 9.6.3's stops the app in them
        self.assertIn('if $OXT_ANDROID_ENGINE is "beyond" then\n'
                      '         put true into tSettings["pdfPrinter"]\n      end if', block)
        self.assertEqual(self.check.count('tSettings["pdfPrinter"]'), 1)

    def test_allow_http_puts_cleartext_traffic_in_the_manifest(self):
        # the builder writes android:usesCleartextTraffic for "android,allow
        # http" when the app may use the network (the tests' INTERNET)
        builder = read('ide-support', 'revsaveasandroidstandalone.livecodescript')
        block = builder[builder.index('// Allow http connections'):
                        builder.index('replace "${ALLOW_HTTP_CONNECTIONS}" with tAllowHttpConnections in tManifest')]
        self.assertIn('if the keys of pSettings["android,application permissions"] contains "Internet" then', block)
        self.assertIn('if pSettings["android,allow http"] and tHasInternetPermission then', block)
        self.assertIn('put "android:usesCleartextTraffic=" & quote & "true" & quote into tAllowHttpConnections', block)

    def test_ssl_and_encryption_puts_the_security_library_in_the_package(self):
        # the chain the build settings rely on: the builder converts the
        # inclusion to "android,include revsecurity" (revsblibrary's
        # oxtSBInclusionToMobileKey through oxtSBConvertSettingsForPlatform),
        # which copies librevsecurity.so into the package; "Internet" is the
        # only library the Android builder takes out as built in
        sb = read('ide-support', 'revsblibrary.livecodescript')
        key = sb[sb.index('function oxtSBInclusionToMobileKey'):sb.index('end oxtSBInclusionToMobileKey')]
        self.assertIn('case "SSL & Encryption"\n         put "revsecurity" into tToInclude', key)
        self.assertIn('return pPlatform & ",include" && tToInclude', key)
        convert = sb[sb.index('command oxtSBConvertSettingsForPlatform'):sb.index('end oxtSBConvertSettingsForPlatform')]
        self.assertIn('repeat for each line tLine in xSettings["scriptLibraries"]', convert)
        self.assertIn('oxtSBInclusionToMobileKey(tLine, "external", pPlatform)', convert)
        builtin = sb[sb.index('private command __InitialiseBuiltInInclusions'):
                     sb.index('end __InitialiseBuiltInInclusions')]
        self.assertEqual(re.findall(r'oxtSBAddBuiltInInclusion "android", "scriptLibraries", "([^"]+)"', builtin),
                         ['Internet'])
        builder = read('ide-support', 'revsaveasandroidstandalone.livecodescript')
        self.assertIn('if pSettings["android,include revsecurity"] then', builder)
        self.assertLess(builder.index('oxtSBConvertSettingsForPlatform pSettings, "android"'),
                        builder.index('if pSettings["android,include revsecurity"] then'))

    def test_pdf_printer_puts_the_external_in_the_package(self):
        # as above: the builder converts the inclusion to "android,include
        # revpdfprinter", which copies librevpdfprinter.so into the package
        sb = read('ide-support', 'revsblibrary.livecodescript')
        key = sb[sb.index('function oxtSBInclusionToMobileKey'):sb.index('end oxtSBInclusionToMobileKey')]
        self.assertIn('case "pdfPrinter"\n         put "revpdfprinter" into tToInclude', key)
        convert = sb[sb.index('command oxtSBConvertSettingsForPlatform'):sb.index('end oxtSBConvertSettingsForPlatform')]
        self.assertIn('if xSettings["pdfPrinter"] then\n'
                      '      put "true" into xSettings[oxtSBInclusionToMobileKey("pdfPrinter", "", pPlatform)]', convert)
        builder = read('ide-support', 'revsaveasandroidstandalone.livecodescript')
        externals = re.search(r'(?m)^constant kAndroidExternals = "([^"]*)"', builder).group(1)
        self.assertIn('revpdfprinter', externals.split())

    def test_the_runner_says_what_the_check_reads(self):
        said = re.findall(r'androidSay "([A-Z]+)"', self.runner)
        self.assertEqual(set(said), {'COUNT', 'LANGUAGE', 'RESUME', 'AGAIN', 'BEGIN', 'TAP', 'DONE', 'END', 'ERROR'})
        self.assertIn('constant kPrefix = "OXTTESTS"', self.runner)
        # QUIT from its backscript
        self.assertIn('kPrefix && "QUIT "', self.runner)
        self.assertIn('androidSay "TAP" && sIndex && tPlace && tLine', self.runner)
        # and how many lines of output, with its DONE
        self.assertIn('androidSay "DONE" && sIndex && tPlace', self.runner)
        # a put with no container: the engine's log line on Android
        self.assertIn('put kPrefix && pLine\n', self.runner)
        self.assertIn('constant kFolder = "%s"' % at.TESTS_FOLDER, self.runner)
        self.assertIn('android-tests.txt', self.runner)
        self.assertIn('files.txt', self.runner)

    def test_the_runner_says_the_language_it_is_in(self):
        # at each start, before any test
        start = self.runner[self.runner.index('on androidTestsStart'):self.runner.index('end androidTestsStart')]
        self.assertIn('androidSay "LANGUAGE" && mobileCurrentLocale()\n', start)
        self.assertLess(start.index('"LANGUAGE"'), start.index('androidAgainLines()'))

    def test_the_runner_runs_only_in_the_app(self):
        block = self.runner[self.runner.index('on openStack'):self.runner.index('end openStack')]
        self.assertIn('the environment is not "mobile"', block)

    def test_the_runner_resumes_after_the_last_test_begun(self):
        start = self.runner[self.runner.index('on androidTestsStart'):self.runner.index('end androidTestsStart')]
        self.assertIn('androidSay "RESUME" && tLast', start)
        self.assertIn('put tLast + 1 into sIndex', start)
        step = self.runner[self.runner.index('on androidTestsNext'):self.runner.index('end androidTestsNext')]
        # the progress is written before the test begins
        self.assertLess(step.index('kProgressFile'), step.index('androidSay "BEGIN"'))
        self.assertLess(step.index('androidSay "BEGIN"'), step.index('TestRunnerInvokeTestCommand'))

    def test_the_runner_runs_again_the_tests_it_is_given(self):
        # the launch's extra that run gives it, read with
        # mobileGetLaunchData(), which LiveCode 9.6.3's engine has too
        self.assertIn('constant kAgainExtra = "%s"' % at.AGAIN_EXTRA, self.runner)
        self.assertIn('constant kAgainNone = "%s"' % at.AGAIN_NONE, self.runner)
        lines = self.runner[self.runner.index('private function androidAgainLines'):
                            self.runner.index('end androidAgainLines')]
        self.assertIn('mobileGetLaunchData()', lines)
        self.assertIn('tData["extras"][kAgainExtra]', lines)
        start = self.runner[self.runner.index('on androidTestsStart'):self.runner.index('end androidTestsStart')]
        # it says so before any test, and does not resume then
        self.assertLess(start.index('androidSay "COUNT"'), start.index('androidAgainLines()'))
        self.assertLess(start.index('androidSay "AGAIN" && tAgain'), start.index('kProgressFile'))
        self.assertIn('exit androidTestsStart', start[start.index('androidSay "AGAIN"'):start.index('kProgressFile')])
        step = self.runner[self.runner.index('on androidTestsNext'):self.runner.index('end androidTestsNext')]
        self.assertIn('put item 1 of sAgain into sIndex', step)
        # the item delimiter is still the comma there
        self.assertLess(step.index('item 1 of sAgain'), step.index('set the itemDelimiter to tab'))
        self.assertIn('if sAgainMode is not true then\n      add 1 to sIndex', step)
        self.assertEqual(step.count('androidSay "END"'), 2)

    def test_the_runner_paces_what_it_says(self):
        # liblog drops a line when logd's socket is full, and the lines at
        # the end of a burst are the ones lost (a test's DONE, the run's
        # END): the runner says at most kPaceLines in kPaceMilliseconds,
        # every line through androidSay, which waits out the rest
        self.assertIn('constant kPaceLines = 50\nconstant kPaceMilliseconds = 50\n', self.runner)
        say = re.search(r'(?ms)^private command androidSay pLine\n(.*?)^end androidSay', self.runner).group(1)
        self.assertEqual(say, '   local tLeft\n'
                              '   put kPrefix && pLine\n'
                              '   if sPaceSince is empty then\n'
                              '      put the milliseconds into sPaceSince\n'
                              '      put 0 into sPaceCount\n'
                              '   end if\n'
                              '   add 1 to sPaceCount\n'
                              '   if sPaceCount >= kPaceLines then\n'
                              '      put kPaceMilliseconds - (the milliseconds - sPaceSince) into tLeft\n'
                              '      if tLeft > 0 then\n'
                              '         wait tLeft milliseconds\n'
                              '      end if\n'
                              '      put 0 into sPaceCount\n'
                              '      put the milliseconds into sPaceSince\n'
                              '   end if\n')
        self.assertIn('local sPaceCount\nlocal sPaceSince\n', self.runner)
        # no line of the run goes to the log past it: the one other put of
        # the prefix is the quit backscript's, a line a test
        code = re.sub(r'(?m)^\s*--.*$', '', self.runner)
        self.assertEqual(len(re.findall(r'(?m)^\s*put kPrefix\b', code)), 1)
        self.assertEqual(code.count('kPrefix'), 3)
        self.assertIn('"   put" && quote & kPrefix && "QUIT " & quote & " & the uIndex of me"', code)
        # and the wait is a plain one: no message (a test's, or the next
        # test's start) runs inside a line of the run
        self.assertNotIn('with messages', say)

    def test_the_scripts_declare_their_variables(self):
        # every t* variable a handler uses is declared in it (a script set by
        # the IDE may be compiled with explicit variables)
        for text in (self.runner,):
            for m in re.finditer(r'(?ms)^(?:private )?(?:on|command|function) (\w+)(.*?)^end \1', text):
                body = m.group(2)
                declared = set()
                for d in re.findall(r'(?m)^\s*local ([^\n]+)', body):
                    declared.update(x.strip() for x in d.split(','))
                params = set(x.strip() for x in body.split('\n', 1)[0].split(',') if x.strip())
                used = set(re.findall(r'\bt[A-Z]\w*', body))
                self.assertFalse(used - declared - params, '%s: %s' % (m.group(1), used - declared - params))


class TestLibrary(unittest.TestCase):
    """What the test library (tests/_testlib.livecodescript) says an Android
    standalone cannot do, so that a test needing it skips there instead of
    failing (an Android engine's shell() always fails:
    OXTAndroidSystem::Shell)."""

    @classmethod
    def setUpClass(cls):
        cls.lib = read('tests', '_testlib.livecodescript')

    def test_android_has_no_shell(self):
        self.assertIn('bool OXTAndroidSystem::Shell(OXTStringRef filename, OXTDataRef& r_data, int& r_retcode)\n'
                      '{\n\treturn false;\n}', read('engine', 'src', 'mblandroidprocess.cpp'))

    def test_run_stack_skips_before_it_runs_a_shell(self):
        body = self.lib[self.lib.index('command TestRunStack'):self.lib.index('end TestRunStack')]
        android = body.index('if the platform is "android" then\n'
                             '\t\tthrow "SKIP test runs a stack in another engine, which an Android app cannot start"')
        self.assertLess(android, body.index('put shell(tCommand) into tOutput'))
        # the browser's skip is still there, first
        self.assertLess(body.index('if the platform is "HTML5" then'), android)

    def test_the_shell_requirement(self):
        body = self.lib[self.lib.index('private function __MeetsRequirements'):
                        self.lib.index('end __MeetsRequirements')]
        shell = body[body.index('      case "shell"\n'):]
        self.assertTrue(shell.startswith('      case "shell"\n'
                                         '         return the platform is not among the items of "HTML5,android"\n'))
        # sockets: still everywhere but a browser (Android has them)
        sockets = body[body.index('      case "sockets"\n'):]
        self.assertTrue(sockets.startswith('      case "sockets"\n         return the platform is not "HTML5"\n'))

    def test_the_externals_of_a_standalone(self):
        # of all the externals only the PDF printer, and that on Android
        # alone, where the tests' app has it with OXT-Beyond's engine (the
        # build settings above), whose version says so
        body = self.lib[self.lib.index('private function __MeetsRequirements'):
                        self.lib.index('end __MeetsRequirements')]
        external = body[body.index('      case "external"\n'):]
        self.assertRegex(external, r'(?s)^      case "external"\n[^\n]*\n         if TestIsInStandalone\(\) then\n'
                                   r'(?:            --[^\n]*\n)*'
                                   r'            return the platform is "android" and pOptions is "revpdfprinter" \\\n'
                                   r'                  and the version contains "Beyond"\n'
                                   r'         end if\n')
        self.assertRegex(read('version'), r'(?m)^BUILD_SHORT_VERSION = \S*Beyond')
        # so the tests of a PDF run there
        printing = read('tests', 'lcs', 'core', 'printing', 'printing.livecodescript')
        self.assertGreater(printing.count('TestSkipIfNot "external", "revpdfprinter"'), 5)

    def test_the_tests_that_need_a_shell_say_so(self):
        # the tests the first emulator run failed with error 539 each reach
        # shell() only through TestRunStack or after TestSkipIfNot "shell"
        for path, handler in (('core/debugging/log', 'TestLog'),
                              ('core/engine/commandargs', 'TestCommandName'),
                              ('core/engine/engine', 'TestUngroupAndQuit')):
            text = read('tests', 'lcs', path + '.livecodescript')
            body = re.search(r'(?ms)^on %s\b(.*?)^end %s\b' % (handler, handler), text).group(1)
            # (this one has it in a handler that it shares with another test)
            for shared in re.findall(r'(?m)^\s*(_\w+) ', body):
                body += re.search(r'(?ms)^private command %s\b(.*?)^end %s\b' % (shared, shared), text).group(1)
            self.assertIn('TestRunStack', body, handler)
            self.assertNotIn('shell(', body, handler)
        build = read('tests', 'lcs', 'xtalkassistant', 'build.livecodescript')
        for handler in ('TestCheckpointBringsAStackBack', 'TestCleanupLeavesNothing', 'TestRunOnTheStackCanBeUndone'):
            body = re.search(r'(?ms)^on %s\b(.*?)^end %s\b' % (handler, handler), build).group(1)
            self.assertIn('TestSkipIfNot "shell"', body, handler)

    def test_the_mcp_bridges_tests_need_a_shell(self):
        # the bridge's server, which every one of its tests starts, makes
        # its token's file the user's alone through a shell, off Windows:
        # error 539 in each of the 41 on Android once the security library
        # was there. They skip where there is no shell, in the TestSetup
        tools = read('ide', 'Extensions', 'org.openxtalk.plugin.mcpbridge', 'mcpbridge-tools.livecodescript')
        only = re.search(r'(?ms)^private command mcbOwnerOnly pPath, pMode\n(.*?)^end mcbOwnerOnly', tools).group(1)
        self.assertEqual(only, '   if the platform is not "Win32" then\n'
                               '      get shell("chmod" && pMode && quote & pPath & quote)\n'
                               '   end if\n')
        write = re.search(r'(?ms)^(?:private )?(?:command|function) mcbWriteInfoFile\b(.*?)^end mcbWriteInfoFile', tools).group(1)
        self.assertIn('mcbOwnerOnly sInfoFile, "600"', write)
        test = read('tests', 'lcs', 'mcpbridge', 'tools.livecodescript')
        setup = re.search(r'(?ms)^on TestSetup\n(.*?)^end TestSetup', test).group(1)
        self.assertLess(setup.index('TestSkipIfNot "sockets"'), setup.index('TestSkipIfNot "shell"'))
        self.assertLess(setup.index('TestSkipIfNot "shell"'), setup.index('start using stack'))
        # and none is in a baseline any more, nor a comment about a lack
        # of the bench that is no more
        for engine in at.ENGINES:
            with open(at.baseline_path(engine), encoding='utf-8') as f:
                text = f.read()
            self.assertNotIn('mcpbridge', text, engine)
            self.assertNotIn('error 720', text, engine)
            self.assertNotIn('error 539', text, engine)

    def test_the_peer_address_test_says_what_it_compared(self):
        text = read('tests', 'lcs', 'core', 'network', 'network.livecodescript')
        body = re.search(r'(?ms)^on TestPeerAddress\b(.*?)^end TestPeerAddress', text).group(1)
        said = body.index('TestDiagnostic "the peeraddress:" && it & "; hostnametoaddress:" && tAddresses')
        # after the assertion (the diagnostic under it is the line the
        # run's log gives for a failure in the baseline), before the exit
        self.assertLess(body.index('TestAssert "peeraddress", it is among the lines of hostnametoaddress(tSock)'), said)
        self.assertLess(said, body.rindex('exit TestPeerAddress'))
        self.assertIn('replace return with comma in tAddresses', body)

    def test_the_peer_address_test_skips_on_mobile(self):
        # the peerAddress is desktop and server only, and answers empty on
        # Android and iOS: the test skips there before it opens a socket
        text = read('tests', 'lcs', 'core', 'network', 'network.livecodescript')
        body = re.search(r'(?ms)^on TestPeerAddress\b(.*?)^end TestPeerAddress', text).group(1)
        skip = body.index('TestSkip "peeraddress", "the peerAddress is desktop and server only"')
        self.assertLess(body.index('if the platform is among the items of "android,iphone" then'), skip)
        self.assertLess(skip, body.index('open socket tSock'))

    def test_the_peer_address_is_empty_on_mobile_is_tested(self):
        text = read('tests', 'lcs', 'core', 'network', 'network.livecodescript')
        body = re.search(r'(?ms)^on TestPeerAddressIsEmptyOnMobile\b(.*?)^end TestPeerAddressIsEmptyOnMobile',
                         text).group(1)
        # skips off Android and iOS, before a socket is opened
        self.assertLess(body.index('if the platform is not among the items of "android,iphone" then'),
                        body.index('open socket tSock'))
        # an open socket's and no socket's peerAddress are both empty, each
        # read after a variable was given a value (what the uninitialized
        # answer handed on with OXT-Beyond's engine was such a value)
        self.assertIn('TestAssert "the peerAddress of an open socket is empty on mobile", tAddress is empty', body)
        self.assertLess(body.index('put 200 into tTimeout'),
                        body.index('put peerAddress("no such socket") into tAddress'))
        self.assertIn('TestAssert "the peerAddress of no socket is empty on mobile", tAddress is empty', body)

    def test_no_baseline_holds_the_peer_address_tests(self):
        # but 9.6.3's, whose engine stops the app at the empty answer's
        # test (it reads the unset answer, as this tree's did before the
        # fix): a crash that stays in a stack built with 9.6.3
        names = {}
        for engine in ('9.6.3', 'beyond'):
            text = read('tools', 'ci', 'android-tests-baseline-%s.txt' % engine)
            names[engine] = re.findall(r'(?m)^(?:\? )?lcs: core/network/network: (TestPeerAddress\w*)', text)
            self.assertNotIn('TestPeerAddress', re.sub(r'(?m)^lcs: core/network/network: '
                                                       r'TestPeerAddressIsEmptyOnMobile #.*$', '', text), engine)
        self.assertEqual(names, {'9.6.3': ['TestPeerAddressIsEmptyOnMobile'], 'beyond': []})

    def test_the_mobile_peer_address_answers_empty(self):
        # engine: the _MOBILE branch of OXTNetworkEvalPeerAddress puts the
        # empty string into its answer, which was left unset
        text = read('engine', 'src', 'exec-network.cpp')
        body = re.search(r'(?ms)^void OXTNetworkEvalPeerAddress\b(.*?)^}', text).group(1)
        mobile = body[body.index('#ifndef _MOBILE'):]
        branch = mobile[mobile.index('#else'):mobile.index('#endif')]
        self.assertIn('r_address = OXTValueRetain(kOXTEmptyString);', branch)


class Workflow(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        try:
            import yaml
        except ImportError:
            raise unittest.SkipTest('no PyYAML')
        cls.text = read('.github', 'workflows', 'android-engine.yml')
        cls.wf = yaml.safe_load(cls.text)
        cls.job = cls.wf['jobs']['tests']
        cls.steps = dict((s.get('name'), s) for s in cls.job['steps'])

    def test_runs_after_the_build(self):
        # after the build, with its engine; or, when the gate says the
        # change needs no engine built, with an earlier run's
        self.assertEqual(self.job['needs'], ['gate', 'build'])
        when = ' '.join(self.job['if'].split())
        self.assertEqual(when, "!cancelled() && needs.gate.outputs.tests == 'true' && "
                               "(needs.build.result == 'success' || (needs.build.result == 'skipped' && "
                               "needs.gate.outputs.engine_run != ''))")
        built, earlier = self.steps['Download the runtime'], self.steps['Download an earlier run\'s runtime']
        self.assertEqual(built['if'], "needs.build.result == 'success'")
        self.assertEqual(earlier['if'], "needs.build.result != 'success'")
        for step in (built, earlier):
            self.assertIn('android-engine-*', step['with']['pattern'])
            self.assertEqual(step['with']['path'], '${{ runner.temp }}/android/parts')
        self.assertNotIn('run-id', built['with'])
        self.assertEqual(earlier['with']['run-id'], '${{ needs.gate.outputs.engine_run }}')
        self.assertEqual(earlier['with']['github-token'], '${{ github.token }}')
        order = [s.get('name') for s in self.job['steps']]
        self.assertEqual(order.index('Make the four folders one runtime') - 1,
                         order.index('Download an earlier run\'s runtime'))

    def test_each_engine_has_a_job_of_its_own(self):
        # (one emulator after the other took longer than a step may)
        self.assertEqual(self.job['strategy'], {'fail-fast': False, 'matrix': {'engine': list(at.ENGINES)}})
        self.assertEqual(self.job['env']['ENGINE'], '${{ matrix.engine }}')
        self.assertIn('${{ matrix.engine }}', self.job['name'])
        self.assertIn('${{ matrix.engine }}', self.steps['Upload the results and logs']['with']['name'])

    def test_the_tests_are_built_for_the_engine(self):
        step = self.steps['Build the tests\' standalone']
        run = step['run']
        # without the tests its baseline leaves out
        self.assertIn('android_tests.py prepare --work "$WORK/tests-$ENGINE" --ide "$IDE" --engine "$ENGINE"', run)
        self.assertIn('--probe tests', run)
        self.assertIn('--builds debug', run)
        self.assertIn('[ "$ENGINE" = beyond ] && flag=(--android-engine beyond)', run)
        # started by hand, some of them
        self.assertEqual(step['env'], {'FILTER': '${{ inputs.filter }}'})
        self.assertIn('${FILTER:+--filter "$FILTER"}', run)
        self.assertIn('overlay --root "$WORK/ide" --beyond "$WORK/engine"',
                      self.steps['Unpack the IDE, and put this builder and the runtime into it']['run'])

    def test_the_engine_runs_them(self):
        step = self.steps['Run the tests']
        run = step['run']
        self.assertIn('--engine "$ENGINE"', run)
        self.assertIn('[ "$ENGINE" = beyond ] && flag+=(--check-engine "$WORK/engine")', run)
        # started by hand, with the memory check
        self.assertEqual(step['env'], {'MEMORY_CHECK': '${{ inputs.memory_check }}', 'JNI_CHECK': '${{ inputs.jni_check }}',
                                       'APP_LANGUAGE': '${{ inputs.language }}'})
        self.assertIn('[ "$MEMORY_CHECK" = true ] && flag=(--timeout 240 --memory-check)', run)
        # (after the line above, which begins the flags anew)
        self.assertIn('--memory-check)\n[ "$JNI_CHECK" = true ] && flag+=(--check-jni)\n', run)
        self.assertIn('[ -n "$APP_LANGUAGE" ] && flag+=(--language "$APP_LANGUAGE")\n', run)
        # each run shows that the tests whose lines the log lost can be
        # run again
        self.assertIn('--again-check', run)
        self.assertNotIn('||', run)

    def test_some_of_them_run_again_in_arabic(self):
        name = 'Run the tests of the phone\'s commands again, in Arabic'
        step = self.steps[name]
        order = [s.get('name') for s in self.job['steps']]
        self.assertEqual(order.index('Run the tests') + 1, order.index(name))
        # this repository's engine alone (9.6.3 cannot read those digits),
        # also if a test failed before, and not if the whole run was in one
        # language or of some tests
        self.assertEqual(step['if'], "${{ !cancelled() && matrix.engine == 'beyond' && "
                                     "steps.run-tests.outcome != 'skipped' && !inputs.filter && !inputs.language }}")
        self.assertEqual(self.steps['Run the tests']['id'], 'run-tests')
        run = step['run']
        self.assertIn(' --language ar-EG ', run)
        pattern = re.search(r" --only '([^']+)' ", run).group(1)
        tests = [x[2] for x in run_engine_tests.lcs_tests(os.path.join(REPO, 'tests', 'lcs'), pattern)]
        for test in ('phone-commands: TestTheSizeOfTheScreen', 'phone-commands: TestANotificationComesBackAsItWasMade',
                     'phone-commands: TestAPageAnswersAScript', 'android-notifications: TestANotificationArrives',
                     'android-browsers: TestJavaScriptInAWidget'):
            self.assertIn('core/engine/' + test, tests)
        # results of their own, which the two engines are not compared with,
        # and which are kept
        for option, end in (('--results', 'json'), ('--log', 'log')):
            path = re.search(option + r' "\$WORK/(tests-\$ENGINE/android-tests-\$ENGINE-[^"]+\.' + end + ')"', run).group(1)
            self.assertNotEqual(path, 'tests-$ENGINE/android-tests-$ENGINE.' + end)
            self.assertIn('/tests-*/android-tests-*.' + end, self.steps['Upload the results and logs']['with']['path'])

    def test_the_engines_are_compared(self):
        job = self.wf['jobs']['compare']
        self.assertEqual(job['needs'], 'tests')
        # when one of them failed too
        self.assertEqual(job['if'], "${{ !cancelled() && needs.tests.result != 'skipped' }}")
        steps = dict((s.get('name'), s) for s in job['steps'])
        self.assertEqual(steps['Download the results']['with']['pattern'], 'android-script-tests-*')
        run = steps['Compare them']['run']
        self.assertIn('android-tests-9.6.3.json', run)
        self.assertIn('android-tests-beyond.json', run)
        self.assertIn('android_tests.py compare --old "$old" --new "$new"', run)

    def test_by_hand(self):
        inputs = (self.wf.get('on') or self.wf[True])['workflow_dispatch']['inputs']
        self.assertEqual({name: x['default'] for name, x in inputs.items()}, {'engine_run': '', 'filter': '',
                                                                              'memory_check': False, 'jni_check': False,
                                                                              'language': ''})
        # never a part of a command, which it could change
        self.assertEqual(self.text.count('${{ inputs.'), 5)
        for job in self.wf['jobs'].values():
            for step in job['steps']:
                self.assertNotIn('inputs.', step.get('run', ''))

    def test_the_emulator_is_awake_and_settled(self):
        run = self.steps['Wait for the emulator']['run']
        self.assertIn('--awake --settle', run)
        self.assertIn('system-images;android-33;google_apis;x86_64',
                      self.steps['Set up the JDK and the Android SDK']['run'])

    def test_the_files_that_start_it(self):
        # (the gate, android_runs.py, runs the tests for a change to these)
        import android_runs
        for name in ('tools/ci/android_tests.py', 'tools/ci/android-tests.livecodescript',
                     'tools/ci/android-tests-baseline-*.txt'):
            self.assertIn(name, android_runs.TESTS_SCRIPTS)

    def test_the_baselines_are_there(self):
        for engine in at.ENGINES:
            self.assertTrue(os.path.isfile(at.baseline_path(engine)), engine)

    def test_every_baseline_entry_is_a_test_there_is(self):
        # Each entry names a handler of a file of tests/lcs, so that one
        # left behind by a renamed or removed test is found here, not by a
        # baseline that silently stops meaning anything; the files are as
        # write_baseline writes them (its header, then sorted entries)
        for engine in at.ENGINES:
            path = at.baseline_path(engine)
            with open(path, encoding='utf-8') as f:
                text = f.read()
            self.assertTrue(text.startswith(at.BASELINE_HEADER % engine), engine)
            entries = run_engine_tests.baseline_entries(path)
            self.assertTrue(entries, engine)
            idents = [re.sub(r'^[?-] ', '', line.split(' #', 1)[0].strip())
                      for line in text.splitlines() if line.strip() and not line.startswith('#')]
            self.assertEqual(idents, sorted(set(idents)), engine)
            self.assertEqual(sorted(at.read_baseline(path)), idents, engine)
            for ident in idents:
                m = re.match(r'^lcs: (.+): (\w+)$', ident)
                self.assertTrue(m, '%s: %s' % (engine, ident))
                source = os.path.join(REPO, 'tests', 'lcs', m.group(1) + '.livecodescript')
                self.assertTrue(os.path.isfile(source), '%s: %s' % (engine, ident))
                with open(source, encoding='utf-8', errors='replace') as f:
                    self.assertRegex(f.read(), r'(?im)^on %s\b' % m.group(2), '%s: %s' % (engine, ident))

    def test_the_tests_that_damage_963s_memory_are_not_run_with_it(self):
        # 9.6.3 writes past its memory in these and can go on: the app then
        # stopped in the test after them, which it passes otherwise (run
        # 51870063763). This engine is run with every test, and must be
        out = at.left_out(at.baseline_path('9.6.3'))
        self.assertLessEqual({'lcs: core/graphics/bmp: TestBMPWithARunMissing',
                              'lcs: core/graphics/damaged-images: TestBMPPixelsPastItsColoursAreNone',
                              'lcs: core/graphics/damaged-images: TestXBMEndingEarlyIsNotTaken'}, set(out))
        self.assertEqual([ident for ident, why in out.items() if not why], [])
        self.assertEqual(at.left_out(at.baseline_path('beyond')), {})

    def test_the_logs_are_kept(self):
        step = self.steps['Upload the results and logs']
        self.assertEqual(step['if'], 'always()')
        self.assertIn('android-tests-*.log', step['with']['path'])


if __name__ == '__main__':
    unittest.main()
