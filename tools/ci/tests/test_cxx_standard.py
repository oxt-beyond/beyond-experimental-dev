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

"""The engine is C++17 on every platform, and only the browser's CEF code is
anything else.

One standard, so that a line of the engine means the same to every compiler.
Before C++17 the order in which the two sides of an assignment were worked
out was the compiler's own; a file that one platform still compiles as an
older C++ would bring that back, in the code that all of them share. And ICU's
headers, which libFoundation, its tests and HarfBuzz include, need C++17.

Each platform's settings name the standard once (config/), and gyp has the
last word on what a target gets: a web or an Android build merges its
settings after the target's own, a condition can bring in a flag, and the
Windows compiler takes one more option without a word. So the second half
runs gyp for each platform and reads what every target that compiles C++ is
given, in all three configurations.

  python3 -m unittest discover -s tools/ci/tests
"""

import ast
import os
import re
import subprocess
import sys
import unittest
import warnings

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
import engine_map  # noqa: E402

# CEF's headers need C++20 (and on Linux another compiler than the rest:
# tools/cxx_by_std.sh). On Windows the engine's part of it is a library of its
# own (libbrowser/src/libbrowser_cef_dll.h), and on Linux it is in libbrowser.
CEF_EVERYWHERE = {
    'libbrowser/libbrowser.gyp:libbrowser-cefprocess',
    'revbrowser/revbrowser.gyp:external-revbrowser',
    'revbrowser/revbrowser.gyp:revbrowser-cefprocess',
    'thirdparty/libcef/libcef.gyp:libcef_library_wrapper',
}
CEF_ON_WINDOWS = CEF_EVERYWHERE | {'libbrowser/libbrowser.gyp:libbrowser-cef'}
CEF_ON_LINUX = CEF_EVERYWHERE | {'libbrowser/libbrowser.gyp:libbrowser'}


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8') as f:
        return f.read()


def gyp(path):
    # (gyp's escapes, such as '\.', are Python 2's)
    with warnings.catch_warnings():
        warnings.simplefilter('ignore', SyntaxWarning)
        return ast.literal_eval(read(*path.split('/')))


class TheSettings(unittest.TestCase):
    """What config/ says, on any machine."""

    def test_linux_android_and_the_web(self):
        # CXX_STD is for trying another one (docs/development/build-linux.md)
        for name in ('linux', 'android', 'emscripten'):
            settings = gyp('config/%s-settings.gypi' % name)
            self.assertEqual(settings['variables']['c++_std'], '<!(echo ${CXX_STD:-c++17})', name)
            self.assertEqual([f for f in settings['cflags_cc'] if f.startswith('-std=')], ['-std=<(c++_std)'], name)

    def test_the_mac(self):
        self.assertEqual(gyp('config/mac.gypi')['xcode_settings']['CLANG_CXX_LANGUAGE_STANDARD'], 'c++17')

    def test_windows(self):
        settings = gyp('config/win32.gypi')['target_defaults']['msvs_settings']
        self.assertEqual(settings['VCCLCompilerTool']['AdditionalOptions'], ['/std:c++17'])

    def test_nothing_else_names_one_but_the_browser(self):
        out = subprocess.run(['git', 'ls-files', '-z', '--', '*.gyp', '*.gypi'], cwd=REPO,
                             stdout=subprocess.PIPE, check=True).stdout.decode('utf-8')
        named = {}
        for path in out.split('\0'):
            if not path or path.startswith('gyp/') or path in SETTINGS:
                continue
            text = re.sub(r'(?m)^\s*#.*$', '', read(*path.split('/')))
            for flag in re.findall(r'[-/]std:?=?(c\+\+\w+|gnu\+\+\w+)|(CLANG_CXX_LANGUAGE_STANDARD)', text):
                named.setdefault(path, set()).add(flag[0] or flag[1])
        # (c++17 is there to be taken out again, on Windows)
        self.assertEqual(named, dict((path, {'c++17', 'c++20'}) for path in (
            'libbrowser/libbrowser.gyp', 'revbrowser/revbrowser.gyp', 'thirdparty/libcef/libcef.gyp')))


SETTINGS = ('config/linux-settings.gypi', 'config/android-settings.gypi', 'config/emscripten-settings.gypi',
            'config/mac.gypi', 'config/win32.gypi')


@unittest.skipUnless(engine_map.UNIX, 'gyp runs Unix shell commands for some '
                     'platforms; the Linux and macOS runs make this check')
class WhatEveryTargetGets(unittest.TestCase):
    """What gyp makes of the settings, for each platform's compiler."""

    @classmethod
    def setUpClass(cls):
        cls.platforms = engine_map.compiled(generator='cxx_standard_gyp.py')

    def of(self, platform, compiler):
        """{target: {(toolset, configuration): its standards}} of a platform."""
        found = {}
        for entry in self.platforms[platform]:
            found.setdefault(entry['target'], {})[entry['toolset'], entry['configuration']] = \
                entry['standards'][compiler]
        # all of the platform, in all of its configurations
        for name in ('engine/engine.gyp:standalone', 'libfoundation/libfoundation.gyp:libFoundation',
                     'libfoundation/libfoundation.gyp:test-libFoundation', 'revdb/revdb.gyp:external-revdb',
                     'thirdparty/libskia/libskia.gyp:libskia'):
            self.assertIn(name, found, platform)
        for name, standards in found.items():
            self.assertEqual({c for _, c in standards}, {'Debug', 'Release', 'Fast'}, name)
        return found

    def hold(self, platform, compiler, cef, one, twenty):
        for name, standards in self.of(platform, compiler).items():
            for (toolset, configuration), flags in standards.items():
                self.assertEqual(flags, twenty if (name, toolset) in cef else one,
                                 '%s: %s (%s, %s)' % (platform, name, toolset, configuration))

    def test_windows(self):
        # (no second standard for the compiler to warn of, D9025)
        cef = {(name, 'target') for name in CEF_ON_WINDOWS}
        self.hold('windows', 'msvs', cef, ['/std:c++17'], ['/std:c++20'])

    def test_the_mac(self):
        # (there is no CEF on a Mac)
        self.hold('mac', 'xcode', set(), ['c++17'], [])

    def test_linux(self):
        cef = {(name, toolset) for name in CEF_ON_LINUX for toolset in ('host', 'target')}
        for platform in ('linux', 'linux-gtk3'):
            self.hold(platform, 'make', cef, ['-std=c++17'], ['-std=c++17', '-std=c++20'])

    def test_android_and_the_web(self):
        # What runs on the machine that builds is made for that machine
        # (config/arch.gypi asks uname): on Linux x86-64 that is the browser
        # with its CEF code too, on a Mac or on ARM there is no CEF
        here = os.uname()
        cef = {(name, 'host') for name in CEF_ON_LINUX
               if here.sysname == 'Linux' and here.machine == 'x86_64'}
        for platform in ('android', 'web'):
            self.hold(platform, 'make', cef, ['-std=c++17'], ['-std=c++17', '-std=c++20'])


if __name__ == '__main__':
    unittest.main()
