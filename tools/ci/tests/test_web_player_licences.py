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

"""The Stack Player carries its licences wherever it goes: it is the GPL's
engine with some thirty libraries in it, on a web page or in a zip of its
own, and those licences ask that their text, and a word on where the source
is, go with every copy.

  * build_player.py (put_licences) puts them in licenses/: the five files of
    package.ALL_LICENCE_FILES, and those of each xTalk Suite extension the
    player has, whole, as text that a browser shows, with a page that lists
    them and links the source;
  * the player's page, the bare player and the site's copies of it link that
    page, and every link on it has its file;
  * CI's build names the commit it was built from.

Run: python3 tools/ci/tests/test_web_player_licences.py
"""

import html
import os
import re
import shutil
import sys
import tempfile
import types
import unittest
import urllib.parse

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
PLAYER = os.path.join(REPO, 'tools', 'web-player')
sys.path.insert(0, os.path.join(REPO, 'tools', 'pages'))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))
sys.path.insert(0, PLAYER)

import build_pages  # noqa: E402
import build_player  # noqa: E402
import package  # noqa: E402

ENGINE = 'standalone-community-9.7.1-BeyondEngine.js'
SOURCE = 'https://example.org/source?a=1&b=2'


def read(*parts):
    with open(os.path.join(*parts), encoding='utf-8') as f:
        return f.read()


def write(text, *parts):
    path = os.path.join(*parts)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text)


def links(page):
    return [html.unescape(x) for x in re.findall(r'<a [^>]*href="([^"]*)"', page)]


class TheFolder(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='test-web-player-licences-')
        self.root = os.path.join(self.tmp, 'OXT-Beyond-1.2.3')
        self.site = os.path.join(self.tmp, 'site')
        os.makedirs(self.site)
        for name in package.ALL_LICENCE_FILES:
            write('the text of %s, © Jürgen\r\n' % name, self.root, name)
        extensions = os.path.join(self.root, 'Extensions')
        sodium = os.path.join(extensions, 'org.openxtalk.library.sodium', 'licenses')
        write('SodiumXT\n', sodium, 'LICENSE')
        write('RHash\n', sodium, 'RHash-SHA3-NOTICE.txt')
        for ext in ('org.openxtalk.box2dxt', 'box2dxt-kit'):
            write('Box2Dxt\n', extensions, ext, 'licenses', 'LICENSE')
        write('Microsoft\n', extensions, 'org.openxtalk.box2dxt', 'licenses', 'Microsoft-Visual-C++-Runtime.txt')
        write('Torrent\n', extensions, 'org.openxtalk.library.torrent', 'licenses', 'LICENSE')
        write('Coin <&>\n', extensions, 'org.openxtalk.library.coin', 'licenses', 'THIRD-PARTY-LICENSES.md')
        os.makedirs(os.path.join(extensions, 'com.livecode.widget.clock'))
        self.extensions = ['com.livecode.widget.clock', 'org.openxtalk.library.sodium', 'org.openxtalk.box2dxt',
                           'box2dxt-kit', 'org.openxtalk.library.coin', 'com.example.gone']

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def put(self):
        build_player.put_licences(self.site, self.root, self.extensions, SOURCE)
        return os.path.join(self.site, 'licenses')

    def test_the_files(self):
        out = self.put()
        found = sorted(os.path.relpath(os.path.join(d, n), out).replace(os.sep, '/')
                       for d, _, names in os.walk(out) for n in names)
        # every name one a server gives as text; the extensions under their
        # member's name, once; none of an extension the player does not have
        self.assertEqual(found, ['ADDITIONAL-TERMS.txt', 'Box2Dxt/LICENSE.txt', 'CoinXT/THIRD-PARTY-LICENSES.txt',
                                 'LICENSE-EXCEPTION.txt', 'LICENSE.txt', 'Open Source Licenses.txt',
                                 'SodiumXT/LICENSE.txt', 'SodiumXT/RHash-SHA3-NOTICE.txt',
                                 'THIRD-PARTY-NOTICES.txt', 'index.html'])
        for name in package.ALL_LICENCE_FILES:
            with open(os.path.join(out, build_player.licence_name(name)), 'rb') as f:
                data = f.read()
            # whole, and read as UTF-8 whatever the server says
            self.assertEqual(data, b'\xef\xbb\xbf' + ('the text of %s, © Jürgen\r\n' % name).encode('utf-8'))

    def test_the_page_links_every_file_and_the_source(self):
        out = self.put()
        page = read(out, 'index.html')
        self.assertNotRegex(page, r'@[A-Z_]+@')
        linked = links(page)
        self.assertIn(SOURCE, linked)
        files = {urllib.parse.unquote(x) for x in linked if '://' not in x}
        for name in files:
            self.assertTrue(os.path.isfile(os.path.join(out, name)), name)
        everything = {os.path.relpath(os.path.join(d, n), out).replace(os.sep, '/')
                      for d, _, names in os.walk(out) for n in names}
        self.assertEqual(files, everything - {'index.html'})
        self.assertIn('<b>SodiumXT</b>: <a href="SodiumXT/LICENSE.txt">LICENSE</a>, '
                      '<a href="SodiumXT/RHash-SHA3-NOTICE.txt">RHash-SHA3-NOTICE</a>', page)

    def test_a_second_build_leaves_nothing_of_the_first(self):
        write('old', self.site, 'licenses', 'Old', 'LICENSE.txt')
        self.assertFalse(os.path.exists(os.path.join(self.put(), 'Old')))

    def test_a_development_build_takes_this_repositorys(self):
        # (its folder has no licence files, and no xTalk extensions)
        empty = os.path.join(self.tmp, 'bin')
        os.makedirs(empty)
        build_player.put_licences(self.site, empty, [], SOURCE)
        out = os.path.join(self.site, 'licenses')
        with open(os.path.join(out, 'LICENSE.txt'), encoding='utf-8-sig', newline='') as f:
            self.assertEqual(f.read(), read(REPO, 'LICENSE'))
        with open(os.path.join(out, 'Open Source Licenses.txt'), encoding='utf-8-sig') as f:
            self.assertEqual(f.read(), read(REPO, 'ide', 'Open Source Licenses.txt'))

    def test_the_extensions_the_build_logs(self):
        # build-player.livecodescript logs their ids, one line of them with
        # " | " between; build() reads that line, and fails without it
        script = read(PLAYER, 'build-player.livecodescript')
        self.assertIn('buildLog "INFO extensions" && tSettings["extensions"]', script)
        self.assertIn('replace return with " | " in pLine', script)
        self.assertEqual(build_player.EXTENSIONS_LINE, 'INFO extensions ')


class TheLinks(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='test-web-player-licences-')
        self.site = os.path.join(self.tmp, 'StackPlayer')
        os.makedirs(self.site)
        for name in (ENGINE, ENGINE[:-3] + '.wasm', 'standalone.zip'):
            write(name, self.site, name)
        build_player.put_licences(self.site, REPO, [], SOURCE)
        build_player.put_page(self.site, SOURCE)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_the_players_page(self):
        page = read(self.site, 'index.html')
        self.assertNotRegex(page, r'@[A-Z_]+@')
        self.assertIn(SOURCE, links(page))
        # on the home page itself, and in About
        self.assertEqual(links(page).count('licenses/'), 2)
        self.assertIn('licenses/', links(page[page.index('<footer'):page.index('</footer>')]))
        self.assertIn('licenses/', links(page[page.index('id="pane-overview"'):page.index('id="pane-works"')]))

    def test_the_bare_player(self):
        # nothing over a stack: a link of rel="license", and one on the
        # card that shows while there is no stack, both in the player's
        # folder wherever that is
        page = read(self.site, 'play', 'index.html')
        self.assertIn('<link rel="license" id="license">', page)
        card = page[page.index('id="open"'):page.index('id="note"')]
        self.assertIn('<a id="open-licenses" target="_blank" rel="noopener">Licenses and source code</a>', card)
        self.assertIn("$('license').href = $('open-licenses').href = BASE + 'licenses/';", page)
        self.assertEqual(page[page.index('<body'):page.index('<script')].count('<a '), 1)

    def test_the_web_site_has_them(self):
        path = os.path.join(self.tmp, 'OXT-Beyond-test-web-player.zip')
        build_player.make_zip(self.site, path)
        out = os.path.join(self.tmp, 'out')
        build_pages.build(types.SimpleNamespace(out=out, ide=None, ide_version=None, player=path,
                                                player_version='test', map=None, map_version=None))
        for name in ('index.html', 'LICENSE.txt', 'Open Source Licenses.txt', 'THIRD-PARTY-NOTICES.txt'):
            with open(os.path.join(self.site, 'licenses', name), 'rb') as a, \
                    open(os.path.join(out, 'player', 'licenses', name), 'rb') as b:
                self.assertEqual(a.read(), b.read(), name)
        # what the bare player's link leads to from play/ and from the
        # forum's box
        for page in (('play', 'index.html'), ('try', 'box', 'index.html')):
            text = read(out, *page)
            base = re.search(r'<meta name="oxt-player-base" content="([^"]+)">', text).group(1)
            self.assertIn("BASE + 'licenses/'", text)
            self.assertTrue(os.path.isfile(os.path.join(out, *page[:-1], *(base + 'licenses/index.html').split('/'))),
                            page)
        self.assertNotIn('licenses', read(out, 'sitemap.xml'))


class TheSamples(unittest.TestCase):
    """A sample stack that shows other people's data says whose it is, where
    it shows it, when the data's licence asks for that."""

    def test_live_weathers_credit(self):
        # Open-Meteo asks for a link beside its forecasts, and CC BY 4.0 for
        # one to the licence. A stack file holds a field's text and the links
        # of its words as they are, and a script too
        with open(os.path.join(PLAYER, 'stacks', 'Live Weather.oxtstack'), 'rb') as f:
            stack = f.read()
        for part in (b'Weather data by Open-Meteo.com, places from GeoNames (CC BY 4.0)',
                     b'https://open-meteo.com/', b'https://www.geonames.org/',
                     b'https://creativecommons.org/licenses/by/4.0/',
                     b'\non linkClicked pLink\n   launch url pLink\nend linkClicked\n'):
            self.assertEqual(stack.count(part), 1, part)


class TheBuild(unittest.TestCase):

    def test_ci_names_the_commit(self):
        workflow = read(REPO, '.github', 'workflows', 'build-linux.yml')
        step = workflow[workflow.index('- name: Web Stack Player\n'):]
        step = step[:step.index('\n      - name: ')] if '\n      - name: ' in step else step
        self.assertIn('--source-url "https://github.com/$source_repository/tree/$GITHUB_SHA"', step)
        self.assertIn('source_repository=$GITHUB_REPOSITORY\n', step)

    def test_the_source_is_this_repository_by_default(self):
        self.assertEqual(build_player.DEFAULT_SOURCE, 'https://github.com/SethMorrowSoftware/OpenXTalk-Beyond')


if __name__ == '__main__':
    unittest.main()
