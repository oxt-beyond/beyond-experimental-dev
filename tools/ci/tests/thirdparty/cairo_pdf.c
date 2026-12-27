/* Makes a PDF the way revpdfprinter does: a font from a file through
 * FreeType, text as glyphs with clusters, shapes, gradients, images
 * (raw and JPEG handed over as it is) and a title.
 * Usage: cairo_pdf [options] <font> <text file> <image file or -> <seed> [glyphs]
 * -l: with links, anchors (one of them given twice), an outline and more
 *     information about the document, on pages of different heights.
 * -f<bytes>: the disk is full after that many bytes.
 * -s<number>: the text is that many times as large.
 * -c: letters that several characters make, and a character that several
 *     letters make, at the end of the first page.
 * -o: the letters are slanted by cairo, so that they go into the document as
 *     outlines and not as the font's tables.
 * -4: the document is PDF 1.4, where the release of cairo has its objects in
 *     the open too. (revpdfprinter's are PDF 1.5.)
 * An odd seed asks for some glyphs by numbers the font may not have and
 * shows some lines as glyphs alone; "glyphs" is a list of glyph numbers
 * with commas, shown as glyphs alone on the first page.
 * The font's FT_Face is set to a size and a transform first, as its owner
 * would (Pango), and stderr says so if they are others after a page.
 * The PDF goes to stdout, and cairo's last status to stderr. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SIZES_H
#include <cairo.h>
#include <cairo-pdf.h>
#include <cairo-ft.h>

static uint32_t s_seed;
static uint32_t rnd(void) { s_seed = s_seed * 1664525u + 1013904223u; return s_seed >> 8; }
static double frnd(double m) { return (rnd() % 10000) * m / 10000.0; }

static long s_room = -1;

static cairo_status_t put(void *closure, const unsigned char *data, unsigned int length)
{
    if (s_room >= 0) {
        if ((long)length > s_room)
            return CAIRO_STATUS_WRITE_ERROR;
        s_room -= length;
    }
    return fwrite(data, 1, length, stdout) == length ? CAIRO_STATUS_SUCCESS : CAIRO_STATUS_WRITE_ERROR;
}

static unsigned char *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    unsigned char *b; long n;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(n + 1);
    if (fread(b, 1, n, f) != (size_t)n) { fclose(f); free(b); return NULL; }
    fclose(f); b[n] = 0; *len = n;
    return b;
}

static int utf8_next(const unsigned char *s, size_t n, uint32_t *c)
{
    if (s[0] < 0x80 || n < 2) { *c = s[0]; return 1; }
    if ((s[0] & 0xe0) == 0xc0 && n >= 2) { *c = ((s[0] & 0x1f) << 6) | (s[1] & 0x3f); return 2; }
    if ((s[0] & 0xf0) == 0xe0 && n >= 3) { *c = ((s[0] & 0x0f) << 12) | ((s[1] & 0x3f) << 6) | (s[2] & 0x3f); return 3; }
    if ((s[0] & 0xf8) == 0xf0 && n >= 4) { *c = ((s[0] & 0x07) << 18) | ((s[1] & 0x3f) << 12) | ((s[2] & 0x3f) << 6) | (s[3] & 0x3f); return 4; }
    *c = s[0]; return 1;
}

static void text_line(cairo_t *cr, FT_Face face, const unsigned char *text, size_t len, double x, double y, double size, int odd)
{
    cairo_glyph_t *glyphs = calloc(len + 1, sizeof(cairo_glyph_t));
    cairo_text_cluster_t *clusters = calloc(len + 1, sizeof(cairo_text_cluster_t));
    size_t i = 0; int n = 0;
    while (i < len) {
        uint32_t c; int used = utf8_next(text + i, len - i, &c);
        glyphs[n].index = odd && (rnd() % 7 == 0) ? rnd() % 70000 : FT_Get_Char_Index(face, c);
        glyphs[n].x = x; glyphs[n].y = y;
        x += size * 0.6;
        clusters[n].num_bytes = used; clusters[n].num_glyphs = 1;
        n++; i += used;
    }
    cairo_set_font_size(cr, size);
    if (odd && rnd() % 4 == 0)
        cairo_show_glyphs(cr, glyphs, n);
    else
        cairo_show_text_glyphs(cr, (const char *)text, (int)len, glyphs, n, clusters, n, (cairo_text_cluster_flags_t)0);
    free(glyphs); free(clusters);
}

/* "e", an "e" with an accent of its own, "x", and a vowel of Thai that is
 * drawn as two letters. The second "e" is the letter of the first, so only the
 * text behind it says what it is; the vowel is no single letter at all. */
static void clusters_line(cairo_t *cr, FT_Face face)
{
    static const char text[] = "e" "e\xcc\x81" "x" "\xe0\xb8\xb3";
    cairo_glyph_t glyphs[5];
    cairo_text_cluster_t clusters[4] = { { 1, 1 }, { 3, 1 }, { 1, 1 }, { 3, 2 } };
    const char *letters = "eexox";
    int i;
    for (i = 0; i < 5; i++) {
        glyphs[i].index = FT_Get_Char_Index(face, letters[i]);
        glyphs[i].x = 10 + 12 * i; glyphs[i].y = 280;
    }
    cairo_set_font_size(cr, 10);
    cairo_show_text_glyphs(cr, text, (int)strlen(text), glyphs, 5, clusters, 4, (cairo_text_cluster_flags_t)0);
}

/* An anchor or a link, as a tag around nothing that says where it is, in a
 * context of its own (revpdfprinter's add_tag) */
static void tag(cairo_surface_t *surface, const char *name, const char *attributes)
{
    cairo_t *cr = cairo_create(surface);
    cairo_tag_begin(cr, name, attributes);
    cairo_tag_end(cr, name);
    cairo_destroy(cr);
}

static void shapes(cairo_t *cr)
{
    cairo_pattern_t *p;
    double dash[3] = { 4, 2, 1 };
    cairo_save(cr);
    cairo_rectangle(cr, 20, 20, 200, 100);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, frnd(1), frnd(1), frnd(1));
    cairo_move_to(cr, frnd(300), frnd(200));
    cairo_line_to(cr, frnd(300), frnd(200));
    cairo_curve_to(cr, frnd(300), frnd(200), frnd(300), frnd(200), frnd(300), frnd(200));
    cairo_set_line_width(cr, frnd(9));
    cairo_set_line_join(cr, (cairo_line_join_t)(rnd() % 3));
    cairo_set_line_cap(cr, (cairo_line_cap_t)(rnd() % 3));
    cairo_set_miter_limit(cr, 1 + frnd(9));
    cairo_set_dash(cr, dash, 3, frnd(3));
    cairo_stroke(cr);
    cairo_restore(cr);

    p = rnd() % 2 ? cairo_pattern_create_linear(0, 0, 200, 200)
                  : cairo_pattern_create_radial(100, 100, 5, 110, 120, 90);
    cairo_pattern_add_color_stop_rgba(p, 0, 1, 0, 0, 1);
    cairo_pattern_add_color_stop_rgba(p, 0.5, 0, 1, 0, frnd(1));
    cairo_pattern_add_color_stop_rgba(p, 1, 0, 0, 1, 1);
    cairo_pattern_set_extend(p, (cairo_extend_t)(rnd() % 4));
    cairo_set_source(cr, p);
    cairo_set_fill_rule(cr, (cairo_fill_rule_t)(rnd() % 2));
    cairo_rectangle(cr, 240, 20, 150, 150);
    cairo_fill(cr);
    cairo_pattern_destroy(p);

    cairo_push_group(cr);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.6);
    cairo_rectangle(cr, 30, 150, 80, 60);
    cairo_fill(cr);
    cairo_pop_group_to_source(cr);
    cairo_paint_with_alpha(cr, 0.5);
}

static void images(cairo_t *cr, const unsigned char *img, size_t img_len)
{
    static cairo_user_data_key_t key;
    int w = 16, h = 12, i;
    cairo_format_t formats[4] = { CAIRO_FORMAT_ARGB32, CAIRO_FORMAT_RGB24, CAIRO_FORMAT_A8, CAIRO_FORMAT_A1 };
    for (i = 0; i < 4; i++) {
        int stride = cairo_format_stride_for_width(formats[i], w), j;
        unsigned char *data = malloc(stride * h);
        cairo_surface_t *s;
        for (j = 0; j < stride * h; j++) data[j] = (unsigned char)(j * 7 + i * 31);
        if (formats[i] == CAIRO_FORMAT_ARGB32)
            for (j = 0; j < stride * h; j += 4) data[j + 3] = 255;
        s = cairo_image_surface_create_for_data(data, formats[i], w, h, stride);
        cairo_surface_set_user_data(s, &key, data, free);
        cairo_save(cr);
        cairo_translate(cr, 30 + 40 * i, 230);
        if (formats[i] == CAIRO_FORMAT_A8 || formats[i] == CAIRO_FORMAT_A1) {
            cairo_set_source_rgb(cr, 0.5, 0.1, 0.1);
            cairo_mask_surface(cr, s, 0, 0);
        } else {
            cairo_set_source_surface(cr, s, 0, 0);
            cairo_paint(cr);
        }
        cairo_restore(cr);
        cairo_surface_destroy(s);
    }
    if (img != NULL) {
        const char *types[3] = { "image/jpeg", "image/png", "image/jp2" };
        for (i = 0; i < 3; i++) {
            cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 32, 24);
            unsigned char *copy = malloc(img_len ? img_len : 1);
            memcpy(copy, img, img_len);
            cairo_surface_set_mime_data(s, types[i], copy, img_len, free, copy);
            cairo_save(cr);
            cairo_translate(cr, 30 + 60 * i, 260);
            cairo_set_source_surface(cr, s, 0, 0);
            cairo_paint(cr);
            cairo_restore(cr);
            cairo_surface_destroy(s);
        }
    }
}

/* What the owner of the face set it to */
static FT_Size s_size;
static FT_Size_Metrics s_metrics;
static FT_Matrix s_matrix = {0x10000, 0x3000, 0, 0x10000};
static FT_Vector s_delta = {64, 128};

static void own_face(FT_Face face)
{
    FT_Set_Char_Size(face, 0, 23 * 64, 0, 0);
    FT_Set_Transform(face, &s_matrix, &s_delta);
    s_size = face->size;
    s_metrics = s_size->metrics;
}

static void check_face(FT_Face face, int page)
{
    FT_Matrix matrix; FT_Vector delta;
    FT_Get_Transform(face, &matrix, &delta);
    if (face->size != s_size || memcmp(&face->size->metrics, &s_metrics, sizeof s_metrics) != 0)
        fprintf(stderr, "page %d: the face has another size than it had\n", page + 1);
    if (memcmp(&matrix, &s_matrix, sizeof matrix) != 0 || memcmp(&delta, &s_delta, sizeof delta) != 0)
        fprintf(stderr, "page %d: the face has another transform than it had\n", page + 1);
}

int main(int argc, char **argv)
{
    FT_Library lib; FT_Face face;
    cairo_surface_t *surface; cairo_t *cr; cairo_font_face_t *font;
    unsigned char *text, *img = NULL; size_t text_len, img_len = 0, at = 0;
    int page, odd, status, chapter = 0, links = 0, joined = 0, slanted = 0;
    double scale = 1;
    cairo_pdf_version_t version = CAIRO_PDF_VERSION_1_5;

    for (; argc > 1 && argv[1][0] == '-'; argc--, argv++) {
        if (argv[1][1] == 'l') links = 1;
        if (argv[1][1] == 'f') s_room = strtol(argv[1] + 2, NULL, 10);
        if (argv[1][1] == 's') scale = strtod(argv[1] + 2, NULL);
        if (argv[1][1] == 'c') joined = 1;
        if (argv[1][1] == 'o') slanted = 1;
        if (argv[1][1] == '4') version = CAIRO_PDF_VERSION_1_4;
    }
    if (argc < 5) return 2;
    s_seed = (uint32_t)strtoul(argv[4], NULL, 10);
    odd = s_seed & 1;
    text = slurp(argv[2], &text_len);
    if (text == NULL) return 2;
    if (strcmp(argv[3], "-") != 0) img = slurp(argv[3], &img_len);
    if (FT_Init_FreeType(&lib) != 0) return 2;
    if (FT_New_Face(lib, argv[1], 0, &face) != 0) { puts("no face"); return 0; }
    own_face(face);

    surface = cairo_pdf_surface_create_for_stream(put, NULL, 420, 300);
    cairo_pdf_surface_restrict_to_version(surface, version);
    cr = cairo_create(surface);
    font = cairo_ft_font_face_create_for_ft_face(face, 0);
    if (slanted) cairo_ft_font_face_set_synthesize(font, CAIRO_FT_SYNTHESIZE_OBLIQUE);
    cairo_set_font_face(cr, font);

    cairo_pdf_surface_set_metadata(surface, CAIRO_PDF_METADATA_TITLE, "A title (with brackets) \\ and more");
    /* (else it is the time of the test) */
    cairo_pdf_surface_set_metadata(surface, CAIRO_PDF_METADATA_CREATE_DATE, "2026-01-02T03:04:05Z");
    if (links) {
        cairo_pdf_surface_set_metadata(surface, CAIRO_PDF_METADATA_AUTHOR, "\xce\xa9 and \xf0\x9f\x98\x80");
        cairo_pdf_surface_set_custom_metadata(surface, "Producer", "cairo_pdf.c");
    }

    for (page = 0; page < 3; page++) {
        int line;
        cairo_pdf_surface_set_size(surface, 420 + page, links ? 300 + 10 * page : 300);
        shapes(cr);
        cairo_set_source_rgb(cr, 0, 0, 0);
        for (line = 0; line < 4 && at < text_len; line++) {
            size_t n = 0;
            /* (no character is cut in two: cairo refuses such a text) */
            while (at + n < text_len && text[at + n] != '\n' && (n < 200 || (text[at + n] & 0xc0) == 0x80)) n++;
            text_line(cr, face, text + at, n, 10, 40 + 14 * line + 60 * page, (6 + rnd() % 30) * scale, odd);
            at += n;
            if (at < text_len && text[at] == '\n') at++;
        }
        if (page == 0 && argc > 5) {
            cairo_glyph_t glyphs[64];
            int count = 0;
            const char *p = argv[5];
            while (*p != 0 && count < 64) {
                glyphs[count].index = strtoul(p, (char **)&p, 10);
                glyphs[count].x = 10 + 12 * count; glyphs[count].y = 290;
                count++;
                if (*p == ',') p++;
            }
            cairo_set_font_size(cr, 10);
            cairo_show_glyphs(cr, glyphs, count);
        }
        if (page == 0 && joined) clusters_line(cr, face);
        images(cr, page == 1 ? img : NULL, img_len);
        if (links) {
            char place[64];
            tag(surface, CAIRO_TAG_DEST, page ? "name='second' x=10 y=20.5" : "name='first' x=10 y=20.5");
            tag(surface, CAIRO_TAG_LINK, "rect=[10 10.25 100 20] dest='first'");
            tag(surface, CAIRO_TAG_LINK, page ? "rect=[10 40 100 20.5] dest='second'"
                                              : "rect=[10 40 100 20.5] dest='not there'");
            tag(surface, CAIRO_TAG_LINK, "rect=[10 70 100 20] uri='http://example.com/a(b)'");
            snprintf(place, sizeof place, "page=%d pos=[10 20.5]", page + 1);
            if (page == 0)
                chapter = cairo_pdf_surface_add_outline(surface, CAIRO_PDF_OUTLINE_ROOT, "Start", place,
                                                        CAIRO_PDF_OUTLINE_FLAG_OPEN);
            else
                cairo_pdf_surface_add_outline(surface, chapter, page == 1 ? "Chapter" : "Last", place,
                                              (cairo_pdf_outline_flags_t)0);
        }
        cairo_surface_show_page(surface);
        check_face(face, page);
    }
    status = cairo_status(cr);
    cairo_destroy(cr);
    cairo_surface_finish(surface);
    if (status == 0) status = cairo_surface_status(surface);
    cairo_surface_destroy(surface);
    check_face(face, page);
    cairo_font_face_destroy(font);
    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    fprintf(stderr, "status %d %s\n", status, cairo_status_to_string((cairo_status_t)status));
    return 0;
}
