# Copyright (C) 2027 OXT-Beyond contributors.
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

"""The OpenSSL that prebuilt/build-libraries-windows.ps1 builds has its
folder for settings and certificates under "Program Files", as other
programs do, and the server check looks for the same one in the engine.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, '..', '..', '..', 'prebuilt', 'build-libraries-windows.ps1')
sys.path.insert(0, os.path.join(HERE, '..'))
import server_check  # noqa: E402


class OpenSSLOnWindows(unittest.TestCase):
    def test_its_folder_is_one_of_the_computer_that_it_runs_on(self):
        with open(SCRIPT, encoding='utf-8') as f:
            folders = re.findall(r"--openssldir=([^'\"]*)", f.read())
        self.assertEqual(folders, ['C:\\Program Files\\Common Files\\OXT-Beyond\\SSL'])
        self.assertEqual(server_check.OPENSSL_FOLDER.decode(), folders[0])


if __name__ == '__main__':
    unittest.main()
