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

"""The compiler of the Windows build is chosen in one place
(config/win32.gypi), and everything that has to agree with it does.

The engine, its libraries, the externals, the browser's CEF code and the
prebuilt libraries are all made with Visual Studio 2022's compiler (v143).
The prebuilt libraries are found in folders that are named for it, and a
link cannot take static libraries made by a newer compiler than its own.
So a build that is half one version and half another does not link, or
links what an older build left behind. Held here:

- no project names a compiler of its own;
- the prebuilt folders that the projects link from, the ones that
  build-libraries-windows.ps1 makes, the ones that fetch-libraries.sh
  fetches and the ones that CI asks for are the same ones;
- the scripts, BUILDING.md and the CI find the same Visual Studio, and
  take the same versions of its compiler;
- the language standards: a newer compiler is not a newer C++. Only what
  has to be is compiled as another C++ than the compiler takes for granted.

  python3 -m unittest discover -s tools/ci/tests

What only the compiler can tell the Windows build says (build-windows.yml).
"""

import ast
import os
import re
import subprocess
import unittest

CI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = os.path.dirname(os.path.dirname(CI))

# Visual Studio 2022's C++ compiler, ATL and MFC, and the same as options of
# a newer Visual Studio, by the installer's names
VS_2022 = ('Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
           'Microsoft.VisualStudio.Component.VC.ATL',
           'Microsoft.VisualStudio.Component.VC.ATLMFC')
NEWER_VS = ('Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64',
            'Microsoft.VisualStudio.Component.VC.14.44.17.14.ATL',
            'Microsoft.VisualStudio.Component.VC.14.44.17.14.MFC')


def read(path):
    with open(os.path.join(REPO, *path.split('/')), encoding='utf-8') as f:
        return f.read()


def build_files(*extensions):
    """The build files that git has, but for gyp's own copy in gyp/ and what
    the third-party sources bring."""
    out = subprocess.run(['git', 'ls-files', '-z'] + ['*' + e for e in extensions], cwd=REPO,
                         stdout=subprocess.PIPE, check=True).stdout.decode('utf-8')
    return [p for p in out.split('\0')
            if p and not p.startswith('gyp/') and not re.match(r'thirdparty/[^/]+/.+/', p)
            and os.path.isfile(os.path.join(REPO, *p.split('/')))]


def code(path):
    """A build file's text without the lines that are only a comment."""
    comment = {'.cmd': r'\s*@?rem\b', '.bat': r'\s*@?rem\b'}.get(os.path.splitext(path)[1], r'\s*#')
    return '\n'.join(line for line in read(path).splitlines() if not re.match(comment, line, re.I))


def compiler_version():
    return re.search(r'\'msvs_compiler_version\': "(\d+)"', code('config/win32.gypi')).group(1)


def options_of_compiler(node):
    """The AdditionalOptions of every VCCLCompilerTool under node."""
    if isinstance(node, dict):
        for key, value in node.items():
            if key == 'VCCLCompilerTool':
                yield from value.get('AdditionalOptions', [])
            else:
                yield from options_of_compiler(value)
    elif isinstance(node, list):
        for value in node:
            yield from options_of_compiler(value)


class OneCompiler(unittest.TestCase):
    def test_it_is_visual_studio_2022s(self):
        self.assertEqual(compiler_version(), '143')

    def test_every_project_has_it_from_the_configuration(self):
        self.assertIn('"msbuild_toolset" : "v<(msvs_compiler_version)"', code('config/win32.gypi'))
        for path in build_files('.gyp', '.gypi'):
            if path != 'config/win32.gypi':
                self.assertNotIn('msbuild_toolset', code(path), path)
                self.assertNotIn('msvs_compiler_version', code(path), path)

    def test_no_build_file_asks_for_an_older_one(self):
        # The comments may say what was; what runs may not. (v140 is the
        # name of LiveCode's own archives of 2016 in fetch-libraries.sh)
        for path in build_files('.gyp', '.gypi', '.cmd', '.bat', '.ps1', '.sh', '.yml', '.py'):
            if path.startswith('tools/ci/tests/'):
                continue
            self.assertNotRegex(code(path), r'\bv141|\bv142|14\.16|VC\.v141', path)


class PrebuiltLibraries(unittest.TestCase):
    def test_the_projects_link_the_ones_of_the_compiler(self):
        named = {}
        for path in build_files('.gyp', '.gypi'):
            text = code(path)
            # the project's own toolset: the folder of a project that had
            # another would not be there
            self.assertNotIn('$(PlatformToolset)', text, path)
            for version in re.findall(r'win32-v(\d+)_static', text):
                named.setdefault(version, set()).add(path)
        self.assertEqual(list(named), [compiler_version()], named)
        self.assertGreater(len(named[compiler_version()]), 5)

    def test_the_script_makes_them(self):
        self.assertIn('$Triple = "$Arch-win32-v%s_static_$Mode"' % compiler_version(),
                      code('prebuilt/build-libraries-windows.ps1'))

    def test_the_build_fetches_them(self):
        self.assertIn('SUBPLATFORMS_win32=(v%s_static_release)' % compiler_version(),
                      code('prebuilt/fetch-libraries.sh'))

    def test_every_job_of_the_build_asks_for_them(self):
        text = code('.github/workflows/build-windows.yml')
        asked = re.findall(r'PREBUILT_WIN32_SUBPLATFORMS: (\S+)', text)
        self.assertEqual(asked, ['v%s_static_release' % compiler_version()] * 2)
        # and the libraries of another compiler are never taken from the cache
        keys = re.findall(r'\$key = "(prebuilt-win32-[^$]+)', text)
        self.assertEqual(sorted(keys), ['prebuilt-win32-%s-v%s_static_release-' % (arch, compiler_version())
                                        for arch in ('x86', 'x86_64')])


class VisualStudio(unittest.TestCase):
    def queries(self, path):
        """What a script asks vswhere for, in order: (versions, component)."""
        return [(re.sub(r'[\'^]', '', m.group(1) or ''), m.group(2)) for m in
                re.finditer(r'-products \*(?: -version (\S+))? -requires (Microsoft\.\S+)', code(path))]

    def test_visual_studio_2022_first_then_its_compiler_in_a_newer_one(self):
        first = [('[17.0,18.0)', VS_2022[0]), ('', NEWER_VS[0])]
        self.assertEqual(self.queries('make.cmd')[:2], first)
        self.assertEqual(self.queries('prebuilt/build-libraries-windows.ps1'), first)

    def test_the_script_that_checks_it_knows_both(self):
        text = code('tools/ci/install-vs-components.ps1')
        for name in VS_2022 + NEWER_VS:
            self.assertIn("'%s'" % name, text)

    def test_building_md_names_the_components(self):
        text = read('BUILDING.md')
        for name in VS_2022:
            # in the table, and in the commands for a new install and for
            # one that is there
            self.assertIn('| `%s` |' % name, text)
            self.assertEqual(text.count('--add %s ^' % name), 2, name)
        for name in NEWER_VS:
            self.assertIn('`%s`' % name, text)

    def test_the_versions_taken_are_visual_studio_2022s(self):
        # Visual Studio 2017's (14.16), 2019's (14.2x) and 2026's (14.5x)
        # are in the same folder when they are installed
        found = 0
        for path in ('prebuilt/build-libraries-windows.ps1', 'tools/ci/install-vs-components.ps1'):
            for pattern in re.findall(r"\$_\.Name -match '(\^14[^']+)'", code(path)):
                found += 1
                for version in ('14.30.30705', '14.38.33130', '14.44.35207'):
                    self.assertRegex(version, pattern, path)
                for version in ('14.16.27023', '14.29.30133', '14.50.35717', '14.44', 'x14.44.35207'):
                    self.assertNotRegex(version, pattern, path)
        self.assertEqual(found, 2)


class LanguageStandard(unittest.TestCase):
    def test_only_these_name_one(self):
        # The rest is what the compiler takes for granted, C++14, as it was
        # with Visual Studio 2017's
        named = {}
        for path in build_files('.gyp', '.gypi'):
            for option in options_of_compiler(ast.literal_eval(read(path))):
                if option.startswith(('/std:', '-std:')):
                    named.setdefault(path, set()).add(option)
        self.assertEqual(named, {
            'config/cpptest.gypi': {'/std:<(module_test_cxx_standard)'},
            'libbrowser/libbrowser.gyp': {'/std:c++20'},
            'libfoundation/libfoundation.gyp': {'/std:c++17'},
            'revbrowser/revbrowser.gyp': {'/std:c++20'},
            'thirdparty/libcef/libcef.gyp': {'/std:c++20'},
        })


if __name__ == '__main__':
    unittest.main()
