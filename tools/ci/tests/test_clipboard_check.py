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

"""tools/ci/clipboard_check.py: how it reads what the engine says. The rest of
it runs with a real engine, in build-linux.yml.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import clipboard_check as cc  # noqa: E402


class EngineLinesTest(unittest.TestCase):
    def test_what_the_engine_says(self):
        with tempfile.TemporaryDirectory() as work:
            self.assertEqual(cc.engine_lines(work), [])
            with open(cc.engine_log(work), 'w', encoding='utf-8') as f:
                f.write('SET true\n\nWAITING\n')
            self.assertEqual(cc.engine_lines(work), ['SET true', 'WAITING'])

    def test_a_log_that_goes_while_it_is_looked_for(self):
        # (one thread waits for a line in the log, and the other one, which
        # runs the engine, takes the log of the run before away)
        with tempfile.TemporaryDirectory() as work, mock.patch.object(cc.os.path, 'exists', return_value=True):
            self.assertEqual(cc.engine_lines(work), [])


if __name__ == '__main__':
    unittest.main()
