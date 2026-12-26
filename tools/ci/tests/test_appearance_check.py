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

"""tools/ci/appearance_check.py: what passes and what fails, from the lines
the engine logs; the keyfile it writes; and that the check script, the
workflow and the Python agree on the steps.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CI)

import appearance_check  # noqa: E402

REPO = os.path.dirname(os.path.dirname(CI))

GOOD = [
    'INFO platform=Linux version=9.7.1 processor=x86_64',
    'DEFAULT false light 0',
    'MESSAGE dark 1',
    'OPTIN dark 1',
    'WROTE default ',
    'MESSAGE light 2',
    'SWITCH light 2',
    'WROTE prefer-dark ',
    'MESSAGE dark 3',
    'BACK dark 3',
    'MESSAGE light 4',
    'OPTOUT light 4',
    'WROTE default ',
    'QUIET light 4',
    'QUIT 12345',
]


DARK = [
    'INFO platform=Linux version=9.7.1 processor=x86_64',
    'DEFAULT false light 0',
    'WORDS White 0,0,0 0,0,0',
    'WORDS Label 0,0,0 0,0,0',
    'WORDS Check 0,0,0 0,0,0',
    'WORDS Light 0,0,0 0,0,0',
    'WORDS Night 238,238,236 238,238,236',
    'WORDS Plain 238,238,236 238,238,236',
    'QUIT 12345',
]
LIGHT = [x if not x.startswith('WORDS') else 'WORDS %s 26,26,26 26,26,26' % x.split()[1] for x in DARK]


def failures(result):
    return [name for name, ok, _ in appearance_check.evaluate(result) if not ok]


def word_failures(theme, result):
    return [name for name, ok, _ in appearance_check.evaluate_words(theme, result) if not ok]


class Evaluate(unittest.TestCase):
    def test_a_good_run_passes(self):
        self.assertEqual(failures(GOOD), [])

    def test_the_old_engine_fails(self):
        # An engine without the property: setting it is an error, and the
        # systemAppearance is always light
        old = ['DEFAULT false light 0', 'ERROR 192,0,0: property not found', 'QUIT 1']
        self.assertIn('the script ran without an error', failures(old))
        self.assertTrue(any(f.startswith('OPTIN') for f in failures(old)))

    def test_a_desktop_switch_not_followed_fails(self):
        result = [x if not x.startswith('SWITCH') else 'SWITCH dark 1' for x in GOOD]
        self.assertEqual([f for f in failures(result) if f.startswith('SWITCH')], [
            'SWITCH: the systemAppearance is light after 2 systemAppearanceChanged'])

    def test_a_message_while_opted_out_fails(self):
        result = [x if not x.startswith('QUIET') else 'QUIET light 5' for x in GOOD]
        self.assertEqual(failures(result), ['QUIET: the systemAppearance is light after 4 systemAppearanceChanged'])

    def test_twice_for_one_switch_fails(self):
        result = [x if not x.startswith('BACK') else 'BACK dark 4' for x in GOOD]
        self.assertEqual(failures(result), ['BACK: the systemAppearance is dark after 3 systemAppearanceChanged'])

    def test_on_by_default_fails(self):
        result = ['DEFAULT true dark 0'] + GOOD[2:]
        self.assertIn('as it starts, the useDesktopAppearance is false and the systemAppearance light',
                      failures(result))

    def test_no_quit_fails(self):
        self.assertEqual(failures(GOOD[:-1]), ['the engine quit when it was done'])


class EvaluateWords(unittest.TestCase):
    def test_good_runs_pass(self):
        self.assertEqual(word_failures('dark', DARK), [])
        self.assertEqual(word_failures('light', LIGHT), [])

    def test_the_old_engine_fails_in_the_dark(self):
        # Up to 0.2.10 every control had the dark theme's words
        old = [x if not x.startswith('WORDS') else 'WORDS %s 238,238,236 238,238,236' % x.split()[1] for x in DARK]
        self.assertEqual(word_failures('dark', old), [
            "dark theme: %s's words are dark (%s)" % (name, what)
            for name in appearance_check.OLD_ON_LIGHT for what in ('the effective foregroundColor', 'as drawn')])

    def test_read_but_not_drawn_fails(self):
        # white words on the white field: nothing but white in its picture
        result = [x if not x.startswith('WORDS White') else 'WORDS White 0,0,0 255,255,255' for x in DARK]
        self.assertEqual(word_failures('dark', result), ["dark theme: White's words are dark (as drawn)"])

    def test_black_everywhere_fails(self):
        # not on a dark colour of the stack's own, nor on the theme's
        result = [x if not x.startswith('WORDS') else 'WORDS %s 0,0,0 0,0,0' % x.split()[1] for x in DARK]
        self.assertEqual(word_failures('dark', result), [
            "dark theme: Night's words are light (the effective foregroundColor)",
            "dark theme: Night's words are light (as drawn)",
            "dark theme: Plain's words are light (the effective foregroundColor)"])

    def test_a_systemAppearance_that_follows_unasked_fails(self):
        result = [x if not x.startswith('DEFAULT') else 'DEFAULT false dark 0' for x in DARK]
        self.assertEqual(word_failures('dark', result), [
            'dark theme: the useDesktopAppearance is false and the systemAppearance light'])

    def test_a_control_left_out_fails(self):
        result = [x for x in LIGHT if not x.startswith('WORDS Check')]
        self.assertEqual(len(word_failures('light', result)), 2)

    def test_an_error_or_no_quit_fails(self):
        self.assertEqual(word_failures('light', LIGHT[:-1]), ['light theme: the engine quit when it was done'])
        self.assertEqual(word_failures('light', LIGHT[:-1] + ['ERROR 1,2,3', 'QUIT 1']),
                         ['light theme: the script ran without an error'])


class Files(unittest.TestCase):
    def test_keyfile(self):
        self.assertEqual(appearance_check.keyfile_text('prefer-dark'),
                         "[org/gnome/desktop/interface]\ncolor-scheme='prefer-dark'\n")

    def test_the_themes(self):
        with tempfile.TemporaryDirectory() as work:
            for theme, words in (('dark', '#eeeeec'), ('light', '#1a1a1a')):
                env = appearance_check.theme_environment(theme, work)
                with open(env['GTK2_RC_FILES'], encoding='utf-8') as f:
                    self.assertIn('text[NORMAL] = "%s"' % words, f.read())
                self.assertEqual(env['OXT_APPEARANCE_WORDS'], theme)
                # (a build with GTK 3 reads this one)
                self.assertEqual(env['GTK_THEME'], 'Adwaita:dark' if theme == 'dark' else 'Adwaita')

    def test_the_script_logs_every_step(self):
        with open(appearance_check.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        self.assertIn('logLine "DEFAULT"', script)
        for name, _, _ in appearance_check.EXPECTED:
            self.assertIn('step "%s"' % name, script)
        self.assertIn('constant kOldControls = "%s"' % ','.join(
            appearance_check.OLD_ON_LIGHT + appearance_check.OLD_OTHERS), script)
        self.assertIn('logLine "WORDS"', script)
        # the keyfile's group, as the Python writes it
        self.assertIn(appearance_check.KEYFILE_GROUP, script)

    def test_the_linux_build_runs_it(self):
        with open(os.path.join(REPO, '.github', 'workflows', 'build-linux.yml'), encoding='utf-8') as f:
            workflow = f.read()
        self.assertRegex(workflow, r'python3 tools/ci/appearance_check\.py --engine "\$OXT_ROOT/Runtime/Linux/')
        self.assertIn('gsettings-desktop-schemas', workflow)


if __name__ == '__main__':
    unittest.main()
