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

"""The browsers with CEF ask only for what a page asks for, and revBrowser
has a folder of its own for Chromium's files.

CEF 156 is a whole Chrome. It asked Google's servers for the time, for new
components, about every form and about passwords, for a page on the user's own
computer too, which CEF 74 did not. libbrowser_cef_quiet.h turns that off, for
the browser widget and revBrowser. And revBrowser named no folder for the files
Chromium has even when it keeps nothing, so that a second program with one got
no browser.

The behaviour is checked with the engine by tools/ci/browser_calls_check.py.
Here the header is built and run by itself against CEF's own headers, and the
sources are held to calling it in time.

    python3 -m unittest discover -s tools/ci/tests -p 'test_browser_quiet.py'
"""

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_cef_page_answers import CEF_STRINGS, REPO, SOURCES, code, method, read  # noqa: E402

LIBBROWSER = ('libbrowser', 'src', 'libbrowser_cef.cpp')
REVBROWSER = ('revbrowser', 'src', 'cefbrowser.cpp')

# quiet FOLDER [SWITCH[=VALUE] ...]: writes the preferences into FOLDER, and
# prints the switches of a command line that had these before
PROGRAM = r'''
#include "libbrowser_cef_quiet.h"

#include <filesystem>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

''' + CEF_STRINGS + r'''
bool CefCreateDirectory(const CefString &p_path)
{
	std::error_code t_error;
	std::filesystem::create_directories(p_path.ToString(), t_error);
	return !t_error;
}

class CommandLine : public CefCommandLine
{
public:
	std::vector<std::pair<std::string, std::string>> m_switches;
	
	bool HasSwitch(const CefString &p_name) override
	{
		for (auto &t_switch : m_switches)
			if (t_switch.first == p_name.ToString())
				return true;
		return false;
	}
	
	// (Chromium has each switch once: the last value counts)
	CefString GetSwitchValue(const CefString &p_name) override
	{
		std::string t_value;
		for (auto &t_switch : m_switches)
			if (t_switch.first == p_name.ToString())
				t_value = t_switch.second;
		return t_value;
	}
	
	void AppendSwitch(const CefString &p_name) override { AppendSwitchWithValue(p_name, CefString()); }
	void AppendSwitchWithValue(const CefString &p_name, const CefString &p_value) override
	{
		m_switches.push_back({p_name.ToString(), p_value.ToString()});
	}
	
	bool IsValid() override { return true; }
	bool IsReadOnly() override { return false; }
	CefRefPtr<CefCommandLine> Copy() override { return nullptr; }
	void InitFromArgv(int, const char *const *) override { abort(); }
	void InitFromString(const CefString &) override { abort(); }
	void Reset() override { abort(); }
	void GetArgv(std::vector<CefString> &) override { abort(); }
	CefString GetCommandLineString() override { abort(); }
	CefString GetProgram() override { abort(); }
	void SetProgram(const CefString &) override { abort(); }
	bool HasSwitches() override { return !m_switches.empty(); }
	void GetSwitches(SwitchMap &) override { abort(); }
#if CEF_API_ADDED(14100)
	void RemoveSwitch(const CefString &) override { abort(); }
#endif
	bool HasArguments() override { return false; }
	void GetArguments(ArgumentList &) override { abort(); }
	void AppendArgument(const CefString &) override { abort(); }
	void PrependWrapper(const CefString &) override { abort(); }
	
	IMPLEMENT_REFCOUNTING(CommandLine);
};

int main(int argc, char **argv)
{
	CefRefPtr<CommandLine> t_line = new CommandLine();
	for (int i = 2; i < argc; i++)
	{
		std::string t_switch(argv[i]);
		size_t t_equals = t_switch.find('=');
		t_line->m_switches.push_back({t_switch.substr(0, t_equals),
		                              t_equals == std::string::npos ? "" : t_switch.substr(t_equals + 1)});
	}
	OXTCefAppendQuietSwitches(t_line);
	for (auto &t_switch : t_line->m_switches)
		printf("%s=%s\n", t_switch.first.c_str(), t_switch.second.c_str());
	return OXTCefWriteQuietPreferences(CefString(argv[1])) ? 0 : 3;
}
'''


@unittest.skipUnless(sys.platform.startswith('linux') and shutil.which('g++'), 'needs Linux and g++')
class Header(unittest.TestCase):
    """libbrowser_cef_quiet.h itself, built and run."""

    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix='oxt-quiet-')
        source = os.path.join(cls.work, 'quiet.cpp')
        with open(source, 'w') as f:
            f.write(PROGRAM)
        cls.program = os.path.join(cls.work, 'quiet')
        subprocess.run(['g++', '-std=c++20', '-O1', '-Wall', '-Werror', '-DNDEBUG',
                        '-isystem', os.path.join(REPO, 'thirdparty', 'libcef'), '-I', SOURCES, source,
                        '-o', cls.program], check=True)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def run_it(self, *switches, folder=None):
        folder = folder or tempfile.mkdtemp(dir=self.work)
        run = subprocess.run([self.program, folder] + list(switches), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             universal_newlines=True, timeout=60)
        return run.returncode, [x.partition('=')[::2] for x in run.stdout.splitlines()], folder

    FEATURES = 'NetworkTimeServiceQuerying,AimServerRequestOnStartupEnabled,AutofillServerCommunication'

    def test_what_is_switched_off(self):
        status, switches, _ = self.run_it()
        self.assertEqual(status, 0)
        self.assertEqual(switches, [('disable-component-update', ''), ('optimization-guide-manifest-override', ''),
                                    ('disable-features', self.FEATURES)])

    def test_what_is_off_already_stays_off(self):
        _, switches, _ = self.run_it('disable-features=One,Two')
        self.assertEqual(dict(switches)['disable-features'], 'One,Two,' + self.FEATURES)

    def test_a_switch_that_is_given_is_kept(self):
        _, switches, _ = self.run_it('optimization-guide-manifest-override=something', 'disable-component-update')
        self.assertEqual([x for x in switches if x[0] != 'disable-features'],
                         [('optimization-guide-manifest-override', 'something'), ('disable-component-update', '')])

    def test_the_preferences_are_there_for_the_profile_that_browsers_get(self):
        _, _, folder = self.run_it()
        with open(os.path.join(folder, 'Default', 'Preferences'), encoding='utf-8') as f:
            self.assertEqual(json.load(f), {
                'alternate_error_pages': {'enabled': False},
                'browser': {'enable_spellchecking': False},
                'profile': {'password_manager_leak_detection': False},
                'safebrowsing': {'enabled': False},
            })
        self.assertEqual(os.listdir(folder), ['Default'])
        self.assertEqual(os.listdir(os.path.join(folder, 'Default')), ['Preferences'])

    def test_a_folder_that_cannot_be_written_to_is_said_so(self):
        file = os.path.join(self.work, 'a-file')
        with open(file, 'w'):
            pass
        self.assertEqual(self.run_it(folder=file)[0], 3)


def outside_ifs(text, position):
    """Whether position is in no #if of text."""
    before = text[:position]
    return len(re.findall(r'^\s*#\s*if', before, re.M)) == len(re.findall(r'^\s*#\s*endif', before, re.M))


class Sources(unittest.TestCase):
    def test_both_browsers_switch_it_off_on_every_platform(self):
        for path in (LIBBROWSER, REVBROWSER):
            text = code(read(*path))
            body = method(text, 'void OnBeforeCommandLineProcessing(')
            self.assertEqual(text.count('OXTCefAppendQuietSwitches(p_command_line);'), 1, path)
            self.assertTrue(outside_ifs(body, body.index('OXTCefAppendQuietSwitches(p_command_line);')), path)
            # and the class that has the method is what Chromium is started with
            app = re.search(r'\bt_app = new (?:\(nothrow\) )?(\w+)\(\)', text).group(1)
            start = text.index('class %s : public CefApp' % app)
            self.assertLess(start, text.index('OXTCefAppendQuietSwitches(p_command_line);'))
            initialise = text.index('CefInitialize(t_args, t_settings, t_app, nil)')
            self.assertGreater(initialise, start)
            if path == REVBROWSER:
                self.assertTrue(outside_ifs(text, start), path)

    def test_the_preferences_are_in_the_folder_before_chromium_reads_them(self):
        for path, folder, setting in ((LIBBROWSER, 's_temp_cache.GetPath()', 'cache_path'),
                                      (REVBROWSER, 's_cef_folder', 'root_cache_path')):
            body = method(code(read(*path)), 'bool OXTCefInitialise(void)')
            given = body.index('CefString(&t_settings.%s).FromString(%s);' % (setting, folder))
            written = body.index('OXTCefWriteQuietPreferences(%s);' % folder)
            self.assertTrue(outside_ifs(body, written), path)
            self.assertLess(given, written)
            self.assertLess(written, body.index('CefExecuteProcess('))
            self.assertLess(written, body.index('CefInitialize('))

    def test_the_spelling_is_checked_once_someone_writes(self):
        for path in (LIBBROWSER, REVBROWSER):
            text = code(read(*path))
            self.assertEqual(text.count('OXTCefCheckSpelling(p_browser);'), 2, path)
            key = method(text, 'virtual bool OnPreKeyEvent(')
            self.assertRegex(key, r'if \(p_event\.focus_on_editable_field\)\s+OXTCefCheckSpelling\(p_browser\);\s+'
                                  r'return false;', path)
            # (before the handler ends for a browser that is closed)
            menu = method(text, 'virtual void OnBeforeContextMenu(')
            asked = re.search(r'if \(p_params->IsEditable\(\)\)\s+OXTCefCheckSpelling\(p_browser\);', menu)
            self.assertIsNotNone(asked, path)
            self.assertLess(asked.start(), menu.index('return;'), path)
            # and the client hands these events out
            self.assertRegex(text, r'GetKeyboardHandler\(\) override \{ return this; \}', path)
            self.assertRegex(text, r'GetContextMenuHandler\(\) override \{ return this; \}', path)


class RevBrowserFolder(unittest.TestCase):
    def test_each_program_has_one_of_its_own(self):
        text = code(read(*REVBROWSER))
        make = method(text, 'static bool __OXTCefMakeFolder(void)')
        self.assertIn('CefCreateTempDirectoryInDirectory(t_temp, kCefFolderPrefix, t_folder)', make)
        self.assertLess(make.index('OXTCefPlatformRemoveOldFolders('), make.index('CefCreateTempDirectoryInDirectory('))
        body = method(text, 'bool OXTCefInitialise(void)')
        self.assertRegex(body, r'if \(t_success && __OXTCefMakeFolder\(\)\)\s+\{\s+'
                               r'CefString\(&t_settings\.root_cache_path\)\.FromString\(s_cef_folder\);')
        # nothing is kept: that is what a cache_path would do
        self.assertNotRegex(body, r't_settings\.cache_path')

    def test_it_goes_with_the_program(self):
        text = code(read(*REVBROWSER))
        end = method(text, 'void OXTCefFinalise(void)')
        self.assertIn('OXTCefPlatformRemoveFolder(s_cef_folder.c_str());', end)
        # The library itself is not shut down (it cannot be started again)
        self.assertNotIn('CefShutdown', end)
        # as the external goes, not with the last browser: one can come later
        self.assertNotIn('OXTCefFinalise();', method(text, 'void OXTCefBrowserFinalise(void)'))
        external = code(read('revbrowser', 'src', 'revbrowser.cpp'))
        self.assertEqual(external.count('OXTCefFinalise();'), 1)

    def test_linux_takes_the_socket_s_folder_too_and_nothing_else(self):
        body = method(code(read('revbrowser', 'src', 'cefbrowser_lnx.cpp')),
                      'void OXTCefPlatformRemoveFolder(const char *p_folder)')
        self.assertIn('/SingletonSocket', body)
        # (a folder that a link leads to is not emptied: rmdir takes an empty one)
        self.assertEqual(re.findall(r'\b(rmdir|nftw|remove)\((\w+)', body),
                         [('rmdir', 't_socket_folder'), ('nftw', 'p_folder')])
        self.assertIn('FTW_DEPTH | FTW_PHYS', body)

    def test_linux_ends_the_processes_that_would_make_it_again(self):
        # Chromium's network, a process of its own, writes the index of its
        # cache when the program is gone, and makes the folder again for that
        text = code(read('revbrowser', 'src', 'cefbrowser_lnx.cpp'))
        body = method(text, 'void OXTCefPlatformRemoveFolder(const char *p_folder)')
        self.assertRegex(body, r'for \(int i = 0; i < \d+ && OXTCefLinuxEndProcesses\(p_folder\); i\+\+\)\s+usleep\(')
        self.assertLess(body.index('OXTCefLinuxEndProcesses('), body.index('nftw('))
        # only those of this program, by the name of its folder, and not itself
        end = method(text, 'static bool OXTCefLinuxEndProcesses(const char *p_folder)')
        self.assertIn('t_option = std::string("--user-data-dir=") + p_folder;', end)
        self.assertRegex(end, r'if \(t_process <= 0 \|\| t_process == getpid\(\)\)\s+continue;')
        self.assertEqual(end.count('kill('), 1)

    def test_windows_takes_the_folders_of_programs_that_are_gone(self):
        text = code(read('revbrowser', 'src', 'cefbrowser_w32.cpp'))
        body = method(text, 'void OXTCefPlatformRemoveOldFolders(const CefString &p_parent, const char *p_prefix)')
        # (a program that has quit has its number still while somebody, such as
        # the one that started it, keeps a handle to it)
        self.assertIn('t_has_quit = WaitForSingleObject(t_process, 0) == WAIT_OBJECT_0;', body)
        self.assertIn('t_has_quit = GetLastError() == ERROR_INVALID_PARAMETER;', body)
        self.assertRegex(body, r'if \(t_has_quit\)\s+CefDeleteFile\(')
        self.assertEqual(body.count('CefDeleteFile('), 1)


if __name__ == '__main__':
    unittest.main()
