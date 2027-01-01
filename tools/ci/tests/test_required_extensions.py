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

"""A standalone gets what its extensions require, and "Search for required
inclusions" finds the tsNet and liburlHttp calls.

Up to 0.2.8 a script library ticked in the Inclusions pane went into a
standalone alone: the IDE kept no "requires" for a script library
(revideextensionlibrary __revIDELCSExtensionLoad), so the builder's
dependency order (oxtIDEExtensionsOrderByDependency) had nothing to add,
and the native code of an LCB library one required was looked for only
among the ticked ones (revsblibrary oxtSBUpdateForDependencies). tsNetCompat
ticked alone answered tsNetVersion() in the standalone, and every call into
curlHelpers and the curlxt library failed there (neville, openxtalk.org,
2026-12-08). And the search never found tsNetCompat, whose manifest named
no handlers.

The everyday IDE task standalone-required-extensions
(tools/ci/everyday-tasks.livecodescript) builds and runs such a standalone
in the real IDE; these hold the pieces in place. No engine, no network.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import xtalk_extensions  # noqa: E402


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8-sig') as f:
        return f.read()


def handler(text, kind, name):
    start = text.index('%s %s' % (kind, name))
    return text[start:text.index('end %s' % name, start)]


class TheIDEKeepsWhatAScriptLibraryRequires(unittest.TestCase):

    def test_the_loader_keeps_the_manifests_requires(self):
        ide = read('ide', 'Toolset', 'libraries', 'revideextensionlibrary.livecodescript')
        loader = handler(ide, 'private command', '__revIDELCSExtensionLoad')
        self.assertIn('__extensionPropertySet tCacheIndex, "requires", pAdditionalInfoA["requires"]', loader)

    def test_the_dependency_order_reads_that_property(self):
        ide = read('ide', 'Toolset', 'libraries', 'revideextensionlibrary.livecodescript')
        add = handler(ide, 'private command', '__extensionAddDependenciesToRequiresArray')
        self.assertIn('oxtIDEExtensionProperty(pExtension, "requires")', add)

    def test_the_manifest_reader_gives_requires_as_an_array(self):
        # what pAdditionalInfoA["requires"] is: <requires name=...> elements
        utils = read('extensions', 'script-libraries', 'extension-utils', 'extension-utils.livecodescript')
        self.assertIn('put tName into tDataA["requires"][tCount]', utils)


class TheBuilderIncludesWhatIsRequired(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.sb = read('ide-support', 'revsblibrary.livecodescript')

    def test_the_modules_and_libraries_come_in_dependency_order(self):
        update = handler(self.sb, 'command', 'oxtSBUpdateSettingsForExtensions')
        self.assertIn('oxtIDEExtensionsOrderByDependency(xSettingsA["extensions"])', update)

    def test_the_native_code_of_what_is_required_goes_in_too(self):
        deps = handler(self.sb, 'command', 'oxtSBUpdateForDependencies')
        loop = re.search(r'repeat for each line tExtension in (.*)\n', deps)
        self.assertIsNotNone(loop)
        self.assertEqual(loop.group(1).strip(), 'oxtSBExtensionsWithRequired(xSettings["extensions"])')
        body = deps[loop.end():]
        self.assertLess(body.index('oxtSBUpdateExtensionCodeInclusions tExtension'), body.rindex('end repeat'))

    def test_the_chosen_ones_come_first_in_their_order_each_once(self):
        f = handler(self.sb, 'function', 'oxtSBExtensionsWithRequired')
        first = f.index('repeat for each line tExtension in pExtensions')
        second = f.index('repeat for each line tExtension in oxtIDEExtensionsOrderByDependency(pExtensions)')
        self.assertLess(first, second)
        self.assertEqual(f.count('if tExtension is empty or tSeenA[tExtension] then next repeat'), 2)

    def test_the_search_keeps_the_tsnet_and_liburlhttp_calls(self):
        m = re.search(r'^constant kSBLibrariesKeptWhenFound = "([^"]*)"', self.sb, re.M)
        self.assertIsNotNone(m)
        kept = m.group(1).split(',')
        data = xtalk_extensions.load_manifest(pinned=False)
        found_by = sorted(e['id'] for mem in data['members'] for e in mem['extensions'] if e.get('found_by'))
        self.assertEqual(found_by, ['liburlHttp', 'tsNetCompat'])
        # every bundled library the manifest has name its handlers is kept,
        # and nothing else beside the Mobile Web library
        self.assertEqual(sorted(kept), sorted(['com.livecode.library.mobileweb'] + found_by))


class TheRemoteClientComesWithWhatItNeeds(unittest.TestCase):
    """The Remote Client library, which calls a private back end: found by
    remoteConnect, and never without JSON Codec, libURL and revsecurity
    (neville, openxtalk.org, 2026-12-28)."""

    @classmethod
    def setUpClass(cls):
        cls.sb = read('ide-support', 'revsblibrary.livecodescript')

    def test_the_word_it_is_found_by(self):
        pattern = re.search(r'^constant kSBRemoteClientPattern = "([^"]*)"', self.sb, re.M).group(1)
        for script in ('remoteConnect "https://example.org/app/remote.lc"', '   REMOTECONNECT the cUrl of me',
                       'send "remoteConnect tUrl" to me'):
            self.assertRegex(script, pattern)
        # names that only begin or end like it
        for script in ('put 1 into sRemoteConnection', 'myRemoteConnect tUrl', 'remoteConnected', 'get remoteError()'):
            self.assertNotRegex(script, pattern)
        # the library has that command
        client = read('extensions', 'script-libraries', 'remoteclient', 'remoteclient.livecodescript')
        self.assertRegex(client, r'(?m)^command remoteConnect ')

    def test_only_an_installed_library_is_found(self):
        cache = handler(self.sb, 'private command', '__SBCacheSearchExtensions')
        self.assertLess(cache.index('put false into sSBSearchRemoteClient'),
                        cache.index('if tLibrary is kSBRemoteClientLibrary then put true into sSBSearchRemoteClient'))
        check = handler(self.sb, 'private command', 'oxtCheckObject')
        self.assertIn('if sSBSearchRemoteClient and not xWidgetKinds[kSBRemoteClientLibrary] then', check)

    def test_what_goes_in_with_it(self):
        deps = handler(self.sb, 'private command', '__InitialiseInclusionDependencies')
        found = re.findall(r'oxtSBAddDependencyForInclusion "extensions", kSBRemoteClientLibrary, (.*)', deps)
        self.assertEqual(found, ['"extensions", "com.livecode.library.jsoncodec"',
                                 '"scriptLibraries", "Internet", tDesktops',
                                 '"scriptLibraries", "SSL & Encryption", tDesktops'])


class TheManifestNamesTheHandlers(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        cls.data = xtalk_extensions.load_manifest(pinned=False)
        cls.curl = next(m for m in cls.data['members'] if m['name'] == 'curlxt')
        cls.by_id = {e['id']: e for e in cls.curl['extensions']}

    SCRIPT = (b'script "tsNetCompat"\n'
              b'function tsNetVersion\n   return 1\nend tsNetVersion\n'
              b'command tsNetInit\nend tsNetInit\n'
              b'  on tsNetPost pA\nend tsNetPost\n'
              b'private function tsNetSecret\nend tsNetSecret\n'
              b'on tsnxEnded\nend tsnxEnded\n'
              b'-- function tsNetInComment\n'
              b'function TSNETVERSION\nend TSNETVERSION\n')

    def test_the_prefixes(self):
        self.assertEqual(self.by_id['tsNetCompat']['found_by'], 'tsNet')
        self.assertEqual(self.by_id['liburlHttp']['found_by'], 'liburlHttp')
        self.assertNotIn('found_by', self.by_id['curlHelpers'])

    def test_public_handlers_with_the_prefix_in_order_each_once(self):
        names = xtalk_extensions.lcs_found_by_handlers(self.by_id['tsNetCompat'], self.SCRIPT)
        self.assertEqual(names, ['tsNetVersion', 'tsNetInit', 'tsNetPost'])

    def test_the_manifest_has_a_handler_element_for_each(self):
        xml = xtalk_extensions.lcs_manifest(self.curl, self.by_id['tsNetCompat'], self.SCRIPT).decode()
        self.assertIn('<requires name="curlHelpers"/>', xml)
        self.assertEqual(re.findall(r'<handler name="([^"]+)"/>', xml), ['tsNetVersion', 'tsNetInit', 'tsNetPost'])
        self.assertTrue(xml.rstrip().endswith('</package>'))

    def test_a_library_without_found_by_names_none_as_before(self):
        xml = xtalk_extensions.lcs_manifest(self.curl, self.by_id['curlHelpers'], b'command cuThing\nend cuThing\n')
        self.assertNotIn(b'<handler', xml)
        self.assertEqual(xml, xtalk_extensions.lcs_manifest(self.curl, self.by_id['curlHelpers']))

    def test_a_prefix_that_names_nothing_is_an_error(self):
        with self.assertRaises(xtalk_extensions.XtalkError):
            xtalk_extensions.lcs_found_by_handlers(self.by_id['tsNetCompat'], b'command cuThing\nend cuThing\n')
        with self.assertRaises(xtalk_extensions.XtalkError):
            xtalk_extensions.lcs_manifest(self.curl, self.by_id['tsNetCompat'])

    def test_found_by_is_validated(self):
        import copy
        for bad in ('', '1x', 'ts Net', 5):
            data = copy.deepcopy(self.data)
            e = next(e for m in data['members'] if m['name'] == 'curlxt' for e in m['extensions'] if e['id'] == 'tsNetCompat')
            e['found_by'] = bad
            with self.assertRaises(xtalk_extensions.XtalkError, msg=repr(bad)):
                xtalk_extensions.validate(data, pinned=False)
        data = copy.deepcopy(self.data)
        e = next(e for m in data['members'] if m['name'] == 'curlxt' for e in m['extensions'] if e['kind'] == 'lcb')
        e['found_by'] = 'cu'
        with self.assertRaises(xtalk_extensions.XtalkError):
            xtalk_extensions.validate(data, pinned=False)

    def test_the_build_passes_the_script(self):
        src = read('tools', 'oxt', 'xtalk_extensions.py')
        self.assertIn('f.write(lcs_manifest(m, e, main_data))', src)


class TheEverydayTaskBuildsAndRunsOne(unittest.TestCase):

    def test_the_task_is_listed_after_the_first_standalone(self):
        ed = read('tools', 'ci', 'everyday-tasks.livecodescript')
        tasks = re.search(r'^constant kTasks = "([^"]*)"', ed, re.M).group(1).split(',')
        self.assertIn('standalone-required-extensions', tasks)
        self.assertEqual(tasks.index('standalone-required-extensions'), tasks.index('standalone-built-and-run') + 1)
        body = handler(ed, 'on', 'ed_standalone_required_extensions')
        # the setting the Inclusions pane makes: the library's id alone
        self.assertIn('set the cRevStandaloneSettings["extensions"] of stack kNetStack to kNetLibrary', body)
        self.assertIn('constant kNetLibrary = "tsNetCompat"', ed)
        for want in ('"tsNetVersion: 1.4.5"', '"cuWaitingCount: 0"', '"cuLibraryVersion: curlxt ABI"'):
            self.assertIn(want, body)
        self.assertLess(body.index('edFullBuild('), body.index('shell('))
        self.assertIn('edRemoveBuiltStack kNetStack', handler(ed, 'on', 'ed_finish'))


if __name__ == '__main__':
    unittest.main()
