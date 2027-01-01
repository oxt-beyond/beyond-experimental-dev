/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "graphics.h"
#include "graphics-internal.h"

#include <SkBitmap.h>
#include <SkColorFilter.h>
#include <SkColorPriv.h>
#include <SkTArray.h>
#include <SkUnPreMultiply.h>

// (for PANGO_GLYPH_EMPTY)
#define PANGO_ENABLE_ENGINE
#include <pango/pangoft2.h>
#include <pango/pangofc-fontmap.h>
#include FT_OUTLINE_H
#include <cairo/cairo-ft.h>
#include <glib.h>
#include <dlfcn.h>
#include <pthread.h>

////////////////////////////////////////////////////////////////////////////////

// MW-2013-12-19: [[ Bug 11559 ]] If 'false' after initializing we have no
//   text support as the needed libs are not available.
static bool s_has_text_support = false;

////////////////////////////////////////////////////////////////////////////////

extern "C" int initialise_weak_link_pango();
extern "C" int initialise_weak_link_pangoft2();
extern "C" int initialise_weak_link_cairo();
extern "C" int initialise_weak_link_cairo_ft();
extern "C" int initialise_weak_link_glib();
extern "C" int initialise_weak_link_gobject();

extern void OXTCStringFree(char *p_string);
extern bool OXTCStringFromUnicodeSubstring(const unichar_t *p_chars, uint32_t p_char_count, char*& r_string);

////////////////////////////////////////////////////////////////////////////////

static inline OXTGRectangle OXTGRectangleFromPangoRectangle(const PangoRectangle &p_rect)
{
	return OXTGRectangleMake(p_rect.x / (OXTGFloat)PANGO_SCALE, p_rect.y / (OXTGFloat)PANGO_SCALE, p_rect.width / (OXTGFloat)PANGO_SCALE, p_rect.height / (OXTGFloat)PANGO_SCALE);
}

static inline PangoMatrix OXTGAffineTransformToPangoMatrix(const OXTGAffineTransform &p_transform)
{
	PangoMatrix t_matrix;
	t_matrix . xx = p_transform . a;
	t_matrix . yx = p_transform . b;
	t_matrix . xy = p_transform . c;
	t_matrix . yy = p_transform . d;
	t_matrix . x0 = p_transform . tx;
	t_matrix . y0 = p_transform . ty;
	return t_matrix;
}

////////////////////////////////////////////////////////////////////////////////

static PangoFontMap *s_font_map = NULL;
static PangoContext *s_pango = NULL;
static PangoLayout *s_layout = NULL;

// OXT-Beyond: drawing leaves its transform on the shared context; measuring
// resets it so text is measured the same whatever was drawn last.
static void lnx_pango_reset_matrix(void)
{
	if (s_pango == NULL)
		return;

	PangoMatrix t_identity;
	t_identity = OXTGAffineTransformToPangoMatrix(OXTGAffineTransformMakeIdentity());
	pango_context_set_matrix(s_pango, &t_identity);
}

// OXT-Beyond: the fonts a script loads ("start using font file") are in a
// new fontconfig configuration that the engine makes current (lnxdc.cpp,
// OXTLinuxFontConfigLoad). Pango's font map takes the configuration current
// when it is first used and keeps it (Pango 1.48 and later), so a font
// loaded after that was never drawn: Pango drew the fallback face. Before
// it lays text out, the font map takes the current configuration when it
// has changed. The font map holds a reference to the configuration
// remembered here, so the address cannot be freed and reused while it is
// remembered. pango_fc_font_map_set_config is Pango 1.38's (2015), weak
// linked as optional (engine/src/linux.stubs): without it nothing changes.
typedef void (*pango_fc_font_map_set_configPTR)(PangoFcFontMap *fcfontmap, FcConfig *fcconfig);
extern "C" pango_fc_font_map_set_configPTR pango_fc_font_map_set_config_ptr;
static FcConfig *s_font_config = NULL;

static void lnx_pango_follow_font_config(void)
{
	if (s_font_map == NULL || pango_fc_font_map_set_config_ptr == NULL)
		return;

	FcConfig *t_current;
	t_current = FcConfigGetCurrent();
	if (t_current == NULL || t_current == s_font_config)
		return;

	pango_fc_font_map_set_config_ptr((PangoFcFontMap *) s_font_map, t_current);
	s_font_config = t_current;
}

// OXT-Beyond: [[ HiDPI ]] For a transform that makes letters higher or lower: a
// copy of the font at the scaled size (the caller frees it) and the scale. Else
// nil, and the text takes the old path. The scale is how much higher a letter
// gets, which is the factor that Pango has for a transform too. What the
// transform does beyond that (it turns the text, mirrors it, or makes it wider
// than high) is left to the caller's matrix: the transform divided by the scale.
// Drawing and measuring both use it, so text is measured at the size it is
// drawn: Pango rounds each glyph's advance to a whole pixel, so the font at
// twice the size is not twice as wide, and a width measured at the unscaled
// size put the caret and the next run of text up to a point per character
// away from the glyphs drawn at the scaled size.
static PangoFontDescription *lnx_pango_copy_scaled_font(const OXTGFont &p_font, const OXTGAffineTransform &p_transform, OXTGFloat &r_scale)
{
	OXTGFloat t_scale;
	if (p_transform . b == 0 && p_transform . c == 0)
		t_scale = p_transform . a != 0 ? fabsf(p_transform . d) : 0;
	else
	{
		OXTGFloat t_along;
		t_along = hypotf(p_transform . a, p_transform . b);
		t_scale = t_along != 0 ? fabsf(p_transform . a * p_transform . d - p_transform . b * p_transform . c) / t_along : 0;

		// (Text that is only turned is as large as before)
		if (fabsf(t_scale - 1) < 0.0001f)
			t_scale = 1;
	}

	if (!(t_scale > 0) || t_scale == 1)
		return nil;

	PangoFontDescription *t_scaled_font;
	t_scaled_font = pango_font_description_copy((PangoFontDescription *) p_font . fid);
	if (t_scaled_font == nil)
		return nil;

	// (Pango has the size in an int. Letters that it has no room for are larger than any that
	// FreeType draws)
	r_scale = t_scale;
	double t_size;
	t_size = pango_font_description_get_size(t_scaled_font) * r_scale;
	if (pango_font_description_get_size_is_absolute(t_scaled_font))
		pango_font_description_set_absolute_size(t_scaled_font, SkTMin(t_size, double(G_MAXINT)));
	else
		pango_font_description_set_size(t_scaled_font, gint(SkTMin(t_size + 0.5, double(G_MAXINT))));

	return t_scaled_font;
}

// OXT-Beyond: Pango stretches the letters of a text that is made wider than high
// (or less wide), and leaves them as far apart as they were: they lay over each
// other, or had gaps between them. So the places that they have in the same text
// as it is when it is not stretched are kept, and given to them.
static void lnx_pango_keep_places(PangoLayoutLine *p_line, SkTArray<PangoGlyphGeometry>& r_places)
{
	for (GSList *t_run = p_line -> runs; t_run != NULL; t_run = t_run -> next)
	{
		PangoGlyphString *t_string;
		t_string = ((PangoLayoutRun *) t_run -> data) -> glyphs;
		for (int i = 0; i < t_string -> num_glyphs; i++)
			r_places . push_back(t_string -> glyphs[i] . geometry);
	}
}

static void lnx_pango_give_places(PangoLayoutLine *p_line, const SkTArray<PangoGlyphGeometry>& p_places)
{
	SkTArray<PangoGlyphGeometry> t_now;
	lnx_pango_keep_places(p_line, t_now);
	if (t_now . count() != p_places . count())
		return;

	int t_index;
	t_index = 0;
	for (GSList *t_run = p_line -> runs; t_run != NULL; t_run = t_run -> next)
	{
		PangoGlyphString *t_string;
		t_string = ((PangoLayoutRun *) t_run -> data) -> glyphs;
		for (int i = 0; i < t_string -> num_glyphs; i++)
			t_string -> glyphs[i] . geometry = p_places[t_index++];
	}
}

// OXT-Beyond: a letter that no font has is a box, as wide and as high as the
// letters are. These are the boxes of a line, in pixels from where each one's
// letter begins; the other letters have an empty one.
static void lnx_pango_get_boxes(PangoLayoutLine *p_line, SkTArray<SkIRect>& r_boxes)
{
	for (GSList *t_run = p_line -> runs; t_run != NULL; t_run = t_run -> next)
	{
		PangoFont *t_font;
		t_font = ((PangoLayoutRun *) t_run -> data) -> item -> analysis . font;
		PangoGlyphString *t_string;
		t_string = ((PangoLayoutRun *) t_run -> data) -> glyphs;
		for (int i = 0; i < t_string -> num_glyphs; i++)
		{
			SkIRect t_box;
			t_box = SkIRect::MakeEmpty();
			if (t_font != NULL && (t_string -> glyphs[i] . glyph & PANGO_GLYPH_UNKNOWN_FLAG) != 0)
			{
				PangoRectangle t_extents;
				pango_font_get_glyph_extents(t_font, t_string -> glyphs[i] . glyph, NULL, &t_extents);
				t_box = SkIRect::MakeXYWH(PANGO_PIXELS(t_extents . x), PANGO_PIXELS(t_extents . y), PANGO_PIXELS(t_extents . width), PANGO_PIXELS(t_extents . height));
			}
			r_boxes . push_back(t_box);
		}
	}
}

// Pango draws them upright and to the right, whatever the matrix does, and takes
// their size from letters that the matrix has changed. The height of one is below 0
// where the text is mirrored or turned by half: there is no memory for so many lines
// (the number has no sign), and GLib ends the program then. And it writes outside of
// one that is a single pixel wide or high.
static bool lnx_pango_can_draw_box(const SkIRect& p_box, bool p_is_upright)
{
	return p_is_upright && p_box . width() >= 2 && p_box . width() <= 4096 && p_box . height() >= 2 && p_box . height() <= 4096;
}

// The same box as Pango's (a pixel of room, and then a line), as p_transform has it.
static SkPath lnx_make_box(const SkIRect& p_box, const OXTGAffineTransform& p_transform)
{
	SkRect t_outside;
	t_outside = SkRect::Make(p_box);
	if (t_outside . width() > 2 && t_outside . height() > 2)
		t_outside . inset(1, 1);

	SkPath t_path;
	t_path . addRect(t_outside);

	// (What is inside goes the other way round, which takes it out)
	SkScalar t_line;
	t_line = SkTMax((p_box . height() + 43) / 44, 1);
	if (t_outside . width() > 2 * t_line && t_outside . height() > 2 * t_line)
		t_path . addRect(t_outside . makeInset(t_line, t_line), SkPath::kCCW_Direction);

	SkMatrix t_matrix;
	OXTGAffineTransformToSkMatrix(p_transform, t_matrix);
	t_path . transform(t_matrix);
	return t_path;
}

static PangoLayoutLine *lnx_pango_lay_out(const char *p_text, PangoFontDescription *p_font, const OXTGAffineTransform& p_transform)
{
	// The transform needs to be applied before setting the text + font,
	// otherwise the glyph orientation will be incorrectly set from the
	// previous transform.
	PangoMatrix t_ptransform;
	t_ptransform = OXTGAffineTransformToPangoMatrix(p_transform);
	pango_context_set_matrix(s_pango, &t_ptransform);

	pango_layout_set_font_description(s_layout, p_font);
	pango_layout_set_text(s_layout, p_text, -1);

	extern PangoLayoutLine *(*pango_layout_get_line_readonly_ptr)(PangoLayout *, int);
	if (pango_layout_get_line_readonly_ptr != nil)
		return pango_layout_get_line_readonly_ptr(s_layout, 0);
	return pango_layout_get_line(s_layout, 0);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: emoji, and whatever else a font has in colors of its own. Pango's
// FreeType renderer draws every glyph in one color, and at the size it has in
// its font. The usual font of emoji on Linux, Noto Color Emoji, has pictures of
// a single size, 136 pixels wide: each came out gray and as large as that, over
// the text beside it and cut off at the edges of its own (inherited from
// LiveCode). Their places were right, for Pango leaves the room that an emoji
// needs at the size of the text. So the glyphs that have colors are drawn here,
// to fit that room, and the renderer is left with the others.

// The picture of a glyph as it is on the device, and where: so many pixels to
// the right of the glyph's place, and below it. (If the font has the glyph in no
// colors of its own, the picture is empty.)
struct lnx_glyph_picture
{
	SkBitmap pixels;
	int left = 0;
	int top = 0;
	bool is_whole = true;
};

// The pictures drawn last. The next time that a field is drawn it needs the same
// ones again, and to make one takes a fifth of a millisecond.
struct lnx_kept_picture
{
	uintptr_t face = 0;
	FT_UInt glyph = 0;
	OXTGAffineTransform transform;
	lnx_glyph_picture picture;
};

static const uindex_t kLnxKeptPictures = 512;
static const int kLnxKeptPictureSize = 64;
static lnx_kept_picture *s_kept_pictures = NULL;

static void lnx_numbered_face_finalize(void *p_face)
{
}

// A number for a face that no other has, not even one that is made in the same
// memory once this one is gone; 0 if somebody else has written to the place for it.
static uintptr_t lnx_face_number(FT_Face p_face)
{
	static uintptr_t s_last_number = 0;

	if (p_face -> generic . finalizer == NULL && p_face -> generic . data == NULL)
	{
		p_face -> generic . data = (void *) ++s_last_number;
		p_face -> generic . finalizer = lnx_numbered_face_finalize;
	}

	return p_face -> generic . finalizer == lnx_numbered_face_finalize ? (uintptr_t) p_face -> generic . data : 0;
}

// Letters that are larger than this many pixels on the device are made no larger
// than what shows of them. A picture of a letter as large as the largest text has
// some hundreds of megabytes, and Pango keeps one for each letter of its font: a
// few words used up all of the memory (inherited from LiveCode).
static const int kLnxLargeLetter = 2048;

// The pixels of a picture that is p_bounds large. An int has no room for the edges of one that
// is billions of pixels wide: such a picture ends long after anything of it shows.
static SkIRect lnx_get_pixels(SkRect p_bounds)
{
	if (!p_bounds . intersect(-1000000000, -1000000000, 1000000000, 1000000000))
		return SkIRect::MakeEmpty();
	return p_bounds . roundOut();
}

// What is made of a picture that would be p_bounds large, if p_visible shows.
static SkIRect lnx_get_visible_part(const SkIRect& p_bounds, const SkIRect& p_visible, bool& r_is_whole)
{
	r_is_whole = p_bounds . width() <= kLnxLargeLetter && p_bounds . height() <= kLnxLargeLetter;
	if (r_is_whole)
		return p_bounds;

	SkIRect t_part;
	t_part = p_bounds;
	if (!t_part . intersect(p_visible))
		t_part = SkIRect::MakeXYWH(p_bounds . left(), p_bounds . top(), 1, 1);
	return t_part;
}

// The glyph's picture as the font has it. A font of emoji can have some of its
// glyphs, such as the digits, in no colors.
static bool lnx_load_glyph_picture(FT_Face p_face, FT_UInt p_glyph, lnx_glyph_picture& r_picture)
{
	// (Outlines that are filled in several colors are parts of one figure, which
	// hinting would move apart)
	if (FT_Load_Glyph(p_face, p_glyph, FT_LOAD_COLOR | FT_LOAD_NO_HINTING) != 0 ||
		FT_Render_Glyph(p_face -> glyph, FT_RENDER_MODE_NORMAL) != 0)
		return false;

	const FT_Bitmap& t_bitmap = p_face -> glyph -> bitmap;
	if (t_bitmap . pixel_mode != FT_PIXEL_MODE_BGRA || t_bitmap . width == 0 || t_bitmap . rows == 0)
		return false;

	if (!r_picture . pixels . tryAllocN32Pixels(t_bitmap . width, t_bitmap . rows))
		return false;

	for (int y = 0; y < r_picture . pixels . height(); y++)
	{
		const unsigned char *t_from;
		t_from = t_bitmap . buffer + y * t_bitmap . pitch;
		SkPMColor *t_to;
		t_to = r_picture . pixels . getAddr32(0, y);
		for (int x = 0; x < r_picture . pixels . width(); x++, t_from += 4)
			t_to[x] = SkPackARGB32(t_from[3], t_from[2], t_from[1], t_from[0]);
	}

	r_picture . left = p_face -> glyph -> bitmap_left;
	r_picture . top = -p_face -> glyph -> bitmap_top;

	return true;
}

// The same as p_transform puts it on the device, where p_visible shows.
static bool lnx_transform_glyph_picture(const lnx_glyph_picture& p_picture, const OXTGAffineTransform& p_transform, const SkIRect& p_visible, lnx_glyph_picture& r_picture)
{
	SkMatrix t_matrix;
	OXTGAffineTransformToSkMatrix(p_transform, t_matrix);

	SkRect t_bounds;
	t_matrix . mapRect(&t_bounds, SkRect::MakeXYWH(p_picture . left, p_picture . top, p_picture . pixels . width(), p_picture . pixels . height()));
	SkIRect t_pixels;
	t_pixels = lnx_get_visible_part(lnx_get_pixels(t_bounds), p_visible, r_picture . is_whole);

	if (!r_picture . pixels . tryAllocN32Pixels(t_pixels . width(), t_pixels . height()))
		return false;
	r_picture . pixels . eraseColor(SK_ColorTRANSPARENT);
	r_picture . left = t_pixels . left();
	r_picture . top = t_pixels . top();

	SkPaint t_paint;
	t_paint . setAntiAlias(true);
	t_paint . setFilterQuality(kMedium_SkFilterQuality);

	SkCanvas t_canvas(r_picture . pixels);
	t_canvas . translate(-r_picture . left, -r_picture . top);
	t_canvas . concat(t_matrix);
	t_canvas . drawBitmap(p_picture . pixels, p_picture . left, p_picture . top, &t_paint);

	return true;
}

// The picture of a glyph that its font has as shapes and what to fill each with
// (version 1 of the table COLR): Fedora's emoji are so, from Fedora 43 on.
// FreeType says what is in such a glyph and does not draw it. cairo does, from its
// version 1.18 on. p_transform is from a letter of one pixel to the device.
static bool lnx_paint_glyph_picture(PangoFcFont *p_font, FT_Face p_face, FT_UInt p_glyph, const OXTGAffineTransform& p_transform, const SkIRect& p_visible, lnx_glyph_picture& r_picture)
{
	extern FcPattern *(*pango_fc_font_get_pattern_ptr)(PangoFcFont *);

	// (Not in the FreeType of every system that the engine is for. What it puts
	// into the last of these is a pointer and whether to do something with it.)
	typedef FT_Bool (*get_paint_t)(FT_Face face, FT_UInt glyph, int root_transform, void *r_paint);
	static get_paint_t s_get_paint = (get_paint_t) dlsym(RTLD_DEFAULT, "FT_Get_Color_Glyph_Paint");
	static bool s_can_paint = s_get_paint != NULL && pango_fc_font_get_pattern_ptr != NULL &&
			initialise_weak_link_cairo() != 0 && initialise_weak_link_cairo_ft() != 0 &&
			cairo_version() >= CAIRO_VERSION_ENCODE(1, 18, 0);

	void *t_paint[2] = {NULL, NULL};
	if (!s_can_paint || !s_get_paint(p_face, p_glyph, 0, t_paint))
		return false;

	cairo_font_face_t *t_face;
	t_face = cairo_ft_font_face_create_for_pattern(pango_fc_font_get_pattern_ptr(p_font));
	cairo_matrix_t t_matrix;
	cairo_matrix_init(&t_matrix, p_transform . a, p_transform . b, p_transform . c, p_transform . d, 0, 0);
	cairo_glyph_t t_glyph = {p_glyph, 0, 0};

	// The first time, to see how large it is
	bool t_success;
	t_success = true;
	SkIRect t_bounds;
	t_bounds = SkIRect::MakeWH(1, 1);
	for (int i = 0; t_success && i < 2; i++)
	{
		cairo_surface_t *t_surface;
		t_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, t_bounds . width(), t_bounds . height());
		cairo_t *t_cairo;
		t_cairo = cairo_create(t_surface);
		cairo_translate(t_cairo, -t_bounds . left(), -t_bounds . top());
		cairo_set_font_face(t_cairo, t_face);
		cairo_set_font_matrix(t_cairo, &t_matrix);

		if (i == 0)
		{
			cairo_text_extents_t t_extents;
			cairo_glyph_extents(t_cairo, &t_glyph, 1, &t_extents);
			t_bounds = lnx_get_pixels(SkRect::MakeXYWH(t_extents . x_bearing, t_extents . y_bearing, t_extents . width, t_extents . height));
			t_success = cairo_status(t_cairo) == CAIRO_STATUS_SUCCESS && !t_bounds . isEmpty();
			t_bounds = lnx_get_visible_part(t_bounds, p_visible, r_picture . is_whole);
		}
		else
		{
			cairo_show_glyphs(t_cairo, &t_glyph, 1);
			cairo_surface_flush(t_surface);
			t_success = cairo_status(t_cairo) == CAIRO_STATUS_SUCCESS &&
					r_picture . pixels . tryAllocN32Pixels(t_bounds . width(), t_bounds . height());
			for (int y = 0; t_success && y < t_bounds . height(); y++)
			{
				const uint32_t *t_from;
				t_from = (const uint32_t *) (cairo_image_surface_get_data(t_surface) + y * cairo_image_surface_get_stride(t_surface));
				SkPMColor *t_to;
				t_to = r_picture . pixels . getAddr32(0, y);
				for (int x = 0; x < t_bounds . width(); x++)
					t_to[x] = SkPackARGB32(t_from[x] >> 24, (t_from[x] >> 16) & 255, (t_from[x] >> 8) & 255, t_from[x] & 255);
			}
		}

		cairo_destroy(t_cairo);
		cairo_surface_destroy(t_surface);
	}

	cairo_font_face_destroy(t_face);

	r_picture . left = t_bounds . left();
	r_picture . top = t_bounds . top();

	return t_success;
}

// The picture of a glyph of text whose letters are p_size large, or nothing if it
// has no colors of its own. (What p_transform moves a text by is not looked at.)
// p_visible is what shows, in pixels from the glyph's place.
static bool lnx_get_glyph_picture(PangoFcFont *p_font, FT_Face p_face, FT_UInt p_glyph, OXTGFloat p_size, const OXTGAffineTransform& p_transform, const SkIRect& p_visible, lnx_glyph_picture& r_picture)
{
	OXTGAffineTransform t_transform;
	t_transform = OXTGAffineTransformMake(p_transform . a * p_size, p_transform . b * p_size, p_transform . c * p_size, p_transform . d * p_size, 0, 0);

	if (s_kept_pictures == NULL)
		s_kept_pictures = new (nothrow) lnx_kept_picture[kLnxKeptPictures];

	uintptr_t t_face;
	t_face = lnx_face_number(p_face);

	lnx_kept_picture *t_kept;
	t_kept = NULL;
	if (t_face != 0 && s_kept_pictures != NULL)
		t_kept = &s_kept_pictures[(t_face * 61 + p_glyph) % kLnxKeptPictures];

	if (t_kept != NULL && t_kept -> face == t_face && t_kept -> glyph == p_glyph &&
		OXTGAffineTransformIsEqual(t_kept -> transform, t_transform))
	{
		r_picture = t_kept -> picture;
		return !r_picture . pixels . isNull();
	}

	lnx_glyph_picture t_picture;
	bool t_has_picture;
	t_has_picture = lnx_load_glyph_picture(p_face, p_glyph, t_picture);
	if (!t_has_picture)
		t_has_picture = lnx_paint_glyph_picture(p_font, p_face, p_glyph, t_transform, p_visible, t_picture);
	// (A picture is as the font has it. Outlines are drawn as large as the text is,
	// and turned as it is)
	else if (!FT_IS_SCALABLE(p_face) && p_face -> size -> metrics . y_ppem != 0)
	{
		lnx_glyph_picture t_loaded;
		t_loaded = t_picture;
		OXTGFloat t_scale;
		t_scale = 1.0f / p_face -> size -> metrics . y_ppem;
		t_has_picture = lnx_transform_glyph_picture(t_loaded, OXTGAffineTransformPreScale(t_transform, t_scale, t_scale), p_visible, t_picture);
	}

	if (!t_has_picture)
		t_picture = lnx_glyph_picture();

	if (t_kept != NULL && t_picture . is_whole && t_picture . pixels . width() <= kLnxKeptPictureSize && t_picture . pixels . height() <= kLnxKeptPictureSize)
	{
		t_kept -> face = t_face;
		t_kept -> glyph = p_glyph;
		t_kept -> transform = t_transform;
		t_kept -> picture = t_picture;
	}

	r_picture = t_picture;

	return t_has_picture;
}

// The outline of a glyph, which FreeType tells in parts of 64 to a pixel, and upwards.
struct lnx_outline
{
	SkPath path;
	SkScalar x, y;

	SkPoint at(const FT_Vector *p_point) const
	{
		return SkPoint::Make(x + p_point -> x / 64.0f, y - p_point -> y / 64.0f);
	}
};

static int lnx_outline_move(const FT_Vector *p_to, void *p_outline)
{
	lnx_outline *t_outline = (lnx_outline *) p_outline;
	t_outline -> path . close();
	t_outline -> path . moveTo(t_outline -> at(p_to));
	return 0;
}

static int lnx_outline_line(const FT_Vector *p_to, void *p_outline)
{
	lnx_outline *t_outline = (lnx_outline *) p_outline;
	t_outline -> path . lineTo(t_outline -> at(p_to));
	return 0;
}

static int lnx_outline_quad(const FT_Vector *p_control, const FT_Vector *p_to, void *p_outline)
{
	lnx_outline *t_outline = (lnx_outline *) p_outline;
	t_outline -> path . quadTo(t_outline -> at(p_control), t_outline -> at(p_to));
	return 0;
}

static int lnx_outline_cubic(const FT_Vector *p_control_1, const FT_Vector *p_control_2, const FT_Vector *p_to, void *p_outline)
{
	lnx_outline *t_outline = (lnx_outline *) p_outline;
	t_outline -> path . cubicTo(t_outline -> at(p_control_1), t_outline -> at(p_control_2), t_outline -> at(p_to));
	return 0;
}

// The outline of a glyph at p_x, p_y, in the size of the face and turned as it is; false
// if the font has none for it.
static bool lnx_get_glyph_outline(FT_Face p_face, FT_UInt p_glyph, SkScalar p_x, SkScalar p_y, SkPath& r_path)
{
	if (FT_Load_Glyph(p_face, p_glyph, FT_LOAD_NO_BITMAP | FT_LOAD_NO_HINTING) != 0 ||
		p_face -> glyph -> format != FT_GLYPH_FORMAT_OUTLINE)
		return false;

	static const FT_Outline_Funcs s_functions = {lnx_outline_move, lnx_outline_line, lnx_outline_quad, lnx_outline_cubic, 0, 0};

	lnx_outline t_outline;
	t_outline . x = p_x;
	t_outline . y = p_y;
	if (FT_Outline_Decompose(&p_face -> glyph -> outline, &s_functions, &t_outline) != 0)
		return false;

	t_outline . path . close();
	if ((p_face -> glyph -> outline . flags & FT_OUTLINE_EVEN_ODD_FILL) != 0)
		t_outline . path . setFillType(SkPath::kEvenOdd_FillType);
	r_path = t_outline . path;
	return true;
}

// The glyphs of a line that have colors of their own, and the boxes and the large letters
// that Pango can't draw, and where they are on the device. While one of these is there, the
// line has them no longer, and none that is so far away that Pango could not say where.
class lnx_colored_glyphs
{
public:
	~lnx_colored_glyphs(void)
	{
		for (int i = 0; i < m_glyphs . count(); i++)
			m_glyphs[i] . info -> glyph = m_glyphs[i] . glyph;
		for (int i = 0; i < m_others . count(); i++)
			m_others[i] . info -> glyph = m_others[i] . glyph;
	}

	bool empty(void) const
	{
		return m_glyphs . empty();
	}

	// p_transform is from the line, whose letters are p_size large, to the device, and
	// p_visible is where the bitmap is there that the letters are drawn in. p_boxes are
	// the boxes of the line's letters, and p_is_upright is whether the letters are as
	// they are in their font.
	void take(PangoLayoutLine *p_line, OXTGFloat p_size, const OXTGAffineTransform& p_transform, const OXTGIntegerRectangle& p_visible, const SkTArray<SkIRect>& p_boxes, bool p_is_upright)
	{
		bool t_is_large;
		t_is_large = p_size * SkTMax(hypotf(p_transform . a, p_transform . b), hypotf(p_transform . c, p_transform . d)) > kLnxLargeLetter;

		// (An int has no room for the width of a long line of huge letters)
		int64_t t_x;
		t_x = 0;
		int t_index;
		t_index = -1;
		for (GSList *t_run = p_line -> runs; t_run != NULL; t_run = t_run -> next)
		{
			PangoFcFont *t_font;
			t_font = (PangoFcFont *) ((PangoLayoutRun *) t_run -> data) -> item -> analysis . font;
			PangoGlyphString *t_string;
			t_string = ((PangoLayoutRun *) t_run -> data) -> glyphs;

			FT_Face t_face;
			t_face = t_font != NULL ? pango_fc_font_lock_face(t_font) : NULL;

			for (int i = 0; i < t_string -> num_glyphs; i++)
			{
				PangoGlyphInfo *t_info;
				t_info = &t_string -> glyphs[i];
				t_index++;

				OXTGPoint t_place;
				t_place = OXTGPointMake((t_x + t_info -> geometry . x_offset) / OXTGFloat(PANGO_SCALE), t_info -> geometry . y_offset / OXTGFloat(PANGO_SCALE));
				t_x += t_info -> geometry . width;
				t_place = OXTGPointApplyAffineTransform(t_place, p_transform);

				// (Pango counts the pixels to a letter in an int, and a transform can
				// put one farther away than that goes, or nowhere)
				if (!(fabsf(t_place . x - p_visible . origin . x) < 16777216 && fabsf(t_place . y - p_visible . origin . y) < 16777216))
				{
					leave_out(t_info);
					continue;
				}

				// (Pango's renderer has each glyph on a whole pixel)
				int t_left, t_top;
				t_left = int(floorf(t_place . x + 0.5f));
				t_top = int(floorf(t_place . y + 0.5f));

				if ((t_info -> glyph & PANGO_GLYPH_UNKNOWN_FLAG) != 0)
				{
					SkIRect t_box;
					t_box = t_index < p_boxes . count() ? p_boxes[t_index] : SkIRect::MakeEmpty();
					if (!lnx_pango_can_draw_box(t_box, p_is_upright))
					{
						if (!t_box . isEmpty())
							m_outlines . push_back(lnx_make_box(t_box, OXTGAffineTransformMake(p_transform . a, p_transform . b, p_transform . c, p_transform . d, t_left, t_top)));
						leave_out(t_info);
					}
					continue;
				}

				if (t_face == NULL || t_info -> glyph == PANGO_GLYPH_EMPTY)
					continue;

				colored_glyph t_glyph;
				if (!FT_HAS_COLOR(t_face) ||
					!lnx_get_glyph_picture(t_font, t_face, t_info -> glyph, p_size, p_transform,
							SkIRect::MakeXYWH(p_visible . origin . x - t_left, p_visible . origin . y - t_top, p_visible . size . width, p_visible . size . height), t_glyph . picture))
				{
					SkPath t_outline;
					if (t_is_large && lnx_get_glyph_outline(t_face, t_info -> glyph, t_left, t_top, t_outline))
					{
						m_outlines . push_back(t_outline);
						leave_out(t_info);
					}
					continue;
				}

				t_glyph . picture . left += t_left;
				t_glyph . picture . top += t_top;

				t_glyph . info = t_info;
				t_glyph . glyph = t_info -> glyph;
				m_glyphs . push_back(t_glyph);
				t_info -> glyph = PANGO_GLYPH_EMPTY;
			}

			if (t_face != NULL)
				pango_fc_font_unlock_face(t_font);
		}
	}

	// The boxes and the large letters go among the letters that Pango draws, into a bitmap
	// of how much of the text's color shows, which is at p_visible.
	void draw_outlines(void *p_data, const OXTGIntegerRectangle& p_visible) const
	{
		if (m_outlines . empty())
			return;

		SkBitmap t_letters;
		t_letters . setInfo(SkImageInfo::MakeA8(p_visible . size . width, p_visible . size . height));
		t_letters . setPixels(p_data);

		SkPaint t_paint;
		t_paint . setAntiAlias(true);

		SkCanvas t_canvas(t_letters);
		t_canvas . translate(-p_visible . origin . x, -p_visible . origin . y);
		for (int i = 0; i < m_outlines . count(); i++)
			t_canvas . drawPath(m_outlines[i], t_paint);
	}

	// p_paint is the text's. Its color is not theirs, but how much of it shows is
	void draw(SkCanvas *p_canvas, const SkPaint& p_paint) const
	{
		SkPaint t_paint(p_paint);
		t_paint . setShader(nullptr);
		t_paint . setColorFilter(nullptr);
		for (int i = 0; i < m_glyphs . count(); i++)
		{
			const lnx_glyph_picture& t_picture = m_glyphs[i] . picture;
			if (t_paint . getBlendMode() == SkBlendMode::kSrcOver)
				p_canvas -> drawBitmap(t_picture . pixels, t_picture . left, t_picture . top, &t_paint);
			else
				draw_through_mask(p_canvas, t_picture, t_paint);
		}
	}

private:
	// Some blend modes change what is behind a picture where nothing of it shows
	// too. They do not around a letter, which is a mask that a color goes through:
	// so do the picture's here.
	static void draw_through_mask(SkCanvas *p_canvas, const lnx_glyph_picture& p_picture, const SkPaint& p_paint)
	{
		SkAutoLockPixels t_lock(p_picture . pixels);
		SkBitmap t_mask, t_colors;
		if (!p_picture . pixels . extractAlpha(&t_mask) ||
			!t_colors . tryAllocN32Pixels(p_picture . pixels . width(), p_picture . pixels . height()))
			return;

		for (int y = 0; y < t_colors . height(); y++)
			for (int x = 0; x < t_colors . width(); x++)
				*t_colors . getAddr32(x, y) = SkPreMultiplyColor(
						SkColorSetA(SkUnPreMultiply::PMColorToColor(*p_picture . pixels . getAddr32(x, y)), 255));

		// (A bitmap's shader goes where the bitmap goes)
		SkPaint t_paint(p_paint);
		t_paint . setShader(SkShader::MakeBitmapShader(t_colors, SkShader::kClamp_TileMode, SkShader::kClamp_TileMode));
		p_canvas -> drawBitmap(t_mask, p_picture . left, p_picture . top, &t_paint);
	}

	struct colored_glyph
	{
		PangoGlyphInfo *info;
		PangoGlyph glyph;
		lnx_glyph_picture picture;
	};

	struct other_glyph
	{
		PangoGlyphInfo *info;
		PangoGlyph glyph;
	};

	void leave_out(PangoGlyphInfo *p_info)
	{
		other_glyph t_other;
		t_other . info = p_info;
		t_other . glyph = p_info -> glyph;
		m_others . push_back(t_other);
		p_info -> glyph = PANGO_GLYPH_EMPTY;
	}

	SkTArray<colored_glyph> m_glyphs;
	SkTArray<other_glyph> m_others;
	SkTArray<SkPath> m_outlines;
};

////////////////////////////////////////////////////////////////////////////////

static bool lnx_pango_objects_initialize()
{
    bool t_success;
	t_success = true;
    
    if (t_success)
    {
        s_font_map = pango_ft2_font_map_new();
        t_success = s_font_map != NULL;
    }
    
	if (t_success)
    {
        s_pango = pango_ft2_font_map_create_context((PangoFT2FontMap *) s_font_map);
        t_success = s_pango != NULL;
    }
	
	if (t_success)
    {
        s_layout = pango_layout_new(s_pango);
        t_success = s_layout != NULL;
    }
    
	return t_success;
}

static bool lnx_pango_initialize(void)
{
	bool t_success;
	t_success = true;
	
	// Note: these libraries should be listed in dependency order
	if (t_success)
		t_success =
			initialise_weak_link_glib() != 0 &&
			initialise_weak_link_gobject() != 0 &&
			initialise_weak_link_pango() != 0 &&
			initialise_weak_link_pangoft2() != 0;
			
    
    if (t_success)
        t_success = lnx_pango_objects_initialize();
	
	return t_success;
}

static void lnx_pango_finalize(void)
{
    if (s_layout != NULL)
        g_object_unref(s_layout);
    
    if (s_pango != NULL)
        g_object_unref(s_pango);

    if (s_font_map != NULL)
        g_object_unref(s_font_map);

	delete[] s_kept_pictures;
	s_kept_pictures = NULL;
}

////////////////////////////////////////////////////////////////////////////////

void OXTGPlatformInitialize(void)
{
	s_has_text_support = lnx_pango_initialize();
}

void OXTGPlatformFinalize(void)
{
	lnx_pango_finalize();
}
////////////////////////////////////////////////////////////////////////////////

void OXTGContextDrawPlatformText(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, OXTGPoint p_location, const OXTGFont &p_font, bool p_rtl)
{
	// TODO: RTL
    
    // MW-2013-12-19: [[ Bug 11559 ]] Do nothing if no text support.
	if (!s_has_text_support)
		return;
	
	if (!OXTGContextIsValid(self))
		return;	

	// (What is painted with nothing isn't seen)
	if (self -> state -> fill_paint == nullptr)
		return;
	
	lnx_pango_follow_font_config();

	bool t_success;
	t_success = true;

	char *t_text;
	t_text = nil;
	if (t_success)
		t_success = OXTCStringFromUnicodeSubstring(p_text, p_length / 2, t_text);
	
	OXTGAffineTransform t_transform;
	t_transform = OXTGContextGetDeviceTransform(self);

	// OXT-Beyond: [[ HiDPI ]] Pango's FT2 renderer scales the glyphs of a font
	// it loaded for a scaled context matrix a second time, so text drawn at a
	// scale (a HiDPI window's backing scale, or a stack's scaleFactor) came
	// out at twice its size, overlapping and cut off. So lay the text out in
	// device pixels instead: the font at the scaled size, and a matrix that
	// does not scale its height again (for a plain scale, one that only
	// translates). Text drawn at a scale of 1 takes the path it always took.
	OXTGPoint t_location;
	t_location = p_location;
	PangoFontDescription *t_scaled_font;
	t_scaled_font = nil;
	OXTGFloat t_scale;
	t_scale = 1;
	// OXT-Beyond: when only a part of a window is drawn, this is how far to the
	// left and up all of it goes for that. At a scale of 1.5 many letters begin in
	// the middle of a pixel, give or take the last digits of a float, and those are
	// others that far away: such letters were a pixel beside the rest of their
	// word. So the text is laid out where it is in all of the window, and goes to
	// where the part has it when it is drawn.
	OXTGPoint t_part;
	t_part = OXTGPointMake(0, 0);
	if (t_success)
		t_scaled_font = lnx_pango_copy_scaled_font(p_font, t_transform, t_scale);
	if (t_scaled_font != nil)
	{
		// (A float has every whole number up to this one, and nothing is drawn beyond)
		if (fabsf(t_transform . tx) <= 16777216 && t_transform . tx == floorf(t_transform . tx) &&
			fabsf(t_transform . ty) <= 16777216 && t_transform . ty == floorf(t_transform . ty))
			t_part = OXTGPointMake(t_transform . tx, t_transform . ty);
		t_transform = OXTGAffineTransformMake(t_transform . a / t_scale, t_transform . b / t_scale,
				t_transform . c / t_scale, t_transform . d / t_scale, t_transform . tx - t_part . x, t_transform . ty - t_part . y);
		t_location = OXTGPointMake(p_location . x * t_scale, p_location . y * t_scale);
	}

	// (How much room the text has, before the transform)
	PangoRectangle t_pbounds = {0, 0, 0, 0};
	PangoLayoutLine *t_line;
	t_line = nil;
	SkTArray<SkIRect> t_boxes;
	bool t_is_upright;
	t_is_upright = t_transform . a == 1 && t_transform . b == 0 && t_transform . c == 0 && t_transform . d == 1;
	if (t_success)
	{
		PangoFontDescription *t_font;
		t_font = t_scaled_font != nil ? t_scaled_font : (PangoFontDescription *) p_font . fid;

		// (What is left of the transform doesn't make letters higher, so this is how
		// much wider they get)
		bool t_is_stretched;
		t_is_stretched = fabsf(hypotf(t_transform . a, t_transform . b) - 1) >= 0.0001f;

		SkTArray<PangoGlyphGeometry> t_places;
		if (!t_is_upright)
		{
			t_line = lnx_pango_lay_out(t_text, t_font, OXTGAffineTransformMakeIdentity());
			if (t_line != nil)
			{
				lnx_pango_keep_places(t_line, t_places);
				lnx_pango_get_boxes(t_line, t_boxes);
				pango_layout_line_get_extents(t_line, NULL, &t_pbounds);
			}
		}

		t_line = lnx_pango_lay_out(t_text, t_font, t_transform);
		// (A newer Pango, as 1.52 is, knows how much room a line has as soon as it is laid
		// out, and doesn't look again once its letters have other places)
		if (t_line != nil && t_is_stretched)
			lnx_pango_give_places(t_line, t_places);
		else if (t_line != nil)
			pango_layout_line_get_extents(t_line, NULL, &t_pbounds);
		if (t_line != nil && t_is_upright)
			lnx_pango_get_boxes(t_line, t_boxes);

		OXTCStringFree(t_text);
		t_success = t_line != nil;
	}
	
	OXTGIntegerRectangle t_bitmap_bounds;
	OXTGIntegerPoint t_text_origin;
	if (t_success)
	{
		OXTGRectangle t_float_text_bounds;
		t_float_text_bounds = OXTGRectangleFromPangoRectangle(t_pbounds);
		
		// Apply translation to put target location at the origin
		t_transform = OXTGAffineTransformPostTranslate(t_transform, t_location.x, t_location.y);

		OXTGRectangle t_device_text_bounds;
		t_device_text_bounds = OXTGRectangleApplyAffineTransform(t_float_text_bounds, t_transform);
		
		OXTGRectangle t_device_clip;
		t_device_clip = OXTGContextGetDeviceClipBounds(self);
		t_device_clip . origin . x -= t_part . x;
		t_device_clip . origin . y -= t_part . y;

		t_bitmap_bounds = OXTGRectangleGetBounds(OXTGRectangleIntersection(t_device_text_bounds, t_device_clip));
		t_text_origin = OXTGRectangleGetBounds(t_device_text_bounds).origin;
		
		if (t_bitmap_bounds.size.width == 0 || t_bitmap_bounds.size.height == 0)
		{
			if (t_scaled_font != nil)
				pango_font_description_free(t_scaled_font);
			return;
		}
	}
	
	// OXT-Beyond: emoji are drawn in their colors, below. (The map of Pango's
	// fonts has 72 dots to the inch, so a size in points is one in pixels too.)
	lnx_colored_glyphs t_colored_glyphs;
	if (t_success)
	{
		PangoFontDescription *t_font;
		t_font = t_scaled_font != nil ? t_scaled_font : (PangoFontDescription *) p_font . fid;
		t_colored_glyphs . take(t_line, pango_font_description_get_size(t_font) / OXTGFloat(PANGO_SCALE), t_transform, t_bitmap_bounds, t_boxes, t_is_upright);
	}

	void *t_data;
	t_data = nil;
	if (t_success)
		t_success = OXTMemoryNew(t_bitmap_bounds.size.width * t_bitmap_bounds.size.height, t_data);
	
	if (t_success)
	{
		FT_Bitmap t_ftbitmap;
		t_ftbitmap . rows = t_bitmap_bounds.size.height;
		t_ftbitmap . width = t_bitmap_bounds.size.width;
		t_ftbitmap . pitch = t_bitmap_bounds.size.width;
		t_ftbitmap . buffer = (unsigned char*) t_data;
		t_ftbitmap . num_grays = 256;
		t_ftbitmap . pixel_mode = FT_PIXEL_MODE_GRAY;
		t_ftbitmap . palette_mode = 0;
		t_ftbitmap . palette = nil;

		// Apply translation to offset drawing into the bitmap
		// OXT-Beyond: in the numbers of Pango, which have all the digits for it
		PangoMatrix t_ptransform;
		t_ptransform = OXTGAffineTransformToPangoMatrix(t_transform);
		t_ptransform . x0 -= t_bitmap_bounds.origin.x;
		t_ptransform . y0 -= t_bitmap_bounds.origin.y;
		pango_context_set_matrix(s_pango, &t_ptransform);
		
		pango_ft2_render_layout_line(&t_ftbitmap, t_line, 0, 0);

		// OXT-Beyond: and what Pango can't draw
		t_colored_glyphs . draw_outlines(t_data, t_bitmap_bounds);

        // The paint containing the fill settings
        SkPaint t_paint;
        if (OXTGContextSetupFill(self, t_paint))
        {
            // OXT-Beyond: a pattern or a gradient starts where the bitmap does, so
            // text that was drawn again in part had another part of it. It starts
            // where all of the text does.
            if (t_paint.getShader() != nullptr &&
                (t_text_origin.x != t_bitmap_bounds.origin.x || t_text_origin.y != t_bitmap_bounds.origin.y))
            {
                t_paint.setShader(t_paint.getShader()->makeWithLocalMatrix(
                                SkMatrix::MakeTrans(SkScalar(t_text_origin.x) - t_bitmap_bounds.origin.x,
                                                    SkScalar(t_text_origin.y) - t_bitmap_bounds.origin.y)));
            }

            SkImageInfo t_info = SkImageInfo::MakeA8(t_bitmap_bounds.size.width, t_bitmap_bounds.size.height);
            
            SkBitmap t_bitmap;
            t_bitmap.setInfo(t_info);
            t_bitmap.setPixels(t_data);

            SkAutoCanvasRestore t_restore(self->layer->canvas, true);
            self->layer->canvas->resetMatrix();
            self->layer->canvas->translate(t_part.x, t_part.y);

            self->layer->canvas->drawBitmap(t_bitmap,
                            t_bitmap_bounds.origin.x,
                            t_bitmap_bounds.origin.y,
                            &t_paint);

            // OXT-Beyond: like letters, emoji end where the text does
            if (!t_colored_glyphs.empty())
            {
                self->layer->canvas->clipRect(SkRect::MakeXYWH(t_bitmap_bounds.origin.x, t_bitmap_bounds.origin.y,
                                t_bitmap_bounds.size.width, t_bitmap_bounds.size.height));
                t_colored_glyphs.draw(self->layer->canvas, t_paint);
            }
        }
        else
        {
            self->is_valid = false;
        }
	}
    
	OXTMemoryDelete(t_data);
	// The layout keeps a copy of its font description, so ours can go.
	if (t_scaled_font != nil)
		pango_font_description_free(t_scaled_font);
	self -> is_valid = t_success;
}

OXTGFloat __OXTGContextMeasurePlatformText(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform)
{	
	// MW-2013-12-19: [[ Bug 11559 ]] Do nothing if no text support.
	if (!s_has_text_support)
		return 0.0;
	
	lnx_pango_follow_font_config();

	bool t_success;
	t_success = true;
	
	char *t_text;
	t_text = nil;
	if (t_success)
		t_success = OXTCStringFromUnicodeSubstring(p_text, p_length / 2, t_text);
	
	OXTGFloat t_width;
	t_width = 0.0;
	if (t_success)
	{
		// OXT-Beyond: from the OpenXTalk Lite 7 engine.
		lnx_pango_reset_matrix();

		// OXT-Beyond: [[ HiDPI ]] Text that is drawn scaled (a HiDPI
		// window's backing scale, or a stack's scaleFactor) is measured at
		// the size it is drawn, and the width given back in logical units,
		// as the transform's contract asks (MM-2014-04-16: [[ Bug 11964 ]]).
		// At a scale of 1 it is measured as it always was.
		PangoFontDescription *t_scaled_font;
		OXTGFloat t_scale;
		t_scale = 1;
		t_scaled_font = lnx_pango_copy_scaled_font(p_font, p_transform, t_scale);

		pango_layout_set_text(s_layout, t_text, -1);
		pango_layout_set_font_description(s_layout, t_scaled_font != nil ? t_scaled_font : (PangoFontDescription *) p_font . fid);
		
		PangoRectangle t_bounds;
		if (t_scaled_font != nil)
		{
			pango_layout_get_extents(s_layout, NULL, &t_bounds);
			t_width = t_bounds . width / (OXTGFloat(PANGO_SCALE) * t_scale);
			pango_font_description_free(t_scaled_font);
		}
		else
		{
			pango_layout_get_pixel_extents(s_layout, NULL, &t_bounds);
			t_width = t_bounds . width;
		}
	}
	
	OXTCStringFree(t_text);

	return t_width;
}

bool OXTGContextMeasurePlatformTextImageBounds(OXTGContextRef self, const unichar_t *p_text, uindex_t p_length, const OXTGFont &p_font, const OXTGAffineTransform &p_transform, OXTGRectangle &r_bounds)
{
	// MW-2013-12-19: [[ Bug 11559 ]] Do nothing if no text support.
	if (!s_has_text_support)
		return false;
	
	bool t_success;
	t_success = true;
	
	// OXT-Beyond: use the objects made at startup, as drawing and measuring
	// do. This made a new font map, context and layout on every call and
	// never freed the old ones. A new context had no transform, so reset it.
	if (t_success)
		t_success = s_layout != NULL;

	if (t_success)
	{
		lnx_pango_follow_font_config();
		lnx_pango_reset_matrix();
	}
	
	char *t_text;
	t_text = nil;
	if (t_success)
		t_success = OXTCStringFromUnicodeSubstring(p_text, p_length / 2, t_text);
	
	// Get extents of first line in order to get correct offset to baseline
	PangoLayoutLine *t_line;
	if (t_success)
	{
		pango_layout_set_text(s_layout, t_text, -1);
		pango_layout_set_font_description(s_layout, (PangoFontDescription *) p_font . fid);
		
		extern PangoLayoutLine *(*pango_layout_get_line_readonly_ptr)(PangoLayout *, int);
		if (pango_layout_get_line_readonly_ptr != nil)
			t_line = pango_layout_get_line_readonly_ptr(s_layout, 0);
		else
			t_line = pango_layout_get_line(s_layout, 0);
		t_success = t_line != nil;
	}
	
	if (t_success)
	{
		PangoRectangle t_layout_bounds, t_image_bounds;
		pango_layout_line_get_extents(t_line, &t_image_bounds, &t_layout_bounds);
		
		r_bounds = OXTGRectangleFromPangoRectangle(t_image_bounds);
	}
	
	OXTCStringFree(t_text);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
