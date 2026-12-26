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


RECTS = {
    'Field': (10, 10, 70, 40), 'Coloured': (80, 10, 140, 40), 'List': (150, 10, 210, 40), 'Combo': (220, 10, 280, 40),
    'Clear': (10, 50, 70, 80), 'Slider true': (80, 50, 160, 76), 'Slider false': (80, 80, 160, 106),
    'Upright true': (170, 50, 196, 130), 'Upright false': (200, 50, 226, 130),
    'Low': (80, 110, 160, 130), 'Lower': (80, 134, 160, 150), 'Narrow': (240, 50, 256, 130),
    'Menu true': (10, 100, 70, 124), 'Menu false': (10, 130, 70, 154),
}
WHITE, GREY, BLACK = (255, 255, 255), (180, 180, 180), (20, 20, 20)


class Painter:
    """Makes a picture of the card, control by control."""

    def __init__(self, width=290, height=160):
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
        for line in ('CONTROLS', 'ENV', 'READY', 'TIMES', 'LOOKS'):
            self.assertIn('logLine "%s"' % line, script)


class WorkflowTest(unittest.TestCase):
    def test_the_workflows_run_the_check(self):
        for name in ('build-linux.yml', 'linux-gtk3.yml'):
            with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
                self.assertTrue('tools/ci/linux_gtk_check.py' in f.read(), name)


if __name__ == '__main__':
    unittest.main()
