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

"""Linux: the browser widget and revBrowser leave the desktop's key store alone.

Chromium encrypts its cookies with a key that it keeps in the desktop's key
store (GNOME's keyring, KDE's wallet), and asks for it as its first browser is
made. Where the store was locked or never set up, the desktop then asked its
user for a password as soon as a stack had a browser, the Dictionary's
included: "An application wants to create a new keyring". What a browser
stores is gone when the engine quits, so the key has no use here, and
Chromium is told to take the one that is built into it (--password-store=basic).

The Linux builds check it with the engine: tools/ci/media_check.py --desktop
runs both browsers on a session bus with a stand-in for the key stores, which
nobody may ask. This file holds the switch in the sources and tries that
stand-in, so that the check cannot pass because it hears nothing."""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
CI = os.path.dirname(HERE)
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)
import media_check  # noqa: E402

LIBBROWSER = ('libbrowser', 'src', 'libbrowser_cef.cpp')
REVBROWSER = ('revbrowser', 'src', 'cefbrowser.cpp')


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


class Switch(unittest.TestCase):
    def test_both_browsers_tell_chromium_to_keep_its_own_key(self):
        for path in (LIBBROWSER, REVBROWSER):
            text = read(*path)
            self.assertIn('static const char kPasswordStore[] = "password-store";', text, path)
            # (one that is given already is kept)
            self.assertRegex(text, r'if \(!p_command_line->HasSwitch\(kPasswordStore\)\)\n\t+'
                                   r'p_command_line->AppendSwitchWithValue\(kPasswordStore, "basic"\);', path)

    def test_the_widget_tells_it_before_chromium_starts_and_on_linux_alone(self):
        text = read(*LIBBROWSER)
        m = re.search(r'void OnBeforeCommandLineProcessing\(.*?\n\t\}\n', text, re.S)
        self.assertIsNotNone(m)
        self.assertRegex(m.group(0), r'#if defined\(TARGET_PLATFORM_LINUX\)\n(?:\t\t\w+\(p_command_line\);\n)*'
                                     r'\t\tAppendLinuxPasswordStore\(p_command_line\);\n'
                                     r'(?:\t\t\w+\(p_command_line\);\n)*#endif\n')
        # (the store is the browser process's: its child processes ask nobody)
        self.assertEqual(text.count('AppendLinuxPasswordStore(p_command_line);'), 1)

    def test_revbrowser_tells_it_too_where_it_starts_chromium(self):
        m = re.search(r'class MCRevBrowserCefApp : public CefApp\n.*?\n\};\n', read(*REVBROWSER), re.S)
        self.assertIsNotNone(m)
        linux = re.search(r'\n#if defined\(__linux__\)\n(.*?)\n#endif\n', m.group(0), re.S)
        self.assertIsNotNone(linux)
        self.assertIn('kPasswordStore, "basic"', linux.group(1))
        self.assertEqual(m.group(0).count('"basic"'), 1)

    def test_nothing_that_the_key_would_protect_is_kept(self):
        # The reason why the built-in key is enough. A cache that stays when
        # the engine quits would need the desktop's key store again.
        text = read(*LIBBROWSER)
        self.assertIn('t_success = s_temp_cache.CreateUniqueTempDir();', text)
        self.assertEqual(re.findall(r'cache_path\)?\.\w+\((.*)\);', text), ['s_temp_cache.GetPath()'])
        self.assertIn('(void) s_temp_cache.Delete();', text)
        # (revBrowser names the folder for the files that Chromium has even
        # when it keeps nothing, a temporary one too)
        text = read(*REVBROWSER)
        self.assertEqual(re.findall(r't_settings\.(\w*cache_path)\)\.\w+\((.*)\);', text),
                         [('root_cache_path', 's_cef_folder')])
        self.assertIn('if (!CefCreateTempDirectoryInDirectory(t_temp, kCefFolderPrefix, t_folder))', text)
        self.assertIn('MCCefPlatformRemoveFolder(s_cef_folder.c_str());', text)


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('dbus-run-session')
                     and shutil.which('dbus-send'), 'needs dbus-run-session and dbus-send, on Linux')
class StandIn(unittest.TestCase):
    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-key-store-')
        self.addCleanup(shutil.rmtree, self.work, ignore_errors=True)
        self.bus, self.asked = media_check.key_store_bus(self.work)

    def run_on_the_bus(self, *command):
        return subprocess.run(self.bus + list(command), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)

    def test_a_store_that_is_asked_for_is_named(self):
        for name in media_check.KEY_STORES:
            proc = self.run_on_the_bus('dbus-send', '--session', '--print-reply', '--dest=' + name, '/',
                                       'org.freedesktop.DBus.Peer.Ping')
            # whoever asked is told at once that there is none: no "NoReply"
            # after a wait
            self.assertNotEqual(proc.returncode, 0, proc.stdout)
            self.assertIn(b'org.freedesktop.DBus.Error.Spawn.', proc.stdout)
            with open(self.asked, encoding='utf-8') as f:
                self.assertEqual(f.read().split(), [name])
            line = media_check.key_store_result('widget', self.asked)
            self.assertTrue(line.startswith('FAIL browser widget: '), line)
            self.assertIn('(%s)' % name, line)
            # and the next part starts with a clean sheet
            self.assertFalse(os.path.exists(self.asked))

    def test_a_program_that_asks_nobody_passes(self):
        # (a message to the bus itself, as every program sends one)
        proc = self.run_on_the_bus('dbus-send', '--session', '--print-reply', '--dest=org.freedesktop.DBus',
                                   '/org/freedesktop/DBus', 'org.freedesktop.DBus.ListActivatableNames')
        self.assertEqual(proc.returncode, 0, proc.stdout)
        for name in media_check.KEY_STORES:
            # the program can see that there is a store to ask
            self.assertIn('string "%s"' % name, proc.stdout.decode('utf-8', 'replace'))
        self.assertEqual(media_check.key_store_result('revbrowser', self.asked),
                         'PASS revBrowser: the key store of the desktop is not asked for')

    def test_the_program_keeps_its_exit_status_and_its_environment(self):
        proc = self.run_on_the_bus('/bin/sh', '-c', 'echo "$OXT_KEY_STORE_TEST"; exit 7')
        self.assertEqual(proc.returncode, 7)


class InTheCheck(unittest.TestCase):
    def test_every_named_desktop_has_the_key_stores(self):
        text = read('tools', 'ci', 'media_check.py')
        named = text[text.index('            if args.desktop:\n'):]
        named = named[:named.index("            if 'player' in what:\n")]
        self.assertIn('bus, asked = key_store_bus(work)\n', named)
        # around xvfb-run too, and looked at after each part
        self.assertIn("+ cmd\n            cmd = bus + cmd\n", text)
        self.assertIn('            if asked and finished:\n'
                      '                results.append(key_store_result(part, asked))\n', text)

    def test_the_linux_builds_run_both_browsers_with_them(self):
        for workflow in ('build-linux.yml', 'linux-gtk3.yml'):
            text = read('.github', 'workflows', workflow)
            self.assertRegex(text, r'media_check\.py [^\n]*--what widget,revbrowser \\\n +--browser-backend cef '
                                   r'--desktop gnome ', workflow)


if __name__ == '__main__':
    unittest.main()
