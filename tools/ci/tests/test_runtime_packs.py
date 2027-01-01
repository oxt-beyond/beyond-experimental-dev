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

"""Runtime packs (beyond-experimental): the standalone builders also find
a target's runtime in the user's own folder,
oxtEnvironmentUserRuntimePackPath() ("<user Runtime folder>/<version>"),
where the Components window will install the runtimes a Core download
leaves out. Read as text here; the everyday IDE tasks' standalone-runtime-
pack runs it in the real IDE (tools/ci/everyday-tasks.livecodescript).

What must hold is that nothing found before is found anywhere else now:
each builder looks in the pack folder only after every folder it looked
in before, and only when those have no runtime for the target.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..', '..')
HOME = os.path.join(ROOT, 'ide', 'Toolset', 'home.livecodescript')
SBLIB = os.path.join(ROOT, 'ide-support', 'revsblibrary.livecodescript')
DESKTOP = os.path.join(ROOT, 'ide-support', 'revsaveasstandalone.livecodescript')
ANDROID = os.path.join(ROOT, 'ide-support', 'revsaveasandroidstandalone.livecodescript')
DEPLOY_ANDROID = os.path.join(ROOT, 'ide-support', 'revdeploylibraryandroid.livecodescript')
WEB = os.path.join(ROOT, 'ide-support', 'revsaveasemscriptenstandalone.livecodescript')
EVERYDAY = os.path.join(ROOT, 'tools', 'ci', 'everyday-tasks.livecodescript')


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


def handler(text, name):
    """The handler's whole text, from its first line to its end line."""
    m = re.search(r'^[ \t]*(?:private )?(?:function|command|on) %s\b.*?^[ \t]*end %s[ \t]*$' % (name, name),
                  text, re.M | re.S)
    if m is None:
        raise AssertionError('no handler %s' % name)
    return m.group(0)


def code(text):
    """The text without its -- and // comments, line by line."""
    return '\n'.join(re.sub(r'^\s*(--|//).*$', '', line) for line in text.split('\n'))


class PackFolder(unittest.TestCase):

    def setUp(self):
        self.fn = handler(read(HOME), 'oxtEnvironmentUserRuntimePackPath')

    def test_a_folder_of_the_user_runtime_folder_named_by_the_version(self):
        self.assertIn('put sToolsPath & "/.version" into tFile', self.fn)
        self.assertIn('return sCustomizationPath & "/Runtime/" & tVersion', self.fn)

    def test_never_the_user_runtime_folder_itself(self):
        # The Android and Web builders read the user Runtime folder before
        # the program's: a pack there would be taken over the program's
        # runtime. No version, no pack folder
        self.assertNotIn('return sCustomizationPath & "/Runtime"\n', self.fn)
        # (however far the script is indented)
        guard = 'if tVersion is empty or not matchText(tVersion, "^[0-9A-Za-z][0-9A-Za-z._+-]*$") then'
        self.assertRegex(self.fn, re.escape(guard) + r'\n[ \t]*return empty\n')
        pattern = re.compile(r'^[0-9A-Za-z][0-9A-Za-z._+-]*$')
        for good in ('0.2.8-experimental.1', '0.2.8-dp.3', '1.0.0+build.5'):
            self.assertRegex(good, pattern)
        for bad in ('..', '../x', 'a/b', '.hidden', 'C:', 'a b', ''):
            self.assertNotRegex(bad, pattern)

    def test_the_version_file_is_read_as_the_menu_bar_reads_it(self):
        self.assertIn('textDecode(tVersion, "utf-8")', self.fn)
        self.assertIn('replace numToCodepoint(13) with empty in tVersion', self.fn)
        self.assertIn('put word 1 of line 1 of tVersion into tVersion', self.fn)


class DesktopBuilder(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.lib = read(SBLIB)

    def test_engine_check_asks_the_old_folders_first(self):
        fn = code(handler(self.lib, 'oxtEngineCheck'))
        old = 'oxtSBEngineCheckIn(pEngine, oxtEnvironmentRuntimePath() & return & oxtEnvironmentUserRuntimePath())'
        new = 'oxtSBEngineCheckIn(pEngine, oxtEnvironmentUserRuntimePackPath())'
        self.assertIn('if %s then\n      return true' % old, fn)
        self.assertIn('return %s' % new, fn)
        self.assertLess(fn.index(old), fn.index(new))

    def test_engine_check_in_is_the_old_check(self):
        # (its Mac cases answer from the first folder alone, as before)
        fn = handler(self.lib, 'oxtSBEngineCheckIn')
        self.assertIn('return there is a directory (tPath & "/Mac OS X/x86-32/Standalone.app")', fn)
        self.assertIn('return there is a directory (tPath & "/Mac OS X/x64-ARM64/Standalone-blank.app")', fn)
        for rel in ('Windows/x86-32', 'Windows/x86-64', 'Linux/x86-32', 'Linux/x86-64', 'Linux/armv6-hf',
                    'Linux/arm64'):
            self.assertIn('if there is a file (tPath & "/%s/Standalone") then' % rel, fn)
        self.assertIn('if there is a folder (tPath & "/Emscripten/js") then', fn)

    def test_the_program_folder_comes_first(self):
        fn = code(handler(self.lib, 'oxtSBRuntimeRootFor'))
        self.assertIn('put oxtEnvironmentRuntimePath() & return & oxtEnvironmentUserRuntimePackPath() into tRoots',
                      fn)
        choose = code(handler(self.lib, 'oxtSBChooseRuntimeRoot'))
        # the first root whose target folder has a runtime, then the first
        # root that has the path at all, else line 1: the program's folder
        runtime = choose.index('if oxtSBRuntimeIn(tRoot & slash & tTarget) then\n         return tRoot')
        exists = choose.index('if there is a file tPath or there is a folder tPath then\n         return tRoot')
        self.assertLess(runtime, exists)
        self.assertIn('put item 1 to 2 of pRelPath into tTarget', choose)
        self.assertEqual(choose.count('return line 1 of pRoots'), 2)

    def test_a_runtime_is_a_name_that_begins_with_standalone(self):
        """In the target folder or a folder directly in it: Standalone,
        Standalone.app, Standalone-blank.app, the web engine's
        standalone-community-<version>.js; never the Support folder that
        every package keeps the Windows sample icons in."""
        fn = code(handler(self.lib, 'oxtSBRuntimeIn'))
        self.assertIn('if there is not a folder pFolder then\n      return false', fn)
        self.assertIn('oxtSBNamesHaveRuntime(files(pFolder) & return & folders(pFolder))', fn)
        self.assertIn('repeat for each line tSub in folders(pFolder)', fn)
        self.assertIn('if tSub is "." or tSub is ".." then', fn)
        names = code(handler(self.lib, 'oxtSBNamesHaveRuntime'))
        self.assertIn('filter pNames with "Standalone*"', names)
        # what the filter takes, as the engine matches it (caseSensitive
        # false by default)
        pattern = re.compile(r'^standalone.*$', re.I)
        for good in ('Standalone', 'Standalone.app', 'Standalone-blank.app', 'standalone-community-0.2.8.js'):
            self.assertRegex(good, pattern)
        for bad in ('Support', 'Externals', 'Sample Icons', 'w32-manifest-template.xml', 'revpdfprinter.dll',
                    'lean', 'emscripten-standalone-template'):
            self.assertNotRegex(bad, pattern)

    def test_the_ide_task_tries_a_folder_with_no_runtime(self):
        fn = handler(read(EVERYDAY), 'ed_standalone_runtime_pack')
        self.assertIn('edMakeFolders tFolder & "/c/Windows/x86-32/Support/Sample Icons", tMade', fn)
        self.assertIn('edMakeFile tFolder & "/d/Windows/x86-32/Standalone", tMade', fn)
        for rel, root in (('Windows/x86-32', 'd'), ('Windows/x86-32/Support', 'd'), ('Windows', 'd'),
                          ('Mac OS X/x64-ARM64', 'd'), ('Windows/x86-64', 'c')):
            self.assertIn('if revSBChooseRuntimeRoot("%s", tRoots) is not (tFolder & "/%s") then' % (rel, root), fn)

    def test_each_target_s_folder_is_the_one_its_engine_is_in(self):
        """oxtSBEngineRuntimeFolder names, for each target, the folder of
        the path oxtSBEnginePath answers; a target missing from one of
        them would never be found in a pack."""
        engine = handler(self.lib, 'oxtSBEnginePath')
        installed = engine.split('if oxtEnvironmentIsInstalled() then', 1)[1].split('\n   else\n', 1)[0]
        self.assertIn('put oxtSBRuntimeRootFor(oxtSBEngineRuntimeFolder(pPlatform)) into tRuntimePath', installed)
        paths = self.cases(installed, r'return tRuntimePath & "/([^"]+)"')
        folders = self.cases(handler(self.lib, 'oxtSBEngineRuntimeFolder'), r'return "([^"]+)"')
        self.assertEqual(sorted(paths), sorted(folders))
        self.assertGreaterEqual(len(paths), 11)
        for target, path in paths.items():
            self.assertTrue(path.startswith(folders[target] + '/'), '%s: %s is not in %s' % (target, path,
                                                                                         folders[target]))

    @staticmethod
    def cases(text, returns):
        """{case label: what the case group returns}"""
        out, pending = {}, []
        for line in text.split('\n'):
            m = re.match(r'\s*case "([^"]+)"', line)
            if m:
                pending.append(m.group(1))
                continue
            m = re.search(returns, line)
            if m and pending:
                for label in pending:
                    out[label] = m.group(1)
                pending = []
        return out

    def test_externals_and_drivers_lists_add_the_pack_only_when_it_is_used(self):
        for name in ('oxtSBDesktopExternalsList', 'oxtSBMobileExternalsList', 'oxtSBDesktopDatabaseDriversList',
                     'oxtSBMobileDatabaseDriversList'):
            fn = code(handler(self.lib, name))
            user = fn.index('put oxtEnvironmentUserRuntimePath() & slash & tPlatformFolder into tTargetFolder')
            pack = fn.index('if oxtSBRuntimeRootFor(tPlatformFolder) is not oxtEnvironmentRuntimePath() then')
            self.assertLess(user, pack, name)

    def test_the_desktop_builder_takes_its_runtime_folder_the_same_way(self):
        fn = code(handler(read(DESKTOP), 'oxtStandalonePlatformDetails'))
        self.assertIn('put oxtSBRuntimeRootFor(tArchFolder) & slash & tArchFolder into tRuntimeFolder', fn)
        self.assertNotIn('put oxtEnvironmentRuntimePath() & slash & tArchFolder into tRuntimeFolder', fn)


    def test_the_windows_manifest_templates_are_the_runtime_s(self):
        # (a Core install has no Windows runtime of its own: the templates
        # are in the pack beside the runtime it adds)
        fn = code(handler(read(DESKTOP), 'oxtSaveAsWindowsStandalone'))
        self.assertIn('put oxtSBRuntimeRootFor("Windows/" & tRuntimeDir) into tManifestRoot', fn)
        for name in ('w32-manifest-template.xml', 'w32-manifest-template-trustinfo.xml',
                     'w32-manifest-template-dpiaware.xml'):
            self.assertIn('put tManifestRoot & "/Windows/" & tRuntimeDir & "/%s"' % name, fn.replace('&  "', '& "'))
            self.assertNotIn('oxtEnvironmentRuntimePath() & "/Windows/" & tRuntimeDir & "/%s"' % name,
                             fn.replace('&  "', '& "'))
        # (an IDE run from the repository reads them where it always did)
        self.assertRegex(fn, r'if oxtEnvironmentIsInstalled\(\) then\s+put oxtSBRuntimeRootFor\("Windows/" & tRuntimeDir\) into tManifestRoot\s+else\s+put oxtEnvironmentRuntimePath\(\) into tManifestRoot')


class AndroidAndWeb(unittest.TestCase):

    def test_android_takes_the_pack_last(self):
        fn = code(handler(read(ANDROID), 'revMobileRuntimeFolder'))
        override = fn.index('oxtOverrideRuntimePath()')
        user = fn.index('oxtEnvironmentUserRuntimePath() & slash & "Android" into tUserPath')
        pack = fn.index('put revMobileRuntimePackFolder() into tPackPath')
        self.assertLess(override, user)
        self.assertLess(user, pack)
        self.assertIn('if there is no folder tSystemPath then', fn)
        self.assertTrue(fn.rstrip().endswith('return tSystemPath\nend revMobileRuntimeFolder'))

    def test_android_works_in_an_ide_from_before_packs(self):
        # tools/ci/android_check.py overlay runs these files in a released
        # IDE, which has no oxtEnvironmentUserRuntimePackPath
        for path, name in ((ANDROID, 'revMobileRuntimePackFolder'), (DEPLOY_ANDROID, 'searchMobileRuntimeFolder')):
            fn = code(handler(read(path), name))
            call = fn.index('oxtEnvironmentUserRuntimePackPath()')
            self.assertGreater(call, fn.index('try'), name)
            self.assertLess(call, fn.index('catch tError'), name)
            self.assertNotIn('oxtSBRuntimeRootFor', fn, name)

    def test_android_tools_search_the_pack_after_both_folders(self):
        fn = code(handler(read(DEPLOY_ANDROID), 'searchMobileRuntimeFolder'))
        user = fn.index('oxtEnvironmentUserRuntimePath() & slash & "Android" & slash & pCommand')
        system = fn.index('oxtEnvironmentRuntimePath() & slash & "Android" & slash & pCommand')
        pack = fn.index('oxtEnvironmentUserRuntimePackPath()')
        self.assertLess(user, system)
        self.assertLess(system, pack)

    def test_web_takes_the_pack_last(self):
        fn = code(handler(read(WEB), 'getRuntimeFolder'))
        user = fn.index('put oxtEnvironmentUserRuntimePath() into tUserPath')
        pack = fn.index('return oxtSBRuntimeRootFor("Emscripten/js") & tRelFolder')
        self.assertLess(fn.index('oxtOverrideRuntimePath()'), user)
        self.assertLess(user, pack)


class EverydayTask(unittest.TestCase):

    def test_the_ide_task_runs_and_tidies_up(self):
        text = read(EVERYDAY)
        tasks = re.search(r'^constant kTasks = "([^"]*)"', text, re.M).group(1).split(',')
        self.assertIn('standalone-runtime-pack', tasks)
        fn = handler(text, 'ed_standalone_runtime_pack')
        # skipped in a release's IDE, which has no runtime packs
        self.assertIn('return "skipped"', fn.split('end try', 1)[0])
        for check in ('revSBEnginePath("Linux armv6-hf")', 'revEngineCheck("Linux armv6-hf")',
                      'revSBChooseRuntimeRoot(', 'revSBEnginePath(tOwn)'):
            self.assertIn(check, fn)
        # what it made is removed whether it passed or not
        self.assertEqual(fn.count('edRemoveMade tMade'), 2)
        self.assertIn('catch tWhy\n      edRemoveMade tMade\n      throw tWhy', fn)


if __name__ == '__main__':
    unittest.main()
