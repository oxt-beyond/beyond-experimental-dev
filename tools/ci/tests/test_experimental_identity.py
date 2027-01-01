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

"""beyond-experimental is OXT-Beyond Experimental, which installs beside a
released OXT-Beyond and never over it, and never shares its files: on
the Mac its own app name and bundle id (and OXT-Beyond's document types
imported at rank Alternate, not taken over), on Windows its own names,
file types and no Applications\\OXT-Beyond.exe key (test_experimental_
installer.py has the AppId and folders), on Linux its own install names
and file types only when asked for, its own per-user folders, its own
update check and release titles. The CI tools still find an older
release's OXT-Beyond.app. The installed layouts are checked by the build
workflows (build-macos.yml, test-installer.ps1, test_linux_package.py).

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import shutil
import sys
import tempfile
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import package  # noqa: E402

NAME = 'OXT-Beyond Experimental'
OXT_BEYOND_ID = 'io.github.sethmorrowsoftware.oxt-beyond'


def read(*rel):
    with open(os.path.join(REPO, *rel), encoding='utf-8-sig') as f:
        return f.read()


class MacApp(unittest.TestCase):

    def plist(self):
        build = {
            'CFBundleExecutable': 'LiveCode-Community',
            'CFBundleIdentifier': 'com.runrev.livecode',
            'CFBundleShortVersionString': '9.7.0',
            'CFBundleDocumentTypes': [{'CFBundleTypeName': 'LiveCode Stack', 'LSItemContentTypes':
                                       ['com.runrev.livecode.stack']}],
            'UTExportedTypeDeclarations': [
                {'UTTypeIdentifier': 'com.runrev.livecode.stack',
                 'UTTypeTagSpecification': {'public.filename-extension': ['livecode']}},
                {'UTTypeIdentifier': 'com.runrev.livecode.stack',
                 'UTTypeTagSpecification': {'public.filename-extension': 'livecodescript'}}],
        }
        return package.mac_info_plist(build, '0.2.8-experimental.2', '202611300100', ('arm64', 'x86_64'),
                                      'OXT-Beyond', '10.15')

    def test_its_own_name_and_bundle_id(self):
        out = self.plist()
        self.assertEqual(out['CFBundleIdentifier'], 'io.github.sethmorrowsoftware.oxt-beyond-experimental')
        self.assertNotEqual(out['CFBundleIdentifier'], OXT_BEYOND_ID)
        self.assertEqual(out['CFBundleName'], NAME)
        self.assertEqual(out['CFBundleDisplayName'], NAME)
        self.assertTrue(out['CFBundleGetInfoString'].startswith(NAME + ' 0.2.8-experimental.2'))
        # the engine inside keeps its name
        self.assertEqual(out['CFBundleExecutable'], 'OXT-Beyond')

    def test_oxt_beyond_s_types_imported_and_not_taken_over(self):
        out = self.plist()
        self.assertNotIn('UTExportedTypeDeclarations', out)
        imported = {d['UTTypeIdentifier']: d for d in out['UTImportedTypeDeclarations']}
        self.assertEqual(imported[OXT_BEYOND_ID + '.stack']['UTTypeTagSpecification'],
                         {'public.filename-extension': ['oxtstack']})
        self.assertEqual(imported[OXT_BEYOND_ID + '.script']['UTTypeTagSpecification'],
                         {'public.filename-extension': ['oxtscript']})
        # LiveCode's two declarations of one identifier, as one
        self.assertEqual(imported['com.runrev.livecode.stack']['UTTypeTagSpecification'],
                         {'public.filename-extension': ['livecode', 'livecodescript']})
        ranks = {t['LSItemContentTypes'][0]: t['LSHandlerRank'] for t in out['CFBundleDocumentTypes']}
        # LiveCode's stack types by UTI (#717), and the build's list, which
        # starts with com.runrev.livecode.stack
        self.assertEqual(ranks, {OXT_BEYOND_ID + '.stack': 'Alternate', OXT_BEYOND_ID + '.script': 'Alternate',
                                 'com.runrev.revolution.stack': 'Alternate',
                                 'com.runrev.livecode.stack': 'Alternate'})

    def test_the_app_bundle_is_named_apart_and_the_rest_keeps_its_names(self):
        mac = package.PLATFORMS['mac-universal']
        self.assertEqual(mac.engine, NAME + '.app')
        self.assertEqual(mac.engine_executable, NAME + '.app/Contents/MacOS/OXT-Beyond')
        self.assertEqual(mac.tools, NAME + '.app/Contents/Tools/')
        for name in ('mac-arm64', 'mac-x86_64'):
            self.assertEqual(package.PLATFORMS[name].engine, NAME + '.app')
        self.assertEqual(package.PLATFORMS['win-x86_64'].engine, 'OXT-Beyond.exe')
        self.assertEqual(package.PLATFORMS['linux-x86_64'].engine, 'OXT-Beyond')

    def test_the_tools_find_an_older_release_s_app(self):
        mac = package.PLATFORMS['mac-universal']
        root = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, root, ignore_errors=True)
        os.makedirs(os.path.join(root, 'OXT-Beyond.app', 'Contents', 'Tools'))
        old = package.platform_in(mac, root)
        self.assertEqual(old.engine, 'OXT-Beyond.app')
        self.assertEqual(old.engine_executable, 'OXT-Beyond.app/Contents/MacOS/OXT-Beyond')
        self.assertEqual(old.tools, 'OXT-Beyond.app/Contents/Tools/')
        self.assertEqual(mac.engine, NAME + '.app', 'the platform itself is left as it is')
        # its own name first, when both are there
        os.makedirs(os.path.join(root, NAME + '.app', 'Contents', 'Tools'))
        self.assertIs(package.platform_in(mac, root), mac)
        win = package.PLATFORMS['win-x86_64']
        self.assertIs(package.platform_in(win, root), win)
        self.assertTrue(package.mac_app_top(mac, NAME + '.app'))
        self.assertTrue(package.mac_app_top(mac, 'OXT-Beyond.app'))
        self.assertFalse(package.mac_app_top(mac, 'OXT-Beyond-0.2.8'))
        self.assertFalse(package.mac_app_top(package.PLATFORMS['linux-x86_64'], 'OXT-Beyond.app'))

    def test_the_layout_finders_use_it(self):
        rlc = read('tools', 'ci', 'run_livecode_check.py')
        self.assertIn('root = dest if package.mac_app_top(p, top) else os.path.join(dest, top)', rlc)
        self.assertIn('p = package.platform_in(p, root)', rlc)
        self.assertIn('rlc.package.mac_app_top(p, top)', read('tools', 'ci', 'android_check.py'))

    def test_the_workflow_checks_the_new_identity(self):
        wf = read('.github', 'workflows', 'build-macos.yml')
        self.assertIn('check CFBundleIdentifier io.github.sethmorrowsoftware.oxt-beyond-experimental', wf)
        self.assertIn('check CFBundleName "OXT-Beyond Experimental"', wf)
        self.assertIn('check CFBundleDocumentTypes:0:LSHandlerRank Alternate', wf)
        self.assertIn('the disk image has an OXT-Beyond.app', wf)
        self.assertNotIn('"$mnt/OXT-Beyond.app" "$RUNNER_TEMP', wf)
        self.assertIn("Check that OXT-Beyond's user folder stayed", wf)


class UserFolders(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.home = read('ide', 'Toolset', 'home.livecodescript')

    def test_its_own_folder_names(self):
        self.assertIn('constant kUserFolderName = "OXT-Beyond Experimental"', self.home)
        self.assertIn('constant kLinuxUserFolderName = "oxt-beyond-experimental"', self.home)
        self.assertNotIn('constant kUserFolderName = "OXT-Beyond"\n', self.home)
        for sub in ('preferences', 'cache', 'crashlogs', 'documentationcache'):
            self.assertIn('put the folder & slash & "." & oxtInternal__LinuxUserFolderName() & "/%s"' % sub,
                          self.home)
        self.assertIn('put "~/." & oxtInternal__LinuxUserFolderName() & "/logs/"', self.home)
        self.assertNotIn('"." & kLinuxUserFolderName', self.home)
        self.assertNotIn('toLower(tForkName)', self.home)
        self.assertNotIn('toLower(kUserFolderName)', self.home)

    def test_its_own_user_folder(self):
        # (Preferences goes back to the same folder, so it has a function of
        # its own)
        setup = re.search(r'^command oxtInternal__SetupCustomizationPath\b.*?^end oxtInternal__SetupCustomizationPath',
                          self.home, re.M | re.S).group(0)
        self.assertIn('put oxtInternal__DefaultCustomizationPath() into sCustomizationPath', setup)
        fn = re.search(r'^function oxtInternal__DefaultCustomizationPath\b.*?^end oxtInternal__DefaultCustomizationPath',
                       self.home, re.M | re.S).group(0)
        code = '\n'.join(l for l in fn.split('\n') if not l.strip().startswith('--'))
        self.assertIn('"OXT-Beyond_Experimental_extensions"', code)
        self.assertIn('"/OXT-Beyond Experimental extensions"', code)
        self.assertIn('"/OXT-Beyond Experimental"', code)
        for theirs in ('"OXT-Beyond_extensions"', '"/OXT-Beyond extensions"', '"/OXT-Beyond"'):
            self.assertNotIn(theirs, code)
        # the desktop's Linux folder, and the web IDE's (below) only on the web
        linux = code[code.index('case "Linux"'):code.index('case "Windows"')]
        self.assertRegex(linux, r'if the platform is "HTML5" then\n\s*put the folder & slash & '
                                r'kWebCustomizationFolderName into tPath\n\s*else\n\s*'
                                r'put the folder & slash & "OXT-Beyond_Experimental_extensions"')

    def test_the_web_ide_keeps_its_folders(self):
        # A browser has nothing to install over, and keeps the web IDE's
        # home folder from one visit to the next: an update of the site must
        # find a web user's preferences and extensions where 0.2.8-
        # experimental.1 kept them (web-ide.yml's upgrade job, kept step)
        self.assertIn('constant kWebUserFolderName = "oxt-beyond"', self.home)
        self.assertIn('constant kWebCustomizationFolderName = "OXT-Beyond_extensions"', self.home)
        fn = re.search(r'^private function oxtInternal__LinuxUserFolderName\n(.*?)^end oxtInternal__LinuxUserFolderName',
                       self.home, re.M | re.S)
        self.assertIsNotNone(fn)
        body = [l.strip() for l in fn.group(1).split('\n') if l.strip()]
        self.assertEqual(body, ['if the platform is "HTML5" then return kWebUserFolderName',
                                'return kLinuxUserFolderName'])
        # (the web IDE's folders are Linux's: oxtEnvironmentPlatform)
        platform = re.search(r'function oxtEnvironmentPlatform\b.*?end oxtEnvironmentPlatform', self.home, re.S).group(0)
        self.assertRegex(platform, r'case "HTML5"\n\s*case "Linux"\n\s*put "Linux" into tPlatform')

    def test_oxt_beyond_s_mac_folder_is_never_moved(self):
        # OXT-Beyond's own move of Documents/OXT-Beyond extensions
        self.assertNotIn('revInternal__MacUserFolder(', self.home)
        self.assertNotIn('rename folder tOld to tNew', self.home)
        self.assertNotIn('ln -s', self.home)


class UpdatesAboutAndReleases(unittest.TestCase):

    def test_the_update_check_reads_its_own_releases(self):
        lib = read('ide', 'Toolset', 'libraries', 'oxtbeyondupdater.livecodescript')
        for name, url in (('kLatestReleaseApiUrl',
                           'https://api.github.com/repos/SethMorrowSoftware/beyond-experimental/releases/latest'),
                          ('kReleaseListApiUrl',
                           'https://api.github.com/repos/SethMorrowSoftware/beyond-experimental/releases?per_page=30'),
                          ('kReleasesPageUrl', 'https://github.com/SethMorrowSoftware/beyond-experimental/releases')):
            self.assertIn('constant %s = "%s"' % (name, url), lib)
        self.assertNotIn('repos/SethMorrowSoftware/OpenXTalk-Beyond', lib)
        self.assertIn('constant kProductName = "%s"' % NAME, lib)

    def test_about_and_the_menu_bar_title_say_experimental(self):
        # the menu bar's title and the About box take the first item
        with open(os.path.join(REPO, 'ide', 'about.dat'), 'rb') as f:
            first = f.read().decode('utf-8').split('%', 1)[0]
        self.assertEqual(first, NAME)

    def test_home_says_experimental(self):
        # Home's sidebar, on the desktop and in the web IDE's desktop
        # layout: the name, and under it which one this is
        for parts in (('ide', 'Toolset', 'palettes', 'learn', 'revlearnkit.livecodescript'),
                      ('ide', 'Toolset', 'palettes', 'web home', 'revwebhome.livecodescript')):
            text = read(*parts)
            self.assertRegex(text, r'Label\("sideSub", \w+R\(66, 45, \w+ - 8, 61\), "Experimental: learn and build", 11,')
            self.assertNotIn('"Home: learn, explore, build"', text)

    def test_releases_are_titled_so(self):
        self.assertIn('title="OXT-Beyond Experimental $VERSION"', read('.github', 'workflows', 'release.yml'))
        self.assertIn('-m "OXT-Beyond Experimental $VERSION"', read('.github', 'workflows', 'tag-release.yml'))

    def test_the_site_is_built_on_a_schedule_here_too(self):
        # This repository has a GitHub Pages site of its own (the
        # experimental web IDE and Stack Player), so the Web pages schedule
        # (OXT-Beyond's #729) builds and deploys here as it does in
        # OXT-Beyond's repository, when the downloads changed; it once
        # ran only there. A run by hand still always builds
        pages = read('.github', 'workflows', 'pages.yml')
        site = pages[pages.index('\n  site:\n'):pages.index('\n  deploy:\n')]
        cond = re.search(r'\n    if: \$\{\{ (.*) \}\}\n', site).group(1)
        self.assertEqual(cond, "always() && (github.event_name != 'schedule' || "
                               "needs.look.outputs.changed == 'true')")
        self.assertNotIn('github.repository ==', site)

class Windows(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.iss = read('Installer', 'oxt-beyond', 'oxt-beyond.iss')

    def test_the_names_a_user_sees(self):
        for setting in ('AppName={#InstallName}', 'AppVerName={#InstallName} {#AppVersion}',
                        'UninstallDisplayName={#InstallName} {#AppVersion}', 'VersionInfoProductName={#InstallName}'):
            self.assertIn(setting, self.iss)
        self.assertIn('Name: "{group}\\{#InstallName}"', self.iss)
        self.assertIn('#define RepoUrl "https://github.com/SethMorrowSoftware/beyond-experimental"', self.iss)
        # the file names keep OXT-Beyond's stem, which the version tells apart
        self.assertIn('OutputBaseFilename={#AppName}-{#AppVersion}-win-x86_64{#FlavorSuffix}-setup', self.iss)

    def test_file_types_and_open_with_never_oxt_beyond_s(self):
        reg = [l for l in self.iss.splitlines() if l.startswith('Root:')]
        self.assertTrue(reg)
        for line in reg:
            self.assertNotIn('"OXTBeyond.', line)
            self.assertNotIn('\\OXTBeyond.', line)
            self.assertNotIn('Classes\\Applications\\', line)
            self.assertIn('Tasks: fileassoc', line)
        self.assertEqual(sum('OXTBeyondExperimental.Stack' in l for l in reg), 5)
        self.assertEqual(sum('OXTBeyondExperimental.Script' in l for l in reg), 5)

    def test_the_installer_test_agrees(self):
        ps1 = read('tools', 'ci', 'test-installer.ps1')
        self.assertIn("$ProgIds = @(@('.oxtstack', 'OXTBeyondExperimental.Stack'), "
                      "@('.oxtscript', 'OXTBeyondExperimental.Script'))", ps1)
        self.assertNotIn("'OXTBeyond.Stack'", ps1)
        self.assertIn('$appLink = Join-Path $groupDir "$InstallName.lnk"', ps1)
        self.assertIn('$uninstallLink = Join-Path $groupDir "Uninstall $InstallName.lnk"', ps1)
        self.assertIn('"DisplayName is \'$InstallName $Version\'"', ps1)
        self.assertIn('$applicationsKeyBefore', ps1)
        self.assertIn("$RepoUrl = 'https://github.com/SethMorrowSoftware/beyond-experimental'", ps1)


class Linux(unittest.TestCase):

    def test_install_names_its_own(self):
        for script in ('install.sh', 'uninstall.sh'):
            text = read('Installer', 'linux', script)
            self.assertIn('\nname=oxt-beyond-experimental\n', text, script)
            self.assertIn('\napp=$data/$name\n', text, script)
        install = read('Installer', 'linux', 'install.sh')
        for line in ('desktop=$data/applications/$name.desktop', 'link=$bindir/$name',
                     '"$data/icons/hicolor/${n}x$n/apps/$name.png"', '"$data/mime/packages/$name.xml"'):
            self.assertIn(line, install)
        self.assertNotIn('$data/oxt-beyond\n', install)
        self.assertNotIn('applications/oxt-beyond.desktop', install)

    def test_file_types_only_when_asked(self):
        install = read('Installer', 'linux', 'install.sh')
        self.assertIn('\nopen_files=0\n', install)
        self.assertIn('--open-files) open_files=1 ;;', install)
        self.assertIn('MimeType=*) if [ "$open_files" = 1 ]; then', install)
        self.assertIn('if [ "$open_files" = 1 ]; then\n    copy_file "$app/linux/oxt-beyond.xml"', install)
        uninstall = read('Installer', 'linux', 'uninstall.sh')
        self.assertIn('if [ -d "$mime" ] && { has "file $mime/packages/$name.xml" || has "mimedb $mime"; }; then',
                      uninstall)

    def test_the_menu_entry(self):
        lines = read('Installer', 'linux', 'oxt-beyond.desktop').splitlines()
        self.assertIn('Name=' + NAME, lines)
        self.assertIn('Icon=oxt-beyond-experimental', lines)
        mime = read('Installer', 'linux', 'oxt-beyond.xml')
        self.assertEqual(mime.count('<icon name="oxt-beyond-experimental"/>'), 2)
        self.assertNotIn('--open', mime.split('<mime-info', 1)[0].split('<!--', 1)[1].rsplit('-->', 1)[0])

    def test_the_package_test_installs_beside_oxt_beyond(self):
        text = read('tools', 'ci', 'test_linux_package.py')
        self.assertIn("NAME = 'oxt-beyond-experimental'", text)
        self.assertIn("prepare=oxt_beyond_installed, kept=oxt_beyond_kept", text)
        self.assertIn('test_install_open_files_off(c, root, work, args.require_desktop_tools)', text)


if __name__ == '__main__':
    unittest.main()
