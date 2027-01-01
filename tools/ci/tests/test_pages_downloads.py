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

"""The front page's Downloads section with every channel: the stable
release, the preview, OXT-Beyond Experimental's newest release and the two
nightlies (tools/pages/list_downloads.py lists them, build_pages.py
--downloads draws them, one tab each), with the Core downloads and the
server engines. test_pages_front.py holds the page's links as a whole.

  python3 -m unittest discover -s tools/ci/tests
"""

import argparse
import io
import json
import os
import re
import shutil
import sys
import tempfile
import unittest
import zipfile
from contextlib import redirect_stderr, redirect_stdout

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
PAGES = os.path.join(REPO, 'tools', 'pages')
sys.path.insert(0, PAGES)

import build_pages  # noqa: E402
import list_downloads  # noqa: E402

BEYOND = 'https://github.com/SethMorrowSoftware/OpenXTalk-Beyond'
EXPERIMENTAL = 'https://github.com/SethMorrowSoftware/beyond-experimental'
DESKTOP = ('win-x86_64-setup.exe', 'win-x86_64-portable.zip', 'mac-universal.dmg', 'mac-universal.zip',
           'linux-x86_64.tar.xz', 'linux-arm64.tar.xz', 'linux-x86_64.AppImage', 'linux-arm64.AppImage')
SERVER = ('win-x86_64-server.zip', 'mac-universal-server.zip', 'linux-x86_64-server.zip',
          'linux-arm64-server.zip')
CORE = ('win-x86_64-core-setup.exe', 'win-x86_64-core-portable.zip', 'mac-universal-core.dmg',
        'mac-universal-core.zip', 'linux-x86_64-core.tar.xz', 'linux-arm64-core.tar.xz')
# beyond-experimental's second download for Linux, whose engine uses GTK 3
GTK3 = ('linux-x86_64-gtk3.tar.xz', 'linux-arm64-gtk3.tar.xz', 'linux-x86_64-gtk3.AppImage',
        'linux-arm64-gtk3.AppImage', 'linux-x86_64-gtk3-core.tar.xz', 'linux-arm64-gtk3-core.tar.xz')
WEB = ('web-ide.zip', 'web-player.zip', 'web-bundle.zip', 'xtalk-assistant-plugin.lce', 'mcp-bridge-plugin.lce')
# what no channel links: the release page has them
# The same of a release whose first download for Linux uses GTK 3
GTK2 = tuple(suffix.replace('-gtk3', '-gtk2') for suffix in GTK3)
UNLINKED = ('win-x86_64-binaries.zip', 'linux-x86_64-symbols.tar.xz', 'linux-x86_64-gtk3-binaries.tar.xz',
            'linux-arm64-gtk3-symbols.tar.xz', 'xtalk-sources.zip', 'components.txt',
            'runtime-android.zip', 'extension-sodiumxt.zip')


def files(version, *groups):
    return {'OXT-Beyond-%s-%s' % (version, suffix) for group in groups for suffix in group} | {'SHA256SUMS'}


STABLE = ('v0.2.9', files('0.2.9', DESKTOP, SERVER, WEB, UNLINKED))
EXP = ('v0.2.8-experimental.6', files('0.2.8-experimental.6', DESKTOP, SERVER, CORE, WEB, UNLINKED))
# a nightly is named for the channel, and its files carry ide/.version;
# it has no web IDE zip or plugins (release.yml alone builds them)
NIGHTLY = ('nightly', files('0.2.10', DESKTOP, SERVER, ('web-player.zip',), UNLINKED))
EXP_NIGHTLY = ('nightly', files('0.2.8-experimental.7', DESKTOP, SERVER, CORE, UNLINKED))


def links(block):
    return re.findall(r'href="([^"]+)"', block)


class TheChannels(unittest.TestCase):

    def every(self):
        return build_pages.downloads_blocks(STABLE, None, experimental=EXP, nightly=NIGHTLY,
                                            experimental_nightly=EXP_NIGHTLY)

    def test_each_from_its_own_repository(self):
        blocks = {key: block for key, _, block in self.every()}
        self.assertEqual(sorted(blocks), ['experimental', 'experimental-nightly', 'nightly', 'stable'])
        for key, repository, tag, version in (
                ('stable', BEYOND, 'v0.2.9', '0.2.9'),
                ('experimental', EXPERIMENTAL, 'v0.2.8-experimental.6', '0.2.8-experimental.6'),
                ('nightly', BEYOND, 'nightly', '0.2.10'),
                ('experimental-nightly', EXPERIMENTAL, 'nightly', '0.2.8-experimental.7')):
            block = blocks[key]
            self.assertIn('id="downloads-%s"' % key, block)
            for href in links(block):
                self.assertTrue(href.startswith(repository + '/releases/'), (key, href))
                if '/download/' in href:
                    name = href.rsplit('/', 1)[1]
                    self.assertTrue(name == 'SHA256SUMS' or name.startswith('OXT-Beyond-%s-' % version),
                                    (key, href))
                    self.assertIn('/download/%s/' % tag, href)
            self.assertIn('href="%s/releases/tag/%s"' % (repository, tag), block)
            # what a release page is for stays there
            for suffix in UNLINKED:
                self.assertNotIn(suffix, block, key)

    def test_server_engines_on_every_channel(self):
        for key, tag, block in self.every():
            self.assertIn('<h4>OXT-Beyond Server</h4>', block, key)
            for suffix in SERVER:
                self.assertIn('-%s"' % suffix, block, (key, suffix))

    def test_core_only_where_a_release_has_it(self):
        blocks = {key: block for key, _, block in self.every()}
        for key in ('experimental', 'experimental-nightly'):
            for suffix in CORE:
                self.assertIn('-%s"' % suffix, blocks[key], (key, suffix))
            # under the full files, and said what it is once a block
            self.assertEqual(blocks[key].count('<p class="core-note">'), 1)
            self.assertLess(blocks[key].index('win-x86_64-setup.exe'), blocks[key].index('win-x86_64-core-setup.exe'))
        for key in ('stable', 'nightly'):
            self.assertNotIn('core', blocks[key].lower().replace('score', ''), key)

    def test_the_second_linux_download(self):
        # a second row after Linux's, in the channels that have it, and
        # never the one that "Your computer" names
        for second, title, other in ((GTK3, 'Linux with GTK 3', 'GTK 2</h4>'), (GTK2, 'Linux with GTK 2', 'GTK 3</h4>')):
            with_it = ('v0.2.9-experimental.2',
                       files('0.2.9-experimental.2', DESKTOP, SERVER, CORE, second, WEB, UNLINKED))
            night = ('nightly-2026-12-26-0623', files('0.2.9-experimental.2', DESKTOP, SERVER, CORE, second, UNLINKED))
            self.assertEqual(build_pages.release_version(*night), '0.2.9-experimental.2')
            blocks = {key: block for key, _, block in build_pages.downloads_blocks(
                STABLE, None, experimental=with_it, nightly=NIGHTLY, experimental_nightly=night)}
            for key in ('experimental', 'experimental-nightly'):
                block = blocks[key]
                for suffix in second + DESKTOP + CORE:
                    self.assertEqual(block.count('-%s"' % suffix), 1, (key, suffix))
                self.assertLess(block.index('<h4>Linux</h4>'), block.index('<h4>%s</h4>' % title))
                self.assertNotIn(other, block)
                rows = re.findall(r'<div class="platform"( data-os="[a-z]+")?>\s*<h4>([^<]*)</h4>', block)
                self.assertEqual([name for os_name, name in rows if 'linux' in os_name], ['Linux'])
                self.assertIn(('', title), rows)
            for key in ('stable', 'nightly'):
                self.assertNotIn('GTK', blocks[key], key)

    def test_a_nightly_whose_files_say_no_one_version(self):
        mixed = files('0.2.10', DESKTOP) | files('0.2.11', DESKTOP)
        self.assertIsNone(build_pages.release_version('nightly', mixed))
        self.assertIsNone(build_pages.release_version('nightly', {'SHA256SUMS'}))
        with redirect_stdout(io.StringIO()) as log:
            self.assertEqual(build_pages.downloads_blocks(None, nightly=('nightly', mixed)), [])
        self.assertIn('no downloads of nightly', log.getvalue())
        # a component's file is not the version's (runtime-linux-..., no
        # 0.2.10-runtime), nor is a longer name than the file's own
        self.assertEqual(build_pages.release_version('nightly', NIGHTLY[1]), '0.2.10')
        self.assertEqual(build_pages.release_version('nightly', EXP_NIGHTLY[1]), '0.2.8-experimental.7')

    def test_a_channel_tag_that_is_not_one(self):
        for tag in ('nightly"><script>', '', '-nightly', 'night ly'):
            with self.assertRaises(build_pages.BuildError):
                build_pages.downloads_html(tag, NIGHTLY[1], channel_tag=True)

    def test_the_tabs(self):
        text = build_pages.downloads_list(self.every())
        self.assertEqual(re.findall(r'<label class="tab tab-([a-z]+)" for="pick-\1">', text),
                         ['stable', 'experimental', 'nightly'])
        # the stable release's is open, and every tab has its panel
        self.assertEqual(re.findall(r'id="pick-([a-z]+)"( checked)?', text),
                         [('stable', ' checked'), ('experimental', ''), ('nightly', '')])
        for key in ('stable', 'experimental', 'nightly'):
            self.assertIn('<div class="panel" id="panel-%s">' % key, text)
        # the two nightlies share a tab, OXT-Beyond's first
        panel = text[text.index('id="panel-nightly"'):]
        self.assertLess(panel.index('id="downloads-nightly"'), panel.index('id="downloads-experimental-nightly"'))
        # one channel: its panel and no row of tabs
        alone = build_pages.downloads_list(build_pages.downloads_blocks(STABLE))
        self.assertNotIn('class="tabs"', alone)
        self.assertIn('id="pick-stable" checked', alone)
        self.assertEqual(build_pages.downloads_list([]), '')

    def test_no_stable_release_opens_the_first_tab(self):
        text = build_pages.downloads_list(build_pages.downloads_blocks(None, experimental=EXP, nightly=NIGHTLY))
        self.assertIn('id="pick-experimental" checked', text)
        self.assertNotIn('pick-stable', text)

    def test_the_page_draws_every_tab(self):
        # each tab's panel shows, and its label lights, by a rule of the
        # page's own: a tab the builder makes without one would never show
        with open(os.path.join(PAGES, 'index.html'), encoding='utf-8') as f:
            page = f.read()
        for key, _, _, _ in build_pages.TABS:
            self.assertIn('#pick-%s:checked ~ #panel-%s' % (key, key), page)
            self.assertIn('#pick-%s:checked ~ .tabs .tab-%s' % (key, key), page)
            self.assertIn('#pick-%s:focus-visible ~ .tabs .tab-%s' % (key, key), page)
        # the channels in the tabs are the ones CHANNELS describes
        named = {c for _, _, _, keys in build_pages.TABS for c in keys}
        self.assertEqual(named, set(build_pages.DOWNLOADS_KEYS))


def answer(tag, prerelease, names, draft=False, published='2026-12-10T09:21:31Z'):
    return {'tag_name': tag, 'prerelease': prerelease, 'draft': draft, 'published_at': published,
            'assets': [{'name': n} for n in sorted(names)]}


class TheListing(unittest.TestCase):
    """tools/pages/list_downloads.py, with GitHub's answers made up."""

    def api(self, beyond, experimental, broken=(), broken_page=None):
        def call(path):
            m = re.match(r'^repos/([^/]+/[^/]+)/releases\?per_page=100&page=(\d+)$', path)
            self.assertIsNotNone(m, path)
            repo, page = m.group(1), int(m.group(2))
            if repo in broken and page == (broken_page or page):
                return None
            rows = {list_downloads.BEYOND: beyond, list_downloads.EXPERIMENTAL: experimental}[repo]
            return rows[(page - 1) * 100:page * 100]
        return call

    def listing(self, *args, **kwargs):
        self.unlisted = []
        with redirect_stderr(io.StringIO()) as log:
            table = list_downloads.listing(self.api(*args, **kwargs), self.unlisted)
        return table, log.getvalue()

    def test_every_channel(self):
        beyond = [answer('nightly', True, NIGHTLY[1], published='2026-12-11T07:40:00Z'),
                  answer('v0.2.9', False, STABLE[1]), answer('runtimes-0.2.9', True, ['oxt-runtimes-0.2.9.zip']),
                  answer('v0.2.8', False, files('0.2.8', DESKTOP)), answer('v0.2.8-rc.2', True, ())]
        experimental = [answer('nightly-2026-12-11', True, (), draft=True),
                        answer('v0.2.8-experimental.6', True, EXP[1]),
                        answer('runtimes-0.2.8-experimental.6', True, ()),
                        answer('v0.2.8-experimental.10', True, files('0.2.8-experimental.10', DESKTOP)),
                        answer('v0.2.8-experimental.5', True, ())]
        table, log = self.listing(beyond, experimental)
        self.assertEqual(log, '')
        self.assertEqual(self.unlisted, [])
        self.assertEqual({k: v['tag'] for k, v in table.items()},
                         {'stable': 'v0.2.9', 'nightly': 'nightly', 'experimental': 'v0.2.8-experimental.10'})
        self.assertEqual(table['stable']['repository'], BEYOND)
        self.assertEqual(table['experimental']['repository'], EXPERIMENTAL)
        self.assertEqual(table['nightly']['published'], '2026-12-11T07:40:00Z')
        self.assertEqual(table['stable']['files'], sorted(STABLE[1]))
        # what build_pages.py reads: every key one it knows, from its repository
        path = os.path.join(tempfile.mkdtemp(prefix='test-pages-downloads-'), 'downloads.json')
        self.addCleanup(shutil.rmtree, os.path.dirname(path), ignore_errors=True)
        with open(path, 'w', encoding='utf-8') as f:
            json.dump(table, f)
        self.assertEqual(build_pages.read_downloads(path), table)

    def test_the_newest_dated_nightly(self):
        # since 2026-12-11 each nightly has its own tag, and the one before
        # stays a day; drafts are never offered
        beyond = [answer('nightly-2026-12-12-0623', True, (), draft=True),
                  answer('nightly-2026-12-11-0623', True, NIGHTLY[1], published='2026-12-11T08:10:00Z'),
                  answer('nightly-2026-12-10-0623', True, NIGHTLY[1], published='2026-12-10T08:10:00Z'),
                  answer('v0.2.9', False, ())]
        table, _ = self.listing(beyond, [])
        self.assertEqual(table['nightly']['tag'], 'nightly-2026-12-11-0623')
        self.assertEqual(build_pages.release_version(table['nightly']['tag'], NIGHTLY[1]), '0.2.10')

    def test_a_preview_and_experimental_nightly(self):
        beyond = [answer('v0.3.0-dp.1', True, ()), answer('v0.2.9', False, ())]
        experimental = [answer('nightly', True, ()), answer('v0.3.0-experimental.1', True, ())]
        table, _ = self.listing(beyond, experimental)
        self.assertEqual({k: v['tag'] for k, v in table.items()},
                         {'stable': 'v0.2.9', 'preview': 'v0.3.0-dp.1', 'experimental': 'v0.3.0-experimental.1',
                          'experimental-nightly': 'nightly'})

    def test_a_repository_that_cannot_be_listed(self):
        table, log = self.listing([answer('v0.2.9', False, ())], [], broken=(list_downloads.EXPERIMENTAL,))
        self.assertEqual(list(table), ['stable'])
        self.assertIn('could not list the releases of %s' % list_downloads.EXPERIMENTAL, log)
        # which the command says with its status, for pages.yml
        self.assertEqual(self.unlisted, [list_downloads.EXPERIMENTAL])
        with open(os.path.join(REPO, '.github', 'workflows', 'pages.yml'), encoding='utf-8') as f:
            workflow = f.read()
        look = workflow[workflow.index('  look:'):workflow.index('  site:')]
        self.assertIn('if [ "$listed" = 3 ]; then', look)
        self.assertIn('echo "changed=false" >> "$GITHUB_OUTPUT"\n            exit 0', look)

    def test_more_than_one_page(self):
        # the stable release behind a hundred pre-releases
        beyond = [answer('web-2026.%d' % i, True, ()) for i in range(100)] + [answer('v0.2.9', False, ())]
        table, _ = self.listing(beyond, [])
        self.assertEqual(table['stable']['tag'], 'v0.2.9')
        # and a second page GitHub does not give is no list at all, not
        # a list without the stable release (Codex's review of #729)
        table, log = self.listing(beyond, [], broken=(list_downloads.BEYOND,), broken_page=2)
        self.assertNotIn('stable', table)
        self.assertEqual(self.unlisted, [list_downloads.BEYOND])


class TheBuild(unittest.TestCase):
    """build_pages.py --downloads, as pages.yml runs it."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='test-pages-downloads-')
        self.addCleanup(shutil.rmtree, self.work, ignore_errors=True)
        self.player = os.path.join(self.work, 'OXT-Beyond-0.2.9-web-player.zip')
        with zipfile.ZipFile(self.player, 'w') as z:
            z.writestr('StackPlayer/index.html', '<!DOCTYPE html><title>Stack Player</title>')

    def table(self, **rows):
        path = os.path.join(self.work, 'downloads.json')
        with open(path, 'w', encoding='utf-8') as f:
            json.dump(rows, f)
        return path

    def build(self, downloads, **more):
        out = os.path.join(self.work, 'site')
        shutil.rmtree(out, ignore_errors=True)
        args = argparse.Namespace(out=out, ide=None, ide_version=None, player=self.player, player_version='0.2.9',
                                  map=None, map_version=None, release=None, release_assets=None, preview=None,
                                  preview_assets=None, downloads=downloads, suite_release=None, suite_assets=None)
        for key, value in more.items():
            setattr(args, key, value)
        with redirect_stdout(io.StringIO()) as log:
            build_pages.build(args)
        with open(os.path.join(out, 'index.html'), encoding='utf-8') as f:
            return out, f.read(), log.getvalue()

    def row(self, repository, given):
        return {'repository': repository, 'tag': given[0], 'published': '', 'files': sorted(given[1])}

    def test_every_channel_on_the_page_and_its_list_beside_it(self):
        path = self.table(**{'stable': self.row(BEYOND, STABLE), 'experimental': self.row(EXPERIMENTAL, EXP),
                             'nightly': self.row(BEYOND, NIGHTLY),
                             'experimental-nightly': self.row(EXPERIMENTAL, EXP_NIGHTLY)})
        out, text, log = self.build(path)
        for key in ('stable', 'experimental', 'nightly', 'experimental-nightly'):
            self.assertIn('id="downloads-%s"' % key, text)
        self.assertIn('downloads: v0.2.9 and v0.2.8-experimental.6 and nightly and nightly', log)
        # the list goes on the site as it was given, for the scheduled
        # run to compare (and for other sites to link the same files)
        with open(os.path.join(out, 'downloads.json'), encoding='utf-8') as f, open(path, encoding='utf-8') as g:
            self.assertEqual(json.load(f), json.load(g))
        # the extensions page's plugins are the stable release's
        with open(os.path.join(out, 'extensions', 'index.html'), encoding='utf-8') as f:
            self.assertIn('/v0.2.9/OXT-Beyond-0.2.9-mcp-bridge-plugin.lce"', f.read())

    def test_a_list_it_does_not_take(self):
        for rows in ({'beta': self.row(BEYOND, STABLE)},
                     {'stable': self.row(EXPERIMENTAL, STABLE)},
                     {'experimental': self.row(BEYOND, EXP)},
                     {'stable': dict(self.row(BEYOND, STABLE), files='OXT-Beyond-0.2.9-win-x86_64-setup.exe')},
                     {'stable': dict(self.row(BEYOND, STABLE), tag=None)}):
            with self.assertRaises(build_pages.BuildError, msg=rows):
                self.build(self.table(**rows))
        broken = os.path.join(self.work, 'broken.json')
        with open(broken, 'w', encoding='utf-8') as f:
            f.write('[')
        with self.assertRaises(build_pages.BuildError):
            self.build(broken)
        # one way of giving the releases at a time
        with open(os.path.join(self.work, 'stable.txt'), 'w', encoding='utf-8') as f:
            f.write('\n'.join(STABLE[1]))
        with self.assertRaisesRegex(build_pages.BuildError, '--downloads with --release'):
            self.build(self.table(stable=self.row(BEYOND, STABLE)), release='v0.2.9',
                       release_assets=os.path.join(self.work, 'stable.txt'))

    def test_without_the_list(self):
        out, text, _ = self.build(None)
        self.assertNotIn('id="downloads"', text)
        self.assertFalse(os.path.exists(os.path.join(out, 'downloads.json')))


if __name__ == '__main__':
    unittest.main()
