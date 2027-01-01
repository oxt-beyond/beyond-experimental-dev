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

"""tools/ci/lay_ide.py, which puts a checkout's IDE into an installed
release, and the workflow that photographs it (ui-tour.yml, "ide"): a small
release and a small checkout, laid one over the other.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import sys
import tempfile
import unittest

import yaml

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import lay_ide  # noqa: E402
import package  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
# (what a stack is does not matter here: bytes that are not text)
STACK = b'REVO8100\r\n\x00\x01\r\n'


def write(root, name, data):
    path = os.path.join(root, *name.split('/'))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)
    return path


def read(root, name):
    with open(os.path.join(root, *name.split('/')), 'rb') as f:
        return f.read()


class TheIDEOfACheckout(unittest.TestCase):

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.checkout = os.path.join(temp.name, 'checkout')
        self.release = os.path.join(temp.name, 'release')
        self.env = os.path.join(temp.name, 'env')
        for name, data in (
                ('ide/Toolset/home.livecodescript', b'script "home"\r\n-- new\r\n'),
                ('ide/Toolset/palettes/tools/revtools.livecodescript', b'script "tools"\r\n'),
                ('ide/Toolset/palettes/new/new.livecodescript', b'script "new"\n'),
                ('ide/Toolset/palettes/revsearch.rev', STACK + b'new'),
                ('ide-support/revsaveasstandalone.livecodescript', b'script "revSaveAsStandalone"\n-- new\n'),
                ('ide/Documentation/html_viewer/api.html.template', b'<head>new</head>\r\n'),
                ('ide/Documentation/html_viewer/css/new.css', b'a { color: red; }\n'),
                ('ide/Documentation/html_viewer/resources/data/api/oxt_dictionary.oxtstack', STACK + b'new'),
                ('ide/Documentation/specs/notes.md', b'not installed\n'),
                ('engine/src/dispatch.cpp', b'// not the IDE\n')):
            write(self.checkout, name, data)

    def lay(self, platform='linux-x86_64'):
        """The release's folder of tools, and what the program said and
        answered."""
        p = package.PLATFORMS[platform]
        tools = os.path.join(self.release, *p.tools.rstrip('/').split('/')) if p.tools else self.release
        self.same = write(tools, 'Toolset/palettes/tools/revtools.livecodescript', b'script "tools"\n')
        write(tools, 'Toolset/home.livecodescript', b'script "home"\n-- old\n')
        write(tools, 'Toolset/palettes/revsearch.rev', STACK + b'old')
        write(tools, 'Toolset/libraries/revsaveasstandalone.livecodescript', b'script "revSaveAsStandalone"\n')
        write(tools, 'Toolset/palettes/gone.livecodescript', b'script "gone"\n')
        write(tools, 'Extensions/com.livecode.widget.browser/module.lcm', b'built')
        write(tools, 'Documentation/html_viewer/api.html.template', b'<head>old</head>\n')
        write(tools, 'Documentation/html_viewer/resources/data/api/oxt_dictionary.oxtstack', STACK + b'old')
        os.utime(self.same, (1000, 1000))
        said, wrong = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(wrong):
            code = lay_ide.main(['--install', self.release, '--ide', self.checkout, '--platform', platform,
                                 '--github-env', self.env])
        return tools, said.getvalue(), wrong.getvalue(), code

    def test_its_files_are_there(self):
        tools, said, wrong, code = self.lay()
        self.assertEqual((code, wrong), (0, ''))
        # with the line ends of a package, but for what is not text
        self.assertEqual(read(tools, 'Toolset/home.livecodescript'), b'script "home"\n-- new\n')
        self.assertEqual(read(tools, 'Toolset/palettes/revsearch.rev'), STACK + b'new')
        self.assertEqual(read(tools, 'Toolset/palettes/new/new.livecodescript'), b'script "new"\n')
        self.assertEqual(read(tools, 'Toolset/libraries/revsaveasstandalone.livecodescript'),
                         b'script "revSaveAsStandalone"\n-- new\n')
        # (the Dictionary's pages are the IDE's too)
        self.assertEqual(read(tools, 'Documentation/html_viewer/api.html.template'), b'<head>new</head>\n')
        self.assertEqual(read(tools, 'Documentation/html_viewer/css/new.css'), b'a { color: red; }\n')
        self.assertIn("6 of the IDE's 7 files", said)

    def test_the_rest_is_the_releases(self):
        tools, said, _, _ = self.lay()
        self.assertEqual(read(tools, 'Extensions/com.livecode.widget.browser/module.lcm'), b'built')
        self.assertEqual(read(tools, 'Toolset/palettes/gone.livecodescript'), b'script "gone"\n')
        self.assertEqual(read(tools, 'Documentation/html_viewer/resources/data/api/oxt_dictionary.oxtstack'),
                         STACK + b'old')
        self.assertFalse(os.path.exists(os.path.join(tools, 'Documentation', 'specs')))
        # (the same but for its line ends in the checkout: not written)
        self.assertEqual(os.stat(self.same).st_mtime, 1000)
        self.assertNotIn('revtools', said)
        self.assertFalse(os.path.exists(os.path.join(self.release, 'engine')))

    def test_a_linked_file_is_not_written_through(self):
        other = os.path.join(self.release + '-other')
        tools, _, _, _ = self.lay()
        os.makedirs(other)
        path = os.path.join(tools, 'Toolset', 'home.livecodescript')
        os.link(path, os.path.join(other, 'home'))
        write(self.checkout, 'ide/Toolset/home.livecodescript', b'script "home"\n-- newer\n')
        self.assertEqual(lay_ide.lay(self.checkout, tools)[1], ['Toolset/home.livecodescript'])
        self.assertEqual(read(tools, 'Toolset/home.livecodescript'), b'script "home"\n-- newer\n')
        self.assertEqual(read(other, 'home'), b'script "home"\n-- new\n')

    def test_where_each_system_has_them(self):
        for platform in ('win-x86_64', 'mac-universal', 'linux-arm64'):
            with self.subTest(platform=platform):
                self.release = os.path.join(os.path.dirname(self.release), platform)
                tools, _, wrong, code = self.lay(platform)
                self.assertEqual((code, wrong), (0, ''))
                self.assertIn(b'-- new', read(tools, 'Toolset/home.livecodescript'))
        with open(self.env, encoding='utf-8') as f:
            last = f.read().splitlines()[-1]
        # the option that the tours take, with the folder to run
        self.assertEqual(last, 'LAYOUT=--install=' + self.release)

    def test_what_is_not_a_checkout_or_not_a_release(self):
        for name in ('checkout', 'release'):
            with self.subTest(name=name):
                said, wrong = io.StringIO(), io.StringIO()
                empty = tempfile.mkdtemp(dir=os.path.dirname(self.checkout))
                os.makedirs(self.release, exist_ok=True)
                with contextlib.redirect_stdout(said), contextlib.redirect_stderr(wrong):
                    code = lay_ide.main(['--install', self.release, '--platform', 'linux-x86_64',
                                         '--ide', empty if name == 'checkout' else self.checkout])
                self.assertEqual(code, 1)
                self.assertIn('Toolset', wrong.getvalue())


class TheWorkflow(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        with open(os.path.join(ROOT, '.github', 'workflows', 'ui-tour.yml'), encoding='utf-8') as f:
            cls.workflow = yaml.safe_load(f)
        cls.steps = {x.get('name'): x for x in cls.workflow['jobs']['tour']['steps']}
        cls.names = list(cls.steps)

    def test_only_when_it_is_asked_for(self):
        asked = self.workflow[True]['workflow_dispatch']['inputs']['ide']
        self.assertEqual((asked['type'], asked['default']), ('string', ''))
        for name in ('Check out the other IDE', "Lay it over the release's"):
            self.assertEqual(self.steps[name]['if'], "${{ inputs.ide != '' && matrix.runner != 'web' }}")
        # (the release as it is and with the change, side by side)
        self.assertIn('-${{ inputs.ide }}-', self.workflow['concurrency']['group'])

    def test_the_checkout_beside_this_one(self):
        step = self.steps['Check out the other IDE']['with']
        # (in a folder of its own, so that the tools stay this checkout's)
        self.assertEqual((step['path'], step['ref'], step['persist-credentials']),
                         ('other-ide', '${{ inputs.ide }}', False))
        # (what lay_ide.py reads of it, and no more: other folders have names
        # that are too long for Windows there)
        self.assertEqual(step['sparse-checkout'].split(), ['ide', 'ide-support'])
        step = self.steps["Lay it over the release's"]
        self.assertIn('tools/ci/lay_ide.py ${LAYOUT:---package=$PACKAGE}', step['run'])
        self.assertIn('--ide other-ide', step['run'])
        self.assertIn('--github-env "$GITHUB_ENV"', step['run'])
        # what a person typed is not put into the script's text
        self.assertNotIn('inputs.', step['run'])

    def test_a_release_of_either_repository(self):
        run = self.steps['Download the release']['run']
        self.assertRegex(run, r'gh release download "\$TAG" --repo "\$REPO" [^\n]* \|\|\n'
                              r' *gh release download "\$TAG" --repo SethMorrowSoftware/OpenXTalk-Beyond ')

    def test_before_the_pictures_and_after_the_package(self):
        where = [self.names.index(x) for x in (
            'Download the release', 'Extract the app', 'Check out the other IDE', "Lay it over the release's",
            'IDE screenshots, light', 'The added IDE screenshots')]
        self.assertEqual(where, sorted(where))

    def test_no_build_starts_for_it(self):
        for name in ('build-linux.yml', 'build-windows.yml', 'build-macos.yml'):
            with self.subTest(workflow=name), \
                    open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
                self.assertIn("      - 'tools/ci/lay_ide.py'\n", f.read())


if __name__ == '__main__':
    unittest.main()
