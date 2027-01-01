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

"""What the review of the IDE's screenshots for 0.2.8-dp.1 found, read from
the files without an engine: the text colours that six stacks' controls
no longer keep, what Preferences says of the JDK, and the script editor's
handler menu on a Mac in the dark, with the tour's check of it
(tools/ci/ui-tour.livecodescript looks at the windows themselves, on every
platform's build).

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, CI)

import check_ide_stacks as cis  # noqa: E402

PATCHES = os.path.join(REPO, 'tools', 'oxt', 'ide-stack-patches')
PREFERENCES = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'preferences')

# patch file: (stack, the controls whose own text colour it clears)
CLEARED = {
    'revstandalonesettings-own-text-colours.txt': (
        'Toolset/palettes/standalone settings/revstandalonesettings.8.rev',
        ['button "UAC Execution Level" of group "Windows" of card "Windows"',
         'field "Required label" of card "Android"', 'field "Used label" of card "Android"',
         'field "n/a label" of card "Android"',
         'field id 3617 of card "iOS"', 'field id 3618 of card "iOS"', 'field id 3619 of card "iOS"']),
    'revimagelibrary-library-menu-text-colour.txt': (
        'Toolset/palettes/revimagelibrary.rev', ['button "library chooser" of card "Objects"']),
    'report-builder-font-menu-text-colour.txt': (
        'Plugins/Report Builder.livecode', ['button "Font" of card 1']),
    'nudge-editor-increment-text-colour.txt': (
        'Toolset/palettes/inspector/editors/com.livecode.pi.nudge.livecode', ['button "Increment" of card 1']),
    'revscripteditor-handler-menu-text-colour.txt': (
        'Toolset/palettes/script editor/revscripteditor.8.rev',
        ['button "Fake Handler Menu" of card "Main" of stack "revNewScriptEditor 1"']),
}


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8') as f:
        return f.read()


def code(text):
    """A script's lines without its comment lines."""
    return '\n'.join(line for line in text.splitlines() if not line.strip().startswith('--'))


def handler(script, name):
    m = re.search(r'^(on|function|command) %s\b.*?^end %s\s*$' % (name, name), script, re.S | re.M)
    if not m:
        raise AssertionError('no handler ' + name)
    return m.group(0)


class TestOwnTextColours(unittest.TestCase):
    def test_each_patch_clears_the_text_colour_of_its_controls(self):
        for name, (stack, controls) in CLEARED.items():
            patch = cis.read_patch(os.path.join(PATCHES, name))
            self.assertEqual(patch[0], 'property', name)
            self.assertEqual(patch[1], stack, name)
            self.assertTrue(os.path.exists(os.path.join(REPO, 'ide', stack)), stack)
            self.assertEqual([c[0] for c in patch[2]], controls, name)
            for obj, prop, was, now in patch[2]:
                self.assertEqual(prop, 'foregroundColor', obj)
                self.assertEqual(now, '', obj)
                # a colour that one of the two windows hid
                self.assertIn(was, ('0,0,0', 'black', '66,66,66', '64,64,64'), obj)

    def test_the_stacks_are_ones_the_check_of_every_stack_reads(self):
        import stack_inks
        for stack, _ in CLEARED.values():
            self.assertTrue(('ide/' + stack).startswith(stack_inks.SCOPE), stack)


class TestScriptEditorHandlerMenu(unittest.TestCase):
    SCRIPT = ('ide', 'Toolset', 'palettes', 'script editor', 'behaviors', 'revseutilities.livecodescript')

    def test_no_script_gives_the_handler_menu_a_text_colour(self):
        found = 0
        for root, _, names in os.walk(os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'script editor')):
            for n in names:
                if not n.endswith('.livecodescript'):
                    continue
                for line in code(read(root, n)).splitlines():
                    m = re.search(r'set the (foregroundColor|foreColor|textColor) of (button|btn) "Fake Handler Menu".* to (.*)$',
                                  line, re.I)
                    if m:
                        found += 1
                        self.assertEqual(m.group(3).split('--')[0].strip(), '""', line.strip())
        # the Mac's dark branch and the other platforms' reset
        self.assertEqual(found, 2)

    def test_tperrys_dated_comment_is_kept(self):
        self.assertIn('-- tperry 13-09-2025', handler(read(*self.SCRIPT), 'pFixupMacElements'))


class TestPreferences(unittest.TestCase):
    """Preferences > Mobile Support names the JDK that the builder's Android
    tools need. It sent a machine that has none to Java 8's installers, which
    those tools do not run on."""

    def test_the_row_for_java_names_jdk_17(self):
        rows = re.findall(r'^ *psRow "androidJdk", .*$', read(PREFERENCES, 'revpreferencessettings.livecodescript'), re.M)
        self.assertEqual(len(rows), 1)
        self.assertIn('"Java (JDK 17)"', rows[0])

    def test_nothing_of_preferences_names_java_8(self):
        for name in sorted(os.listdir(PREFERENCES)):
            self.assertNotRegex(code(read(PREFERENCES, name)), r'(?i)jdk-?8|8u\d|java 8', name)


class TestTour(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tour = read('tools', 'ci', 'ui-tour.livecodescript')

    def test_the_script_editor_step_reads_the_handler_menus_colour(self):
        body = code(handler(self.tour, 'tour_script_editor'))
        self.assertIn('put the foregroundColor of button "Fake Handler Menu" of stack tSE into tInk', body)
        self.assertRegex(body, r'if tInk is not empty then\s+throw ')

    def test_the_preferences_step_looks_at_every_page(self):
        body = code(handler(self.tour, 'tour_preferences'))
        pages = body[body.index('repeat for each line tSection in tSections'):body.index('tourStartWatchdog')]
        self.assertIn('click at the loc of button ("nav_" & tSection) of stack tStack', pages)
        self.assertIn('put tourKitWords(tStack) after tFails', pages)
        self.assertIn('put tourFieldsWhole(tStack) after tFails', pages)
        self.assertRegex(body, r'if the number of lines of tSections < 10 then\s+put "')
        self.assertIn('if tFails is not empty then throw', body)

    def test_words_without_room_are_a_fault(self):
        body = code(handler(self.tour, 'tourKitWords'))
        self.assertIn('put item 1 of measureText(the label of tObj, tObj, "size") into tNeed', body)
        self.assertIn('put the formattedHeight of tObj into tNeed', body)
        self.assertRegex(body, r'if tNeed > tHas then\s+put tWhat .* after tFails')


if __name__ == '__main__':
    unittest.main()
