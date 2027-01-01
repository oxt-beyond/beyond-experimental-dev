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

"""tools/ci/pdf_page.py: that one page is the same in the words of two versions
of cairo, and that each thing that can differ is found and named.

The tests write a document (Sample) with every kind of mark in the words of
cairo 1.15.2, and with one thing changed in those of 1.18: from the top of the
page down instead of from the bottom up, its font a TrueType one instead of one
redrawn as CFF, the letters' widths with their fractions instead of without, the
links and places in another part of the file. A comparison that cannot see a
difference still says that there is none, so each change must be named by what
it is.

  python3 -m unittest discover -s tools/ci/tests
"""

import contextlib
import io
import os
import struct
import sys
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, os.path.join(HERE, 'thirdparty', 'fonts'))

import make_fonts  # noqa: E402
import pdf_page  # noqa: E402


def truetype(boxes, first):
    """The parts of a TrueType font that say what its glyphs look like: a box for
    each, the first the one of no character. Codes from first on are theirs."""
    glyphs, places = b'', [0]
    for box in boxes:
        if box:
            left, bottom, right, top = [round(x * 2.048) for x in box]
            glyphs += struct.pack('>5h', 1, left, bottom, right, top) + struct.pack('>HH', 3, 0) + b'\1' * 4
            glyphs += struct.pack('>8h', left, 0, right - left, 0, bottom, top - bottom, 0, bottom - top)
        places.append(len(glyphs))
    return make_fonts.truetype({
        b'head': bytes(18) + struct.pack('>H', 2048) + bytes(30) + struct.pack('>HH', 1, 0),
        b'loca': struct.pack('>%dI' % len(places), *places), b'glyf': glyphs,
        b'cmap': struct.pack('>HHHHI', 0, 1, 1, 0, 12) + struct.pack(
            '>5H%dH' % (len(boxes) - 1), 6, 8 + 2 * len(boxes), 0, first, len(boxes) - 1, *range(1, len(boxes)))})


class Sample:
    """A document of two pages with one mark of each kind, or with one of them
    changed: every keyword of write() is a thing that can be otherwise. Places
    are from the page's top left corner."""

    WIDTH, HEIGHT = 300, 200
    LETTERS = 'ABC'
    # (what 1230, 1271 and 1310 units of 2048 are)
    WIDTHS = 600.586, 620.605, 639.648

    def __init__(self, new):
        """new: whether in the words of cairo 1.18, or in those of 1.15.2."""
        self.new, self.objects, self.resources = new, [], {}

    # -- the file
    def add(self, says, data=None):
        """Puts an object into the file; its number."""
        if data is not None:
            data = zlib.compress(data)
            says = says[:-2] + '/Filter /FlateDecode /Length %d >>' % len(data)
        self.objects.append(says.encode('latin-1') + (b'' if data is None else b'\nstream\n' + data + b'\nendstream'))
        return len(self.objects)

    def file(self, root, info):
        data, places = b'%PDF-1.5\n', []
        for i, says in enumerate(self.objects):
            places.append(len(data))
            data += b'%d 0 obj\n%s\nendobj\n' % (i + 1, says)
        table = b''.join(b'%010d 00000 n \n' % x for x in places)
        return data + b'xref\n0 %d\n0000000000 65535 f \n%strailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\n' % (
            len(places) + 1, table, len(places) + 1, root, info) + b'startxref\n%d\n%%%%EOF\n' % len(data)

    def resource(self, kind, number):
        """A name for an object in the drawing."""
        self.resources.setdefault(kind, []).append(number)
        return '/%s%d' % (kind[0].lower(), len(self.resources[kind]) - 1)

    def named_resources(self):
        said = ' '.join('/%s << %s >>' % (kind, ' '.join('/%s%d %s' % (
            kind[0].lower(), i, '%d 0 R' % x if isinstance(x, int) else x) for i, x in enumerate(listed)))
                        for kind, listed in self.resources.items())
        return '<< %s >>' % said

    # -- places, as one or the other version of cairo writes them
    def y(self, y):
        return y if self.new else self.HEIGHT - y

    def matrix(self, across, up, x, y):
        """What makes a thing so wide and high, with its left bottom corner there."""
        return '%g 0 0 %g %g %g' % (across, -up if self.new else up, x, self.y(y))

    def box(self, left, top, right, bottom):
        tall = bottom - top
        return '%g %g %g %g re' % (left, self.y(top), right - left, tall if self.new else -tall)

    def path(self, points):
        return ' '.join('%g %g %s' % (x, self.y(y), 'l' if i else 'm') for i, (x, y) in enumerate(points))

    @staticmethod
    def colour(red, green, blue, line=False):
        return '%g %g %g %s' % (red, green, blue, 'RG' if line else 'rg')

    def settings(self, says):
        return self.resource('ExtGState', '<< %s >>' % says) + ' gs'

    # -- the font
    def font(self, name, box_of_b, behind, widths):
        said = '/Type /Font /BaseFont /ABCDEF+%s /FirstChar 65 /LastChar 67 /Encoding /WinAnsiEncoding' % name
        boxes = [box for letter, _, box in make_fonts.GLYPHS if letter in ('.notdef', 'A', 'B', 'C')]
        boxes[2] = box_of_b or boxes[2]
        if self.new:
            program = self.add('<< >>', truetype(boxes, 65))
            described = self.add('<< /Type /FontDescriptor /FontName /ABCDEF+%s /FontFile2 %d 0 R >>' % (name, program))
        else:
            program = self.add('<< /Subtype /Type1C >>', make_fonts.cff(
                charstrings={'B': make_fonts.type2_charstring(620, box_of_b)} if box_of_b else None))
            described = self.add('<< /Type /FontDescriptor /FontName /ABCDEF+%s /FontFile3 %d 0 R >>' % (name, program))
            widths = [int(x) for x in widths]
        text = self.add('<< >>', b'1 begincodespacerange <00> <ff> endcodespacerange 1 beginbfrange <41> <43> [%s] '
                                 b'endbfrange' % b' '.join(b'<%s>' % x.encode('utf-16-be').hex().encode() for x in behind))
        return self.resource('Font', self.add('<< %s /Subtype /%s /FontDescriptor %d 0 R /ToUnicode %d 0 R /Widths [%s] >>' % (
            said, 'TrueType' if self.new else 'Type1', described, text, ' '.join('%g' % x for x in widths))))

    def emoji_font(self, coloured, low, finer):
        """A font of one glyph, for the code 1, that is a picture of 8 by 2 points
        of which half are drawn: coloured, with finer times as many pixels in each
        direction, or in the colour of the text, as cairo 1.15.2 printed an emoji.
        low: how far below the line it begins."""
        put, resources = '1.25 0 0 1.25 0 %g cm ' % -low, ''
        if coloured:
            size = '/Width %d /Height %d' % (8 * finer, 2 * finer)
            covers = self.add('<< /Type /XObject /Subtype /Image %s /ColorSpace /DeviceGray '
                              '/BitsPerComponent 8 >>' % size, b''.join(
                                  bytes(x for x in line for _ in range(finer)) * finer
                                  for line in ((255, 255, 255, 200, 90, 0, 0, 0), (0, 0, 0, 90, 200, 255, 255, 255))))
            picture = self.add('<< /Type /XObject /Subtype /Image %s /ColorSpace /DeviceRGB '
                               '/BitsPerComponent 8 /SMask %d 0 R >>' % (size, covers), bytes([250, 200, 0]) * 16 * finer ** 2)
            glyph, resources = '1.25 0 d0 ' + put + '/x0 Do', '/XObject << /x0 %d 0 R >>' % picture
        else:
            glyph = '1.25 0 0 0 1.25 1 d1 q ' + put + 'BI /IM true /W 8 /H 2 /BPC 1 /D [1 0] ID \xf0\x0f EI Q'
        text = self.add('<< >>', b'1 begincodespacerange <00> <ff> endcodespacerange 1 beginbfchar <01> <d83dde00> endbfchar')
        return self.resource('Font', self.add(
            '<< /Type /Font /Subtype /Type3 /FontBBox [0 0 2 2] /FontMatrix [1 0 0 1 0 0] /FirstChar 1 /LastChar 1 /Widths [1.25] '
            '/Encoding << /Differences [1 /1] >> /CharProcs << /1 %d 0 R >> /Resources << %s >> /ToUnicode %d 0 R >>' % (
                self.add('<< >>', glyph.encode('latin-1')), resources, text)))

    # -- the document
    def write(self, size=(300, 200), box=(20, 20, 120, 80), box_colour=(1, 0.5, 0), letters='ABC', text_at=(30, 120),
              text_size=12, text_colour=(0, 0, 0), font='Tiny', box_of_b=None, behind='ABC', widths=WIDTHS, apart=0,
              corners=((20, 140), (120, 140), (70, 190)), closed=True, pen=2, pen_colour=(0, 0, 1), ends=0, joins=0,
              sharp=10, dashes='[4 2] 1', alpha=0.5, ink='Multiply', cut=((150, 100), (200, 100), (175, 150)),
              kept=(210, 100, 240, 150), pixel=200, shows=128, picture_at=(150, 20, 190, 60), smooth=True,
              stops=((1, 0, 0), (0, 0, 1)), along=(200, 20, 280, 20), beyond='true', covered=0.25, up_to=230,
              in_group=(0, 1, 0), group_alpha=0.5, extra='', inline=60, link=(20, 20, 120, 80), to='https://openxtalk.org/', other_to='chapter',
              place=(1, 20, 30), marks=(('One', 0, 10, True), ('Two', 1, 20, False)), title='The title', coloured=False,
              low=0.25, finer=1, darkened=False, writer=None, pattern=None, framed=None):
        """pattern: 'page' or 'group' when the gradient is what an area of the page, or of a
        group, is filled with, instead of all that is behind a box. framed: a box in the group
        that is seen through, with a line around it."""
        pieces = ['1 0 0 -1 0 %g cm' % self.HEIGHT] if self.new else []
        # an area, a line around a triangle, and three letters
        pieces += ['q', self.colour(*box_colour), self.box(*box), 'f Q']
        pieces += ['q', self.colour(*pen_colour, line=True), '%g w %d J %d j %g M %s d' % (pen, ends, joins, sharp, dashes),
                   self.path(corners) + (' h' if closed else ''), 'S Q']
        name = self.font(font, box_of_b, behind, widths)
        shown = ')%g(' % -apart if apart else ''
        pieces += ['q', self.colour(*text_colour), 'BT', self.matrix(text_size, text_size, *text_at) + ' Tm', name + ' 1 Tf',
                   '[(%s)] TJ' % shown.join(letters), 'ET Q']
        pieces += ['q 0.2 0.2 0.2 rg BT', self.matrix(12, 12, 80, 120) + ' Tm', self.emoji_font(coloured, low, finer) + ' 1 Tf',
                   '<01> Tj ET Q']
        # areas that show what is under them, that change it, and that are cut
        pieces += ['q', self.settings('/ca %g' % alpha), self.colour(0, 0.5, 0), self.box(100, 60, 140, 90), 'f Q']
        pieces += ['q', self.settings('/BM /%s' % ink), self.colour(0.5, 0.5, 0), self.box(100, 95, 140, 110), 'f Q']
        pieces += ['q', self.path(cut) + ' h W n', self.colour(0.5, 0, 0), self.box(150, 100, 200, 150), 'f Q']
        pieces += ['q', self.box(*kept), 'W n', self.colour(0.5, 0, 0.5), self.box(200, 90, 250, 160), 'f Q']
        # pictures: one of its own with parts that show less, and one in the drawing
        left, top, right, bottom = picture_at
        mask = self.add('<< /Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceGray /BitsPerComponent 8 >>',
                        bytes([255, 255, shows, 0]))
        picture = self.add('<< /Type /XObject /Subtype /Image /Width 2 /Height 2 /ColorSpace /DeviceRGB /BitsPerComponent 8 '
                           '/Interpolate %s /SMask %d 0 R >>' % ('true' if smooth else 'false', mask),
                           bytes([pixel, 0, 0, 0, 200, 0, 0, 0, round(200 * shows / 255) if darkened else 200, 90, 90, 90]))
        pieces += ['q', self.matrix(right - left, bottom - top, left, bottom) + ' cm',
                   self.resource('XObject', picture) + ' Do Q']
        pieces += ['q', self.matrix(10, 10, 260, 180) + ' cm', 'BI /W 2 /H 1 /CS /G /BPC 8 ID \xff%c EI' % inline, 'Q']
        # a gradient, an area that a mask covers a part of, and a group
        function = '<< /FunctionType 2 /Domain [0 1] /N 1 /C0 [%g %g %g] /C1 [%g %g %g] >>' % (stops[0] + stops[1])
        shading = ('<< /ShadingType 2 /ColorSpace /DeviceRGB /Coords [%g %g %g %g] /Domain [0 1] /Extend [%s %s] /Function %s >>'
                   % (along + (beyond, beyond, function)))
        if pattern:
            # (its places are those of the page as it is given, or of the group, not those of the drawing so far)
            filled = self.add('<< /Type /Pattern /PatternType 2 /Matrix [1 0 0 -1 %s 200] /Shading %s >>' % (
                '-40' if pattern == 'group' else '0', shading))
            drawn = '/Pattern cs %s scn %s f'
            if pattern == 'group':
                filled = self.add('<< /Type /XObject /Subtype /Form /BBox [0 0 300 200] /Matrix [1 0 0 %s] '
                                  '/Resources << /Pattern << /own %d 0 R >> >> >>' % ('-1 40 200' if self.new else '1 40 0', filled),
                                  (drawn % ('/own', '160 140 80 40 re')).encode())
                pieces += ['q', self.resource('XObject', filled) + ' Do Q']
            else:
                pieces += ['q', drawn % (self.resource('Pattern', filled), self.box(200, 20, 280, 60)), 'Q']
        else:
            pieces += ['q', self.box(200, 20, 280, 60), 'W n', '1 0 0 1 0 0 cm' if self.new else '1 0 0 -1 0 200 cm',
                       self.resource('Shading', self.add(shading)) + ' sh Q']
        group = '<< /Type /XObject /Subtype /Form /BBox [0 0 300 200] /Group << /S /Transparency /I true /CS /%s >> >>'
        cover = self.add(group % 'DeviceGray', ' '.join(
            '%g g %s f' % (shade, self.box(left, 0, right, 200)) for left, right, shade in (
                (0, up_to, covered), (up_to, 300, 1)) if left < right).encode())
        pieces += ['q', self.settings('/SMask << /S /Luminosity /G %d 0 R >>' % cover), self.colour(0, 0, 0),
                   self.box(210, 70, 250, 85), 'f Q']
        inside = self.add(group % 'DeviceRGB', ('%s %s f %s %s f%s' % (
            self.colour(*in_group), self.box(20, 90, 50, 110), self.colour(1, 1, 0), self.box(40, 90, 70, 110),
            ' %s S' % self.box(*framed) if framed else '')).encode())
        pieces += ['q', self.settings('/ca %g' % group_alpha), self.resource('XObject', inside) + ' Do Q', extra]

        # the pages, what is around them, and what the document says of itself
        drawing = self.add('<< >>', '\n'.join(pieces).encode('latin-1'))
        empty = self.add('<< >>', b'')
        pages = len(self.objects) + 3
        links = []
        for (x, y, right, bottom), leads in ((link, to), ((150, 20, 190, 60), other_to)):
            leads = '/A << /Type /Action /S /URI /URI (%s) >>' % leads if ':' in leads else '/Dest %s' % (
                '(%s)' % leads if self.new else '/' + leads)
            links.append('%d 0 R' % self.add('<< /Type /Annot /Subtype /Link /Rect [%g %g %g %g] %s >>' % (
                x, self.HEIGHT - bottom, right, self.HEIGHT - y, leads)))
            pages += 1
        kids = [self.add('<< /Type /Page /Parent %d 0 R /MediaBox [0 0 %g %g] /Contents %d 0 R /Resources %s /Annots [%s] >>' % (
            (pages,) + size + (drawing, self.named_resources(), ' '.join(links)))),
                self.add('<< /Type /Page /Parent %d 0 R /MediaBox [0 0 300 200] /Contents %d 0 R >>' % (pages, empty))]
        assert self.add('<< /Type /Pages /Kids [%d 0 R %d 0 R] /Count 2 >>' % tuple(kids)) == pages

        def leads_to(page, x, y):
            # (1.15.2 gave how many pages are before it, which is not what PDF asks for)
            return '[%s /XYZ %g %g 0]' % ('%d 0 R' % kids[page] if self.new else page, x, self.HEIGHT - y)
        places = '/chapter ' + leads_to(*place)
        root = '/Names << /Dests << /Names [(chapter) %s] >> >>' % leads_to(*place) if self.new else '/Dests << %s >>' % places
        outline, number = [], len(self.objects) + 1
        for i, (name, page, y, is_open) in enumerate(marks):
            more = ' /Next %d 0 R' % (number + i + 1) if i + 1 < len(marks) else ''
            outline.append(self.add('<< /Title (%s) /Dest %s /Count %d%s >>' % (
                name, leads_to(page, 0, y), 1 if is_open else -1, more)))
        outlines = self.add('<< /Type /Outlines%s >>' % (' /First %d 0 R' % outline[0] if outline else ''))
        root = self.add('<< /Type /Catalog /Pages %d 0 R /Outlines %d 0 R %s >>' % (pages, outlines, root))
        writer = ('cairo 1.18.6 (https://cairographics.org)' if self.new else '') if writer is None else writer
        info = self.add('<< /Title (%s) /CreationDate (D:%d) %s >>' % (
            title, 20261226 if self.new else 2015, '/Producer (%s)' % writer if writer else ''))
        return self.file(root, info)


def old(**changes):
    return Sample(False).write(**changes)


def new(**changes):
    return Sample(True).write(**changes)


# Everything that can be otherwise, and how a person is told of it
CHANGES = (
    ('the page is wider', dict(size=(301, 200)), 'page 1: it is (0, 0, 301, 200) and was (0, 0, 300, 200)'),
    ('an area is elsewhere', dict(box=(20, 20.5, 120, 80)), 'an area at 20,120,120,180: its path is a rectangle, (20, 120, 120, 179.5)'),
    ('an area is another one', dict(box=(20, 20, 119, 80)), 'its path is a rectangle, (20, 120, 119, 180), and was (20, 120, 120, 180)'),
    ('an area has another colour', dict(box_colour=(1, 0.5, 0.01)), 'its colour is (1, 0.5, 0.01) and was (1, 0.5, 0)'),
    ('an area shows less through', dict(alpha=0.6), 'its transparency is 0.6 and was 0.5'),
    ('an area has another ink', dict(ink='Screen'), "its ink is 'Screen' and was 'Multiply'"),
    ('a line goes elsewhere', dict(corners=((20, 140), (120, 141), (70, 190))), 'a line at'),
    ('a line is not closed', dict(closed=False), 'its path is'),
    ('a line is wider', dict(pen=2.1), 'its width is (2.1, 2.1, 0) and was (2, 2, 0)'),
    ('a line has another colour', dict(pen_colour=(0, 0, 0.9)), 'its colour is (0, 0, 0.9) and was (0, 0, 1)'),
    ('a line has round ends', dict(ends=1), 'its ends is 1 and was 0'),
    ('a line has round corners', dict(joins=1), 'its corners is 1 and was 0'),
    ('a line has sharper corners', dict(sharp=4), 'its corners is 4 and was 10'),
    ('a line has other dashes', dict(dashes='[4 3] 1'), 'its dashes is (4, 3) and was (4, 2)'),
    ('a line\'s dashes begin elsewhere', dict(dashes='[4 2] 0'), 'its dashes is 0 and was 1'),
    ('a letter is another one', dict(letters='ABA', behind=('A', 'B', 'C')), "the letter 'C' of Tiny"),
    ('a letter is missing', dict(letters='AB'), "the letter 'C' of Tiny"),
    ('a letter stands for another', dict(behind='AbC'), "the letter 'B' of Tiny"),
    ('a letter stands for two', dict(behind=('A', 'fi', 'C')), "the characters behind it is 'fi' and was 'B'"),
    ('the letters are further along', dict(text_at=(30.1, 120)), 'its place in its line is (12, 0, 0, 12, 30.1, 80) and was'),
    ('the letters are lower', dict(text_at=(30, 120.1)), '30, 79.9) and was (12, 0, 0, 12, 30, 80)'),
    ('the letters are larger', dict(text_size=12.1), 'its place in its line is (12.1, 0, 0, 12.1, 30, 80)'),
    ('the letters are further apart', dict(apart=10), 'its place in its line is (12, 0, 0, 12, 30.12, 80) and was'),
    ('a letter is wider', dict(widths=(600.586, 623.5, 639.648)), 'its width is 623.5 and was 620'),
    ('the letters have another colour', dict(text_colour=(0, 0, 0.2)), 'its colour is (0, 0, 0.2) and was (0, 0, 0)'),
    ('the font is another one', dict(font='Tiny-Bold'), 'its font is Tiny-Bold'),
    ('a letter has another shape', dict(box_of_b=(80, 0, 545, 650)), 'its shape measures ((80.078, 0, 544.922, 649.902)'),
    ('an emoji is in its colours', dict(coloured=True), 'what is in it: mark 1, a picture of 8 by 2 at 0,-3,15,12: its pixels'),
    ('an emoji has more pixels', dict(coloured=True, finer=2), 'its pixels: 16x4 pixels, not 8x2'),
    ('an emoji is lower', dict(low=0.3), 'its place is (15, 0, 0, 15, 0, -3.6) and was (15, 0, 0, 15, 0, -3)'),
    ('a picture\'s pixel is lighter', dict(pixel=203), 'its pixels: 1 of its 4 pixels differ, by up to 3 of 255'),
    ('a picture shows more', dict(shows=130), 'its pixels: other parts of it show'),
    ('a picture is elsewhere', dict(picture_at=(151, 20, 191, 60)), 'its place is (40, 0, 0, 40, 151, 140) and was'),
    ('a picture is larger', dict(picture_at=(150, 20, 191, 60)), 'its place is (41, 0, 0, 40, 150, 140) and was'),
    ('a picture has blocks for pixels', dict(smooth=False), 'how it is made larger is False and was True'),
    ('a picture in the drawing is darker', dict(inline=50), 'its pixels: 1 of its 2 pixels differ, by up to 10 of 255'),
    ('a gradient has other colours', dict(stops=((1, 0, 0), (0, 0, 0.9))), 'its colours is'),
    ('a gradient goes elsewhere', dict(along=(200, 20, 270, 20)), 'points is (200, 20, 270, 20) and was (200, 20, 280, 20)'),
    ('a gradient ends', dict(beyond='false'), 'beyond is (False, False)'),
    ('a shape is cut out of another', dict(cut=((150, 100), (200, 100), (180, 150))), 'what is cut away from it is'),
    ('a box is cut out of another', dict(kept=(210, 100, 241, 150)), 'what is left of it is (210, 50, 241, 100) and was'),
    ('a mask covers more', dict(covered=0.3), 'what covers it: mark 1, an area at 0,0,230,200: its colour is'),
    ('a mask covers a larger part', dict(up_to=235), 'its path is a rectangle, (0, 0, 235, 200), and was (0, 0, 230, 200)'),
    ('a group has something else in it', dict(in_group=(0, 0.9, 0)), 'what is in it: mark 1, an area at 20,90,50,110: its colour'),
    ('a group shows less through', dict(group_alpha=0.4), 'a group of 2 at 20,90,70,110: its transparency is 0.4 and was 0.5'),
    ('there is one more thing', dict(extra='0 0 1 1 re f'), 'there were 15 marks and are 16, the first of the others is an area at 0,'),
    ('a link has another area', dict(link=(20, 20, 121, 80)), 'of its links, one is ((20, 120, 121, 180)'),
    ('a link goes to another address', dict(to='https://openxtalk.org/x'), "'https://openxtalk.org/x') and was"),
    ('a link goes to no place', dict(other_to='chapters'), "'nowhere') and was ((150, 140, 190, 180), (2, 'XYZ', 20, 170))"),
    ('a place is on another page', dict(place=(0, 20, 30)), "(1, 'XYZ', 20, 170)) and was ((150, 140, 190, 180), (2, 'XYZ', 20, 170))"),
    ('a bookmark has another name', dict(marks=(('One', 0, 10, True), ('2', 1, 20, False))), "one is ('2', (2, 'XYZ', 0, 180), False, ())"),
    ('a bookmark goes elsewhere', dict(marks=(('One', 0, 11, True), ('Two', 1, 20, False))), "one is ('One', (1, 'XYZ', 0, 189), True, ())"),
    ('a bookmark is closed', dict(marks=(('One', 0, 10, False), ('Two', 1, 20, False))), "one is ('One', (1, 'XYZ', 0, 190), False, ())"),
    ('a bookmark is missing', dict(marks=(('One', 0, 10, True),)), 'there were 2 bookmarks and are 1'),
    ('the title is another one', dict(title='A title'), "of its entries about itself, one is ('Title', 'A title') and was ('Title', 'The title')"),
)


class TheSame(unittest.TestCase):
    def test_two_ways_of_writing_one_page(self):
        self.assertNotEqual(old(), new())
        for a, b in ((old(), new()), (new(), old()), (old(), old()), (new(), new())):
            self.assertIsNone(pdf_page.compare(a, b))

    def test_numbers_that_are_rounded(self):
        for changes in (dict(box=(20.004, 20.01, 119.99, 80)), dict(box_colour=(1, 0.501, 0)), dict(text_at=(30.01, 120)),
                        dict(alpha=0.501), dict(pixel=201), dict(widths=(600, 620, 639)), dict(box_of_b=(81, 0, 540, 649))):
            self.assertIsNone(pdf_page.compare(old(), new(**changes)), changes)

    def test_a_rectangle_begins_at_another_corner(self):
        round_the_other_way = '0 0 1 rg 0 0 m 0 10 l 10 10 l 10 0 l h f'
        self.assertIsNone(pdf_page.compare(old(extra='0 0 1 rg 0 200 10 -10 re f'), new(extra='0 0 1 rg 0 0 10 10 re f')))
        self.assertIsNone(pdf_page.compare(old(extra='0 0 1 rg 0 200 10 -10 re f'), new(extra=round_the_other_way)))
        # where its line has dashes that shows
        self.assertIsNone(pdf_page.compare(old(extra='0 200 10 -10 re S'), new(extra='0 10 10 -10 re S')))
        self.assertIn('its path', pdf_page.compare(old(extra='[3 2] 0 d 0 200 10 -10 re S'),
                                                   new(extra='[3 2] 0 d 0 10 10 -10 re S')))

    def test_what_does_not_show(self):
        """Marks that are cut away, groups that change nothing, and a mask of one
        shade, which is a transparency."""
        for extra in ('q 0 0 5 5 re W n 10 10 5 5 re f Q', 'q 1 0 0 1 400 0 cm 0 0 5 5 re f Q', 'q 0 0 0 0 re W n 0 0 5 5 re f Q',
                      'q W n 0 0 5 5 re f Q'):
            self.assertIsNone(pdf_page.compare(old(), new(extra=extra)), extra)
        # the area that is under the mask is the only black one, and shows by a quarter
        for document in (old(up_to=300), new(up_to=300)):
            marks = [m for m in pdf_page.Shown(document).pages[0].marks if m.kind == 'area' and m['colour'] == (0, 0, 0)]
            self.assertEqual([(m['mask'], round(m['alpha'], 6)) for m in marks], [(None, 0.25)])

    def test_a_gradient_that_an_area_is_filled_with(self):
        """What cairo writes instead of a gradient behind a path, when a line goes around the same
        path: both at once."""
        for a in (old, new):
            for b in (old, new):
                for pattern in ('page', 'group'):
                    self.assertIsNone(pdf_page.compare(a(), b(pattern=pattern)), pattern)
                    self.assertIsNone(pdf_page.compare(a(pattern=pattern), b()), pattern)
        # the area of a path that is no box, and its line
        path = '10 10 m 60 10 l 30 50 l h '
        apart = 'q /Pattern cs /p0 scn %s f Q q 3 w %s S Q' % (path, path)
        at_once = 'q /Pattern cs /p0 scn 3 w %s B Q' % path
        page = pdf_page.Shown(new(pattern='page', extra=at_once)).pages[0]
        self.assertEqual([m.kind for m in page.marks[-2:]], ['gradient', 'line'])
        self.assertEqual([rule for rule, _ in page.marks[-2]['cut']], ['winding'])
        self.assertIsNone(pdf_page.compare(new(pattern='page', extra=apart), new(pattern='page', extra=at_once)))
        # and a colour again behind it
        self.assertIsNone(pdf_page.compare(new(extra='1 0 0 rg 0 0 5 5 re f'),
                                           new(pattern='page', extra='/Pattern cs /p0 scn 1 0 0 rg 0 0 5 5 re f')))

    def test_fonts_that_are_drawn_again_have_no_name(self):
        self.assertIsNone(pdf_page.compare(old(font='CairoFont-0-0'), new(font='Tiny')))


class Differences(unittest.TestCase):
    def test_each_is_found_and_named(self):
        was = old()
        for name, changes, says in CHANGES:
            with self.subTest(name):
                found = pdf_page.compare(was, new(**changes))
                self.assertIsNotNone(found)
                self.assertIn(says, found)
                # and it is one of the two, not of how they are written
                if 'extra' not in changes:     # (which is in the same words in both)
                    self.assertIsNone(pdf_page.compare(old(**changes), new(**changes)))
                self.assertIsNotNone(pdf_page.compare(old(**changes), new()))

    def test_a_gradient_of_an_area_is_compared_as_any_other(self):
        gradients = [x for x in CHANGES if x[0].startswith('a gradient ')]
        self.assertEqual(len(gradients), 3)
        for name, changes, says in gradients:
            for pattern in ('page', 'group'):
                with self.subTest(name, pattern=pattern):
                    self.assertIn(says, pdf_page.compare(old(), new(pattern=pattern, **changes)))
        # another path, and another way to fill it
        path = '/Pattern cs /p0 scn 10 10 m 60 10 l 30 %d l h 20 12 5 5 re %s'
        was = new(pattern='page', extra=path % (50, 'f'))
        self.assertIn('what is cut away from it is', pdf_page.compare(was, new(pattern='page', extra=path % (51, 'f'))))
        self.assertIn('what is cut away from it is', pdf_page.compare(was, new(pattern='page', extra=path % (50, 'f*'))))
        # one that is seen through with its line as one thing is another thing than both of them
        self.assertIn('together', pdf_page.compare(
            new(pattern='page', extra='/e0 gs /Pattern cs /p0 scn 10 10 9 9 re f 10 10 9 9 re S'),
            new(pattern='page', extra='/e0 gs /Pattern cs /p0 scn 10 10 9 9 re B')))

    def test_everything_that_can_be_otherwise_is_tried(self):
        """Each keyword of the sample is changed by one of the changes."""
        words = Sample.write.__code__.co_varnames[1:Sample.write.__code__.co_argcount]
        self.assertEqual(sorted(set(words) - {key for _, changes, _ in CHANGES for key in changes}),
                         ['darkened', 'framed', 'pattern', 'writer'])
        named = ' '.join(says for _, _, says in CHANGES)
        # (a letter's place is that in its line where one's widths are cut, and
        # how an area is filled is below)
        self.assertEqual([x for x in pdf_page.NAMES.values() if x not in named and x not in (
            'its place', 'how its path is filled')], [])

    def test_two_marks_in_the_other_order(self):
        marks = '1 0 0 rg 0 0 9 9 re f', '0 0 1 RG 0 0 9 9 re S'
        found = pdf_page.compare(new(extra=' '.join(marks)), new(extra=' '.join(marks[::-1])))
        self.assertIn('is a line at', found)
        self.assertIn('(and 1 more)', found)

    def test_how_an_area_with_a_hole_is_filled(self):
        ring = '0 0 9 9 re 3 3 3 3 re '
        self.assertIsNone(pdf_page.compare(new(extra=ring + 'f'), new(extra=ring + 'f')))
        self.assertIn('how its path is filled', pdf_page.compare(new(extra=ring + 'f'), new(extra=ring + 'f*')))

    def test_places_where_both_have_their_fractions(self):
        """With no widths that are cut, the place of every letter counts."""
        self.assertIn('its width is 623.5 and was 620.605 (and 1 more)', pdf_page.compare(new(), new(widths=(600.586, 623.5, 639.648))))
        # one thousandth of the size more, 1.8 points from there on at that size
        found = pdf_page.compare(new(text_size=1800), new(text_size=1800, widths=(601.586, 620.605, 639.648)))
        self.assertIn("the letter 'B' of Tiny at", found)
        self.assertIn('its place is (1800, 0, 0, 1800, 1112.86, 80) and was (1800, 0, 0, 1800, 1111.06, 80)', found)

    def test_what_is_known_to_differ(self):
        """The one who asks says which marks may differ, and hears of the others."""
        asked = []

        def allowed(a, b):
            asked.append((a, b))
            return a.kind == 'area'
        self.assertIsNone(pdf_page.compare(old(), new(box_colour=(0, 0, 0)), allowed))
        self.assertEqual([(a['colour'], b['colour']) for a, b in asked], [((1, 0.5, 0), (0, 0, 0))])
        self.assertIn('a line', pdf_page.compare(old(), new(box_colour=(0, 0, 0), pen=3), allowed))

    def test_the_letters_alone(self):
        """Another theme draws other areas, with the same text."""
        for changes in (dict(box_colour=(0, 0, 0)), dict(extra='0 0 5 5 re f'), dict(pixel=0), dict(title='x'), dict(ink='Screen')):
            self.assertIsNone(pdf_page.compare(old(), new(**changes), text_only=True), changes)
        for changes in (dict(letters='AB'), dict(text_at=(31, 120)), dict(font='Bold'), dict(box_of_b=(0, 0, 9, 9))):
            self.assertIsNotNone(pdf_page.compare(old(), new(**changes), text_only=True), changes)

    def test_what_is_said_of_all_the_letters(self):
        """There may be nobody who can look at the files: in what the marks differ,
        the text when it is another one, and how far the letters are from where
        they were."""
        found = pdf_page.compare(new(), new(text_at=(33, 119.5)))
        self.assertIn('its place is (12, 0, 0, 12, 33, 80.5) and was (12, 0, 0, 12, 30, 80) (and 2 more). In all: its place 3', found)
        self.assertTrue(found.endswith('. Its letters are between 0 and 3 further right. Its letters are between 0 and 0.5 higher'), found)
        # (as in the file, also where a place is compared without the widths before it)
        found = pdf_page.compare(old(), new(text_at=(33, 120)))
        self.assertIn('. In all: its place in its line 3. Its letters are between 0 and 3.014 further right, '
                      'and their places in their lines between 0 and 3', found)
        found = pdf_page.compare(new(), new(letters='CBA'))
        self.assertIn('the characters behind it 2', found)
        self.assertIn(". Its text was 'ABC\U0001f600' and is 'CBA\U0001f600'.", found)
        # nothing more for one mark, or where the letters are as they were
        self.assertTrue(pdf_page.compare(new(), new(box_colour=(0, 0, 0))).endswith('its colour is (0, 0, 0) and was (1, 0.5, 0)'))

    def test_a_page_more_or_less(self):
        one = new().replace(b'/Kids [', b'/Kidz [')
        self.assertIn('there were 2 pages and are 0', pdf_page.compare(old(), one))


class Letters(unittest.TestCase):
    def test_the_shape_of_a_letter_is_its_outlines(self):
        """An outline's area and its middle are measured, not only its box: in
        TrueType's curves and in CFF's."""
        circle = [[((1, 0), (1, 1), (0, 1)), ((0, 1), (-1, 1), (-1, 0)), ((-1, 0), (-1, -1), (0, -1)), ((0, -1), (1, -1), (1, 0))]]
        big = [[tuple((100 * x + 50, 100 * y) for x, y in curve) for curve in circle[0]]]
        box, area, middle = pdf_page.measure(big)
        self.assertEqual([round(x, 6) for x in box], [-50, -100, 150, 100])
        self.assertAlmostEqual(area, 40000 * 5 / 6)     # (four parabolas in a square)
        self.assertTrue(pdf_page.near(middle, (50, 0), 1e-9))
        third = [[(c[0], tuple((a + 2 * b) / 3 for a, b in zip(c[0], c[1])), tuple((a + 2 * b) / 3 for a, b in zip(c[2], c[1])), c[2])
                  for c in big[0]]]
        self.assertTrue(pdf_page.near(pdf_page.measure(third), pdf_page.measure(big), 1e-6))
        self.assertIsNone(pdf_page.measure([]))

    def test_the_letters_of_the_two_kinds_of_font(self):
        for document in (old(), new()):
            letters = pdf_page.letters(pdf_page.Shown(document).pages[0].marks)
            self.assertEqual([x['characters'] for x in letters], ['A', 'B', 'C', '\U0001f600'])
            for letter, (name, _, box) in zip(letters, [x for x in make_fonts.GLYPHS if x[0] in 'ABC']):
                self.assertTrue(pdf_page.near(letter['shape'][0], box, 0.3), (name, letter['shape']))
                self.assertAlmostEqual(letter['shape'][1], (box[2] - box[0]) * (box[3] - box[1]), delta=400)

    def test_a_font_with_units_of_its_own(self):
        """A CFF font says how large the units of its outlines are: GNU Unifont's
        are 64ths. In one of numbered letters its parts can say it too, which is
        where cairo 1.18 leaves it."""
        def units(size):
            number = ('%f' % size).replace('.', 'a') + 'f'
            number = bytes.fromhex('1e' + number + 'f' * (len(number) % 2))
            zero = make_fonts.type2_number(0)
            return number + zero * 2 + number + zero * 2 + b'\x0c\x07'
        box = next(box for name, _, box in make_fonts.GLYPHS if name == 'A')
        glyph = [name for name, _, _ in make_fonts.GLYPHS].index('A')
        for size, font in ((1, make_fonts.cff()), (1, make_fonts.cff(cid=True)),
                           (15.625, make_fonts.cff(top_entries=units(1 / 64))),
                           (15.625, make_fonts.cff(cid=True, top_entries=units(1 / 64))),
                           (15.625, make_fonts.cff(cid=True, fontdict_entries=units(1 / 64))),
                           (15.625, make_fonts.cff(cid=True, top_entries=units(1 / 2), fontdict_entries=units(1 / 32)))):
            shape = pdf_page.measure(pdf_page.CFF(font).outline(glyph))
            self.assertTrue(pdf_page.near(shape[0], [size * x for x in box], 0.01), (size, shape, box))


class Pictures(unittest.TestCase):
    RED, BLUE = (200, 0, 0), (0, 0, 200)

    def differs(self, change, drawn=True, shows=None, other_shows=None):
        """How a picture, the left half of it red and the right half blue, differs
        from one that has other pixels, a dict of (x, y) to a colour."""
        pixels = {(x, y): self.RED if x < 4 else self.BLUE for x in range(8) for y in range(6)}
        both = []
        for one, through in ((pixels, shows), ({**pixels, **change}, other_shows or shows)):
            both.append(pdf_page.Pixels((8, 6), 3, b''.join(bytes(one[x, y]) for y in range(6) for x in range(8))))
            both[-1].drawn = drawn
            if through is not None:
                both[-1].through = pdf_page.Pixels((8, 6), 1, bytes([through]) * 48)
        return both[0].differs(both[1])

    def test_where_shapes_end_in_what_cairo_drew(self):
        """The pixels at the end of a shape are a mixture, which another version
        mixes in another way; those within one are not."""
        self.assertIsNone(self.differs({(4, 2): (60, 0, 200)}))
        self.assertIn('1 of its 48 pixels differ, by up to 70 of 255', self.differs({(4, 2): (70, 0, 200)}))
        self.assertIn('by up to 5 of 255', self.differs({(1, 2): (205, 0, 0)}))
        self.assertIn('by up to 60 of 255', self.differs({(4, 2): (60, 0, 200)}, drawn=False))

    def test_the_colour_of_what_hardly_shows(self):
        """A pixel that shows by a tenth counts by a tenth."""
        self.assertIsNone(self.differs({(1, 1): (210, 0, 0)}, drawn=False, shows=25))
        self.assertIn('by up to 2 of 255', self.differs({(1, 1): (225, 0, 0)}, drawn=False, shows=25))
        self.assertEqual(self.differs({}, shows=25, other_shows=27), 'other parts of it show')

    def test_data_that_is_packed_is_compared_as_it_is(self):
        one = pdf_page.Pixels((8, 6), 3, b'a JPEG', packed=True)
        self.assertIsNone(one.differs(pdf_page.Pixels((8, 6), 3, b'a JPEG', packed=True)))
        for other in (pdf_page.Pixels((8, 6), 3, b'a JPEg', packed=True), pdf_page.Pixels((8, 6), 3, bytes(144))):
            self.assertEqual(one.differs(other), 'other data')
        self.assertEqual(one.differs(pdf_page.Pixels((8, 7), 3, b'a JPEG', packed=True)), '8x7 pixels, not 8x6')


class NotKnown(unittest.TestCase):
    def test_what_is_not_known_is_an_error(self):
        """A page with something that this cannot compare is not the same."""
        for extra in ('0 0 5 5 re b', '1 0 0 1 k', '/x Do', '(a) Tj', '/g9 gs', '/DeviceRGB cs', 'BT 1 Tr ET', 'q', '1 2'):
            with self.subTest(extra), self.assertRaises(pdf_page.UNREADABLE):
                pdf_page.compare(old(), new(extra=extra))

    def test_a_pattern_that_is_no_gradient_or_fills_something_else(self):
        for extra in ('/Pattern cs', '/Pattern cs /p0 scn'):      # (which are known)
            self.assertIsNone(pdf_page.compare(new(), new(pattern='page', extra=extra)))
        for extra in ('/Pattern CS', '/Pattern cs /p9 scn', '/p0 scn', '/Pattern cs 1 0 0 scn', '/Pattern cs 0 0 5 5 re f',
                      '/Pattern cs /p0 scn BT /f0 1 Tf (A) Tj ET',
                      '/Pattern cs /p0 scn BI /IM true /W 8 /H 2 /BPC 1 ID \xf0\x0f EI'):
            with self.subTest(extra), self.assertRaises(pdf_page.UNREADABLE):
                pdf_page.compare(new(), new(pattern='page', extra=extra))
        page = new(pattern='page')
        for change in ((b'/PatternType 2', b'/PatternType 1'), (b'/Pattern /PatternType', b'/Pattern /ExtGState')):
            with self.subTest(change), self.assertRaises(pdf_page.UNREADABLE):
                pdf_page.compare(new(), page.replace(*change))

    def test_a_file_that_is_not_whole(self):
        whole = new()
        for name, data in (('empty', b''), ('no PDF', b'not one'), ('cut', whole[:-60]), ('its first part', whole[:2000]),
                           ('damaged', whole.replace(b'/FlateDecode', b'/LZWDecode', 1)),
                           ('other settings', whole.replace(b'/ca 0.5', b'/op 0.5', 1)),
                           ('another kind of font', whole.replace(b'/FontFile2', b'/FontFile ', 1))):
            with self.subTest(name), self.assertRaises(pdf_page.UNREADABLE):
                pdf_page.compare(old(), data)


class TheCommand(unittest.TestCase):
    def run_it(self, *documents):
        with tempfile.TemporaryDirectory() as work:
            files = [os.path.join(work, '%d.pdf' % i) for i in range(len(documents))]
            for path, data in zip(files, documents):
                with open(path, 'wb') as f:
                    f.write(data)
            said = io.StringIO()
            with contextlib.redirect_stdout(said):
                return pdf_page.main(files), said.getvalue()

    def test_it_lists_one_and_compares_two(self):
        status, said = self.run_it(old())
        self.assertEqual(status, 0)
        for line in ('page 1, (0, 0, 300, 200)', "  the letter 'B' of Tiny at", '  a picture of 2 by 2 at 150,140,190,180',
                     "  a link at (20, 120, 120, 180) to 'https://openxtalk.org/'", 'page 2, (0, 0, 300, 200)', "'Title': 'The title'"):
            self.assertIn(line, said)
        self.assertEqual(self.run_it(old(), new())[0], 0)
        status, said = self.run_it(old(), new(pen=3))
        self.assertEqual(status, 1)
        self.assertIn('its width is (3, 3, 0) and was (2, 2, 0)', said)


if __name__ == '__main__':
    unittest.main()
