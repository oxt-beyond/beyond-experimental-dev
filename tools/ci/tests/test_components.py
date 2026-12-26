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

"""tools/oxt/components.py (beyond-experimental): the Core layout made from
a full one, and the runtime and extension packs and their index made from
the full packages, on made-up layouts and packages. The IDE side (the
Components window, which reads the index and the packs) is held to the
same format in test_components_ide.py, and run in the real IDE by the
everyday IDE tasks.

  python3 -m unittest discover -s tools/ci/tests
"""

import collections
import io
import os
import shutil
import stat
import sys
import tarfile
import tempfile
import unittest
import zipfile
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import components  # noqa: E402
import package  # noqa: E402
import xtalk_extensions  # noqa: E402

VERSION = '1.2.3-experimental.4'
ROOT = 'OXT-Beyond-' + VERSION
# the commit a package says it was built from (package.py build_commit)
COMMIT = '0123456789abcdef0123456789abcdef01234567'

LCB_MANIFEST = b'''<package version="0.0">
  <name>org.example.library.alpha</name>
  <title>Alpha</title>
  <author>Someone</author>
  <version>1.0.0</version>
  <type>library</type>
  <handler name="alphaOpen" parameters="in pName as String" return="Integer"/>
  <handler name="alphaClose" parameters="" return="nothing"/>
  <handler name="alphaOpen" parameters="" return="nothing"/>
</package>
'''
LCS_SCRIPT = '''script "alphaHelpers"
on extensionInitialize
   insert the script of me into back
end extensionInitialize
on extensionFinalize
end extensionFinalize
command alphaHelp pWhat
end alphaHelp
function alphaHelped
end alphaHelped
private command alphaPrivate
end alphaPrivate
'''


def groups():
    """Two made-up members, as components.members() gives them."""
    alpha = collections.OrderedDict([('name', 'AlphaXT'), ('version', '1.0.0'),
                                     ('repository', 'SethMorrowSoftware/AlphaXT')])
    beta = collections.OrderedDict([('name', 'BetaXT'), ('version', '2.0.0'),
                                    ('repository', 'SethMorrowSoftware/xtalk-suite')])
    a1 = {'kind': 'lcb', 'id': 'org.example.library.alpha', 'folder': 'org.example.library.alpha'}
    a2 = {'kind': 'lcs', 'id': 'alphaHelpers', 'folder': 'alphaHelpers', 'requires': ['org.example.library.alpha']}
    b1 = {'kind': 'lcs', 'id': 'beta', 'folder': 'beta', 'requires': ['alphaHelpers']}
    alpha['extensions'] = [a1, a2]
    beta['extensions'] = [b1]
    return [(alpha, [a1, a2]), (beta, [b1])]


# What the made-up members are (components.MEMBER_ABOUT's lines for them)
ABOUT = {'alphaxt': ('Alpha does the first things.', 'docs/getting-started.md'),
         'betaxt': ('Beta does the next things.', 'docs/00-overview.md')}


def write(path, data=b'x', mode=0o644):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data if isinstance(data, bytes) else data.encode('utf-8'))
    os.chmod(path, mode)


def full_tools(tools, own):
    """The parts of a full layout's tools folder components.py looks at."""
    write(os.path.join(tools, 'Toolset', 'home.livecodescript'), 'script "home"\n')
    for folder in ('Windows/x86-64', 'Windows/x86-32', 'Linux/x86-64', 'Linux/x86-32'):
        write(os.path.join(tools, 'Runtime', *folder.split('/'), 'Standalone'), b'engine', 0o755)
        write(os.path.join(tools, 'Runtime', *folder.split('/'), 'Externals', 'Externals.txt'), 'XML,revxml\n')
    for arch in ('x86-64', 'x86-32'):
        write(os.path.join(tools, 'Runtime', 'Windows', arch, 'Support', 'Sample Icons', 'genericapp.ico'), b'ico')
        write(os.path.join(tools, 'Runtime', 'Windows', arch, 'Support', 'revsecurity.dll'), b'dll')
    for folder in own:
        write(os.path.join(tools, *folder.split('/'), 'Standalone'), b'own engine', 0o755)
    write(os.path.join(tools, 'Runtime', 'Android', 'Classes', 'classes.jar'), b'jar')
    write(os.path.join(tools, 'Runtime', 'Emscripten', 'js', 'standalone-community-9.js'), b'js')
    write(os.path.join(tools, 'Extensions', 'org.example.library.alpha', 'manifest.xml'), LCB_MANIFEST)
    write(os.path.join(tools, 'Extensions', 'org.example.library.alpha', 'module.lcm'), b'lcm')
    write(os.path.join(tools, 'Extensions', 'org.example.library.alpha', 'code', 'x86_64-linux', 'alpha.so'),
          b'so', 0o755)
    write(os.path.join(tools, 'Extensions', 'alphaHelpers', 'manifest.xml'), b'<package><name>alphaHelpers</name></package>')
    write(os.path.join(tools, 'Extensions', 'alphaHelpers', 'alphaHelpers.livecodescript'), LCS_SCRIPT)
    write(os.path.join(tools, 'Extensions', 'beta', 'manifest.xml'), b'<package><name>beta</name></package>')
    write(os.path.join(tools, 'Extensions', 'beta', 'beta.livecodescript'),
          'script "beta"\non socketTimeout pSocket\nend socketTimeout\nfunction betaGo\nend betaGo\n')
    write(os.path.join(tools, 'Extensions', 'XTALK-EXTENSIONS.txt'), 'org.example.library.alpha\n')
    write(os.path.join(tools, 'Extensions', 'com.livecode.library.json', 'module.lcm'), b'json')
    write(os.path.join(tools, 'Extensions', 'com.livecode.library.timezone', 'resources', 'zoneinfo', 'UTC'), b'tz')


class CoreKeeps(unittest.TestCase):

    def test_runtimes_of_other_platforms_go_and_the_sample_icons_stay(self):
        own = ('Runtime/Linux/x86-64',)
        keeps = lambda rel: components.core_keeps(rel, own, {'org.example.library.alpha'})
        for rel in ('Runtime', 'Runtime/Linux', 'Runtime/Linux/x86-64', 'Runtime/Linux/x86-64/Standalone',
                    'Runtime/Linux/x86-64/Externals/revxml.so', 'Runtime/Windows', 'Runtime/Windows/x86-32',
                    'Runtime/Windows/x86-32/Support', 'Runtime/Windows/x86-32/Support/Sample Icons',
                    'Runtime/Windows/x86-64/Support/Sample Icons/genericapp.ico', 'Toolset/home.livecodescript',
                    'Extensions/com.livecode.library.json/module.lcm', 'Extensions/com.livecode.library.timezone',
                    'Extensions/org.example.library.alphabet/module.lcm'):
            self.assertTrue(keeps(rel), rel)
        for rel in ('Runtime/Linux/x86-32', 'Runtime/Linux/x86-32/Standalone', 'Runtime/Windows/x86-32/Standalone',
                    'Runtime/Windows/x86-64/Externals', 'Runtime/Windows/x86-64/Support/revsecurity.dll',
                    'Runtime/Android', 'Runtime/Android/Classes/classes.jar', 'Runtime/Emscripten',
                    'Runtime/Emscripten/js/standalone-community-9.js', 'Runtime/Linux/arm64',
                    'Extensions/org.example.library.alpha', 'Extensions/org.example.library.alpha/module.lcm',
                    'Extensions/XTALK-EXTENSIONS.txt'):
            self.assertFalse(keeps(rel), rel)

    def test_each_platform_keeps_its_own_runtimes(self):
        self.assertEqual(components.own_runtimes(package.PLATFORMS['win-x86_64']), ('Runtime/Windows/x86-64',))
        self.assertEqual(components.own_runtimes(package.PLATFORMS['linux-x86_64']), ('Runtime/Linux/x86-64',))
        self.assertEqual(components.own_runtimes(package.PLATFORMS['linux-arm64']), ('Runtime/Linux/arm64',))
        self.assertEqual(sorted(components.own_runtimes(package.PLATFORMS['mac-universal'])),
                         ['Runtime/Mac OS X/arm64', 'Runtime/Mac OS X/x64-ARM64', 'Runtime/Mac OS X/x86-32',
                          'Runtime/Mac OS X/x86-64'])


class Handlers(unittest.TestCase):

    def test_an_lcb_library_s_handlers_are_its_manifest_s(self):
        self.assertEqual(components.lcb_handlers(LCB_MANIFEST), ['alphaOpen', 'alphaClose'])

    def test_a_script_library_s_handlers_leave_out_the_ide_s_messages(self):
        self.assertEqual(components.lcs_handlers(LCS_SCRIPT), ['alphaHelp', 'alphaHelped'])

    def test_the_engine_s_messages_are_not_a_library_s(self):
        # OnionXT's and NostrXT's relay client handle socketError, and a
        # stack that handles it itself does not use them
        messages = components.engine_messages()
        for m in ('socketerror', 'socketclosed', 'sockettimeout', 'openstack', 'mouseup', 'qtdebugstr'):
            self.assertIn(m, messages)
        self.assertNotIn('alphahelp', messages)
        self.assertEqual(components.stack_handlers(['oxSocketError', 'socketError', 'SOCKETTIMEOUT', 'oxInit']),
                         ['oxSocketError', 'oxInit'])


class Calls(unittest.TestCase):
    """What one member's script libraries call of another's"""

    def groups(self):
        x = collections.OrderedDict([('name', 'XenonXT')])
        y = collections.OrderedDict([('name', 'YakXT')])
        z = collections.OrderedDict([('name', 'ZooXT')])
        x1 = {'kind': 'lcb', 'id': 'org.example.xenon'}
        x2 = {'kind': 'lcs', 'id': 'xenonHelpers'}
        y1 = {'kind': 'lcs', 'id': 'yak'}
        z1 = {'kind': 'lcs', 'id': 'zoo'}
        return [(x, [x1, x2]), (y, [y1]), (z, [z1])]

    def test_a_call_to_another_member_s_handler_needs_it(self):
        handlers = {'org.example.xenon': ['xeOpenThing', 'xeGo'], 'xenonHelpers': ['xeHelp'],
                    'yak': ['yakTalk'], 'zoo': ['zooWalk']}
        texts = {'xenonHelpers': 'command xeHelp\n   get xeOpenThing()\nend xeHelp\n',
                 # a call in any case; xeGo is too short to look for, as in the IDE
                 'yak': 'command yakTalk\n   get XEOPENTHING(1)\n   get xeGo()\nend yakTalk\n',
                 # a word that merely starts like a handler is not a call
                 'zoo': 'command zooWalk\n   put "xeHelpless" into t\n   yakTalk\nend zooWalk\n'}
        self.assertEqual(components.calls_between(self.groups(), handlers, texts),
                         {'xenonxt': [], 'yakxt': ['xenonxt'], 'zooxt': ['yakxt']})

    def test_a_handler_named_in_a_comment_is_not_a_call(self):
        handlers = {'org.example.xenon': ['xeOpenThing'], 'xenonHelpers': [], 'yak': ['yakTalk'], 'zoo': []}
        texts = {'yak': '-- xeOpenThing\n# xeOpenThing\n// xeOpenThing\n/* xeOpenThing\n xeOpenThing */\n'
                        'get 1 -- then xeOpenThing\n',
                 # in a string, "--" starts no comment
                 'zoo': 'put "a -- b" into t; yakTalk\nput "/*" & yakTalk() into t\n'}
        self.assertEqual(components.calls_between(self.groups(), handlers, texts),
                         {'xenonxt': [], 'yakxt': [], 'zooxt': ['yakxt']})
        self.assertEqual(components.script_code('put "x -- y" -- z\n/* a */b # c\nd'), 'put "x -- y" \n b \nd')

    def test_an_optional_call_is_not_a_need(self):
        x = collections.OrderedDict([('name', 'box3dxt')])
        y = collections.OrderedDict([('name', 'render3dxt')])
        kit = {'kind': 'lcs', 'id': 'box3dxt-kit'}
        r3 = {'kind': 'lcb', 'id': 'org.openxtalk.library.renderthreed'}
        groups = [(x, [kit]), (y, [r3])]
        self.assertEqual(components.calls_between(groups, {'org.openxtalk.library.renderthreed': ['r3SceneCreate']},
                                                  {'box3dxt-kit': 'put r3SceneCreate() into sScene\n'}),
                         {'box3dxt': [], 'render3dxt': []})
        for (a, b), why in components.OPTIONAL_CALLS.items():
            self.assertIn(a, components.MEMBER_ABOUT)
            self.assertIn(b, components.MEMBER_ABOUT)
            self.assertTrue(why)


class About(unittest.TestCase):

    def test_a_member_s_home_is_its_own_repository(self):
        self.assertEqual(components.member_home({'name': 'SodiumXT', 'repository': 'SethMorrowSoftware/SodiumXT'}),
                         'https://github.com/SethMorrowSoftware/SodiumXT')
        # the members built from the monorepo are published to their own
        self.assertEqual(components.member_home({'name': 'curlxt', 'repository': 'SethMorrowSoftware/xtalk-suite'}),
                         'https://github.com/SethMorrowSoftware/curlxt')

    def test_a_member_with_nothing_said_about_it_stops_the_packs(self):
        with self.assertRaises(components.ComponentError):
            components.member_about({'name': 'NobodyXT', 'repository': 'SethMorrowSoftware/NobodyXT'})

    def test_the_index_holds_its_links_to_github(self):
        row = ('extension', 'alphaxt', 'AlphaXT', ROOT + '-extension-alphaxt.zip', 1, 'a' * 64, 'alpha', '',
               'Alpha.', 'https://example.com/alpha', '')
        with self.assertRaises(components.ComponentError):
            components.index_text(VERSION, [row])
        row = row[:9] + ('https://github.com/SethMorrowSoftware/AlphaXT', 'javascript:alert(1)')
        with self.assertRaises(components.ComponentError):
            components.index_text(VERSION, [row])
        # (a browser resolves '..', which would leave the owner's pages)
        row = row[:9] + ('https://github.com/SethMorrowSoftware/AlphaXT/../../other/repo', '')
        with self.assertRaises(components.ComponentError):
            components.index_text(VERSION, [row])
        row = row[:9] + ('https://github.com/SethMorrowSoftware/AlphaXT',
                         'https://github.com/SethMorrowSoftware/AlphaXT/blob/main/docs/getting-started.md')
        self.assertIn('getting-started.md', components.index_text(VERSION, [row]))
        row = row[:8] + ('Not \u00e9 ASCII', '', '')
        with self.assertRaises(components.ComponentError):
            components.index_text(VERSION, [row])
        row = row[:8] + ('x' * (components.ABOUT_MAX + 1), '', '')
        with self.assertRaises(components.ComponentError):
            components.index_text(VERSION, [row])

    def test_the_index_holds_a_version_for_each_extension(self):
        row = ('extension', 'alphaxt', 'AlphaXT', ROOT + '-extension-alphaxt.zip', 1, 'a' * 64, 'alpha,alphaHelpers',
               '', 'Alpha.', '', '')
        self.assertIn('\t1.0.0,2.1.0', components.index_text(VERSION, [row + ('1.0.0,2.1.0',)]))
        # none at all is allowed (an extension whose manifest has none)
        components.index_text(VERSION, [row + ('',)])
        for bad in ('1.0.0', '1.0.0,2.1.0,3', '1.0.0,', '1.0 0,2', '1.0.0,<b>'):
            with self.assertRaises(components.ComponentError, msg=bad):
                components.index_text(VERSION, [row + (bad,)])
        parsed = components.parse_index(components.index_text(VERSION, [row + ('1.0.0,2.1.0',)]))
        self.assertEqual(parsed['components'][0]['versions'], '1.0.0,2.1.0')


class Core(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-core-test-')

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def make(self, platform):
        plat = package.PLATFORMS[platform]
        stage = os.path.join(self.tmp, 'full', ROOT)
        tools = os.path.join(stage, *plat.tools.rstrip('/').split('/')) if plat.tools else stage
        full_tools(tools, components.own_runtimes(plat))
        return plat, stage, tools

    def test_a_linux_core(self):
        plat, stage, _ = self.make('linux-x86_64')
        os.symlink('Toolset/home.livecodescript', os.path.join(stage, 'home-link'))
        out = components.write_core(plat, stage, os.path.join(self.tmp, 'core'), groups(), log=lambda *a: None)
        self.assertEqual(out, os.path.join(self.tmp, 'core', ROOT))
        rel = lambda *p: os.path.join(out, *p)
        self.assertTrue(os.path.isfile(rel('Toolset', 'home.livecodescript')))
        self.assertTrue(os.path.isfile(rel('Runtime', 'Linux', 'x86-64', 'Standalone')))
        if os.name != 'nt':
            # (a Windows file system keeps no modes: a Linux Core is
            # written on Linux, as package_dist.py refuses it elsewhere)
            self.assertEqual(stat.S_IMODE(os.stat(rel('Runtime', 'Linux', 'x86-64', 'Standalone')).st_mode), 0o755)
        self.assertTrue(os.path.islink(rel('home-link')))
        self.assertEqual(os.readlink(rel('home-link')), 'Toolset/home.livecodescript')
        self.assertTrue(os.path.isfile(rel('Runtime', 'Windows', 'x86-32', 'Support', 'Sample Icons', 'genericapp.ico')))
        for gone in (('Runtime', 'Linux', 'x86-32'), ('Runtime', 'Windows', 'x86-32', 'Standalone'),
                     ('Runtime', 'Windows', 'x86-64', 'Support', 'revsecurity.dll'), ('Runtime', 'Android'),
                     ('Runtime', 'Emscripten'), ('Extensions', 'org.example.library.alpha'),
                     ('Extensions', 'alphaHelpers'), ('Extensions', 'beta'), ('Extensions', 'XTALK-EXTENSIONS.txt')):
            self.assertFalse(os.path.lexists(rel(*gone)), gone)
        self.assertTrue(os.path.isfile(rel('Extensions', 'com.livecode.library.json', 'module.lcm')))
        self.assertTrue(os.path.isfile(rel('Extensions', 'com.livecode.library.timezone', 'resources', 'zoneinfo', 'UTC')))
        # the full layout is as it was
        self.assertTrue(os.path.isfile(os.path.join(stage, 'Runtime', 'Android', 'Classes', 'classes.jar')))
        with open(rel(*components.CATALOG.split('/')), encoding='utf-8') as f:
            text = f.read()
        self.assertEqual([l for l in text.split('\n') if l and not l.startswith('#')], [
            'format\t1',
            'extension\talphaxt\tAlphaXT\torg.example.library.alpha\talphaOpen,alphaClose',
            'extension\talphaxt\tAlphaXT\talphaHelpers\talphaHelp,alphaHelped',
            'extension\tbetaxt\tBetaXT\tbeta\tbetaGo'])
        # written again over the last one
        components.write_core(plat, stage, os.path.join(self.tmp, 'core'), groups(), log=lambda *a: None)
        self.assertTrue(os.path.isfile(rel('Toolset', 'home.livecodescript')))

    def test_a_mac_core_is_the_app_in_its_folder(self):
        plat, stage, tools = self.make('mac-universal')
        self.assertTrue(tools.endswith(os.path.join('OXT-Beyond Experimental.app', 'Contents', 'Tools')))
        write(os.path.join(stage, plat.engine, 'Contents', 'Info.plist'), '<plist/>')
        out = components.write_core(plat, stage, os.path.join(self.tmp, 'core'), groups(), log=lambda *a: None)
        app = os.path.join(out, plat.engine, 'Contents')
        self.assertTrue(os.path.isfile(os.path.join(app, 'Info.plist')))
        self.assertTrue(os.path.isfile(os.path.join(app, 'Tools', 'Runtime', 'Mac OS X', 'x64-ARM64', 'Standalone')))
        self.assertFalse(os.path.exists(os.path.join(app, 'Tools', 'Runtime', 'Windows', 'x86-64', 'Standalone')))
        self.assertFalse(os.path.exists(os.path.join(app, 'Tools', 'Extensions', 'beta')))
        self.assertTrue(os.path.isfile(os.path.join(app, 'Tools', *components.CATALOG.split('/'))))

    def test_a_windows_core_keeps_its_own_runtime(self):
        plat, stage, _ = self.make('win-x86_64')
        out = components.write_core(plat, stage, os.path.join(self.tmp, 'core'), groups(), log=lambda *a: None)
        self.assertTrue(os.path.isfile(os.path.join(out, 'Runtime', 'Windows', 'x86-64', 'Standalone')))
        self.assertTrue(os.path.isfile(os.path.join(out, 'Runtime', 'Windows', 'x86-64', 'Support', 'revsecurity.dll')))
        self.assertFalse(os.path.exists(os.path.join(out, 'Runtime', 'Windows', 'x86-32', 'Standalone')))
        self.assertFalse(os.path.exists(os.path.join(out, 'Runtime', 'Linux')))

    def test_a_missing_extension_is_an_error(self):
        plat, stage, tools = self.make('linux-x86_64')
        shutil.rmtree(os.path.join(tools, 'Extensions', 'beta'))
        with self.assertRaises(components.ComponentError):
            components.write_core(plat, stage, os.path.join(self.tmp, 'core'), groups(), log=lambda *a: None)

    def test_never_into_the_full_layout(self):
        plat, stage, _ = self.make('linux-x86_64')
        for out in (os.path.dirname(stage), stage):
            with self.assertRaises(components.ComponentError):
                components.write_core(plat, stage, out, groups(), log=lambda *a: None)


class CoreArchive(unittest.TestCase):
    """package_dist.py --flavor core: the Core's package beside the full
    one's, its line added to their SHA256SUMS."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-core-dist-test-')

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    @unittest.skipIf(os.name == 'nt', 'package_dist.py writes the Linux archives on Linux or macOS only')
    def test_a_linux_core_tarball(self):
        import package_dist
        # package_dist.py refuses to archive a Linux layout from a file
        # system that keeps no modes or does not tell letter case apart
        # (macOS's APFS by default): the archives are written on Linux
        problem = package.unix_tree_problem(self.tmp, True)
        if problem:
            self.skipTest('the file system of the temporary folder %s' % problem)
        plat = package.PLATFORMS['linux-x86_64']
        stage = os.path.join(self.tmp, 'full', ROOT)
        full_tools(stage, components.own_runtimes(plat))
        write(os.path.join(stage, *plat.engine_executable.split('/')), b'engine', 0o755)
        core = components.write_core(plat, stage, os.path.join(self.tmp, 'core'), groups(), log=lambda *a: None)
        out = os.path.join(self.tmp, 'dist')
        os.makedirs(out)
        full_line = '%s  %s-linux-x86_64.tar.xz' % ('0' * 64, ROOT)
        with open(os.path.join(out, 'SHA256SUMS'), 'w') as f:
            f.write(full_line + '\n')
        import contextlib
        with contextlib.redirect_stdout(io.StringIO()):
            rc = package_dist.main(['--platform', 'linux-x86_64', '--stage', core, '--no-binaries', '--out', out,
                                    '--flavor', 'core', '--xz-preset', '0'])
        self.assertEqual(rc, 0)
        name = ROOT + '-linux-x86_64-core.tar.xz'
        with open(os.path.join(out, 'SHA256SUMS'), encoding='utf-8') as f:
            lines = f.read().split('\n')
        self.assertEqual(lines, [full_line, '%s  %s' % (components.sha256(os.path.join(out, name)), name), ''])
        with tarfile.open(os.path.join(out, name)) as t:
            got = t.getnames()
        self.assertIn(ROOT + '/' + components.CATALOG, got)
        self.assertNotIn(ROOT + '/Runtime/Android/Classes/classes.jar', got)
        # written again: its own line once
        with contextlib.redirect_stdout(io.StringIO()):
            package_dist.main(['--platform', 'linux-x86_64', '--stage', core, '--no-binaries', '--out', out,
                               '--flavor', 'core', '--xz-preset', '0'])
        with open(os.path.join(out, 'SHA256SUMS'), encoding='utf-8') as f:
            self.assertEqual(len([l for l in f.read().split('\n') if l]), 2)

    def test_a_core_writes_no_binaries(self):
        import package_dist
        with contextlib_quiet():
            rc = package_dist.main(['--platform', 'linux-x86_64', '--stage', self.tmp, '--bin', self.tmp,
                                    '--out', os.path.join(self.tmp, 'x'), '--flavor', 'core'])
        self.assertEqual(rc, 2)

    def test_the_core_names(self):
        import package_dist
        win = package_dist.archive_names(package.PLATFORMS['win-x86_64'], ROOT, 'core')
        self.assertEqual(win['package'], ROOT + '-win-x86_64-core-portable.zip')
        mac = package_dist.archive_names(package.PLATFORMS['mac-universal'], ROOT, 'core')
        self.assertEqual((mac['dmg'], mac['package']), (ROOT + '-mac-universal-core.dmg', ROOT + '-mac-universal-core.zip'))
        self.assertEqual(package_dist.archive_names(package.PLATFORMS['linux-arm64'], ROOT)['package'],
                         ROOT + '-linux-arm64.tar.xz')


def licence_files():
    """The licence files at the root of a full package, {rel: (data, mode)}"""
    return {name: (('the text of %s\n' % name).encode('ascii'), 0o644) for name in package.ALL_LICENCE_FILES}


def licences_in(folder):
    """Their names in the runtime pack of folder, in the pack's order"""
    return ['%s/Licenses/%s' % (folder, name) for name in sorted(package.ALL_LICENCE_FILES)]


def contextlib_quiet():
    import contextlib
    return contextlib.redirect_stderr(io.StringIO())


def tar_package(path, tools_files):
    """A Linux package: <root>/ with the files {rel: (data, mode)} in
    package_dist's order (by name, letter case alike), the second copy of
    identical data a hard link, as package_dist writes."""
    seen = {}
    with tarfile.open(path, 'w:xz') as t:
        for rel in sorted(tools_files, key=lambda r: (r.lower(), r)):
            data, mode = tools_files[rel]
            ti = tarfile.TarInfo(ROOT + '/' + rel)
            ti.mtime = 1767225600
            ti.mode = mode
            if data in seen and len(data) > 3:
                ti.type = tarfile.LNKTYPE
                ti.linkname = seen[data]
                t.addfile(ti)
                continue
            seen[data] = ti.name
            ti.size = len(data)
            t.addfile(ti, io.BytesIO(data))


def zip_package(path, tools_files):
    """A Windows portable zip, as .NET writes it: no Unix modes."""
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for rel in sorted(tools_files):
            z.writestr(ROOT + '/' + rel, tools_files[rel][0])


class Packs(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-packs-test-')
        self.artifacts = os.path.join(self.tmp, 'artifacts')
        # Every package has every platform's extension libraries; only
        # the Windows one adds the Visual C++ runtime beside the Windows
        # ones, so the extension packs are the Windows package's
        exts = {'Extensions/org.example.library.alpha/module.lcm': (b'lcm', 0o644),
                'Extensions/org.example.library.alpha/manifest.xml': (LCB_MANIFEST, 0o644),
                'Extensions/org.example.library.alpha/code/x86_64-linux/alpha.so': (b'alpha-so', 0o755),
                'Extensions/org.example.library.alpha/code/x86_64-win32/alpha.dll': (b'alpha-dll', 0o644),
                'Extensions/alphaHelpers/manifest.xml': (b'<package><version>2.1.0</version></package>', 0o644),
                'Extensions/alphaHelpers/alphaHelpers.livecodescript': (LCS_SCRIPT.encode(), 0o644),
                'Extensions/beta/manifest.xml': (b'<package/>', 0o644),
                'Extensions/beta/beta.livecodescript': (b'script "beta"\non socketError pSocket\nend socketError\n'
                                                        b'function betaGo\n   return alphaHelped()\nend betaGo\n',
                                                        0o644)}
        win = {'Runtime/Windows/x86-64/Standalone': (b'win64', 0o644),
               'Runtime/Windows/x86-64/Externals/revxml.dll': (b'xml64', 0o644),
               'Runtime/Windows/x86-32/Standalone': (b'win32', 0o644),
               'Runtime/Windows/x86-32/Support/Sample Icons/genericapp.ico': (b'ico', 0o644),
               'Extensions/org.example.library.alpha/code/x86_64-win32/vcruntime140.dll': (b'vc', 0o644)}
        win.update(exts)
        linux = {'Runtime/Linux/x86-64/Standalone': (b'lin64-engine', 0o755),
                 'Runtime/Linux/x86-64/Externals/revxml.so': (b'xml-so', 0o644),
                 'Runtime/Linux/x86-32/Standalone': (b'lin32-engine', 0o755),
                 # the same bytes as x86-64's: a hard link in the tarball
                 'Runtime/Linux/x86-32/Externals/revxml.so': (b'xml-so', 0o644),
                 'Runtime/Android/Classes/classes.jar': (b'jar', 0o644),
                 'Runtime/Emscripten/js/standalone-community-9.js': (b'web', 0o644)}
        linux.update(exts)
        arm = {'Runtime/Linux/arm64/Standalone': (b'arm-engine', 0o755)}
        for files in (win, linux, arm):
            files['.commit'] = ((COMMIT + '\n').encode('ascii'), 0o644)
            files.update(licence_files())
        self.arm = arm
        self.linux = linux
        for plat in components.SOURCES:
            os.makedirs(os.path.join(self.artifacts, 'OXT-Beyond-' + plat))
        zip_package(os.path.join(self.artifacts, 'OXT-Beyond-win-x86_64', ROOT + '-win-x86_64-portable.zip'), win)
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-x86_64', ROOT + '-linux-x86_64.tar.xz'), linux)
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz'), arm)
        self.out = os.path.join(self.tmp, 'out')
        about = mock.patch.dict(components.MEMBER_ABOUT, ABOUT)
        about.start()
        self.addCleanup(about.stop)
        self.rows = components.write_packs(VERSION, self.artifacts, self.out, groups(), log=lambda *a: None)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_the_files_are_the_names(self):
        self.assertEqual(sorted(os.listdir(self.out)), sorted(components.names(VERSION, groups())))
        with open(os.path.join(self.out, components.SUMS), encoding='utf-8') as f:
            sums = [l.split('  ', 1) for l in f.read().split('\n') if l]
        self.assertEqual([n for _, n in sums], components.names(VERSION, groups())[:-1])
        for digest, name in sums:
            self.assertEqual(digest, components.sha256(os.path.join(self.out, name)))

    def test_the_index(self):
        with open(os.path.join(self.out, components.index_name(VERSION)), encoding='utf-8') as f:
            text = f.read()
        self.assertNotIn('\r', text)
        index = components.parse_index(text)
        self.assertEqual(index['format'], '1')
        self.assertEqual(index['version'], VERSION)
        byid = {c['id']: c for c in index['components']}
        self.assertEqual([c['id'] for c in index['components']],
                         [p[0] for p in components.RUNTIME_PACKS] + ['alphaxt', 'betaxt'])
        self.assertEqual(byid['windows-x86-64']['contents'], 'Windows/x86-64')
        self.assertEqual(byid['windows-x86-64']['file'], ROOT + '-runtime-windows-x86-64.zip')
        self.assertEqual(byid['alphaxt']['contents'], 'org.example.library.alpha,alphaHelpers')
        self.assertEqual(byid['alphaxt']['requires'], '')
        # (beta's script calls alphaHelped too: alphaxt once)
        self.assertEqual(byid['betaxt']['requires'], 'alphaxt')
        # what each is, and where its code and its documentation are
        self.assertEqual(byid['windows-x86-64']['about'], components.RUNTIME_ABOUT['windows-x86-64'])
        self.assertEqual((byid['windows-x86-64']['home'], byid['windows-x86-64']['docs']), ('', ''))
        self.assertEqual(byid['alphaxt']['about'], 'Alpha does the first things.')
        self.assertEqual(byid['alphaxt']['home'], 'https://github.com/SethMorrowSoftware/AlphaXT')
        self.assertEqual(byid['alphaxt']['docs'],
                         'https://github.com/SethMorrowSoftware/AlphaXT/blob/main/docs/getting-started.md')
        self.assertEqual(byid['betaxt']['home'], 'https://github.com/SethMorrowSoftware/BetaXT')
        self.assertEqual(byid['betaxt']['docs'],
                         'https://github.com/SethMorrowSoftware/BetaXT/blob/main/docs/00-overview.md')
        # the version of each extension, as its manifest.xml gives it, in
        # the order of contents; none when one of them has none (beta)
        self.assertEqual(byid['alphaxt']['versions'], '1.0.0,2.1.0')
        self.assertEqual(byid['betaxt']['versions'], '')
        self.assertEqual(byid['windows-x86-64']['versions'], '')
        for c in index['components']:
            path = os.path.join(self.out, c['file'])
            self.assertEqual(int(c['size']), os.path.getsize(path))
            self.assertEqual(c['sha256'], components.sha256(path))
            self.assertRegex(c['id'], components.ID_RE)

    def test_a_runtime_pack(self):
        with zipfile.ZipFile(os.path.join(self.out, ROOT + '-runtime-linux-x86-64.zip')) as z:
            names = z.namelist()
            self.assertEqual(names, ['PACK.txt', 'Linux/x86-64/Externals/revxml.so'] + licences_in('Linux/x86-64') +
                             ['Linux/x86-64/Standalone'])
            self.assertEqual(z.read('Linux/x86-64/Standalone'), b'lin64-engine')
            pack = z.read('PACK.txt').decode('utf-8').split('\n')
            self.assertEqual(pack, ['format\t1', 'version\t' + VERSION, 'kind\truntime', 'id\tlinux-x86-64',
                                    'folder\tLinux/x86-64', 'mode\t755\tLinux/x86-64/Standalone', ''])
            self.assertEqual((z.getinfo('Linux/x86-64/Standalone').external_attr >> 16) & 0o777, 0o755)
            self.assertFalse(any(n.endswith('/') for n in names))
        with zipfile.ZipFile(os.path.join(self.out, ROOT + '-runtime-windows-x86-32.zip')) as z:
            self.assertEqual(z.namelist(), ['PACK.txt'] + licences_in('Windows/x86-32') +
                             ['Windows/x86-32/Standalone', 'Windows/x86-32/Support/Sample Icons/genericapp.ico'])
            self.assertNotIn('mode\t', z.read('PACK.txt').decode('utf-8'))
        # a hard link's bytes are read
        with zipfile.ZipFile(os.path.join(self.out, ROOT + '-runtime-linux-x86-32.zip')) as z:
            self.assertEqual(z.read('Linux/x86-32/Externals/revxml.so'), b'xml-so')
        with zipfile.ZipFile(os.path.join(self.out, ROOT + '-runtime-web.zip')) as z:
            self.assertEqual(z.namelist(), ['PACK.txt'] + licences_in('Emscripten/js') +
                             ['Emscripten/js/standalone-community-9.js'])

    def test_every_runtime_pack_has_the_licence_files(self):
        # A pack is a download of its own: the GPL and the libraries'
        # licences ask that their text goes with the engine in it. They are
        # in the runtime's folder, as an IDE unpacks nothing else
        for pack_id, _, _, folder in components.RUNTIME_PACKS:
            with zipfile.ZipFile(os.path.join(self.out, components.runtime_pack_name(VERSION, pack_id))) as z:
                for name in package.ALL_LICENCE_FILES:
                    self.assertEqual(z.read('%s/%s/%s' % (folder, components.LICENCE_DIR, name)).decode('ascii'),
                                     'the text of %s\n' % name, (pack_id, name))
                self.assertTrue(all(n == 'PACK.txt' or n.startswith(folder + '/') for n in z.namelist()), pack_id)

    def test_a_package_without_a_licence_file_is_refused(self):
        del self.arm['Open Source Licenses.txt']
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz'), self.arm)
        with self.assertRaises(components.ComponentError) as e:
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(), log=lambda *a: None)
        self.assertIn('has no Open Source Licenses.txt', str(e.exception))

    def test_a_runtime_with_a_licenses_folder_is_refused(self):
        # nothing of a runtime may be taken for, or lost under, the pack's own
        self.arm['Runtime/Linux/arm64/licenses/LICENSE'] = (b'x', 0o644)
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz'), self.arm)
        with self.assertRaises(components.ComponentError) as e:
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(), log=lambda *a: None)
        self.assertIn('has a Licenses folder', str(e.exception))

    def test_an_extension_pack_holds_an_lce_an_extension(self):
        with zipfile.ZipFile(os.path.join(self.out, ROOT + '-extension-alphaxt.zip')) as z:
            self.assertEqual(z.namelist(), ['PACK.txt', 'org.example.library.alpha.lce', 'alphaHelpers.lce'])
            self.assertEqual(z.read('PACK.txt').decode('utf-8').split('\n')[4:],
                             ['lce\torg.example.library.alpha.lce\torg.example.library.alpha',
                              'lce\talphaHelpers.lce\talphaHelpers', ''])
            lce = zipfile.ZipFile(io.BytesIO(z.read('org.example.library.alpha.lce')))
        # the files at the root, manifest.xml first (the IDE refuses an
        # .lce whose first entry is a folder), with the Windows package's
        # Visual C++ runtime, which the Linux package does not have
        self.assertEqual(lce.namelist(), ['manifest.xml', 'code/x86_64-linux/alpha.so',
                                          'code/x86_64-win32/alpha.dll', 'code/x86_64-win32/vcruntime140.dll',
                                          'module.lcm'])
        self.assertEqual(lce.read('code/x86_64-win32/vcruntime140.dll'), b'vc')

    def test_the_same_packages_make_the_same_bytes(self):
        again = os.path.join(self.tmp, 'again')
        components.write_packs(VERSION, self.artifacts, again, groups(), log=lambda *a: None)
        for name in components.names(VERSION, groups()):
            with open(os.path.join(self.out, name), 'rb') as a, open(os.path.join(again, name), 'rb') as b:
                self.assertEqual(a.read(), b.read(), name)

    def test_a_package_that_is_not_there_is_an_error(self):
        os.remove(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz'))
        with self.assertRaises(components.ComponentError):
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(), log=lambda *a: None)

    def test_a_nightly_s_packs_are_of_its_commit(self):
        # --commit: every package was built from the night's commit, as
        # the nightly's IDE finds its nightly by that commit
        again = os.path.join(self.tmp, 'again')
        rows = components.write_packs(VERSION, self.artifacts, again, groups(), log=lambda *a: None, commit=COMMIT)
        self.assertEqual(rows, self.rows)

    def test_a_package_of_another_commit_is_refused(self):
        with self.assertRaises(components.ComponentError) as e:
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(),
                                   log=lambda *a: None, commit='f' * 40)
        self.assertIn('was built from %s, not the commit %s' % (COMMIT, 'f' * 40), str(e.exception))

    def test_a_package_that_does_not_say_its_commit_is_refused(self):
        del self.arm['.commit']
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz'), self.arm)
        with self.assertRaises(components.ComponentError) as e:
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(),
                                   log=lambda *a: None, commit=COMMIT)
        self.assertIn('no known commit', str(e.exception))
        # (a release's packs ask for none)
        components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'y'), groups(), log=lambda *a: None)

    def test_each_platform_s_package_of_its_own_build_s_commit(self):
        # A nightly can take a platform's build of an earlier commit, when
        # only files that build leaves out changed since (nightly.py
        # find_build): each package is held to its own run's commit
        earlier = 'e' * 40
        self.arm['.commit'] = ((earlier + '\n').encode('ascii'), 0o644)
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz'), self.arm)
        self.linux['.commit'] = ((earlier + '\n').encode('ascii'), 0o644)
        tar_package(os.path.join(self.artifacts, 'OXT-Beyond-linux-x86_64', ROOT + '-linux-x86_64.tar.xz'), self.linux)
        each = {'win-x86_64': COMMIT, 'linux-x86_64': earlier, 'linux-arm64': earlier}
        rows = components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(),
                                      log=lambda *a: None, commit=each)
        self.assertEqual(rows, self.rows)
        # the night's commit alone no longer fits the Linux packages
        with self.assertRaises(components.ComponentError) as e:
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'y'), groups(),
                                   log=lambda *a: None, commit=COMMIT)
        self.assertIn('was built from %s, not the commit %s' % (earlier, COMMIT), str(e.exception))
        # nor another platform's commit
        with self.assertRaises(components.ComponentError):
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'z'), groups(),
                                   log=lambda *a: None, commit=dict(each, **{'linux-arm64': COMMIT}))
        # and every platform's must be given
        with self.assertRaises(components.ComponentError) as e:
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'w'), groups(),
                                   log=lambda *a: None, commit={'win-x86_64': COMMIT, 'linux-x86_64': earlier})
        self.assertIn('no commit is given for linux-arm64', str(e.exception))

    def test_the_commits_as_packs_takes_them(self):
        self.assertIsNone(components.commit_arg(None))
        self.assertEqual(components.commit_arg([COMMIT]), COMMIT)
        self.assertEqual(components.commit_arg(['win-x86_64=a', 'linux-x86_64=b', 'linux-arm64=b']),
                         {'win-x86_64': 'a', 'linux-x86_64': 'b', 'linux-arm64': 'b'})
        for bad in ([COMMIT, COMMIT], ['win-x86_64=a', COMMIT], ['mac-universal=a'],
                    ['win-x86_64=a', 'win-x86_64=b']):
            with self.assertRaises(components.ComponentError):
                components.commit_arg(bad)

    def test_a_link_in_a_runtime_is_refused(self):
        path = os.path.join(self.artifacts, 'OXT-Beyond-linux-arm64', ROOT + '-linux-arm64.tar.xz')
        with tarfile.open(path, 'w:xz') as t:
            ti = tarfile.TarInfo(ROOT + '/Runtime/Linux/arm64/Standalone')
            ti.type = tarfile.SYMTYPE
            ti.linkname = 'elsewhere'
            t.addfile(ti)
        with self.assertRaises(components.ComponentError):
            components.write_packs(VERSION, self.artifacts, os.path.join(self.tmp, 'x'), groups(), log=lambda *a: None)


class SeekLog(object):
    """A file that notes each place it is told to go to."""

    def __init__(self, f):
        self._f = f
        self.to = []

    def seek(self, pos, whence=0):
        self.to.append(pos if whence == 0 else (pos, whence))
        return self._f.seek(pos, whence)

    def __getattr__(self, name):
        return getattr(self._f, name)


class TarballReads(unittest.TestCase):
    """A .tar.xz is read once, forward: going back in one decodes it again
    from its start, and read in a pack's order a release's Linux package
    was decoded dozens of times over."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-packs-read-')
        path = os.path.join(self.tmp, ROOT + '-linux-x86_64.tar.xz')
        # A pack lists these by name with letter case apart (Standalone,
        # Support, then libbrowser-cefprocess), the archive with letter
        # case alike (libbrowser-cefprocess first); and the runtime's
        # revxml.so, the same bytes as the IDE's own, is a hard link to
        # it, far before the runtime
        tar_package(path, dict(licence_files(), **{
            'Externals/revxml.so': (b'xml-so', 0o644),
            'Runtime/Linux/x86-64/Externals/revxml.so': (b'xml-so', 0o644),
            'Runtime/Linux/x86-64/Standalone': (b'engine', 0o755),
            'Runtime/Linux/x86-64/Support/revpdfprinter.so': (b'pdf', 0o644),
            'Runtime/Linux/x86-64/libbrowser-cefprocess': (b'cef-process', 0o755)}))
        self.pkg = components.Package(path)
        self.log = SeekLog(self.pkg._tar.fileobj)
        self.pkg._tar.fileobj = self.log

    def tearDown(self):
        self.pkg.close()
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_the_package_is_as_a_release_s(self):
        names = [ti.name[len(ROOT) + 1:] for ti in self.pkg._tar.getmembers()]
        self.assertEqual(names, ['ADDITIONAL-TERMS.md', 'Externals/revxml.so', 'LICENSE', 'LICENSE-EXCEPTION.md',
                                 'Open Source Licenses.txt', 'Runtime/Linux/x86-64/Externals/revxml.so',
                                 'Runtime/Linux/x86-64/libbrowser-cefprocess', 'Runtime/Linux/x86-64/Standalone',
                                 'Runtime/Linux/x86-64/Support/revpdfprinter.so', 'THIRD-PARTY-NOTICES.md'])
        self.assertTrue(self.pkg.entries['Runtime/Linux/x86-64/Externals/revxml.so'][1].islnk())

    def test_a_runtime_pack_reads_the_package_forward(self):
        out = os.path.join(self.tmp, 'pack.zip')
        components.write_runtime_pack(self.pkg, VERSION, 'linux-x86-64', 'Linux/x86-64', out)
        self.assertTrue(self.log.to)
        self.assertEqual(self.log.to, sorted(self.log.to))
        with zipfile.ZipFile(out) as z:
            self.assertEqual(z.namelist(), ['PACK.txt', 'Linux/x86-64/Externals/revxml.so'] +
                             licences_in('Linux/x86-64') +
                             ['Linux/x86-64/Standalone', 'Linux/x86-64/Support/revpdfprinter.so',
                              'Linux/x86-64/libbrowser-cefprocess'])
            self.assertEqual([z.read(n) for n in z.namelist()[1:] if '/Licenses/' not in n],
                             [b'xml-so', b'engine', b'pdf', b'cef-process'])

    def test_read_all_keeps_the_order_it_is_given(self):
        e = self.pkg.entries
        names = ['Runtime/Linux/x86-64/libbrowser-cefprocess', 'Externals/revxml.so',
                 'Runtime/Linux/x86-64/Externals/revxml.so', 'Runtime/Linux/x86-64/Standalone',
                 'Runtime/Linux/x86-64/libbrowser-cefprocess']
        self.assertEqual(self.pkg.read_all([e[n] for n in names]),
                         [b'cef-process', b'xml-so', b'xml-so', b'engine', b'cef-process'])
        self.assertEqual(self.log.to, sorted(self.log.to))
        self.assertEqual(self.pkg.read(e['Runtime/Linux/x86-64/Standalone']), b'engine')

    def test_a_hard_link_to_no_file_is_an_error(self):
        path = os.path.join(self.tmp, 'broken.tar.xz')
        with tarfile.open(path, 'w:xz') as t:
            ti = tarfile.TarInfo(ROOT + '/Runtime/Linux/x86-64/Standalone')
            ti.type = tarfile.LNKTYPE
            ti.linkname = ROOT + '/gone'
            t.addfile(ti)
        pkg = components.Package(path)
        try:
            with self.assertRaises(components.ComponentError):
                pkg.read_all([e for _, e in pkg.under('Runtime/Linux/x86-64')])
        finally:
            pkg.close()


class TheRealManifest(unittest.TestCase):

    def test_every_xtalk_member_has_a_pack(self):
        data = xtalk_extensions.load_manifest()
        ids = [components.member_id(m) for m, _ in components.members()]
        self.assertEqual(ids, [m['name'].lower() for m in data['members']])
        for pack_id in ids:
            self.assertRegex(pack_id, components.ID_RE)
        every = [e['id'] for _, exts in components.members() for e in exts]
        self.assertEqual(sorted(every), sorted(e['id'] for _, e in xtalk_extensions.all_extensions(data)))
        for e in every:
            self.assertRegex(e, components.EXTENSION_ID_RE)

    def test_every_member_and_runtime_has_its_about(self):
        # the window says what each is: a member the manifest gains needs
        # its line in MEMBER_ABOUT, and its links are to its own
        # repository, whose default branch is main
        ids = [components.member_id(m) for m, _ in components.members()]
        self.assertEqual(sorted(components.MEMBER_ABOUT), sorted(ids))
        self.assertEqual(sorted(components.RUNTIME_ABOUT), sorted(p[0] for p in components.RUNTIME_PACKS))
        for m, _ in components.members():
            about, home, docs = components.member_about(m)
            self.assertRegex(home, components.LINK_RE)
            self.assertRegex(docs, components.LINK_RE)
            self.assertRegex(docs, r'/blob/main/docs/[A-Za-z0-9._-]+\.md$')
        for about in [a for a, _ in components.MEMBER_ABOUT.values()] + list(components.RUNTIME_ABOUT.values()):
            self.assertTrue(0 < len(about) <= components.ABOUT_MAX, about)
            self.assertTrue(all(32 <= ord(c) < 127 for c in about), about)
            self.assertTrue(about.endswith('.'), about)

    def test_a_member_s_extensions_come_after_what_they_require(self):
        for m, exts in components.members():
            seen = set()
            for e in exts:
                for r in e.get('requires', []):
                    if any(r == x['id'] for x in exts):
                        self.assertIn(r, seen, (m['name'], e['id']))
                seen.add(e['id'])

    def test_names(self):
        n = components.names(VERSION)
        self.assertEqual(n[-1], 'SHA256SUMS')
        self.assertEqual(n[-2], ROOT + '-components.txt')
        self.assertEqual(len(n), len(set(n)))
        for name in n[:-1]:
            self.assertTrue(name.startswith(ROOT + '-'), name)



def _read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def _step(workflow, name):
    """The text of one step of a workflow, from its "- name:" line to the
    next step's."""
    start = workflow.index('      - name: %s\n' % name)
    end = workflow.find('\n      - name: ', start + 1)
    return workflow[start:end if end >= 0 else len(workflow)]


class TheReleaseFiles(unittest.TestCase):
    """What the builds and the release make of the Core and the packs,
    held to the names components.py and package_dist.py give them."""

    def setUp(self):
        sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
        import release_assets
        import release_notes
        self.assets = release_assets
        self.notes = release_notes

    def test_every_core_is_a_release_file(self):
        rows = {a: suffixes for a, _, suffixes in self.assets.ASSETS}
        self.assertIn('-win-x86_64-core-setup.exe', rows['OXT-Beyond-win-x86_64'])
        self.assertIn('-win-x86_64-core-portable.zip', rows['OXT-Beyond-win-x86_64'])
        self.assertIn('-mac-universal-core.dmg', rows['OXT-Beyond-mac-universal'])
        self.assertIn('-mac-universal-core.zip', rows['OXT-Beyond-mac-universal'])
        self.assertIn('-linux-x86_64-core.tar.xz', rows['OXT-Beyond-linux-x86_64'])
        self.assertIn('-linux-arm64-core.tar.xz', rows['OXT-Beyond-linux-arm64'])
        # the names package_dist.py gives a Core's archives
        import package_dist
        for plat, artifact in (('win-x86_64', 'OXT-Beyond-win-x86_64'), ('mac-universal', 'OXT-Beyond-mac-universal'),
                               ('linux-x86_64', 'OXT-Beyond-linux-x86_64'),
                               ('linux-arm64', 'OXT-Beyond-linux-arm64')):
            names = package_dist.archive_names(package.PLATFORMS[plat], ROOT, 'core')
            self.assertIn(names['package'][len(ROOT):], rows[artifact])
            if 'dmg' in names:
                self.assertIn(names['dmg'][len(ROOT):], rows[artifact])

    def test_the_components_are_a_release_artifact(self):
        rows = {a: suffixes for a, _, suffixes in self.assets.ASSETS}
        self.assertEqual(tuple(rows['OXT-Beyond-components']), components.suffixes())
        self.assertEqual([ROOT + s for s in components.suffixes()] + [components.SUMS], components.names(VERSION))
        files = self.assets.release_files(VERSION)
        for name in components.names(VERSION)[:-1]:
            self.assertIn(name, files)
        # each has its line in the release notes
        body = self.notes.notes(VERSION, files)
        for name in components.names(VERSION)[:-1]:
            self.assertIn('`%s`' % name, body)
        self.assertIn('## Components', body)

    def test_the_components_take_the_packages_the_release_downloads(self):
        rows = {a for a, _, _ in self.assets.ASSETS}
        for plat, suffix in components.SOURCES.items():
            self.assertIn('OXT-Beyond-' + plat, rows)
            self.assertIn(suffix, dict((a, s) for a, _, s in self.assets.ASSETS)['OXT-Beyond-' + plat])

    def test_the_release_builds_the_packs_before_it_assembles(self):
        wf = _read('.github', 'workflows', 'release.yml')
        packs = _step(wf, 'Build the component packs')
        self.assertIn('python3 tools/oxt/components.py packs --version "$VERSION"', packs)
        self.assertIn('--artifacts "$RUNNER_TEMP/artifacts" --out "$RUNNER_TEMP/artifacts/OXT-Beyond-components"',
                      packs)
        self.assertIn('sha256sum -c -', packs)
        self.assertLess(wf.index('      - name: Download the Linux arm64 packages'),
                        wf.index('      - name: Build the component packs'))
        self.assertLess(wf.index('      - name: Build the component packs'),
                        wf.index('      - name: Check and assemble the release files'))

    def test_the_nightly_builds_the_packs_of_its_commit_before_it_publishes(self):
        # a Core nightly has its own components to add (bwmilby,
        # openxtalk.org t=2420): packed as a release's are, from the
        # nightly's packages, each of the commit of the run it comes from
        # (nightly.py plan's <platform>-commit), which the notes name
        wf = _read('.github', 'workflows', 'nightly.yml')
        packs = _step(wf, 'Build the component packs')
        self.assertIn('python3 tools/oxt/components.py packs --version "$VERSION" --commit "win-x86_64=$WINDOWS_COMMIT" '
                      '\\\n            --commit "linux-x86_64=$LINUX_COMMIT" --commit "linux-arm64=$LINUX_COMMIT"', packs)
        self.assertIn('--artifacts "$RUNNER_TEMP/artifacts" --out "$RUNNER_TEMP/artifacts/OXT-Beyond-components"',
                      packs)
        self.assertIn('WINDOWS_COMMIT: ${{ steps.plan.outputs.windows-commit }}', packs)
        self.assertIn('LINUX_COMMIT: ${{ steps.plan.outputs.linux-commit }}', packs)
        publish = _step(wf, 'Check the packages and publish them as the nightly')
        self.assertIn('BUILDS: windows=${{ steps.plan.outputs.windows-commit }},macos=${{ steps.plan.outputs.macos-commit }},'
                      'linux=${{ steps.plan.outputs.linux-commit }}', publish)
        self.assertIn('--runs "$RUNS" --builds "$BUILDS"', publish)
        self.assertIn('sha256sum -c -', packs)
        self.assertLess(wf.index('      - name: Download the Linux arm64 packages'),
                        wf.index('      - name: Build the component packs'))
        self.assertLess(wf.index('      - name: Build the component packs'),
                        wf.index('      - name: Check the packages and publish them as the nightly'))
        sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
        import nightly
        self.assertIn('OXT-Beyond-components', nightly.BUILT_HERE)


class TheBuilds(unittest.TestCase):

    def test_linux_makes_and_smoke_tests_a_core(self):
        wf = _read('.github', 'workflows', 'build-linux.yml')
        core = _step(wf, 'Core package')
        self.assertIn('tools/oxt/components.py core --platform "linux-$ARCH"', core)
        self.assertIn('--flavor core --out dist', core)
        self.assertIn('--no-binaries', core)
        self.assertIn('NO_EXTERNAL_ASSETS', core)
        self.assertIn('NO_XTALK_EXTENSIONS', core)
        self.assertLess(wf.index('      - name: Package\n'), wf.index('      - name: Core package\n'))
        smoke = _step(wf, 'Smoke test (Core package, headless)')
        self.assertIn("steps.core.outputs.made == 'true'", smoke)
        self.assertIn('run_livecode_check.py smoke --package "$PACKAGE"', smoke)
        self.assertIn('steps.core.outputs.package', smoke)

    def test_windows_makes_installs_and_uninstalls_a_core(self):
        wf = _read('.github', 'workflows', 'build-windows.yml')
        core = _step(wf, 'Core package')
        self.assertIn('components.py core --platform win-x86_64', core)
        self.assertIn('--flavor core --out dist', core)
        self.assertIn('build-installer.ps1 -Stage "dist/stage-core/OXT-Beyond-$env:VERSION" -OutDir dist -Flavor Core',
                      core)
        test = _step(wf, 'Test the Core installer')
        self.assertIn('-win-x86_64-core-setup.exe', test)
        self.assertIn('test-installer.ps1 -Setup $setup', test)
        # after the full installer's test, which uninstalls it again
        self.assertLess(wf.index('      - name: Test installer\n'), wf.index('      - name: Core package\n'))
        upload = _step(wf, 'Upload packages')
        self.assertIn('!dist/stage-core/**', upload)

    def test_the_installer_names_a_core_apart(self):
        ps1 = _read('tools', 'ci', 'build-installer.ps1')
        self.assertIn("[ValidateSet('Full', 'Core')]", ps1)
        self.assertIn('$setupName = "$ProductName-$Version-win-x86_64$flavorSuffix-setup.exe"', ps1)
        self.assertIn("if ($Flavor -eq 'Core') { $defines['Flavor'] = 'Core' }", ps1)
        iss = _read('Installer', 'oxt-beyond', 'oxt-beyond.iss')
        self.assertIn('#if Flavor == "Core"\n  #define FlavorSuffix "-core"', iss)
        self.assertIn('OutputBaseFilename={#AppName}-{#AppVersion}-win-x86_64{#FlavorSuffix}-setup', iss)
        # one product: the AppId is not the flavour's
        self.assertEqual(iss.count('AppId='), 1)
        test = _read('tools', 'ci', 'test-installer.ps1')
        self.assertIn('-win-x86_64-core-setup.exe', test)

    def test_macos_signs_the_core_again(self):
        wf = _read('.github', 'workflows', 'build-macos.yml')
        core = _step(wf, 'Core disk image and zip')
        self.assertIn('components.py core --platform mac-universal', core)
        self.assertLess(core.index('components.py core'), core.index('sign_mac_app.py'))
        self.assertLess(core.index('sign_mac_app.py'), core.index('package_dist.py'))
        self.assertIn('--flavor core', core)
        self.assertIn('--dmg', core)
        self.assertIn('codesign --verify --deep --strict', core)
        self.assertLess(wf.index('      - name: Sign OXT-Beyond Experimental.app\n'),
                        wf.index('      - name: Core disk image and zip\n'))
        self.assertLess(wf.index('      - name: Core disk image and zip\n'),
                        wf.index('      - name: Upload the packages\n'))
        # the tests' artifact keeps the full disk image only
        tests = _step(wf, 'Upload the disk image for the tests')
        self.assertIn('/dist/*-mac-universal.dmg', tests)
        self.assertNotIn('/dist/*.dmg', tests)


if __name__ == '__main__':
    unittest.main()
