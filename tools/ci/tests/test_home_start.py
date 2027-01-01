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

"""The start of the IDE in ide/Toolset/home.livecodescript: the Tools
palette is shown at its end, the plugins that open with it open after the
menu bar and the palettes, and every message another IDE script sends to
the stack "Home" has a handler there (one that has none is dropped without
an error, so a handler renamed in one place only would stop working with
nothing said).

The start itself is run by ide/tests/core/startup/startupplugins and, with
the package's launcher on a screen, by tools/ci/ide_start_plugins_check.py,
whose judgement of a start is tested here too.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ide_start_plugins_check as starts  # noqa: E402
from test_licensing_leftovers import HOME, code, handler, read  # noqa: E402

SCRIPTS = ('ide', 'ide-support', 'stack-scripts', os.path.join('tools', 'ci'))
SENT = re.compile(r'\b(?:send|dispatch)(?:\s+command)?\s+"(\w+)[^"]*"[^"\n]*?\bto\s+stack\s+"home"', re.I)
DICTIONARY = os.path.join(REPO, 'stack-scripts', 'ide', 'Documentation', 'html_viewer', 'resources', 'data',
                          'api', 'oxt_dictionary.oxtstack.bst', 'scripts',
                          'stack_OpenXTalk_Lite_Dictionary_card_id_1002.livecodescript')


def home():
    return code(read(HOME))


def handlers(text):
    """The names that a script answers to: a library has those from before
    too (alias "rev*" for "oxt*")."""
    names = {n.lower() for n in re.findall(r'^(?:on|command|function)\s+(\w+)', text, re.M | re.I)}
    if re.search(r'^alias "rev\*" for "oxt\*"$', text, re.M):
        names |= {'rev' + n[3:] for n in names if n.startswith('oxt')}
    return names


def sent_to_home():
    for root in SCRIPTS:
        for folder, _, files in os.walk(os.path.join(REPO, root)):
            for name in files:
                if name.endswith('.livecodescript'):
                    path = os.path.join(folder, name)
                    for message in SENT.findall(code(read(path))):
                        yield message, os.path.relpath(path, REPO).replace(os.sep, '/')


# The theme menu's three. Home has had no handler for them since before the
# list was made: they reach a front script that has one, and are dropped
# without one
FRONT_SCRIPTS = {'tapplytheme_nullify', 'idetodarkmode', 'idetolightmode'}


class Messages(unittest.TestCase):
    def test_every_message_sent_to_home_has_a_handler(self):
        there = handlers(home()) | FRONT_SCRIPTS
        sent = list(sent_to_home())
        self.assertGreaterEqual(len(sent), 10)
        self.assertEqual([(m, p) for m, p in sent if m.lower() not in there], [])

    def test_the_binary_stacks_are_among_them(self):
        # (their scripts are read from their text copies, stack-scripts/)
        messages = {m for m, p in sent_to_home() if p.startswith('stack-scripts/')}
        self.assertLessEqual({'oxtUpdBrowseCursors'}, messages)

    def test_the_preferences_are_among_them(self):
        messages = {m for m, p in sent_to_home() if p.endswith('/preferences/revpreferencessettings.livecodescript')}
        self.assertLessEqual({'oxtToggleScreenSharedMemory'}, messages)

    def test_every_message_home_sends_itself_has_a_handler(self):
        text = home()
        sent = re.findall(r'\bsend\s+"(\w+)[^"]*"\s+to\s+me\b', text, re.I)
        self.assertGreaterEqual(len(sent), 5)
        self.assertEqual([m for m in sent if m.lower() not in handlers(text)], [])


class TheStart(unittest.TestCase):
    def test_the_tools_palette_is_shown_at_its_end(self):
        body = handler(home(), 'oxtCloseSplashFully')
        shown = body.index('oxtInternal__ShowToolsAtStart')
        self.assertLess(body.index('set the cREVLaunching of stack "Home" to false'), shown)
        self.assertRegex(handler(home(), 'oxtInternal__ShowToolsAtStart'),
                         r'\n   oxtInternal__InitialiseTools\nend oxtInternal__ShowToolsAtStart')

    def test_the_plugins_open_after_the_palettes(self):
        body = handler(home(), 'oxtInternal__openStack')
        order = [body.index('\n' + ' ' * indent + step + '\n') for indent, step in (
            (9, 'oxtInternal__InitialiseMenus'), (9, 'oxtInternal__InitialisePlugIns'),
            (6, 'oxtInternal__InitialiseTools'), (6, 'oxtInternal__InitialiseMessageBox'),
            (6, 'oxtInternal__OpenStartupPlugIns'))]
        self.assertEqual(order, sorted(order))
        self.assertLess(order[-1], body.index('send "oxtDelayClosingSplash" to me'))
        self.assertNotIn('oxtIDEOpenPlugin', handler(home(), 'oxtInternal__InitialisePlugIns'))
        self.assertIn('oxtIDEOpenPlugin', handler(home(), 'oxtInternal__OpenStartupPlugIns'))


class TheFolderName(unittest.TestCase):
    def test_the_dictionary_declares_the_global_home_sets(self):
        self.assertRegex(home(), r'(?m)^global gForkName$')
        self.assertRegex(home(), r'put kUserFolderName into gForkName')
        text = code(read(DICTIONARY))
        self.assertLess(text.index('\nglobal gForkName\n'), text.index('\non hLoadFavs\n'))

    def test_the_dictionary_uses_the_folder_home_makes(self):
        # lower case on Linux, as it is elsewhere. Experimental's folder there is
        # not its name in lower case, so the global is what the folder is called
        paths = handler(home(), 'oxtInternal__SetupPaths')
        linux = paths[paths.index('case "Linux"'):paths.index('case "MacOS X"')]
        named = linux.index('put oxtInternal__LinuxUserFolderName() into gForkName')
        self.assertLess(paths.index('put kUserFolderName into gForkName'), paths.index('case "Linux"'))
        self.assertLess(named, linux.index('slash & "." & oxtInternal__LinuxUserFolderName() & "/preferences"'))
        for name in re.findall(r'(?m)^constant k(?:Linux|Web)UserFolderName = "(.*)"$', home()):
            self.assertEqual(name, name.lower())
        body = handler(code(read(DICTIONARY)), 'hUserPrefsFolder')
        self.assertIn('"." & toLower(pForkName)', body)


class TheCheckOfAStart(unittest.TestCase):
    """tools/ci/ide_start_plugins_check.py's judgement"""
    TITLES = {2: 'OXT-Beyond 0.2.10', 3: 'Tools', 4: starts.PLUGIN}

    def test_its_plugins_are_where_the_ide_looks(self):
        # (unless another folder is chosen in Preferences)
        paths = handler(home(), 'oxtInternal__SetupCustomizationPath')
        self.assertIn('put oxtInternal__DefaultCustomizationPath() into sCustomizationPath', paths)
        folder = handler(home(), 'oxtInternal__DefaultCustomizationPath')
        self.assertIn('"%s"' % starts.USER_FOLDER, folder)

    def start(self, *events):
        return [(float(i), e[0], int(e[1:]), '') for i, e in enumerate(events)]

    def test_a_start_with_no_plugin(self):
        events = self.start('+1', '+2', '-1', '+3')
        self.assertEqual(starts.problems(events, self.TITLES, False, True), [])

    def test_no_tools_palette(self):
        events = self.start('+1', '+2', '-1')
        self.assertEqual(starts.problems(events, self.TITLES, False, True), ['the Tools palette is not there'])

    def test_a_plugin_put_it_away(self):
        events = self.start('+1', '+2', '+3', '+4', '-3', '-1')
        self.assertEqual(starts.problems(events, self.TITLES, True, False), [])
        back = self.start('+1', '+2', '+3', '+4', '-3', '-1', '+3')
        self.assertEqual(starts.problems(back, self.TITLES, True, False),
                         ['the Tools palette is there, though the plugin put it away'])

    def test_the_plugin_before_the_menu_bar(self):
        events = self.start('+1', '+4', '+2', '+3', '-1')
        self.assertEqual(starts.problems(events, self.TITLES, True, True),
                         ["the plugin's window was on the screen before the menu bar"])

    def test_nothing_at_all(self):
        self.assertEqual(starts.problems([], {}, True, True),
                         ['the menu bar is not there', 'the Tools palette is not there',
                          "the plugin's window is not there"])

    def test_the_splash_stays(self):
        events = self.start('+1', '+2', '+3')
        self.assertEqual(starts.problems(events, {1: 'revSplash', **self.TITLES}, False, True),
                         ['the splash is still there'])


if __name__ == '__main__':
    unittest.main()
