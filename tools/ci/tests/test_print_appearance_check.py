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

"""tools/ci/print_appearance_check.py without Windows, a Mac or an engine:
its reading of the log, the pages and the snapshots, the whole check against
a stand-in for the engine (one that prints light pages, 0.2.10 on Windows
and on a Mac as the check measured them, and others that go wrong), the
engine source it guards and the workflows that run it.

  python3 -m unittest discover -s tools/ci/tests
"""

import importlib.util
import os
import re
import shutil
import subprocess
import sys
import tempfile
import types
import unittest
import zlib
from unittest import mock

import yaml

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SPEC = importlib.util.spec_from_file_location('print_appearance_check',
                                              os.path.join(ROOT, 'tools', 'ci', 'print_appearance_check.py'))
pac = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(pac)

LIBRARY, SYSTEM = pac.WAYS['library'], pac.WAYS['system']


def pdf(ground='0.94 0.94 0.94', words='0 0 0', pieces=20, made='20261226143000Z', ident='AB', packed=True,
        pictures=(), down=False):
    """A PDF of one page of 612 by 792 points: a ground, and as many pieces of
    text; with a picture, a font and a table of characters, which are not
    drawing. And pictures drawn on it, each (its place on the page, (left,
    top, right, bottom) from its upper left corner; the picture). "down" is a
    page as cairo 1.18 writes it, from its top down."""
    draw = ('1 0 0 -1 0 792 cm\n' if down else '').encode() + ('%s rg 0 0 400 440 re f %s rg ' % (ground, words) + 'BT (word) Tj ET ' * pieces).encode()
    out = [b'%PDF-1.4\n']
    for i, ((left, top, right, bottom), (width, height, pixels)) in enumerate(pictures, 10):
        draw += b'q\n%g 0 0 %g %g %g cm\n/a0 gs /x%d Do\nQ\n' % (
            right - left, top - bottom if down else bottom - top, left, bottom if down else 792 - bottom, i)
        # (cairo writes one without colours in greys)
        grey = all(pixels[j] == pixels[j + 1] == pixels[j + 2] for j in range(0, len(pixels), 3))
        data = zlib.compress(pixels[::3] if grey else pixels)
        out.append(b'%d 0 obj\n<< /Length %d 0 R\n   /Filter /FlateDecode\n   /Type /XObject\n   /Subtype /Image\n'
                   b'   /Width %d\n   /Height %d\n   /ColorSpace /%s\n   /Interpolate true\n   /BitsPerComponent 8\n'
                   b'>>\nstream\n%s\nendstream\nendobj\n'
                   % (i, i + 50, width, height, b'DeviceGray' if grey else b'DeviceRGB', data))
    out.append(b'2 0 obj\n<< /XObject << %s >> >>\nendobj\n<< /Type /Page /MediaBox [ 0 0 612 792 ] >>\n'
               % b' '.join(b'/x%d %d 0 R' % (i, i) for i in range(10, 10 + len(pictures))))
    for head, data in ((b'', draw), (b'/Subtype /Image ', b'1 0 0 rg (no) Tj'), (b'/Length1 16 ', b'0 1 0 rg (no) Tj'),
                       (b'', b'begincmap 0 0 1 rg (no) Tj')):
        data = zlib.compress(data) if packed else data
        out.append(b'1 0 obj << %s%s/Length %d >>\nstream\n%s\nendstream endobj\n'
                   % (head, b'/Filter /FlateDecode ' if packed else b'', len(data), data))
    out.append(b'<< /CreationDate (D:%s) /ModDate (D:%s) >>\n' % (made.encode(), made.encode()))
    out.append(b'trailer << /ID [<%s> <%s>] >>\n%%%%EOF' % (ident.encode(), ident.encode()))
    return b''.join(out)


def flat(rgb, width=40, height=20, spots=()):
    """A snapshot of one colour, but for spots, each (x, y, its colour)."""
    pixels = bytearray(bytes(rgb) * (width * height))
    for x, y, other in spots:
        pixels[(y * width + x) * 3:(y * width + x) * 3 + 3] = bytes(other)
    return width, height, bytes(pixels)


def marked(ground, width, height, boxes, ink=(0, 0, 0)):
    """A picture of one colour with boxes of another, each (left, top,
    right, bottom) in pixels."""
    return flat(ground, width, height, [(x, y, ink) for left, top, right, bottom in boxes
                                        for y in range(top, bottom) for x in range(left, right)])


# Five controls of a card of 100 by 20 points with a picture of 10 by 10 points
# on each, two points inside the places to look at
PLACES = {name: (2 + 20 * i, 2, 20 + 20 * i, 18) for i, name in enumerate(('a check box',) + pac.ARROWS + ('a knob',))}
PARTS = ['PART %d,%d,%d,%d %s' % (place + (name,)) for name, place in PLACES.items()]
OPTION = pac.ARROWS[0]


def card_with_marks(ground=(240, 240, 240), ink=(0, 0, 0), scale=1, times=1, fitted=False, width=100):
    """A snapshot of the card, times as large as on a screen of that scale:
    Windows draws the arrows in one size in both, and they are as large as
    the place only when the engine has fitted them."""
    size, boxes = scale * times, []
    for name, (left, top, _, _) in PLACES.items():
        side = round(10 * (scale if name in pac.ARROWS and not fitted else size))
        x, y = round((left + 2) * size), round((top + 2) * size)
        boxes.append((x, y, x + side, y + side))
    return marked(ground, round(width * size), round(20 * size), boxes, ink)


def on_paper(size=10.0, names=tuple(PLACES), scale=4):
    """The pictures of the controls on a page, each at four pixels a point,
    with a mark of size points."""
    out, side = [], round(size * scale)
    for name in names:
        left, top, right, bottom = PLACES[name]
        at = 2 * scale
        out.append(((left + 40, top + 40, right + 40, bottom + 40),
                    marked((240, 240, 240), (right - left) * scale, (bottom - top) * scale,
                           [(at, at, at + side, at + side)])))
    return out


DARK_CARD, LIGHT_CARD = (32, 32, 32), (240, 240, 240)
SCREENS = {'dark': 'dark 32,32,32 255,255,255', 'light': 'light 240,240,240 0,0,0'}


def log_of(appearance, after=None, changed=0, printed=('library |', 'system |')):
    return (['INFO platform=Win32', 'SCREEN before ' + SCREENS[appearance]] + ['PRINTED ' + x for x in printed]
            + ['SCREEN after ' + SCREENS[after or appearance], 'CHANGED %d' % changed, 'DONE'])


def judge(appearance, log=None, pdfs=None, pictures=None):
    """check_run's checks, {what: (whether it passed, the detail)}."""
    out = {}
    card = flat(DARK_CARD if appearance == 'dark' else LIGHT_CARD)
    pac.check_run(appearance, log_of(appearance) if log is None else log,
                  pdfs or {'library': pdf(), 'system': pdf()}, pictures or (card, card),
                  lambda name, what, ok, detail: out.update({what: (ok, detail)}))
    return out


def failed(checks):
    return [what for what, (ok, _) in checks.items() if not ok]


class Reading(unittest.TestCase):
    def test_the_log(self):
        log = log_of('dark', after='light')
        self.assertEqual(pac.screens(log), {'before': ('dark', (32, 32, 32), (255, 255, 255)),
                                            'after': ('light', (240, 240, 240), (0, 0, 0))})
        self.assertEqual(pac.after_word(log, 'CHANGED'), '0')
        self.assertEqual(pac.after_word(log, 'PRINTED library'), '|')
        self.assertIsNone(pac.after_word(log, 'NOPRINTER'))
        self.assertEqual(pac.after_word(['NOPRINTER'], 'NOPRINTER'), '')
        # (a word is not the start of a longer one, and an effective colour
        # that came back empty is not a colour)
        self.assertIsNone(pac.after_word(['CHANGED2 1'], 'CHANGED'))
        self.assertEqual(pac.screens(['SCREEN before dark  255,255,255']), {})

    def test_a_page_is_read_without_its_time_and_its_id(self):
        self.assertNotEqual(pdf(), pdf(made='20271231235959Z', ident='CD'))
        self.assertEqual(pac.page(pdf()), pac.page(pdf(made='20271231235959Z', ident='CD')))
        self.assertNotEqual(pac.page(pdf()), pac.page(pdf(words='1 1 1')))

    def test_only_what_is_drawn_counts(self):
        for packed in (True, False):
            data = pdf(ground='0.125 0.125 0.125', words='1 1 1', pieces=17, packed=packed)
            self.assertEqual(pac.colours(data), {'32,32,32', '255,255,255'})
            self.assertEqual(pac.pieces_of_text(data), 17)
        self.assertEqual(pac.colours(b'<< /Length 20 >>\nstream\n0.5 g 0 0 5 5 re f 1 G\nendstream'),
                         {'128,128,128', '255,255,255'})
        # a stream that does not inflate is passed over
        self.assertEqual(pac.drawing(b'<< /Filter /FlateDecode >>\nstream\nnot zlib\nendstream'), b'')

    def test_a_snapshot_against_another(self):
        card = flat(DARK_CARD)
        self.assertEqual(pac.changed_pixels(card, card), (0, 800, None))
        # two pixels of another colour, and one that is nearly the same
        other = flat(DARK_CARD, spots=((3, 2, (255, 255, 255)), (30, 9, (0, 200, 0)), (5, 5, (40, 40, 40))))
        self.assertEqual(pac.changed_pixels(card, other), (2, 800, (3, 2, 31, 10)))
        self.assertEqual(pac.changed_pixels(card, flat(LIGHT_CARD))[0], 800)
        self.assertEqual(pac.changed_pixels(card, flat(DARK_CARD, width=41))[0], 800)

    def test_the_places_of_the_themes_pictures(self):
        self.assertEqual(pac.parts(['INFO x', 'PART 210,111,227,133 a check box', 'PART 1,2,3 no box', 'DONE']),
                         {'a check box': (210, 111, 227, 133)})

    def test_the_pictures_on_a_page_and_where_they_are(self):
        grey, red = marked((240, 240, 240), 72, 64, [(8, 8, 20, 20)]), marked((240, 240, 240), 8, 4, [(1, 1, 3, 2)],
                                                                            (200, 0, 0))
        # (cairo before and since 1.17)
        for down in (False, True):
            data = pdf(pictures=[((42, 42, 60, 58), grey), ((100, 200.5, 102, 201.5), red)], down=down)
            self.assertEqual(pac.pictures_on_page(data), [((42, 42, 60, 58), grey), ((100, 200.5, 102, 201.5), red)], down)
        # the page's other picture is not drawn, and a page can have none
        self.assertEqual(pac.pictures_on_page(pdf()), [])
        # one that does not inflate, or is too short, is passed over
        self.assertEqual(pac.pictures_on_page(pdf(pictures=[((42, 42, 60, 58), (72, 64, b'\xf0' * 30))])), [])

    def test_the_size_of_what_is_drawn(self):
        picture = marked((240, 240, 240), 40, 20, [(5, 4, 17, 9)])
        self.assertEqual(pac.drawn(picture, (0, 0, 40, 20)), (12, 5))
        # only what is in the box, which can be larger than the picture
        self.assertEqual(pac.drawn(picture, (10, 0, 60, 60)), (7, 5))
        self.assertEqual(pac.drawn(picture, (20, 0, 40, 20)), (0, 0))
        self.assertEqual(pac.drawn(picture, (50, 0, 60, 20)), (0, 0))
        # a light mark on a dark ground too, and a faint one is ground
        self.assertEqual(pac.drawn(marked((32, 32, 32), 40, 20, [(5, 4, 17, 9)], (255, 255, 255)), (0, 0, 40, 20)), (12, 5))
        self.assertEqual(pac.drawn(marked((240, 240, 240), 40, 20, [(5, 4, 17, 9)], (190, 190, 190)), (0, 0, 40, 20)),
                         (0, 0))

    def test_no_file_is_nothing(self):
        self.assertIsNone(pac.read_bytes('/nowhere/page.pdf'))
        self.assertIsNone(pac.read_picture('/nowhere/card.png'))
        self.assertEqual(pac.read_log('/nowhere/log'), [])


class ARun(unittest.TestCase):
    def test_each_appearance_passes_as_itself(self):
        for appearance in pac.APPEARANCES:
            self.assertEqual(failed(judge(appearance)), [], appearance)

    def test_an_engine_that_is_not_in_the_appearance_fails(self):
        # (a system that could not be set to dark would pass everything else)
        self.assertEqual(failed(judge('dark', log=log_of('light'))), ['the engine is in it'])
        self.assertEqual(failed(judge('light', log=log_of('dark'))), ['the engine is in it'])
        # and one that only says so, with the other one's colours
        lying = [x.replace('dark 32,32,32 255,255,255', 'dark 240,240,240 0,0,0') for x in log_of('dark')]
        self.assertEqual(failed(judge('dark', log=lying)), ['the engine is in it'])

    def test_a_page_that_leaves_the_light_appearance_behind_fails(self):
        what = 'printing leaves the screen as it was'
        self.assertEqual(failed(judge('dark', log=log_of('dark', after='light'))), [what])
        # though the script is told the right colours, the card is drawn light
        got = judge('dark', pictures=(flat(DARK_CARD), flat(LIGHT_CARD)))
        self.assertEqual(failed(got), [what])
        self.assertIn('800 of the snapshot\'s 800 pixels', got[what][1])

    def test_a_few_other_pixels_are_the_same_screen(self):
        # (on Windows Server 2025 two snapshots of the dark card were not the
        # same to the last byte with 0.2.10, which looked the same)
        spots = tuple((x, 0, (255, 255, 255)) for x in range(16))
        self.assertEqual(failed(judge('dark', pictures=(flat(DARK_CARD), flat(DARK_CARD, spots=spots)))), [])
        spots += ((0, 1, (255, 255, 255)),)
        self.assertEqual(failed(judge('dark', pictures=(flat(DARK_CARD), flat(DARK_CARD, spots=spots)))),
                         ['printing leaves the screen as it was'])

    def test_a_message_fails(self):
        self.assertEqual(failed(judge('dark', log=log_of('dark', changed=1))),
                         ['printing sends no systemAppearanceChanged'])

    def test_a_card_that_was_not_printed_fails(self):
        self.assertEqual(failed(judge('dark', log=log_of('dark', printed=('library cancel|', 'system |')))), [LIBRARY])
        self.assertEqual(failed(judge('dark', log=log_of('dark', printed=('library |',)))), [SYSTEM])
        self.assertEqual(failed(judge('dark', pdfs={'library': pdf(), 'system': None})), [SYSTEM])
        self.assertEqual(failed(judge('dark', pdfs={'library': b'%!PS', 'system': pdf()})), [LIBRARY])
        # an empty page has no words
        self.assertEqual(failed(judge('dark', pdfs={'library': pdf(pieces=0), 'system': pdf()})), [LIBRARY])

    def test_without_the_systems_printer_only_the_other_page_is_judged(self):
        log = log_of('dark', printed=('library |',)) + ['NOPRINTER Fax']
        got = judge('dark', log=log, pdfs={'library': pdf(), 'system': None})
        self.assertEqual((failed(got), SYSTEM in got), ([], False))

    def test_a_script_that_said_nothing_fails_rather_than_passes(self):
        got = judge('dark', log=[], pdfs={'library': None, 'system': None}, pictures=(None, None))
        self.assertEqual(failed(got), list(got))
        self.assertEqual(len(got), 5)


class TwoPages(unittest.TestCase):
    def pages(self, dark, light):
        out = []
        pac.check_pages('library', dark, light, lambda name, what, ok, detail: out.append((name, what, ok, detail)))
        self.assertEqual([x[:2] for x in out], [('the dark appearance', LIBRARY + ' is the light appearance\'s')])
        return out[0][2:]

    def test_the_same_page_made_at_another_time_passes(self):
        self.assertTrue(self.pages(pdf(made='20261226143001Z', ident='CD'), pdf())[0])

    def test_a_dark_page_fails_and_its_colours_are_named(self):
        ok, detail = self.pages(pdf(ground='0.1255 0.1255 0.1255', words='1 1 1'), pdf())
        self.assertFalse(ok)
        self.assertIn('only on the dark one\'s page: 32,32,32; 255,255,255', detail)
        self.assertIn('only on the light one\'s: 0,0,0; 240,240,240', detail)

    def test_white_words_on_a_white_card_fail(self):
        # (0.2.10 on a dark Mac)
        ok, detail = self.pages(pdf(ground='1 1 1', words='1 1 1'), pdf(ground='1 1 1'))
        self.assertFalse(ok)
        self.assertIn('only on the dark one\'s page: none', detail)
        self.assertIn('only on the light one\'s: 0,0,0', detail)

    def test_a_missing_page_fails(self):
        self.assertFalse(self.pages(None, pdf())[0])
        self.assertFalse(self.pages(pdf(), None)[0])


class ThePictures(unittest.TestCase):
    """check_parts: what Windows' theme has a picture of, on the page."""

    ALL = tuple(PLACES)

    def judge(self, page=None, log=PARTS, snapshot=None):
        out = []
        pac.check_parts('a page', log, pdf(pictures=on_paper()) if page is None else page,
                        snapshot or card_with_marks(),
                        lambda name, what, ok, detail: out.append((name, what, ok, detail)))
        self.assertEqual([x[:2] for x in out],
                         [('a page', 'check marks and arrows are as large on the page as on the screen')])
        return out[0][2:]

    def test_as_large_as_on_the_screen_passes(self):
        ok, detail = self.judge()
        self.assertTrue(ok, detail)
        self.assertIn('a check box 10x10 points, on the page 10.0x10.0', detail)
        self.assertEqual(self.judge(pdf(pictures=on_paper(), down=True)), (ok, detail))
        # and a soft edge more or less, but not more than a quarter
        self.assertTrue(self.judge(pdf(pictures=on_paper(11.25)))[0])
        self.assertTrue(self.judge(pdf(pictures=on_paper(7.5)))[0])
        self.assertFalse(self.judge(pdf(pictures=on_paper(7.25)))[0])

    def test_a_quarter_of_it_fails_and_is_told(self):
        # (0.2.10: the picture for the screen on a page drawn at four times
        # the card's size)
        ok, detail = self.judge(pdf(pictures=on_paper(2.5)))
        self.assertFalse(ok)
        self.assertEqual(detail.count('10x10 points, on the page 2.5x2.5'), 5)
        # one of them is enough, and is the only one told
        ok, detail = self.judge(pdf(pictures=on_paper(10, self.ALL[:-1]) + on_paper(2.5, ('a knob',))))
        self.assertEqual((ok, detail), (False, 'a knob 10x10 points, on the page 2.5x2.5'))

    def test_the_screen_is_measured_in_its_own_pixels(self):
        # at 150 percent the snapshot is that much larger, and a point is a
        # pixel and a half
        ok, detail = self.judge(log=PARTS + ['SCALE 1.5'], snapshot=card_with_marks(scale=1.5))
        self.assertTrue(ok, detail)
        self.assertIn('a check box 10x10 points, on the page 10.0x10.0', detail)
        # Windows' arrows for that scale are smaller than those for 100
        # percent: a page has them as large as the screen has them there
        small = marked((240, 240, 240), 150, 30, [(x, 9, x + 11, 20) for x in range(6, 150, 30)])
        ok, detail = self.judge(pdf(pictures=on_paper(7.25)), PARTS + ['SCALE 1.5'], small)
        self.assertTrue(ok, detail)
        self.assertIn('a check box 7.33x7.33 points, on the page 7.2x7.2', detail)
        self.assertFalse(self.judge(log=PARTS + ['SCALE 1.5'], snapshot=small)[0])

    def test_the_last_picture_over_a_place_counts(self):
        # (the frame of a menu is drawn first, and its arrow with what is
        # under it afterwards)
        self.assertTrue(self.judge(pdf(pictures=on_paper(2.5) + on_paper()))[0])
        self.assertFalse(self.judge(pdf(pictures=on_paper() + on_paper(2.5)))[0])
        # one that does not cover the place is not of it
        corner = [((42, 42, 50, 50), marked((240, 240, 240), 32, 32, [(8, 8, 12, 12)]))]
        self.assertTrue(self.judge(pdf(pictures=on_paper() + corner))[0])

    def test_no_picture_of_a_control_fails(self):
        ok, detail = self.judge(pdf(pictures=on_paper(10, self.ALL[:-1])))
        self.assertEqual((ok, detail), (False, 'a knob 10x10 points, and no picture of it on the page'))
        self.assertFalse(self.judge(pdf())[0])

    def test_what_the_screen_does_not_show_is_no_failure(self):
        # (the arrows of Windows 11's scrollbars, unless the mouse is there)
        without = card_with_marks(width=120)
        log = PARTS + ['PART 102,2,120,18 a scrollbar\'s arrow']
        paper = on_paper() + [((142, 42, 160, 58), flat((240, 240, 240), 72, 64))]
        self.assertEqual(self.judge(pdf(pictures=paper), log, without)[0], True)
        # but one on the page alone is, and so is a card without any
        paper[-1] = ((142, 42, 160, 58), marked((240, 240, 240), 72, 64, [(8, 8, 20, 20)]))
        self.assertEqual(self.judge(pdf(pictures=paper), log, without),
                         (False, 'a scrollbar\'s arrow 0x0 points, on the page 3.0x3.0'))
        blank = pdf(pictures=[(x, flat((240, 240, 240), 72, 64)) for x, _ in on_paper()])
        self.assertFalse(self.judge(blank, snapshot=flat((240, 240, 240), 100, 20))[0])

    def test_a_script_that_names_no_place_fails(self):
        self.assertEqual(self.judge(log=['DONE']), (False, 'the script did not say where they are'))

    def test_without_a_page_or_a_snapshot_it_fails(self):
        out = []
        for page, snapshot in ((None, card_with_marks()), (pdf(pictures=on_paper()), None)):
            pac.check_parts('a page', PARTS, page, snapshot, lambda name, what, ok, detail: out.append(ok))
        self.assertEqual(out, [False, False])


class TheScreen(unittest.TestCase):
    """check_screen: what a window shows on a screen of some scale."""

    def judge(self, percent=100, scale='1', snapshots=None, log=PARTS):
        out = {}
        size = percent / 100.0
        pac.check_screen(percent, log + (['SCALE ' + scale] if scale else []),
                         snapshots or [card_with_marks(scale=size, times=x) for x in (1, pac.LARGER)],
                         lambda name, what, ok, detail: out.update({what: (ok, detail)}))
        self.assertEqual(len(out), 2)
        return out

    PIXELS, OWN = 'the engine draws in the pixels of a screen of %d percent', 'the screen shows Windows\' own arrows'

    def test_windows_arrows_pass_at_every_scale(self):
        for percent, scale in ((100, '1'), (125, '1.25'), (150, '1.5'), (175, '1.75'), (200, '2')):
            self.assertEqual(failed(self.judge(percent, scale)), [], percent)
        self.assertIn(OPTION + ' 15x15 and 15x15; ', self.judge(150, '1.5')[self.OWN][1])

    def test_an_engine_that_draws_in_points_fails(self):
        # (one whose windows Windows enlarges as pictures: nothing would be
        # tried of what is asked)
        usual = [card_with_marks(times=x) for x in (1, pac.LARGER)]
        got = self.judge(150, '1', usual)
        self.assertEqual(failed(got), [self.PIXELS % 150])
        self.assertEqual(got[self.PIXELS % 150][1], 'the screenPixelScale is 1')
        self.assertEqual(failed(self.judge(100, None)), [self.PIXELS % 100])

    def test_arrows_that_were_fitted_into_their_place_fail_and_are_told(self):
        # (the first form of the change that made them right on a page took
        # every scaled screen for a place larger than usual)
        got = self.judge(150, '1.5', [card_with_marks(scale=1.5, times=x, fitted=True) for x in (1, pac.LARGER)])
        self.assertEqual(failed(got), [self.OWN])
        self.assertIn(OPTION + ' 15x15 and 18x18', got[self.OWN][1])
        self.assertNotIn('a check box', got[self.OWN][1])

    def test_no_arrow_fails(self):
        blank = flat((240, 240, 240), 100, 20)
        for snapshots in ((blank, flat((240, 240, 240), 120, 24)), (None, None), (card_with_marks(), None)):
            self.assertEqual(failed(self.judge(snapshots=snapshots)), [self.OWN])
        self.assertEqual(failed(self.judge(log=PARTS[:1])), [self.OWN])


# A stand-in for the engine running the script: it speaks the script's lines
# and writes its files, in the appearance that FAKE_STATE's file names, on a
# screen of the scale that FAKE_SCALE's file names. FAKE_MODE says how it
# prints:
#   good       every page light
#   windows    each page as the screen shows the card: 0.2.10 on Windows
#   mac        a white card with the dark appearance's white words: 0.2.10 on
#              a Mac
#   system     the system's own page alone as the screen shows it
#   tiny       light pages with small check marks and arrows: 0.2.10 on a
#              Windows that is in the light appearance
#   windowless the same on the page of an engine without a window (-ui) alone
#   fitted     light pages, but arrows on the screen that are not Windows' own
#   left       light pages, and the screen light after them
#   noprinter  light pages, and no printer of the system's
#   broken     a script error
#   gone       the engine ends before it has printed
#   hangs      it does not end
FAKE_ENGINE = r'''
import os, struct, sys, time, zlib
sys.path.insert(0, os.environ['FAKE_TESTS'])
from test_print_appearance_check import PARTS, card_with_marks, on_paper, pdf
paths = {x: os.environ['OXT_PRINT_' + x] for x in ('LOG', 'LIBRARY', 'SYSTEM', 'BEFORE', 'AFTER', 'SCREEN', 'LARGER')}
look, mode = open(os.environ['FAKE_STATE']).read().strip(), os.environ['FAKE_MODE']
scale = float(open(os.environ['FAKE_SCALE']).read()) / 100
window = sys.argv[1:] == ['the script']
if not window:
    assert sys.argv[1:] == ['-ui', 'the script'], sys.argv
    look = 'light'
CARD = {'dark': (32, 32, 32), 'light': (240, 240, 240)}
WORDS = {'dark': (255, 255, 255), 'light': (0, 0, 0)}
def out(line):
    with open(paths['LOG'], 'a') as f:
        f.write(line + '\n')
def screen(when, look):
    out('SCREEN %s %s %s %s' % (when, look, '%d,%d,%d' % CARD[look], '%d,%d,%d' % WORDS[look]))
    snapshot(when.upper(), CARD[look], WORDS[look])
def snapshot(name, *how):
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    width, height, pixels = card_with_marks(*how)
    rows = b''.join(b'\0' + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))
    with open(paths[name], 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
def as_pdf(rgb):
    return ' '.join('%.4f' % (v / 255.0) for v in rgb)
def printed(way):
    shown = look if mode == 'windows' or mode == way else 'light'
    ground, words = CARD[shown], WORDS[shown]
    if mode == 'mac':
        ground, words = (255, 255, 255), WORDS[look]
    with open(paths[way.upper()], 'wb') as f:
        f.write(pdf(as_pdf(ground), as_pdf(words), made=str(time.time()), ident=look + way,
                    pictures=on_paper(2.5 if mode == ('tiny' if window else 'windowless') else 10)))
    out('PRINTED %s |' % way)
out('INFO platform=Fake')
if mode == 'gone':
    sys.exit(3)
if mode == 'hangs':
    time.sleep(60)
if mode == 'broken':
    out('ERROR 219,0,0')
else:
    screen('before', look)
    for line in PARTS:
        out(line)
    if os.environ['FAKE_PLATFORM'] == 'windows':
        out('SCALE %g' % scale)
        for name, times in ('SCREEN', 1), ('LARGER', 1.2):
            snapshot(name, CARD[look], WORDS[look], scale, times, mode == 'fitted')
    printed('library')
    if window and mode == 'noprinter':
        out('NOPRINTER Fax, OneNote')
    elif window:
        printed('system')
    screen('after', 'light' if mode == 'left' else look)
    out('CHANGED 0')
out('DONE')
'''


class TheCheck(unittest.TestCase):
    """main() with the stand-in engine, on a system whose appearance is a
    file."""

    def setUp(self):
        self.work = tempfile.mkdtemp(prefix='oxt-print-test-')
        self.addCleanup(shutil.rmtree, self.work, True)
        self.state, self.scale = os.path.join(self.work, 'state'), os.path.join(self.work, 'scale')
        self.fake = os.path.join(self.work, 'fake_engine.py')
        with open(self.fake, 'w') as f:
            f.write(FAKE_ENGINE)

    def start(self, command, popen=subprocess.Popen, **k):
        """Popen for the stand-in: a script, which Windows does not start by
        itself."""
        self.assertEqual(command[0], self.fake)
        self.started.append(command[1:])
        return popen([sys.executable] + command, **k)

    def set_scale(self, percent):
        """The stand-in for windows_screen.set_scale, whose screen can have
        175 percent at most."""
        if percent > 175:
            raise OSError('a screen of 1920x1080 cannot have %d percent' % percent)
        self.screens.append(percent)
        with open(self.scale, 'w') as f:
            f.write(str(percent))
        return lambda: self.screens.append('back')

    def set_appearance(self, appearance):
        self.appearances.append(appearance)
        with open(self.state, 'w') as f:
            f.write(appearance)
        return lambda: self.appearances.append('back')

    def run_check(self, mode, platform='win-x86_64', more=()):
        """(the exit status, the lines of its log)"""
        self.appearances, self.screens, self.started = [], [], []
        with open(self.scale, 'w') as f:
            f.write('100')
        log = os.path.join(self.work, 'log')
        family = pac.package.PLATFORMS[platform].family
        layout = types.SimpleNamespace(root=self.work, tools=self.work)
        with mock.patch.object(pac, 'SCRIPT', 'the script'), \
                mock.patch.object(pac.check_native_deps, 'host_family', lambda: family), \
                mock.patch.object(pac.rlc, 'find_layout', lambda *a: layout), \
                mock.patch.object(pac.rlc, 'log', lambda *a: None), \
                mock.patch.object(pac.rlc, '_append', lambda *a: None), \
                mock.patch.object(pac.media_check, 'stage_runtime', lambda *a: (self.fake, None)), \
                mock.patch.object(pac.subprocess, 'Popen', self.start), \
                mock.patch.object(pac, 'add_pdf_library', lambda *a: 'there'), \
                mock.patch.object(pac.windows_screen, 'draw_in_pixels', self.screens.append), \
                mock.patch.object(pac.windows_screen, 'set_scale', self.set_scale), \
                mock.patch.object(pac.ui_tour, 'set_windows' if family == 'windows' else 'set_mac',
                                  self.set_appearance), \
                mock.patch.dict(os.environ, {'FAKE_STATE': self.state, 'FAKE_SCALE': self.scale, 'FAKE_MODE': mode,
                                             'FAKE_PLATFORM': family, 'RUNNER_TEMP': self.work,
                                             'FAKE_TESTS': os.path.dirname(os.path.abspath(__file__))}):
            status = pac.main(['--install', self.work, '--platform', platform, '--log', log] + list(more))
        with open(log, encoding='utf-8') as f:
            return status, f.read().splitlines()

    def failures(self, *a, **k):
        status, log = self.run_check(*a, **k)
        self.assertEqual(status, 1)
        return [re.sub(r' \(.*', '', x[5:]) for x in log if x.startswith('FAIL ')]

    def test_light_pages_pass_on_both_systems(self):
        for platform in ('win-x86_64', 'mac-universal'):
            status, log = self.run_check('good', platform)
            self.assertEqual((status, [x for x in log if x.startswith('FAIL')], log[-1]), (0, [], 'passed'))
            # (a Mac's theme draws its marks in any size)
            self.assertEqual(len([x for x in log if x.startswith('PASS ')]),
                             2 * 5 + 2 + (4 if platform.startswith('win') else 0))
            # each appearance is put back before the next is set, and the
            # screen is left alone
            self.assertEqual(self.appearances, ['dark', 'back', 'light', 'back'])
            self.assertEqual(self.screens, [])

    def test_0_2_10_fails_as_it_was_measured(self):
        both = ['the dark appearance: %s is the light appearance\'s' % x for x in (LIBRARY, SYSTEM)]
        self.assertEqual(self.failures('windows'), both)
        self.assertEqual(self.failures('mac', 'mac-universal'), both)

    def test_a_dark_page_from_one_of_the_two_ways_fails(self):
        self.assertEqual(self.failures('system'), ['the dark appearance: %s is the light appearance\'s' % SYSTEM])

    def test_small_check_marks_on_the_page_fail_on_windows(self):
        self.assertEqual(self.failures('tiny'),
                         ['the light appearance: check marks and arrows are as large on the page as on the screen'])
        self.assertEqual(self.run_check('tiny', 'mac-universal')[0], 0)

    def test_small_ones_without_a_window_fail_too(self):
        for more in ([], ['--scale', '150']):
            self.assertEqual(self.failures('windowless', more=more),
                             ['an engine without a window: check marks and arrows are as large on the page as on the '
                              'screen'])
        self.assertEqual(self.started, [['the script'], ['the script'], ['-ui', 'the script']])
        # (a Mac draws them itself, and prints no such page)
        self.assertEqual(self.run_check('windowless', 'mac-universal')[0], 0)
        self.assertEqual(self.started, [['the script']] * 2)

    def test_at_another_scale_the_engine_draws_in_its_pixels(self):
        status, log = self.run_check('good', more=['--scale', '150'])
        self.assertEqual((status, [x for x in log if x.startswith('FAIL')], log[-1]), (0, [], 'passed'))
        self.assertIn('PASS the light appearance: the engine draws in the pixels of a screen of 150 percent '
                      '(the screenPixelScale is 1.5)', log)
        # the engine is told of it before it starts, and the screen is put back
        self.assertEqual(self.screens, [self.fake, 150, 'back'])
        # what is wrong on the page is found there too
        self.assertEqual(self.failures('tiny', more=['--scale', '150']),
                         ['the light appearance: check marks and arrows are as large on the page as on the screen'])

    def test_arrows_that_are_not_windows_own_fail_at_every_scale(self):
        for more in ([], ['--scale', '125'], ['--scale', '150']):
            self.assertEqual(self.failures('fitted', more=more),
                             ['the light appearance: the screen shows Windows\' own arrows'])

    def test_a_screen_that_cannot_have_the_scale_is_a_problem(self):
        status, log = self.run_check('good', more=['--scale', '200'])
        self.assertEqual((status, log), (1, ['a screen of 1920x1080 cannot have 200 percent', 'FAILED (1 problems)']))
        self.assertEqual((self.appearances, self.screens), ([], [self.fake]))

    def test_the_screen_is_put_back_after_an_engine_that_goes_wrong(self):
        self.assertEqual(self.run_check('gone', more=['--scale', '150'])[0], 1)
        self.assertEqual(self.screens[-1], 'back')
        # and one that cannot be put back is told
        real, stays = self.set_scale, mock.Mock(side_effect=OSError('stays'))
        with mock.patch.object(self, 'set_scale', lambda percent: real(percent) and stays):
            status, log = self.run_check('good', more=['--scale', '150'])
        self.assertEqual((status, log[-2:]), (1, ['stays', 'FAILED (1 problems)']))

    def test_only_windows_has_scales_to_set(self):
        with mock.patch('sys.stderr'), self.assertRaises(SystemExit):
            self.run_check('good', 'mac-universal', more=['--scale', '150'])

    def test_a_screen_left_light_fails(self):
        self.assertEqual(self.failures('left'), ['the dark appearance: printing leaves the screen as it was'])

    def test_without_the_systems_printer_it_says_so_and_judges_the_rest(self):
        status, log = self.run_check('noprinter')
        self.assertEqual((status, log[-1]), (0, 'passed'))
        self.assertIn('NOPRINTER Fax, OneNote (the dark appearance)', log)
        self.assertFalse(any(SYSTEM in x for x in log), log)

    def test_an_engine_that_goes_wrong_is_a_problem_not_a_pass(self):
        for mode, said in (('broken', '219,0,0'), ('gone', 'the engine ended before the script did (exit code 3)'),
                           ('hangs', 'the engine did not quit within 1 seconds')):
            status, log = self.run_check(mode, more=['--timeout', '1' if mode == 'hangs' else '20'])
            self.assertEqual(status, 1, mode)
            for appearance in pac.APPEARANCES:
                self.assertIn('the %s appearance: %s' % (appearance, said), log)
            # and the appearance was put back all the same
            self.assertEqual(self.appearances, ['dark', 'back', 'light', 'back'])

    def test_elsewhere_there_is_nothing_to_check(self):
        with mock.patch.object(pac.rlc, 'log') as said, \
                mock.patch.object(pac.check_native_deps, 'host_family', lambda: 'linux'):
            for platform in ('linux-x86_64', 'win-x86_64'):
                self.assertEqual(pac.main(['--install', self.work, '--platform', platform]), 0)
        self.assertEqual(said.call_count, 2)
        self.assertIn('nothing to check for linux-x86_64', said.call_args_list[0][0][0])


class ThePdfLibrary(unittest.TestCase):
    """add_pdf_library: the runtime's own library, beside the engine."""

    def setUp(self):
        self.tools = tempfile.mkdtemp(prefix='oxt-print-test-')
        self.addCleanup(shutil.rmtree, self.tools, True)

    def test_each_system(self):
        for platform, inside in (('win-x86_64', ''), ('mac-universal', '/Contents/MacOS/revpdfprinter')):
            p = pac.package.PLATFORMS[platform]
            name = pac.PDF_LIBRARY[p.family]
            runtime = os.path.join(self.tools, *pac.standalone_check.RUNTIMES[platform].split('/'))
            source = os.path.join(os.path.dirname(runtime), 'Support', name) + inside
            engine = os.path.join(self.tools, platform, 'engine')
            os.makedirs(os.path.dirname(engine))
            with self.assertRaisesRegex(pac.rlc.CheckError, 'no ' + name):
                pac.add_pdf_library(self.tools, p, engine)
            os.makedirs(os.path.dirname(source))
            with open(source, 'w') as f:
                f.write('library')
            self.assertEqual(pac.add_pdf_library(self.tools, p, engine), os.path.join(self.tools, platform, name))
            self.assertTrue(os.path.isfile(os.path.join(self.tools, platform, name) + inside))


class TheScript(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(pac.SCRIPT, encoding='utf-8') as f:
            cls.script = f.read()
        cls.code = '\n'.join(re.sub(r'^\s*--.*', '', x) for x in cls.script.split('*/', 1)[1].splitlines())

    def test_it_takes_the_files_the_check_names(self):
        with open(pac.__file__, encoding='utf-8') as f:
            check = f.read()
        named = re.search(r"for k, e in \((.*?)\)\}", check, re.S).group(1)
        self.assertEqual(sorted(set(re.findall(r'\$OXT_PRINT_(\w+)', self.code))),
                         sorted(re.findall(r"\('([A-Z]+)', '", named)))
        self.assertEqual(sorted(re.findall(r'printCard "(\w+)"', self.code)), sorted(pac.WAYS))

    def test_only_one_control_has_a_colour_of_its_own(self):
        self.assertEqual(re.findall(r'set the (\w*[cC]olor\w*|\w*Pattern) of (.*?) to', self.code),
                         [('backgroundColor', 'field "White"')])

    def test_nothing_on_the_card_can_have_the_focus(self):
        # (a caret or a focus ring would make two pages differ)
        self.assertRegex(self.code, r'repeat with tNumber = 1 to the number of controls of card 1 of stack kStack\s+'
                                    r'set the traversalOn of control tNumber of card 1 of stack kStack to false')
        self.assertIn('create invisible stack kStack', self.code)

    def test_the_card_has_more_words_than_the_page_must_have(self):
        fields = re.findall(r'^\s+makeField "', self.code, re.M) + re.findall(r'^\s+create field "', self.code, re.M)
        buttons = re.findall(r'^\s+make(?:Button|Menu|Box) "', self.code, re.M)
        self.assertGreater(len(fields) + len(buttons), pac.WORDS)

    def test_the_places_to_measure_are_on_controls_that_have_a_picture(self):
        places = pac.parts(re.findall(r'^\s+logLine "(PART .*)"$', self.code, re.M))
        self.assertGreaterEqual(len(places), 6)
        controls = {name: tuple(int(v) for v in rect.split(','))
                    for name, rect in re.findall(r'^\s+make(?:Box|Menu|Scrollbar) "(\w+)", "([\d,]+)"', self.code, re.M)}
        found = set()
        for what, (left, top, right, bottom) in places.items():
            self.assertTrue(left < right and top < bottom, what)
            on = [name for name, r in controls.items() if r[0] <= left and r[1] <= top and right <= r[2] and bottom <= r[3]]
            self.assertEqual(len(on), 1, what)
            found.add(on[0])
        # each on a control of its own
        self.assertEqual(len(found), len(places))
        self.assertLessEqual({'Check', 'Radio', 'Option', 'Combo', 'Little'}, found)
        # and the card is printed where the check looks for it
        self.assertIn('print card 1 of stack kStack into %d,%d,' % pac.INTO, self.code)

    def test_the_screen_is_read_before_and_after_both_pages(self):
        body = self.code[self.code.index('on printCheck'):]
        order = [body.index(x) for x in ('logScreen "before"', 'printCard "library"', 'printCard "system"',
                                         'logScreen "after"')]
        self.assertEqual(order, sorted(order))
        # (without a window an engine has no printer of the system's)
        self.assertRegex(body, r'if the environment is not "command line" then\s+printCard "system"\s+end if')


def source(name):
    with open(os.path.join(ROOT, 'engine', 'src', name), encoding='utf-8', errors='replace') as f:
        return f.read()


def body(src, start, end='\n}\n'):
    """A function's text, from its first line to the } that closes it."""
    i = src.index(start)
    return src[i:src.index(end, i)]


class EngineSource(unittest.TestCase):
    """What the check guards, read from the source (the check itself needs
    a Windows or a Mac desktop)."""

    def test_every_page_is_drawn_in_the_light_appearance(self):
        page = body(source('printer.cpp'), 'void OXTPrinter::DoPrint(')
        order = [page.index(x) for x in ('t_was_light = OXTscreen -> forcelightappearance(true);',
                                         'p_card -> draw(t_context, p_src, false);',
                                         # (the parts of a theme are drawn when the page ends)
                                         'm_device -> End(t_context)',
                                         'OXTscreen -> forcelightappearance(t_was_light);')]
        self.assertEqual(order, sorted(order))
        # and nothing leaves in between, which would leave the screen light
        self.assertNotRegex(page[order[0]:order[-1]], r'\breturn\b|\bbreak\b|\bgoto\b')

    def test_it_is_put_back_and_nothing_is_told(self):
        for name, start in (('w32-appearance.cpp', 'bool OXTScreenDC::forcelightappearance(bool p_force)'),
                            ('mac-system.mm', 'bool OXTPlatformForceLightAppearance(bool p_force)'),
                            ('em-dc.cpp', 'OXTScreenDC::forcelightappearance(bool p_force)')):
            force = body(source(name), start)
            self.assertIn('t_was_forced = s_light_appearance_forced;', force, name)
            self.assertIn('return t_was_forced;', force, name)
            self.assertNotIn('Changed(', force, name)
            self.assertNotIn('dirtyall', force, name)
        # elsewhere, on Linux above all, a page is what it was
        self.assertRegex(source('uidc.cpp'), r'bool OXTUIDC::forcelightappearance\(bool p_force\)\s*\{\s*return false;\s*\}')
        self.assertNotIn('forcelightappearance', source('lnxdc.cpp') + source('lnxdc.h'))

    def test_windows_takes_the_light_colours_and_keeps_a_scripts_own(self):
        appearance = source('w32-appearance.cpp')
        read = body(appearance, 'void OXTScreenDC::getsystemappearance(')
        self.assertLess(read.index('if (OXTWin32LightAppearanceIsForced())'), read.index('AppsUseLightTheme'))
        colours = body(appearance, 'static void OXTWin32SetDrawingColors(bool p_is_dark)')
        self.assertIn('if (p_is_dark && !s_light_appearance_forced)', colours)
        # the brushColor, the penColor and the selectionHandleColor are a
        # script's to set: a page must not touch them
        for name in ('OXTbrushcolor', 'OXTpencolor', 'OXTselectioncolor'):
            self.assertNotIn(name, colours)
        # the colours kept for the screen go on following Windows meanwhile
        self.assertIn('return s_light_appearance_forced && !s_system_colors_updating;',
                      body(appearance, 'bool OXTWin32LightAppearanceIsForced(void)'))

    def test_a_mac_draws_every_part_light(self):
        system = source('mac-system.mm')
        self.assertIn('return !s_light_appearance_forced && OXTMacPlatformAppAppearanceIsDark();',
                      body(system, 'bool OXTPlatformGetSystemAppearanceIsDark(void)'))
        self.assertIn('if (OXTPlatformLightAppearanceIsForced() || !OXTMacPlatformSystemStyleIsDark())', system)
        theme = source('mac-theme.mm')
        self.assertRegex(body(theme, 'static bool OXTMacThemeGetColor('),
                         r'if \(OXTPlatformLightAppearanceIsForced\(\)\)\s*'
                         r'p_state \|= kOXTPlatformControlStateLightAppearance;')
        self.assertIn('return OXTMacThemeGetColor(p_type, p_part, p_state, p_which, r_color);',
                      body(theme, 'bool OXTPlatformGetControlThemePropColor('))

    def test_the_web_reads_its_colours_from_the_appearance(self):
        self.assertIn('if (!s_light_appearance_forced && OXTEmscriptenGetSystemAppearanceIsDark() != 0)',
                      body(source('em-dc.cpp'), 'OXTScreenDC::getsystemappearance('))
        self.assertIn('OXTscreen->getsystemappearance(t_appearance);',
                      body(source('em-theme.cpp'), 'em_theme_is_dark(void)'))


class Workflows(unittest.TestCase):
    def steps(self, name, job):
        with open(os.path.join(ROOT, '.github', 'workflows', name), encoding='utf-8') as f:
            job = yaml.safe_load(f)['jobs'][job]
        steps = job['steps']
        at = [i for i, s in enumerate(steps) if 'print_appearance_check.py' in s.get('run', '')]
        for i in at:
            self.assertNotIn('continue-on-error', steps[i])
        self.assertNotIn('continue-on-error', job)
        return job, steps, at

    def test_windows_with_its_theme_on_both_code_bases(self):
        job, steps, at = self.steps('build-windows.yml', 'dark-switch')
        self.assertEqual(job['strategy']['matrix']['runner'], ['windows-2022', 'windows-2025'])
        self.assertTrue(any('Start-Service -Name Themes' in s.get('run', '') for s in steps[:at[0]]))
        # at the runner's 100 percent and at 150
        self.assertEqual([re.findall(r'--scale (\d+)', steps[i]['run']) for i in at], [[], ['150']])
        for i in at:
            self.assertIn('--platform win-x86_64', steps[i]['run'])
            self.assertIn('--package "$package"', steps[i]['run'])
            # the second also when the first has failed
            self.assertEqual(steps[i]['if'], '${{ !cancelled() }}')

    def test_both_kinds_of_mac(self):
        job, steps, (at,) = self.steps('build-macos.yml', 'test')
        self.assertEqual(sorted(x['arch'] for x in job['strategy']['matrix']['include']), ['arm64', 'x86_64'])
        self.assertIn('--platform mac-universal', steps[at]['run'])
        self.assertTrue(any('Install from the disk image' == s.get('name') for s in steps[:at]))


if __name__ == '__main__':
    unittest.main()
