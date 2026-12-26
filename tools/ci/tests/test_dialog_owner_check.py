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

"""tools/ci/dialog_owner_check.py: how it judges what it saw, and that the
workflow runs it (Experimental's issue 144: under GNOME, dragging a dialog of
the IDE pulled the docked menu bar out of its place).

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.dirname(HERE))

import dialog_owner_check as doc  # noqa: E402

MARKED, UNMARKED = (True, False), (False, True)


def seen(docked):
    """What a run saw when the docked menu bar's dialogs were like that."""
    result = {}
    for owner in doc.OWNERS:
        look = docked if owner == 'docked' else MARKED
        for dialog in doc.DIALOGS:
            result[owner, dialog] = look
        result[owner, 'told'] = look[0]
    return result


def but(what, key, value):
    """The same, with one thing changed."""
    return dict(list(what.items()) + [(key, value)])


def failed(attaches, what):
    return [text for ok, text, _ in doc.judge('x', attaches, what) if not ok]


class JudgeTest(unittest.TestCase):
    def test_as_expected_passes(self):
        self.assertEqual(failed(True, seen(UNMARKED)), [])
        self.assertEqual(failed(False, seen(MARKED)), [])

    def test_0_2_10_fails_under_gnome_only(self):
        # Every dialog had the mark, whatever it belonged to
        self.assertEqual(len(failed(True, seen(MARKED))), 3)
        self.assertTrue(all('docked menu bar' in what for what in failed(True, seen(MARKED))))

    def test_no_mark_elsewhere_fails(self):
        self.assertEqual(len(failed(False, seen(UNMARKED))), 3)
        for owner in ('titled', 'user'):
            self.assertEqual(len(failed(True, but(seen(UNMARKED), (owner, 'file'), UNMARKED))), 1)

    def test_the_keyboard_is_asked_for(self):
        self.assertEqual(len(failed(True, but(seen(UNMARKED), ('docked', 'file'), (False, False)))), 1)
        self.assertEqual(len(failed(True, but(seen(UNMARKED), ('docked', 'told'), True))), 1)

    def test_missing_dialog_or_error_fails(self):
        what = seen(UNMARKED)
        del what['user', 'file']
        self.assertEqual(len(failed(True, what)), 1)
        self.assertIn('ran to its end', failed(True, but(what, 'error', 'ERROR x'))[0])
        self.assertEqual(len(failed(True, {})), 9)


class FilesTest(unittest.TestCase):
    def read(self, *path):
        with open(os.path.join(ROOT, *path), encoding='utf-8') as f:
            return f.read()

    def test_the_script_opens_each_owner(self):
        owners = re.search(r'^constant kOwners = "([^"]*)"', self.read('tools', 'ci', 'dialog-owner-check.livecodescript'), re.M)
        self.assertEqual(owners.group(1).split(','), list(doc.OWNERS))

    def test_the_engine_knows_the_names(self):
        # The names the check gives its window managers are those the engine
        # goes by: "GNOME Shell", and any with "Mutter" in it
        engine = self.read('engine', 'src', 'lnxmisc.cpp')
        self.assertIn('strcmp(t_name, "GNOME Shell") == 0 || strstr(t_name, "Mutter") != nil', engine)
        for name, attaches in doc.WINDOW_MANAGERS:
            self.assertEqual(name == 'GNOME Shell' or 'Mutter' in name, attaches, name)

    def test_workflow_runs_the_check(self):
        self.assertIn('tools/ci/dialog_owner_check.py --engine', self.read('.github', 'workflows', 'build-linux.yml'))


if __name__ == '__main__':
    unittest.main()
