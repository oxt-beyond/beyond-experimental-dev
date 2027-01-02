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

"""Tests of the check in a session of GNOME (tools/ci/gnome_check.py) that need no GNOME:
what the session gets of the desktop that it is started on, what happens when it does not
start, and that the workflows run it for both builds with what it needs.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

import yaml

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import clipboard_exchange  # noqa: E402
import gnome_check  # noqa: E402
import gnome_session  # noqa: E402

INSTALL, STEP = 'Install GNOME for its check', 'GNOME check'
# The part of IBus for the GTK of each build
BUILDS = {'build-linux.yml': 'ibus-gtk', 'linux-gtk3.yml': 'ibus-gtk3'}


def package_steps(name):
    with open(os.path.join(REPO, '.github', 'workflows', name), encoding='utf-8') as f:
        return {step['name']: step for step in yaml.safe_load(f)['jobs']['package']['steps']}


def installed(steps):
    return set(re.split(r'[\s()\\]+', steps[INSTALL]['run']))


class TheSession(unittest.TestCase):
    def test_nothing_of_the_desktop_that_it_is_started_on(self):
        desktop = {'DISPLAY': ':0', 'WAYLAND_DISPLAY': 'wayland-0', 'XAUTHORITY': '/home/me/.Xauthority', 'HOME': '/home/me',
                   'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/run/user/1000/bus', 'XDG_RUNTIME_DIR': '/run/user/1000',
                   'GDK_BACKEND': 'x11', 'GTK_THEME': 'Yaru', 'GTK_IM_MODULE': 'fcitx', 'XDG_CURRENT_DESKTOP': 'KDE',
                   'PATH': '/usr/bin', 'LANG': 'de_DE.UTF-8', 'USER': 'me'}
        with mock.patch.dict(os.environ, desktop, clear=True):
            env = gnome_session.environment('/tmp/there')
        self.assertEqual({name for name in env if env[name] == desktop.get(name)}, {'PATH', 'LANG', 'USER'})
        for name in ('DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY', 'GDK_BACKEND', 'GTK_THEME', 'GTK_IM_MODULE'):
            self.assertNotIn(name, env)
        for name in ('HOME', 'XDG_RUNTIME_DIR', 'DBUS_SESSION_BUS_ADDRESS', 'DBUS_SYSTEM_BUS_ADDRESS'):
            # (these tests run on Windows too)
            self.assertIn('/tmp/there/', env[name].replace(os.sep, '/'))

    def test_one_that_does_not_start(self):
        # (without its __init__, which starts GNOME)
        session = object.__new__(gnome_session.Session)
        session.programs = []
        self.assertEqual(session.wait_until(lambda: 'there', 'it'), 'there')
        with self.assertRaisesRegex(gnome_session.NoSession, 'waited 0 seconds for it'):
            session.wait_until(lambda: None, 'it', 0)
        ended = subprocess.Popen([sys.executable, '-c', 'raise SystemExit(3)'])
        ended.wait()
        session.programs = [ended]
        with self.assertRaisesRegex(gnome_session.NoSession, r'a program of the session ended: \S+ with 3'):
            session.wait_until(lambda: None, 'it')


class TheCheck(unittest.TestCase):
    def test_a_machine_without_gnome(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.dict(os.environ, {'PATH': folder}), \
                mock.patch.object(gnome_check, 'NEEDED', ('gnome-shell', 'ibus')), \
                contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(gnome_check.main(['--engine', '/engine']), 1)
        self.assertEqual(out.getvalue(), 'Not here: gnome-shell, ibus\n')

    def test_each_has_words_of_its_own(self):
        names = [function.__name__ for _, function in gnome_check.CHECKS]
        self.assertEqual(len(set(names)), len(names))
        self.assertGreater(len(names), 8)

    def test_the_browser_widget_that_belongs_to_the_engine(self):
        # (without its __init__, which starts GNOME)
        test = object.__new__(gnome_check.GnomeTest)
        for engine, extensions in (('Runtime/Linux/x86-64/Standalone', 'Extensions'),
                                   ('linux-x86_64-bin/standalone-community', 'linux-x86_64-bin/packaged_extensions')):
            with self.subTest(engine=engine), tempfile.TemporaryDirectory() as folder:
                test.engine_path = os.path.join(folder, engine)
                with self.assertRaisesRegex(gnome_check.Wrong, 'there is no browser widget in '):
                    test.extensions()
                os.makedirs(os.path.join(folder, extensions, 'com.livecode.widget.browser'))
                self.assertEqual(test.extensions(), os.path.normpath(os.path.join(folder, extensions)))

    def test_an_answer_is_that_to_the_last_question(self):
        # (without its __init__, which starts GNOME.) The second picture that is copied is waited for as well
        test = object.__new__(gnome_check.GnomeTest)
        slow = 'import sys, time\nfor line in sys.stdin:\n    time.sleep(0.1)\n    print("COPIED", line, end="", flush=True)'
        with tempfile.TemporaryDirectory() as folder:
            test.work, test.others, test.env = folder, 0, None
            other = clipboard_exchange.Other(test, [], [sys.executable, '-c', slow])
            try:
                self.assertEqual([test.tells(other, line, 'COPIED') for line in ('one', 'two')], ['COPIED one', 'COPIED two'])
            finally:
                other.end()

    def test_keys_that_have_a_number(self):
        with open(gnome_check.__file__, encoding='utf-8') as f:
            source = f.read()
        used = set(re.findall(r"session\.keys\('(\w+)'\)", source))
        self.assertTrue(used)
        self.assertLessEqual(used, set(gnome_session.KEYS))


class TheWorkflows(unittest.TestCase):
    def test_both_builds_run_it_with_what_it_needs(self):
        for workflow, input_method in BUILDS.items():
            with self.subTest(workflow=workflow):
                steps = package_steps(workflow)
                self.assertIn('tools/ci/gnome_check.py --engine "$OXT_ROOT/', steps[STEP]['run'])
                self.assertEqual(steps[STEP]['if'], steps[INSTALL]['if'])
                self.assertLessEqual({'gnome-shell', 'gnome-settings-daemon', 'ibus', 'python3-gi', 'gir1.2-gtk-3.0',
                                      input_method}, installed(steps))

    def test_gnome_comes_after_the_other_checks(self):
        # (they are of a machine without it, but for the last ones, which need its input method)
        for workflow in BUILDS:
            steps = package_steps(workflow)
            names = [name for name, step in steps.items() if "'system'" in step.get('if', '') or "' system '" in step.get('if', '')]
            self.assertGreater(len(names), 40)
            self.assertEqual(names[-5:], [INSTALL, STEP, 'Install Fcitx for the input method check', 'Input method check',
                                          "Input method check with Ubuntu 26.04's libX11"], workflow)

    def test_the_gtk_3_builds_has_nothing_of_gtk_2(self):
        # (that part of IBus would bring it)
        self.assertNotIn(BUILDS['build-linux.yml'], installed(package_steps('linux-gtk3.yml')))


if __name__ == '__main__':
    unittest.main()
