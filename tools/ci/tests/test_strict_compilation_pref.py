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

"""The Preferences window's "Strict Compilation Mode" box is saved
(bwmilby, openxtalk.org p=27488 and p=27489).

The box (button "Variable Checking" of card "Script Editor" of
revpreferencesgui.rev, cPref explicitVariables) asked before turning the
mode on but never passed the click on to group "Script Editor", whose
mouseUp is what saves a box as its preference, so the choice was never
saved: installed builds could not turn the mode on, or off if an older
build had saved it on. Run from a clone, oxtIDEGetPreference also put the
IDE developers' default (on) above the saved value, so it came back on
whenever a script editor read its preferences again.

The static tests run everywhere. With OXT_DEV_ENGINE naming a development
engine, the engine tests click the box and read the preference for real,
from the stacks of this repository.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import subprocess
import tempfile
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
TOOLSET = os.path.join(REPO, 'ide', 'Toolset')
PREFS_STACK = os.path.join(TOOLSET, 'palettes', 'revpreferencesgui.rev')
IDE_LIBRARY = os.path.join(TOOLSET, 'libraries', 'revidelibrary.8.livecodescript')
SE_UTILITIES = os.path.join(TOOLSET, 'palettes', 'script editor', 'behaviors', 'revseutilities.livecodescript')
SCRIPTS = os.path.join(REPO, 'stack-scripts', 'ide', 'Toolset', 'palettes', 'revpreferencesgui.rev.bst', 'scripts')
BOX_SCRIPT = os.path.join(SCRIPTS, 'stack_revPreferencesGUI_button_id_1149.livecodescript')
GROUP_SCRIPT = os.path.join(SCRIPTS, 'stack_revPreferencesGUI_group_id_1142.livecodescript')
PATCH = os.path.join(REPO, 'tools', 'oxt', 'ide-stack-patches', 'revpreferencesgui-strict-compilation-saved.txt')


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def handler(text, name):
    m = re.search(r'^(?:private\s+)?(?:on|command|function)\s+' + re.escape(name) + r'\b.*?^end\s+' +
                  re.escape(name) + r'\b', text, re.M | re.S | re.I)
    if not m:
        raise AssertionError('no handler ' + name)
    return m.group(0)


def code(text):
    """The lines of a handler without its comments."""
    return [ln.strip() for ln in text.splitlines() if ln.strip() and not ln.strip().startswith('--')]


class StaticTest(unittest.TestCase):

    def test_box_passes_the_click_to_the_group_that_saves_it(self):
        box = read(BOX_SCRIPT)
        self.assertIn('button "Variable Checking"', box)
        lines = code(handler(box, 'mouseup'))
        # the last statement passes the click on, whatever was answered
        self.assertEqual(lines[-2:], ['pass mouseUp', 'end mouseup'])
        # only "Turn on" leaves it ticked
        self.assertIn('if it is "Turn On" then', lines)
        i = lines.index('if it is "Turn On" then')
        self.assertEqual(lines[i + 1:i + 4], ['set the hilite of me to true', 'else',
                                              'set the hilite of me to false'])

    def test_the_question_says_what_the_mode_does(self):
        # the IDE's scripts compile with the mode on: the old text said it
        # was likely to break the IDE (bwmilby, openxtalk.org p=27491)
        box = read(BOX_SCRIPT)
        self.assertNotIn('likely to break', box)
        self.assertIn('does not compile, so a change to it does not take', box)

    def test_group_saves_the_box_as_the_script_editor_preference(self):
        group = read(GROUP_SCRIPT)
        self.assertIn('constant kPropPrefix = "cScriptEditor,"', group)
        self.assertIn('applyPref the cPref of the target, getValue(the long id of the target)',
                      handler(group, 'mouseUp'))
        self.assertIn('oxtIDESetPreference kPropPrefix & pPref, pValue', handler(group, 'applyPref'))

    def test_the_patch_is_the_record_of_the_change(self):
        patch = read(PATCH)
        self.assertIn('file: Toolset/palettes/revpreferencesgui.rev', patch)
        self.assertIn('object: button "Variable Checking" of group "Script Editor" of card "Script Editor"', patch)
        self.assertIn('|   pass mouseUp|', patch)

    def test_a_saved_preference_wins_over_the_developers_default(self):
        get = code(handler(read(IDE_LIBRARY), 'oxtIDEGetPreference'))
        saved = get.index('put the pPreferenceName of stack "revPreferences" into tValue')
        dev = get.index('__DevPreference pPreferenceName, tValue')
        self.assertLess(saved, dev)
        self.assertEqual(get[dev - 1], 'if tValue is empty then')

    def test_developers_default_is_unchanged(self):
        dev = handler(read(IDE_LIBRARY), '__DevPreference')
        self.assertIn('if not oxtEnvironmentIsInstalled() then', dev)
        self.assertRegex(dev, r'case "cScriptEditor,explicitVariables"\s+case "cScriptEditor,preserveVariables"\s+'
                              r'put true into rValue')

    def test_installed_default_is_still_off(self):
        utilities = read(SE_UTILITIES)
        self.assertIn('put "false" into tPrefs["explicitVariables"]', handler(utilities, 'sePrefGetDefaults'))
        default = code(handler(utilities, 'oxtSEGetDefaultPreference'))
        self.assertIn('__DevPreference "cScriptEditor," & pPreference, tDevValue', default)


ENGINE = os.environ.get('OXT_DEV_ENGINE')

CLICK = r'''script "strictprefclick"
on startup
   global gSaved
   local tOut, tBox
   create invisible stack "strictprefstub"
   set the script of stack "strictprefstub" to "on oxtIDESetPreference pName, pValue" & cr & \
         "global gSaved" & cr & "put pValue into gSaved[pName]" & cr & "end oxtIDESetPreference" & cr & \
         "function oxtListScriptEditors" & cr & "return empty" & cr & "end oxtListScriptEditors"
   start using stack "strictprefstub"
   put the long id of button "Variable Checking" of group "Script Editor" of card "Script Editor" \
         of stack $OXT_PREFS_STACK into tBox
   set the hilite of tBox to false
   send "mouseUp" to tBox
   put "off" && the hilite of tBox && gSaved["cScriptEditor,explicitVariables"] & cr after tOut
   -- no dialog without a user interface: the answer is empty, which is
   -- not "Turn on"
   delete variable gSaved
   set the hilite of tBox to true
   send "mouseUp" to tBox
   put "closed" && the hilite of tBox && gSaved["cScriptEditor,explicitVariables"] & cr after tOut
   write tOut to stdout
   quit 0
end startup
'''

READ = r'''script "strictprefread"
on startup
   global gInstalled
   local tOut, tPref, tLib
   create invisible stack "strictprefenv"
   set the script of stack "strictprefenv" to "function oxtEnvironmentIsInstalled" & cr & \
         "global gInstalled" & cr & "return gInstalled" & cr & "end oxtEnvironmentIsInstalled"
   start using stack "strictprefenv"
   put the name of stack $OXT_IDE_LIBRARY into tLib
   insert script of tLib into back
   create invisible stack "revPreferences"
   put "cScriptEditor,explicitVariables" into tPref
   repeat for each item tInstalled in "false,true"
      put tInstalled into gInstalled
      repeat for each item tSaved in "none,false,true"
         if tSaved is "none" then
            set the tPref of stack "revPreferences" to empty
         else
            set the tPref of stack "revPreferences" to tSaved
         end if
         put tInstalled && tSaved && oxtIDEGetPreference(tPref) & cr after tOut
      end repeat
   end repeat
   write tOut to stdout
   quit 0
end startup
'''


@unittest.skipUnless(ENGINE, 'OXT_DEV_ENGINE names a development engine')
class EngineTest(unittest.TestCase):

    def run_script(self, text):
        folder = tempfile.mkdtemp(prefix='oxt-test-strict-pref-')
        self.addCleanup(shutil.rmtree, folder, ignore_errors=True)
        # the stack is copied, so that a click can never save the repository's
        stack = os.path.join(folder, 'revpreferencesgui.rev')
        shutil.copyfile(PREFS_STACK, stack)
        script = os.path.join(folder, 'check.livecodescript')
        with open(script, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        env = dict(os.environ, OXT_PREFS_STACK=stack, OXT_IDE_LIBRARY=IDE_LIBRARY)
        proc = subprocess.run([ENGINE, '-ui', script], cwd=folder, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=120)
        self.assertEqual(proc.returncode, 0, proc.stderr.decode('utf-8', 'replace'))
        return proc.stdout.decode('utf-8', 'replace').split('\n')[:-1]

    def test_clicking_the_box_saves_it(self):
        self.assertEqual(self.run_script(CLICK), [
            'off false false',
            'closed false false',
        ])

    def test_reading_the_preference(self):
        self.assertEqual(self.run_script(READ), [
            # run from a clone: the developers' default only when nothing
            # is saved
            'false none true',
            'false false false',
            'false true true',
            # installed: as before
            'true none ',
            'true false false',
            'true true true',
        ])


if __name__ == '__main__':
    unittest.main()
