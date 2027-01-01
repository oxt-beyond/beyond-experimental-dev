# Copyright (C) 2027 OXT-Beyond contributors.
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

"""tools/ci/window_leak_check.py without an engine: what it takes for lost, and how it
hears from an engine, with a stand-in for one. The check itself runs with a built engine
in build-windows.yml, build-macos.yml, build-linux.yml and linux-gtk3.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import unittest
from unittest import mock

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORKFLOWS = os.path.join(CI, '..', '..', '.github', 'workflows')
sys.path.insert(0, CI)

import window_leak_check as wlc  # noqa: E402

# Says a round after the other, as the script does, and then what it is told to
ENGINE = '''
import os, sys, time
folder = os.environ['OXT_FOLDER']


def tell(number, text):
    new = os.path.join(folder, 'new')
    with open(new, 'w') as f:
        f.write(text)
    os.rename(new, os.path.join(folder, 'said%d' % number))
    while not os.path.exists(os.path.join(folder, 'seen%d' % number)):
        time.sleep(0.005)


rounds = int(os.environ['OXT_ROUNDS'])
case = os.environ['OXT_CASE']
for i in range(1, rounds + 1):
    if case == 'Ends' and i == 3:
        sys.exit(7)
    if case == 'Fails' and i == 2:
        tell(i, 'ERROR 535,424,1')
    tell(i, str(i))
tell(rounds + 1, 'over')
'''

HEAP = '''Process 4711: 4 zones
All zones: 20741 nodes (3141592 bytes)

   COUNT      BYTES       AVG   CLASS_NAME                                        TYPE    BINARY
   =====      =====       ===   ==========                                        ====    ======
   12000    2000000     166.7   non-object
     340      21760      64.0   NSMutableDictionary                               ObjC    CoreFoundation
       3       1536     512.0   NSThemeFrame                                      ObjC    AppKit
       2       2048    1024.0   OXTStackWindow                                    ObjC    Standalone-Community
       1       1024    1024.0   Class.data (class_rw_t)                           C       libobjc.A.dylib
'''


class Counter(object):
    """One that counts one more window each time"""
    def __init__(self):
        self.windows = 0

    def start(self, process):
        self.pid = process.pid

    def count(self):
        self.windows += 1
        return {'windows': self.windows, 'KB': 100.0}


class WhatIsLost(unittest.TestCase):
    def test_what_grows_each_time_is_lost(self):
        grows = wlc.growth([{'windows': 10, 'KB': 1}, {'windows': 60, 'KB': 2}, {'windows': 110, 'KB': 3}], 50)
        self.assertEqual(grows['windows'], 1.0)
        self.assertEqual(wlc.lost(grows), ['windows'])

    def test_what_is_kept_for_the_next_time_is_not(self):
        # a store that is filled in the second round, and is as it was from then on
        grows = wlc.growth([{'pictures': 0, 'KB': 1}, {'pictures': 50, 'KB': 9}, {'pictures': 51, 'KB': 9}], 50)
        self.assertEqual(wlc.lost(grows), [])

    def test_what_comes_only_later_is_counted_from_nothing(self):
        grows = wlc.growth([{'KB': 1}, {'cursors': 50, 'KB': 1}, {'cursors': 100, 'KB': 1}], 50)
        self.assertEqual(wlc.lost(grows), ['cursors'])

    def test_memory_is_lost_from_so_many_KB(self):
        for platform, little, much in (('linux', 0.9, 1.4), ('windows', 9.0, 30.0), ('mac', 34.0, 300.0)):
            with mock.patch.object(wlc, 'PLATFORM', platform):
                self.assertEqual(wlc.lost({'KB': little}), [])
                self.assertEqual(wlc.lost({'KB': much}), ['KB'])
                # as much as with the engine before
                self.assertEqual(wlc.lost({'KB': much}, {'KB': much}), [])
        self.assertEqual(wlc.told({'KB': 300.0}), 'memory +300.00 KB')

    def test_what_was_lost_before_is_no_news(self):
        self.assertEqual(wlc.lost({'windows': 1.0, 'KB': 0}, {'windows': 1.0, 'KB': 0}), [])
        self.assertEqual(wlc.lost({'windows': 2.0, 'KB': 0}, {'windows': 1.0, 'KB': 0}), ['windows'])
        # (something that there was less of each time before makes nothing of it)
        self.assertEqual(wlc.lost({'windows': 0.1, 'KB': 0}, {'windows': -3.0, 'KB': 0}), [])

    def test_what_a_system_keeps_of_a_case(self):
        # two pictures of the screen each time, with a dictionary for each that a Mac keeps
        two = {'NSMutableDictionary': 2.0, 'KB': 0.5}
        three = {'NSMutableDictionary': 3.0, 'KB': 0.5}
        with mock.patch.object(wlc, 'PLATFORM', 'mac'):
            self.assertEqual(wlc.lost(two, None, 'Screenshots'), [])
            self.assertEqual(wlc.lost(three, None, 'Screenshots'), ['NSMutableDictionary'])
            self.assertEqual(wlc.lost(three, three, 'Screenshots'), [])
            # not of the others, and nothing else of this one
            self.assertEqual(wlc.lost(two, None, 'Titles'), ['NSMutableDictionary'])
            self.assertEqual(wlc.lost({'OXTStackWindow': 1.0, 'KB': 60.0}, None, 'Screenshots'), ['OXTStackWindow', 'KB'])
            # (a window that is left behind has more memory than what is kept for a while)
            self.assertEqual(wlc.lost({'KB': 98.0}, None, 'MoveAndSize'), [])
            self.assertEqual(wlc.lost({'KB': 360.0}, None, 'MoveAndSize'), ['KB'])
        with mock.patch.object(wlc, 'PLATFORM', 'linux'):
            self.assertEqual(wlc.lost(two, None, 'Screenshots'), ['NSMutableDictionary'])

    def test_a_line_says_what_and_how_it_was(self):
        said = []
        two = [{'windows': 0, 'KB': 0}, {'windows': 20, 'KB': 0}]
        one = [{'windows': 0, 'KB': 0}, {'windows': 10, 'KB': 0}]
        self.assertFalse(wlc.judge('Titles', two, one, 10, said.append))
        self.assertTrue(wlc.judge('Titles', one, one, 10, said.append))
        self.assertEqual([re.sub(' +', ' ', line) for line in said], [
            'LOST Titles memory +0.00 KB, windows +2.00; before: memory +0.00 KB, windows +1.00',
            'ok Titles memory +0.00 KB, windows +1.00; before: memory +0.00 KB, windows +1.00'])


class TheEngine(unittest.TestCase):
    def rounds(self, case):
        with tempfile.TemporaryDirectory() as folder:
            script = os.path.join(folder, 'engine.py')
            with open(script, 'w') as f:
                f.write(ENGINE)
            with mock.patch.object(wlc, 'SCRIPT', script):
                return wlc.rounds_of(sys.executable, case, 10, 4, Counter())

    def test_each_round_is_counted(self):
        found, problem = self.rounds('Titles')
        self.assertIsNone(problem)
        self.assertEqual([c['windows'] for c in found], [1, 2, 3, 4])

    def test_an_engine_that_ends_is_told(self):
        found, problem = self.rounds('Ends')
        self.assertEqual(problem, 'the engine ended with 7 after "2"')

    def test_an_error_of_the_script_is_told(self):
        found, problem = self.rounds('Fails')
        self.assertEqual(problem, 'ERROR 535,424,1')


class TheMacsCount(unittest.TestCase):
    def test_classes(self):
        self.assertEqual(dict(wlc.Mac.classes(HEAP)), {
            'NSMutableDictionary': 340, 'NSThemeFrame': 3, 'OXTStackWindow': 2, 'Class.data (class_rw_t)': 1,
            'KB': (2000000 + 21760 + 1536 + 2048 + 1024) / 1024.0})


class TheBuilds(unittest.TestCase):
    def test_run_in_the_builds(self):
        for name, times in (('build-linux.yml', 1), ('linux-gtk3.yml', 1), ('build-macos.yml', 1),
                            ('build-windows.yml', 2)):
            with open(os.path.join(WORKFLOWS, name), encoding='utf-8') as f:
                workflow = f.read()
            self.assertEqual(len(re.findall(r'python3? tools/ci/window_leak_check\.py ', workflow)), times, name)
            # (what it needs on Linux, where the packages are checked)
            for installed in re.findall(r'(?s)pkgs=\((desktop-file-utils .*?)\)', workflow):
                self.assertLessEqual({'xvfb', 'openbox', 'libxres1'}, set(installed.split()), name)


class TheScript(unittest.TestCase):
    def test_the_cases(self):
        names = wlc.cases()
        self.assertGreater(len(names), 20)
        self.assertNotIn(wlc.LEFT, names)
        with open(wlc.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        self.assertIn('\non case%s\n' % wlc.LEFT, script)
        for before in re.findall(r'^on case(\w+)Before$', script, re.M):
            self.assertIn(before, names, 'what is made for a case that is not there')
        for what, table in (('left out', wlc.NOT_FOR), ('something is kept', wlc.KEEPS)):
            for platform, of_these in table.items():
                for name in of_these:
                    self.assertIn(name, names, '%s on %s' % (what, platform))


if __name__ == '__main__':
    unittest.main()
