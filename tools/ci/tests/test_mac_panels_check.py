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

"""tools/ci/mac_panels_check.py without a Mac: how it answers the panels of a script,
with stand-ins for the engine and for the screen, and that the Mac builds run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import queue
import sys
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(HERE, '..'))
import mac_panels_check as mpc  # noqa: E402
from clipboard_exchange import Wrong  # noqa: E402


class Screen:
    """A screen on which each script's panels open one after the other. Return and Escape
    close one, but for the first so many times that Return is pressed: then it is too early."""
    pauses, to_open, to_close = (1, 2, 3), 0.2, 0.2

    def __init__(self, panels=1, takes_keys=True, too_early=0):
        self.panels, self.takes_keys, self.too_early = panels, takes_keys, too_early
        self.pressed, self.kinds, self.closed = [], [], queue.Queue()

    def opened(self, process, kind):
        self.kinds.append(kind)
        return 'A title' if self.panels > 0 else None

    def press(self, process, action):
        self.pressed.append(action)
        if action == mpc.RETURN and self.too_early > 0:
            self.too_early -= 1
        elif action in (mpc.RETURN, mpc.ESCAPE):
            self.panels -= 1
            self.closed.put(action)
        return self.takes_keys


class StandIn(mpc.PanelTest):
    """A test whose engine says this once its panels are closed. Without a screen that has
    any it is stopped."""
    def __init__(self, desk, says):
        super().__init__('engine', desk)
        self.says, self.waits_for = says, desk.panels
        self.engine.proc = mock.Mock(pid=7)
        self.engine.stop = lambda: desk.closed.put(None)
        self.made, self.scripts, self.do = True, [], self.say

    def say(self, script):
        self.scripts.append(script)
        self.desk.panels = self.waits_for
        for _ in range(max(1, self.waits_for)):
            key = self.desk.closed.get(timeout=10)
            if key is None:
                raise Wrong('the engine ended with -9')
        return b'|Cancel' if key == mpc.ESCAPE else self.says.replace('*', self.files).encode()


@unittest.skipIf(os.name == 'nt', "the check's files are in /tmp, as a Mac has it")
class PanelsAreAnswered(unittest.TestCase):
    def standing_in(self, desk, says='*/a.txt|'):
        test = StandIn(desk, says)
        self.addCleanup(test.close)
        sleep = mock.patch.object(mpc.time, 'sleep')
        sleep.start()
        self.addCleanup(sleep.stop)
        return test

    def test_what_a_script_gets(self):
        desk = Screen()
        test = self.standing_in(desk)
        self.assertEqual(test.panel('answer file "Which?"', 'a', mpc.MORE, mpc.RETURN), '*/a.txt|')
        self.assertEqual(desk.pressed, ['a', mpc.MORE, mpc.RETURN])
        self.assertEqual((set(desk.kinds), test.titles), ({'panel'}, ['A title']))
        self.assertEqual(test.scripts, ['put empty into it\nanswer file "Which?"\n'
                                        'say textEncode(it & "|" & the result, "UTF-8")'])

    def test_the_folder_by_its_other_name(self):
        test = self.standing_in(Screen(), '/private*/a.txt\n*/b.txt|')
        self.assertEqual(test.panel('answer files "Which?"', mpc.RETURN), '*/a.txt\n*/b.txt|')

    def test_one_panel_after_another(self):
        desk = Screen(panels=2)
        test = self.standing_in(desk)
        test.panel('ask file "Where?" as sheet', 'x', mpc.RETURN, mpc.NEXT, mpc.ESCAPE, kind='sheet')
        self.assertEqual((desk.pressed, len(test.titles)), (['x', mpc.RETURN, mpc.ESCAPE], 2))

    def test_keys_before_the_files_are_there(self):
        # then the panel stays open. It is closed, and opened once more with more time
        for too_early, tries, got in ((1, 2, '*/a.txt|'), (2, 3, '*/a.txt|'), (9, 3, '|Cancel')):
            desk = Screen(too_early=too_early)
            test = self.standing_in(desk)
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(test.panel('answer file "Which?"', 'a', mpc.RETURN), got)
            tried = ['a', mpc.RETURN, mpc.ESCAPE] * tries
            self.assertEqual(desk.pressed, tried if got == '|Cancel' else tried[:-1])
            self.assertEqual((len(test.scripts), len(test.titles)), (tries, 1))
            self.assertEqual(out.getvalue().count('NOTE a panel stayed open'), tries - (got != '|Cancel'))

    def test_no_panel_opens(self):
        test = self.standing_in(Screen(panels=0))
        with self.assertRaisesRegex(Wrong, 'no sheet opened'):
            test.panel('ask file "Where?" as sheet', mpc.RETURN, kind='sheet')

    def test_a_key_that_cannot_be_pressed(self):
        test = self.standing_in(Screen(takes_keys=False))
        with self.assertRaisesRegex(Wrong, '36 could not be pressed'):
            test.panel('ask file "Where?"', mpc.RETURN)

    def test_what_is_wrong_is_said(self):
        # each check looks at what the script got
        for what, function in mpc.CHECKS:
            test = StandIn(mock.Mock(panels=1), '')
            test.panel, test.titles = (lambda *_, **__: 'something else'), []
            with self.assertRaises(Wrong, msg=what):
                function(test)
            test.close()


class ScreenTest(unittest.TestCase):
    """What the check asks a Mac"""

    def script(self, status=0, said=b''):
        return mock.patch('mac_print_check.subprocess.run', return_value=mock.Mock(returncode=status, stdout=said))

    def test_a_panel_is_found(self):
        for kind, where in mpc.PANELS.items():
            with self.script(said='Grüße\n'.encode()) as ran:
                self.assertEqual(mpc.Panels().opened(7, kind), 'Grüße')
            words = ran.call_args[0][0]
            self.assertIn('set thePanel to ' + where, words[4])
            self.assertEqual(words[5:], ['7'])
        with self.script(status=1):
            self.assertIsNone(mpc.Panels().opened(7, 'panel'))

    def test_what_is_pressed(self):
        for action, word in ((mpc.MORE, 'shift down'), ('name', 'keystroke'), (mpc.RETURN, 'CGEventPost'),
                             (mpc.AWAY, '"Finder"')):
            with self.script() as ran:
                self.assertTrue(mpc.Panels().press(7, action))
            self.assertIn(word, ran.call_args[0][0][4])
        self.assertEqual(ran.call_args[0][0][5:], ['7'])

    def test_a_text_in_a_script(self):
        self.assertEqual(mpc.expression('/tmp/a b'), '"/tmp/a b"')
        self.assertEqual(mpc.expression('/\u00e4'), 'textDecode(base64Decode("L8Ok"), "UTF-8")')

    def test_the_actions_of_each_panel(self):
        self.assertEqual(mpc.rounds(('a', mpc.NEXT, 'b', mpc.RETURN)), [['a'], ['b', mpc.RETURN]])

    def test_it_is_for_a_mac_only(self):
        with mock.patch.object(sys, 'platform', 'linux'), contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(mpc.main(['--engine', 'x']), 0)
        self.assertEqual(out.getvalue(), 'This check is for a Mac only\n')

    def test_an_engine_that_is_not_there(self):
        with mock.patch.object(sys, 'platform', 'darwin'), contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(mpc.main(['--engine', '/none']), 1)
        self.assertEqual(out.getvalue(), 'FAIL missing: %s\n' % os.path.abspath('/none'))

    def test_the_mac_builds_run_it(self):
        with open(os.path.join(ROOT, '.github', 'workflows', 'build-macos.yml'), encoding='utf-8') as f:
            workflow = f.read()
        step = workflow[workflow.index('- name: Open and save panels'):]
        step = step[:step.index('\n      - name: ', 10)]
        self.assertIn('python3 tools/ci/mac_panels_check.py --engine', step)
        self.assertIn('if: ${{ !cancelled() }}', step)
        self.assertNotIn('continue-on-error', step)


if __name__ == '__main__':
    unittest.main()
