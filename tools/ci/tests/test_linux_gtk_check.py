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

"""tools/ci/linux_gtk_check.py: how it judges what an engine loaded, said, gave
to the programs it started and drew, and that both Linux workflows run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import os
import re
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.dirname(HERE))

import linux_gtk_check as lgc  # noqa: E402

MAPS = '''\
00400000-01b2c000 r-xp 00000000 08:01 123 /opt/OXT-Beyond/Runtime/Linux/x86-64/Standalone
7f10a0000000-7f10a0021000 rw-p 00000000 00:00 0
7f10b2c00000-7f10b2f00000 r-xp 00000000 08:01 456 /usr/lib/x86_64-linux-gnu/%s
7f10b3000000-7f10b30f0000 r-xp 00000000 08:01 457 /usr/lib/x86_64-linux-gnu/%s
7ffc5b3c1000-7ffc5b3e2000 rw-p 00000000 00:00 0 [stack]
'''
GTK2 = MAPS % ('libgtk-x11-2.0.so.0.2400.33', 'libgdk-x11-2.0.so.0.2400.33')
GTK3 = MAPS % ('libgtk-3.so.0.2409.32', 'libgdk-3.so.0.2409.32')


def failed(results):
    return [what for ok, what, _ in results if not ok]


class JudgeTest(unittest.TestCase):
    def test_each_gtk_by_itself(self):
        for gtk, maps in ((2, GTK2), (3, GTK3)):
            names = lgc.loaded_libraries(maps)
            self.assertEqual(len(names), 3)
            self.assertEqual(failed(lgc.library_checks(names, gtk)), [])
            self.assertEqual(len(failed(lgc.library_checks(names, 5 - gtk))), 3)

    def test_both_at_once_fails(self):
        names = lgc.loaded_libraries(GTK2 + GTK3)
        self.assertEqual(failed(lgc.library_checks(names, 2)), ['and nothing of GTK 3'])
        self.assertEqual(failed(lgc.library_checks(names, 3)), ['and nothing of GTK 2'])

    def test_what_gtk_says(self):
        self.assertEqual(lgc.warnings('Gtk-Message: 16:29:54.770: Failed to load module "canberra-gtk-module"\n'
                                      '(Standalone:17): Gtk-WARNING **: 16:29:54.770: GtkSpinButton: setting an '
                                      'adjustment with non-zero page size is deprecated\n'), [])
        for line in ("(Standalone:17): Gdk-CRITICAL **: 16:29:54.770: gdk_window_get_width: assertion 'GDK_IS_WINDOW'",
                     '(Standalone:17): Gtk-WARNING **: 16:29:54.770: Theme parsing error',
                     'dbind-WARNING **: 16:29:54.770: AT-SPI: Error retrieving accessibility bus address',
                     '(Standalone:17): GLib-GObject-CRITICAL **: 11:28:53.101: Attempting to freeze the notification '
                     'queue for object GtkButton[0x3ee7e50]'):
            self.assertEqual(lgc.warnings('a line\n' + line + '\n'), [line])
        # (GTK 2 with a newer GLib, as it ends)
        self.assertEqual(lgc.warnings(
            '(Standalone:17): GLib-GObject-CRITICAL **: 11:28:53.101: Attempting to thaw the notification queue for '
            'object GtkSettings[0x3ee7e50]; Property notification does not work during instance finalization.\n'), [])

    def test_the_environment_of_what_it_starts(self):
        given = {'PATH': '/bin', 'HOME': '/home/me'}
        lines = ['CONTROLS 10', 'ENV PATH=/bin', 'ENV HOME=/home/me', 'ENV PWD=/tmp', 'ENV _=/usr/bin/env', 'READY']
        self.assertTrue(lgc.environment_check(given, lines)[0])
        for changed, told in ((lines + ['ENV NO_AT_BRIDGE=1'], 'NO_AT_BRIDGE was (not there), and is 1'),
                              (lines[:2] + lines[3:], 'HOME was /home/me, and is (not there)'),
                              (lines[:1] + ['ENV PATH=/usr/bin:/bin'] + lines[2:], 'PATH was /bin, and is /usr/bin:/bin'),
                              (['READY'], '')):
            ok, _, detail = lgc.environment_check(given, changed)
            self.assertFalse(ok)
            self.assertIn(told, detail)

    def test_the_visual_of_its_window(self):
        def said(visual, colormap):
            return ('\nxwininfo: Window id: 0x40000b "Themed"\n\n  Depth: 24\n  Visual: %s\n  Visual Class: TrueColor\n'
                    '  Border width: 0\n  Class: InputOutput\n  Colormap: %s (installed)\n' % (visual, colormap))
        screen = said('0x21', '0x20')
        self.assertTrue(lgc.visual_check(screen, said('0x21', '0x20'))[0])
        for window in (said('0x1cf', '0x400002'), said('0x21', '0x400002'), 'xwininfo: error: No window with id 0x4'):
            self.assertFalse(lgc.visual_check(screen, window)[0])
        self.assertFalse(lgc.visual_check('', '')[0])

    def test_the_visual_of_a_window_that_is_composited(self):
        window = '\n  Depth: 32\n  Visual: 0x%x\n  Visual Class: TrueColor\n'
        self.assertTrue(lgc.composited_check(0x40, window % 0x40)[0])
        for alpha, said in ((0x40, window % 0x213), (None, window % 0x21), (0x40, 'xwininfo: error: No window'), (0x4, window % 0x40)):
            self.assertFalse(lgc.composited_check(alpha, said)[0])

    def test_the_folders_it_is_given_leave_out_the_systems(self):
        folders = lgc.GIVEN['XDG_DATA_DIRS'].split(':')
        self.assertIn('', folders)
        for system in ('/usr/share', '/usr/local/share'):
            self.assertNotIn(system, [folder.rstrip('/') for folder in folders])


class PathsTest(unittest.TestCase):
    def test_what_came_of_what_was_typed(self):
        wanted = ['/tmp/one.txt', '/home/me/two.txt', '/tmp/three']
        lines = ['READY', 'PATH /tmp/one.txt|', 'CLOSED path', 'PATH /home/me/two.txt|', 'CLOSED paths',
                 'PATH /tmp/three|', 'CLOSED place']
        self.assertTrue(lgc.paths_check(wanted, lines)[0])
        for at, came in ((1, 'PATH |'), (1, 'PATH |Cancel'), (3, 'PATH /home/me|'), (5, 'PATH /tmp/three/|'), (5, '')):
            ok, _, detail = lgc.paths_check(wanted, lines[:at] + [came] + lines[at + 1:])
            self.assertFalse(ok)
            self.assertIn('/home/me/two.txt', detail)
        self.assertFalse(lgc.paths_check(wanted, [])[0])

    def test_both_gtks_are_told_to_show_their_field_for_names(self):
        with tempfile.TemporaryDirectory() as home:
            lgc.write_with_names(home)
            for name in ('gtk-2.0/gtkfilechooser.ini', 'glib-2.0/settings/keyfile'):
                with open(os.path.join(home, '.config', name), encoding='utf-8') as f:
                    self.assertIn('filename-entry', f.read())


RECTS = {
    'Field': (10, 10, 70, 40), 'Coloured': (80, 10, 140, 40), 'List': (150, 10, 210, 40), 'Combo': (220, 10, 280, 40),
    'Clear': (10, 50, 70, 80), 'Slider true': (80, 50, 160, 76), 'Slider false': (80, 80, 160, 106),
    'Upright true': (170, 50, 196, 130), 'Upright false': (200, 50, 226, 130),
    'Low': (80, 110, 160, 130), 'Lower': (80, 134, 160, 150), 'Narrow': (240, 50, 256, 130),
    'Menu true': (10, 100, 70, 124), 'Menu false': (10, 130, 70, 154),
    'Box': (260, 50, 284, 70), 'Dot': (260, 72, 284, 92), 'Arrows': (260, 96, 280, 120), 'Bar': (170, 134, 186, 174),
    'Bar off': (190, 134, 206, 174),
}
WHITE, GREY, BLACK = (255, 255, 255), (180, 180, 180), (20, 20, 20)


class TypingTest(unittest.TestCase):
    def test_letters_that_are_not_there(self):
        self.assertEqual(lgc.letters_lost('thequickbrown', 'thequickbrown'), 0)
        self.assertEqual(lgc.letters_lost('thequickbrown', 'thquickbrow'), 2)
        self.assertEqual(lgc.letters_lost('thequickbrown', ''), 13)

    def test_another_name(self):
        self.assertEqual(lgc.letters_lost('thequickbrown', 'start'), 13)


class FilesTest(unittest.TestCase):
    """What is made of the lines about the files that were chosen"""
    ALL = ['CHOSEN ' + name for _, name in lgc.FILES] + ['RESULT']
    ONE = ['CHOSEN ' + lgc.FILES[0][1], 'RESULT']

    def passed(self, lines, exit_code=0):
        return [ok for ok, _, _ in lgc.files_checks(['READY'] + lines, exit_code)]

    def test_as_it_should_be(self):
        self.assertEqual(self.passed(self.ALL + ['CLOSED files'] + self.ONE), [True, True, True])

    def test_a_program_that_ended(self):
        self.assertEqual(self.passed([], 255), [False, False, False])

    def test_a_file_that_is_not_there(self):
        self.assertEqual(self.passed(self.ALL[1:] + self.ONE), [False, True, True])

    def test_a_choice_that_counts_as_none(self):
        self.assertEqual(self.passed(self.ALL + ['RESULT cancel']), [True, False, True])


class Painter:
    """Makes a picture of the card, control by control."""

    def __init__(self, width=290, height=180):
        self.width, self.height = width, height
        self.rgba = bytearray(bytes(lgc.CARD + (255,)) * (width * height))

    def fill(self, rect, colour, by=0):
        """The rect, less by points at each side."""
        left, top, right, bottom = rect
        for y in range(top + by, bottom - by):
            start = (y * self.width + left + by) * 4
            self.rgba[start:start + (right - left - 2 * by) * 4] = bytes(colour + (255,)) * (right - left - 2 * by)

    def field(self, name, inside=WHITE, gap=0):
        self.fill(RECTS[name], GREY)
        self.fill(RECTS[name], lgc.CARD, 1)
        if inside is not None:
            self.fill(RECTS[name], inside, 1 + gap)

    def slider(self, name, knob=True, across=None):
        """In the middle of the slider, or of the first across points of it."""
        left, top, right, bottom = RECTS[name]
        lies = right - left > bottom - top
        across = across or (bottom - top if lies else right - left)
        x, y = ((left + right) // 2, top + across // 2) if lies else (left + across // 2, (top + bottom) // 2)
        self.fill((left, y - 2, right, y + 2) if lies else (x - 2, top, x + 2, bottom), GREY)
        if knob:
            half = min(20, across) // 2
            self.fill((x - half, y - half, x + half, y + half), WHITE)

    def menu(self, name, arrow=BLACK):
        left, top, right, bottom = RECTS[name]
        self.fill(RECTS[name], WHITE)
        self.fill((right - 16, top + 8, right - 8, bottom - 10), arrow)

    def box(self, name, colour=GREY):
        left, top, _, bottom = RECTS[name]
        middle = (top + bottom) // 2
        self.fill((left + 4, middle - 6, left + 16, middle + 6), colour)

    def arrows(self, name, up=BLACK, down=BLACK):
        left, top, right, bottom = RECTS[name]
        self.fill(RECTS[name], WHITE)
        self.fill((left + 6, top + 5, right - 6, top + 8), up)
        self.fill((left + 6, bottom - 8, right - 6, bottom - 5), down)

    def bar(self, name, by=4, right_by=None, colour=GREY):
        """A track, and a thumb in its upper half: by points from its sides."""
        left, top, right, bottom = RECTS[name]
        self.fill(RECTS[name], WHITE)
        self.fill((left + by, top, right - (by if right_by is None else right_by), (top + bottom) // 2), colour)

    def picture(self):
        return lgc.Picture(self.width, self.height, bytes(self.rgba), RECTS)


def painted(**faults):
    """A picture with everything as it should be, but for what is given."""
    p = Painter()
    for name in ('Field', 'Coloured', 'List', 'Combo'):
        p.field(name, gap=faults.get('gap', 0) if name == faults.get('field', name) else 0)
    p.field('Clear', inside=faults.get('clear'))
    for name in ('Slider true', 'Slider false', 'Upright true', 'Upright false'):
        p.slider(name, knob=name != faults.get('no_knob'))
    for name in ('Low', 'Lower', 'Narrow'):
        p.slider(name, across=26 if name == faults.get('cut_off') else None)
    p.menu('Menu true')
    p.menu('Menu false', faults.get('disabled_arrow', (150, 150, 150)))
    for name in ('Box', 'Dot'):
        p.box(name, lgc.CARD if name == faults.get('no_box') else GREY)
    p.arrows('Arrows', *faults.get('arrows', ()))
    p.bar('Bar', *faults.get('thumb', ()))
    p.bar('Bar off', colour=faults.get('disabled_thumb', (215, 215, 215)))
    return p.picture()


class LookTest(unittest.TestCase):
    """What the check sees in a picture of the card."""

    def test_as_it_should_be(self):
        self.assertEqual(failed(lgc.look_checks(painted())), [])

    def test_a_strip_of_the_card_in_a_field(self):
        for name, what in (('Field', 'a field'), ('Coloured', 'a field of its own colour'), ('List', 'a list'),
                           ('Combo', 'a combo box')):
            for gap in (1, 2):
                picture = painted(field=name, gap=gap)
                self.assertEqual(lgc.card_inside(picture, name), dict.fromkeys(('left', 'top', 'right', 'bottom'), gap))
                self.assertEqual(failed(lgc.look_checks(picture)), ['%s is filled up to its frame' % what])

    def test_a_strip_at_one_side(self):
        p = Painter()
        p.field('Field')
        left, top, right, bottom = RECTS['Field']
        p.fill((right - 3, top + 1, right - 1, bottom - 1), lgc.CARD)
        self.assertEqual(lgc.card_inside(p.picture(), 'Field'), {'right': 2})

    def test_a_line_that_is_not_at_the_edge(self):
        """Some themes have a field's line a point or two in."""
        p = Painter()
        p.fill(RECTS['Field'], GREY, 2)
        p.fill(RECTS['Field'], WHITE, 3)
        self.assertEqual(lgc.card_inside(p.picture(), 'Field'), {})

    def test_a_field_that_was_not_drawn(self):
        self.assertEqual(lgc.card_inside(Painter().picture(), 'Field'),
                         dict.fromkeys(('left', 'top', 'right', 'bottom'), 14))

    def test_a_field_that_is_not_opaque(self):
        what = ['a field that is not opaque is a frame around the card']
        self.assertEqual(failed(lgc.look_checks(painted(clear=WHITE))), what)
        blank = painted()
        blank.rects = dict(RECTS, Clear=(230, 60, 285, 90))
        self.assertEqual(failed(lgc.look_checks(blank)), what)

    def test_a_slider_without_its_knob(self):
        for name, what in (('Slider true', 'an enabled slider has its knob'),
                           ('Slider false', 'a disabled slider has its knob'),
                           ('Upright true', 'an enabled slider that stands has its knob'),
                           ('Upright false', 'a disabled slider that stands has its knob')):
            picture = painted(no_knob=name)
            self.assertEqual(lgc.knob_and_track(picture, name), (4, 4))
            self.assertEqual(failed(lgc.look_checks(picture)), [what])
        self.assertEqual(lgc.knob_and_track(painted(), 'Slider false'), (20, 4))
        self.assertEqual(lgc.knob_and_track(painted(), 'Upright false'), (20, 4))

    def test_a_low_slider_whose_knob_is_cut_off(self):
        for name, what, off in (('Low', 'a low slider has all of its knob', [3, 6]),
                                ('Lower', 'a lower slider has all of its knob', [3, 10]),
                                ('Narrow', 'a narrow slider that stands has all of its knob', [3, 10])):
            self.assertEqual(lgc.off_center(painted(), name), [0, 0])
            picture = painted(cut_off=name)
            self.assertEqual(lgc.off_center(picture, name), off)
            self.assertEqual(failed(lgc.look_checks(picture)), [what])
        self.assertEqual(lgc.off_center(Painter().picture(), 'Low'), [])
        self.assertIn('a low slider has all of its knob', failed(lgc.look_checks(Painter().picture())))

    def test_the_arrow_of_a_disabled_menu(self):
        what = ["the arrow of a disabled option menu is fainter than an enabled one's"]
        for arrow in (BLACK, WHITE):
            self.assertEqual(failed(lgc.look_checks(painted(disabled_arrow=arrow))), what)

    def test_a_box_that_is_off(self):
        """Where a theme's box is a picture, only one that was on had any."""
        for name, what in (('Box', 'a check box that is off is seen'), ('Dot', 'a radio button that is off is seen')):
            self.assertEqual(lgc.points_drawn(painted(), RECTS[name]), 144)
            self.assertEqual(failed(lgc.look_checks(painted(no_box=name))), [what])

    def test_small_arrows(self):
        self.assertEqual(lgc.arrows_drawn(painted(), 'Arrows'), [24, 24])
        for arrows, points in (((WHITE, WHITE), [0, 0]), ((BLACK, WHITE), [24, 0]), ((WHITE, BLACK), [0, 24]),
                               # (one that is hardly darker than its button)
                               ((GREY, (230, 230, 230)), [24, 0])):
            picture = painted(arrows=arrows)
            self.assertEqual(lgc.arrows_drawn(picture, 'Arrows'), points)
            self.assertEqual(failed(lgc.look_checks(picture)), ['a pair of small arrows has both'])

    def test_a_thumb_that_is_cut_off(self):
        self.assertEqual(lgc.thumb_sides(painted(), 'Bar'), [4, 4])
        for thumb, sides in (((0,), [0, 0]), ((0, 3), [0, 3]), ((8,), [])):
            picture = painted(thumb=thumb)
            self.assertEqual(lgc.thumb_sides(picture, 'Bar'), sides)
            self.assertEqual(failed(lgc.look_checks(picture)), ["a scrollbar's thumb is not cut off at its sides"])

    def test_the_thumb_of_a_disabled_scrollbar(self):
        self.assertEqual([round(lgc.thumb_contrast(painted(), name)) for name in ('Bar', 'Bar off')], [75, 40])
        # (none, one that is hardly seen, and that of an enabled one)
        for colour in (WHITE, (245, 245, 245), GREY):
            self.assertEqual(failed(lgc.look_checks(painted(disabled_thumb=colour))),
                             ["a disabled scrollbar's thumb is seen, and is fainter than an enabled one's"])

    def test_a_disabled_field(self):
        for enabled, disabled, ok in (('255,255,255', '246,245,244', True), ('45,45,45', '50,50,50', True),
                                      ('255,255,255', '0,0,0', False), ('27,30,32', '229,229,229', False),
                                      ('255,255,255', '165,166,168', False)):
            lines = ['RECT "Box" 1,2,3,4', 'INSIDE Enabled ' + enabled, 'INSIDE Disabled ' + disabled, 'READY']
            self.assertEqual(lgc.fields_check(lines)[0], ok, disabled)
        for lines in ([], ['INSIDE Enabled 255,255,255', 'READY'], ['INSIDE Enabled ', 'INSIDE Disabled ']):
            self.assertFalse(lgc.fields_check(lines)[0])

    def test_an_option_menu_in_the_theme_with_two_buttons(self):
        """The menu a button's colour, and a combo box's button that of its own."""
        left, top, right, bottom = RECTS['Combo']
        for menu, combo, ok in ((WHITE, lgc.COMBO_COLOUR, True), (lgc.COMBO_COLOUR, lgc.COMBO_COLOUR, False),
                                (WHITE, WHITE, False), (lgc.COMBO_COLOUR, WHITE, False)):
            p = Painter()
            p.fill(RECTS['Menu true'], menu)
            p.fill((right - 16, top, right, bottom), combo)
            self.assertEqual([r[0] for r in lgc.others_checks(p.picture())], [ok])

    def test_the_theme_that_has_what_others_have(self):
        self.assertNotIn(lgc.OTHERS, lgc.THEMES)
        for rule in ('insensitive_base_color rgba(', 'check, radio { background: none;', 'rgb(32, 64, 160)',
                     'button.combo:not(:only-child) { background: rgb(200, 48, 32); }', 'margin: -6px -9px;',
                     'scrollbar button { color: transparent;'):
            self.assertIn(rule, lgc.OTHERS_CSS)
        with tempfile.TemporaryDirectory() as home:
            lgc.write_theme(home, lgc.OTHERS, lgc.OTHERS_CSS)
            with open(os.path.join(home, '.themes', lgc.OTHERS, 'gtk-3.0', 'gtk.css'), encoding='utf-8') as f:
                self.assertEqual(f.read(), lgc.OTHERS_CSS)

    def test_the_rects(self):
        self.assertEqual(lgc.read_rects(['CONTROLS 2', 'RECT "Field" 20,20,120,60', 'RECT "Slider true" -1,2,30,4',
                                         'RECT Field 1,2,3,4', 'READY']),
                         {'Field': (20, 20, 120, 60), 'Slider true': (-1, 2, 30, 4)})


SANS, SERIF = 'LOOKS DejaVu Sans|14|%s|0,0,0', 'LOOKS DejaVu Serif|21|%s|0,0,0'
LIGHT, OTHER = '246,245,244', '253,253,252'


class SettingsTest(unittest.TestCase):
    """What an engine has of a desktop whose settings change"""

    def seen(self, *lines):
        return [looks[0] if looks else None for looks in (lgc.looks_of([line]) for line in lines)]

    def test_the_looks(self):
        self.assertEqual(lgc.looks_of(['TIMES 2 7', 'READY', 'LOOKS A Font|13|250,250,250|0,0,0', SERIF % LIGHT]),
                         [('A Font', 13, ['250,250,250', '0,0,0']), ('DejaVu Serif', 21, [LIGHT, '0,0,0'])])
        # (an engine that has no font at all)
        self.assertEqual(lgc.looks_of(['LOOKS |0||']), [('', 0, ['', ''])])

    def test_the_scrollbars(self):
        self.assertEqual(lgc.bars_of(['READY', 'BAR 13', SANS % LIGHT, 'BAR 16', SERIF % LIGHT]), [13, 16])
        self.assertEqual(lgc.bars_of([SANS % LIGHT]), [])

    def test_an_engine_that_follows(self):
        seen = self.seen(SANS % LIGHT, SERIF % LIGHT, SERIF % OTHER, SANS % LIGHT)
        for gtk, checks in ((2, 4), (3, 6)):
            results = lgc.follow_checks(seen, gtk)
            self.assertEqual((len(results), failed(results)), (checks, []))

    def test_one_that_keeps_what_it_had(self):
        # the font that it started with, or its colours
        for lines, gtk, faults in (
                ((SANS % LIGHT, SANS % LIGHT, SANS % LIGHT, SANS % LIGHT), 3,
                 ['it has the font DejaVu Serif 16 of the desktop'] * 2 + ['and the colours of the new theme']),
                ((SANS % LIGHT, SERIF % LIGHT, SERIF % LIGHT, SANS % LIGHT), 3, ['and the colours of the new theme']),
                ((SANS % LIGHT, SERIF % LIGHT, SERIF % OTHER, SANS % OTHER), 3,
                 ['and those of the first one when it is back']),
                # (with GTK 2 its theme may not be there)
                ((SANS % LIGHT, SERIF % LIGHT, SERIF % LIGHT, SANS % LIGHT), 2, [])):
            self.assertEqual(failed(lgc.follow_checks(self.seen(*lines), gtk)), faults)

    def test_one_that_said_nothing(self):
        self.assertEqual(len(failed(lgc.follow_checks([None] * 4, 3))), 4)

    def test_the_times(self):
        for times, ok in (('2 7', True), ('2 60', True), ('0 30', True), ('2 61', False), ('2 534', False)):
            self.assertEqual(lgc.times_check(['CONTROLS 1', 'TIMES ' + times])[0], ok, times)
        self.assertFalse(lgc.times_check(['READY'])[0])


class ResizeTest(unittest.TestCase):
    """The window that a user makes smaller by its corner."""

    def sizes(self, count):
        return ['WINDOW 1', 'SIZE 400,300', 'READY'] + ['SIZE %d,%d' % (396 - 4 * n, 297 - 3 * n) for n in range(count)]

    def test_one_that_follows_the_mouse(self):
        for count in (lgc.MOVES, lgc.MOVES // 4):
            self.assertEqual(failed([lgc.resize_check(self.sizes(count), lgc.MOVES)]), [])

    def test_one_that_waits_until_the_button_is_let_go(self):
        # (openbox gives it the first size, and no more; the sizes before the
        # mouse was there do not count)
        for count in (0, 1):
            self.assertEqual(len(failed([lgc.resize_check(['SIZE %d,1' % n for n in range(40)] + self.sizes(count),
                                                          lgc.MOVES)])), 1)

    def test_the_corner_of_its_frame(self):
        said = '  Absolute upper-left X:  101\n  Absolute upper-left Y:  122\n  Width: 300\n  Height: 200\n'
        self.assertEqual(lgc.frame_corner(said, '_NET_FRAME_EXTENTS(CARDINAL) = 1, 3, 22, 6'), (402, 326))
        self.assertEqual(lgc.frame_corner(said, '_NET_FRAME_EXTENTS:  not found.'), (399, 320))


class ScriptTest(unittest.TestCase):
    """The count and the names that the check has in common with its stack."""

    def test_the_stack_has_what_the_picture_is_looked_at_for(self):
        with open(lgc.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        self.assertIn('constant kCardColour = "%d,%d,%d"\n' % lgc.CARD, script)
        look = script[script.index('private command makeLook'):script.index('end makeLook')]
        names = set(re.findall(r'^   set the rect of (?:field|scrollbar|button) "([^"]*)" to ', look, re.M))
        self.assertEqual(names, set(RECTS))
        with open(lgc.__file__, encoding='utf-8') as f:
            check = f.read()
        checks = check[check.index('def look_checks'):check.index('def start_engine')]
        for name in RECTS:
            self.assertIn("'%s'" % name, checks)

    def test_the_stack_has_the_controls(self):
        with open(lgc.SCRIPT, encoding='utf-8') as f:
            script = f.read()
        start = script[script.index('on startup'):script.index('end startup')]
        self.assertEqual(len(re.findall(r'^   (?:aButton|aScrollbar|create field) ', start, re.M)), lgc.CONTROLS)
        for line in ('CONTROLS', 'WINDOW', 'ENV', 'READY', 'TIMES', 'LOOKS', 'INSIDE', 'SIZE', 'CHOSEN', 'RESULT'):
            self.assertIn('logLine "%s"' % line, script)


class WorkflowTest(unittest.TestCase):
    def test_the_workflows_run_the_check(self):
        for name in ('build-linux.yml', 'linux-gtk3.yml'):
            with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
                self.assertTrue('tools/ci/linux_gtk_check.py' in f.read(), name)


if __name__ == '__main__':
    unittest.main()
