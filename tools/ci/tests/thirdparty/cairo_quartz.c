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

/* A PDF with text in macOS' own fonts, made as revpdfprinter makes it there: the
   font of CoreText at the text's size, and cairo's font face of that
   (revpdfprinter_coretext.mm).

     cairo_quartz FILE.pdf

   Each line of text is in one font (LINES, below): each character's glyph where
   the widths of those before it, which CoreText says for the font's size, put
   it. It prints what the page has to show, a line of JSON for each letter: the
   character; the font's name and its size; the letter's place, from the top; the
   box that CoreText says is around it (left, bottom, width, height), and that of
   the same font at a size of one point, that many times as large; how wide the
   letter is, by both of these and by the font itself; and the outline that
   CoreText draws at that size, in thousandths of it, null for a letter that is a
   picture or empty. test_cairo_pdf.py builds it on macOS, with cairo's part for
   macOS. */

#include <CoreText/CoreText.h>
#include <cairo.h>
#include <cairo-pdf.h>
#include <cairo-quartz.h>
#include <stdio.h>
#include <string.h>

#define MOST 32

/* The font of a line: its name, or the font that the system has for its own
   texts, as it is or bold. (Where that lacks a character, CoreText says which
   font has it.) */
#define SYSTEM "the system's font"
#define SYSTEM_BOLD "the system's font, bold"

static const struct
{
    const char *font;
    double size;
    const char *text;
    double x, y;
} LINES[] =
{
    {"Helvetica", 24, "Z\xc3\xbcrich 10", 20, 40},
    /* emoji, which are larger for their size in small text */
    {"Apple Color Emoji", 32, "\xf0\x9f\x98\x80" "1", 20, 90},
    {"Apple Color Emoji", 12, "\xf0\x9f\x98\x80" "1", 120, 90},
    /* letters that are wider than their place in the line */
    {"Times-Italic", 18, "few waffles of joy", 20, 120},
    /* a font of many cuts in one file, which one depends on the size */
    {SYSTEM, 12, "The quick brown fox, 1234", 20, 145},
    {SYSTEM_BOLD, 12, "The quick brown fox, 1234", 20, 165},
    {SYSTEM, 40, "fox", 20, 210},
    {SYSTEM, 12, "\xe4\xbd\xa0\xe5\xa5\xbd", 20, 235},
    {SYSTEM, 12, "\xe0\xb9\x84\xe0\xb8\x97\xe0\xb8\xa2", 80, 235},
    {SYSTEM, 12, "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d", 140, 235},
};

struct outline
{
    double scale;
    const char *between;
};

static void say_part(void *info, const CGPathElement *part)
{
    static const char *names[] = {"M", "L", "Q", "C", "Z"};
    static const int counts[] = {1, 1, 2, 3, 0};
    struct outline *outline = info;
    int i;

    printf("%s[\"%s\"", outline->between, names[part->type]);
    for (i = 0; i < counts[part->type]; i++)
        printf(", %.2f, %.2f", part->points[i].x * outline->scale, part->points[i].y * outline->scale);
    printf("]");
    outline->between = ", ";
}

static void say(CTFontRef font, CTFontRef small_font, CGFontRef graphics_font, double size, CGGlyph glyph,
                const char *character, int bytes, double x, double y)
{
    CFStringRef name = CTFontCopyPostScriptName(font);
    CGPathRef outline = CTFontCreatePathForGlyph(font, glyph, NULL);
    CGRect box = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationHorizontal, &glyph, NULL, 1);
    CGRect small = CTFontGetBoundingRectsForGlyphs(small_font, kCTFontOrientationHorizontal, &glyph, NULL, 1);
    CGSize advance, small_advance;
    char said[128];
    int units = 0;

    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &glyph, &advance, 1);
    CTFontGetAdvancesForGlyphs(small_font, kCTFontOrientationHorizontal, &glyph, &small_advance, 1);
    CGFontGetGlyphAdvances(graphics_font, &glyph, 1, &units);
    if (!CFStringGetCString(name, said, sizeof said, kCFStringEncodingUTF8))
        said[0] = 0;
    printf("{\"character\": \"%.*s\", \"font\": \"%s\", \"size\": %g, \"place\": [%.4f, %g]", bytes, character, said, size,
           x, y);
    printf(", \"box\": [%.3f, %.3f, %.3f, %.3f]", box.origin.x, box.origin.y, box.size.width, box.size.height);
    printf(", \"small box\": [%.3f, %.3f, %.3f, %.3f]", small.origin.x * size, small.origin.y * size,
           small.size.width * size, small.size.height * size);
    printf(", \"wide\": [%.4f, %.4f, %.4f], \"outline\": ", advance.width, small_advance.width * size,
           units * size / CGFontGetUnitsPerEm(graphics_font));
    if (outline)
    {
        struct outline said_so_far = {1000 / size, ""};
        printf("[");
        CGPathApply(outline, &said_so_far, say_part);
        printf("]}\n");
        CGPathRelease(outline);
    }
    else
        printf("null}\n");
    CFRelease(name);
}

static int show(cairo_t *cr, const char *name, double size, const char *text, double x, double y)
{
    CFStringRef font_name = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
    CFStringRef string = CFStringCreateWithCString(NULL, text, kCFStringEncodingUTF8);
    CFIndex length = CFStringGetLength(string);
    CTFontRef base = !strcmp(name, SYSTEM) ? CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, NULL)
                     : !strcmp(name, SYSTEM_BOLD) ? CTFontCreateUIFontForLanguage(kCTFontUIFontEmphasizedSystem, size, NULL)
                                                  : CTFontCreateWithName(font_name, size, NULL);
    CTFontRef font = CTFontCreateForString(base, string, CFRangeMake(0, length));
    CGFontRef graphics_font = CTFontCopyGraphicsFont(font, NULL);
    CTFontRef small_font = CTFontCreateWithGraphicsFont(graphics_font, 1, NULL, NULL);
    cairo_font_face_t *face = cairo_quartz_font_face_create_for_ctfont(font);
    UniChar characters[MOST];
    CGGlyph glyphs[MOST];
    CGSize advances[MOST];
    cairo_glyph_t places[MOST];
    cairo_text_cluster_t clusters[MOST];
    int count = 0, at = 0, i;

    if (length > MOST)
        return 1;
    CFStringGetCharacters(string, CFRangeMake(0, length), characters);
    if (!CTFontGetGlyphsForCharacters(font, characters, glyphs, length))
        return 1;
    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, glyphs, advances, length);

    /* (a character of four bytes is a pair here, whose glyph is the first one's) */
    for (i = 0; i < (int)length; i++)
    {
        bool pair = CFStringIsSurrogateHighCharacter(characters[i]);
        places[count].index = glyphs[i];
        places[count].x = x;
        places[count].y = y;
        clusters[count].num_glyphs = 1;
        clusters[count].num_bytes = pair ? 4 : characters[i] < 0x80 ? 1 : characters[i] < 0x800 ? 2 : 3;
        say(font, small_font, graphics_font, size, glyphs[i], text + at, clusters[count].num_bytes, x, y);
        at += clusters[count].num_bytes;
        x += advances[i].width;
        count += 1;
        i += pair;
    }

    cairo_set_font_face(cr, face);
    cairo_set_font_size(cr, size);
    cairo_show_text_glyphs(cr, text, (int)strlen(text), places, count, clusters, count, 0);

    cairo_font_face_destroy(face);
    CFRelease(small_font);
    CGFontRelease(graphics_font);
    CFRelease(font);
    CFRelease(base);
    CFRelease(string);
    CFRelease(font_name);
    return 0;
}

int main(int argc, char **argv)
{
    cairo_surface_t *surface;
    cairo_status_t status;
    cairo_t *cr;
    size_t i;

    if (argc != 2)
    {
        fprintf(stderr, "cairo_quartz FILE.pdf\n");
        return 2;
    }
    surface = cairo_pdf_surface_create(argv[1], 300, 250);
    cairo_pdf_surface_restrict_to_version(surface, CAIRO_PDF_VERSION_1_5);
    cr = cairo_create(surface);
    for (i = 0; i < sizeof LINES / sizeof *LINES; i++)
        if (show(cr, LINES[i].font, LINES[i].size, LINES[i].text, LINES[i].x, LINES[i].y))
        {
            fprintf(stderr, "a font has no glyph for a character of \"%s\"\n", LINES[i].text);
            return 1;
        }
    cairo_show_page(cr);
    status = cairo_status(cr);
    cairo_destroy(cr);
    cairo_surface_finish(surface);
    if (status == CAIRO_STATUS_SUCCESS)
        status = cairo_surface_status(surface);
    cairo_surface_destroy(surface);
    if (status != CAIRO_STATUS_SUCCESS)
    {
        fprintf(stderr, "%s\n", cairo_status_to_string(status));
        return 1;
    }
    return 0;
}
