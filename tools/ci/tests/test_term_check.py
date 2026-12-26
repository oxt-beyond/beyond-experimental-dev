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
engine's own calls of the display are ones a TERM waits for.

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
    """The event loop's calls of the display's, and the drawing's."""

    HOLD = 'MCLinuxTermHold t_hold'

    def test_the_calls_that_a_term_waits_for(self):
        for name, start in (('lnxdcs.cpp', 'void MCScreenDC::sync('),
                            ('lnxdcs.cpp', 'void MCScreenDC::flush('),
                            ('lnxdclnx.cpp', 'void MCScreenDC::EnqueueGdkEvents('),
                            ('lnxstack.cpp', 'void MCX11PutImage(')):
            self.assertIn(self.HOLD, function(read('engine', 'src', name), start), start)

    def test_the_event_loop_has_no_other(self):
        loop = function(read('engine', 'src', 'lnxdce.cpp'), 'Boolean MCScreenDC::wait(')
        self.assertRegex(loop, r'%s;\s*DoRunloopActions\(\);\s*\}' % self.HOLD)
        self.assertEqual(re.findall(r'\bg[dt]k_\w+\(', loop), ['gdk_x11_display_get_xdisplay('])

    def test_a_term_that_waited_can_end_the_loop(self):
        loop = function(read('engine', 'src', 'lnxdce.cpp'), 'Boolean MCScreenDC::wait(')
        self.assertRegex(loop, r'sync\(DNULL\);\s*//[^\n]*\n\s*if \(MCquit\)\s*break;\s*done = m_clock->Wait\(')


class WorkflowTest(unittest.TestCase):
    def test_build_linux_runs_it(self):
        command = 'python3 tools/ci/term_check.py --engine "$OXT_ROOT/Runtime/Linux/$folder/Standalone"'
        self.assertTrue(command in read('.github', 'workflows', 'build-linux.yml'), command)


if __name__ == '__main__':
    unittest.main()
