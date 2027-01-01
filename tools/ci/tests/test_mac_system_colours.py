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

"""macOS: a stack or card with no colours of its own follows the Mac's own
colours, live (seth's choice 1A of 2026-10-31; bwmilby, openxtalk.org
p=25665, p=25668). The effective colours never changed after a switch
between light and dark, and the dark appearance drew a fixed 61,61,61 that
no script could read.

The IDE tour checks it on a Mac (tools/ci/ui-tour.livecodescript, the step
system-switch: after each switch a card's effective colours are the
appearance's and the screen shows its backgroundColor), and the engine
tests read them in the appearance they run in
(tests/lcs/core/interface/effective-system-colors.livecodescript). These
tests hold the pieces to each other where no Mac runs them.

A field with no colours above it is filled with the theme's field colour in
the dark too, without its border as with it: before, turning its showBorder
off made it 61,61,61 there (neville, openxtalk.org p=27935). The tour's
step field-fill checks that on the screen, light and dark, and
tests/lcs/core/field/fill-without-border.livecodescript holds LiveCode
Community's rule for a field on something that has a colour.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8-sig') as f:
        return f.read()


def between(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


def handler(script, kind, name):
    start = script.index('\n%s %s' % (kind, name))
    return script[start:script.index('\nend %s\n' % name, start)]


class TheTheme(unittest.TestCase):
    """mac-theme.mm: every colour is read in the app's appearance as it is
    now, and in the dark one a window is the Mac's window colour."""

    def setUp(self):
        self.theme = read('engine', 'src', 'mac-theme.mm')
        self.colour = between(self.theme, 'static bool OXTMacThemeGetColor(',
                              '\nbool OXTPlatformGetControlThemePropColor(')
        # (the engine's own function only gives that one a pool)
        self.assertIn('return OXTMacThemeGetColor(p_type, p_part, p_state, p_which, r_color);',
                      between(self.theme, '\nbool OXTPlatformGetControlThemePropColor(', '\n}\n'))

    def test_every_colour_is_resolved_in_the_apps_appearance(self):
        resolve = between(self.theme, 'static NSColor *OXTMacThemeResolveColor(', '\n}\n')
        self.assertIn('[NSApp effectiveAppearance]', resolve)
        self.assertIn('performAsCurrentDrawingAppearance', resolve)
        self.assertIn('[NSAppearance appearanceNamed: NSAppearanceNameAqua]', resolve)
        # no conversion outside it, which took the appearance last drawn in
        self.assertNotIn('colorUsingColorSpaceName', self.colour)
        self.assertIn('static NSColor *control_highlight_color(void) { return [NSColor controlHighlightColor]; }\n',
                      self.theme)
        self.assertIn('OXTMacThemeResolveColor(control_highlight_color(), t_light)', self.colour)
        self.assertIn('OXTMacThemeResolveColor(t_color, t_light)', self.colour)

    def test_a_window_in_the_dark_is_the_macs_window_colour(self):
        window = between(self.colour, 'case kOXTPlatformControlTypeMessageBox:', 'default:')
        self.assertIn('if (OXTInterfaceWindowSettings() . use_system_window_color ||\n'
                      '                            ((p_state & kOXTPlatformControlStateLightAppearance) == 0'
                      ' && OXTPlatformGetSystemAppearanceIsDark()))', window)
        self.assertIn('t_color = OXTMacResolveWindowBackgroundColor();', window)
        # otherwise (the light appearance) the white stacks always were
        self.assertIn('t_is_pattern = true;\n                        t_color = [NSColor windowBackgroundColor];', window)

    def test_the_server_engine_links(self):
        # mac-theme.mm is one of the engine's common files, so the server
        # engine compiles it too, without mac-system.mm, which defines the
        # desktop's OXTPlatformGetSystemAppearanceIsDark: its link failed
        # ("Undefined symbols ... OXTPlatformGetSystemAppearanceIsDark()")
        guard = between(self.theme, '#ifdef _SERVER\nstatic bool OXTPlatformGetSystemAppearanceIsDark(void)\n',
                        '#endif')
        self.assertIn('return false;', guard)
        self.assertIn('#else\nextern bool OXTPlatformGetSystemAppearanceIsDark(void);\n', guard)
        self.assertEqual(self.theme.count('extern bool OXTPlatformGetSystemAppearanceIsDark'), 1)
        self.assertIn("'src/mac-theme.mm'", between(read('engine', 'engine-sources.gypi'),
                                                   "'engine_common_source_files':", "\n\t\t],"))

    def test_the_light_state_is_a_bit_of_its_own(self):
        platform = read('engine', 'src', 'platform.h')
        states = dict((m.group(1), int(m.group(2))) for m in
                      re.finditer(r'(kOXTPlatformControlState\w+)\s*=\s*\(1<<(\d+)\)', platform))
        self.assertIn('kOXTPlatformControlStateLightAppearance', states)
        bits = list(states.values())
        self.assertEqual(len(bits), len(set(bits)), states)


class TheDrawing(unittest.TestCase):
    """object.cpp: in the dark a stack or card is drawn in the theme's
    colours, the ones its effective colours read; printed, in the light
    appearance's."""

    def setUp(self):
        self.obj = read('engine', 'src', 'object.cpp')

    def kind(self, case):
        """What OXTObject::hasdarkcolor says for a kind of object: whether the
        engine has a dark colour of its own for it."""
        dark = between(self.obj, '\nbool OXTObject::hasdarkcolor(', '\n}\n')
        return re.search(r'return .*?;', dark[dark.index(case):]).group(0)

    def test_stacks_and_cards_take_the_theme_in_the_dark(self):
        self.assertEqual(self.kind('case CT_STACK:\n        case CT_CARD:\n'), 'return false;')
        # only what has one leaves the theme out, before it is asked
        theme = between(self.obj, '\nbool OXTObject::getthemecolor(', '\n}\n')
        own = theme.index('if (getforecolor_dark(p_type) && hasdarkcolor(p_which))\n        return false;')
        self.assertLess(own, theme.index('OXTPlatformGetControlThemePropColor('))

    def test_what_fills_a_field_takes_the_theme_in_the_dark(self):
        self.assertEqual(self.kind('case CT_FIELD:\n'), 'return p_which != P_BACK_COLOR || getstate(CS_MENUFIELD);')
        # the theme is asked for the colour of the field that inherits (o),
        # and only where the field and everything above it have no colour: the
        # owners are asked first
        drawing = between(self.obj, '\nBoolean OXTObject::getforecolor(', '\n}\n')
        self.assertLess(drawing.index('return parent->getforecolor(p_di, rev, hilite,'),
                        drawing.index('if (o->getthemecolor(t_which, p_di, rev, dc_type, selected, c))'))

    def test_printed_in_the_light(self):
        # a stack, a card, and the words of the chosen tab
        self.assertIn('if (p_type == CONTEXT_TYPE_PRINTER &&\n'
                      '        (gettype() == CT_STACK || gettype() == CT_CARD ||\n'
                      '         (p_di == DI_PSEUDO_BUTTON_TEXT_SEL && gettype() == CT_BUTTON && '
                      'static_cast<OXTButton *>(this)->getmenumode() == WM_TOP_LEVEL)))\n'
                      '        t_control_state |= kOXTPlatformControlStateLightAppearance;', self.obj)

    def test_the_effective_colours_ask_the_same_theme(self):
        getter = between(read('engine', 'src', 'exec-interface-object.cpp'),
                         'bool OXTObject::GetColor(', '\nvoid OXTObject::GetForeColor(')
        self.assertIn('OXTPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, '
                      't_control_prop, t_color)', getter)


class TheIde(unittest.TestCase):
    def test_the_classic_toolbar_follows_the_engine(self):
        menubar = read('ide', 'Toolset', 'palettes', 'menubar', 'revmenubar.livecodescript')
        self.assertNotIn('"61,61,61"', menubar)
        follow = handler(menubar, 'on', 'menubarFollowAppearance')
        self.assertIn('if the platform contains "mac" then', follow)
        self.assertIn('set the backgroundColor of me to ""', follow)


class TheChecks(unittest.TestCase):
    """The tour checks the colours after every live switch, and fails
    without them; the engine tests read them in the appearance they run
    in."""

    def setUp(self):
        self.tour = read('tools', 'ci', 'ui-tour.livecodescript')

    def test_after_every_switch(self):
        step = handler(self.tour, 'on', 'tour_system_switch')
        loop = between(step, 'repeat for each item tTarget in tOther & comma & tStart', 'end repeat\n      if')
        self.assertIn('put tourSystemColors(tColorsStack, tTarget) after tFails', loop)
        self.assertIn('if tBacks[tOther] is tBacks[tStart] then', step)
        self.assertIn('if tFails is not empty then throw', step)
        steps = re.search(r'^constant kSteps = "([^"]+)"', self.tour, re.M).group(1).split(',')
        self.assertIn('system-switch', steps)

    def test_what_it_checks(self):
        colours = handler(self.tour, 'function', 'tourSystemColors')
        for read_ in ('the effective backgroundColor of tCard', 'the effective foregroundColor of tCard',
                      'the effective backgroundColor of stack pStack', 'the effective foregroundColor of stack pStack',
                      'tourCbPixel(pStack,'):
            self.assertIn(read_, colours)
        self.assertIn('if tourSystemLight(tBack) is (pAppearance is "dark") then', colours)
        self.assertIn('if tourSystemLight(tFore) is not (pAppearance is "dark") then', colours)
        self.assertIn('if abs(item i of tShown - item i of tBack) > 8 then', colours)
        # a stack with colours of its own would check nothing
        self.assertIn('has colours of its own', colours)

    def test_the_fields(self):
        steps = re.search(r'^constant kSteps = "([^"]+)"', self.tour, re.M).group(1).split(',')
        self.assertIn('field-fill', steps)
        step = handler(self.tour, 'on', 'tour_field_fill')
        # a stack with a colour of its own would check nothing
        self.assertNotIn('backgroundColor of stack', step)
        self.assertNotIn('backgroundColor of card', step)
        self.assertIn('set the showBorder of tFields["none"] to false', step)
        self.assertIn('set the disabled of tFields["disabled"] to true', step)
        self.assertIn('if not tourFfSame(tFills["none"], tFills["border"]) then', step)
        self.assertIn('if the platform is "MacOS" and not tourFfSame(tFills["disabled"], tFills["border"]) then', step)
        self.assertIn('if not tourFfSame(tFills["group none"], tFills["group"]) then', step)
        self.assertIn('if tFails is not empty then throw', step)
        # 61,61,61 was 39 from a field's 22,22,22 (macOS 15) and 31 from the
        # 30,30,30 of earlier ones: the check must tell them apart
        limit = int(re.search(r'if abs\(item i of pOne - item i of pOther\) > (\d+) then return false',
                              handler(self.tour, 'function', 'tourFfSame')).group(1))
        self.assertLess(limit, 31)

    def test_the_engine_tests(self):
        test = read('tests', 'lcs', 'core', 'interface', 'effective-system-colors.livecodescript')
        self.assertIn('TestSkipIfNot "platform", "MacOS"', test)
        self.assertIn('__IsLight(tBack) is not tDark', test)
        self.assertIn('__IsLight(tFore) is tDark', test)


if __name__ == '__main__':
    unittest.main()
