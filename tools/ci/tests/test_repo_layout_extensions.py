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

"""Run from a clone, the IDE loads the extensions of ide/Extensions as well
as the build's (oxtEnvironmentExtensionsPaths in
ide/Toolset/home.livecodescript). Before, it loaded only the build's
packaged_extensions, so OXTLiteFunctions was missing and the menu bar
could not find osVersion() (bwmilby, openxtalk.org p=27330). The build's
folder stays line 1, which is what oxtEnvironmentExtensionsPath() and the
standalone builder read; an installed IDE is unchanged.

The function is read from the source and RUN on a server engine when
OXT_SERVER_ENGINE names one; its shape is checked in the source either way.

  python3 -m unittest discover -s tools/ci/tests -p test_repo_layout_extensions.py
"""

import os
import re
import subprocess
import tempfile
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HOME = os.path.join(REPO, 'ide', 'Toolset', 'home.livecodescript')


def function_text():
    with open(HOME, encoding='latin-1') as f:
        text = f.read()
    m = re.search(r'^ *function oxtEnvironmentExtensionsPaths\b.*?^ *end oxtEnvironmentExtensionsPaths\b',
                  text, re.S | re.M)
    assert m, 'oxtEnvironmentExtensionsPaths not found'
    return m.group(0)


class RepoLayoutExtensionsTest(unittest.TestCase):
    def test_the_source(self):
        code = [l.strip() for l in function_text().splitlines()
                if l.strip() and not l.strip().startswith('--')]
        # installed: as before
        self.assertIn('return hookToolsPath("extensions", sToolsPath & "/Extensions")', code)
        # a clone: the build's folder first, then ide/Extensions when there is one
        first = code.index('put sBinariesPath & slash & "packaged_extensions" into tPaths')
        self.assertEqual(code[first + 1:first + 4], [
            'if there is a folder (sToolsPath & "/Extensions") then',
            'put return & sToolsPath & "/Extensions" after tPaths',
            'end if'])

    @unittest.skipUnless(os.environ.get('OXT_SERVER_ENGINE'), 'OXT_SERVER_ENGINE names a server engine')
    def test_run_on_an_engine(self):
        with tempfile.TemporaryDirectory() as tmp:
            tools = os.path.join(tmp, 'ide')
            os.makedirs(os.path.join(tools, 'Extensions'))
            bare = os.path.join(tmp, 'bare')
            os.makedirs(bare)
            script = '\n'.join([
                '<?lc',
                'local sToolsPath, sBinariesPath',
                'global gInstalled',
                'function oxtEnvironmentIsInstalled',
                '  return gInstalled',
                'end oxtEnvironmentIsInstalled',
                'function hookToolsPath pKey, pDefault',
                '  return pDefault',
                'end hookToolsPath',
                function_text(),
                'put "/bin" into sBinariesPath',
                'put "%s" into sToolsPath' % tools.replace('\\', '/'),
                'put false into gInstalled',
                'put "clone=" & oxtEnvironmentExtensionsPaths() & ";" & return',
                'put true into gInstalled',
                'put "installed=" & oxtEnvironmentExtensionsPaths() & ";" & return',
                'put false into gInstalled',
                'put "%s" into sToolsPath' % bare.replace('\\', '/'),
                'put "bare=" & oxtEnvironmentExtensionsPaths() & ";" & return',
                '?>', ''])
            path = os.path.join(tmp, 'paths.lc')
            with open(path, 'w', newline='\n') as f:
                f.write(script)
            out = subprocess.run([os.environ['OXT_SERVER_ENGINE'], path], stdout=subprocess.PIPE,
                                 stderr=subprocess.PIPE, timeout=60)
            text = out.stdout.decode('latin-1')
            self.assertIn('clone=/bin/packaged_extensions\n%s/Extensions;' % tools, text, out.stderr)
            self.assertIn('installed=%s/Extensions;' % tools, text)
            # a clone without ide/Extensions: the build's folder alone, as before
            self.assertIn('bare=/bin/packaged_extensions;', text)


if __name__ == '__main__':
    unittest.main()
