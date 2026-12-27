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

"""tools/ci/window_shape_check.py: what it says of a run that went well, of
one that ended the engine and of one that drew the window wrong, and that
the Linux build runs it. Also the engine's fix the check was written for:
the bitmap of a piece of a window is cleared by the piece's own edges.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import unittest

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'ci'))

import window_shape_check as wsc  # noqa: E402


def read(*path):
    with open(os.path.join(ROOT, *path), encoding='utf-8') as f:
        return f.read()


GOOD = [['MOVED', '42'],
        ['PIXEL', 'in the picture', 'stack', '0,255,0'],
        ['PIXEL', 'at its corner', 'stack', '0,255,0'],
        ['PIXEL', 'where it is clear', 'clear', '0,0,0'],
        ['PIXEL', 'right of it', 'clear', '0,0,0'],
        ['PIXEL', 'below it', 'clear', '0,0,0'],
        ['PIXEL', 'right and below', 'clear', '0,0,0'],
        ['DONE']]


class Judging(unittest.TestCase):
    def test_a_good_run(self):
        self.assertEqual(wsc.judge(GOOD, 0), [])

    def test_the_engine_ended_by_its_own_memory_check(self):
        faults = wsc.judge([], -6)
        self.assertIn('the engine ended with exit status -6', faults)
        self.assertIn('the engine did not get through the moves', faults)

    def test_the_engine_stopped_after_too_long(self):
        self.assertIn('the engine did not finish', wsc.judge(GOOD, None))

    def test_the_stack_seen_where_the_picture_is_not(self):
        lines = [list(fields) for fields in GOOD]
        lines[4][3] = '0,255,0'
        self.assertEqual(wsc.judge(lines, 0), ['right of it: 0,255,0, which is the stack\'s colour'])

    def test_the_stack_not_seen_where_the_picture_is(self):
        lines = [list(fields) for fields in GOOD]
        lines[1][3] = '0,0,0'
        self.assertEqual(wsc.judge(lines, 0), ['in the picture: 0,0,0, which is not the stack\'s colour'])

    def test_a_script_error_and_a_run_cut_short(self):
        self.assertEqual(wsc.judge(GOOD[:3] + [['ERROR', '1,2,3']], 3),
                         ['the engine ended with exit status 3', 'the script: 1,2,3'])
        self.assertEqual(wsc.judge(GOOD[:3], 0), ['the script did not look at every pixel'])


class InPlace(unittest.TestCase):
    def test_the_script_looks_at_as_many_pixels(self):
        text = read('tools', 'ci', 'window-shape-check.livecodescript')
        self.assertEqual(len(re.findall(r',\d+,\d+,(?:stack|clear)"', text)), wsc.PIXELS)
        self.assertIn('"0,255,0"', text)

    def test_the_linux_build_runs_it(self):
        self.assertIn('tools/ci/window_shape_check.py --engine', read('.github', 'workflows', 'build-linux.yml'))

    def test_the_engine_counts_from_the_piece_it_draws(self):
        # (engine/test/test_stack_surface.cpp looks at the pixels, also beside the shape)
        self.assertIn('MCGRasterApplyAlpha(m_raster, t_mask, MCGIntegerPointMake(-m_area . origin . x, -m_area . origin . y));',
                      read('engine', 'src', 'stack-surface.cpp'))


if __name__ == '__main__':
    unittest.main()
