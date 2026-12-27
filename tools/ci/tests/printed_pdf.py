#!/usr/bin/env python3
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

"""Small PDF files in the form that Windows' printer "Microsoft Print to PDF" gives
them, and in that of macOS (quartz, quartz_pdf), for the tests of what reads them
(drawing_diff_printer.py and print_check.py). Every place and size is in points, from
the paper's top left, as a script has them.
"""

import zlib

UNIT = 0.75    # its drawings are in 1/96 inch
LETTERS = range(0x20, 0x100)


def text(x, y, size, letters, font='F1', colour='0.125490 0.125490 0.125490', gaps=None):
    """Draws letters from x on, on the line y. Each is half as wide as the size.
    gaps: how many letters are before a gap, and how wide it is."""
    glyphs = ''
    for i, letter in enumerate(letters):
        if i in (gaps or {}):
            glyphs += '> %f <' % (-1000 * gaps[i] / size)
        glyphs += '%04X' % ord(letter)
    return ('q\n%s rg\nBT\n0 Tr\n/%s %f Tf\n1 0 0 -1 %f %f Tm\n[<%s>] TJ\nET\nQ\n'
            % (colour, font, size / UNIT, x / UNIT, y / UNIT, glyphs)).encode()


def box(left, top, right, bottom, colour='1.000000 0.000000 0.000000'):
    """Fills a rectangle."""
    corners = ((left, top, 'm'), (right, top, 'l'), (right, bottom, 'l'), (left, bottom, 'l'))
    corners = ' '.join('%f %f %s' % (x / UNIT, y / UNIT, how) for x, y, how in corners)
    return ('q\n%s rg\n%s\nh\nf\nQ\n' % (colour, corners)).encode()


def printed_pdf(pages, title='A title', made="20261226101500-05'00'", fonts=None):
    """The bytes of a file. pages: (width, height, drawing) of each. fonts: for each
    page, a dict of the name that its drawing has for a font to how high the font is,
    which is what tells one from another: the names begin anew on every page."""
    objects = [b'', b'<<\n/Pages 1 0 R\n/Type /Catalog\n>>']

    def add(says, body=None):
        if body is not None:
            body = zlib.compress(body)
            says = b'<<\n/Filter /FlateDecode\n/Length %d\n%s>>\nstream\n%s\nendstream' % (len(body), says, body)
        objects.append(says)
        return len(objects)

    letters = b''.join(b'<%04x> <%04x> ' % (x, x) for x in LETTERS)
    kids = []
    # (the last page comes first in the file: only /Kids has their order)
    for i, (width, height, drawing) in reversed(list(enumerate(pages))):
        names = b''
        for name, high in (fonts[i] if fonts else {'F1': 1079}).items():
            maps = add(b'', b'begincmap %d beginbfchar %sendbfchar endcmap' % (len(LETTERS), letters))
            widths = add(b'[ %d %d 500 ]' % (LETTERS[0], LETTERS[-1]))
            names += b'/%s %d 0 R\n' % (name.encode(), add(
                b'<<\n/BaseFont /CIDFont+%s\n/DescendantFonts [ <<\n/FontDescriptor <<\n/Ascent %d\n/Flags 6\n>>\n'
                b'/W %d 0 R\n>> ]\n/ToUnicode %d 0 R\n/Type /Font\n>>' % (name.encode(), high, widths, maps)))
        resources = add(b'<<\n/Font <<\n%s>>\n>>' % names)
        contents = add(b'', b'0.750000 0.000000 0.000000 -0.750000 0.000000 %f cm\n' % height + drawing)
        kids.insert(0, add(b'<<\n/Contents [ %d 0 R ]\n/MediaBox [ 0.0 0.0 %.1f %.1f ]\n/Parent 1 0 R\n'
                           b'/Resources %d 0 R\n/Type /Page\n>>' % (contents, width, height, resources)))
    objects[0] = b'<<\n/Count %d\n/Kids [ %s ]\n/Type /Pages\n>>' % (len(kids), b' '.join(b'%d 0 R' % x for x in kids))
    title = in_brackets(b'\xfe\xff' + title.encode('utf-16-be'))
    info = add(b'<<\n/CreationDate (D:%s)\n/Producer (Microsoft: Print To PDF)\n/Title %s\n>>' % (made.encode(), title))
    return whole(b'%PDF-1.7\n\n', objects, b'/Info %d 0 R\n/Root 2 0 R' % info)


def whole(data, objects, trailer):
    """The file that has these objects."""
    table = b''
    for i, says in enumerate(objects, 1):
        table += b'%010d 00000 n \n' % len(data)
        data += b'%d 0 obj\n%s\nendobj\n' % (i, says)
    count = len(objects) + 1
    return (data + b'xref\n0 %d\n0000000000 65535 f \n%s' % (count, table) +
            b'trailer\n<<\n%s\n/Size %d\n>>\nstartxref\n%d\n%%%%EOF\n' % (trailer, count, len(data)))


def in_brackets(text):
    """A string of a PDF: it has a backslash before a parenthesis and before another
    backslash."""
    for x in (b'\\', b'(', b')'):
        text = text.replace(x, b'\\' + x)
    return b'(' + text + b')'


def quartz(height):
    """What draws on a page of this height as macOS does: a text and a box, like the two
    above. A letter is half as wide as the size here too, and "fi" is one letter."""
    def text(x, y, size, letters, colour='0 0 0'):
        # (a part of the text for each letter but the last ones, with next to nothing
        # between them, and the page is moved for it)
        letters = letters.replace('fi', '\ufb01').encode('mac_roman')
        parts = b' -0.2 '.join([in_brackets(letters[i:i + 1]) for i in range(len(letters) - 2)] +
                               [in_brackets(letters[-2:])])
        place = (size, size, x - 72, height - y + 72, parts)
        return (b'q %d 0 100 100 re W n /Cs1 cs %s sc q 1 0 0 1 72 -72 cm BT 0.0002 Tc\n' % (x, colour.encode()) +
                b'%g 0 0 %g %g %g Tm /TT1\n1 Tf [ %s ] TJ ET Q Q\n' % place)

    def box(left, top, right, bottom, colour='1 0 0'):
        top, bottom = height - top, height - bottom
        return (b'q %g %g %g %g\nre W n /Cs1 cs %s sc ' % (left, bottom, right - left, top - bottom, colour.encode()) +
                b'%g %g m %g %g l %g %g l\n%g %g l h f Q\n' % (left, top, right, top, right, bottom, left, bottom))
    return text, box


def quartz_pdf(pages, title='A title'):
    """The bytes of a file as macOS writes it. pages: (width, height, drawing) of each."""
    objects = [b'<< /Type /Catalog /Pages 2 0 R >>', b'',
               b'<< /Type /Font /Subtype /TrueType /BaseFont /AAAAAB+ArialMT /FontDescriptor\n4 0 R '
               b'/Encoding /MacRomanEncoding /FirstChar 32 /LastChar 222 /Widths [ %s ] >>' % b' '.join([b'500'] * 191),
               b'<< /Type /FontDescriptor /FontName /AAAAAB+ArialMT /Ascent 905 >>',
               b'[ /ICCBased 6 0 R ]', b'<< /N 3 >>']
    kids = []
    for width, height, drawing in pages:
        body = zlib.compress(drawing)
        objects += [b'<< /Filter /FlateDecode /Length %d >>\nstream\n%s\nendstream' % (len(body), body),
                    b'<< /ProcSet [ /PDF /Text ] /ColorSpace << /Cs1 5 0 R >> /Font << /TT1\n3 0 R >> >>']
        # (a line ends where the next word would make it longer than 80 letters)
        objects.append(b'<< /Type /Page /Parent 2 0 R /Resources %d 0 R /Contents %d 0 R /MediaBox\n[0 0 %g %g] >>' %
                       (len(objects), len(objects) - 1, width, height))
        kids.append(b'%d 0 R' % len(objects))
    objects[1] = b'<< /Type /Pages /MediaBox [0 0 612 792] /Count %d /Kids\n[ %s ] >>' % (len(kids), b'\n'.join(kids))
    title = title.encode('ascii') if title.isascii() else b'\xfe\xff' + title.encode('utf-16-be')
    objects.append(b'<< /Title %s /Producer (macOS Version 15.8.3 \\(Build 24H241\\) Quartz PDFContext)\n'
                   b'/Creator (LiveCode) >>' % in_brackets(title))
    return whole(b'%PDF-1.3\n%\xc4\xe5\xf2\n', objects, b'/Root 1 0 R /Info %d 0 R' % len(objects))
