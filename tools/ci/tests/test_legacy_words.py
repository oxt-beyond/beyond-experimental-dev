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

"""The words of an older stack's fields and buttons in the dark appearance
(engine/src/object.cpp, OXTObject::getlegacywords and getwordsbackcolor).

A stack made before there was a dark appearance sets the backgroundColor of
a field, a button, a group or a card to a light colour and leaves its words
to the engine, which drew them black in LiveCode Community. In the dark
appearance the theme gives words with no colour of their own white, so up
to 0.2.8-dp.2 they were white on that light colour: a field with a white
background of its own showed white words on white (0.2.8-dp.1 on seth's
Windows 11 PC, 2026-11-21, the xTalk Suite's xlsxt and pdfxt demos; the
effective foregroundColor of such a field was 255,255,255).

The engine now draws the words of a field or button that take the theme's
colour black, as LiveCode Community did, when in the dark appearance that
colour is light and the colour they are drawn on is light too: a line's or
a run's own backgroundColor under them, else what the control, its group or
its card fills. Everything else is as before: the light appearance, a dark
colour (a dark line of a white field among them), words with a colour of
their own or one they inherit, selected and disabled words, menus, and a
stack with no colours at all. The effective foregroundColor reads the colour
the words are drawn in, a chunk's too. The dark switch check (tools/ci/dark_switch_check.py,
LEGACY) measures it on Windows in both appearances; what it measures failed
with 0.2.8-dp.1 on seth's PC.

  python3 -m unittest discover -s tools/ci/tests
"""

import math
import os
import re
import unittest

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def read(*parts):
    with open(os.path.join(REPO, *parts), encoding='utf-8') as f:
        return f.read()


def c_function(text, name):
    """The definition of a C function, its parameters on one line or more,
    a const member function's too."""
    m = re.search(r'^[^\n;]*\b%s\([^;{]*?\)(?:\s*const)?\s*\n\{.*?^\}' % re.escape(name), text, re.M | re.S)
    if m is None:
        raise AssertionError('no function %s' % name)
    return m.group(0)


def c_expression(text):
    """A C expression of bit tests, comparisons, &&, || and ! as Python. &
    binds tighter than && and || in C as it does than and/or in Python; a
    bit test meeting == or != without brackets would read differently, and
    the expressions read here have none."""
    text = re.sub(r'\s+', ' ', text).strip().replace('OXTThemeGetLook()', 'look')
    text = text.replace('&&', ' and ').replace('||', ' or ')
    text = re.sub(r'!(?!=)', ' not ', text)
    return compile(text, '<c>', 'eval')


def the_expression(source, assignment):
    """The expression assigned in `<assignment> = <expression>;`."""
    m = re.search(r'%s = (.*?);' % re.escape(assignment), source, re.S)
    if m is None:
        raise AssertionError('no %s' % assignment)
    return m.group(1)


# Distinct values for the engine's constants (engine/src/objdefs.h): only
# whether a bit is there, or which value a word has, matters here
BITS = ('CS_HILITED', 'CS_ARMED', 'CS_KFOCUSED', 'CS_SUBMENU')
FLAGS = ('F_HILITE_FILL', 'F_ARM_FILL', 'F_SHOW_BORDER', 'F_SHOW_ICON', 'F_AUTO_ARM', 'F_3D', 'F_F_AUTO_ARM')
CONSTANTS = dict({name: 1 << n for n, name in enumerate(BITS)},
                 **{name: 1 << n for n, name in enumerate(FLAGS)})
CONSTANTS.update(F_STANDARD=0, F_ROUNDRECT=1, F_CHECK=3, F_RADIO=4, F_MENU=5, F_OVAL_BUTTON=6, F_RECTANGLE=7,
                 LF_MOTIF=0, LF_MAC=1, LF_WIN95=2, WM_OPTION=10, WM_COMBO=11, WM_PULLDOWN=12)
# the styles of the buttons getlegacywords gives words to: not a menu
STYLES = ('F_STANDARD', 'F_ROUNDRECT', 'F_CHECK', 'F_RADIO', 'F_OVAL_BUTTON', 'F_RECTANGLE')
LOOKS = ('LF_MOTIF', 'LF_MAC', 'LF_WIN95')


def every_state():
    """Every state, flags, look and style of a button that is not a menu."""
    for state in range(1 << len(BITS)):
        for flags in range(1 << len(FLAGS)):
            for look in LOOKS:
                for style in STYLES:
                    yield dict(CONSTANTS, state=state, flags=flags, look=CONSTANTS[look],
                               style=CONSTANTS[style], t_style=CONSTANTS[style])


def luminance(rgb):
    """The WCAG's relative luminance of an 8-bit colour, as
    OXTObjectColorLuminance reckons it from the engine's 16-bit one."""
    out = []
    for c in rgb:
        v = c * 257 / 65535.0
        out.append(v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4)
    return 0.2126 * out[0] + 0.7152 * out[1] + 0.0722 * out[2]


def contrast(a, b):
    la, lb = luminance(a), luminance(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


def is_light(rgb):
    """OXTObjectColorIsLight."""
    return luminance(rgb) > 0.179129


def words(appearance, theme_words, back, own_back=True, line_back=None):
    """The model of getlegacywords: the colour words that take the theme's
    are drawn in, on `back` (None: what they are drawn on cannot be told);
    own_back, whether anything from the control up to its stack has a
    background colour or pattern of its own; line_back, the colour of a
    line or a text run of their own that they are on (OXTField::getwordsback),
    which is then what they are on, whatever own_back says."""
    if appearance != 'dark' or not is_light(theme_words):
        return theme_words
    if line_back is not None:
        back = line_back
    elif not own_back:
        return theme_words
    if back is None or not is_light(back):
        return theme_words
    return (0, 0, 0)


WHITE, BLACK = (255, 255, 255), (0, 0, 0)
# what a Mac's disabled words are drawn in
GREY = (128, 128, 128)


def mac_face(appearance, behind, disabled=False, bevelled=False):
    """OXTButton::getmacface: what a Mac draws under the name of a push
    button, an option menu or a pulldown, on a stack (or a panel) filled
    `behind`; None where that cannot be told and shows through."""
    if appearance != 'dark' and (not disabled or bevelled):
        return WHITE
    if behind is None:
        return None
    share = 20 if bevelled else 2 if appearance != 'dark' else 8 if disabled else 4
    return tuple(c + (255 - c) / share for c in behind)


def mac_name(appearance, behind, disabled=False, bevelled=False):
    """The model of the name on it, with no colour of its own: getlegacywords,
    and getreadablewords for a disabled one's grey."""
    face = mac_face(appearance, behind, disabled, bevelled)
    if disabled:
        if face is None or contrast(GREY, face) >= 2:
            return GREY
        return tuple((c + f) / 2 for c, f in zip(BLACK if is_light(face) else WHITE, face))
    name = WHITE if appearance == 'dark' else BLACK
    if appearance != 'dark' or face is None or contrast(name, face) >= 3:
        return name
    return BLACK


# Windows' dark mode (engine/src/windows-theme.cpp): white words, and a
# background of 32,32,32 for a field, a button and a window
DARK_THEME_WORDS, DARK_THEME_BACK = WHITE, (32, 32, 32)
# Windows' accent, its hilite colour by default
ACCENT = (0, 120, 215)


class TheRule(unittest.TestCase):
    def test_light_is_where_black_reads_better_than_white(self):
        # the luminance at which black and white have the same contrast
        self.assertAlmostEqual(math.sqrt(1.05 * 0.05) - 0.05, 0.179129, places=6)
        for grey in range(256):
            rgb = (grey, grey, grey)
            self.assertEqual(is_light(rgb), contrast(BLACK, rgb) > contrast(WHITE, rgb), rgb)

    def test_the_colours_of_seths_pc(self):
        # a field with a white background of its own: black, as LiveCode
        # Community drew it; it was white on white
        self.assertEqual(words('dark', DARK_THEME_WORDS, WHITE), BLACK)
        # the UI kit's card and a light panel
        self.assertEqual(words('dark', DARK_THEME_WORDS, (240, 242, 246)), BLACK)
        self.assertEqual(words('dark', DARK_THEME_WORDS, (225, 229, 236)), BLACK)

    def test_what_stays_as_it_was(self):
        # a stack with no colours: the dark appearance's own
        self.assertEqual(words('dark', DARK_THEME_WORDS, DARK_THEME_BACK), WHITE)
        # and so it is if a theme gave such a stack a light background (no
        # theme is asked: nothing from the control up has a colour)
        self.assertEqual(words('dark', DARK_THEME_WORDS, WHITE, own_back=False), WHITE)
        # a dark colour of the stack's own
        self.assertEqual(words('dark', DARK_THEME_WORDS, (40, 48, 64)), WHITE)
        # what the words are on cannot be told
        self.assertEqual(words('dark', DARK_THEME_WORDS, None), WHITE)
        # the light appearance, whatever the colour
        for back in (WHITE, (40, 48, 64), None):
            self.assertEqual(words('light', BLACK, back), BLACK)
        # a theme whose words are dark already
        self.assertEqual(words('dark', (20, 20, 20), WHITE), (20, 20, 20))

    def test_words_on_a_line_or_a_run_of_their_own(self):
        # what they are on is the line's or the run's own colour: a dark
        # line of a field with a white background keeps the appearance's
        # white words, as before (a review of #608 found them made black)
        self.assertEqual(words('dark', DARK_THEME_WORDS, WHITE, line_back=(40, 48, 64)), WHITE)
        # and a light line of a field with no colours has black ones, as
        # LiveCode Community drew them
        self.assertEqual(words('dark', DARK_THEME_WORDS, DARK_THEME_BACK, own_back=False,
                               line_back=(255, 240, 160)), BLACK)
        # in the light appearance nothing changes
        self.assertEqual(words('light', BLACK, WHITE, line_back=(40, 48, 64)), BLACK)

    def test_the_accent_is_light(self):
        # why a button's fill reversed to the hilite colour is left out
        # (getwordsbackcolor): Windows' accent counts as light, and a stack
        # with no colours at all would have had black words on it while a
        # button was pressed
        self.assertTrue(is_light(ACCENT))
        self.assertLess(contrast(BLACK, ACCENT) - contrast(WHITE, ACCENT), 0.2)


class ANameOnAMacsFace(unittest.TestCase):
    """A Mac's push buttons and menus are clear in the dark appearance, so a
    stack's light colour showed through them, under the appearance's white
    names (up to 0.2.10)."""
    GREYS = [(grey, grey, grey) for grey in range(256)]
    # the window's own colour in the dark appearance, and in the light one
    DARK_WINDOW, LIGHT_WINDOW = (37, 37, 37), (236, 236, 236)

    def test_on_a_light_colour_it_is_black(self):
        for behind in ((235, 222, 190), WHITE, (240, 240, 220), (170, 210, 170)):
            for bevelled in (False, True):
                self.assertLess(contrast(WHITE, mac_face('dark', behind, bevelled=bevelled)), 2, behind)
                self.assertEqual(mac_name('dark', behind, bevelled=bevelled), BLACK, behind)

    def test_what_stays_as_it_was(self):
        # on a stack with no colours, or a dark one, or where a picture is
        # behind it
        for behind in (self.DARK_WINDOW, (14, 17, 32), (30, 50, 110), None):
            self.assertEqual(mac_name('dark', behind), WHITE, behind)
        # and in the light appearance on any
        for behind in self.GREYS:
            self.assertEqual(mac_name('light', behind), BLACK)
        # a disabled one's grey, on either appearance's window
        self.assertEqual(mac_name('light', self.LIGHT_WINDOW, disabled=True), GREY)
        self.assertEqual(mac_name('dark', self.DARK_WINDOW, disabled=True), GREY)

    def test_only_a_name_that_is_hard_to_read_changes(self):
        for bevelled in (False, True):
            for behind in self.GREYS:
                face = mac_face('dark', behind, bevelled=bevelled)
                if mac_name('dark', behind, bevelled=bevelled) != WHITE:
                    self.assertLess(contrast(WHITE, face), 3, behind)
                    self.assertGreater(contrast(BLACK, face), 7, behind)
        # which is so from about the grey that a label's words are black on
        # (words)
        name = min(behind[0] for behind in self.GREYS if mac_name('dark', behind) == BLACK)
        label = min(behind[0] for behind in self.GREYS if words('dark', WHITE, behind) == BLACK)
        self.assertEqual((name, label), (114, 118))

    def test_only_a_grey_name_that_can_hardly_be_told_changes(self):
        for appearance in ('light', 'dark'):
            for behind in self.GREYS:
                face = mac_face(appearance, behind, disabled=True)
                name = mac_name(appearance, behind, disabled=True)
                if name != GREY:
                    self.assertLess(contrast(GREY, face), 2, behind)
                    self.assertGreater(contrast(name, face), 2.3, behind)
        # as on a dark stack in the light appearance
        self.assertLess(contrast(GREY, mac_face('light', (14, 17, 32), disabled=True)), 1.2)
        self.assertGreater(contrast(mac_name('light', (14, 17, 32), disabled=True),
                                    mac_face('light', (14, 17, 32), disabled=True)), 2.7)


class TheEngine(unittest.TestCase):
    def setUp(self):
        self.source = read('engine', 'src', 'object.cpp')
        self.legacy = c_function(self.source, 'OXTObject::getlegacywords')
        self.back = c_function(self.source, 'OXTObject::getwordsbackcolor')
        self.behind = c_function(self.source, 'OXTObject::getbehindcolor')
        self.inside = c_function(self.source, 'OXTObjectGetInside')
        self.fore = c_function(self.source, 'OXTObject::getforecolor')
        self.theme = c_function(self.source, 'OXTObject::getthemecolor')

    def test_declared_on_the_object(self):
        header = read('engine', 'src', 'object.h')
        self.assertIn('void getlegacywords(uint2 p_di, OXTContextType p_type, OXTColor &x_words);', header)
        self.assertIn('bool getwordsbackcolor(OXTContextType p_type, OXTColor &r_back, bool *r_from_owner = nil, '
                      'bool p_others = false);', header)
        self.assertIn('bool getbehindcolor(OXTContextType p_type, OXTColor &r_back, bool *r_from_owner = nil, '
                      'bool p_others = false);', header)

    def test_light_by_the_wcag_contrast(self):
        light = c_function(self.source, 'OXTObjectColorIsLight')
        self.assertIn('return OXTObjectColorLuminance(p_color) > 0.179129;', light)
        self.assertTrue(light.startswith('static bool OXTObjectColorIsLight(const OXTColor &p_color)'))

    def test_only_the_words_of_a_field_or_a_button(self):
        self.assertIn('if (p_di != DI_FORE && p_di != DI_PSEUDO_TEXT_COLOR && p_di != DI_PSEUDO_BUTTON_TEXT)\n'
                      '\t\treturn;', self.legacy)
        # not the list a menu shows, nor a field in a button (a combo box's)
        self.assertIn('if (getstate(CS_MENUFIELD) || !parent.IsValid() || parent -> gettype() == CT_BUTTON)\n'
                      '\t\t\treturn;', self.legacy)
        # not a menu's item, nor, but on a Mac, a menu or a tab panel
        self.assertIn('if (t_button -> getmenucontrol() != MENUCONTROL_NONE)\n\t\t\treturn;', self.legacy)
        self.assertIn('t_menu = getstyleint(flags) == F_MENU;\n'
                      '\t\tif (t_menu && !IsMacLFAM())\n\t\t\treturn;', self.legacy)
        self.assertIn('\telse\n\t\treturn;', self.legacy)
        # (which is a Mac's look only)
        self.assertRegex(read('engine', 'src', 'oxttheme.h'),
                         r'inline bool IsMacLFAM\(void\) \{ return [^\n]* == LF_NATIVEMAC; \}')

    def test_a_name_on_a_macs_face(self):
        # a push button or a menu whose face the Mac draws, and a pulldown
        # that has none, on what is behind it (a panel too)
        body = self.legacy
        asked = body.index(
            '\telse if (t_button != nil &&\n'
            '\t         (t_button -> getmacface(p_type, t_back, t_face_from_owner) ||\n'
            '\t          (t_menu && t_button -> getmenumode() == WM_PULLDOWN && '
            'getwordsbackcolor(p_type, t_back, nil, true))))\n')
        # changes only where the white can hardly be read; a disabled one is
        # grey, and a combo box's name is in its field
        self.assertIn('\t\tif ((flags & F_DISABLED) || (t_menu && t_button -> getmenumode() == WM_COMBO) ||\n'
                      '\t\t    OXTObjectColorContrast(x_words, t_back) >= 3.0)\n\t\t\treturn;\n'
                      '\t}\n\telse if (t_menu)\n\t\treturn;\n\telse\n\t{\n', body[asked:])
        self.assertLess(asked, body.index('if (!OXTObjectColorIsLight(t_back))'))
        # off a Mac a push button has no such face, and is judged as before
        face = c_function(read('engine', 'src', 'facecolors-nomac.cpp'), 'OXTButton::getmacface')
        self.assertTrue(face.endswith('\n\tr_from_owner = false;\n\treturn false;\n}'), face[-60:])

    def test_black_only_for_light_words_on_a_light_colour_in_the_dark_appearance(self):
        body = self.legacy
        light_words = body.index('if (!OXTObjectColorIsLight(x_words))\n\t\treturn;')
        told = body.index('if (!getwordsbackcolor(p_type, t_back, nil, t_others))\n\t\t\treturn;')
        back = body.index('\tif (!OXTObjectColorIsLight(t_back))\n\t\treturn;')
        dark = body.index('if (t_appearance != kOXTSystemAppearanceDark)\n\t\treturn;')
        black = body.index('x_words = OXTscreen -> getblack();')
        self.assertLess(told, back)
        self.assertLess(max(light_words, back, dark), black)
        self.assertIn('OXTscreen -> getsystemappearance(t_appearance);', body)
        # nothing else is written, but on a Mac in a window that takes a
        # colour from the stack that owns its own (test_inherited_stack_colours)
        self.assertEqual(body.count('x_words ='), 2)
        self.assertIn('if (getreadablewords(p_di, p_type, &x_words, t_readable_words))\n\t{\n'
                      '\t\tx_words = t_readable_words;\n\t\treturn;\n\t}', body)

    def test_a_stack_with_no_background_colour_keeps_the_theme_words(self):
        # nothing from the control up to its stack has a background colour
        # or pattern: the words are the theme's before getwordsbackcolor or
        # the appearance is asked, the way a stack with no colours is drawn
        # whatever its theme's backgrounds are
        body = self.legacy
        walk = body.index('for (OXTObject *t_object = this; t_object != nil && t_object != OXTdispatcher; '
                          't_object = t_object -> getparent())')
        own = body.index('if (t_object -> getcindex(DI_BACK, t_index) || t_object -> getpindex(DI_BACK, t_index))')
        early = body.index('if (!t_own_back)\n\t\t\treturn;')
        self.assertLess(walk, own)
        self.assertLess(own, early)
        self.assertLess(early, body.index('getwordsbackcolor(p_type, t_back, nil, t_others)'))
        self.assertLess(early, body.index('getsystemappearance(t_appearance)'))
        self.assertEqual(body.count('t_own_back = true;'), 1)
        # the walk is the chain getforecolor inherits along, which stops
        # at the dispatcher too (the Mac's stops at the stack: the walk
        # then asks more often, never less)
        self.assertIn('if (parent && parent != OXTdispatcher)\n', self.fore)

    def test_words_on_a_line_or_a_run_are_judged_on_its_colour(self):
        # while a line or a run with a backgroundColor of its own is drawn,
        # or read for a chunk's effective foregroundColor, the field says
        # what its words are on; getlegacywords takes that before anything
        # else, and only without it looks at the control and what is under
        # it (the stack with no colours among them)
        body = self.legacy
        override = body.index('t_words_back = static_cast<OXTField *>(this) -> getwordsback();')
        taken = body.index('if (t_words_back != nil)\n\t\tt_back = *t_words_back;\n\telse if (')
        self.assertLess(override, taken)
        self.assertLess(taken, body.index('bool t_own_back = false;'))
        self.assertLess(taken, body.index('getwordsbackcolor(p_type, t_back, nil, t_others)'))
        header = read('engine', 'src', 'field.h')
        self.assertIn('const OXTColor *m_words_back;', header)
        self.assertIn('const OXTColor *getwordsback(void) const\n\t{\n\t\treturn m_words_back;\n\t}', header)
        self.assertIn('const OXTColor *t_old = m_words_back;\n\t\tm_words_back = p_back;\n\t\treturn t_old;', header)
        # nil in both of the field's constructors
        field = read('engine', 'src', 'field.cpp')
        for name in ('OXTField::OXTField()', 'OXTField::OXTField(const OXTField &fref) : OXTControl(fref)'):
            start = field.index(name)
            self.assertIn('m_words_back = nil;', field[start:field.index('\n}\n', start)], name)

    def test_a_line_and_a_run_say_what_their_words_are_on(self):
        # OXTParagraph::draw, after it fills its own colour and until its
        # lines are drawn; OXTBlock::draw, from its own colour until it is
        # drawn; each puts back what was there, and nothing returns between
        paragraph = c_function(read('engine', 'src', 'fieldtext-painting.cpp'), 'OXTParagraph::draw')
        fill = paragraph.index('OXTParagraphFillRect(dc, t_inner_border_rect . x, t_inner_border_rect . y, '
                               't_inner_border_rect . width, t_inner_border_rect . height);')
        set_ = paragraph.index('t_old_words_back = parent -> setwordsback(&t_words_back);')
        lines = paragraph.index('lptr->draw(dc, t_current_x,')
        loop_end = paragraph.index('while (lptr != lines);')
        put_back = paragraph.index('if (t_has_words_back)\n\t\tparent -> setwordsback(t_old_words_back);')
        self.assertLess(fill, set_)
        self.assertLess(set_, lines)
        self.assertLess(loop_end, put_back)
        self.assertNotIn('return', paragraph[set_:put_back])
        block = c_function(read('engine', 'src', 'fieldtext-painting.cpp'), 'OXTBlock::draw')
        set_ = block.index('t_old_words_back = f -> setwordsback(atts -> backcolor);')
        normal = block.index('setcolorfornormaltext(dc, t_foreground_color);')
        put_back = block.index('f -> setwordsback(t_old_words_back);\n\t\tdc->setbackground(OXTscreen->zero_pixel);')
        self.assertLess(set_, normal)
        self.assertLess(normal, put_back)
        self.assertNotIn('return', block[set_:put_back])
        self.assertIn('if (flags & F_HAS_BACK_COLOR)\n\t{\n\t\tdc->setbackground(*atts->backcolor);\n'
                      '\t\tt_old_words_back = f -> setwordsback(atts -> backcolor);', block)

    def test_a_chunks_effective_foregroundColor_is_its_words_colour(self):
        source = read('engine', 'src', 'exec-interface-field-chunk.cpp')
        chunk = c_function(source, 'OXTField::GetEffectiveForeColorOfCharChunk')
        self.assertIn('&OXTBlock::GetEffectiveForeColor, true, t_default_color, r_mixed, r_color);', chunk)
        self.assertNotIn('&OXTBlock::GetForeColor,', chunk)
        run = c_function(source, 'OXTBlock::GetEffectiveForeColor')
        own = run.index('if (getcolor(t_color_ptr))')
        its_back = run.index('if (!getbackcolor(t_back_ptr))')
        line_back = run.index('if (!parent -> getownbackcolor(t_back))')
        unset = run.index('r_color . name = OXTValueRetain(kOXTEmptyString);')
        set_ = run.index('t_field -> setwordsback(t_back_ptr);')
        asked = run.index('t_field -> GetEffectiveForeColor(ctxt, r_color);')
        put_back = run.index('t_field -> setwordsback(t_old_words_back);')
        self.assertLess(own, its_back)
        self.assertLess(its_back, line_back)
        self.assertLess(line_back, unset)
        self.assertLess(unset, set_)
        self.assertLess(set_, asked)
        self.assertLess(asked, put_back)
        # the line's colour as OXTParagraph::draw fills it
        painting = read('engine', 'src', 'fieldtext-painting.cpp')
        self.assertIn('if (attrs == nil || (attrs -> flags & PA_HAS_BACKGROUND_COLOR) == 0)\n\t\treturn false;\n'
                      '\tOXTColorSetPixel(r_color, attrs -> background_color);',
                      c_function(painting, 'OXTParagraph::getownbackcolor'))
        self.assertIn('OXTColorSetPixel(t_color, attrs -> background_color);',
                      c_function(painting, 'OXTParagraph::draw'))

    def test_getforecolor_asks_after_every_colour_of_the_users_own(self):
        # its own colour or pattern, the disabled grey, and every colour or
        # pattern it inherits are found before the theme's
        inherit = self.fore.index('return parent->getforecolor(p_di, rev, hilite, c, r_pattern, x, y, dc_type, o, selected, '
                                  'past_patterns);')
        theme = self.fore.index('if (o->getthemecolor(t_which, p_di, rev, dc_type, selected, c))\n        return True;')
        end = self.fore.index('if (di == DI_FORE && !rev && !selected)\n'
                              '\t\to -> getlegacywords(p_di, dc_type, c);\n\treturn True;\n}')
        self.assertLess(inherit, theme)
        self.assertLess(theme, end)
        self.assertEqual(self.fore.count('getlegacywords('), 1)
        # the theme's colour, as it is returned
        self.assertEqual(self.theme.count('getlegacywords('), 1)
        found = self.theme.index('if (!OXTPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, '
                                 't_theme_prop, r_color))\n        return false;\n')
        words = self.theme.index('if (p_which == P_FORE_COLOR && !p_selected && !p_reversed)\n'
                                 '        getlegacywords(p_di, p_type, r_color);\n    return true;\n}')
        self.assertLess(found, words)

    def test_the_effective_foregroundColor_is_the_colour_drawn(self):
        source = read('engine', 'src', 'exec-interface-object.cpp')
        get = c_function(source, 'OXTObject::GetColor')
        self.assertIn('if (OXTPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, '
                      't_control_prop, t_color))\n                {', get)
        call = 'if (which == P_FORE_COLOR)\n                        getlegacywords(DI_FORE, CONTEXT_TYPE_SCREEN, t_color);'
        self.assertIn(call, get)
        self.assertLess(get.index(call), get.index('r_color.color = t_color;'))
        # only where nothing up to the stack has a colour of its own
        self.assertLess(get.index('t_found = parent -> GetColor(ctxt, which, effective, r_color, true);'),
                        get.index(call))

    def test_a_fields_fill_as_the_field_draws_it(self):
        painting = read('engine', 'src', 'fieldtext-painting.cpp')
        draw = c_function(painting, 'OXTField::drawrect')
        self.assertRegex(draw, r'\n\t+setfillforeground\(dc\);\n\t+dc->fillrect\(t_fill_rect\);')
        colour = c_function(painting, 'OXTField::setfillforeground')
        fill = c_expression(re.search(r'setforeground\(dc, DI_BACK, False, ([^;]*)\);', colour).group(1))
        mine = c_expression(the_expression(self.back, 'Boolean t_hilite'))
        for env in every_state():
            self.assertEqual(bool(eval(fill, env)), bool(eval(mine, env)), env)
        self.assertIn('return getforecolor(DI_BACK, False, t_hilite, r_back, t_pattern, t_x, t_y, p_type, this) '
                      '&& t_pattern == nil;', self.back)

    def test_a_buttons_fill_as_the_button_draws_it(self):
        # OXTButton::drawbackground's t_fill_rev and t_fill_hilite, and the
        # loff, white and indicator they are made of (OXTButton::drawbutton
        # and OXTButton::draw), against getwordsbackcolor's,
        # for every state of a button that is not a menu (so macoption, a
        # Mac option menu, is false)
        source = read('engine', 'src', 'buttondraw.cpp')
        draw = ''.join(c_function(source, 'OXTButton::' + name) for name in ('draw', 'drawbutton', 'drawbackground'))
        draw = re.sub(r'\bd\.', '', draw)
        at = draw.index('loff = 1;')
        draw_loff = c_expression(draw[draw.rindex('if (', 0, at) + 2:at])
        draw_indicator = c_expression(the_expression(draw, 'indicator').replace('getstyleint(flags)', 'style'))
        draw_white = c_expression(the_expression(draw, 'white'))
        draw_rev = c_expression(the_expression(draw, 'bool t_fill_rev'))
        draw_hilite = c_expression(the_expression(draw, 'bool t_fill_hilite'))
        my_indicator = c_expression(the_expression(self.back, 'bool t_indicator'))
        my_loff = c_expression(the_expression(self.back, 'bool t_loff'))
        my_white = c_expression(the_expression(self.back, 'bool t_white'))
        my_rev = c_expression(the_expression(self.back, 'bool t_fill_rev'))
        my_hilite = c_expression(the_expression(self.back, 'bool t_fill_hilite'))
        reversed_states = 0
        for env in every_state():
            env.update(macoption=False, t_isvista=False, menumode=CONSTANTS['WM_PULLDOWN'])
            env['indicator'] = bool(eval(draw_indicator, env))
            env['loff'] = 1 if eval(draw_loff, env) else 0
            env['white'] = bool(eval(draw_white, env))
            env['t_indicator'] = bool(eval(my_indicator, env))
            env['t_loff'] = bool(eval(my_loff, env))
            env['t_white'] = bool(eval(my_white, env))
            self.assertEqual(env['t_indicator'], env['indicator'])
            self.assertEqual(env['t_loff'], env['loff'] == 1, env)
            self.assertEqual(env['t_white'], env['white'], env)
            rev = bool(eval(draw_rev, env))
            self.assertEqual(bool(eval(my_rev, env)), rev, env)
            self.assertEqual(bool(eval(my_hilite, env)), bool(eval(draw_hilite, env)), env)
            reversed_states += rev
        # (both ways happen)
        self.assertGreater(reversed_states, 0)

    def test_a_checked_check_box_is_not_reversed(self):
        # the dark switch check's Tick: checked, filled, no icon, on Windows
        back = self.back
        env = dict(CONSTANTS, state=CONSTANTS['CS_HILITED'],
                   flags=CONSTANTS['F_HILITE_FILL'] | CONSTANTS['F_SHOW_BORDER'] | CONSTANTS['F_3D'],
                   look=CONSTANTS['LF_WIN95'], t_style=CONSTANTS['F_CHECK'])
        env['t_indicator'] = bool(eval(c_expression(the_expression(back, 'bool t_indicator')), env))
        env['t_loff'] = bool(eval(c_expression(the_expression(back, 'bool t_loff')), env))
        env['t_white'] = bool(eval(c_expression(the_expression(back, 'bool t_white')), env))
        self.assertFalse(eval(c_expression(the_expression(back, 'bool t_fill_rev')), env))
        # and a pressed rectangle button is
        env.update(t_style=CONSTANTS['F_RECTANGLE'], t_indicator=False)
        self.assertTrue(eval(c_expression(the_expression(back, 'bool t_fill_rev')), env))

    def test_a_buttons_fill_that_cannot_be_told_keeps_the_words(self):
        # the theme's face of a push button with no colour of its own
        self.assertIn('if (standardbtn() && !getcindex(DI_BACK, i) && !getpindex(DI_BACK, i))\n\t\t\t\treturn false;',
                      self.back)
        # a fill reversed to the hilite colour
        self.assertIn('if (t_fill_rev)\n\t\t\t\treturn false;', self.back)
        # the web theme's face, as the draw takes it
        self.assertIn('if (!t_fill_hilite && static_cast<OXTButton *>(this) -> getwebthemeface(p_type, r_back))\n'
                      '\t\t\t\treturn true;', self.back)
        self.assertIn('return getforecolor(DI_BACK, False, t_fill_hilite, r_back, t_pattern, t_x, t_y, p_type, this) '
                      '&& t_pattern == nil;', self.back)
        # a pattern cannot be told, wherever it is
        self.assertEqual(self.back.count('&& t_pattern == nil;'), 2)
        self.assertIn(' || t_pattern != nil)\n\t\treturn kOXTObjectUnderlayOther;\n\treturn kOXTObjectUnderlayColor;\n}',
                      self.inside)
        self.assertIn('if (t_underlay != kOXTObjectUnderlayNone)\n\t\t\treturn t_underlay == kOXTObjectUnderlayColor;',
                      self.behind)

    def test_a_transparent_control_is_on_its_group_or_card(self):
        # (it is asked once the control has said that it fills nothing)
        self.assertTrue(self.back.endswith('\t\treturn false;\n\t}\n\n'
                                           '\treturn getbehindcolor(p_type, r_back, r_from_owner, p_others);\n}'))
        # from the first above it up, until one says what it is
        loop = self.behind[self.behind.index('for (OXTObject *t_parent = parent; t_parent != nil; '
                                             't_parent = t_parent -> getparent())'):]
        self.assertIn('if (t_underlay == kOXTObjectUnderlayNone)\n'
                      '\t\t\tt_underlay = OXTObjectGetInside(t_parent, p_type, r_back, r_from_owner);', loop)
        # a menu bar's group is the theme's
        self.assertIn('p_object -> hasname(p_object -> getstack() -> getmenubar()))\n'
                      '\t\t\treturn kOXTObjectUnderlayOther;', self.inside)
        # a group that fills nothing is passed over, and so is one whose
        # frame the theme draws (OXTGroup::draw)
        self.assertIn('if (!(t_flags & F_OPAQUE))\n\t\t\treturn kOXTObjectUnderlayNone;', self.inside)
        self.assertIn('OXTThemeGetCurrent() -> iswidgetsupported(WTHEME_TYPE_GROUP_FRAME))\n'
                      '\t\t\treturn kOXTObjectUnderlayNone;', self.inside)
        group = c_function(read('engine', 'src', 'group.cpp'), 'OXTGroup::draw')
        self.assertIn('OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_GROUP_FRAME) )', group)
        # the card as it fills its background (OXTCard::drawbackground)
        card = c_function(read('engine', 'src', 'card.cpp'), 'OXTCard::drawbackground')
        self.assertIn('t_hilite = OXTThemeGetLook() == LF_WIN95 && (wm == WM_COMBO || wm == WM_OPTION);', card)
        self.assertIn('t_hilite = OXTThemeGetLook() == LF_WIN95 && (t_mode == WM_COMBO || t_mode == WM_OPTION);', self.inside)
        # anything else (not on a card) cannot be told
        self.assertIn('if (t_parent -> gettype() != CT_GROUP && t_parent -> gettype() != CT_CARD)\n'
                      '\t\t\treturn false;', loop)

    def test_another_control_under_the_words_is_seen_on_a_mac_only(self):
        # Windows, Linux and the web judge the words of a label on a panel
        # by the card or the group behind both, as they did
        # (test_inherited_stack_colours has the Mac's)
        self.assertIn('\t\tbool t_others = false;\n'
                      '#if defined(_MACOSX) && !defined(_SERVER)\n'
                      '\t\tgetstack() -> getcolorsource(DI_BACK, t_others);\n'
                      '#endif\n', self.legacy)
        looks = self.behind.index('t_underlay = OXTObjectGetUnderlays(')
        asked = self.behind.index('if (p_others)\n\t\t{\n')
        self.assertLess(asked, looks)
        self.assertLess(looks, self.behind.index('\n\t\t}\n', asked))
        self.assertEqual(self.source.count('OXTObjectGetUnderlays('), 4)


class TheCheck(unittest.TestCase):
    def test_the_dark_switch_check_measures_it(self):
        # (tools/ci/tests/test_dark_switch_check.py tests the check itself)
        script = read('tools', 'ci', 'dark-switch-check.livecodescript')
        self.assertIn("LEGACY = ('Paper', 'Label', 'Key', 'Tick')", read('tools', 'ci', 'dark_switch_check.py'))
        self.assertIn('set the backgroundColor of field "Paper" to "255,255,255"', script)
        self.assertIn('set the hilite of button "Tick" to true', script)
        # and a white field's dark line keeps light words (DARK_OWN)
        self.assertIn("DARK_OWN = ('Night', 'Shade')", read('tools', 'ci', 'dark_switch_check.py'))
        self.assertIn('set the backgroundColor of line 1 of field "Shade" to "40,48,64"', script)
        # the build's own package is checked in both appearances
        self.assertIn('getlegacywords', read('.github', 'workflows', 'build-windows.yml'))


if __name__ == '__main__':
    unittest.main()
