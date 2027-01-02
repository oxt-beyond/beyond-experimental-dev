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

"""What a look through the IDE screenshots of every platform found
(December 2026), held here so that it stays fixed: the script editor's
handler list was 100 pixels wide by default, which after its icons and
scroll bar showed six or seven letters of a name ("mouseU", "dragE") on
Windows, Linux and macOS; it is 160 now, and a width the user dragged to is
still the one used (sePrefGet reads the saved preference first).

(It also found colours and cut words in the window that Preferences was
then. ide/tests/preferences/window looks at those of the one it is now.)

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SE_UTILS = os.path.join('ide', 'Toolset', 'palettes', 'script editor', 'behaviors',
                        'revseutilities.livecodescript')
SE_STACK = os.path.join('ide', 'Toolset', 'palettes', 'script editor', 'behaviors',
                        'revsestackbehavior.livecodescript')


def read(rel):
    with open(os.path.join(REPO, rel), encoding='utf-8') as f:
        return f.read()


class HandlerListWidth(unittest.TestCase):

    def test_default_is_wide_enough_for_a_name(self):
        m = re.findall(r'^\s*put (\d+) into tPrefs\["leftSplit"\]', read(SE_UTILS), re.M)
        self.assertEqual(len(m), 1, 'one default for leftSplit')
        self.assertGreaterEqual(int(m[0]), 150)

    def test_the_editor_still_reads_the_saved_width(self):
        # the default is only a default: the layout asks sePrefGet, which
        # gives a saved width first
        self.assertEqual(read(SE_STACK).count('sePrefGet("leftSplit")'), 2)


if __name__ == '__main__':
    unittest.main()
