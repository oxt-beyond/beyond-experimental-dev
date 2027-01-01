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

"""tools/ci/ui_tour.py's macOS crash reports, with made-up ones: which it
finds, when it waits for one, and what it logs of one (a .ips as macOS 12
and later write it, and a .crash); and the crash dialog it keeps off CI's
screen. And the tour's macOS system-switch step, read from the tour
script: how it posts the switch, and that it still checks the message.
And its log, on a console that cannot show every character.
And the question macOS asks when the runner first asks the IDE one
(mac_ask): on a runner Allow is pressed and the question asked again, a
dialog nobody could answer is closed, and on a person's own Mac nothing
is pressed.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import json
import re
import os
import shutil
import signal
import sys
import tempfile
import time
import unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import ui_tour  # noqa: E402

ENGINE = '/Users/runner/oxt-test/OXT-Beyond.app/Contents/MacOS/OXT-Beyond'

# A report as ReportCrash writes it: a line about it, then the report
HEADER = {'app_name': 'OXT-Beyond', 'bug_type': '309', 'name': 'OXT-Beyond'}
REPORT = {
    'procName': 'OXT-Beyond',
    'pid': 4532,
    'procPath': ENGINE,
    'captureTime': '2026-10-25 02:23:54.1234 +0000',
    'exception': {'type': 'EXC_BAD_ACCESS', 'signal': 'SIGSEGV',
                  'subtype': 'KERN_INVALID_ADDRESS at 0x0000000000000010'},
    'termination': {'namespace': 'SIGNAL', 'indicator': 'Segmentation fault: 11'},
    'asi': {'libsystem_c.dylib': ['abort() called']},
    'faultingThread': 2,
    'threads': [
        {'queue': 'com.apple.main-thread',
         'frames': [{'imageOffset': 0x1000, 'imageIndex': 0},
                    {'imageOffset': 0x2a0, 'symbol': 'exit', 'symbolLocation': 32, 'imageIndex': 1}]},
        {'frames': [{'imageOffset': 0x10, 'imageIndex': 1}]},
        {'triggered': True, 'name': 'worker',
         'frames': [{'imageOffset': 0x4321, 'imageIndex': 0},
                    {'imageOffset': 0x8, 'symbol': '__pthread_kill', 'symbolLocation': 8, 'imageIndex': 1},
                    {'imageOffset': 0x99, 'imageIndex': 7}]},
    ],
    'usedImages': [
        {'base': 0x100000000, 'name': 'OXT-Beyond', 'path': ENGINE, 'arch': 'arm64'},
        {'base': 0x180000000, 'name': 'libsystem_kernel.dylib', 'path': '/usr/lib/system/libsystem_kernel.dylib',
         'arch': 'arm64e'},
    ],
}


# (macOS's crash reports, read on the Mac only: they reason about POSIX
# signals, which Windows' signal module does not have)
@unittest.skipUnless(hasattr(signal, 'SIGKILL'), 'no POSIX signals here (macOS crash reports)')
class CrashReports(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        patcher = mock.patch.object(ui_tour, 'MAC_CRASH_DIRS', (self.tmp, os.path.join(self.tmp, 'none')))
        patcher.start()
        self.addCleanup(patcher.stop)

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def write(self, name, text, age=0):
        path = os.path.join(self.tmp, name)
        with open(path, 'w') as f:
            f.write(text)
        if age:
            when = time.time() - age
            os.utime(path, (when, when))
        return path

    def logged(self, fn, *args, **kw):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            result = fn(*args, **kw)
        return result, out.getvalue().splitlines()

    def test_finds_the_engines_reports_since_the_run_started(self):
        since = time.time() - 60
        new = self.write('OXT-Beyond-2026-10-25-022355.ips', '{}\n{}')
        crash = self.write('OXT-Beyond_2026-10-25-022355_runner.crash', 'Process: OXT-Beyond')
        self.write('OXT-Beyond-2026-10-24-120000.ips', '{}\n{}', age=3600)
        self.write('OXT-BeyondHelper-2026-10-25-022355.ips', '{}\n{}')
        self.write('Finder-2026-10-25-022355.ips', '{}\n{}')
        self.write('OXT-Beyond-2026-10-25-022355.txt', '')
        self.assertEqual(sorted(ui_tour.mac_crash_reports('OXT-Beyond', since)), sorted([new, crash]))

    def test_logs_what_a_report_says(self):
        path = self.write('OXT-Beyond-2026-10-25-022355.ips', json.dumps(HEADER) + '\n' + json.dumps(REPORT))
        with mock.patch.object(ui_tour.shutil, 'which', return_value=None):
            _, lines = self.logged(ui_tour.mac_crash_report, path, 4532)
        self.assertEqual(lines[0], '::group::A crash report: OXT-Beyond-2026-10-25-022355.ips')
        self.assertIn("Process     : OXT-Beyond [4532] (this run's engine)", lines)
        self.assertIn('Path        : %s' % ENGINE, lines)
        self.assertIn('Exception   : EXC_BAD_ACCESS SIGSEGV KERN_INVALID_ADDRESS at 0x0000000000000010', lines)
        self.assertIn('Termination : Segmentation fault: 11', lines)
        self.assertIn('It said     : libsystem_c.dylib: abort() called', lines)
        # the thread that crashed, then the main thread
        crashed = lines.index('Thread 2 (crashed), worker:')
        main = lines.index('Thread 0 (the main thread), com.apple.main-thread:')
        self.assertLess(crashed, main)
        self.assertEqual(lines[crashed + 1].split(), ['0', 'OXT-Beyond', '0x100004321', '+', '0x4321'])
        self.assertEqual(lines[crashed + 2].split(), ['1', 'libsystem_kernel.dylib', '0x180000008',
                                                      '__pthread_kill', '+', '8'])
        # an image the report does not list
        self.assertEqual(lines[crashed + 3].split(), ['2', '???', '0x99', '+', '0x99'])
        self.assertEqual(lines[main + 2].split(), ['1', 'libsystem_kernel.dylib', '0x1800002a0', 'exit', '+', '32'])
        self.assertEqual(lines[-1], '::endgroup::')

    def test_another_process_and_an_uncaught_exception(self):
        report = dict(REPORT, pid=99, faultingThread=0,
                      lastExceptionBacktrace=[{'imageOffset': 0x77, 'symbol': 'objc_exception_throw',
                                               'symbolLocation': 4, 'imageIndex': 1}])
        path = self.write('OXT-Beyond-2026-10-25-022356.ips', json.dumps(HEADER) + '\n' + json.dumps(report))
        with mock.patch.object(ui_tour.shutil, 'which', return_value=None):
            _, lines = self.logged(ui_tour.mac_crash_report, path, 4532)
        self.assertIn('Process     : OXT-Beyond [99]', lines)
        backtrace = lines.index("The uncaught exception's backtrace:")
        self.assertEqual(lines[backtrace + 1].split(), ['0', 'libsystem_kernel.dylib', '0x180000077',
                                                        'objc_exception_throw', '+', '4'])
        # the crashed thread is the main thread: once
        self.assertEqual([x for x in lines if x.startswith('Thread ')],
                         ['Thread 0 (crashed), com.apple.main-thread:'])

    def test_a_text_report_is_logged_as_it_is(self):
        path = self.write('OXT-Beyond_2026-10-25-022355_runner.crash',
                          'Process: OXT-Beyond [4532]\nException Type: EXC_CRASH (SIGABRT)\n')
        _, lines = self.logged(ui_tour.mac_crash_report, path, 4532)
        self.assertEqual(lines[1:3], ['Process: OXT-Beyond [4532]', 'Exception Type: EXC_CRASH (SIGABRT)'])

    def test_waits_for_a_report_only_after_a_crash(self):
        since = time.time()
        for code in (0, 1, -15, -9, None):
            started = time.time()
            count, lines = self.logged(ui_tour.mac_crashes, 'OXT-Beyond', since, 4532, code, wait=3)
            self.assertEqual((count, lines), (0, []), code)
            self.assertLess(time.time() - started, 2, code)
        started = time.time()
        count, lines = self.logged(ui_tour.mac_crashes, 'OXT-Beyond', since, 4532, -11, wait=2)
        self.assertGreaterEqual(time.time() - started, 2)
        self.assertEqual((count, lines), (0, ['(the engine ended on signal 11, and no crash report came in 2 s)']))

    def test_a_report_ends_the_wait(self):
        # (a second early: a file's mtime comes from the kernel's coarse
        # clock, a few milliseconds behind time.time(), so a report written
        # just after since could read as older and the wait ran out)
        since = time.time() - 1
        self.write('OXT-Beyond-2026-10-25-022355.ips', json.dumps(HEADER) + '\n' + json.dumps(REPORT))
        started = time.time()
        with mock.patch.object(ui_tour.shutil, 'which', return_value=None):
            count, lines = self.logged(ui_tour.mac_crashes, 'OXT-Beyond', since, 4532, -6, wait=30)
        self.assertLess(time.time() - started, 5)
        self.assertEqual(count, 1)
        self.assertIn('Termination : Segmentation fault: 11', lines)


class CrashDialog(unittest.TestCase):
    def run_it(self, pkill_status):
        written, ran = [], []
        out = io.StringIO()
        with mock.patch.object(ui_tour, 'mac_defaults', side_effect=lambda *a: written.append(a) or (0, '')), \
                mock.patch.object(ui_tour.shutil, 'which', return_value='/usr/bin/pkill'), \
                mock.patch.object(ui_tour.subprocess, 'run',
                                  side_effect=lambda cmd, **kw: ran.append(cmd) or mock.Mock(returncode=pkill_status)), \
                contextlib.redirect_stdout(out):
            ui_tour.mac_no_crash_dialog()
        return written, ran, out.getvalue().splitlines()

    def test_turned_off_and_one_left_open_is_closed(self):
        written, ran, lines = self.run_it(0)
        self.assertEqual(written, [('write', 'com.apple.CrashReporter', 'DialogType', '-string', 'none'),
                                   ('write', 'com.apple.CrashReporter', 'UseUNC', '-bool', 'true')])
        self.assertEqual(ran, [['pkill', '-x', 'Problem Reporter']])
        self.assertEqual(lines, ['The Mac: no crash dialog (com.apple.CrashReporter DialogType none, UseUNC 1)',
                                 'Closed a crash dialog an earlier run left open (Problem Reporter)'])

    def test_none_left_open(self):
        _, ran, lines = self.run_it(1)
        self.assertEqual(ran, [['pkill', '-x', 'Problem Reporter']])
        self.assertEqual(lines, ['The Mac: no crash dialog (com.apple.CrashReporter DialogType none, UseUNC 1)'])


class ConsentDialog(unittest.TestCase):
    """The first Apple event the runner sends the IDE makes macOS ask
    whether it may ('"hosted-compute-agent" wants access to control
    "OXT-Beyond"'). Unanswered, it held the answer back and stayed over
    the next run: the Intel Mac job of #485, whose dark tour measured
    Preferences' labels through it after the light tour ran out of time."""

    SAID = ('\u201chosted-compute-agent\u201d wants access to control \u201cOXT-Beyond\u201d. Allowing control '
            'will provide access to documents and data in \u201cOXT-Beyond\u201d, and to perform actions within '
            'that app.')

    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder, ignore_errors=True)
        self.app = os.path.join(self.folder, 'OXT-Beyond.app')
        os.makedirs(os.path.join(self.app, 'Contents'))
        import plistlib
        with open(os.path.join(self.app, 'Contents', 'Info.plist'), 'wb') as f:
            plistlib.dump({'CFBundleIdentifier': 'io.github.sethmorrowsoftware.oxt-beyond'}, f)

    def ask(self, answers, on_a_runner=True, dialog='allowed: ' + SAID, pkill_status=0):
        """mac_ask of two questions. answers: what each asking of the IDE
        gives in turn, None for no answer in time. Returns (what mac_ask
        returned, the commands run, the log's lines)."""
        answers, ran = list(answers), []
        out = io.StringIO()

        def run(cmd, **kw):
            ran.append(cmd)
            if cmd[0] == 'pkill':
                return mock.Mock(returncode=pkill_status)
            if cmd[2] == self.allow():
                return mock.Mock(returncode=0, stdout=dialog.encode('utf-8'))
            answer = answers.pop(0)
            if answer is None:
                raise ui_tour.subprocess.TimeoutExpired(cmd, kw.get('timeout'))
            return mock.Mock(returncode=0, stdout=answer.encode('utf-8'))

        env = dict(os.environ)
        env.pop('GITHUB_ACTIONS', None)
        if on_a_runner:
            env['GITHUB_ACTIONS'] = 'true'
        with mock.patch.object(ui_tour.shutil, 'which', side_effect=lambda name: '/usr/bin/' + name), \
                mock.patch.object(ui_tour.subprocess, 'run', side_effect=run), \
                mock.patch.dict(os.environ, env, clear=True), \
                contextlib.redirect_stdout(out):
            answered = ui_tour.mac_ask(self.app, questions=('the version', 'the openStacks'))
        return answered, ran, out.getvalue().splitlines()

    def allow(self):
        return getattr(ui_tour, 'MAC_ALLOW', None)

    def kinds(self, ran):
        return ['close' if cmd[0] == 'pkill' else 'allow' if cmd[2] == self.allow() else 'ask'
                for cmd in ran]

    def test_on_a_runner_allow_is_pressed_and_the_question_asked_again(self):
        answered, ran, lines = self.ask([None, '9.7.1-BeyondEngine', 'Home'])
        self.assertTrue(answered)
        self.assertEqual(self.kinds(ran), ['ask', 'allow', 'ask', 'ask'])
        # the same question again, and the dialog is asked about this app
        self.assertEqual(ran[0], ran[2])
        self.assertEqual(ran[1], ['osascript', '-e', ui_tour.MAC_ALLOW, 'OXT-Beyond'])
        self.assertEqual(lines, [
            '::group::What the IDE says (AppleScript to io.github.sethmorrowsoftware.oxt-beyond)',
            'macOS asked whether the runner may control OXT-Beyond: Allow pressed (%s)' % self.SAID,
            'the version: 9.7.1-BeyondEngine',
            'the openStacks: Home',
            '::endgroup::'])

    def test_an_ide_that_answers_is_asked_as_before(self):
        answered, ran, lines = self.ask(['9.7.1-BeyondEngine', 'Home'])
        self.assertTrue(answered)
        self.assertEqual(self.kinds(ran), ['ask', 'ask'])
        self.assertEqual(lines[1:3], ['the version: 9.7.1-BeyondEngine', 'the openStacks: Home'])

    def test_allow_is_pressed_once_and_a_dialog_left_is_closed(self):
        # still no answer after Allow: the IDE itself is not answering
        answered, ran, lines = self.ask([None, None])
        self.assertFalse(answered)
        self.assertEqual(self.kinds(ran), ['ask', 'allow', 'ask', 'close'])
        self.assertEqual(ran[-1], ['pkill', '-x', 'UserNotificationCenter'])
        self.assertEqual(lines[-3:], ['the version: no answer in 20 s; asking no more',
                                      'Closed a question of macOS that nobody answered (UserNotificationCenter)',
                                      '::endgroup::'])

    def test_a_later_question_with_no_answer_does_not_press_again(self):
        answered, ran, lines = self.ask([None, '9.7.1-BeyondEngine', None])
        self.assertFalse(answered)
        self.assertEqual(self.kinds(ran), ['ask', 'allow', 'ask', 'ask', 'close'])
        self.assertIn('the openStacks: no answer in 20 s; asking no more', lines)

    def test_no_dialog_to_answer(self):
        # the IDE does not answer and macOS asked nothing: nothing was open
        answered, ran, lines = self.ask([None], dialog='no dialog', pkill_status=1)
        self.assertFalse(answered)
        self.assertEqual(self.kinds(ran), ['ask', 'allow', 'close'])
        self.assertEqual(lines[1:], ['(no question of macOS about OXT-Beyond to answer: no dialog)',
                                     'the version: no answer in 20 s; asking no more',
                                     '::endgroup::'])

    def test_a_question_about_another_app_is_not_answered(self):
        said = 'another question: \u201chosted-compute-agent\u201d wants access to control \u201cFinder\u201d.'
        answered, ran, lines = self.ask([None], dialog=said)
        self.assertFalse(answered)
        self.assertEqual(self.kinds(ran), ['ask', 'allow', 'close'])
        self.assertEqual(lines[1], '(no question of macOS about OXT-Beyond to answer: %s)' % said)

    def test_on_a_persons_own_mac_nothing_is_pressed_or_closed(self):
        answered, ran, lines = self.ask([None], on_a_runner=False)
        self.assertFalse(answered)
        self.assertEqual(self.kinds(ran), ['ask'])
        self.assertEqual(lines[1:], ['the version: no answer in 20 s; asking no more', '::endgroup::'])

    def test_the_script_presses_allow_only_in_the_dialog_that_names_the_app(self):
        script = ui_tour.MAC_ALLOW
        self.assertIn('tell process "UserNotificationCenter"', script)
        self.assertNotIn('every process', script)
        self.assertEqual(script.count('click button'), 1)
        names = script.index('if said contains theApp then')
        press = script.index('click button "Allow" of w')
        other = script.index('return "another question: " & said')
        self.assertLess(names, press)
        self.assertLess(press, other)
        # between the test and the press, nothing but the press
        self.assertEqual(script[names:press].strip(), 'if said contains theApp then')

    def test_both_callers_ask_through_it(self):
        # the tour and the web check ask where a stalled IDE stopped
        here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
        with open(os.path.join(here, 'ui_tour.py'), encoding='utf-8') as f:
            self.assertIn('mac_ask(mac_app(lay.engine))', f.read())
        with open(os.path.join(here, 'web_check.py'), encoding='utf-8') as f:
            self.assertIn('ui_tour.mac_ask(ui_tour.mac_app(lay.engine))', f.read())


class TheLog(unittest.TestCase):
    """The tour prints the script's lines, and a line can hold a character
    the console cannot show: the xTalk Assistant's mark is U+2726, and
    Windows' console on CI writes cp1252. On #311's Windows build the tour
    finished every step and print() then raised UnicodeEncodeError, which
    failed both screenshot steps. Such a character is logged escaped."""

    def run_it(self, encoding, msg):
        raw = io.BytesIO()
        out = io.TextIOWrapper(raw, encoding=encoding, newline='\n')
        with mock.patch.object(sys, 'stdout', out):
            ui_tour.log(msg)
        out.flush()
        return raw.getvalue().decode(encoding)

    def test_a_character_the_console_cannot_show(self):
        line = 'INFO xtalk-assistant: field "Mark" (\u2726) whole'
        self.assertEqual(self.run_it('cp1252', line),
                         'INFO xtalk-assistant: field "Mark" (\\u2726) whole\n')

    def test_a_line_the_console_can_show(self):
        self.assertEqual(self.run_it('cp1252', 'STEP icon-chooser ok \u00e9'), 'STEP icon-chooser ok \u00e9\n')
        self.assertEqual(self.run_it('utf-8', 'mark \u2726'), 'mark \u2726\n')

    def test_an_empty_line(self):
        self.assertEqual(self.run_it('cp1252', ''), '\n')


TOUR = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'ui-tour.livecodescript')


def handler(script, kind, name):
    start = script.index('\n%s %s' % (kind, name))
    return script[start:script.index('\nend %s\n' % name, start)]


class HyperCardDiskImage(unittest.TestCase):
    """The step hypercard-disk-image: File > Import Stack's list of a disk
    image's stacks, shown and answered, and the stack imported (#261)."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.tour = f.read()
        self.step = self.tour.split('on tour_hypercard_disk_image', 1)[1].split('end tour_hypercard_disk_image', 1)[0]

    def test_the_step_is_in_the_tour_after_the_inspectors_hypercard_step(self):
        steps = [line for line in self.tour.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        self.assertEqual(names.index('hypercard-disk-image'), names.index('inspector-hypercard') + 1)

    def test_the_import_runs_in_a_message_of_its_own(self):
        # once the imported stack opens, the dynamic path would take the
        # tour's own handlers to its card
        self.assertIn('send "tourHyperCardImageImport" && quote & tImage & quote to me in 0 milliseconds', self.step)
        self.assertIn('revIDEImportHyperCardFromDiskImage pImage', self.tour)

    def test_the_list_is_answered_from_inside_its_modal_wait(self):
        # a wait of the step's own goes on only once the modal dialog has
        # closed: the list is looked at and answered from a timer
        self.assertIn('send "tourHyperCardImageAnswer 0" to me in 500 milliseconds', self.step)
        answer = self.tour.split('on tourHyperCardImageAnswer', 1)[1].split('end tourHyperCardImageAnswer', 1)[0]
        self.assertIn('send "mouseUp" to button "Import" of stack tChooser', answer)
        self.assertIn('tourShotStack tChooser, "06f-hypercard-disk-image-list"', answer)
        self.assertIn('send "tourHyperCardImageAnswer" && pTries + 1 to me in 250 milliseconds', answer)

    def test_a_list_never_shown_fails(self):
        # up to 0.2.7-rc.6.5 the import ended without showing the list
        self.assertIn('throw "the import ended without the list of stacks', self.step)
        self.assertIn('if sHciSeen["mode"] is not 5 then', self.step)
        self.assertIn('if sHciSeen["hilitedLine"] is not 1 then', self.step)
        self.assertIn('the customProperties["uHyperCard"] of tStack', self.step)

    def test_the_image_is_the_ide_tests_and_ui_tour_names_it(self):
        self.assertTrue(os.path.isfile(ui_tour.HYPERCARD_IMAGE), ui_tour.HYPERCARD_IMAGE)
        self.assertTrue(ui_tour.HYPERCARD_IMAGE.endswith('Stacks.dc42'))
        with open(ui_tour.__file__, encoding='utf-8') as f:
            self.assertIn("'OXT_TOUR_HYPERCARD_IMAGE': os.path.abspath(HYPERCARD_IMAGE)", f.read())

    def test_the_mac_jobs_check_out_the_image_and_macos_26_runs_the_step(self):
        repo = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
        with open(os.path.join(repo, '.github', 'workflows', 'build-macos.yml'), encoding='utf-8') as f:
            text = f.read()
        # each sparse checkout that runs ui_tour.py has the image (the first
        # job's only has the scripts that decide whether the run builds)
        jobs = text.split('sparse-checkout: |')[1:]
        self.assertIn('/tools/ci/kept_result.py', jobs.pop(0).split('- name:', 1)[0])
        self.assertEqual(len(jobs), 2)
        for job in jobs:
            self.assertIn('tests/lcs-input-files/hypercard/forks', job.split('\n\n', 1)[0])
        self.assertIn('inspector-hypercard,hypercard-disk-image,', text)

    def test_the_imported_stacks_snapshot_runs_in_a_message_of_its_own(self):
        # on Windows the step went no further once it had unlocked the
        # screen for that snapshot, until the job's 900 s ran out
        self.assertIn('send "tourHyperCardImageShot" && quote & tName & quote to me in 0 milliseconds', self.step)
        self.assertIn('the snapshot of the imported stack did not end in 20 s', self.step)
        self.assertIn('if there is a stack tName then delete stack tName', self.step)
        shot = self.tour.split('on tourHyperCardImageShot', 1)[1].split('end tourHyperCardImageShot', 1)[0]
        self.assertIn('tourShotStack pName, "06g-hypercard-disk-image-stack"', shot)
        self.assertIn('put true into sHciShotDone', shot.split('end try', 1)[1])

    def test_the_dynamic_path_is_off_for_the_snapshot(self):
        # with it on, the tour's call of tourWait went to the imported
        # stack's card on Windows: "can't find handler"
        off = self.step.index('set the dynamicPaths of tStack to false')
        self.assertLess(off, self.step.index('send "tourHyperCardImageShot"'))
        self.assertGreater(off, self.step.index('the customProperties["uHyperCard"] of tStack'))


class RotateBy(unittest.TestCase):
    """The dialog of Object > Rotate Image > By...: its card kept the
    message on which the IDE moves its windows onto the screen, so that it
    opened with its title bar above it, and it forgot the angle of the time
    before for graphics only, so that Cancel turned an image. The step
    rotate-by looks at both, in the desktop's tour and in the web IDE's."""

    CARD = os.path.join(os.path.dirname(TOUR), '..', '..', 'stack-scripts', 'ide', 'Toolset', 'palettes',
                        'revrotate.livecode.bst', 'scripts', 'stack_revRotate_card_id_1002.livecodescript')

    def tour(self, name):
        with open(os.path.join(os.path.dirname(TOUR), name), encoding='utf-8') as f:
            tour = f.read()
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        self.assertIn('rotate-by', steps.split('"')[1].split(','))
        return handler(tour, 'on', 'tour_rotate_by'), handler(tour, 'on', 'tourRotateAnswer')

    def test_the_card_forgets_both_angles_and_passes_the_message(self):
        with open(self.CARD, encoding='utf-8') as f:
            opened = handler(f.read(), 'on', 'preOpenStack')
        self.assertIn('set the cRotateGraphic of this stack to empty', opened)
        self.assertIn('set the cRotateImage of this stack to empty', opened)
        self.assertTrue(opened.rstrip().endswith('pass preOpenStack'), opened)

    def test_both_tours_ask_from_the_menu_bar_and_answer_from_a_timer(self):
        for name in ('ui-tour.livecodescript', 'web-ide-tour.livecodescript'):
            step, answer = self.tour(name)
            self.assertIn('repeat for each item tButton in "OK,Cancel"', step)
            asked = step.index('\n      revIDEActionRotateImageBy\n')
            self.assertLess(step.index('set the defaultStack to "revMenubar"'), asked)
            self.assertLess(step.index('send "tourRotateAnswer" && quote & tButton & quote to me in'), asked)
            self.assertIn('send "mouseUp" to button pButton of tCard', answer)
            # a dialog that could not be answered is closed, not waited for
            self.assertIn('close stack "revRotate"', answer.split('catch tError', 1)[1])
            self.assertIn('if sRotateSeen["error"] is not empty then', step)

    def test_the_place_and_both_buttons_are_held(self):
        for name, place in (('ui-tour.livecodescript', 'if item 2 of sRotateSeen["OK"]["frame"] < item 2 of tArea then'),
                            ('web-ide-tour.livecodescript', 'item 2 of sRotateSeen["OK"]["rect"] - 31 < tMenuBar then')):
            step, _ = self.tour(name)
            self.assertIn(place, step)
            self.assertIn('if sRotateSeen["OK"]["picture"] is not "20,40" then', step)
            self.assertIn('if sRotateSeen["Cancel"]["picture"] is not sRotateSeen["OK"]["picture"] then', step)

    def test_the_last_releases_window_is_recorded_in_the_web_ide(self):
        # the pull requests' screenshot jobs of the web IDE take its binary
        # stacks from the last release (web-ide.yml): a window whose card
        # keeps the message is that one, and is written down. The window of
        # the repository passes it, and is held to its place and to Cancel
        step, answer = self.tour('web-ide-tour.livecodescript')
        passes = 'put the script of tCard contains "pass preOpenStack" into sRotateSeen[pButton]["passes"]'
        self.assertIn(passes, answer)
        release = step.index('sRotateSeen["OK"]["passes"] is false then\n      tourRecord "INFO')
        self.assertLess(step.index('if sRotateSeen["error"] is not empty then'), release)
        self.assertLess(release, step.index('item 2 of sRotateSeen["OK"]["rect"] - 31 < tMenuBar then'))
        with open(self.CARD, encoding='utf-8') as f:
            self.assertIn('pass preOpenStack', f.read())


class TourGoesOn(unittest.TestCase):
    """An error that ends every handler of the tour's (not one a try
    catches) left the Windows tour sitting until the job's 900 s ran out
    (#377's first run): the watchdog fails that step and the tour goes on
    after it."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.tour = f.read()
        self.run_ = self.tour.split('\non tourRun pAfter', 1)[1].split('\nend tourRun', 1)[0]
        self.dog = self.tour.split('\non tourWatchdog pStep', 1)[1].split('\nend tourWatchdog', 1)[0]

    def test_the_watchdog_goes_on_after_a_step_whose_handlers_all_ended(self):
        self.assertIn('if not tourRunning() then', self.dog)
        self.assertIn('send "tourRun" && quote & pStep & quote to me in 0 milliseconds', self.dog)
        self.assertIn('FAILED the tour stopped in it', self.dog)
        running = self.tour.split('function tourRunning', 1)[1].split('end tourRunning', 1)[0]
        self.assertIn('the executionContexts', running)
        self.assertIn('",tourRun,"', running)

    def test_a_watchdog_of_another_step_does_nothing(self):
        self.assertIn('if pStep is not sStep then exit tourWatchdog', self.dog)
        self.assertIn('put tStep into sStep', self.run_)

    def test_a_step_of_several_parts_starts_the_seconds_again(self):
        """window-colours lasts longer than 20 seconds on an Intel Mac: its
        third dialog was closed before the step had looked at it."""
        start = self.tour.split('\ncommand tourStartWatchdog\n', 1)[1].split('\nend tourStartWatchdog', 1)[0]
        self.assertLess(start.index('cancel sWatchdog'), start.index('send "tourWatchdog"'))
        self.assertIn('send "tourWatchdog" && quote & sStep & quote to me in 20 seconds\n'
                      '   put the result into sWatchdog', start)
        self.assertIn('put 0 into sWatchdogCount', start)
        self.assertIn('put tStep into sStep\n      tourStartWatchdog\n', self.run_)
        # each of the step's programs, before it opens a dialog of its own
        program = self.tour.split('\ncommand tourWcProgram ', 1)[1].split('\nend tourWcProgram', 1)[0]
        self.assertLess(program.index('\n   tourStartWatchdog\n'), program.index('\n      answer "'))
        self.assertEqual(program.count('\n      answer "'), 1)

    def test_going_on_skips_the_steps_run_and_starts_nothing_again(self):
        self.assertIn('if tStep is pAfter then put false into tSkip', self.run_)
        head, rest = self.run_.split('else', 1)
        self.assertIn('tourRecord "STARTED"', head)
        self.assertIn('put 0 into sCount', head)
        self.assertNotIn('tourRecord "STARTED"', rest)

    def test_the_unlock_loop_ends(self):
        unlock = self.tour.split('command tourUnlockScreen', 1)[1].split('end tourUnlockScreen', 1)[0]
        self.assertIn('repeat 100 times', unlock)
        self.assertNotIn('repeat while the lockScreen', unlock)

    def test_a_script_error_says_where_it_came_from(self):
        err = self.tour.split('on tourScriptError', 1)[1].split('end tourScriptError', 1)[0]
        self.assertIn('the executionContexts', err)


class SystemSwitch(unittest.TestCase):
    """A post through osascript never reached an observer on a CI Mac
    (probe, macos-15, 2026-10-31), so the step saw no
    systemAppearanceChanged whatever the engine did: the switch is posted
    by a compiled Swift program, and the step still fails without the
    message."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.script = f.read()

    def test_posts_with_a_native_program(self):
        set_ = handler(self.script, 'command', 'tourSystemSet')
        self.assertNotIn('osascript', set_)
        self.assertIn('tourThemePoster()', set_)
        self.assertIn('defaults write -g AppleInterfaceStyle Dark', set_)
        self.assertIn('defaults delete -g AppleInterfaceStyle', set_)

    def test_the_poster_posts_the_notification_and_stays_for_it(self):
        poster = handler(self.script, 'function', 'tourThemePoster')
        self.assertIn('xcrun swiftc', poster)
        self.assertIn('DistributedNotificationCenter.default().postNotificationName(', poster)
        self.assertIn('"AppleInterfaceThemeChangedNotification"', poster)
        self.assertIn('deliverImmediately: true', poster)
        self.assertIn('RunLoop.main.run(until:', poster)
        # cannot build it: the step fails, it does not pass having posted nothing
        self.assertIn('throw "could not build the theme poster:"', poster)

    def test_the_step_still_needs_the_message(self):
        step = handler(self.script, 'on', 'tour_system_switch')
        self.assertIn('"no systemAppearanceChanged for the switch to"', step)
        self.assertIn('if tFails is not empty then throw', step)
        self.assertIn('item 1 of tSeen is not tTarget', step)


class GtkTheme(unittest.TestCase):
    """--gtk-theme: the tour under a GTK 2 theme a desktop ships, by its
    name (the menus' marks under MATE's and Yaru's dark themes,
    openxtalk.org p=25972), else Adwaita of the appearance or plain
    colours, as before."""

    def setUp(self):
        self.work = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.work)
        os.makedirs(os.path.join(self.work, 'themes', 'BlackMATE', 'gtk-2.0'))
        with open(os.path.join(self.work, 'themes', 'BlackMATE', 'gtk-2.0', 'gtkrc'), 'w') as f:
            f.write('# a theme\n')
        patch = mock.patch.object(ui_tour, 'THEMES', os.path.join(self.work, 'themes'))
        patch.start()
        self.addCleanup(patch.stop)

    def gtkrc(self, *args):
        with contextlib.redirect_stdout(io.StringIO()):
            return ui_tour.linux_gtkrc(*args)

    def test_a_theme_by_its_name(self):
        self.assertEqual(self.gtkrc('dark', self.work, 'BlackMATE'),
                         os.path.join(self.work, 'themes', 'BlackMATE', 'gtk-2.0', 'gtkrc'))

    def test_a_theme_not_installed_stops_the_run(self):
        with self.assertRaises(ui_tour.rlc.CheckError):
            self.gtkrc('dark', self.work, 'Yaru-dark')

    def test_without_one_as_before(self):
        with mock.patch.object(ui_tour, 'ADWAITA', {'dark': os.path.join(self.work, 'none')}):
            path = self.gtkrc('dark', self.work)
        self.assertEqual(path, os.path.join(self.work, 'gtkrc-dark'))
        with open(path) as f:
            self.assertIn('bg[NORMAL] = "#353535"', f.read())

    def test_the_gtk_3_build_has_its_own(self):
        # (BUILDING.md, "The GTK 3 build": such an engine reads no gtkrc)
        os.makedirs(os.path.join(self.work, 'themes', 'BlackMATE-3', 'gtk-3.0'))
        with open(os.path.join(self.work, 'themes', 'BlackMATE-3', 'gtk-3.0', 'gtk.css'), 'w') as f:
            f.write('/* a theme */\n')
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(ui_tour.linux_gtk3_theme('light'), 'Adwaita')
            self.assertEqual(ui_tour.linux_gtk3_theme('dark'), 'Adwaita:dark')
            self.assertEqual(ui_tour.linux_gtk3_theme('dark', 'BlackMATE-3'), 'BlackMATE-3')
            # (GTK 3 holds this one itself: its package installs no file of it)
            self.assertEqual(ui_tour.linux_gtk3_theme('dark', 'HighContrastInverse'), 'HighContrastInverse')
            for name in ('BlackMATE', 'Yaru-dark'):
                with self.assertRaises(ui_tour.rlc.CheckError):
                    ui_tour.linux_gtk3_theme('dark', name)

    def test_the_marks_on_a_windows_own_colours(self):
        # a menu in a window with a colour of its own takes that colour:
        # its marks must stand out from it, dark and light (until rc.6.14
        # they were black on a dark one: p=25972)
        with open(TOUR, encoding='utf-8') as f:
            tour = f.read()
        step = tour.split('on tour_menu_marks', 1)[1].split('end tour_menu_marks', 1)[0]
        self.assertIn('put "48,52,58" & return & "236,236,236" into tColours', step)
        self.assertIn('set the backgroundColor of stack tName to tColour', step)
        self.assertIn('tourMarksCheck("03d-menu-marks-own-colour-" & tPass', step)
        self.assertIn('tourMarksCheck("03b-menu-marks", "03c-menu-no-marks"', step)
        check = tour.split('function tourMarksCheck', 1)[1].split('end tourMarksCheck', 1)[0]
        self.assertIn('if item 6 of tGroup <= 127 then', check)
        self.assertIn('if tMarks < 3 then', check)

    def test_the_words_on_a_windows_own_colours(self):
        # a menu's words must stand out from a window's own colour too:
        # until rc.6.16 they were the theme's whatever the colour, so
        # Adwaita-dark's light grey on 236,236,236 and Adwaita's dark grey
        # on 48,52,58 (2 in luma apart; the step failed so on rc.6.15)
        with open(TOUR, encoding='utf-8') as f:
            tour = f.read()
        step = tour.split('on tour_menu_words', 1)[1].split('end tour_menu_words', 1)[0]
        self.assertIn('put "48,52,58" & return & "236,236,236" into tColours', step)
        self.assertIn('set the backgroundColor of stack tName to tColour', step)
        self.assertIn('tourWordsCheck("03f-menu-words", "03g-menu-no-words", "the theme\'s colour")', step)
        self.assertIn('tourWordsCheck("03h-menu-words-own-colour-" & tPass', step)
        # the two menus differ in one item's words alone
        self.assertIn('"The first item, plain" & return & "Readable words" & return & "The last item, plain"', step)
        self.assertIn('"The first item, plain" & return & space & return & "The last item, plain"', step)
        check = tour.split('function tourWordsCheck', 1)[1].split('end tourWordsCheck', 1)[0]
        self.assertIn('if tMost <= 127 then', check)
        self.assertIn('if tPixels < 20 then', check)
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        self.assertEqual(names.index('menu-words'), names.index('menu-marks') + 1)

    def test_the_hilited_words_on_a_windows_own_colours(self):
        # the words of the item a menu opens with hilited, on the theme's
        # hilite: until rc.6.17 a window's own colour, so 48,52,58 on the
        # selection blue (darker than it in both appearances, where the
        # theme's own words are lighter: rc.6.16's 03h, own colour 1)
        with open(TOUR, encoding='utf-8') as f:
            tour = f.read()
        step = tour.split('on tour_menu_armed_words', 1)[1].split('end tour_menu_armed_words', 1)[0]
        self.assertIn('if the platform is not "Linux" then', step)
        self.assertIn('put "48,52,58" & return & "236,236,236" into tColours', step)
        self.assertIn('set the backgroundColor of stack tName to tColour', step)
        # the two menus differ in the first (hilited) item's words alone
        self.assertIn('"Readable words" & return & "The second item, plain" & return & "The last item, plain"', step)
        self.assertIn('space & return & "The second item, plain" & return & "The last item, plain"', step)
        self.assertIn('put tourArmedWords("03j-menu-armed-words", "03k-menu-armed-no-words") into tTheme', step)
        self.assertIn('tourArmedWordsCheck(tourArmedWords("03l-menu-armed-words-own-colour-" & tPass', step)
        self.assertIn('if item 1 of tTheme < 20 or item 2 of tTheme is 0 then', step)
        # and on the theme's own colour they can be read at all: the first
        # GTK 3 builds' white on the light grey of Yaru's menus was 34 away
        self.assertIn('if abs(item 2 of tTheme) < 60 then', step)
        self.assertIn('throw "failed:"', step)
        # the same side of the hilite as the theme's own words, and at
        # least half as far from it
        check = tour.split('function tourArmedWordsCheck', 1)[1].split('end tourArmedWordsCheck', 1)[0]
        self.assertIn('if (item 2 of pSeen > 0) is not (pTheme > 0) or abs(item 2 of pSeen) * 2 < abs(pTheme) then', check)
        self.assertIn('if item 1 of pSeen < 20 then', check)
        # the signed difference: the words' snapshot less the blank one's
        groups = tour.split('function tourMarksGroups', 1)[1].split('end tourMarksGroups', 1)[0]
        self.assertIn('put round((tLumaA - tLumaB) / 1000) into tSigned[', groups)
        self.assertIn('(tMost - tLeast) & "," & tSignedMost & return after tGroups', groups)
        words = tour.split('function tourArmedWords', 1)[1].split('end tourArmedWords', 1)[0]
        self.assertIn('if abs(item 8 of tGroup) > abs(tMost) then put item 8 of tGroup into tMost', words)
        # its own step, after menu-words, for the watchdog
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        self.assertEqual(names.index('menu-armed-words'), names.index('menu-words') + 1)

    def test_the_hilited_words_check_on_rc616s_colours(self):
        # the rule of tourArmedWordsCheck on the colours rc.6.16's Linux
        # snapshots show: the hilite, the theme's hilited words (white),
        # and a window's own colours as the words were before rc.6.17
        def luma(rgb):
            return round((299 * rgb[0] + 587 * rgb[1] + 114 * rgb[2]) / 1000)

        def passes(seen, theme):
            return (seen > 0) == (theme > 0) and abs(seen) * 2 >= abs(theme)
        for hilite in ((74, 144, 217), (33, 93, 156)):
            theme = luma((255, 255, 255)) - luma(hilite)
            self.assertTrue(passes(theme, theme))
            # 48,52,58 on the hilite: failed, in both appearances
            self.assertFalse(passes(luma((48, 52, 58)) - luma(hilite), theme))
            # 236,236,236 could be read and still can
            self.assertTrue(passes(luma((236, 236, 236)) - luma(hilite), theme))

    def test_the_linux_package_runs_the_marks_under_them(self):
        repo = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
        with open(os.path.join(repo, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            text = f.read()
        self.assertIn('mate-themes ubuntu-mate-themes yaru-theme-gtk gtk2-engines-murrine', text)
        step = text.split('- name: Menu marks, other dark GTK themes', 1)[1].split('\n      - name:', 1)[0]
        self.assertIn('for theme in Yaru-MATE-dark Yaru-dark HighContrastInverse; do', step)
        self.assertIn('--appearance dark --gtk-theme "$theme" --only menu-marks,menu-words,menu-armed-words', step)
        self.assertIn('exit 1', step)
        with open(TOUR, encoding='utf-8') as f:
            tour = f.read()
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        self.assertIn('menu-marks', steps.split('"')[1].split(','))

    def test_a_submenus_marks_under_a_top_level_with_none(self):
        # #425's fix where the engine draws Linux's menus: until
        # 0.2.7-rc.6.19 the tick of a submenu's item was not drawn when no
        # line of the menu's top level began with a mark. The web IDE tour
        # alone checked it; on rc.6.18's Linux IDE this step finds the dot
        # and the arrow and no tick, in both appearances
        with open(TOUR, encoding='utf-8') as f:
            tour = f.read()
        step = tour.split('on tour_menu_submenu_marks', 1)[1].split('end tour_menu_submenu_marks', 1)[0]
        self.assertIn('if the platform is not "Linux" then', step)
        self.assertIn('if shell("command -v xdotool") is empty then', step)
        # the two menus' submenus differ in the tick, the dot and the
        # deeper submenu alone, and no top-level line has a mark: every
        # mark comes after a tab
        self.assertIn('tab & "The first child, plain" & return & tab & "!cTicked" & return & tab & "!rDotted"', step)
        self.assertIn('tab & "The first child, plain" & return & tab & "!nTicked" & return & tab & "!uDotted"', step)
        self.assertIn('tab & "Deeper" & return & tab & tab & "Leaf" & return & tab & "The last child, plain"', step)
        self.assertIn('tab & "Deeper" & return & tab & "The last child, plain"', step)
        self.assertEqual(step.count('"!'), 4)
        self.assertEqual(step.count('tab & "!'), 4)
        self.assertEqual(step.count('"The first item, plain" & return & "Submenu" & return'), 2)
        # the tick, the dot and the arrow, each standing out (tourMarksCheck,
        # which test_the_marks_on_a_windows_own_colours holds to three marks)
        self.assertIn('tourMarksCheck("03n-menu-submenu-marks", "03o-menu-submenu-no-marks"', step)
        self.assertIn('tourSubMarksPopup tName, "Submenu marks", "03n-menu-submenu-marks"', step)
        self.assertIn('tourSubMarksPopup tName, "Submenu no marks", "03o-menu-submenu-no-marks"', step)
        self.assertIn('throw "failed:"', step)
        # the pointer opens the submenu on the menu's second item, and the
        # snapshot is taken after it, wide enough for both
        popup = tour.split('command tourSubMarksPopup', 1)[1].split('end tourSubMarksPopup', 1)[0]
        self.assertIn('send "tourSubMarksOpen" && quote & pFile & quote to me in 700 milliseconds', popup)
        self.assertIn('popup button pButton of stack pStack at 340,240', popup)
        opened = tour.split('on tourSubMarksOpen', 1)[1].split('end tourSubMarksOpen', 1)[0]
        self.assertIn('xdotool mousemove 700 474', opened)
        self.assertIn('send "tourSubMarksShot" && quote & pFile & quote to me in 800 milliseconds', opened)
        shot = tour.split('on tourSubMarksShot', 1)[1].split('end tourSubMarksShot', 1)[0]
        self.assertIn('tourShotRect kSubMarksRect, pFile', shot)
        self.assertIn('constant kSubMarksRect = "600,400,1060,640"', tour)
        # its own step, after the other menu steps, for the watchdog
        steps = [line for line in tour.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        self.assertEqual(names.index('menu-submenu-marks'), names.index('menu-armed-words') + 1)


class ControlsThatOpenAMenu(unittest.TestCase):
    """The step controls: the arrow of a combo box points down, an option menu
    can be read while it has the focus, and a menu that was closed leaves no
    menuButton. macOS 26 drew the first upside down, and on Linux the words of
    the second turned white on the theme's light grey: with the engine of
    0.2.9 the step fails there in the light appearance (32 of 223), and passes
    since."""

    def setUp(self):
        with open(TOUR, encoding='utf-8-sig') as f:
            self.tour = f.read()
        self.step = handler(self.tour, 'on', 'tour_controls')
        self.spans = handler(self.tour, 'function', 'tourArrowSpans')
        self.stack = handler(self.tour, 'function', 'tourControlsStack')

    @staticmethod
    def rows(picture):
        """What tourArrowSpans answers for a picture of 0 (the face) and 1
        (the mark): the width of each row that has some of it."""
        return [row.rindex('1') - row.index('1') + 1 for row in picture if '1' in row]

    def test_how_wide_a_row_is(self):
        self.assertIn('if tFirst is empty then put tX into tFirst', self.spans)
        self.assertIn('if tFirst is not empty then put tLast - tFirst + 1 & comma after tSpans', self.spans)
        # the mark is what differs from the most common point by more than
        # half of the most that one does: the smoothed edges are left out
        self.assertIn('if tFace is empty or tCounts[tLum] > tCounts[tFace] then put tLum into tFace', self.spans)
        self.assertIn('put tourMaxDiff(pLeft, pTop, pRight, pBottom, tFace) / 2 into tHalf', self.spans)

    def test_which_way_an_arrow_points(self):
        # as macOS draws the arrow of a combo box, and as macOS 26 did when
        # its cell was given no view (both read from real pictures)
        down = ['110011', '111111', '011110', '001100']
        self.assertEqual(self.rows(down), [6, 6, 4, 2])
        self.assertEqual(self.rows(down[::-1]), [2, 4, 6, 6])
        self.assertIn('tourCtlCheck item 1 of tExtent > item -1 of tExtent, "the arrow of the combo box points down', self.step)

    def test_it_looks_at_the_combo_box_and_holds_it_on_a_mac(self):
        part = self.step[self.step.index('-- The arrow of a combo box points down'):]
        self.assertTrue(re.search(r'tourGrab "Combo"\n\s*put tourArrowSpans\(sPixWidth - 17, 6, sPixWidth - 5, '
                                  r'sPixHeight - 6\) into tExtent\n', part))
        self.assertIn('if the platform is "MacOS" then\n      tourCtlCheck item 1 of tExtent', part)
        # the box is as wide and as high as the part that is looked at needs
        rect = re.search(r'create button "Combo".*?set the rect of it to "(\d+),(\d+),(\d+),(\d+)"', self.stack, re.S)
        left, top, right, bottom = map(int, rect.groups())
        self.assertGreater(right - left, 40)
        self.assertTrue(20 <= bottom - top <= 30, bottom - top)

    def test_the_option_menu_with_the_focus_and_without(self):
        part = self.step[self.step.index('-- An option menu keeps the keyboard focus'):]
        part = part[:part.index('-- The window colour')]
        # a Mac's option menu takes no keyboard focus, so nothing is held there
        self.assertLess(part.index('if the platform is not "MacOS" then'), part.index('tourGrab "Option"'))
        repo = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
        with open(os.path.join(repo, 'engine', 'src', 'button.cpp'), encoding='utf-8') as f:
            focus = f.read().split('void OXTButton::kfocus()', 1)[1].split('\n}\n', 1)[0]
        self.assertIn('if ((!IsMacLF() || state & CS_SHOW_DEFAULT', focus)
        # the same part of the menu both times, and the focus is given back
        read = 'tourMaxDiff(8, 6, sPixWidth - 50, sPixHeight - 6, tourLum(8, sPixHeight div 2)) into '
        self.assertLess(part.index(read + 'tOff'), part.index('focus on button "Option"'))
        self.assertLess(part.index('focus on button "Option"'), part.index(read + 'tOn'))
        self.assertLess(part.index(read + 'tOn'), part.index('focus on nothing'))
        self.assertIn('tourCtlCheck tOn >= tOff * 0.75, "an option menu that has the focus can be read', part)

        def can_be_read(on, off):
            return on >= off * 0.75
        self.assertFalse(can_be_read(32, 223))
        self.assertTrue(can_be_read(223, 223))
        self.assertTrue(can_be_read(210, 210))

    def test_the_menu_button_after_each_way_to_close_a_menu(self):
        # with the engine of 0.2.9 four of these five checks fail
        check = handler(self.tour, 'command', 'tourCheckMenuButton')
        did = re.findall(r'^   (click at the loc of button "Menu \d"|type numToChar\(27\)|delete stack kMenuButtons|'
                         r'tourCtlCheck the menuButton is (?:empty|the name of button "Menu \d"))',
                         check.replace('\n      delete stack', '\n   delete stack'), re.M)
        self.assertEqual(did, [
            'click at the loc of button "Menu 1"', 'tourCtlCheck the menuButton is the name of button "Menu 1"',
            'type numToChar(27)', 'tourCtlCheck the menuButton is empty',
            'click at the loc of button "Menu 2"', 'tourCtlCheck the menuButton is the name of button "Menu 2"',
            'click at the loc of button "Menu 2"', 'tourCtlCheck the menuButton is empty',
            'delete stack kMenuButtons'])
        # a click opens a menu with the browse tool only, and the key goes to
        # the control with the focus
        self.assertLess(check.index('choose browse tool'), check.index('click at'))
        self.assertLess(check.index('focus on button "Menu 1"'), check.index('type numToChar(27)'))
        self.assertIn('set the traversalOn of it to true', check)
        # what the tour had is given back
        self.assertIn('choose tTool\n   set the defaultStack to tDefault', check)
        # a Mac opens these menus itself, and has no menuButton for them
        part = self.step[self.step.index('-- An option menu keeps the keyboard focus'):]
        part = part[:part.index('-- The window colour')]
        self.assertLess(part.index('if the platform is not "MacOS" then'), part.index('tourCheckMenuButton'))
        self.assertLess(part.index('tourCheckMenuButton'), part.index('\n   end if\n'))


class AnEmptyFieldIsClicked(unittest.TestCase):
    """The step controls, on every system: an empty field that has the focus
    takes a key when it is clicked after a row of a list that takes no focus.
    With the engine of 0.2.10 it takes none, and the step fails."""

    def setUp(self):
        with open(TOUR, encoding='utf-8-sig') as f:
            self.tour = f.read()
        self.check = handler(self.tour, 'command', 'tourCheckEmptyField')

    def test_the_clicks_and_the_keys_in_their_order(self):
        did = re.findall(r'^   (click at .*|type ".*"|put empty into field "Name"|tourCtlCheck [^,]*)', self.check, re.M)
        self.assertEqual(did, [
            'click at the loc of field "Name"', 'type "a"', 'tourCtlCheck tText is "a"', 'put empty into field "Name"',
            'click at item 1 of tLine + 4, (item 2 of tLine + item 4 of tLine) div 2',
            'tourCtlCheck the hilitedLine of field "Rows" is 2',
            'tourCtlCheck the focusedObject is the long id of field "Name"',
            'click at the loc of field "Name"', 'type "b"', 'tourCtlCheck tText is "b"'])

    def test_the_list_takes_no_focus(self):
        for line in ('set the lockText of field "Rows" to true', 'set the listBehavior of field "Rows" to true',
                     'set the traversalOn of field "Rows" to false'):
            self.assertIn(line, self.check)
        # clicks are a user's with the browse tool only
        self.assertLess(self.check.index('choose browse tool'), self.check.index('click at'))

    def test_it_runs_on_every_system_and_gives_back_what_it_had(self):
        step = handler(self.tour, 'on', 'tour_controls')
        # (three spaces: in no block of the step, so not left out on the Mac)
        self.assertIn('\n   end if\n   tourCheckEmptyField\n', step)
        self.assertIn('choose tTool\n   set the defaultStack to tDefault\n   delete stack kEmptyField', self.check)


class LongMenu(unittest.TestCase):
    """The step menu-long: a menu longer than the screen shows, at each end
    where it goes on, an arrow that stands out from the menu. Up to 0.2.10
    Windows painted the menu over both arrows, and on Linux the strip at the
    top was black, the arrow in it too; a dark theme's menu had a black
    arrow at the bottom (luma 0 on 55). With the engine of 0.2.9 the step
    fails on Linux in both appearances, and passes with the arrows as they
    are drawn since."""

    def setUp(self):
        with open(TOUR, encoding='utf-8-sig') as f:
            self.tour = f.read()
        self.step = handler(self.tour, 'on', 'tour_menu_long')
        self.shots = handler(self.tour, 'on', 'tourLongMenuShots')
        self.arrow = handler(self.tour, 'function', 'tourMenuArrow')

    def test_a_step_of_its_own_after_the_other_menus(self):
        steps = [line for line in self.tour.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        self.assertEqual(names.index('menu-long'), names.index('menu-submenu-marks') + 1)

    def test_it_runs_where_the_engine_draws_the_menus(self):
        # Windows too, which has no xdotool: only Linux is skipped without
        self.assertIn('if the platform is "MacOS" then', self.step)
        self.assertNotIn('if the platform is not "Linux" then', self.step)
        self.assertIn('if the platform is "Linux" and shell("command -v xdotool") is empty then', self.step)

    def test_the_three_arrows(self):
        for name, end in (('03p-menu-long', 'bottom'), ('03q-menu-long-scrolled', 'top'),
                          ('03q-menu-long-scrolled', 'bottom')):
            self.assertIn('put tourMenuArrow("%s", "%s") after tFails' % (name, end), self.step)
        self.assertIn('throw "failed:"', self.step)
        # the snapshots are looked at once the menu is closed: reading one
        # makes a stack
        self.assertNotIn('tourMenuArrow', self.shots)
        self.assertIn('tourPressEscape', self.shots)

    def test_the_menu_is_longer_than_it_scrolls(self):
        # the pointer rests on the strip for less than a second, and the
        # menu moves an item in 50 milliseconds: with 200 items it still
        # goes on at both ends
        self.assertIn('repeat with i = 1 to 200', self.step)
        self.assertIn('tourWait 800', self.shots)

    def test_where_the_strips_are(self):
        # the engine leaves MENU_SPACE points of the screen free above and
        # below such a menu, and a strip is MENU_ARROW_SIZE points high
        repo = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
        with open(os.path.join(repo, 'engine', 'src', 'stack.h'), encoding='utf-8') as f:
            header = f.read()
        size = int(re.search(r'#define MENU_ARROW_SIZE\s+(\d+)', header).group(1))
        space = int(re.search(r'#define MENU_SPACE\s+(\d+)', header).group(1))
        self.assertEqual((size, space), (16, 8))
        # the ten rows that are read, clear of the menu's edge, hold the six
        # rows of the arrow (clipmenu: 4 to 9 points from the menu's end)
        self.assertIn('if pEnd is "top" then put 8 + 3 into tFirst', self.arrow)
        self.assertIn('else put tHeight - 8 - 12 into tFirst', self.arrow)
        with open(os.path.join(repo, 'engine', 'src', 'stack2.cpp'), encoding='utf-8') as f:
            clip = f.read().split('void OXTStack::clipmenu(', 1)[1].split('\n}\n', 1)[0]
        self.assertIn('p[0].y = 4;', clip)
        self.assertIn('p[1].y = p[2].y = 9;', clip)
        self.assertIn('p[0].y = rect.height - 4;', clip)
        self.assertIn('p[1].y = p[2].y = rect.height - 9;', clip)
        # the pointer goes into the strip at the bottom
        for up in re.findall(r'item 4 of tArea - (\d+)\)\n', self.shots):
            self.assertTrue(space < int(up) <= space + size, up)

    def test_what_counts_as_an_arrow(self):
        self.assertIn('if abs(tStripLuma - tMenuLuma) > 16 then', self.arrow)
        self.assertIn('- tStripLuma) > 127 then add 1 to tRow', self.arrow)
        self.assertIn('if pEnd is "bottom" then put tourReversed(tRows) into tRows', self.arrow)

        def is_arrow(rows):
            return 3 <= len(rows) <= 7 and rows[0] <= 4 and 5 <= rows[-1] <= 14
        self.assertIn('if the number of items of tRows < 3 or the number of items of tRows > 7 or item 1 of tRows > 4 or',
                      self.arrow)
        self.assertIn('item -1 of tRows < 5 or item -1 of tRows > 14 then', self.arrow)
        # as the engine draws it, and what it drew before
        self.assertTrue(is_arrow([1, 3, 5, 7, 9]))
        self.assertFalse(is_arrow([]))
        # a line of text cut off by the strip, or a black bar
        self.assertFalse(is_arrow([60, 72, 41, 38, 66]))
        self.assertFalse(is_arrow([150] * 10))


class InspectorTabClicks(unittest.TestCase):
    """inspector-tabs clicks the icons in the Inspector's header with the
    system's mouse and reads the section shown. It read 1.5 s after each
    click, and on macOS 26 (#340's run 41757813518, 4 November) it read
    "Effects" after the click on Icons. That click came after the step's
    20-second watchdog, whose full-screen shot ran inside the step's
    "wait ... with messages" and used up the wait: the click was handled
    after the read. (The same job passed on a re-run.) The step now waits
    for the section, a quarter second at a time, each time back through
    the event loop, for up to 6 s; a click that never shows its section
    still fails. tourClickWorks waits the same way for its button's
    mouseUp, since a late one there would leave the header unclicked
    without a failure."""

    def setUp(self):
        with open(TOUR, encoding='utf-8-sig') as f:
            self.script = f.read()

    def test_the_step_waits_for_the_section_it_clicked(self):
        step = handler(self.script, 'on', 'tour_inspector_tabs')
        self.assertIn('put tourInspectorSectionAfterClick(tPI, tLabel, 6000) into tShown', step)
        # not a fixed wait and then one read
        self.assertNotIn('dispatch function "inspectorSectionGetName"', step)

    def test_a_click_that_never_shows_its_section_still_fails(self):
        step = handler(self.script, 'on', 'tour_inspector_tabs')
        self.assertIn('if tShown is not tLabel then', step)
        self.assertIn('throw "a click on a section\'s icon in the inspector\'s header did not show it', step)

    def test_the_wait_goes_back_through_the_event_loop_each_time(self):
        wait = handler(self.script, 'function', 'tourInspectorSectionAfterClick')
        loop = wait.split('repeat', 1)[1].split('end repeat', 1)[0]
        self.assertIn('tourWait 250', loop)
        self.assertIn('dispatch function "inspectorSectionGetName" to stack pStack', loop)
        self.assertIn('if tShown is pSection then exit repeat', loop)
        # counted in turns of the loop, not by the clock, which a watchdog
        # inside a turn would run down
        self.assertIn('repeat (pMilliseconds div 250) times', wait)

    def test_the_click_check_waits_for_the_mouseUp(self):
        check = handler(self.script, 'function', 'tourClickWorks')
        after = check.split('tourClick item 1 of tLoc, item 2 of tLoc', 1)[1]
        loop = after.split('end repeat', 1)[0]
        self.assertIn('repeat 24 times', loop)
        self.assertIn('tourWait 250', loop)
        self.assertIn('if the cTourClicked of button "Click" of card 1 of stack tStack is true then exit repeat', loop)


class MenuBuilderBareBoxes(unittest.TestCase):
    # On macOS's dark appearance the Menu Builder drew a light grey box
    # after each Mnemonic option menu: an opaque button, 18 by 10, whose
    # icon (200606) no stack has. The menu-builder step must fail on such a
    # button, and the stack patch must make both transparent.

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.tour = f.read()

    def test_the_step_looks_for_bare_boxes(self):
        step = self.tour.split('on tour_menu_builder', 1)[1].split('end tour_menu_builder', 1)[0]
        self.assertIn('put tourBareBoxes(tMM) after tFails', step)

    def test_a_bare_box_is_an_opaque_button_with_nothing_on_it(self):
        check = self.tour.split('function tourBareBoxes', 1)[1].split('end tourBareBoxes', 1)[0]
        self.assertIn('if not tourControlShown(tId) then next repeat', check)
        self.assertIn('if not the opaque of tId or the showBorder of tId then next repeat', check)
        # the theme draws these styles, and a swatch has a colour of its own
        self.assertIn('"menu,checkbox,radioButton,standard"', check)
        self.assertIn('if the backColor of tId is not empty or the backPattern of tId is not empty then next repeat', check)
        self.assertIn('tourIconFound(the icon of tId, pStack)', check)
        found = self.tour.split('function tourIconFound', 1)[1].split('end tourIconFound', 1)[0]
        self.assertIn('if pIcon is empty or pIcon is 0 then return false', found)
        self.assertIn('there is an image id pIcon of stack tStack', found)

    def test_the_patch_makes_both_buttons_transparent(self):
        path = os.path.join(os.path.dirname(TOUR), '..', 'oxt', 'ide-stack-patches',
                            'revmenumanager-mnemonic-boxes.txt')
        with open(path, encoding='utf-8') as f:
            lines = [line for line in f.read().splitlines() if line and not line.startswith('#')]
        self.assertEqual(lines[0], 'file: Toolset/palettes/revmenumanager.rev')
        for button in ('4886', '4868'):
            at = lines.index('object: button id %s of card "Menu Manager"' % button)
            self.assertEqual(lines[at + 1:at + 7], ['property: style', 'from: opaque', 'to: transparent',
                                                    'property: opaque', 'from: true', 'to: false'])
        # these two buttons and nothing else
        self.assertEqual(len([line for line in lines if line.startswith('object:')]), 2)


if __name__ == '__main__':
    unittest.main()


class DictionaryPage(unittest.TestCase):
    """LiveCode's Dictionary opened blank on Windows in the dark appearance
    (the tour's 13-dictionary, rc.6.11 to rc.6.15) while the step passed:
    its checks read the page, not the screen. The step now reads the
    page's part of the screen, and fails when it is one colour, after the
    snapshot that shows it."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.script = f.read()

    def test_the_step_reads_the_screen_and_fails_after_the_snapshot(self):
        step = handler(self.script, 'on', 'tour_dictionary')
        read = step.index('tourDictionaryBlank(tNew, "as it opened")')
        shot = step.index('tourShotStack tNew, "13-dictionary"')
        throw = step.index('if tBlank is not empty then throw tBlank')
        self.assertLess(read, shot)
        self.assertLess(shot, throw)

    def test_a_failed_check_closes_the_dictionary_for_the_next_step(self):
        # left open, the next step (guides) saw no new window and failed
        # too, "no dictionary window opened" (the nightly of 2026-12-12)
        step = handler(self.script, 'on', 'tour_dictionary')
        caught = step.index('catch tError')
        shot = step.index('tourShotScreen "zz-dictionary-failed"', caught)
        close = step.index('then close stack tNew', caught)
        rethrow = step.index('throw tError', caught)
        self.assertLess(step.index('tourDictionaryHistory tNew'), caught)
        self.assertLess(shot, close)
        self.assertLess(close, rethrow)

    def test_the_page_is_asked_again_when_it_does_not_answer(self):
        # a script run in a page the widget is loading or leaving is lost
        # with it: the guides step failed so on Linux
        report = handler(self.script, 'function', 'tourPageReport')
        self.assertIn('repeat with tTry = 1 to 3', report)
        self.assertIn('if sReport is not empty then exit repeat\n      if tError', report)
        self.assertLess(report.index('end repeat\n   put sReport into tData'),
                        report.index('set the javascriptHandlers of widget "Dictionary" of stack pStack to tHandlers\n'))

    def test_the_guides_wait_for_their_page_and_close_on_failure(self):
        step = handler(self.script, 'on', 'tour_guides')
        shown = step.index('dispatch "showGuides" to stack tNew')
        self.assertLess(shown, step.index('if tourGuidesPageIn(tNew) then exit repeat'))
        self.assertIn("typeof tUserGuideData==='undefined'", step)
        self.assertIn('close stack tNew\n      throw "the guides: the page did not report them"', step)
        self.assertIn('"documentation"', handler(self.script, 'function', 'tourGuidesPageIn'))

    def test_one_colour_is_blank(self):
        blank = handler(self.script, 'function', 'tourDictionaryBlank')
        self.assertIn('tourDictionarySpread(pStack)', blank)
        self.assertIn('if tSpread >= 48 then return empty', blank)
        self.assertIn('tourUnlockScreen', blank)

    def test_the_tools_palette_is_left_out(self):
        spread = handler(self.script, 'function', 'tourDictionarySpread')
        self.assertIn('the contentRect of stack pStack', spread)
        self.assertIn('the effective rect of stack "revTools"', spread)
        self.assertIn('import snapshot from rect tRect', spread)


class AppBrowser(unittest.TestCase):
    """The Application Browser (the App Browser plugin), which the tour did
    not open until rc.6.17: it listed itself among the user's stacks, its
    lists were in 11 points (richmond62, openxtalk.org p=26048), and its
    names were mid grey, 4 to 1 on its white list. The step fails on
    rc.6.16's IDE, light and dark ("lists itself"), and passes with
    rc.6.17's (10.4 to 1 light, 9.8 to 1 dark on Linux)."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.script = f.read()
        self.step = handler(self.script, 'on', 'tour_app_browser')

    def test_a_step_after_the_project_browser(self):
        steps = [line for line in self.script.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        self.assertEqual(names.index('app-browser'), names.index('project-browser') + 1)

    def test_it_opens_the_plugin_as_the_menu_does(self):
        self.assertIn('revIDEOpenPlugin tStack', self.step)
        self.assertIn('go stack kSample', self.step)

    def test_the_shot_before_the_checks(self):
        shot = self.step.index('tourShotStack tStack, "12b-app-browser"')
        for throw in ('throw "the App Browser does not list the stack"',
                      'throw "the App Browser lists itself among the user\'s stacks"',
                      'not 13"', 'do not read on its list'):
            self.assertLess(shot, self.step.index(throw), throw)

    def test_it_must_not_list_itself(self):
        self.assertIn('if tStack is among the lines of tListed then', self.step)
        # a stack's line is one with no card number
        self.assertIn('if word 1 to -1 of item 2 of it is empty then', self.step)

    def test_its_lists_in_13_points(self):
        self.assertIn('the textSize of field "Cards" of card 1 of stack tStack is not 13', self.step)
        self.assertIn('the textSize of field "Controls" of card 1 of stack tStack is not 13', self.step)

    def test_its_names_read_on_its_list_as_drawn(self):
        # the list's colour from the screen, inside its scroll bars, and
        # the names' colour against it at 4.5 to 1
        self.assertIn('import snapshot from rect tRect', self.step)
        self.assertIn('subtract the scrollbarWidth of field "Cards" of card 1 of stack tStack from item 3 of tRect',
                      self.step)
        self.assertIn('put tourRGB(the effective linkColor of stack tStack) into tLink', self.step)
        self.assertIn('put tourContrast(tLink, tBack) into tRatio', self.step)
        self.assertIn('if tRatio < 4.5 then', self.step)

    def test_contrast_of_rc616s_and_rc617s_colours(self):
        def lum(c):
            out = []
            for v in c:
                v = v / 255
                out.append(v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4)
            return 0.2126 * out[0] + 0.7152 * out[1] + 0.0722 * out[2]

        def ratio(a, b):
            la, lb = lum(a), lum(b)
            return round((max(la, lb) + 0.05) / (min(la, lb) + 0.05), 2)
        # the plugin's own mid grey on its white list: under 4.5
        self.assertLess(ratio((127, 127, 127), (255, 255, 255)), 4.5)
        # rc.6.17's dark grey on white, and light grey on Linux's dark list
        self.assertEqual(ratio((64, 64, 64), (255, 255, 255)), 10.37)
        self.assertEqual(ratio((208, 208, 208), (35, 39, 41)), 9.77)


class CardNavigator(unittest.TestCase):
    """The Card Navigator (Tools > Card Navigator, the stack "Card
    Navigator" of navigatorIDE.oxtstack) is one of the IDE's windows. Its
    name does not begin with "rev", so until rc.6.17 the lists of the
    user's stacks showed it (OpenXTalkPaul, openxtalk.org p=26111). The
    step fails on rc.6.16's IDE and passes with rc.6.17's."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.step = handler(f.read(), 'on', 'tour_navigator')

    def test_it_opens_as_the_menu_does(self):
        self.assertIn('send "mbOpenNavigator" to stack "revMenuBar"', self.step)

    def test_not_among_the_users_stacks(self):
        self.assertIn('if tNew is among the lines of revFilterStacksList(the mainStacks) then', self.step)
        self.assertIn('throw "the IDE lists the Card Navigator among the user\'s stacks"', self.step)

    def test_the_shot_first_and_the_window_closed_either_way(self):
        shot = self.step.index('tourShotStack tNew, "23-navigator"')
        check = self.step.index('revFilterStacksList')
        self.assertLess(shot, check)
        thrown = self.step.index('throw "the IDE lists')
        self.assertLess(self.step.rindex('close stack tNew', 0, thrown), thrown)
        self.assertGreater(self.step.rindex('close stack tNew'), thrown)


class CardNavigatorClone(unittest.TestCase):
    """The Card Navigator's "Clone Card" (OpenXTalkPaul, openxtalk.org
    p=26111: a flip-book is made card by card). The step clicks it on a
    stack of two cards and checks the copy: card 2, in front, with the
    first card's field, the old second card now third, the default stack
    as it was. It fails on 0.2.7's navigator, which has no such button."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            script = f.read()
        self.step = handler(script, 'on', 'tour_navigator')
        self.check = handler(script, 'function', 'tourNavigatorClone')

    def test_the_step_runs_it_and_closes_the_window_first(self):
        run = self.step.index('put tourNavigatorClone(tNew) into tFail')
        closed = self.step.index('close stack tNew', run)
        self.assertLess(closed, self.step.index('if tFail is not empty then throw tFail'))

    def test_a_click_on_the_button(self):
        self.assertIn('if there is not a button "Clone Card" of stack pNav then return', self.check)
        self.assertIn('put tStack into field "stackName" of stack pNav', self.check)
        self.assertIn('send "mouseDown" to button "Clone Card" of stack pNav', self.check)
        # the first card in front, so the copy goes between the two
        self.assertLess(self.check.index('go card 1 of stack tStack'), self.check.index('send "mouseDown"'))

    def test_what_it_checks(self):
        for part in ('if the number of cards of stack tStack is not 3 then',
                     'else if the number of this card of stack tStack is not 2 then',
                     'field 1 of card 2 of stack tStack is not "frame 1"',
                     'else if the short name of card 2 of stack tStack is not "Frame 1001" then',
                     'else if the short name of card 3 of stack tStack is not "second" then',
                     'else if the defaultStack is not tDefault then'):
            self.assertIn(part, self.check)
        # its scratch stack is gone either way
        self.assertLess(self.check.index('delete stack tStack'), self.check.index('return tFail'))

    def test_show_all_follows_a_clone_that_works(self):
        clone = self.step.index('put tourNavigatorClone(tNew) into tFail')
        show = self.step.index('if tFail is empty then put tourNavigatorShowAll(tNew) into tFail')
        self.assertLess(clone, show)
        self.assertLess(show, self.step.index('close stack tNew', show))

    def test_the_button_works_round_the_locked_window(self):
        # the engine will not clone a card while a stack that cannot be
        # changed (the navigator) is the default stack
        text = read_navigator_script(1029)
        self.assertIn('button "Clone Card" (id 1029)', text)
        set_default = text.index('set the defaultStack to tStack')
        # by its id: the currentCard of a named card is its name
        clone = text.index('clone card id (the short id of this card of stack tStack) of stack tStack')
        self.assertNotIn('currentCard', text)
        restore = text.index('set the defaultStack to tDefault', clone)
        self.assertLess(set_default, clone)
        self.assertLess(clone, restore)
        self.assertIn('if tDefault is not empty then set the defaultStack to tDefault', text[restore + 1:])


class CardNavigatorShowAll(unittest.TestCase):
    """The Card Navigator's "Show All" (OpenXTalkPaul, p=26111: "show all
    cards" flipping as HyperCard's did; the engine's goes through the
    cards too fast to see, and is left as it is). The step clicks it on
    four coloured cards: each opens in turn, at least 50 ms apart, the
    screen showing each, and it comes back to the first. It fails on
    0.2.7's navigator, which has no such button."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            script = f.read()
        self.check = handler(script, 'function', 'tourNavigatorShowAll')
        self.seen = handler(script, 'on', 'tourShowAllSeen')
        self.button = read_navigator_script(1030)

    def test_a_click_on_the_button(self):
        self.assertIn('if there is not a button "Show All" of stack pNav then return', self.check)
        self.assertIn('send "mouseDown" to button "Show All" of stack pNav', self.check)
        self.assertLess(self.check.index('go card 1 of stack tStack'), self.check.index('send "mouseDown"'))

    def test_what_it_checks(self):
        for part in ('if the number of lines of sShowAllSeen is not 4 then',
                     'else if the short name of this card of stack tStack is not "red" then',
                     'else if the defaultStack is not tDefault then',
                     'put (i mod 4) + 1 into tWant',
                     'if item 3 of tLine is not tPrevious and item 3 of tLine is not item 1 of tLine then',
                     'if tWhen is not empty and item 2 of tLine - tWhen < 50 then'):
            self.assertIn(part, self.check)
        self.assertLess(self.check.index('delete stack tStack'),
                        self.check.index('if tFail is not empty then return tFail'))
        # the stack's openCard reads the screen at the middle of its window
        self.assertIn('send " & quote & "tourShowAllSeen" & quote & " to stack', self.check)
        self.assertIn('put tourPixelAt((item 1 of tRect + item 3 of tRect) div 2, '
                      '(item 2 of tRect + item 4 of tRect) div 2) into tPixel', self.seen)
        self.assertIn('& the milliseconds &', self.seen)

    def test_the_row_fits(self):
        self.assertIn('repeat for each item tButton in "New Card,Clone Card,Show All,Delete Card"', self.check)
        self.assertIn('if tLast > the width of stack pNav then return', self.check)

    def test_the_button(self):
        self.assertIn('button "Show All" (id 1030)', self.button)
        loop = self.button.index('repeat the number of cards of stack tStack times')
        self.assertLess(self.button.index('set the defaultStack to tStack'), loop)
        self.assertIn('show 1 card', self.button[loop:])
        self.assertIn('wait 66 milliseconds', self.button[loop:])
        self.assertIn('set the defaultStack to tDefault', self.button[loop:])
        # the engine's command is not changed
        self.assertNotIn('show all cards\n', self.button)


def read_navigator_script(object_id):
    path = os.path.join(os.path.dirname(TOUR), '..', '..', 'stack-scripts', 'ide', 'Toolset', 'palettes',
                        'navigatorIDE.oxtstack.bst', 'scripts',
                        'stack_Card_Navigator_button_id_%d.livecodescript' % object_id)
    with open(path, encoding='utf-8') as f:
        return f.read()


class IDEStacks(unittest.TestCase):
    """After the tour has opened nearly every window, no stack in memory
    from the IDE's own folders is among the user's stacks as the IDE lists
    them (revFilterStacksList). On rc.6.16's IDE the step found four: the
    App Browser, the Card Navigator (openxtalk.org p=26111), userguides
    and allguides; it passes with rc.6.17's."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.script = f.read()
        self.step = handler(self.script, 'on', 'tour_ide_stacks')

    def test_late_in_the_tour(self):
        steps = [line for line in self.script.splitlines() if line.startswith('constant kSteps')][0]
        names = steps.split('"')[1].split(',')
        # then only the Mac's default button in the background, which
        # leaves the IDE behind the Finder (test_mac_default_label.py)
        self.assertEqual(names[-3:], ['ide-stacks', 'screen-end', 'background-default'])
        for opened in ('app-browser', 'navigator', 'guides', 'learn', 'home-places', 'about', 'release-notes'):
            self.assertLess(names.index(opened), names.index('ide-stacks'), opened)

    def test_every_stack_from_the_ides_folders(self):
        self.assertIn('put revEnvironmentToolsetPath() & slash into tToolset', self.step)
        self.assertIn('put revEnvironmentPluginsPath() & slash into tPlugins', self.step)
        self.assertIn('repeat for each line tStack in the mainStacks', self.step)
        self.assertIn('if tStack is among the lines of revFilterStacksList(tStack) then', self.step)

    def test_it_fails_naming_them(self):
        self.assertIn('throw "the IDE lists its own stacks among the user\'s:" && char 1 to -3 of tWrong', self.step)


class DictionaryFitsItsPage(unittest.TestCase):
    """The fix for the blank Dictionary: the browser widget, set to
    0,0,0,0 as the window opens, is fitted to the window once it is open,
    not only on a resizeStack or browserNavigateComplete (neither came on
    Windows for a window that opened at the width it had: its widget read
    0,0,1,1, and a resizeStack drew the page)."""

    BEHAVIOR = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'ide', 'Toolset',
                            'palettes', 'dictionary', 'behaviors', 'revdictionarybehavior.livecodescript')

    def setUp(self):
        with open(self.BEHAVIOR, encoding='utf-8-sig') as f:
            self.script = f.read()

    def test_open_stack_fits_the_page_once_the_window_is_open(self):
        open_stack = handler(self.script, 'on', 'openStack')
        self.assertIn('set the rect of widget "Dictionary" of me to 0,0,0,0', open_stack)
        fit = open_stack.index('send "dictFitPage" to me in 0 milliseconds')
        self.assertGreater(fit, open_stack.index('unlock screen'))

    def test_the_fit_is_the_resize(self):
        fit = handler(self.script, 'on', 'dictFitPage')
        self.assertIn('if the mode of me is not 0 then', fit)
        self.assertIn('resizeStack', fit)
        self.assertIn('set the rect of widget "Dictionary" of me to the contentRect of me',
                      handler(self.script, 'on', 'resizeStack'))


class ClosedWindowOffTheScreen(unittest.TestCase):
    """The icon chooser closed by the icon-picker step, still fading out
    (macOS's close animation), showed through the svg-paths step's
    picture, whose window opens where the chooser was (the GM's 84516291,
    mac-universal-arm64 light 04g-svg-paths). The step now waits until
    the screen where the chooser was has stopped changing, and records
    whether it was still the same a second later."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.tour = f.read()

    def test_the_chooser_is_waited_for_after_it_closes(self):
        fails = handler(self.tour, 'function', 'tourIconChooserFails')
        close = fails.index('close stack tChooser')
        rect = fails.index('put the rect of stack tChooser into')
        still = fails.index('tourScreenStill ')
        self.assertLess(rect, close)
        self.assertGreater(still, close)
        self.assertLess(still, fails.index('return tFails'))

    def test_the_wait_ends_on_a_still_screen_and_is_checked(self):
        still = handler(self.tour, 'command', 'tourScreenStill')
        # successive pictures of the rect compared, not a fixed sleep
        self.assertIn('export snapshot from rect pRect to tNow as PNG', still)
        self.assertIn('if tNow is tLast then', still)
        # the inner if is a block: a one-line if followed by the outer if's
        # else took that else, the handler did not compile, and the whole
        # tour script never started (#449's first builds, Windows and Linux)
        self.assertRegex(still, r'if tStill >= kStillFor then\n\s+exit repeat\n\s+end if\n\s+else\n')
        self.assertIn('kStillMax', still)
        # and one taken a second later compared with the last, in the log
        self.assertIn('tourWait 1000', still)
        self.assertIn('the same a second later:', still)
        self.assertIn('(tLater is tLast)', still)
        consts = dict(re.findall(r'^constant (kStill\w+) = (\d+)$', self.tour, re.M))
        self.assertGreaterEqual(int(consts['kStillFor']), 300)  # longer than macOS's fade
        self.assertLess(int(consts['kStillFor']), int(consts['kStillMax']))


class TheErrorWindowOverTheWideSearch(unittest.TestCase):
    """20b-search-wide showed Find and Replace with the error window over
    half of it, on every system: the library that the step
    extension-builder-errors leaves in memory does not compile, which the
    IDE tells of once, when the Project Browser first asks for its script,
    several steps later. The step closes that window before the picture,
    and says so; an error in anything else fails it."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.tour = f.read()

    def test_it_is_closed_before_the_picture(self):
        step = handler(self.tour, 'on', 'tour_search_wide')
        closed = step.index('put tourErrorClosed() into tSaid')
        # (at its size, once the search and the new stack are there)
        self.assertLess(step.index('set the rect of stack tStack to 60, 60, 60 + word 1 of tSize, 60 + word 2 of tSize'), closed)
        self.assertLess(closed, step.index('tourShotStack tStack, "20b-search-wide"'))

    def test_it_is_told_and_no_other_error_is_passed_over(self):
        step = handler(self.tour, 'on', 'tour_search_wide')
        self.assertRegex(step, r'tourRecord "INFO search-wide: the error window [^"]*" && tSaid\n')
        self.assertIn('if "org.openxtalk.tour.brokenlib" is not in tSaid then put "an error was shown:" && tSaid & return after tFails', step)
        self.assertIn('put "org.openxtalk.tour.brokenlib" into tName', handler(self.tour, 'on', 'tour_extension_builder_errors'))
        closes = handler(self.tour, 'function', 'tourErrorClosed')
        self.assertLess(closes.index('into tSaid'), closes.index('close stack "revErrorDisplay"'))


class MenuCheckWaitsForTheMenuBarsOwnBuild(unittest.TestCase):
    """oxtMenubarBuildMenus does nothing while a build of it waits, and on a
    Mac a selection sends one (ideSelectedObjectChanged, then a build in
    1 ms). On an Intel Mac runner (#478, a50a3a04) svg-import's menu check
    asked for its build while that one waited, and read the Object menu of
    the selection before. The check now waits until no build, nor the
    message that leads to one, waits."""

    def setUp(self):
        with open(TOUR, encoding='utf-8') as f:
            self.tour = f.read()
        with open(os.path.join(os.path.dirname(TOUR), '..', '..', 'ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript'),
                  encoding='utf-8') as f:
            self.menubar = f.read()

    def test_the_menu_bar_still_skips_a_build_while_one_waits(self):
        # what the wait is for: if this guard goes, so can the wait. (A
        # build asked for with pNow true, by the menu bar group's own
        # mouseDown before an accelerator or a macOS menu, is not skipped;
        # the check's dispatch passes nothing, so a build waiting still
        # skips it)
        self.assertIn('if pNow is not true and the pendingmessages contains "oxtMenubarBuildMenus" then exit oxtMenubarBuildMenus',
                      self.menubar)
        check = handler(self.tour, 'function', 'tourSvgMenuCheck')
        self.assertIn('dispatch "revMenubarBuildMenus" to stack "revMenuBar"\n', check)

    def test_the_check_waits_before_it_asks_for_the_build(self):
        check = handler(self.tour, 'function', 'tourSvgMenuCheck')
        settled = check.index('tourMenuBuildSettled pWhat')
        self.assertGreater(settled, check.index('revIDESelectObjects pObjects'))
        self.assertLess(settled, check.index('dispatch "revMenubarBuildMenus" to stack "revMenuBar"'))

    def test_the_wait_looks_for_the_build_and_its_message(self):
        waiting = handler(self.tour, 'function', 'tourMenuBuildWaiting')
        self.assertIn('repeat for each line tLine in the pendingMessages', waiting)
        self.assertIn('"oxtMenubarBuildMenus,revMenubarBuildMenus,ideMessageSend"', waiting)
        settled = handler(self.tour, 'command', 'tourMenuBuildSettled')
        self.assertIn('wait 100 milliseconds with messages', settled)
        # bounded, and a wait that ran out is recorded
        self.assertIn('repeat with tTry = 1 to 30', settled)
        self.assertIn('tourRecord "INFO svg-menu with" && pWhat', settled)
