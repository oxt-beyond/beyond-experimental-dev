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

"""tools/ci/ui_tour_words.py: the words in the IDE's windows that do not
fit, that lie over others or that can hardly be read, with made-up windows
and pictures: each kind of thing it finds, and beside each the same words
where they are as they should be. And that the script which measures them
(moreWords in ui-tour-more.livecodescript) writes what is read here.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

import drawing_diff  # noqa: E402
import ui_tour_more  # noqa: E402
import ui_tour_words as words  # noqa: E402

WHITE, BLACK = (255, 255, 255), (0, 0, 0)
# a picture in which words can be read wherever they are
READ = [('%d,-20,%d,100' % (x, x + 1), BLACK) for x in range(0, 200, 3)]
BUTTON = dict(icon='false', style='transparent', menuMode='', textAlign='center', margins='4', opaque='false',
              disabled='false')
FIELD = dict(textAlign='left', dontWrap='false', vScrollbar='false', hScrollbar='false', scroll='0', opaque='false',
             disabled='false')


def button(name, box, width, height=14, text=None, shows=None, **how):
    return '\t'.join(('button', shows or box, box, str(width), str(height), '',
                      ';'.join('%s=%s' % x for x in dict(BUTTON, **how).items()), name, text or name))


def field(name, box, where, text='words', shows=None, **how):
    left, top, right, bottom = words.rect(where)
    return '\t'.join(('field', shows or box, box, str(right - left), str(bottom - top), where,
                      ';'.join('%s=%s' % x for x in dict(FIELD, **how).items()), name, text))


class Case(unittest.TestCase):

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.out = os.path.join(folder.name, 'light')
        self.pictures = 0

    def picture(self, *lines, **kw):
        """A picture of a window 200 by 100 whose title bar, 20 high, is in
        it too: the window's words, and what is painted on its white, boxes
        of the window in a colour (None: there is no picture), on a screen
        with scale pixels to a point; front: the boxes on the screen of the
        windows before it; scroll: how far its card is scrolled up."""
        self.pictures += 1
        paint = kw.get('paint', READ)
        out, name = kw.get('out', self.out), kw.get('name', 'picture-%d' % self.pictures)
        os.makedirs(os.path.join(out, 'shots'), exist_ok=True)
        with open(os.path.join(out, 'words.txt'), 'a', encoding='utf-8', newline='\n') as f:
            f.write('PICTURE\t%s\t500,300,700,420\t500,320,700,420\t%d\t%s\n' % (
                name, kw.get('scroll', 0), kw.get('front', '')))
            f.writelines(x + '\n' for x in lines)
        if paint is not None:
            scale = kw.get('scale', 1)
            wide, high = 200 * scale, 120 * scale
            pixels = bytearray(bytes(WHITE + (255,)) * (wide * high))
            for box, colour in paint:
                left, top, right, bottom = (scale * x for x in words.rect(box))
                for y in range(top + 20 * scale, bottom + 20 * scale):
                    pixels[4 * (y * wide + left):4 * (y * wide + right)] = bytes(colour + (255,)) * (right - left)
            with open(os.path.join(out, 'shots', name + '.png'), 'wb') as f:
                f.write(drawing_diff.write_png(wide, high, bytes(pixels)))

    def found(self, *lines, **kw):
        """What is found in one picture's window, as (control, what)."""
        if os.path.exists(os.path.join(self.out, 'words.txt')):
            os.remove(os.path.join(self.out, 'words.txt'))
        self.picture(*lines, **kw)
        return [(control, what) for _, control, what, _ in words.look(self.out)]


class TheRoom(Case):
    """Words that need more room than there is."""

    def test_a_label_that_fits_and_one_that_does_not(self):
        self.assertEqual(self.found(button('Fits', '10,10,60,30', 50)), [])
        self.assertEqual(self.found(button('Wide', '10,10,60,30', 58)), [('button "Wide"', 'is 8 too narrow')])

    def test_what_is_beside_the_words_takes_room_too(self):
        # as wide as its words: a label has room, and one with a mark, an
        # arrow or a frame has not
        for how, short in ((dict(style='checkbox'), words.MARK), (dict(style='radiobutton'), words.MARK),
                           (dict(style='menu', menuMode='option'), words.ARROW),
                           (dict(style='menu', menuMode='comboBox'), words.ARROW),
                           (dict(style='standard'), words.FRAME), (dict(style='rectangle'), words.FRAME)):
            with self.subTest(how):
                self.assertEqual(self.found(button('B', '10,10,60,30', 50, **how)),
                                 [('button "B"', 'is %d too narrow' % short)])
                self.assertEqual(self.found(button('B', '10,10,%d,30' % (60 + short), 50, **how)), [])

    def test_a_button_lower_than_its_words(self):
        # (two points are let off: no letter reaches the end of its line)
        self.assertEqual(self.found(button('Low', '10,10,60,22', 40, 14)), [])
        self.assertEqual(self.found(button('Low', '10,10,60,21', 40, 14)), [('button "Low"', 'is 3 too low')])

    def test_a_field_whose_line_goes_on_past_its_side(self):
        box, where = '10,10,60,30', '14,12,90,26'
        self.assertEqual(self.found(field('F', box, where, dontWrap='true')), [('field "F"', 'goes on 30 past its side')])
        # one that breaks its lines, or that can be scrolled, shows them
        self.assertEqual(self.found(field('F', box, where)), [])
        self.assertEqual(self.found(field('F', box, where, dontWrap='true', hScrollbar='true')), [])
        self.assertEqual(self.found(field('F', box, '14,12,60,26', dontWrap='true')), [])

    def test_a_field_whose_words_begin_left_of_it(self):
        def label(left, **how):
            return self.found(field('Copies', '10,10,110,30', '%d,14,102,28' % left, 'Number of copies:', **how))
        self.assertEqual(label(10), [])
        self.assertEqual(label(9), [('field "Copies"', 'begins 1 left of it')])
        # of words that end at its right, a point is how they were rounded
        self.assertEqual(label(9, textAlign='right'), [])
        self.assertEqual(label(2, textAlign='right'), [('field "Copies"', 'begins 8 left of it')])
        # and one that can be scrolled there lacks nothing
        self.assertEqual(label(2, hScrollbar='true'), [])

    def test_a_field_whose_lines_go_on_below_it(self):
        box, where = '10,10,60,30', '14,12,50,40'
        self.assertEqual(self.found(field('F', box, where)), [('field "F"', 'goes on 10 below it')])
        self.assertEqual(self.found(field('F', box, where, vScrollbar='true')), [])
        self.assertEqual(self.found(field('F', box, where, scroll='12')), [])
        self.assertEqual(self.found(field('F', box, '14,12,50,32')), [])

    def test_a_control_that_goes_on_past_the_side_of_its_window(self):
        # (the window is 200 wide)
        one = '%d,10,%d,30'
        self.assertEqual(self.found(button('Cut', one % (150, 230), 60)),
                         [('button "Cut"', 'is cut off, 22 of it, at the side of its window or group')])
        self.assertEqual(self.found(button('Cut', one % (-20, 60), 60)),
                         [('button "Cut"', 'is cut off, 12 of it, at the side of its window or group')])
        self.assertEqual(self.found(field('Cut', one % (150, 230), '154,12,212,26')),
                         [('field "Cut"', 'is cut off, 12 of it, at the side of its window or group')])
        # or of a group in it, which ends at 120
        self.assertEqual(self.found(button('Cut', one % (60, 140), 70, shows='60,10,120,30')),
                         [('button "Cut"', 'is cut off, 17 of it, at the side of its window or group')])
        # its end without words may be, and what is below the end of a page
        self.assertEqual(self.found(button('Not', one % (150, 230), 40, textAlign='left')), [])
        self.assertEqual(self.found(button('Not', '10,90,60,110', 40, shows='10,90,60,100')), [])

    def test_what_does_not_show_is_let_be(self):
        # outside the window, whose size is 200 by 100: a control the IDE
        # has put away
        self.assertEqual(self.found(button('Away', '210,10,220,30', 50), field('F', '10,110,60,130', '10,110,60,190')), [])


class OneOverTheOther(Case):

    def test_the_words_of_two_controls_in_one_place(self):
        one, other = button('One', '10,10,110,30', 80), field('Other', '60,10,160,30', '64,13,120,27', 'more')
        self.assertEqual(self.found(one, other), [('button "One"', 'is over field "Other"')])
        # two that only touch, and two whose boxes meet but not their words
        self.assertEqual(self.found(button('One', '10,10,60,30', 48), button('Other', '60,10,110,30', 48)), [])
        self.assertEqual(self.found(button('One', '10,10,160,30', 40, textAlign='left'), other), [])
        # nor two whose words share less than a letter
        one = button('One', '10,10,60,30', 46, textAlign='left')
        self.assertEqual(self.found(one, field('Other', '50,10,150,30', '54,13,110,27', 'more')), [])

    def test_the_place_of_a_buttons_words(self):
        box = '10,10,190,30'
        for how, place in ((dict(), (78, 122)), (dict(textAlign='left'), (12, 56)), (dict(textAlign='right'), (144, 188)),
                           (dict(style='checkbox'), (28, 72)), (dict(style='menu', menuMode='comboBox'), (12, 56))):
            with self.subTest(how):
                one = words.Words(button('B', box, 40, **how), (0, 0, 200, 100))
                self.assertEqual(one.place(), (place[0], 13, place[1], 27))
        # under a picture
        one = words.Words(button('B', '10,10,190,60', 40, icon='true'), (0, 0, 200, 100))
        self.assertEqual(one.place()[1::2], (46, 60))

    def test_what_an_opaque_one_covers_does_not_show(self):
        one = button('One', '10,10,110,30', 80)
        for cover in (field('Cover', '0,0,200,50', '4,4,40,18', opaque='true'),
                      button('Cover', '0,0,200,50', 40, style='opaque'), button('Cover', '0,0,200,50', 40, style='standard')):
            with self.subTest(cover):
                self.assertEqual(self.found(one, cover), [])
        # and one that covers the end of them alone leaves no words over words
        cover = field('Cover', '70,10,170,30', '74,13,120,27', 'more', opaque='true')
        self.assertEqual(self.found(one, cover), [])
        # the other way round it is under them, and shows nothing itself
        cover = field('Cover', '0,0,200,50', '4,4,196,40', opaque='true')
        self.assertEqual(self.found(cover, one), [('field "Cover"', 'is over button "One"')])


class HardToRead(Case):

    def test_words_of_the_colour_behind_them(self):
        one = button('Name', '10,10,110,30', 60)
        for ink, found in ((BLACK, []), ((90, 90, 90), []), ((225, 225, 225), [('button "Name"', 'is hard to read')])):
            with self.subTest(ink):
                self.assertEqual(self.found(one, paint=[('32,16,88,18', ink), ('40,14,42,26', ink)]), found)
        # nothing at all is painted where they should be
        self.assertEqual(self.found(one, paint=[]), [('button "Name"', 'is hard to read')])

    def test_a_disabled_control_is_let_off_more(self):
        ink = [('32,16,88,18', (175, 175, 175))]
        self.assertEqual(self.found(button('Name', '10,10,110,30', 60), paint=ink), [('button "Name"', 'is hard to read')])
        self.assertEqual(self.found(button('Name', '10,10,110,30', 60, disabled='true'), paint=ink), [])

    def test_white_on_black(self):
        paint = [('0,0,200,100', BLACK), ('16,16,60,18', WHITE)]
        self.assertEqual(self.found(field('F', '10,10,110,30', '14,12,70,26'), paint=paint), [])
        paint[1] = ('16,16,60,18', (40, 40, 40))
        self.assertEqual(self.found(field('F', '10,10,110,30', '14,12,70,26'), paint=paint), [('field "F"', 'is hard to read')])

    def test_a_speck_is_not_the_words(self):
        self.assertEqual(self.found(button('Name', '10,10,110,30', 60), paint=[('50,18,51,20', BLACK)]),
                         [('button "Name"', 'is hard to read')])
        # nor a larger one, where there are many
        one = field('F', '10,10,190,90', '14,14,186,86', 'some more words than that')
        self.assertEqual(self.found(one, paint=[('50,18,54,22', BLACK)]), [('field "F"', 'is hard to read')])
        self.assertEqual(self.found(one, paint=[('50,18,57,21', BLACK)]), [])
        # (of which as many as show are counted)
        one = field('F', '10,10,190,30', '14,14,186,70', 'some more words than that', vScrollbar='true')
        self.assertEqual(self.found(one, paint=[('50,18,54,21', BLACK)]), [])

    def test_a_line_at_the_end_of_a_page_that_goes_on(self):
        # (the window is 100 high, and the words 14)
        for top, found in ((90, 0), (86, 0), (85, 0), (84, 1), (70, 1)):
            with self.subTest(top):
                self.assertEqual(len(self.found(field('F', '10,%d,110,%d' % (top, top + 20),
                                                      '14,%d,70,%d' % (top + 8, top + 22)), paint=[], scale=2)), found)

    def test_a_screen_with_two_pixels_to_a_point(self):
        one, other = button('One', '10,10,60,30', 40), button('Other', '120,60,180,80', 40)
        self.assertEqual(self.found(one, other, scale=2, paint=[('18,16,50,18', BLACK)]), [('button "Other"', 'is hard to read')])
        self.assertEqual(self.found(one, other, scale=2, paint=[('18,16,50,18', BLACK), ('132,66,160,68', BLACK)]), [])
        # (a speck has four times the pixels there)
        self.assertEqual(self.found(one, other, scale=2, paint=[('18,16,50,18', BLACK), ('140,66,142,68', BLACK)]),
                         [('button "Other"', 'is hard to read')])

    def test_words_under_another_window(self):
        # a palette on the screen's 480,290 to 560,350: the window's left
        # part, down to 30
        one, other = button('One', '10,10,60,30', 40), button('Other', '80,10,130,30', 40)
        self.assertEqual(self.found(one, other, paint=[], front='480,290,560,350'), [('button "Other"', 'is hard to read')])
        self.assertEqual(self.found(one, other, paint=[], front='480,290,560,350 570,300,640,420'), [])
        # what they need is another matter
        self.assertEqual(self.found(button('Wide', '10,10,60,30', 58), front='480,290,560,350'),
                         [('button "Wide"', 'is 8 too narrow')])

    def test_a_mac_window_with_menus(self):
        # its card is scrolled up by their height, 22: the menus, on its
        # first points, do not show, and the rest is that much higher
        menus, one = button('File', '0,0,60,22', 30), button('One', '10,32,60,52', 40)
        ink = [('16,16,50,18', BLACK)]
        self.assertEqual(self.found(menus, one, paint=ink, scroll=22), [])
        self.assertEqual(self.found(menus, one, paint=ink), [('button "One"', 'is hard to read')])
        # and it goes on as far below
        self.assertEqual(self.found(button('Low', '10,95,60,115', 40), paint=[], scroll=22), [('button "Low"', 'is hard to read')])
        self.assertEqual(self.found(button('Low', '10,95,60,115', 40), paint=[]), [])

    def test_dots_are_not_words(self):
        self.assertEqual(self.found(button('Browse', '10,10,60,30', 40, text='...'), paint=[('30,22,31,23', BLACK)]), [])

    def test_a_picture_that_is_not_there_or_cannot_be_read(self):
        # what its words need is said all the same, and that it is all
        one = button('Wide', '10,10,60,30', 58)
        self.assertEqual(self.found(one, paint=None), [('button "Wide"', 'is 8 too narrow'), words.UNREAD[:2]])
        self.picture(one, name='broken')
        with open(os.path.join(self.out, 'shots', 'broken.png'), 'wb') as f:
            f.write(b'\x89PNG\r\n\x1a\nno more')
        self.assertEqual([x[2] for x in words.look(self.out)], ['is 8 too narrow', words.UNREAD[1]] * 2)
        # (of a window without words, a picture says nothing)
        self.assertEqual(self.found(button('Blank', '10,10,60,30', 4, text=' '), paint=None), [])


class TheLines(Case):

    def test_a_thing_in_several_pictures_is_said_once(self):
        wide = button('Left', '10,10,60,30', 72, text='Left (Counter Clockwise)')
        again = button('Left', '10,70,60,90', 72, text='Left (Counter Clockwise)')
        self.picture(wide, again, button('OK', '10,40,60,60', 20), name='g09-rotate-by')
        self.picture(wide, name='g09-again')
        self.picture(wide, name='g10-again')
        self.assertEqual(words.lines(self.out), [
            'WORDS g09-rotate-by (and 2 more): button "Left" is 22 too narrow: Left (Counter Clockwise)'])

    def test_only_what_another_run_has_not(self):
        before = self.out + '-before'
        self.picture(button('Old', '10,10,60,30', 58), name='a', out=before)
        self.picture(button('Old', '10,10,60,30', 58), button('New', '70,10,120,30', 58), name='a')
        self.assertEqual(words.lines(self.out, before), ['WORDS a: button "New" is 8 too narrow: New'])

    def test_pictures_that_are_missing_are_said_once(self):
        for name in 'abc':
            self.picture(button('Fits', '10,10,60,30', 40), name=name, paint=None if name > 'a' else READ)
        said = ['WORDS b (and 1 more): its picture cannot be read: only the room for its words was looked at']
        self.assertEqual(words.lines(self.out), said)
        # and also when they are missing in the run before
        self.assertEqual(words.lines(self.out, self.out), said)

    def test_the_program(self):
        self.picture(button('Wide', '10,10,60,30', 58), name='a')
        self.picture(button('Fits', '10,10,60,30', 40), name='b')
        with contextlib.redirect_stdout(io.StringIO()) as said:
            self.assertEqual(words.main([self.out]), 0)
        self.assertEqual(said.getvalue().splitlines(), [
            'WORDS a: button "Wide" is 8 too narrow: Wide', '2 pictures of windows, 1 things to look at.'])
        with contextlib.redirect_stdout(io.StringIO()) as said:
            words.main([self.out, '--before', self.out])
        self.assertEqual(said.getvalue(), '2 pictures of windows, 0 things to look at.\n')

    def test_a_run_that_measured_nothing(self):
        self.assertEqual(words.lines(self.out), [])

    def test_a_line_that_is_cut_short_or_says_why_there_is_none(self):
        whole = button('Wide', '10,10,60,30', 58)
        self.picture('ERROR\t353,1,2,x', whole[:40], whole, name='a')
        # (and the words after a window that cannot be read are not those of
        # the one before it)
        with open(os.path.join(self.out, 'words.txt'), 'a', encoding='utf-8') as f:
            f.write('PICTURE\tb\t500,3\n%s\nPICTURE\tc' % button('Other', '10,10,60,30', 58))
        self.assertEqual(words.lines(self.out), ['WORDS a: button "Wide" is 8 too narrow: Wide'])
        with open(os.path.join(self.out, 'words.txt'), 'w', encoding='utf-8') as f:
            f.write('PICTURE\ta\n%s\n' % whole)
        self.assertEqual(words.lines(self.out), [])


class TheScript(unittest.TestCase):
    """What moreWords writes is what is read here."""

    @classmethod
    def setUpClass(cls):
        with open(ui_tour_more.STEPS, encoding='utf-8') as f:
            script = f.read()
        cls.window = re.search(r'(?ms)^command moreWords .*?^end moreWords$', script).group(0)
        cls.control = re.search(r'(?ms)^function moreWordsOf .*?^end moreWordsOf$', script).group(0)

    def test_the_windows_line(self):
        self.assertIn('put "PICTURE" & tab & pFile & tab & pRect & tab & the rect of stack tOf & tab & '
                      'the vScroll of stack tOf & \\\n            tab & word 1 to -1 of tFront & return', self.window)
        self.assertIn('URL ("binfile:" & sOut & "/../words.txt")', self.window)

    def test_a_controls_line(self):
        line = re.search(r'(?s)return (tKind .*)\nend moreWordsOf', self.control).group(1)
        self.assertEqual(line.count('& tab &') + 1, len(button('B', '1,1,2,2', 1).split('\t')))
        self.assertEqual(len(button('B', '1,1,2,2', 1).split('\t')), len(field('F', '1,1,2,2', '1,1,2,2').split('\t')))
        # and how it is drawn, of a button and of a field
        keys = [set(x.split(',')) for x in re.findall(r'(?m)^ *repeat for each item tKey in "([^"]*)"$', self.control)]
        self.assertEqual(keys, [set(BUTTON) - {'icon'}, set(FIELD)])
        self.assertIn('put "icon=" & ', self.control)


if __name__ == '__main__':
    unittest.main()
