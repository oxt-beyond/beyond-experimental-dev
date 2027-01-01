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
"""Uninstalling an extension takes the stacks its folder held out of
memory (bwmilby, forum, 2026-12-05). The stack of a script library stayed
in memory after its files were deleted, so installing it again, or a newer
version (which uninstalls the older first), met a stack of the same name:
the IDE asked whether to save or purge it, and the library in use stayed
the old one until a restart. ide/tests/extensionmanager/uninstallstacks
installs, uninstalls, installs again and upgrades a script library in the
IDE.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
LIBRARY = os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'revideextensionlibrary.livecodescript')
IDE_TEST = os.path.join(REPO, 'ide', 'tests', 'extensionmanager', 'uninstallstacks.livecodescript')


def read(path):
    with open(path, encoding='utf-8-sig') as f:
        return f.read()


def handler(text, name):
    m = re.search(r'^[ \t]*(?:private[ \t]+)?(?:command|on|function)[ \t]+%s\b(.*?)^[ \t]*end[ \t]+%s\b'
                  % (re.escape(name), re.escape(name)), text, re.M | re.S)
    if m is None:
        raise AssertionError('no handler ' + name)
    return m.group(1)


def code(body):
    return '\n'.join(line.split('--', 1)[0].split('#', 1)[0] for line in body.splitlines())


class UninstallStacksTest(unittest.TestCase):
    def setUp(self):
        self.text = read(LIBRARY)

    def test_uninstall_removes_the_stacks_after_unloading(self):
        body = code(handler(self.text, 'oxtIDEExtensionUninstall'))
        unload = body.index('__extensionUnload tCacheIndex, tName, 80')
        remove = body.index('__extensionUninstallRemoveStacks tInstallPath')
        self.assertLess(unload, remove)
        self.assertLess(remove, body.index('__extensionUninstallComplete tCacheIndex'))

    def test_only_the_user_extensions_folder(self):
        body = code(handler(self.text, '__extensionUninstallRemoveStacks'))
        self.assertIn('begins with oxtIDESpecialFolderPath("user extensions") & slash', body)
        self.assertIn('if tFile begins with pInstallPath & slash then', body)
        self.assertIn('repeat for each line tStack in the mainStacks', body)

    def test_removed_as_the_ide_purges_a_stack(self):
        body = code(handler(self.text, '__extensionUninstallRemoveStacks'))
        lock = body.index('lock messages')
        self.assertLess(body.index('dispatch "oxtAOUpdateForDeleteStack" with tStack'), lock)
        self.assertLess(lock, body.index('delete stack tStack'))
        self.assertLess(body.index('delete stack tStack'), body.index('set the lockMessages to tLock'))

    def test_turning_an_extension_off_is_unchanged(self):
        # The Extension Manager's Unload (oxtIDEExtensionUnload) keeps the
        # stack in memory, as before: only an uninstall deletes its files
        self.assertNotIn('__extensionUninstallRemoveStacks', handler(self.text, 'oxtIDEExtensionUnload'))
        self.assertNotIn('__extensionUninstallRemoveStacks', handler(self.text, '__UnloadExtension'))

    def test_ide_test_upgrades(self):
        ide = code(read(IDE_TEST))
        self.assertIn('on TestUninstallThenUpgrade', ide)
        self.assertIn('TestAssert "an uninstalled library\'s stack is out of memory", there is not a stack kName', ide)
        self.assertIn('TestAssert "the library in use is 1.0.1\'s", __Ping() is "1.0.1"', ide)


if __name__ == '__main__':
    unittest.main()
