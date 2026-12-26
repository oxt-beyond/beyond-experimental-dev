#!/usr/bin/env python3
"""Tests of Tools > Components... against the release tools.

The IDE side of the components a Core download leaves out is the library
ide/Toolset/libraries/oxtcomponents.livecodescript (reading the release's
list of components, checking a download, installing and removing, and
installing several at once), the window
ide/Toolset/palettes/components/revcomponents.livecodescript, and the
small window of Install All,
ide/Toolset/palettes/components/revcomponentsprogress.livecodescript.
What they read is written by tools/oxt/components.py, so these tests hold
the two together:

  * the library's table of runtimes, its formats, its file names and the
    release it fetches from are components.py's and the release
    workflow's;
  * tests/lcs-input-files/components, the files that the engine test
    tests/lcs/components runs the library on, are what components.py
    makes now (they are made by this file: run it with --write-fixtures
    after a change to the formats);
  * the IDE loads the library (desktop only), the Tools menu has the
    window (not in the web IDE), a stack that opens is checked for the
    extensions it calls and Install All installs them on the spot, the
    window installs all that are ticked, and the standalone builder names
    a runtime that is not installed.

Run: python3 tools/ci/tests/test_components_ide.py
"""

import io
import os
import re
import shutil
import sys
import tempfile
import unittest
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import components  # noqa: E402
import test_components as tc  # noqa: E402

LIBRARY = os.path.join(REPO, 'ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript')
WINDOW = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'components', 'revcomponents.livecodescript')
PROGRESS = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'components', 'revcomponentsprogress.livecodescript')
FIXTURES = os.path.join(REPO, 'tests', 'lcs-input-files', 'components')
ENGINE_TEST = os.path.join(REPO, 'tests', 'lcs', 'components', 'components.livecodescript')
# The parts of the IDE built on xTalk Suite extensions, which a Core
# install offers to complete (oxtComponentsOffer)
CHAT = os.path.join(REPO, 'ide', 'Extensions', 'org.openxtalk.plugin.xtalkchat', 'xtalkchat-core.livecodescript')
CHAT_WINDOW = os.path.join(REPO, 'ide', 'Extensions', 'org.openxtalk.plugin.xtalkchat', 'xtalkchat-window.livecodescript')
ACADEMY = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'academy', 'revacademy.livecodescript')
COMMUNITY = os.path.join(REPO, 'ide', 'Toolset', 'palettes', 'community', 'revcommunitystacks.livecodescript')
OFFERING = (CHAT, CHAT_WINDOW, ACADEMY, COMMUNITY)


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def constant(text, name):
    m = re.search(r'^constant %s = (.*)$' % re.escape(name), text, re.M)
    assert m, name
    value = m.group(1).strip()
    if value.startswith('"'):
        return value[1:-1]
    return value


def handler(text, name):
    """The text of the handler name (on, command or function)."""
    m = re.search(r'^(?:private )?(?:on|command|function) %s\b.*?^end %s$' % (name, name), text, re.M | re.S)
    assert m, name
    return m.group(0)


# The files the engine test reads. The packs are those of
# test_components' made-up release (its Packs fixture), the catalog the
# one components.catalog writes for its made-up members, and two packs
# no release tool writes: one with a path that climbs out of its folder,
# and an extension pack with a file its PACK.txt does not list.
def write_fixtures(out):
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)

    class P(tc.Packs):
        def runTest(self):
            pass

    p = P()
    p.setUp()
    try:
        for n in os.listdir(p.out):
            shutil.copy(os.path.join(p.out, n), os.path.join(out, n))
    finally:
        p.tearDown()
        # (setUp's cleanups, which a test run would do: they put back
        # components.MEMBER_ABOUT, which Packs adds its made-up members to)
        p.doCleanups()
    tmp = tempfile.mkdtemp(prefix='oxt-components-catalog-')
    try:
        ext = os.path.join(tmp, 'Extensions')
        for folder, name, data in (('org.example.library.alpha', 'manifest.xml', tc.LCB_MANIFEST),
                                   ('alphaHelpers', 'alphaHelpers.livecodescript', tc.LCS_SCRIPT.encode()),
                                   ('beta', 'beta.livecodescript', b'script "beta"\non betaThing\nend betaThing\n')):
            os.makedirs(os.path.join(ext, folder))
            with open(os.path.join(ext, folder, name), 'wb') as f:
                f.write(data)
        text = components.catalog(tmp, tc.groups())
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    with open(os.path.join(out, 'XTALK-COMPONENTS.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    date = (2026, 1, 1, 0, 0, 0)
    with zipfile.ZipFile(os.path.join(out, 'climbing.zip'), 'w') as z:
        z.writestr(zipfile.ZipInfo('PACK.txt', date),
                   'format\t1\nversion\t%s\nkind\truntime\nid\tlinux-x86-64\nfolder\tLinux/x86-64\n' % tc.VERSION)
        z.writestr(zipfile.ZipInfo('Linux/x86-64/../../../escaped.txt', date), 'x')
    with zipfile.ZipFile(os.path.join(out, 'extra.zip'), 'w') as z:
        z.writestr(zipfile.ZipInfo('PACK.txt', date),
                   'format\t1\nversion\t%s\nkind\textension\nid\tbetaxt\nlce\tbeta.lce\tbeta\n' % tc.VERSION)
        z.writestr(zipfile.ZipInfo('beta.lce', date), 'x')
        z.writestr(zipfile.ZipInfo('other.txt', date), 'x')


class TheFixtures(unittest.TestCase):
    """tests/lcs-input-files/components is what the release tools make now."""

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-components-fixtures-')
        self.fresh = os.path.join(self.tmp, 'fresh')
        write_fixtures(self.fresh)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_the_same_files(self):
        self.assertEqual(sorted(os.listdir(FIXTURES)), sorted(os.listdir(self.fresh)),
                         'run: python3 tools/ci/tests/test_components_ide.py --write-fixtures')

    def _same_zip(self, a, b, name):
        # item for item (a deflate of another zlib need not be the same
        # bytes), and a package in a pack the same way (it keeps the times
        # of the made-up files it was made from)
        self.assertEqual(a.namelist(), b.namelist(), name)
        for item in a.namelist():
            if item.endswith('.lce') and a.read(item)[:2] == b'PK':
                with zipfile.ZipFile(io.BytesIO(a.read(item))) as la, zipfile.ZipFile(io.BytesIO(b.read(item))) as lb:
                    self._same_zip(la, lb, name + ': ' + item)
            else:
                self.assertEqual(a.read(item), b.read(item), name + ': ' + item)

    def test_the_same_packs(self):
        for name in sorted(os.listdir(self.fresh)):
            if not name.endswith('.zip'):
                continue
            with zipfile.ZipFile(os.path.join(FIXTURES, name)) as a, zipfile.ZipFile(os.path.join(self.fresh, name)) as b:
                self._same_zip(a, b, name)

    def test_the_same_catalog(self):
        with open(os.path.join(FIXTURES, 'XTALK-COMPONENTS.txt'), encoding='utf-8') as a, \
                open(os.path.join(self.fresh, 'XTALK-COMPONENTS.txt'), encoding='utf-8') as b:
            self.assertEqual(a.read(), b.read())

    def test_the_index_lists_the_files_there(self):
        with open(os.path.join(FIXTURES, components.index_name(tc.VERSION)), encoding='utf-8') as f:
            index = components.parse_index(f.read())
        with open(os.path.join(self.fresh, components.index_name(tc.VERSION)), encoding='utf-8') as f:
            fresh = components.parse_index(f.read())
        mask = lambda c: {k: v for k, v in c.items() if k not in ('size', 'sha256')}  # noqa: E731
        self.assertEqual([mask(c) for c in index['components']], [mask(c) for c in fresh['components']])
        for c in index['components']:
            path = os.path.join(FIXTURES, c['file'])
            self.assertEqual(int(c['size']), os.path.getsize(path), c['file'])
            self.assertEqual(c['sha256'], components.sha256(path), c['file'])

    def test_the_engine_test_reads_them(self):
        text = read('tests', 'lcs', 'components', 'components.livecodescript')
        self.assertIn('TestGetInputFile("components', text)
        self.assertIn('"%s"' % tc.VERSION, text)
        self.assertIn('TestSkipIfNot "ide"', text)


class TheLibrary(unittest.TestCase):
    """The library reads what components.py writes, from the release it is."""

    @classmethod
    def setUpClass(cls):
        cls.text = read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript')

    def test_the_runtimes(self):
        body = handler(self.text, 'oxtComponentsRuntimes')
        rows = re.findall(r'put "([^"]+)" & tab & "([^"]+)" & tab & "([^"]+)"', body)
        self.assertEqual(rows, [(p[0], p[1], p[3]) for p in components.RUNTIME_PACKS])

    def test_the_formats(self):
        self.assertEqual(constant(self.text, 'kFormat'), str(components.FORMAT))
        self.assertEqual(components.FORMAT, components.CATALOG_FORMAT)
        self.assertEqual('Extensions/' + constant(self.text, 'kCatalogName'), components.CATALOG)

    def test_the_names(self):
        # components.package_root('V') is "OXT-Beyond-V"
        self.assertEqual(components.package_root('V'), constant(self.text, 'kProduct') + '-V')
        self.assertEqual(components.index_name('V'), 'OXT-Beyond-V' + components.INDEX_SUFFIX)
        self.assertIn('return kProduct & "-" & pVersion & "-components.txt"', handler(self.text, 'oxtComponentsIndexName'))
        self.assertIn('return kProduct & "-" & pVersion & "-" & pKind & "-" & pId & ".zip"',
                      handler(self.text, 'oxtComponentsPackName'))
        self.assertEqual(components.runtime_pack_name('V', 'web'), 'OXT-Beyond-V-runtime-web.zip')
        self.assertEqual(components.extension_pack_name('V', 'sodiumxt'), 'OXT-Beyond-V-extension-sodiumxt.zip')
        self.assertIn('PACK.txt', self.text)
        self.assertEqual(components.PACK_TXT, 'PACK.txt')

    def test_the_release_it_fetches_from(self):
        # This repository's releases, tagged "v" and the version
        self.assertEqual(constant(self.text, 'kReleases'),
                         'https://github.com/SethMorrowSoftware/beyond-experimental/releases/download/v')
        self.assertIn('one tag "v<version>"', read('.github', 'workflows', 'release.yml'))
        self.assertIn('OXT-Beyond-components', read('tools', 'ci', 'release_assets.py'))

    def test_no_address_from_the_list(self):
        # the only addresses fetched are made from kReleases, from
        # kNightlyFiles and a tag of a nightly's shape, and the site's list
        # of releases (kReleaseList), which says which nightly is this
        # IDE's
        self.assertIn('return kReleases & pVersion & "/" & pFile', handler(self.text, 'oxtComponentsReleaseUrl'))
        self.assertIn('return kNightlyFiles & pTag & "/" & pFile', handler(self.text, 'oxtComponentsNightlyUrl'))
        fetches = re.findall(r'oxtComponentsFetch\(([^,]+),', self.text)
        self.assertEqual(sorted(fetches), sorted(['oxtComponentsNightlyUrl(sNightly[pVersion]',
                                                  'oxtComponentsReleaseUrl(pVersion', 'kReleaseList']))

    def test_a_nightly_s_own_components(self):
        # Before its version is released, a nightly build takes the
        # components of its own nightly (bwmilby, openxtalk.org t=2420):
        # nightly.yml packs them, and the nightly's notes name its commit,
        # which the IDE carries as .commit (package.py build_commit)
        sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))
        import datetime
        import nightly
        self.assertEqual(constant(self.text, 'kNightlyFiles'),
                         'https://github.com/SethMorrowSoftware/beyond-experimental/releases/download/')
        self.assertEqual(constant(self.text, 'kReleases'), constant(self.text, 'kNightlyFiles') + 'v')
        self.assertTrue(constant(self.text, 'kReleaseList').startswith(
            'https://api.github.com/repos/SethMorrowSoftware/beyond-experimental/releases?'))
        self.assertEqual(constant(self.text, 'kNightlyPage'),
                         nightly.NIGHTLY_PAGE % ('https://github.com', 'SethMorrowSoftware/beyond-experimental'))
        # a nightly's tag, as nightly.py makes it, is the shape the IDE takes
        url = handler(self.text, 'oxtComponentsNightlyUrl')
        shape = re.search(r'matchText\(pTag, "([^"]+)"\)', url).group(1)
        moment = datetime.datetime(2026, 12, 24, 13, 47)
        self.assertRegex(nightly.DRAFT_PREFIX + moment.strftime('%Y-%m-%d-%H%M'), shape)
        self.assertNotRegex('v0.2.9', shape)
        self.assertNotRegex('nightly-2026-12-24-1347/../v0.2.9', shape)
        # the notes name the commits as the IDE looks for them: the one
        # each platform's packages were built from (which can be earlier
        # than the night's), and the night's own
        tag = handler(self.text, 'oxtComponentsNightlyTag')
        self.assertIn('contains ("<!-- nightly: built from " & pCommit & " -->")', tag)
        self.assertIn('contains ("<!-- nightly: commit=" & pCommit & " cutoff=")', tag)
        commit = '0123456789abcdef0123456789abcdef01234567'
        self.assertEqual('<!-- nightly: built from %s -->' % commit, nightly.built(commit))
        self.assertIn('<!-- nightly: commit=%s cutoff=' % commit, nightly.mark(commit, '2026-12-24T13:47Z'))
        platforms = [p for p, _, _ in nightly.PLATFORMS]
        notes = nightly.notes('f' * 40, '2026-12-24T13:47Z', '0.2.9', dict.fromkeys(platforms, '1'),
                              'https://github.com', 'o/r', builds=dict(dict.fromkeys(platforms, commit),
                                                                       macos='f' * 40))
        self.assertIn(nightly.built(commit), notes)
        self.assertIn(nightly.built('f' * 40), notes)
        # only when the version has no release, and only for this IDE's
        # commit: never another night's packs
        load = handler(self.text, 'oxtComponentsLoadIndex')
        self.assertIn('if tGot["problem"] is "missing" and sSite is empty then', load)
        self.assertLess(load.index('put empty into sNightly[pVersion]'), load.index('put cpFetchFile('))
        find = handler(self.text, 'cpFindNightly')
        self.assertIn('put oxtComponentsCommit() into tCommit', find)
        self.assertIn('put oxtComponentsNightlyTag(tList, tCommit) into tTag', find)
        self.assertIn('Download the newest nightly', find)

    def test_what_a_component_is_and_its_links(self):
        # read as the release tools write them: the same pattern for a
        # link, the same longest description
        self.assertIn('matchText(pUrl, "%s")' % components.LINK_RE.pattern, handler(self.text, 'oxtComponentsIsLink'))
        self.assertEqual(constant(self.text, 'kMaxAboutChars'), str(components.ABOUT_MAX))
        entry = handler(self.text, 'cpIndexEntry')
        for key, item in (('about', 9), ('home', 10), ('docs', 11), ('versions', 12)):
            self.assertIn('put item %d of pLine into tEntry["%s"]' % (item, key), entry)
        self.assertIn('if not oxtComponentsIsLink(tEntry["home"]) then', entry)
        self.assertIn('if not oxtComponentsIsLink(tEntry["docs"]) then', entry)
        self.assertIn('the number of items of pLine > 12', entry)

    def test_versions_as_the_release_tools_write_them(self):
        # one an extension, each as components.VERSION_RE allows (bwmilby,
        # openxtalk.org p=27366: no version and no update in the window)
        entry = handler(self.text, 'cpIndexEntry')
        self.assertIn('if not matchText(tPart, "%s") then' % components.VERSION_RE.pattern, entry)
        self.assertIn('the number of items of tEntry["versions"] is not the number of items of tEntry["contents"]',
                      entry)
        state = handler(self.text, 'oxtComponentsExtensionState')
        self.assertLess(state.index('if oxtComponentsUpdates(pEntry, tAll) is not empty then'),
                        state.index('return "added"'))
        # an update is not something this install has: Install and the
        # plan take it, as they take one not added yet
        self.assertIn('is among the items of "added,program"', handler(self.text, 'oxtComponentsHas'))

    def test_the_window_offers_an_update(self):
        with open(WINDOW, encoding='utf-8') as f:
            window = f.read()
        self.assertIn('return pState is "missing" or pState is "part" or pState is "update"',
                      handler(window, 'cpCanTick'))
        self.assertIn('case "update"', handler(window, 'cpStateWords'))
        self.assertIn('return "Update available"', handler(window, 'cpStateWords'))
        self.assertIn('(tState is "added" or tState is "update")', handler(window, 'cpRender'))
        self.assertIn('cpVersionsHtml(pEntry, pState)', handler(window, 'cpEntryHtml'))
        self.assertIn('"version" && item 1 of pEntry["versions"]', handler(window, 'cpTagLine'))

    def test_a_download_is_checked_before_it_is_kept(self):
        body = handler(self.text, 'oxtComponentsDownloadAndInstall')
        self.assertLess(body.index('oxtComponentsCheck('), body.index('into url ("binfile:"'))

    def test_no_function_result_is_indexed(self):
        # (the engine reads fn()["key"] in a script-only stack's file as a
        # script that does not compile, and opens it with no script)
        for path in (LIBRARY, WINDOW, PROGRESS, ENGINE_TEST) + OFFERING:
            with open(path, encoding='utf-8') as f:
                for n, line in enumerate(f, 1):
                    self.assertNotRegex(line.split('--')[0], r'\)\[', '%s:%d' % (path, n))

    def test_ascii(self):
        for path in (LIBRARY, WINDOW, PROGRESS, ENGINE_TEST) + OFFERING:
            with open(path, 'rb') as f:
                data = f.read()
            self.assertTrue(all(b < 128 for b in data), path)


class TheIDE(unittest.TestCase):
    """The IDE loads it, shows it and uses it."""

    def test_loaded_on_the_desktop(self):
        home = read('ide', 'Toolset', 'home.livecodescript')
        m = re.search(r'if not revEnvironmentIsWeb\(\) then\s*\n\s*put return & "oxtComponents" after tLoadList', home)
        self.assertIsNotNone(m, 'home.livecodescript loads oxtComponents outside the web IDE')
        self.assertTrue(os.path.isfile(LIBRARY))

    def test_the_tools_menu(self):
        menubar = read('ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript')
        self.assertRegex(menubar, r'put "Components\.\.\." & return after tTools')
        case = re.search(r'case "Components\.\.\."(.*?)break', menubar, re.S)
        self.assertIsNotNone(case)
        self.assertIn('oxtComponentsShow', case.group(1))
        self.assertIn('revComponents', constant(menubar, 'kWindowMenuIDEWindows'))

    def test_not_in_the_web_ide(self):
        web = read('ide', 'Toolset', 'libraries', 'revwebidelibrary.livecodescript')
        self.assertIn('put "Extension Builder,Components..." into tLeaveOut', web)
        self.assertIn('if revEnvironmentIsWeb() then', handler(read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript'),
                                                             'oxtComponentsShow'))

    def test_the_window(self):
        window = read('ide', 'Toolset', 'palettes', 'components', 'revcomponents.livecodescript')
        self.assertTrue(window.startswith('script "revComponents"'))
        self.assertIn('command revComponentsShow pMode, pId, pSelect', window)
        show = handler(read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript'), 'oxtComponentsShow')
        self.assertIn('/palettes/components/revcomponents.livecodescript', show)
        self.assertIn('dispatch "revComponentsShow" to stack tFile with pMode, pId, pSelect', show)
        # what it downloads is checked (oxtComponentsDownloadAndInstall,
        # which every install goes through), and a file is checked against
        # the list when it is at hand
        self.assertIn('oxtComponentsDownloadAndInstall tEntry, pVersion, pTarget',
                      handler(read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript'), 'cpInstallAll'))
        body = handler(window, 'revComponentsInstallFromFile')
        self.assertLess(body.index('oxtComponentsCheck('), body.index('oxtComponentsInstallFile'))

    def test_the_window_installs_all_that_are_ticked(self):
        window = read('ide', 'Toolset', 'palettes', 'components', 'revcomponents.livecodescript')
        action = handler(window, 'lkAction')
        # Install (the one in front) and Install Selected (all that are
        # ticked) are the one install of several
        self.assertRegex(action, r'case "install"\s+if sPage is an integer then\s+cpInstallIds sList\[sPage\]\["id"\]')
        self.assertRegex(action, r'case "install-selected"\s+cpInstallIds cpSelectedIds\(\)')
        self.assertIn('put oxtComponentsInstallAll(sIndex, pIds, sVersion, the long id of me) into tOut',
                      handler(window, 'cpInstallIds'))
        self.assertNotIn('oxtComponentsDownloadAndInstall', window)
        # the buttons, and what the library tells it on the way
        for name, action_name in (('installSel', 'install-selected'), ('install', 'install'),
                                  ('selAll', 'select-all'), ('selNone', 'select-none')):
            self.assertRegex(window, r'lkButton\("%s",[^\n]*\n?[^\n]*"%s"' % (name, action_name))
            self.assertIn('case "%s"' % action_name, action)
        self.assertIn('on oxtComponentsStep pNumber, pCount, pTitle, pSize', window)
        self.assertIn('on oxtComponentsProgress pBytes, pTotal', window)
        # a box before each one that can be installed, a click on it or
        # Space ticks it, and a test can do the same
        for name in ('tickOff', 'tickOn', 'tickHave', 'tickNone'):
            self.assertIn(name, handler(window, 'cpBuildTicks'))
            self.assertIn('"%s"' % name, handler(window, 'cpTickHtml'))
        self.assertIn('<img src=', handler(window, 'cpTickHtml'))
        self.assertIn('cpTickHtml(sList[tIndex], tState)', handler(window, 'cpFillIndex'))
        self.assertIn('the clickH <', handler(window, 'mouseUp'))
        self.assertIn('pKey is 32', handler(window, 'rawKeyDown'))
        for name in ('command revComponentsSelect pIds, pOn', 'function revComponentsSelected',
                     'command revComponentsInstallSelected', 'command revComponentsRefresh'):
            self.assertIn(name, window)

    def test_install_all_for_a_stack(self):
        library = read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript')
        check = handler(library, 'oxtComponentsCheckStack')
        self.assertIn('put "Install All" into tAdd', check)
        self.assertIn('oxtComponentsInstallForStack tIds, the short name of pStack', check)
        self.assertNotIn('oxtComponentsShow', check)
        install = handler(library, 'oxtComponentsInstallForStack')
        self.assertIn('/palettes/components/revcomponentsprogress.livecodescript', install)
        self.assertLess(install.index('dispatch "revComponentsProgressOpen"'), install.index('oxtComponentsInstallAll('))
        self.assertIn('dispatch "revComponentsProgressDone" to tWin', install)
        # (where its window cannot open, Tools > Components... opens with
        # them ticked)
        self.assertIn('oxtComponentsShow "extensions", item 1 of pIds, pIds', install)
        self.assertIn('dispatch "revComponentsRefresh" to stack "revComponents"', install)
        progress = read('ide', 'Toolset', 'palettes', 'components', 'revcomponentsprogress.livecodescript')
        self.assertTrue(progress.startswith('script "revComponentsProgress"'))
        for name in ('command revComponentsProgressOpen pCount, pFor, pFeature',
                     'on oxtComponentsStep pNumber, pCount, pTitle, pSize',
                     'on oxtComponentsProgress pBytes, pTotal',
                     'command revComponentsProgressDone pOut, pProblem, pIds'):
            self.assertIn(name, progress)
        self.assertIn('oxtComponentsShow "extensions", item 1 of tFailed, tFailed', handler(progress, 'lkAction'))
        self.assertIn('revComponentsProgress', constant(read('ide', 'Toolset', 'palettes', 'menubar',
                                                             'revmenubar.livecodescript'), 'kWindowMenuIDEWindows'))

    def test_the_window_shows_what_each_is_and_opens_only_its_links(self):
        window = read('ide', 'Toolset', 'palettes', 'components', 'revcomponents.livecodescript')
        page = handler(window, 'cpEntryHtml')
        self.assertIn('lkEscape(pEntry["about"])', page)
        self.assertIn('put cpLinksHtml(pEntry) after tHtml', page)
        links = handler(window, 'cpLinksHtml')
        for key in ('docs', 'home'):
            self.assertIn('if oxtComponentsIsLink(pEntry["%s"]) and pEntry["%s"] is not empty then' % (key, key), links)
            self.assertIn('lkEscape(pEntry["%s"])' % key, links)
        clicked = handler(window, 'linkClicked')
        self.assertLess(clicked.index('if oxtComponentsIsLink(pLink) then'), clicked.index('launch url pLink'))
        self.assertEqual(window.count('launch url'), 1)

    def test_a_part_of_the_ide_built_on_the_suite_offers_what_is_missing(self):
        library = read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript')
        offer = handler(library, 'oxtComponentsOffer')
        self.assertLess(offer.index('put oxtComponentsMissing(pIds) into tMissing'),
                        offer.index('revIDEKitDialog(tSpec, tChoice)'))
        self.assertIn('oxtComponentsInstallForStack tMissing, pFeature, true', offer)
        # only what the catalog of a Core install names: nothing in a
        # full install
        self.assertIn('put oxtComponentsCatalog() into tCatalog', handler(library, 'oxtComponentsMissing'))
        members = set(components.MEMBER_ABOUT)

        # xTalk Chat: NostrXT, and what NostrXT is built on
        chat = read(*os.path.relpath(CHAT, REPO).split(os.sep))
        suite = constant(chat, 'kXtcSuite').split(',')
        self.assertEqual(suite, ['nostrxt', 'coinxt', 'sodiumxt'])
        self.assertTrue(set(suite) <= members, suite)
        self.assertIn('return oxtComponentsMissing(kXtcSuite)', handler(chat, 'xtcSuiteLeftOut'))
        self.assertIn('oxtComponentsOffer kXtcSuite, "xTalk Chat"', handler(chat, 'xtcOfferSuite'))
        missing = handler(chat, 'xtcMissing')
        self.assertLess(missing.index('if xtcSuiteLeftOut() is not empty then'), missing.index('if not xtcHasNostr() then'))
        online = handler(read(*os.path.relpath(CHAT_WINDOW, REPO).split(os.sep)), 'xtcwGoOnline')
        self.assertLess(online.index('if xtcOfferSuite() then'), online.index('xtcwToast tMissing, "bad"'))
        # opening it offers them first, and its window, which reads its
        # rooms with NostrXT, opens only once NostrXT is here
        pick = handler(read('ide', 'Extensions', 'org.openxtalk.plugin.xtalkchat', 'xtalkchat.livecodescript'),
                       'xtalkChatMenuPick')
        self.assertLess(pick.index('xtchLoadParts'), pick.index('if not xtcOfferSuite() then'))
        self.assertLess(pick.index('if not xtcOfferSuite() then'), pick.index('if not xtcHasNostr() then'))
        self.assertLess(pick.index('if not xtcHasNostr() then'), pick.index('xtchOpenWindow'))
        self.assertIn('nxEventFromJson(', handler(chat, 'xtcRooms'))
        self.assertIn('get nxrVersion()', handler(chat, 'xtcHasNostr'))

        # the Academy's games: the Kit of each kind
        academy = read(*os.path.relpath(ACADEMY, REPO).split(os.sep))
        kit = handler(academy, 'acKitMember')
        self.assertEqual(set(re.findall(r'return "([a-z0-9]+)"', kit)), {'box2dxt', 'box3dxt'})
        self.assertTrue({'box2dxt', 'box3dxt'} <= members)
        self.assertIn('oxtComponentsOffer acKitMember(pKind), "xTalk Academy", tWhy', handler(academy, 'acKitOffer'))
        run = handler(academy, 'acRunCode')
        self.assertLess(run.index('put acKitProblem(pStage) into tProblem'),
                        run.index('if tProblem is not empty and acKitOffer(pStage) then'))

        # Community Stacks: SodiumXT, which checks the list's signature,
        # offered once a window, before the list is fetched
        community = read(*os.path.relpath(COMMUNITY, REPO).split(os.sep))
        self.assertIn('sodiumxt', members)
        load = handler(community, 'csLoadList')
        self.assertLess(load.index('if sOfferedSodium is not true and csSodiumLeftOut() then'),
                        load.index('put true into sOfferedSodium'))
        self.assertLess(load.index('oxtComponentsOffer "sodiumxt", "Community Stacks"'), load.index('put true into sBusy'))
        self.assertIn('if csSodiumLeftOut() then', handler(community, 'revCommunityStacksVerify'))

        # each in a try: the web IDE and a full install have no such
        # library loaded, or nothing to offer
        for text, name in ((chat, 'xtcSuiteLeftOut'), (chat, 'xtcOfferSuite'), (academy, 'acKitLeftOut'),
                           (academy, 'acKitOffer'), (community, 'csSodiumLeftOut'), (community, 'csLoadList')):
            body = handler(text, name)
            call = body.index('oxtComponents')
            self.assertLess(body.index('try'), call, name)
            self.assertLess(call, body.index('catch tError'), name)

    def test_one_install_at_a_time(self):
        library = read('ide', 'Toolset', 'libraries', 'oxtcomponents.livecodescript')
        body = handler(library, 'oxtComponentsInstallAll')
        self.assertLess(body.index('if sInstalling is true then'), body.index('put true into sInstalling'))
        self.assertEqual(body.count('put false into sInstalling'), 2)

    def test_a_stack_that_opens_is_checked(self):
        front = read('ide', 'Toolset', 'libraries', 'revfrontscriptlibrary.livecodescript')
        self.assertIn('send "oxtComponentsCheckStack tOpening" to stack "oxtComponents" in', front)
        self.assertIn('there is a stack "oxtComponents"', front)

    def test_the_standalone_builder_names_a_missing_runtime(self):
        builder = read('ide-support', 'revsaveasstandalone.livecodescript')
        body = handler(builder, 'revSBNoEngineMessage')
        self.assertIn('oxtComponentsRuntimeTitleFor', body)
        self.assertIn('Tools > Components... adds it', body)
        # the old words, for a file that is no component's (the everyday
        # task standalone-engine-missing builds with one)
        self.assertIn('return "Standalone: Ensure that you have not renamed the main OXT-Beyond executable file: "', body)
        self.assertIn('if revOverrideRuntimePath() is empty then', body)
        self.assertEqual(builder.count('throw revSBNoEngineMessage(tEngineSourceFile)'), 3)
        self.assertNotIn('throw "Standalone: Ensure that you have not renamed', builder)
        everyday = read('tools', 'ci', 'everyday-tasks.livecodescript')
        self.assertIn('constant kBuildNoEngine = "Ensure that you have not renamed the main OXT-Beyond executable file:"',
                      everyday)

    def test_a_skipped_target_names_a_missing_runtime(self):
        # A target ticked in a stack's Standalone Settings whose runtime is
        # not there is skipped before the engine is looked for, with a
        # warning: the runtime is named, with where to add it, as
        # revSBNoEngineMessage names it; any other target gets the words
        # it always got
        builder = read('ide-support', 'revsaveasstandalone.livecodescript')
        body = handler(builder, 'revSBMissingTargetWarning')
        self.assertIn('oxtComponentsRuntimeTitleFor(tFolder & slash & "Standalone")', body)
        self.assertIn('revStandalonePlatformDetails(pTarget)', body)
        self.assertIn('if revOverrideRuntimePath() is empty and revEnvironmentIsInstalled() then', body)
        self.assertIn('runtime is not installed. Tools > Components... adds it."', body)
        self.assertIn('return "Could not build for " & pTarget & " because required files are missing."', body)
        self.assertLess(body.index('try'), body.index('revStandalonePlatformDetails(pTarget)'))
        dirs = handler(builder, 'revOutputDirectories')
        self.assertRegex(dirs, r'if not revDownloadEngine\(tTarget\) then\s+revStandaloneAddWarning revSBMissingTargetWarning\(tTarget\)')
        self.assertEqual(builder.count('because required files are missing.'), 1)
        # the folder it reads is the one the build would use
        details = handler(builder, 'revStandalonePlatformDetails')
        self.assertIn('put tRuntimeFolder & slash & "Support" into tDetailsA["support_folder"]', details)

    def test_the_window_says_what_was_done_until_another_is_shown(self):
        # The foot's line says what an install or a removal did, until
        # another component or the other list is shown; it said "Installed
        # 11 components" after a removal, on the other list and on every
        # component after
        window = read('ide', 'Toolset', 'palettes', 'components', 'revcomponents.livecodescript')
        remove = handler(window, 'cpRemove')
        self.assertLess(remove.index('put empty into sNote'), remove.index('oxtComponentsRemove tEntry'))
        self.assertRegex(remove, r'if not \(tText begins with "error:"\) then\s+put "Removed" && tEntry\["title"\] & "\." into sNote')
        self.assertLess(remove.index('into sNote\n'), remove.index('cpRenderAll'))
        go = handler(window, 'cpGo')
        self.assertLess(go.index('put pPage into sPage'), go.index('put empty into sNote'))
        self.assertLess(go.index('put empty into sNote'), go.index('cpRender\n'))
        # (showing the one in front again keeps it)
        self.assertLess(go.index('exit cpGo'), go.index('put empty into sNote'))
        switch = handler(window, 'cpSwitch')
        self.assertLess(switch.index('exit cpSwitch'), switch.index('put empty into sNote'))
        self.assertLess(switch.index('put empty into sNote'), switch.index('cpRenderAll'))
        self.assertIn('if sNote is not empty then\n      return sNote', handler(window, 'cpFootInfo'))
        self.assertIn('put cpFootInfo(tSelected) into field "footInfo"', handler(window, 'cpRender'))

    def test_the_android_builder_names_a_missing_runtime(self):
        builder = read('ide-support', 'revsaveasandroidstandalone.livecodescript')
        body = handler(builder, 'revSBAndroidNoEngineMessage')
        self.assertIn('oxtComponentsRuntimeTitleFor', body)
        self.assertIn('return "Could not find standalone engine"', body)
        self.assertIn('throw revSBAndroidNoEngineMessage(tDeploy["engine"])', builder)
        self.assertNotIn('throw "Could not find standalone engine"', builder)

    def test_the_guide(self):
        guide = read('ide', 'Documentation', 'guides', 'The IDE.md')
        self.assertRegex(guide, r'\| \*\*Components\.\.\.\*\* +\| Opens the Components window')


if __name__ == '__main__':
    if '--write-fixtures' in sys.argv:
        write_fixtures(FIXTURES)
        print('wrote', FIXTURES)
        sys.exit(0)
    unittest.main()
