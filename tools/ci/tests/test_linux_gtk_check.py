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

"""tools/ci/linux_gtk_check.py: how it judges what an engine loaded, said and
gave to the programs it started, and that both Linux workflows run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.dirname(HERE))

import linux_gtk_check as lgc  # noqa: E402

MAPS = '''\
00400000-01b2c000 r-xp 00000000 08:01 123 /opt/OXT-Beyond/Runtime/Linux/x86-64/Standalone
7f10a0000000-7f10a0021000 rw-p 00000000 00:00 0
7f10b2c00000-7f10b2f00000 r-xp 00000000 08:01 456 /usr/lib/x86_64-linux-gnu/%s
7f10b3000000-7f10b30f0000 r-xp 00000000 08:01 457 /usr/lib/x86_64-linux-gnu/%s
7ffc5b3c1000-7ffc5b3e2000 rw-p 00000000 00:00 0 [stack]
'''
GTK2 = MAPS % ('libgtk-x11-2.0.so.0.2400.33', 'libgdk-x11-2.0.so.0.2400.33')
GTK3 = MAPS % ('libgtk-3.so.0.2409.32', 'libgdk-3.so.0.2409.32')


def failed(results):
    return [what for ok, what, _ in results if not ok]


class JudgeTest(unittest.TestCase):
    def test_each_gtk_by_itself(self):
        for gtk, maps in ((2, GTK2), (3, GTK3)):
            names = lgc.loaded_libraries(maps)
            self.assertEqual(len(names), 3)
            self.assertEqual(failed(lgc.library_checks(names, gtk)), [])
            self.assertEqual(len(failed(lgc.library_checks(names, 5 - gtk))), 3)

    def test_both_at_once_fails(self):
        names = lgc.loaded_libraries(GTK2 + GTK3)
        self.assertEqual(failed(lgc.library_checks(names, 2)), ['and nothing of GTK 3'])
        self.assertEqual(failed(lgc.library_checks(names, 3)), ['and nothing of GTK 2'])

    def test_what_gtk_says(self):
        self.assertEqual(lgc.warnings('Gtk-Message: 16:29:54.770: Failed to load module "canberra-gtk-module"\n'
                                      '(Standalone:17): Gtk-WARNING **: 16:29:54.770: GtkSpinButton: setting an '
                                      'adjustment with non-zero page size is deprecated\n'), [])
        for line in ("(Standalone:17): Gdk-CRITICAL **: 16:29:54.770: gdk_window_get_width: assertion 'GDK_IS_WINDOW'",
                     '(Standalone:17): Gtk-WARNING **: 16:29:54.770: Theme parsing error',
                     'dbind-WARNING **: 16:29:54.770: AT-SPI: Error retrieving accessibility bus address'):
            self.assertEqual(lgc.warnings('a line\n' + line + '\n'), [line])

    def test_the_environment_of_what_it_starts(self):
        given = {'PATH': '/bin', 'HOME': '/home/me'}
        lines = ['CONTROLS 10', 'ENV PATH=/bin', 'ENV HOME=/home/me', 'ENV PWD=/tmp', 'ENV _=/usr/bin/env', 'READY']
        self.assertTrue(lgc.environment_check(given, lines)[0])
        for changed, told in ((lines + ['ENV NO_AT_BRIDGE=1'], 'NO_AT_BRIDGE was (not there), and is 1'),
                              (lines[:2] + lines[3:], 'HOME was /home/me, and is (not there)'),
                              (lines[:1] + ['ENV PATH=/usr/bin:/bin'] + lines[2:], 'PATH was /bin, and is /usr/bin:/bin'),
                              (['READY'], '')):
            ok, _, detail = lgc.environment_check(given, changed)
            self.assertFalse(ok)
            self.assertIn(told, detail)


class ScriptTest(unittest.TestCase):
    """The count and the names that the check has in common with its stack."""

    def test_the_stack_has_the_controls(self):
        with open(lgc.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        start = script[script.index('on startup'):script.index('end startup')]
        self.assertEqual(len(re.findall(r'^   (?:aButton|aScrollbar|create field) ', start, re.M)), lgc.CONTROLS)
        for line in ('CONTROLS', 'ENV', 'READY'):
            self.assertIn('logLine "%s"' % line, script)


class WorkflowTest(unittest.TestCase):
    def test_the_workflows_run_the_check(self):
        for name in ('build-linux.yml', 'linux-gtk3.yml'):
            with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
                self.assertTrue('tools/ci/linux_gtk_check.py' in f.read(), name)


if __name__ == '__main__':
    unittest.main()
