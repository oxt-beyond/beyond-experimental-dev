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

"""tools/ci/term_check.py: how it judges the way an engine ended, that its
stack knows every case's mode, that Build (Linux) runs it, and that the
engine answers a TERM where a script can run, in all its loops, and not in
the signal's handler.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import signal
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.dirname(HERE))

import term_check as tc  # noqa: E402


def read(*names):
    with open(os.path.join(ROOT, *names), encoding='utf-8') as f:
        return f.read()


def function(source, start):
    """The text of the function whose definition starts with this line."""
    at = source.index('\n' + start) + 1
    return source[at:source.index('\n}\n', at) + 3]


class JudgeTest(unittest.TestCase):
    def test_as_expected(self):
        self.assertEqual(tc.judge(['READY', 'ASKED 1', 'ANSWERED 1'], tc.ONCE, 255, [15]), '')

    def test_an_engine_that_hangs_in_the_answer(self):
        wrong = tc.judge(['READY', 'ASKED 1'], tc.ONCE, None, [])
        self.assertIn('the engine did not end', wrong)
        self.assertIn('the stack wrote READY, ASKED 1, not READY, ASKED 1, ANSWERED 1', wrong)

    def test_an_engine_that_did_not_ask(self):
        self.assertIn('the stack wrote READY, not', tc.judge(['READY'], tc.ONCE, 255, [15]))

    def test_where_many_lines_go_wrong(self):
        many = ['READY'] + tc.MANY_TIMES
        self.assertEqual(tc.compare(many, many), '')
        self.assertEqual(tc.compare(many[:4], many), 'after 4 lines the stack wrote nothing, not ANSWERED 2')
        self.assertEqual(tc.compare(many[:4] + ['LOST the result'] + many[4:], many),
                         'after 4 lines the stack wrote LOST the result, not ANSWERED 2')
        self.assertEqual(tc.compare(many + ['ASKED 101'], many), 'after 201 lines the stack wrote ASKED 101, not nothing')

    def test_a_crash_is_not_an_end(self):
        self.assertEqual(tc.judge(['READY'], [], -signal.SIGSEGV, []), 'the engine ended with -11, not 255')
        # ... nor one that the engine sees, which ends with the same code
        self.assertEqual(tc.judge(['READY'], [], 255, [15, 11]),
                         'the engine said that it ended on signal 15, then 11, not on 15, once')
        self.assertIn('on signal (nothing), not on 15', tc.judge(['READY'], [], 255, []))

    def test_a_quit_is_not_the_end_a_term_has(self):
        self.assertEqual(tc.judge(['READY'], [], 0, []), 'the engine ended with 0, not 255')


class ThreadTest(unittest.TestCase):
    def test_which_threads_take_the_signal(self):
        # (bit 14 is SIGTERM, 15)
        self.assertTrue(tc.takes('Name:\tpool\nSigBlk:\t0000000000000000\n', signal.SIGTERM))
        self.assertTrue(tc.takes('SigBlk:\tffffffffffffbfff\n', signal.SIGTERM))
        self.assertFalse(tc.takes('SigBlk:\t0000000000004000\n', signal.SIGTERM))
        self.assertFalse(tc.takes('Name:\tpool\n', signal.SIGTERM))


class StackTest(unittest.TestCase):
    def test_the_stack_knows_every_mode(self):
        script = read('tools', 'ci', 'term-check.livecodescript')
        described = re.findall(r'^--   (\w+) {2,}\S', script, re.M)
        self.assertEqual(sorted(set(mode for mode, _, _ in tc.CASES.values())), sorted(described))
        for mode in described:
            if mode != 'refuse':
                self.assertIn(mode, script.split('local sMode', 1)[1], mode)

    def test_every_case_is_explained(self):
        for name in tc.CASES:
            self.assertRegex(tc.__doc__, r'(?m)^  %s {2,}\S' % name)


class EngineTest(unittest.TestCase):
    """Where the engine answers a TERM: these fail in one case of many when
    they are wrong, or in a loop that no check here can start."""

    def source(self, name):
        # (without the lines that are only a comment)
        return re.sub(r'(?m)^\s*//.*\n', '', read('engine', 'src', name))

    def test_the_handler_only_makes_a_note(self):
        handler = function(self.source('dsklnx.cpp'), 'static void handle_signal(')
        self.assertRegex(handler, r'case SIGTERM:\s*note_end_signal\(sig\);\s*break;')
        self.assertNotRegex(handler, r'(?<!_)exit\(')
        note = function(self.source('dsklnx.cpp'), 'static void note_end_signal(')
        self.assertEqual(sorted(set(re.findall(r'(\w+)\(', note)) - {'if'}),
                         ['OXTActionsSchedule', 'X_is_closing', 'clock_seconds', 'note_end_signal', 'set_timer'])

    def test_both_event_loops_answer_it(self):
        for name, start in (('lnxdce.cpp', 'Boolean OXTScreenDC::wait('),
                            ('uidc.cpp', 'Boolean OXTUIDC::waitwithinput(')):
            loop = function(self.source(name), start)
            self.assertIn('bool t_signalled = siguser();', loop, start)
            # (its script can have sent a message that is due now)
            self.assertRegex(loop, r'm_clock->Wait\(donepending \|\| t_dispatched \|\| t_signalled \? 0 : ', start)
        # (every wait of an engine without windows comes to that one)
        for start in ('Boolean OXTUIDC::wait(', 'Boolean OXTUIDC::waitforscript('):
            self.assertRegex(function(self.source('uidc.cpp'), start), r'return wait(withinput)?\(duration, dispatch, anyevent', start)

    def test_so_does_every_loop_of_its_own(self):
        for name in sorted(os.listdir(os.path.join(ROOT, 'engine', 'src'))):
            if not name.endswith('.cpp'):
                continue
            source = self.source(name)
            for before in re.findall(r'(.*)\n\s*g_main_context_iteration\(NULL, TRUE\)', source):
                self.assertIn(before.strip(), ('siguser();', 'OXTS_answerendsignal();'), name)
        dialogs = self.source('lnxans.cpp')
        self.assertIn('OXTS_answerendsignal();', function(dialogs, 'static gboolean gtk_idle_callback'))
        for before in dialogs.split('gtk_dialog_run(')[:-1]:
            self.assertIn('g_timeout_add(100, gtk_idle_callback, NULL);', before[before.rindex('\n{\n'):])

    def test_a_statement_in_a_browsers_loop_does_not(self):
        hold = 'OXTLinuxTermHold t_hold;'
        self.assertIn(hold, function(self.source('lnx-eventqueue.cpp'), 'void OXTScreenDC::EnqueueGdkEvents('))
        self.assertRegex(function(self.source('lnxdce.cpp'), 'Boolean OXTScreenDC::wait('),
                         r'%s\s*DoRunloopActions\(\);\s*\}' % hold)


class WorkflowTest(unittest.TestCase):
    def test_build_linux_runs_it(self):
        command = 'python3 tools/ci/term_check.py --engine "$OXT_ROOT/Runtime/Linux/$folder/Standalone"'
        self.assertTrue(command in read('.github', 'workflows', 'build-linux.yml'), command)


if __name__ == '__main__':
    unittest.main()
