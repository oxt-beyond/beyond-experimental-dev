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

"""A Mac button's snapshot in the dark appearance (queued for 0.2.8 in the
0.2.7 release post; the IDE tour's background-default step).

engine/src/mac-theme-draw.mm draws a push button (and a checkbox, radio
button, option menu, combo box) by drawing an AppKit control's cell into an
image with no view (a combo box since macOS 26 with its control as the view, see
below). Such a cell draws in the CURRENT DRAWING appearance, not the one set on
its control. Inside a window's drawing that is the window's, so
the screen was right; outside one, as for `import snapshot from button`,
0.2.7 drew in the light appearance in the dark: an opaque white face under
the dark appearance's light label (seen on macOS 15: 255,255,255 at alpha
255; AppKit asked for the dark appearance draws white at alpha 64, which on
the dark card, 37,37,37, is the screen's 91,91,91). The cell is now drawn
with the appearance it is meant to have as the current one, and so is all
else that AppKit draws.

Printing keeps the light appearance: a control drawn for a printer
(CONTEXT_TYPE_PRINTER, whose marks are played back later) is drawn as the
light appearance shows it, as the printer's labels are (MCObject::
getforecolor leaves the dark colours out of printing).

macOS 26 draws the cell of a combo box the other way up when it is given
no view, its arrow pointing up. A combo box alone is drawn as in a window,
in a flipped image and with its control as the view. Run on both systems,
light and dark, that draws on macOS 26 what macOS 15 draws, and on macOS 15
the same pixels as with no view.

The IDE tour's background-default step measures the first on the Mac, and
its controls step which way the arrow of a combo box points. This test reads
the source, so every platform's checks hold the rules.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


class TheAppearance(unittest.TestCase):
    def setUp(self):
        self.asks = read('engine', 'src', 'osxtheme.mm')
        self.draws = read('engine', 'src', 'mac-theme-draw.mm')

    def function(self, name):
        start = self.draws.index(name)
        return self.draws[start:self.draws.index('\n}\n', start)]

    def test_what_appkit_draws_is_drawn_in_it(self):
        turned = self.function('static void MCMacThemeDrawTurned(')
        steps = ['[t_image lockFocusFlipped: p_flipped];',
                 '[MCMacThemeGetAppearance(p_info) performAsCurrentDrawingAppearance: p_draw];',
                 '[t_image unlockFocus];']
        self.assertEqual(steps, sorted(steps, key=turned.index))
        # (nothing else draws into an image)
        self.assertEqual(self.draws.count(' lockFocus'), 1)

    def test_each_control_of_appkit_is(self):
        for what, draw in (('Slider', 'drawWithFrame: t_rect inView: t_slider]'),
                           ('Scrollbar', '[t_scroller drawKnob]'),
                           ('ProgressBar', '[t_progress drawRect: '),
                           ('Button', '[[t_button cell] drawWithFrame: ')):
            function = self.function('static void MCMacThemeDraw%s(' % what)
            begin = function.index('MCMacThemeDrawTurned(p_context, p_info, t_frame, ^{')
            end = function.index('\n\t}', begin)
            self.assertLess(begin, function.index(draw), what)
            self.assertLess(function.index(draw), end, what)
            self.assertIn('setAppearance: MCMacThemeGetAppearance(p_info)];', function, what)

    def test_a_combo_box_alone_is_drawn_as_in_a_window(self):
        # flipped and with its control as the view, and all else with neither: one
        # without the other draws it upside down on one of the systems
        self.assertIn('void (^p_draw)(void), bool p_flipped = false)', self.draws)
        button = self.function('static void MCMacThemeDrawButton(')
        self.assertIn('t_as_in_window = p_info . type == WTHEME_TYPE_COMBO;', button)
        self.assertIn(' inView: t_as_in_window ? t_button : nil];\n\t}, t_as_in_window);\n', button)
        self.assertEqual(self.draws.count('\n\t}, '), 1)

    def test_printing_keeps_the_light_appearance(self):
        self.assertIn('return !p_info . light_appearance && MCPlatformGetSystemAppearanceIsDark();',
                      self.function('static bool MCMacThemeIsDark('))
        self.assertIn('appearanceNamed: MCMacThemeIsDark(p_info) ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua]',
                      self.function('static NSAppearance *MCMacThemeGetAppearance('))
        self.assertIn('t_info . light_appearance = dc -> gettype() == CONTEXT_TYPE_PRINTER;', self.asks)

    def test_what_is_drawn_starts_empty(self):
        # (one that is not told may not be drawn in the light appearance by chance)
        self.assertEqual(self.asks.count('MCThemeDrawInfo t_info = {};'), self.asks.count('MCThemeDrawInfo t_info'))
        # (a printer's marks copy all of it)
        self.assertIn('return sizeof(MCThemeDrawInfo);', self.asks)


if __name__ == '__main__':
    unittest.main()
