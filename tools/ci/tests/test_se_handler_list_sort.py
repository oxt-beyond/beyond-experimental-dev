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

"""The script editor's handler list sorts as Preferences says (bwmilby,
openxtalk.org p=27737). Preferences > Script Editor > "Order of the handlers"
saves a value for each of its items; the handler list compared it with
"order-of-appearence", which none was, so "Order-of-appearance" sorted by
type. Each value of the menu, read from the script that has the settings, is
matched here against those that the handler list's update handler tests, as
the engine's "is" compares them (case aside), without an engine.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
PREFS = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'preferences', 'revpreferencessettings.livecodescript')
BEHAVIOR = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'script editor', 'behaviors',
                        'revsehandlerlistbehavior.livecodescript')
PREF = 'editor,sortHandlerList'


def menu_items():
    """The value that each item of the menu saves."""
    with open(PREFS, encoding='utf-8') as f:
        text = f.read()
    row = re.search(r'^ *psRow "(\w+)", "menu", "cScriptEditor,%s",' % re.escape(PREF), text, re.M | re.I)
    if not row:
        raise AssertionError('no menu of Preferences saves %s' % PREF)
    items = re.search(r'^ *psItems "%s", "([^"]*)"$' % row.group(1), text, re.M)
    if not items:
        raise AssertionError('the menu %s has no items' % row.group(1))
    return [item.split('|')[0] for item in items.group(1).split(';')]


def branches():
    """[values tested in order]; the else branch is 'by type'."""
    with open(BEHAVIOR, encoding='utf-8') as f:
        text = f.read()
    out = []
    for line in text.splitlines():
        line = line.strip()
        if line.startswith('--') or 'sePrefGet("%s")' % PREF not in line:
            continue
        m = re.search(r'\bis among the items of "([^"]*)"', line)
        if m:
            out.append([v.lower() for v in m.group(1).split(',')])
            continue
        m = re.search(r'\bis "([^"]*)"', line)
        if m:
            out.append([m.group(1).lower()])
    return out


def sort_for(value):
    for i, values in enumerate(branches()):
        if value.lower() in values:
            return ('alphabetical', 'order-of-appearance')[i]
    return 'by type'


class HandlerListSort(unittest.TestCase):
    def test_the_menu_has_three_choices(self):
        self.assertEqual([i.lower() for i in menu_items()], ['alphabetical', 'order-of-appearance', 'by type'])

    def test_each_choice_sorts_as_it_says(self):
        for item in menu_items():
            self.assertEqual(sort_for(item), item.lower(), item)

    def test_a_value_saved_with_the_old_spelling_still_sorts_by_appearance(self):
        self.assertEqual(sort_for('order-of-appearence'), 'order-of-appearance')

    def test_no_value_saved_sorts_by_type_as_before(self):
        self.assertEqual(sort_for(''), 'by type')


if __name__ == '__main__':
    unittest.main()
