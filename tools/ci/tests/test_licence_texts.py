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

"""ide/Open Source Licenses.txt, the third-party licence texts that every
package carries. Most of those licences ask that their notice goes with
every binary copy, so the file must hold the text of each thing that
THIRD-PARTY-NOTICES.md says is compiled in: a new library, or a new
version whose licence reads differently, fails here until its text is in
the file.

And the downloads that hold programs without the whole IDE carry it too,
with LICENSE and the rest (package.ALL_LICENCE_FILES): the binaries and
symbols archives here, the runtime packs in test_components.py, the Stack
Player in test_web_player_licences.py, the server zips in
test_server_package.py and the web IDE in test_web_ide_site.py.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import shutil
import sys
import tarfile
import tempfile
import unittest
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(REPO, 'tools', 'oxt'))

import package  # noqa: E402
import package_dist  # noqa: E402

FILE = 'ide/Open Source Licenses.txt'
SEPARATOR = '-' * 73

# What a source file says that is under the GPL, or the Library GPL, version 2
# and no later one
VERSION_2_ALONE = re.compile(r'GNU (Library )?General Public License as published by the Free Software Foundation[;,] '
                             r'(either )?version 2 of the License(?!,? or)')

# The licence files of the source tree, and the part of the file that has
# their words. (start, end): only that much of the file is a licence.
TEXTS = [
    ('thirdparty/libcairo/docs/COPYING-pixman', 'cairo', 'Copyright 1987, 1988', 'DEALINGS IN THE SOFTWARE.'),
    ('thirdparty/libcef/LICENSE.txt', 'Chromium Embedded Framework (CEF)'),
    ('thirdparty/libcurl/COPYING', 'curl'),
    ('thirdparty/libexpat/NOTICE', 'Expat'),
    ('thirdparty/libffi/docs/LICENSE', 'libffi'),
    ('thirdparty/libfreetype/docs/FTL.TXT', 'FreeType'),
    ('thirdparty/libgif/docs/COPYING', 'giflib', 'Permission is hereby granted', None),
    ('thirdparty/libharfbuzz/COPYING', 'HarfBuzz'),
    ('thirdparty/libiodbc/docs/LICENSE.BSD', 'iODBC'),
    ('thirdparty/libjpeg/docs/README', 'jpeglib',
     'The authors make NO WARRANTY', 'assumed by the product vendor.'),
    ('thirdparty/libmysql/COPYING.LIB', 'GNU Lesser General Public License'),
    ('thirdparty/libpcre2/docs/LICENCE.md', 'PCRE2'),
    ('thirdparty/libpng/docs/LICENSE', 'libpng'),
    ('thirdparty/libpq/COPYRIGHT', 'PostgresSQL'),
    ('thirdparty/libsqlite/docs/LICENSE', 'sqlitedataset', 'Permission is hereby granted', None),
    ('thirdparty/libxml/docs/COPYING', 'libxml2'),
    ('thirdparty/libxslt/docs/COPYING', 'libxslt'),
    ('thirdparty/libz/docs/README', 'zLib', '(C) 1995-', 'madler@alumni.caltech.edu'),
    ('thirdparty/libzip/docs/LICENSE', 'libzip'),
    ('toolchain/gentle/LICENSE', 'GENTLE'),
    ('mergjson/jansson/LICENSE', 'Jansson'),
    ('extensions/libraries/ini/inih/LICENSE.txt', 'inih'),
    ('extensions/libraries/timezone/tz/LICENSE', 'Time zone library'),
    ('tests/lcs-input-files/hypercard/LICENSE.txt', 'HyperCardPreview'),
    ('ide/Toolset/resources/supporting_files/fonts/LICENSE.txt',
     'Fonts under the SIL Open Font License', 'SIL OPEN FONT LICENSE Version 1.1', None),
]

# The rows of THIRD-PARTY-NOTICES.md's tables of libraries, by the start of
# their first cell, and the part that has their licence. None: it asks for
# no notice (the reason beside it).
PARTS = {
    'Prebuilt libraries': {
        'Chromium Embedded Framework (CEF)': 'Chromium Embedded Framework (CEF)',
        'Chromium (inside CEF': 'Chromium License',
        'ANGLE': 'ANGLE',
        'SwiftShader': 'SwiftShader',
        'Vulkan loader': 'Vulkan Loader',
        'DirectX Shader Compiler': 'DirectX Shader Compiler',
        'Direct3D shader compiler': None,  # Microsoft's file, on its own terms
        'OpenSSL': 'OpenSSL',
        'libcurl': 'curl',
        'ICU': 'ICU',
    },
    'Libraries built from `thirdparty/`': {
        'cairo (including pixman)': 'cairo',
        'CEF C++ wrapper and headers': 'Chromium Embedded Framework (CEF)',
        'libffi': 'libffi',
        'giflib': 'giflib',
        'libjpeg (IJG)': 'jpeglib',
        'libpng': 'libpng',
        'zlib': 'zLib',
        'libzip': 'libzip',
        'PCRE2': 'PCRE2',
        'Skia': 'skia',
        'libxml2': 'libxml2',
        'libxslt': 'libxslt',
        'SQLite': None,  # public domain
        'sqlitedataset': 'sqlitedataset',
        'MariaDB Connector/C': 'MariaDB Connector/C',
        'libpq (from PostgreSQL)': 'PostgresSQL',
    },
    "Third-party code inside LiveCode's own sources": {
        'bsdiff': 'bsdiff',
        'SHA-2 and SHA-3 code from RHash': 'RHash',
        'GENTLE 97': 'GENTLE',
        'IANA time zone code and data': 'Time zone library',
        'The drawing of controls as the GTK theme does': 'GTK theme drawing',
        'Google Play billing and the video view': 'Android Java classes',
        'inih': 'inih',
        'QR code generator': None,  # public domain
        'HyperCardPreview': 'HyperCardPreview',
        'Surf': None,  # a test's stack, not installed; public domain
    },
    'Documentation viewer': {
        'Bootstrap': 'Documentation viewer',
        'jQuery': 'Documentation viewer',
        'jQuery Cookie': 'Documentation viewer',
        'jQuery Mousewheel': 'Documentation viewer',
        'marked': 'Documentation viewer',
        'remarkable': 'Documentation viewer',
        'highlight.js': 'Documentation viewer',
        '`css/userguide.css`': 'Documentation viewer',
        '`css/stackedit.css`': 'Documentation viewer',
    },
}


# The extensions in ide/Extensions that others wrote and licensed, the part
# that has their licence, and whose copyright line must be in it.
EXTENSIONS = {
    'community.ferruslogic.plugin.devguides': ('DevGuides', 'Copyright (c) 2021 FerrusLogic'),
    'org.openxtalk.library.macosnativeapptools': ('macOS Native Tools', 'Copyright (c) Paul McClernan'),
}


def read(rel):
    with open(os.path.join(REPO, *rel.split('/')), encoding='utf-8') as f:
        return f.read()


def words(text):
    """The words of a licence, whatever its line breaks and comment marks."""
    return ' '.join(w for w in text.split() if not re.match(r'(//+|/?\*+/?|#+)$', w))


def parts():
    """The text above the first line of dashes, and [(heading, body)]"""
    chunks = read(FILE).split('\n\n' + SEPARATOR + '\n\n')
    return chunks[0], [tuple(c.split('\n', 1)) for c in chunks[1:]]


def part(name):
    """The words of the one part whose heading starts with name"""
    found = [body for heading, body in parts()[1] if heading.startswith(name)]
    if len(found) != 1:
        raise AssertionError('%d parts of %s start with %r' % (len(found), FILE, name))
    return words(found[0])


def rows(section):
    """The first cells of the table under a heading of THIRD-PARTY-NOTICES.md"""
    text = read('THIRD-PARTY-NOTICES.md')
    m = re.search(r'(?m)^##+ %s\n' % re.escape(section), text)
    body = re.split(r'(?m)^##+ ', text[m.end():])[0]
    table = re.search(r'(?m)^\| (?:Component) \|.*\n\| --- \|.*\n((?:\|.*\n)+)', body)
    return [line.split(' | ')[0].strip('| ') for line in table.group(1).splitlines()]


class TheFile(unittest.TestCase):

    def test_the_list_at_the_top_is_the_parts(self):
        intro, found = parts()
        listed = [l[2:] for l in intro.split('\n') if l.startswith('  ')]
        self.assertGreater(len(listed), 50)
        self.assertEqual(listed, [heading for heading, _ in found])
        self.assertEqual(len(listed), len(set(listed)))

    def test_no_character_or_name_was_lost(self):
        # The inherited file had a broken copyright sign in FreeType's
        # licence, and zlib's with "<''copyright holders''>" for its authors
        text = read(FILE)
        self.assertNotIn('\ufffd', text)
        self.assertNotIn("<''", text)
        self.assertNotIn('\r', text)

    def test_it_points_the_right_way(self):
        # "given in full above", "under "OpenSSL License" below"
        found = parts()[1]
        headings = [h for h, _ in found]
        lgpl = headings.index('GNU Lesser General Public License, version 2.1')
        count = 0
        for i, (heading, body) in enumerate(found):
            body = words(body)
            for m in re.finditer(r'under "([^"]+)" (above|below)', body):
                at = [j for j, h in enumerate(headings) if h.startswith(m.group(1))]
                self.assertEqual(len(at), 1, (heading, m.group(1)))
                self.assertEqual(m.group(2), 'above' if at[0] < i else 'below', heading)
                count += 1
            for m in re.finditer(r'given in full (above|below)', body):
                self.assertEqual(m.group(1), 'above' if lgpl < i else 'below', heading)
                count += 1
        self.assertGreater(count, 8)


class TheTexts(unittest.TestCase):

    def test_the_licence_files_of_the_tree_are_in_it(self):
        for rel, name, *cut in TEXTS:
            with self.subTest(rel):
                text = read(rel)
                if cut:
                    start = text.index(cut[0])
                    end = len(text) if cut[1] is None else text.index(cut[1], start) + len(cut[1])
                    text = text[start:end]
                self.assertIn(words(text), part(name))

    def test_the_versions_are_the_pinned_ones(self):
        headings = [h for h, _ in parts()[1]]
        for name, heading in (('openssl', 'OpenSSL License (OpenSSL %s: '), ('curl', 'curl License (curl %s)'),
                              ('icu', 'ICU License (ICU %s)')):
            heading %= read('prebuilt/versions/' + name).strip()
            self.assertTrue(any(h.startswith(heading) for h in headings), heading)
        cairo = re.findall(r'(?m)^#define CAIRO_VERSION_(?:MAJOR|MINOR|MICRO) (\d+)$',
                           read('thirdparty/libcairo/include/cairo-version.h'))
        pixman = re.search(r'(?m)^#define PIXMAN_VERSION_STRING "([\d.]+)"$',
                           read('thirdparty/libcairo/pixman/pixman-version.h')).group(1)
        self.assertIn('cairo License (cairo %s, with pixman %s)' % ('.'.join(cairo), pixman), headings)
        version = dict(re.findall(r'(?m)^#define CHROME_VERSION_(\w+) (\d+)$',
                                  read('thirdparty/libcef/include/cef_version.h')))
        chromium = '%(MAJOR)s.%(MINOR)s.%(BUILD)s.%(PATCH)s' % version
        self.assertIn('(Chromium %s)' % chromium, part('Chromium License'))
        self.assertIn('(tag %s)' % chromium, part('Chromium License'))

    def test_the_extensions_that_others_wrote(self):
        for folder, (name, holder) in EXTENSIONS.items():
            with self.subTest(folder):
                self.assertTrue(os.path.isdir(os.path.join(REPO, 'ide', 'Extensions', folder)))
                text = part(name)
                self.assertIn(folder, text)
                self.assertIn(holder, text)
                self.assertIn('The above copyright notice and this permission notice shall be included', text)
                row = [line for line in read('THIRD-PARTY-NOTICES.md').split('\n')
                       if line.startswith('| `%s`' % folder)]
                self.assertEqual(len(row), 1)
                self.assertRegex(row[0].split(' | ')[-1], r'^MIT\b')

    def test_the_apache_license_is_there_once_in_full(self):
        # Several parts are under it and point to OpenSSL's copy
        text = part('OpenSSL')
        self.assertIn('Apache License Version 2.0, January 2004', text)
        self.assertIn('END OF TERMS AND CONDITIONS', text)

    def test_the_lgpl_parts_say_where_their_source_is(self):
        for name in ('cairo', 'MariaDB Connector/C'):
            self.assertRegex(part(name), r'[Ii]ts source(?:, with [^,]+,)? is in thirdparty/lib', name)
        for name in ('AppImage runtime', 'Chromium License'):
            self.assertRegex(part(name), r'source.* at https://', name)

    def test_no_library_is_under_version_2_of_the_gpl_alone(self):
        # Version 3, the engine's, cannot be put together with it
        self.assertRegex('GNU Library General Public License as published by the Free Software Foundation; '
                         'version 2 of the License.', VERSION_2_ALONE)
        found = []
        for at, _, files in os.walk(os.path.join(REPO, 'thirdparty')):
            for f in files:
                if not f.endswith(('.c', '.cc', '.cpp', '.cxx', '.h', '.hpp', '.inc', '.m', '.mm')):
                    continue
                with open(os.path.join(at, f), encoding='latin-1') as source:
                    if VERSION_2_ALONE.search(words(source.read(8000))):
                        found.append(os.path.relpath(os.path.join(at, f), REPO).replace(os.sep, '/'))
        self.assertEqual(found, [])

    def test_every_library_in_the_notices_has_a_part(self):
        for section, known in PARTS.items():
            found = rows(section)
            self.assertTrue(found, section)
            for row in found:
                with self.subTest(section=section, row=row):
                    names = [n for n in known if row == n or row.startswith((n + ' ', n + ',')) or
                             (n.endswith(('CEF', 'RHash')) and row.startswith(n))]
                    self.assertTrue(names, '%r of THIRD-PARTY-NOTICES.md has no part of %s here: add its '
                                    'licence text to that file, and the part to this list' % (row, FILE))
                    name = known[max(names, key=len)]
                    if name:
                        part(name)
            for n in known:
                self.assertTrue([r for r in found if r.startswith(n)], '%r is no longer in the notices' % n)


class TheArchives(unittest.TestCase):
    """The binaries and symbols archives, written from a small stage and
    build output, have every licence file at the top."""

    # platform: (a program and its debug symbols in the build output)
    BUILDS = {
        'win-x86_64': ('LiveCode-Community.exe', 'LiveCode-Community.pdb'),
        'linux-x86_64': ('LiveCode-Community', 'LiveCode-Community.dbg'),
        'mac-universal': ('LiveCode-Community.app/Contents/MacOS/LiveCode-Community',
                          'LiveCode-Community.app.dSYM/Contents/Resources/DWARF/LiveCode-Community'),
    }

    def setUp(self):
        self.tmp = tempfile.mkdtemp(prefix='oxt-licences-test-')
        self.addCleanup(shutil.rmtree, self.tmp, ignore_errors=True)

    def write(self, path, data):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)

    def archives(self, platform):
        """{kind: {name in the archive: its bytes}} of a build of platform"""
        p = package.PLATFORMS[platform]
        root = 'OXT-Beyond-9.9.9'
        stage = os.path.join(self.tmp, platform, root)
        self.write(os.path.join(stage, *p.engine_executable.split('/')), b'engine')
        for name in package.ALL_LICENCE_FILES:
            self.write(os.path.join(stage, *(p.tools + name).split('/')), b'text of ' + name.encode())
        build = os.path.join(self.tmp, platform, 'bin')
        for rel in self.BUILDS[platform]:
            self.write(os.path.join(build, *rel.split('/')), rel.encode())
        out = os.path.join(self.tmp, platform, 'dist')
        log = io.StringIO()
        with contextlib.redirect_stdout(log), contextlib.redirect_stderr(log):
            rc = package_dist.main(['--platform', platform, '--stage', stage, '--bin', build, '--out', out,
                                    '--xz-preset', '0', '--zip-level', '1'])
        self.assertEqual(rc, 0, log.getvalue())
        names = package_dist.archive_names(p, root)
        found = {}
        for kind in ('binaries', 'symbols'):
            path = os.path.join(out, names[kind])
            if path.endswith('.zip'):
                with zipfile.ZipFile(path) as z:
                    found[kind] = {n: z.read(n) for n in z.namelist() if not n.endswith('/')}
            else:
                with tarfile.open(path) as t:
                    found[kind] = {m.name: t.extractfile(m).read() for m in t.getmembers() if m.isfile()}
        return found

    def test_the_five_files(self):
        self.assertEqual(package.ALL_LICENCE_FILES, ('LICENSE', 'LICENSE-EXCEPTION.md', 'ADDITIONAL-TERMS.md',
                                                     'THIRD-PARTY-NOTICES.md', os.path.basename(FILE)))
        for name in package.LICENCE_FILES:
            self.assertTrue(os.path.isfile(os.path.join(REPO, name)), name)

    def check(self, platform):
        found = self.archives(platform)
        for kind, entries in found.items():
            for name in package.ALL_LICENCE_FILES:
                self.assertEqual(entries.get(name), b'text of ' + name.encode(), (platform, kind, name))
            # and one thing more: the program, or its debug symbols
            self.assertEqual(len(entries), len(package.ALL_LICENCE_FILES) + 1, (platform, kind))

    def test_windows(self):
        self.check('win-x86_64')

    @unittest.skipIf(os.name == 'nt', 'package_dist.py writes these archives on Linux or macOS only')
    def test_linux_and_macos(self):
        for platform in ('linux-x86_64', 'mac-universal'):
            problem = package.unix_tree_problem(self.tmp, package.PLATFORMS[platform].case_sensitive)
            if problem:
                self.skipTest('the file system of the temporary folder %s' % problem)
            self.check(platform)

    def test_the_windows_script_packs_the_same_files(self):
        # tools/ci/package-windows.ps1 writes the release's Windows zips
        text = read('tools/ci/package-windows.ps1')
        listed = re.search(r"(?s)\$LicenseFiles = @\((.*?)\)\n", text).group(1)
        self.assertEqual(tuple(re.findall(r"'([^']+)'", listed)), package.ALL_LICENCE_FILES)
        for kind in ('bin', 'sym'):
            self.assertIn('foreach ($e in $licenseEntries) { $%sZipEntries.Add($e) }' % kind, text)
            self.assertIn('Write-Zip $%sPath $%sZipEntries @()' % (kind, kind), text)


if __name__ == '__main__':
    unittest.main()
