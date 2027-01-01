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

"""A Mac check box's and radio button's label level with its box (micmac,
openxtalk.org p=27436).

The engine lifts a Mac button's label 2 pixels above its centre, for a push
button's bezel; a check box's or radio button's box, which AppKit draws in
the middle of the button, keeps its label level now. These tests read the
source, so every platform's checks hold the rule, and they hold the Mac
check (tools/ci/check_box_label_check.py) to what it decides, with rows
measured from 0.2.8 on macOS 26 (the label 2 to 3 pixels high) and the
same rows 2 pixels lower.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import sys
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, os.path.join(REPO, 'tools', 'ci'))

import check_box_label_check as check  # noqa: E402


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


class TheLabelIsLevelWithItsBox(unittest.TestCase):

    def setUp(self):
        self.src = read('engine', 'src', 'buttondraw.cpp')

    def test_lift_is_two_pixels_except_beside_a_native_box(self):
        # on a Mac: Windows and Linux have no lift
        helper = self.src[self.src.index('static coord_t OXTButtonLabelLift('):]
        helper = helper[:helper.index('\n}\n')]
        self.assertTrue(helper.endswith('#if defined(_MACOSX)\n\treturn p_beside_native_box ? 0 : 2;\n'
                                        '#else\n\treturn 0;\n#endif'), helper)

    def test_only_a_check_box_or_radio_button_with_its_box_is_level(self):
        self.assertIn('OXTButtonLabelLift(d.indicator && !(flags & F_SHOW_ICON) '
                      '&& !(flags & F_AUTO_ARM) && IsMacLFAM())', self.src)

    def test_both_label_layouts_use_the_lift(self):
        # One line and several lines: the same lift, nothing else changed
        self.assertIn('n.sy = floorf(d.centery + (n.ascent-n.descent)/2 + 0.5f) - t_lift;', self.src)
        self.assertIn('n.sy = d.centery - (n.count * n.height / 2) + fleading/2 + n.ascent - t_lift;', self.src)
        self.assertEqual(self.src.count('(n.ascent-n.descent)/2 + 0.5f)'), 1)


# Rows measured from 0.2.8 on macOS 26 (box, label), 23 pixels high
OLD = {
    'b10_checkbox_23_false': ((5, 18), (5, 12)),
    'b13_checkbox_23_false': ((5, 18), (4, 13)),
    'b13_radioButton_18_false': ((2, 15), (2, 11)),
    'b16_radioButton_23_false': ((5, 18), (2, 15)),
    'b16_checkbox_18_true': ((2, 15), (0, 13)),
}


def text(rows, shift=0, done=True):
    lines = ['INFO version=test']
    for name, (box, label) in rows.items():
        lines.append('BTN %s height=23 box=%d,%d label=%d,%d cols=#..#' %
                     (name, box[0], box[1], label[0] + shift, label[1] + shift))
    lines.append('BTN b13_standard_23_false height=23 box= label= cols=####')
    if done:
        lines.append('DONE')
    return '\n'.join(lines) + '\n'


# The same buttons drawn by the fixed engine (macOS 15, arm64, the Mac
# build of #710): the widest are 1.5 pixels apart, from whole-pixel rows
NEW = {
    'b10_checkbox_23_false': ((5, 18), (7, 14)),
    'b11_checkbox_23_false': ((5, 18), (6, 14)),
    'b14_radioButton_23_false': ((5, 18), (5, 15)),
    'b16_radioButton_18_false': ((2, 15), (2, 15)),
    'b18_checkbox_23_false': ((5, 18), (4, 18)),
}


class TheMacCheck(unittest.TestCase):

    def test_the_fixed_engines_labels_pass(self):
        self.assertEqual(check.judge(text(NEW)), [])

    def test_the_old_labels_fail(self):
        failures = check.judge(text(OLD))
        self.assertEqual(len(failures), len(OLD), failures)
        self.assertTrue(all('above the box' in f for f in failures))

    def test_level_labels_pass(self):
        self.assertEqual(check.judge(text(OLD, shift=2)), [])

    def test_a_push_button_is_not_checked(self):
        self.assertEqual(check.judge(text({}, done=True)), ['no check box or radio button was measured'])

    def test_a_run_that_did_not_finish_fails(self):
        self.assertIn('the script did not finish', check.judge(text(OLD, shift=2, done=False)))

    def test_a_check_box_with_nothing_found_fails(self):
        t = text(OLD, shift=2).replace('box=5,18 label=7,14', 'box= label=')
        self.assertTrue(any('no box or no label' in f for f in check.judge(t)))

    def test_a_script_error_fails(self):
        self.assertTrue(check.judge('ERROR 1,2,3\nDONE\n'))


if __name__ == '__main__':
    unittest.main()
