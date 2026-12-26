/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* A PDF with text in two of macOS' own fonts, made as revpdfprinter makes it
   there: the font of CoreText, the font of CoreGraphics that it stands for, and
   cairo's font face of that (revpdfprinter_coretext.mm).

     cairo_quartz FILE.pdf

   "Zürich 10" in Helvetica of 24 points at 20,40 of a page of 300 by 200, and an
   emoji in Apple Color Emoji of 32 points at 20,120. It prints the box that
   CoreText says is around the first letter of each: left, bottom, width, height.
   test_cairo_pdf.py builds it on macOS, with cairo's part for macOS. */

#include <CoreText/CoreText.h>
#include <cairo.h>
#include <cairo-pdf.h>
#include <cairo-quartz.h>
#include <stdio.h>
#include <string.h>

#define MOST 32

static int show(cairo_t *cr, const char *name, double size, const char *text, double x, double y)
{
    CFStringRef font_name = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
    CFStringRef string = CFStringCreateWithCString(NULL, text, kCFStringEncodingUTF8);
    CTFontRef font = CTFontCreateWithName(font_name, size, NULL);
    CGFontRef graphics_font = CTFontCopyGraphicsFont(font, NULL);
    cairo_font_face_t *face = cairo_quartz_font_face_create_for_cgfont(graphics_font);
    CFIndex length = CFStringGetLength(string);
    UniChar characters[MOST];
    CGGlyph glyphs[MOST];
    CGSize advances[MOST];
    CGRect box;
    cairo_glyph_t places[MOST];
    cairo_text_cluster_t clusters[MOST];
    int count = 0, i;

    if (length > MOST)
        return 1;
    CFStringGetCharacters(string, CFRangeMake(0, length), characters);
    if (!CTFontGetGlyphsForCharacters(font, characters, glyphs, length))
        return 1;
    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, glyphs, advances, length);
    box = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationHorizontal, glyphs, NULL, 1);
    printf("%g %g %g %g\n", box.origin.x, box.origin.y, box.size.width, box.size.height);

    /* (a character of four bytes is a pair here, whose glyph is the first one's) */
    for (i = 0; i < (int)length; i++)
    {
        bool pair = CFStringIsSurrogateHighCharacter(characters[i]);
        places[count].index = glyphs[i];
        places[count].x = x;
        places[count].y = y;
        x += advances[i].width;
        clusters[count].num_glyphs = 1;
        clusters[count].num_bytes = pair ? 4 : characters[i] < 0x80 ? 1 : characters[i] < 0x800 ? 2 : 3;
        count += 1;
        i += pair;
    }

    cairo_set_font_face(cr, face);
    cairo_set_font_size(cr, size);
    cairo_show_text_glyphs(cr, text, (int)strlen(text), places, count, clusters, count, 0);

    cairo_font_face_destroy(face);
    CGFontRelease(graphics_font);
    CFRelease(font);
    CFRelease(string);
    CFRelease(font_name);
    return 0;
}

int main(int argc, char **argv)
{
    cairo_surface_t *surface;
    cairo_status_t status;
    cairo_t *cr;
    int wrong;

    if (argc != 2)
    {
        fprintf(stderr, "cairo_quartz FILE.pdf\n");
        return 2;
    }
    surface = cairo_pdf_surface_create(argv[1], 300, 200);
    cairo_pdf_surface_restrict_to_version(surface, CAIRO_PDF_VERSION_1_5);
    cr = cairo_create(surface);
    wrong = show(cr, "Helvetica", 24, "Z\xc3\xbcrich 10", 20, 40);
    wrong |= show(cr, "Apple Color Emoji", 32, "\xf0\x9f\x98\x80", 20, 120);
    cairo_show_page(cr);
    status = cairo_status(cr);
    cairo_destroy(cr);
    cairo_surface_finish(surface);
    if (status == CAIRO_STATUS_SUCCESS)
        status = cairo_surface_status(surface);
    cairo_surface_destroy(surface);
    if (wrong || status != CAIRO_STATUS_SUCCESS)
    {
        fprintf(stderr, "%s\n", wrong ? "a font has no glyph for a character" : cairo_status_to_string(status));
        return 1;
    }
    return 0;
}
