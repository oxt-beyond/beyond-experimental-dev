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

"""A stack with no colours of its own is drawn in those of the stack that
owns it: a substack in its main stack's, any other main stack in the first
one's, which in a standalone is the program's own, so that an answer dialog
has the program's colours. That is LiveCode Community's rule, on every
system.

On a Mac only a field's words and its selected lines followed it: OpenXTalk
Lite's dark mode code stopped at the stack for everything else. In a
program with white words on blue the message of an answer dialog was white
on white, and a substack had its main stack's words on the system's window
colour (found in December 2026 while neville's borderless field, openxtalk.org
p=27935, was looked at).

Those windows then meet what the program did not colour: the white face of a
Mac's Cancel button under white words, or the appearance's black words on a
dark fill. Up to then they could be read, so there the words are black or
white (OXTObject::getreadablewords), on a Mac and in no window whose colours
are all its own.

What is drawn is checked by the engine tests
(tests/lcs/core/interface/inherited-stack-colours.livecodescript, which
pass in LiveCode 9.6.3 too, and words-on-inherited-colours.livecodescript)
and, on the screen, by the IDE tour's step window-colours. These tests hold
the pieces to each other where no Mac runs them.

  python3 -m unittest discover -s tools/ci/tests -p test_inherited_stack_colours.py
"""

import os
import re
import unittest

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))


def read(*path):
    with open(os.path.join(REPO, *path), encoding='utf-8-sig') as f:
        return f.read().replace('\r\n', '\n')


def handler(script, kind, name):
    start = script.index('\n%s %s' % (kind, name))
    return script[start:script.index('\nend %s\n' % name, start)]


def function(source, name):
    """The definition of the C++ function name, from its first line."""
    start = source.index(name + '(')
    start = source.rindex('\n', 0, start) + 1
    return source[start:source.index('\n}\n', start) + 2]


def words(*path):
    """A Dictionary entry's words in one line, its links as they are read."""
    text = ' '.join(read('docs', 'dictionary', *path).replace('\n> ', '\n').split())
    text = re.sub(r'<[^<>|]*\|([^<>]*)>', r'\1', text)
    return re.sub(r'<([^<>()]*)(?:\([^<>]*\))?>', r'\1', text)


class TheEngine(unittest.TestCase):
    def setUp(self):
        source = read('engine', 'src', 'object.cpp')
        start = source.index('\nBoolean OXTObject::getforecolor(')
        self.drawing = source[start:source.index('\n}\n', start)]

    def test_the_owner_is_asked(self):
        # the one line that asks an owner for what nothing below it has, and
        # the condition before it: the Mac's, then every other system's
        asks = list(re.finditer(r'return parent->getforecolor\(p_di, rev, hilite, [^;]*\);', self.drawing))
        self.assertEqual(len(asks), 1)
        before = self.drawing[:asks[0].start()]
        mac, other = before[before.rindex('\n#if defined(_MACOSX)'):].split('\n#else', 1)
        other = other[:other.index('\n#endif')]
        self.assertEqual(other.strip().splitlines()[-1].strip(), 'if (parent && parent != OXTdispatcher)')
        # on a Mac a stack asks the stack that owns it. The one other owner
        # a stack has is the button whose menu it shows
        self.assertEqual(mac.strip().splitlines()[-1].strip(),
                         'if (parent && parent != OXTdispatcher && '
                         '(gettype() != CT_STACK || parent -> gettype() == CT_STACK))')

    def test_no_stack_is_stopped_at_elsewhere(self):
        # OpenXTalk Lite's rule, for every stack
        self.assertNotIn('gettype() != CT_STACK)', self.drawing)

    def test_a_menu_has_the_colours_it_is_given(self):
        source = read('engine', 'src', 'stackmenus.cpp')
        start = source.index('\nvoid OXTStack::createmenu(')
        menu = source[start:source.index('\n}\n', start)]
        self.assertIn('setsprop(P_BACK_COLOR,  OXTSTR("61,61,61"));', menu)
        self.assertIn('setsprop(P_BACK_COLOR,  OXTSTR("255,255,255"));', menu)


class TheWordsOnAMac(unittest.TestCase):
    """Words that a colour of the owner's would have made unreadable."""

    def setUp(self):
        self.source = read('engine', 'src', 'object.cpp')
        self.readable = function(self.source, 'bool OXTObject::getreadablewords')
        self.face = function(read('engine', 'src', 'mac-facecolors.cpp'), 'bool OXTButton::getmacface')

    def test_only_on_a_mac(self):
        before, after = self.readable.split('#if defined(_MACOSX) && !defined(_SERVER)\n')
        self.assertNotIn('return', before)
        self.assertTrue(after.endswith('\n#else\n\treturn false;\n#endif\n}'), after[-80:])
        # (the other systems and the server have a face that is never there)
        other = function(read('engine', 'src', 'facecolors-nomac.cpp'), 'bool OXTButton::getmacface')
        self.assertTrue(other.endswith('{\n\tr_from_owner = false;\n\treturn false;\n}'), other)
        gyp = read('engine', 'kernel.gyp')
        self.assertIn("'src/facecolors-nomac.cpp'", gyp.split("'OS == \"mac\"'", 1)[1].split("'OS ==", 1)[0])

    def test_a_window_whose_colours_are_its_own_is_never_touched(self):
        # its two colours are looked for, and nothing else is asked or
        # changed before that is known (but for the grey name of a disabled
        # button, test_a_disabled_buttons_name)
        gate = ('if (!t_words_from_owner && !t_fill_from_owner && !(t_disabled && gettype() == CT_BUTTON))\n'
                '\t\treturn false;\n')
        before, after = self.readable.split(gate)
        self.assertIn('getcolorsource(DI_FORE, t_words_from_owner);', before)
        self.assertIn('getstack() -> getcolorsource(DI_BACK, t_fill_from_owner);', before)
        for later in ('getmacface(', 'getwordsbackcolor(', 'getwordsback()', 'r_words ='):
            self.assertNotIn(later, before)
            self.assertIn(later, after)
        # and what the words are on is either the Mac's or one of two
        # colours that were not chosen together
        self.assertIn('if (!t_words_from_owner && !t_back_from_owner && !t_disabled)\n\t\t\treturn false;\n', after)
        self.assertIn('if (t_words_from_owner == t_back_from_owner)\n\t\t\treturn false;\n', after)

    def test_whose_colour_it_is(self):
        # a colour is the owner's once the walk that getforecolor makes has
        # left the object's own stack
        source = function(self.source, 'OXTObject *OXTObject::getcolorsource')
        found = source.index('if (t_object -> getcindex(p_di, i) || t_object -> getpindex(p_di, i))')
        said = source.index('r_from_owner = t_owner;')
        left = source.index('if (t_object -> gettype() == CT_STACK)\n\t\t\tt_owner = true;')
        self.assertLess(found, said)
        self.assertLess(said, left)
        self.assertIn('t_object != OXTdispatcher; t_object = t_object -> getparent())', source)

    def test_a_colour_of_the_controls_own_is_kept(self):
        # getforecolor has found that, and the disabled grey, before it asks
        drawing = function(self.source, 'Boolean OXTObject::getforecolor')
        asked = drawing.index('if (o == this && (!selected || p_di == DI_PSEUDO_TEXT_COLOR_SEL_FORE) &&\n'
                              '            getreadablewords(p_di, dc_type, nil, c))\n'
                              '            return True;')
        self.assertLess(drawing.index('if (hasindex)'), asked)
        self.assertLess(drawing.index('c = OXTscreen->getgray();'), asked)
        self.assertLess(asked, drawing.index('parent->getforecolor('))
        # the appearance's own words come later, through getlegacywords
        # (test_legacy_words), which asks before its own rule
        legacy = function(self.source, 'void OXTObject::getlegacywords')
        self.assertLess(legacy.index('getreadablewords(p_di, p_type, &x_words, t_readable_words)'),
                        legacy.index('getwordsbackcolor('))

    def test_words_that_can_be_read_are_kept(self):
        bound = ('if (OXTObjectColorContrast(t_words, t_back) >= (t_disabled ? 2.0 : p_theme_words != nil ? 3.0 : 1.5))'
                 '\n\t{\n')
        kept = self.readable[self.readable.index(bound) + len(bound):]
        kept = kept.split('\n\t}\n', 1)[0]
        self.assertIn('bool t_light = OXTObjectColorIsLight(t_back);\n', self.readable)
        self.assertIn('r_words = t_light ? OXTscreen -> getblack() : OXTscreen -> getwhite();\n', self.readable)
        # but for the dark words that a button takes from the owner in the
        # dark appearance, on a dark colour that is not the owner's: up to
        # 0.2.10 that button's words were the appearance's white
        self.assertEqual(' '.join(kept.split()),
                         'extern bool OXTPlatformGetSystemAppearanceIsDark(void); '
                         'if (p_theme_words != nil || gettype() != CT_BUTTON || t_back_from_owner || '
                         't_light || OXTObjectColorIsLight(t_words) || '
                         'p_type == CONTEXT_TYPE_PRINTER || !OXTPlatformGetSystemAppearanceIsDark()) '
                         'return false;')
        # the same bound as a menu's words
        self.assertRegex(function(self.source, 'bool OXTObject::getmenulistcolors'),
                         r'OXTObjectColorContrast\([^;]*1\.5')

    def test_disabled_words(self):
        # grey, whatever colour the control has or inherits, so it is only
        # the colour under them that can be the owner's
        gate = self.readable.index('if (!t_words_from_owner && !t_fill_from_owner && ')
        self.assertLess(self.readable.index('if (t_disabled)\n\t\tt_words_from_owner = false;\n'), gate)
        # a grey between that and black or white, once it is known that the
        # usual one can hardly be told from it
        gave_way = self.readable.index('r_words = t_light')
        for part in ('red', 'green', 'blue'):
            self.assertLess(gave_way, self.readable.index(
                'r_words . %s = (r_words . %s + t_back . %s) / 2;' % (part, part, part)))
        # a field's come through getforecolor, a button's are drawn by it
        drawing = function(self.source, 'Boolean OXTObject::getforecolor')
        self.assertIn('c = OXTscreen->getgray();', drawing)
        self.assertIn('if (o == this && !selected && getreadablewords(p_di, dc_type, &c, t_gray))\n'
                      '                c = t_gray;\n'
                      '            return True;\n', drawing)
        button = function(read('engine', 'src', 'buttondraw.cpp'), 'bool OXTButton::setlabelcolor')
        self.assertIn('if (!getreadablewords(DI_PSEUDO_BUTTON_TEXT, dc->gettype(), &t_gray, t_words))\n'
                      '\t\t\t\tt_words = t_gray;\n'
                      '\t\t\tdc->setforeground(t_words);\n', button)

    def test_a_disabled_buttons_name(self):
        # on a face that the Mac draws it is looked at in every window: it
        # is that face, clear when disabled, that a stack's own colour shows
        # through. On what a stack fills itself, a disabled button's words
        # are the grey they always were: neither colour is the owner's
        asked = self.readable.index('if (gettype() == CT_BUTTON && static_cast<OXTButton *>(this) -> '
                                    'getmacface(p_type, t_back, t_back_from_owner))\n')
        own = self.readable.index('if (!t_words_from_owner && !t_back_from_owner && !t_disabled)\n')
        filled = self.readable.index('if (t_words_from_owner == t_back_from_owner)\n\t\t\treturn false;\n')
        self.assertLess(asked, own)
        self.assertLess(own, filled)
        self.assertEqual(self.readable[own:filled].count('\n\telse\n'), 1)

    def test_selected_words(self):
        # on a Mac they are drawn as the ones that are not selected, so
        # where those gave way these do, unless the owner's colour is the
        # one that reads on the selection
        gave_way = self.readable.index('r_words = t_light')
        selected = self.readable.index('\n\tif (t_selected)\n')
        self.assertLess(gave_way, selected)
        self.assertIn('bool t_selected = p_di == DI_PSEUDO_TEXT_COLOR_SEL_FORE;', self.readable[:gave_way])
        self.assertIn('getforecolor(DI_PSEUDO_TEXT_BACKGROUND_SEL, False, True, t_selection,', self.readable[selected:])
        self.assertIn('return OXTObjectColorContrast(r_words, t_selection) > OXTObjectColorContrast(t_words, t_selection);',
                      self.readable[selected:])
        # as a field asks for them, and for the colour under them
        blocks = read('engine', 'src', 'fieldtext-painting.cpp')
        self.assertIn('f->setforeground(dc, DI_PSEUDO_TEXT_COLOR_SEL_FORE, False, True, true);',
                      function(blocks, 'void OXTBlock::setcolorforselectedtext'))
        self.assertIn('f->setforeground(dc, DI_PSEUDO_TEXT_BACKGROUND_SEL, False, True);',
                      function(blocks, 'void OXTBlock::setcolorforhilite'))

    def test_the_faces_are_the_ones_the_mac_draws(self):
        # a tab that is not selected, in either appearance (mac-theme-draw.mm)
        tab = function(read('engine', 'src', 'mac-theme-draw.mm'), 'static void OXTMacThemeDrawTab')
        dark, light = re.findall(r't_fill = t_selected \? [\d.]+ : \(t_pressed \? [\d.]+ : ([\d.]+)\);', tab)
        self.assertIn('t_dark ? 0x%s : 0x%s;' % (('%02X' % round(float(dark) * 255)) * 2,
                                                 ('%02X' % round(float(light) * 255)) * 2), self.face)
        # white in the light and for a printer; in the dark, and of a
        # disabled button in the light, a share of white over what is
        # behind, which must be known
        self.assertIn('bool t_dark = p_type != CONTEXT_TYPE_PRINTER && OXTPlatformGetSystemAppearanceIsDark();',
                      self.face)
        self.assertIn('if (!t_dark && (!t_disabled || t_bevelled))\n'
                      '\t{\n\t\tr_face = OXTscreen -> getwhite();\n\t\treturn true;\n\t}\n', self.face)
        self.assertIn('if (t_bevelled)\n\t\tt_share = 20;\n\telse if (!t_dark)\n\t\tt_share = 2;\n'
                      '\telse\n\t\tt_share = t_disabled ? 8 : 4;\n', self.face)
        behind = self.face.index('if (!getbehindcolor(p_type, t_behind, &r_from_owner, true))\n'
                                 '\t\treturn false;\n')
        for part in ('red', 'green', 'blue'):
            mixed = 'r_face . %s = t_behind . %s + (0xFFFF - t_behind . %s) / t_share;' % (part, part, part)
            self.assertLess(behind, self.face.index(mixed))
        # a button with a colour of its own has no such face, but for the
        # menus, which the Mac draws in its own whatever they have
        self.assertIn('else if (!standardbtn() || t_own_back)\n\t\treturn false;\n', self.face)


class WhatIsUnderTheWords(unittest.TestCase):
    """A label or a Mac's clear button on another control: a frame is seen
    through, a panel gives its colour, and a picture cannot be told."""

    def setUp(self):
        self.source = read('engine', 'src', 'object.cpp')
        self.one = function(self.source, 'static OXTObjectUnderlay OXTObjectGetUnderlay')
        # (the definition comes after a declaration)
        start = self.source.rindex('static OXTObjectUnderlay OXTObjectGetUnderlays(')
        self.all = self.source[start:self.source.index('\n}\n', start)]

    def test_who_asks(self):
        # the words that could not be read and the clear faces, both a Mac's
        for body in (function(self.source, 'bool OXTObject::getreadablewords'),
                     function(read('engine', 'src', 'mac-facecolors.cpp'), 'bool OXTButton::getmacface')):
            self.assertRegex(body, r'get(?:wordsback|behind)color\(p_type, t_\w+, &\w+, true\)')

    def test_what_is_not_known_cannot_be_told(self):
        # an image, a player, a widget, and any control there may be later
        self.assertIn('OXTObjectUnderlay t_underlay = kOXTObjectUnderlayOther;\n', self.one)
        self.assertEqual(re.findall(r'^\tcase (\w+):$', self.one, re.M),
                         ['CT_FIELD', 'CT_BUTTON', 'CT_GRAPHIC', 'CT_GROUP'])
        self.assertIn('\tdefault:\n\t\tbreak;\n', self.one)

    def test_what_is_seen_through(self):
        # a hidden control, a clear field or button, and of a Mac's menus a
        # tab panel and a pulldown that is its name only
        self.assertIn('||\n\t    !p_control -> isvisible(false) || p_control -> getopacity() == 0)\n'
                      '\t\treturn kOXTObjectUnderlayNone;\n', self.one)
        self.assertIn('if (t_mode == WM_TOP_LEVEL || (t_mode == WM_PULLDOWN && !(t_flags & F_SHOW_BORDER)))\n'
                      '\t\t\t\tt_underlay = kOXTObjectUnderlayNone;\n', self.one)
        draw = function(read('engine', 'src', 'buttondraw.cpp'), 'void OXTButton::drawbackground')
        self.assertIn('t_skip_background_fill = (d.style == F_MENU && OXTThemeGetCurrent() != NULL', draw)
        # (a button with an icon is a picture)
        self.assertIn('if (!(t_flags & F_SHOW_ICON))\n\t\t\t\tt_underlay = kOXTObjectUnderlayNone;\n', self.one)

    def test_what_reaches_under_the_edge_is_passed_over(self):
        # as is a control that is elsewhere: more than half of what shows of
        # the words' control has to be on it, also inside a group
        # (it is asked first, of every control before that one)
        self.assertIn('{\n\tOXTRectangle t_part = OXTU_intersect_rect(p_control -> getrect(), p_rect);\n'
                      '\tif ((uint4)t_part . width * t_part . height < p_area ||\n', self.one)
        behind = function(self.source, 'bool OXTObject::getbehindcolor')
        self.assertIn('OXTObjectGetUnderlays(t_parent, t_object, t_rect, '
                      '(uint4)t_rect . width * t_rect . height / 2 + 1, p_type, r_back, r_from_owner);', behind)
        self.assertEqual(self.all.count('OXTObjectGetUnderlay(t_control, p_rect, p_area, '), 2)

    def test_a_colour_lets_nothing_through(self):
        last = self.one[self.one.rindex('if (t_underlay == kOXTObjectUnderlayColor &&'):]
        for part in ('p_control -> getopacity() != 255',
                     'p_control -> getink() != GXcopy', 'p_control -> getbitmapeffects() != nil'):
            self.assertIn(part, last)
        self.assertIn('\t\treturn kOXTObjectUnderlayOther;\n\treturn t_underlay;\n}', last)

    def test_the_last_one_drawn_comes_first(self):
        # from the control before it back to the first of its group or
        # card, as far as one that puts something there
        self.assertIn('t_control = t_control -> prev();\n', self.all)
        self.assertIn('while (t_underlay == kOXTObjectUnderlayNone && t_control != t_first);\n', self.all)
        # (a card's list of controls can have an entry without one)
        self.assertIn('while (t_underlay == kOXTObjectUnderlayNone && t_ptr != nil && t_ptr != t_first)\n', self.all)
        self.assertIn('t_ptr = t_ptr -> prev();\n', self.all)
        # and what a group shows is on its own fill
        self.assertIn('t_underlay = OXTObjectGetUnderlays(p_control, nil, t_part, p_area, p_type, r_color, r_from_owner);\n'
                      '\t\tif (t_underlay == kOXTObjectUnderlayNone)\n'
                      '\t\t\tt_underlay = OXTObjectGetInside(p_control, p_type, r_color, r_from_owner);\n', self.one)

    def test_a_graphics_fill_and_line(self):
        fill = function(read('engine', 'src', 'facecolors.cpp'), 'bool OXTGraphic::getfillon')
        self.assertIn('return !r_filled || (t_rectangle && m_fill_gradient == NULL);', fill)
        self.assertIn('if (t_edge > 2 && (!t_rectangle || !OXTU_rect_in_rect(p_part, OXTU_reduce_rect(rect, t_edge))))\n'
                      '\t\treturn false;\n', fill)
        # as it is drawn: a line has no fill
        self.assertIn('r_filled = (flags & F_OPAQUE) != 0 && t_style != F_LINE;', fill)
        draw = function(read('engine', 'src', 'graphic.cpp'), 'void OXTGraphic::draw')
        filled = draw[draw.index('if (flags & F_OPAQUE)'):draw.index('if (linesize != 0)\n\t{\n\t\tint4 lstyle')]
        self.assertIn('setforeground(dc, DI_BACK, False);', filled)
        self.assertNotIn('case F_LINE:', filled)

    def test_a_round_corner_is_not_the_fill(self):
        # a rectangle with round corners is asked where the words are, and
        # with a wide line what is inside that too
        source = read('engine', 'src', 'facecolors.cpp')
        fill = function(source, 'bool OXTGraphic::getfillon')
        self.assertIn('if (r_filled && t_style == F_ROUNDRECT)\n\t{\n'
                      '\t\tuint4 t_where = OXTGraphicGetRoundedPart(rect, roundradius, p_part);\n'
                      '\t\tif (t_where == 1 && t_edge > 2)\n'
                      '\t\t\tt_where |= OXTGraphicGetRoundedPart(OXTU_reduce_rect(rect, t_edge), roundradius, p_part);\n', fill)
        # past a corner there is nothing, and on its edge it can't be told
        self.assertIn('\t\t\tr_filled = false;\n\t\t\treturn (t_where & (t_where - 1)) == 0;\n', fill)
        # its corners are as large as they are drawn: the roundRadius is
        # twice the radius, and more than the rect has room for is not used
        part = function(source, 'static uint4 OXTGraphicGetRoundedPart')
        for side in ('width', 'height'):
            self.assertIn('OXTU_min(p_rect . %s, p_round_radius) / 2.0;' % side, part)
        context = read('engine', 'src', 'graphicscontext.cpp')
        self.assertIn('add_legacy_rounded_rectangle(m_gcontext, t_rect, radius * 0.5);',
                      function(context, 'void OXTGraphicsContext::fillroundrect'))
        self.assertIn('hr = OXTU_min(aw / 2, (int4)(p_radius * 2));',
                      function(context, 'static void add_legacy_rounded_rectangle'))
        # (tests/lcs tries it with words)
        words = read('tests', 'lcs', 'core', 'interface', 'words-on-inherited-colours.livecodescript')
        self.assertIn('\non TestWordsOnAPanelWithRoundCorners\n', words)


class TheDownloadWindow(unittest.TestCase):
    """The one window of the IDE that would have changed on a Mac: a substack
    with no colours of a main stack that is white, in the dark too."""

    PATCH = 'resource-center-download-window-mac.txt'

    def test_it_keeps_the_appearances_colour_on_a_mac(self):
        script = read('stack-scripts', 'ide', 'Toolset', 'palettes', 'revresourcecenter.rev.bst', 'scripts',
                      'stack_revRCDownloadProgress.livecodescript')
        opening = handler(script, 'on', 'preOpenStack')
        self.assertIn('\n   if the platform is "MacOS" then\n'
                      '      set the backgroundColor of me to the effective backgroundColor of stack "Home"\n'
                      '   end if\n', opening)
        self.assertIn('\n   updateProgress 0', opening)

    def test_the_patch_is_what_the_stack_has(self):
        patch = read('tools', 'oxt', 'ide-stack-patches', self.PATCH)
        self.assertIn('\nfile: Toolset/palettes/revresourcecenter.rev\n', patch)
        self.assertIn('\nobject: stack "revRCDownloadProgress"\n', patch)
        new = '\n'.join(line[1:-1] for line in patch[patch.index('\nwith:\n') + 7:].splitlines()
                        if line.startswith('|'))
        self.assertIn('set the backgroundColor of me to the effective backgroundColor of stack "Home"', new)
        self.assertIn(new, read('stack-scripts', 'ide', 'Toolset', 'palettes', 'revresourcecenter.rev.bst', 'scripts',
                                'stack_revRCDownloadProgress.livecodescript'))


class TheChecks(unittest.TestCase):
    COLOURS = ('foregroundColor', 'backgroundColor', 'hiliteColor', 'borderColor', 'topColor', 'bottomColor',
               'shadowColor')

    def test_the_engine_tests_draw_each_colour(self):
        test = read('tests', 'lcs', 'core', 'interface', 'inherited-stack-colours.livecodescript')
        colours = re.search(r'^constant kColours = "([^"]+)"$', test, re.M).group(1)
        self.assertEqual(tuple(item.split('/')[0] for item in colours.split(';')), self.COLOURS)
        # a colour that is drawn nowhere would check nothing
        self.assertIn('is drawn in it", tLike is not tPlain', test)
        for name in ('TestSubstackIsDrawnInItsMainStacksColours', 'TestMainStackIsDrawnInTheFirstStacksColours',
                     'TestStackKeepsAColourOfItsOwn', 'TestSubstackIsDrawnInItsMainStacksPattern'):
            self.assertIn('\non %s\n' % name, test)
        # and the words that meet a colour they were not chosen with, whose
        # tests say what a Mac draws and what every other system does
        on_words = read('tests', 'lcs', 'core', 'interface', 'words-on-inherited-colours.livecodescript')
        self.assertGreaterEqual(len(re.findall(r'^on Test\w+$', on_words, re.M)), 6)
        for name in ('TestWordsInAFrame', 'TestWordsOnAPanel', 'TestWordsOnAFieldThatIsAPanel',
                     'TestWordsOnWhatIsUnderAPartOfThem', 'TestWordsOnWhatCannotBeTold'):
            self.assertIn('\non %s\n' % name, on_words)
        self.assertIn('the platform is "MacOS"', on_words)
        # on every system, and with no baseline to excuse them
        baselines = os.path.join(REPO, 'tools', 'ci')
        for name in os.listdir(baselines):
            if name.startswith('engine-tests-baseline'):
                for script in ('inherited-stack-colours', 'words-on-inherited-colours'):
                    self.assertNotIn(script, read('tools', 'ci', name), name)
        for text in (test, on_words):
            self.assertNotIn('TestSkip', text)

    def test_the_tour_looks_at_the_screen(self):
        tour = read('tools', 'ci', 'ui-tour.livecodescript')
        steps = re.search(r'^constant kSteps = "([^"]+)"', tour, re.M).group(1).split(',')
        self.assertIn('window-colours', steps)
        # the newest macOS too, whose buttons look different, in its own job
        only = re.search(r'--appearance light --timeout 900 --only (\S+)',
                         read('.github', 'workflows', 'build-macos.yml')).group(1).split(',')
        self.assertIn('window-colours', only)
        step = handler(tour, 'on', 'tour_window_colours')
        self.assertIn('set the mainStack of stack tSub to tMain', step)
        # its substack is given none
        self.assertNotRegex(step, r'Color of stack tSub to')
        self.assertIn('if not tourFfSame(tOne, tOther) then', step)
        # a program with white words on blue, and on a Mac one that sets a
        # fill alone, dark or light, and one that sets words alone, which do
        # not read on the appearance's window
        self.assertIn('tourWcProgram "answer", "255,255,255", kWcProgram', step)
        on_a_mac = step[step.index('if the platform is "MacOS" then'):]
        self.assertIn('\nconstant kWcLight = "235,222,190"\nconstant kWcDark = "14,17,32"\n', tour)
        self.assertIn('tourWcProgram "answer-dark-fill", empty, kWcDark\n', on_a_mac)
        self.assertIn('tourWcProgram "answer-light-fill", empty, kWcLight\n', on_a_mac)
        # and a main stack with each of them as a colour of its own
        self.assertRegex(on_a_mac, r'tourWcFaces "own-light", [^\n]*, kWcLight\n')
        self.assertRegex(on_a_mac, r'tourWcFaces "own-dark", [^\n]*, kWcDark\n')
        self.assertRegex(on_a_mac, r'put "255,255,255" into tOne\n +if the systemAppearance is "dark" then '
                                   r'put "0,0,0" into tOne\n +tourWcProgram "answer-words", tOne, empty\n')
        # what each says is heard, and the download window's
        self.assertEqual(step.count('tourWcProgram ') + step.count('tourWcFaces ') + 1,
                         step.count('put the result & return after tFails'))
        # an answer dialog while the first stack has those colours, and then
        # has none again
        program = handler(tour, 'command', 'tourWcProgram')
        self.assertLess(program.index('set the backgroundColor of stack "Home" to pBack'), program.index('answer "'))
        self.assertLess(program.index('answer "'), program.index('set the backgroundColor of stack "Home" to tBack\n'))
        self.assertLess(program.index('answer "'), program.index('set the foregroundColor of stack "Home" to tFore\n'))
        self.assertIn('if pBack is not empty and not tourFfSame(sWcDialog["fill"], pBack) then', program)
        self.assertIn('sWcDialog["ink"] < kWcWordsInk', program)
        self.assertIn('sWcDialog["cancel ink"] < kWcWordsInk', program)
        # and a window with each button and menu whose face the Mac draws
        self.assertIn('tourWcFaces pShot, tProgram', program)
        faces = handler(tour, 'command', 'tourWcFaces')
        for what in ('option', 'pulldown', 'comboBox', 'tabbed'):
            self.assertIn('to "%s"' % what, faces)
        self.assertIn('put "Push,Bevel,Option,Pulldown,Combo,Tabs,List,Off,Frame push,Light push,Dark push" '
                      'into tWhats\n', faces)
        self.assertIn('\n   repeat for each item tWhat in tWhats\n', faces)
        self.assertIn('if pOwnBack is not empty then set the backgroundColor of stack tName to pOwnBack\n', faces)
        # words that are on the window or a panel itself are not looked at
        # where every system draws them as LiveCode Community did
        self.assertIn('   if pOwnBack is empty then\n'
                      '      put ",Check,No border,Frame label,Light label" after tWhats\n'
                      '      if the foregroundColor of stack "Home" is not empty or the systemAppearance is "dark" then\n'
                      '         put ",Dark label" after tWhats\n'
                      '      end if\n'
                      '   else if pOwnBack is kWcLight or the systemAppearance is "dark" then\n'
                      '      put ",Check,No border,Frame label" after tWhats\n'
                      '   end if\n', faces)
        self.assertIn('set the disabled of button "Off" to true', faces)
        self.assertLess(faces.index('go stack tName'), faces.index('set the hilitedLine of field "List"'))
        self.assertIn('if tInk < kWcWordsInk and (tWhat is not "Off" or tInk < kWcOffInk) then', faces)
        # the download window
        self.assertIn('\n   tourWcDownload\n', step)
        self.assertIn('if tFails is not empty then throw', step)
        download = handler(tour, 'command', 'tourWcDownload')
        self.assertIn('if the platform is not "MacOS" then put "255,255,255" into tLike', download)
        self.assertIn('if not tourFfSame(tFill, tLike) then', download)

    def test_the_message_is_the_field_the_tour_reads(self):
        script = read('stack-scripts', 'ide', 'Toolset', 'palettes', 'revanswerdialog.rev.bst', 'scripts',
                      'stack_Answer_Dialog.livecodescript')
        self.assertIn('cd fld id 1006 of stack "Answer Dialog"', script)
        self.assertIn('the rect of field id 1006 of card 1 of stack tDialog',
                      handler(read('tools', 'ci', 'ui-tour.livecodescript'), 'on', 'tourWcDialog'))


class TheDictionary(unittest.TestCase):
    def test_the_background_color_entry(self):
        entry = words('property', 'backgroundColor.lcdoc')
        self.assertIn('A substack that does not have its own takes the one of its main stack, and any other '
                      'main stack takes the one of the first, which in a standalone application is the '
                      "application's own main stack: an application's dialog boxes have its colors too.", entry)
        self.assertIn('On Mac OS, OXT-Beyond up to version 0.2.10 filled a stack that does not have its own '
                      'backgroundColor with the background color set by the system', entry)

    def test_the_words_entry(self):
        entry = words('property', 'foregroundColor.lcdoc')
        self.assertIn("Where its text could hardly be read for that reason, it is drawn in black or white: the Cancel "
                      "button of a dialog box, for example, in an application whose text is white. The gray text of a "
                      "disabled field or button is drawn in a darker or lighter gray. A foregroundColor "
                      "of the field's or the button's own is always used, and the effective foregroundColor still "
                      "reports one that is inherited. A stack with both colors of its own is not affected.", entry)
        # and the names on what shows through a Mac's buttons, in any stack
        self.assertIn('On Mac OS, what is behind a push button, an option menu or a pulldown menu shows through it in '
                      'the dark appearance, and through a disabled one in the light appearance too. Where the name '
                      'of one has no foregroundColor and could hardly be read on that, it is drawn in black, and the '
                      'gray name of a disabled one in a darker or lighter gray.', entry)

    def test_the_dialogs_entries(self):
        self.assertIn('A dialog box with no colours of its own has those of the first main stack, which in a '
                      "standalone is the application's own, and the appearance's where that has none.",
                      words('command', 'answer.lcdoc'))
        self.assertIn('with none, it has the same ones as the answer dialog box.', words('command', 'ask.lcdoc'))


if __name__ == '__main__':
    unittest.main()
