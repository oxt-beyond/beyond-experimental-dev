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

"""tools/web-ide/build_site.py: what the web IDE's zip leaves out, and how
it compresses what it keeps (TheZipsCompression). Since
seth's decision 13 (2026-10-31) it leaves out the Source Code Pro font
files, which the web engine cannot load (the web IDE of 0.2.7-rc.6.9 said
"can't load font file" for every one of them, and loaded FontAwesome and
lcideicons), and the unused archive of the Linux theme (bwmilby,
openxtalk.org p=25582). Everything else it took stays: the fonts that
load, the fonts' licence and the theme's folder.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import time
import unittest
import zipfile

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))
sys.path.insert(0, os.path.join(REPO, 'tools', 'web-ide'))

import build_site  # noqa: E402

FONTS = 'Toolset/resources/supporting_files/fonts'
THEMES = 'Toolset/resources/supporting_files/themes'


class LeftOut(unittest.TestCase):
    def test_source_code_pro_is_left_out(self):
        for name in ('SourceCodePro-Regular.ttf', 'SourceCodePro-BlackIt.ttf',
                     'SourceCodePro-ExtraLightIt.ttf', 'SourceCodePro-Semibold.ttf'):
            self.assertTrue(build_site.leave_out(FONTS + '/' + name), name)

    def test_fonts_that_load_stay(self):
        for name in ('fontawesome.ttf', 'lcideicons.ttf', 'LICENSE.txt'):
            self.assertFalse(build_site.leave_out(FONTS + '/' + name), name)

    def test_only_the_fonts_folder(self):
        # A stack or extension of the user's own with a font of that name
        # elsewhere is not touched
        self.assertFalse(build_site.leave_out('Extensions/x/SourceCodePro-Regular.ttf'))
        self.assertFalse(build_site.leave_out('Resources/SourceCodePro-Regular.ttf'))
        self.assertFalse(build_site.leave_out(FONTS + '/SourceCodePro-Regular.ttf.txt'))

    def test_linux_theme_archive_is_left_out(self):
        self.assertTrue(build_site.leave_out(THEMES + '/com.livecode.theme.linux.tar.xz'))

    def test_theme_folders_stay(self):
        for rel in ('com.livecode.theme.linux/loading.gif',
                    'com.livecode.theme.linux/dark/com.livecode.tool.Browse.icon.png',
                    'com.livecode.theme.mac.10.0/loading.gif',
                    'com.livecode.theme.win.6.0/loading.gif'):
            self.assertFalse(build_site.leave_out(THEMES + '/' + rel), rel)

    def test_earlier_rules_hold(self):
        self.assertTrue(build_site.leave_out('Toolset/palettes/userguides/allguides.oxtstack'))
        self.assertTrue(build_site.leave_out('Toolset/palettes/tutorial/x.rev'))
        self.assertTrue(build_site.leave_out('Extensions/com.x/code/x86_64-linux/libx.so'))
        self.assertFalse(build_site.leave_out('Toolset/home.livecodescript'))


class TheRepositorysIDE(unittest.TestCase):
    """The IDE's own fonts and themes, as the repository has them: only the
    Source Code Pro files and the theme archive go."""

    def test_fonts(self):
        folder = os.path.join(REPO, 'ide', *FONTS.split('/'))
        names = sorted(os.listdir(folder))
        gone = [n for n in names if build_site.leave_out(FONTS + '/' + n)]
        kept = [n for n in names if not build_site.leave_out(FONTS + '/' + n)]
        self.assertTrue(gone, 'no Source Code Pro files found in %s' % folder)
        self.assertTrue(all(n.startswith('SourceCodePro-') and n.endswith('.ttf') for n in gone), gone)
        self.assertEqual([n for n in names if n.startswith('SourceCodePro-')], gone)
        self.assertIn('fontawesome.ttf', kept)
        self.assertIn('lcideicons.ttf', kept)

    def test_themes(self):
        folder = os.path.join(REPO, 'ide', *THEMES.split('/'))
        gone = [n for n in sorted(os.listdir(folder)) if build_site.leave_out(THEMES + '/' + n)]
        self.assertEqual(gone, ['com.livecode.theme.linux.tar.xz'])


class IdeFiles(unittest.TestCase):
    """ide_files over a made-up installed layout"""

    def test_zip_files(self):
        with tempfile.TemporaryDirectory() as install:
            def put(rel):
                path = os.path.join(install, *rel.split('/'))
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'w') as f:
                    f.write('x')
            for rel in ('Toolset/home.livecodescript', 'Extensions/readme.txt',
                        FONTS + '/SourceCodePro-Regular.ttf', FONTS + '/SourceCodePro-It.ttf',
                        FONTS + '/fontawesome.ttf', FONTS + '/lcideicons.ttf',
                        FONTS + '/LICENSE.txt',
                        THEMES + '/com.livecode.theme.linux.tar.xz',
                        THEMES + '/com.livecode.theme.linux/loading.gif'):
                put(rel)
            files = build_site.ide_files(install, None)
            self.assertNotIn(FONTS + '/SourceCodePro-Regular.ttf', files)
            self.assertNotIn(FONTS + '/SourceCodePro-It.ttf', files)
            self.assertNotIn(THEMES + '/com.livecode.theme.linux.tar.xz', files)
            for rel in (FONTS + '/fontawesome.ttf', FONTS + '/lcideicons.ttf',
                        FONTS + '/LICENSE.txt', THEMES + '/com.livecode.theme.linux/loading.gif',
                        'Toolset/home.livecodescript'):
                self.assertIn(rel, files)


class WhereTheSourceIs(unittest.TestCase):
    """The page and the zip's README say where the source of the site is,
    as the GPL's section 6 has a download do."""

    ADDRESS = 'https://github.com/someone/somewhere/tree/0123abcd'

    def test_the_zips_readme_and_the_page(self):
        with tempfile.TemporaryDirectory(prefix='test-web-ide-source-') as work:
            site = os.path.join(work, 'site')
            os.mkdir(site)
            with open(os.path.join(site, 'index.html'), 'w', encoding='utf-8') as f:
                f.write('page')
            path = os.path.join(work, 'x-web-ide.zip')
            build_site.write_download_zip(path, site, '1.2.3', self.ADDRESS)
            with zipfile.ZipFile(path) as z:
                self.assertIn(self.ADDRESS, z.read('x-web-ide/README.txt').decode('utf-8'))
        with open(build_site.PAGE, encoding='utf-8') as f:
            self.assertIn('<a href="@SOURCE_URL@"', f.read())

    def test_the_workflow_names_its_commit_in_the_public_repository(self):
        # Experimental releases through a public repository, and its zip
        # named OXT-Beyond's as its source
        with open(os.path.join(REPO, '.github', 'workflows', 'web-ide.yml'), encoding='utf-8') as f:
            text = f.read()
        step = text[text.index('- name: Build the site and its zip\n'):]
        step = step[:step.index('\n      - name: ')]
        self.assertIn('source_repository=$GITHUB_REPOSITORY\n', step)
        self.assertIn('source_repository=$(python3 tools/ci/publish_public.py --public-of "$GITHUB_REPOSITORY")\n', step)
        self.assertIn('--source-url "https://github.com/$source_repository/tree/$GITHUB_SHA"', step)


class TheCheckoutsExtensionScripts(unittest.TestCase):
    """A site built with --repo takes the checkout's ide/Extensions
    scripts where the installed IDE has the same file, as it takes its
    Toolset's: packaging copies ide/Extensions as it is (tools/oxt/layout.py,
    "Extensions/**" from ide/Extensions/). Until rc.6.18 the site kept the
    released package's, so a pull request's web IDE screenshots ran the
    last release's layout guides' library, not the pull request's
    (LittleNemo, openxtalk.org p=26169)."""

    def test_overlaid_where_installed(self):
        with tempfile.TemporaryDirectory() as root:
            install = os.path.join(root, 'install')
            repo = os.path.join(root, 'repo')

            def put(base, rel, text):
                path = os.path.join(base, *rel.split('/'))
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'w') as f:
                    f.write(text)
            for rel in ('Toolset/home.livecodescript',
                        'Extensions/community.example.plugin.guides/Guides.livecodescript',
                        'Extensions/community.example.plugin.guides/manifest.xml'):
                put(install, rel, 'installed')
            put(repo, 'ide/Extensions/community.example.plugin.guides/Guides.livecodescript', 'checkout')
            put(repo, 'ide/Extensions/community.example.plugin.guides/manifest.xml', 'checkout')
            put(repo, 'ide/Extensions/org.example.plugin.unpackaged/Unpackaged.livecodescript', 'checkout')
            put(repo, 'ide/Extensions/org.example.library.native/code/x86_64-linux/Native.livecodescript',
                'checkout')
            files = build_site.ide_files(install, repo)
            self.assertEqual(
                files['Extensions/community.example.plugin.guides/Guides.livecodescript'],
                os.path.join(repo, 'ide', 'Extensions', 'community.example.plugin.guides',
                             'Guides.livecodescript'))
            # only scripts, and only those the installed IDE has
            self.assertEqual(files['Extensions/community.example.plugin.guides/manifest.xml'],
                             os.path.join(install, 'Extensions', 'community.example.plugin.guides',
                                          'manifest.xml'))
            self.assertNotIn('Extensions/org.example.plugin.unpackaged/Unpackaged.livecodescript', files)
            self.assertNotIn('Extensions/org.example.library.native/code/x86_64-linux/Native.livecodescript',
                             files)

    def test_the_dictionarys_pages_come_with_its_window(self):
        # (a pull request's web IDE had its scripts and the release's pages)
        pages = 'Documentation/html_viewer/'
        with tempfile.TemporaryDirectory() as root:
            install = os.path.join(root, 'install')
            repo = os.path.join(root, 'repo')
            for base, rel in ((install, 'Toolset/home.livecodescript'), (install, 'Extensions/readme.txt'),
                              (install, pages + 'api.html.template'), (install, pages + 'js/gone.js'),
                              (install, pages + 'resources/data/api/built.js'),
                              (repo, 'ide/' + pages + 'api.html.template'), (repo, 'ide/' + pages + 'css/new.css'),
                              (repo, 'ide/' + pages + 'resources/media/new.png'),
                              (repo, 'ide/' + pages + 'resources/data/api/built.js'),
                              (repo, 'ide/Documentation/specs/notes.md')):
                path = os.path.join(base, *rel.split('/'))
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'w') as f:
                    f.write('x')
            files = build_site.ide_files(install, repo)
            for rel, base in (('api.html.template', repo), ('css/new.css', repo), ('resources/media/new.png', repo),
                              ('js/gone.js', install), ('resources/data/api/built.js', install)):
                got = os.path.relpath(files[pages + rel], base)
                self.assertFalse(got.startswith('..'), '%s is from %s' % (rel, files[pages + rel]))
            self.assertNotIn('Documentation/specs/notes.md', files)

    def test_the_guides_library_is_among_them(self):
        rel = 'Extensions/community.ferruslogic.plugin.devguides/DevGuides.livecodescript'
        self.assertTrue(os.path.isfile(os.path.join(REPO, 'ide', *rel.split('/'))))
        self.assertFalse(build_site.leave_out(rel))


class TheZipsCompression(unittest.TestCase):
    """write_zip deflates every file that deflating makes at least 1%
    smaller, whatever its extension, and stores the rest. Up to
    0.2.8-dp.3 it stored a file by its extension: the two Droid Sans fonts
    of every web standalone (7.9 MB, 3.9 MB deflated) and the IDE's PNG
    images (5.9 MB, 4.5 MB deflated) went into the site's ide.zip as they
    were, and GitHub Pages sends a .zip without compressing it, so every
    first visit downloaded them in full (ide.zip: 39.8 MB, 34.3 MB with
    this). What is in the zip must not change: the same names, the same
    bytes, the same dates."""

    def build(self, files):
        """write_zip over files ({name: bytes}) with an empty template;
        the zip's infolist and contents, by name"""
        with tempfile.TemporaryDirectory() as root:
            template = os.path.join(root, 'template')
            os.makedirs(os.path.join(template, 'boot', 'standalone'))
            sources = {}
            for rel, data in files.items():
                if rel.startswith('/'):
                    path = os.path.join(template, *rel[1:].split('/'))
                else:
                    path = os.path.join(root, 'ide', *rel.split('/'))
                    sources[rel] = path
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, 'wb') as f:
                    f.write(data)
                os.utime(path, (1700000000, 1700000000))
            saved = build_site.TEMPLATE
            build_site.TEMPLATE = template
            try:
                zip_path = os.path.join(root, 'ide.zip')
                total = build_site.write_zip(zip_path, sources)
            finally:
                build_site.TEMPLATE = saved
            with zipfile.ZipFile(zip_path) as z:
                self.assertIsNone(z.testzip())
                infos = {info.filename: info for info in z.infolist()}
                contents = {name: z.read(name) for name in infos}
            self.assertEqual(total, sum(len(data) for rel, data in files.items()
                                        if not rel.startswith('/')))
            return infos, contents

    def test_by_contents_not_extension(self):
        text = b'on mouseUp\n  answer "hello"\nend mouseUp\n' * 200
        noise = os.urandom(40000)
        # a font, an image and text that compress; noise named as text that
        # does not; a picture that is noise, as a JPEG mostly is
        files = {'/boot/standalone/Font.ttf': text * 3,
                 'Toolset/images/icon.png': b'\x89PNG' + b'\0' * 5000,
                 'Toolset/home.livecodescript': text,
                 'Toolset/random.txt': noise,
                 'Toolset/photo.jpg': noise[:20000],
                 'Toolset/empty.txt': b'',
                 'Toolset/one.txt': b'x'}
        infos, contents = self.build(files)
        self.assertEqual(sorted(infos), sorted(
            name[1:] if name.startswith('/') else 'boot/' + name for name in files))
        for name, data in files.items():
            name = name[1:] if name.startswith('/') else 'boot/' + name
            self.assertEqual(contents[name], data, name)
            self.assertEqual(infos[name].date_time[:5], time.localtime(1700000000)[:5], name)
        deflated = {name for name, info in infos.items()
                    if info.compress_type == zipfile.ZIP_DEFLATED}
        self.assertEqual(deflated, {'boot/standalone/Font.ttf', 'boot/Toolset/images/icon.png',
                                    'boot/Toolset/home.livecodescript'})
        for name, info in infos.items():
            if name not in deflated:
                self.assertEqual(info.compress_type, zipfile.ZIP_STORED, name)
                self.assertEqual(info.compress_size, info.file_size, name)

    def test_the_threshold(self):
        # deflating must win by 1%: a file it shrinks by less is stored
        self.assertTrue(build_site.worth_deflating(b'a' * 1000))
        self.assertFalse(build_site.worth_deflating(os.urandom(1000)))
        self.assertFalse(build_site.worth_deflating(b''))
        for data in (b'a' * 1000, os.urandom(1000), b'abc' * 7):
            size = build_site.deflated_size(data)
            self.assertEqual(build_site.worth_deflating(data), size * 100 <= len(data) * 99)

    def test_the_workflow_builds_on_a_change_to_the_unpacking(self):
        # The engine unpacks ide.zip with engine/src/minizip.cpp
        # (OXTEmscriptenStandaloneUnpack), so a change to it builds and tours
        # the web IDE, as a change to engine/src/em-* does
        with open(os.path.join(REPO, '.github', 'workflows', 'web-ide.yml'), encoding='utf-8') as f:
            workflow = f.read()
        triggers = workflow.split('\non:\n', 1)[1].split('\n  workflow_dispatch:', 1)[0]
        # (a pull request's: the night starts main's run by the same list)
        lists = re.findall(r'\n    paths:\n((?:      - .+\n)+)', triggers)
        self.assertEqual(len(lists), 1)
        self.assertIn('      - engine/src/em-*\n      - engine/src/minizip.cpp\n', lists[0])
        with open(os.path.join(REPO, 'engine', 'src', 'em-standalone.cpp'), encoding='utf-8') as f:
            self.assertIn('OXTMiniZipExtractItem(t_zip, p_name,', f.read())

    def test_the_workflow_builds_on_a_change_to_the_shared_engine(self):
        # The web engine is compiled from the sources every platform shares,
        # so a change to the script engine alone (engine/src/handler.cpp)
        # builds the web IDE and runs its checks in three browsers: #797
        # changed only such files, ran none of them, and Safari's engine then
        # got wrong answers from coinxt on main (#805)
        with open(os.path.join(REPO, '.github', 'workflows', 'web-ide.yml'), encoding='utf-8') as f:
            workflow = f.read()
        triggers = workflow.split('\non:\n', 1)[1].split('  workflow_dispatch:', 1)[0]
        lists = re.findall(r'\n    paths:\n((?:      (?:- |# ).+\n)+)', triggers)
        self.assertEqual(len(lists), 1)
        for path in ('engine/src/**', 'engine/include/**', 'libfoundation/**',
                     'libscript/**', 'libgraphics/**'):
            self.assertIn('      - %s\n' % path, lists[0])
        for folder in ('engine/src', 'engine/include', 'libfoundation', 'libscript', 'libgraphics'):
            self.assertTrue(os.path.isdir(os.path.join(REPO, folder)), folder)
        self.assertTrue(os.path.isfile(os.path.join(REPO, 'engine', 'src', 'handler.cpp')))

    def test_the_standalone_fonts(self):
        # the fonts every web standalone has are in the template; the site
        # deflates them now, and they must still be there
        for name in ('DroidSansCombined.ttf', 'DroidSansCombined-Bold.ttf'):
            path = os.path.join(build_site.TEMPLATE, 'boot', 'standalone', name)
            with open(path, 'rb') as f:
                data = f.read()
            self.assertTrue(build_site.worth_deflating(data), name)


if __name__ == '__main__':
    unittest.main()
