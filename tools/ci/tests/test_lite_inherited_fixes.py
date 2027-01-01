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

"""Behaviour that OpenXTalk Lite's IDE changed from LiveCode Community's and
that is LiveCode Community's again (an audit of the Lite imports, December
2026):

- File > Save As offers a 7.0 stack the 7.0 format first (Lite 1.02 offered
  the OpenXTalk 8.0 type first, so Save As upgraded it);
- outside macOS, Save As keeps a .livecode or .oxtscript extension and gives
  a script only stack .livecodescript (oxtIDESaveAsFilePath; Lite made
  "x.livecode.oxtstack" and "x.oxtstackscript");
- Text > Color > Use Owner's Color leaves an object's background colour
  alone (Lite emptied it), and takes the Yellow Hilite off selected text
  char by char, so another background colour in the selection stays;
- the IDE leaves the raisePalettes and the raiseWindows as the engine and
  the stacks set them, unless Preferences > Compatibility was used (Lite
  1.10 set the raisePalettes false on every switch away from the IDE, and
  opening that card set the raiseWindows true);
- standalones: a Mac app's name is NFD-normalized on disk and in its plist
  again (LiveCode's Bug 22791 fix, which Lite 0.91 dropped with an older
  copy of revsaveasstandalone), and a Linux armv6-hf build finds its
  runtime folder again (Lite 1.15 asked an undefined pPlatform);
- the Geometry Manager makes its cache on a resize only on a card that uses
  it (Lite 0.96 put the cache's properties on every card of every stack
  resized), keeping what that change fixed (no stale size left behind).

And slips in what Lite added, which now does what it says:

- the Linux window-manager checks look $DESKTOP_SESSION_WM up in the list
  (Lite 1.06 wrote "$DESKTOP_SESSION_WM or $DESKTOP_SESSION is among ...",
  which never does);
- quitMC compares the macOS version part by part (Lite took the dots out,
  so 10.15, 11 and later counted as older than 10.8);
- the script editor's Window menu says "(No Windows Open" when there are
  none (Lite left it with no items at all);
- The IDE guide gives the shortcuts the menus have (Lite moved card and
  stack script to Ctrl+Shift+F and G, and gave Ctrl+Shift+S to Save As).

The IDE tests ide/tests/core/idelibrary/saveasfilepath and
styletextownercolor, and ide/tests/core/geometrylibrary/resizecache, run
some of this on an engine; this reads the sources, so that every
platform's checks hold them.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
IDELIB = os.path.join('ide', 'Toolset', 'libraries', 'revidelibrary.8.livecodescript')
FRONT = os.path.join('ide', 'Toolset', 'libraries', 'revfrontscriptlibrary.livecodescript')
PREFERENCES = os.path.join('ide', 'Toolset', 'palettes', 'preferences')
SETTINGS = os.path.join(PREFERENCES, 'revpreferencessettings.livecodescript')
STANDALONE = os.path.join('ide-support', 'revsaveasstandalone.livecodescript')
GEOMETRY = os.path.join('ide', 'Toolset', 'libraries', 'revgeometrylibrary.livecodescript')
TOOLS = os.path.join('ide', 'Toolset', 'palettes', 'tools', 'revtools.livecodescript')
NOMESSAGES = os.path.join('ide', 'Toolset', 'libraries', 'revnomessageslibrary.livecodescript')
SE_MENUBAR = os.path.join('ide', 'Toolset', 'palettes', 'script editor', 'behaviors',
                          'revsemenubarbehavior.livecodescript')
MENUBAR = os.path.join('ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript')
GUIDE = os.path.join('ide', 'Documentation', 'guides', 'The IDE.md')


def read(path):
    with open(os.path.join(REPO, path), encoding='utf-8-sig') as f:
        return f.read()


def handler(text, kind, name):
    m = re.search(r'(?ms)^%s %s\b.*?^end %s\b' % (kind, re.escape(name), re.escape(name)), text)
    if not m:
        raise AssertionError('no %s %s' % (kind, name))
    return m.group(0)


def code(text):
    """The lines of a script without their comments."""
    return '\n'.join(line.split('--')[0].rstrip() for line in text.split('\n'))


class SaveAs(unittest.TestCase):
    def setUp(self):
        self.lib = read(IDELIB)
        self.save_as = code(handler(self.lib, 'on', 'oxtIDEActionSaveStackAs'))

    def test_each_format_is_offered_its_own_type_first(self):
        for version, filt in (('8.0', 'tStack80Filter'), ('7.0', 'tStack70Filter'), ('5.5', 'tStack55Filter'),
                              ('2.7', 'tStack27Filter'), ('2.4', 'tStack24Filter')):
            m = re.search(r'case tStackFileType is %s\n\s*ask file .*? with type (\w+)' % re.escape(version),
                          self.save_as)
            self.assertTrue(m, version)
            self.assertEqual(m.group(1), filt, version)

    def test_the_path_comes_from_the_helper(self):
        self.assertIn('put oxtIDESaveAsFilePath(it, the scriptOnly of stack tShortName, the platform) into tFilePath',
                      self.save_as)
        self.assertNotIn('put ".oxtstack" after it', self.save_as)

    def test_the_helper(self):
        helper = code(handler(self.lib, 'function', 'oxtIDESaveAsFilePath'))
        m = re.search(r'repeat for each item tExtension in "([^"]*)"', helper)
        self.assertEqual(sorted(m.group(1).split(',')),
                         sorted(['.oxtstack', '.livecode', '.rev', '.livecodescript', '.oxtscript']))
        self.assertIn('if pScriptOnly then return pPath & ".livecodescript"', helper)
        self.assertIn('return pPath & ".oxtstack"', helper)
        self.assertIn('pPlatform is "MacOS" then return pPath', helper)


class UseOwnersColor(unittest.TestCase):
    def test_only_the_yellow_hilite_of_text_is_taken_off(self):
        style = code(handler(read(IDELIB), 'on', 'ideStyleText'))
        branch = style[style.index('if pValue is "Use Owner\'s Color" then'):]
        branch = branch[:branch.index('else if pValue is "Pen Color"')]
        self.assertIn('set the textColor of tTarget to empty', branch)
        # the backColor is left to the helper, and only for selected text
        self.assertNotIn('set the backColor of tTarget to empty', branch)
        self.assertIn('if pIsField and pSelectedChunk is not empty then\n'
                      '               ideClearYellowHilite pSelectedObject, word 2 of pSelectedChunk, '
                      'word 4 of pSelectedChunk', branch)
        self.assertIn('set the backColor of tTarget to kIDEYellowHilite', style)
        self.assertIn('constant kIDEYellowHilite = "255,255,170"', read(IDELIB))

    def test_the_helper_takes_off_only_the_hilite(self):
        # char by char where the selection's backColor is "mixed"
        clear = code(handler(read(IDELIB), 'private command', 'ideClearYellowHilite'))
        self.assertIn('if the backColor of tChunk is kIDEYellowHilite then', clear)
        self.assertIn('repeat with tChar = pFrom to pTo + 1', clear)
        self.assertIn('if tChar <= pTo and the backColor of tChunk is kIDEYellowHilite then', clear)
        self.assertEqual(clear.count('set the backColor of tChunk to empty'), 2)
        self.assertNotIn('set the backColor of tChunk to kIDEYellowHilite', clear)


def model(body, prop, pref):
    """What a handler sets prop to for the preference value pref (None for
    not set): a tiny model of its if/else if/else on the preference."""
    m = re.search(r'if the (\w+) of stack "revPreferences" is true then\n\s*set the %s to true\n'
                  r'(\s*else if the \1 of stack "revPreferences" is false then\n\s*set the %s to false\n'
                  r'|\s*else\n\s*set the %s to false\n)' % (prop, prop, prop), body)
    if not m:
        raise AssertionError('no preference test for the %s' % prop)
    if pref == 'true':
        return 'true'
    if m.group(2).strip().startswith('else if'):
        return 'false' if pref == 'false' else None
    return 'false'


class WindowLayers(unittest.TestCase):
    def setUp(self):
        front = read(FRONT)
        self.suspend = code(handler(front, 'on', 'suspendStack'))
        self.resume = code(handler(front, 'on', 'resumeStack'))

    def test_the_front_script_leaves_them_alone_unless_the_preference_was_set(self):
        for body, prop in ((self.suspend, 'raisePalettes'), (self.resume, 'raiseWindows')):
            self.assertIsNone(model(body, prop, None), prop)
            self.assertIsNone(model(body, prop, ''), prop)
            self.assertEqual(model(body, prop, 'true'), 'true', prop)
            self.assertEqual(model(body, prop, 'false'), 'false', prop)

    def test_preferences_sets_them_only_when_their_switches_are_changed(self):
        # (ide/tests/preferences/settings changes them, and window opens
        # every page and compares every preference before and after)
        settings = code(read(SETTINGS))
        shown = handler(settings, 'function', 'psValue')
        applied = handler(settings, 'private command', 'psApply')
        for prop in ('raisePalettes', 'raiseWindows'):
            self.assertIn('      case "%s"\n         return the %s\n' % (prop, prop), shown)
            self.assertIn('set the %s to ' % prop, applied)
            everywhere = ''.join(code(read(os.path.join(PREFERENCES, name)))
                                 for name in sorted(os.listdir(os.path.join(REPO, PREFERENCES))))
            self.assertEqual(everywhere.count('set the %s to ' % prop), 1, prop)
        self.assertNotIn('psApply', handler(settings, 'function', 'psSettings') + shown)


class MacAppNames(unittest.TestCase):
    def setUp(self):
        self.src = read(STANDALONE)
        self.mac = code(handler(self.src, 'command', 'oxtSaveAsMacStandalone'))

    def test_the_name_is_normalized_on_disk(self):
        self.assertIn('put tTargetDir & normalizeForDisk(sStandaloneSettingsA["name"]) & ".app/Contents/MacOS/" '
                      'into tDirectory', self.mac)
        self.assertIn('put tDirectory & normalizeForDisk(sStandaloneSettingsA["name"]) into tStandalonePath',
                      self.mac)
        self.assertNotIn('sStandaloneSettingsA["name"] & ".app', self.mac.replace(
            'normalizeForDisk(sStandaloneSettingsA["name"]) & ".app', ''))

    def test_as_livecode_community_normalizes_it(self):
        disk = code(handler(self.src, 'private function', 'normalizeForDisk'))
        self.assertIn('if the platform is "MacOS" then', disk)
        self.assertIn('return normalizeText(pString, "NFD")', disk)
        self.assertIn('return pString', disk)
        xml = code(handler(self.src, 'private function', 'escapeForXml'))
        self.assertIn('replace "&" with "&amp;" in pString', xml)
        self.assertIn('return normalizeText(pString, "NFD")', xml)


class LinuxArmv6(unittest.TestCase):
    def test_armv6_hf_is_the_fallback_again(self):
        details = code(handler(read(STANDALONE), 'private function', 'oxtStandalonePlatformDetails'))
        self.assertNotIn('pPlatform', details)
        linux = details[details.index('case "Linux"'):details.index('default')]
        self.assertIn('else if pTarget is "Linux arm64" then', linux)
        tail = linux[linux.index('else if pTarget is "Linux arm64" then'):]
        self.assertRegex(tail, r'\n\s*else\s*\n\s*put "Linux/armv6-hf" into tArchFolder')


class GeometryCache(unittest.TestCase):
    def test_the_cache_is_made_only_on_a_card_that_uses_it(self):
        lib = read(GEOMETRY)
        resize = code(handler(lib, 'on', 'resizeStack'))
        self.assertEqual(resize.count('oxtCacheGeometry'), 1)
        m = re.search(r'if oxtGeoCardUsesGeometry\(the long id of this card of stack oxtTargetStack\(\)\) then\n'
                      r'\s*oxtCacheGeometry\n\s*else\n'
                      r'\s*put empty into lGeometryObject\n\s*put empty into lOrigWidth\n'
                      r'\s*put empty into lOrigHeight\n\s*end if', resize)
        self.assertTrue(m, 'the guarded oxtCacheGeometry')
        uses = code(handler(lib, 'function', 'oxtGeoCardUsesGeometry'))
        self.assertIn('if "cREVGeometryCache" is among the lines of the customPropertySets of pCard then return true',
                      uses)
        self.assertIn('if "cREVGeometry" is among the lines of the customPropertySets of control i of pCard then '
                      'return true', uses)
        # the locals the else empties are the ones oxtCacheGeometry empties
        cache = code(handler(lib, 'on', 'oxtCacheGeometry'))
        for local in ('lGeometryObject', 'lOrigWidth', 'lOrigHeight'):
            self.assertIn('put empty into %s' % local, cache)


class LinuxSessions(unittest.TestCase):
    def test_both_variables_are_looked_up(self):
        for path in (FRONT, TOOLS, IDELIB):
            src = code(read(path))
            self.assertNotIn('$DESKTOP_SESSION_WM or $DESKTOP_SESSION', src, path)
            self.assertIn('if $DESKTOP_SESSION_WM is among the items of tFixDistros \\\n', src, path)
            self.assertIn('or $DESKTOP_SESSION is among the items of tFixDistros then', src, path)


def before_10_8(version):
    """quitMC's test, as the script now makes it: item 1 an integer, and
    below 10, or 10 with item 2 below 8."""
    items = version.split('.')
    major = items[0]
    if not major.isdigit():
        return False
    minor = items[1] if len(items) > 1 else ''
    minor = int(minor) if minor.isdigit() else 0
    return int(major) < 10 or (int(major) == 10 and minor < 8)


class QuitOnOldMacOS(unittest.TestCase):
    def test_the_version_is_compared_part_by_part(self):
        quit = code(handler(read(NOMESSAGES), 'on', 'quitMC'))
        self.assertNotIn('replace "." with "" in tMacOSvers', quit)
        self.assertIn('set the itemDelimiter to "."', quit)
        self.assertIn('if item 1 of tMacOSvers is an integer and \\\n'
                      '            (item 1 of tMacOSvers < 10 or (item 1 of tMacOSvers is 10 and '
                      'item 2 of tMacOSvers < 8)) then', quit)

    def test_the_model(self):
        for version in ('10.7.5', '10.6', '9.2.2'):
            self.assertTrue(before_10_8(version), version)
        for version in ('10.8', '10.8.5', '10.15.7', '11.0', '13.6.1', '14.5', '15.1', '26.1'):
            self.assertFalse(before_10_8(version), version)


class ScriptEditorWindowMenu(unittest.TestCase):
    def test_no_windows_is_said_in_the_menu_shown(self):
        build = code(handler(read(SE_MENUBAR), 'private command', 'buildWindowMenu'))
        self.assertIn('set the text of button "Window" of me to modifyMenu("Window", tWindow)', build)
        # the last "if tMenu is empty" (the first builds the list)
        start = build.index('local tWindow\n')
        branch = build.index('if tMenu is empty then', start)
        empty = build[branch:build.index('else', branch)]
        self.assertIn('put "(No Windows Open" into tWindow', empty)
        self.assertEqual(build.count('local tWindow\n'), 1)


class GuideShortcuts(unittest.TestCase):
    def setUp(self):
        self.rows = {}
        for line in read(GUIDE).split('\n'):
            cells = [c.strip() for c in line.strip().strip('|').split('|')]
            if len(cells) == 3:
                self.rows[cells[0]] = (cells[1], cells[2])
        self.menubar = read(MENUBAR)

    def test_card_and_stack_script(self):
        self.assertIn('"Card Script/^@F"', self.menubar)
        self.assertIn('"Stack Script/^@G"', self.menubar)
        self.assertEqual(self.rows['Edit card script'], ('Control-shift-f', 'Command-shift-f'))
        self.assertEqual(self.rows['Edit stack script'], ('Control-shift-g', 'Command-shift-g'))

    def test_save_as_and_align(self):
        self.assertIn('"Save &As.../cmd shift S"', self.menubar)
        self.assertEqual(self.rows['Save the stack as a new file'], ('Control-shift-s', 'Command-shift-s'))
        self.assertIn('"Left&/^@L"', self.menubar)
        self.assertIn('"Center&/^@C"', self.menubar)
        self.assertIn('"Right&/^@R"', self.menubar)
        self.assertEqual(self.rows['Align text left, center or right'],
                         ('Control-shift-l, c or r', 'Command-shift-l, c or r'))
        for keys in self.rows.values():
            self.assertNotIn('Control-shift-c', keys)


if __name__ == '__main__':
    unittest.main()
