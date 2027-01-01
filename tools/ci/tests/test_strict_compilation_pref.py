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

"""Strict compilation mode, which Preferences > Script Editor has as "Every
variable has to be declared" (bwmilby, openxtalk.org p=27488 and p=27489).

The choice was never saved by the box that the window had before, and run
from a clone, oxtIDEGetPreference put the IDE developers' default (on) above
a saved value, so that it came back on whenever a script editor read its
preferences again.

That the switch keeps the choice, and that every open editor has it at once,
is tested in a running IDE (ide/tests/preferences/settings and window). The
static tests here run everywhere. With OXT_DEV_ENGINE naming a development
engine, the engine test reads the preference for real, from the library of
this repository.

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
PREFERENCES = os.path.join(TOOLSET, 'palettes', 'preferences', 'revpreferencessettings.livecodescript')
IDE_LIBRARY = os.path.join(TOOLSET, 'libraries', 'revidelibrary.8.livecodescript')
SE_UTILITIES = os.path.join(TOOLSET, 'palettes', 'script editor', 'behaviors', 'revseutilities.livecodescript')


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

    def test_the_switch_keeps_the_choice_under_the_preferences_name(self):
        row = re.search(r'^ *psRow "editorStrict", "switch", "([^"]*)", (\w+), ', read(PREFERENCES), re.M)
        self.assertIsNotNone(row)
        self.assertEqual(row.groups(), ('cScriptEditor,explicitVariables', 'false'))

    def test_it_says_what_the_mode_does(self):
        # the IDE's scripts compile with the mode on: the question of before
        # said it was likely to break the IDE (bwmilby, openxtalk.org
        # p=27491). It is the user's own older scripts that it can refuse
        text = read(PREFERENCES)
        row = text[text.index('psRow "editorStrict"'):]
        row = row[:row.index('psRow', 5)]
        self.assertNotIn('break', row)
        self.assertIn('no local or global names is not taken', row)
        self.assertIn('Older scripts may not be taken either', row)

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
        script = os.path.join(folder, 'check.livecodescript')
        with open(script, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
        env = dict(os.environ, OXT_IDE_LIBRARY=IDE_LIBRARY)
        proc = subprocess.run([ENGINE, '-ui', script], cwd=folder, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.PIPE, timeout=120)
        self.assertEqual(proc.returncode, 0, proc.stderr.decode('utf-8', 'replace'))
        return proc.stdout.decode('utf-8', 'replace').split('\n')[:-1]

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
