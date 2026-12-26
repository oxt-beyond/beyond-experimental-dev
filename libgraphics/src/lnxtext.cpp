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

extern void MCCStringFree(char *p_string);
extern bool MCCStringFromUnicodeSubstring(const unichar_t *p_chars, uint32_t p_char_count, char*& r_string);

////////////////////////////////////////////////////////////////////////////////

static inline MCGRectangle MCGRectangleFromPangoRectangle(const PangoRectangle &p_rect)
{
	return MCGRectangleMake(p_rect.x / (MCGFloat)PANGO_SCALE, p_rect.y / (MCGFloat)PANGO_SCALE, p_rect.width / (MCGFloat)PANGO_SCALE, p_rect.height / (MCGFloat)PANGO_SCALE);
}

static inline PangoMatrix MCGAffineTransformToPangoMatrix(const MCGAffineTransform &p_transform)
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
	t_identity = MCGAffineTransformToPangoMatrix(MCGAffineTransformMakeIdentity());
	pango_context_set_matrix(s_pango, &t_identity);
}

// OXT-Beyond: the fonts a script loads ("start using font file") are in a
// new fontconfig configuration that the engine makes current (lnxdc.cpp,
// MCLinuxFontConfigLoad). Pango's font map takes the configuration current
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

// OXT-Beyond: [[ HiDPI ]] For a transform that scales uniformly, without
// rotation or skew, and not by 1: a copy of the font at the scaled size (the
// caller frees it) and the scale. Else nil, and the text takes the old path.
// Drawing and measuring both use it, so text is measured at the size it is
// drawn: Pango rounds each glyph's advance to a whole pixel, so the font at
// twice the size is not twice as wide, and a width measured at the unscaled
// size put the caret and the next run of text up to a point per character
// away from the glyphs drawn at the scaled size.
static PangoFontDescription *lnx_pango_copy_scaled_font(const MCGFont &p_font, const MCGAffineTransform &p_transform, MCGFloat &r_scale)
{
	if (p_transform . b != 0 || p_transform . c != 0 ||
		p_transform . a != p_transform . d || p_transform . a <= 0 || p_transform . a == 1)
		return nil;

	PangoFontDescription *t_scaled_font;
	t_scaled_font = pango_font_description_copy((PangoFontDescription *) p_font . fid);
	if (t_scaled_font == nil)
		return nil;

	r_scale = p_transform . a;
	if (pango_font_description_get_size_is_absolute(t_scaled_font))
		pango_font_description_set_absolute_size(t_scaled_font, pango_font_description_get_size(t_scaled_font) * r_scale);
	else
		pango_font_description_set_size(t_scaled_font, gint(pango_font_description_get_size(t_scaled_font) * r_scale + 0.5));

	return t_scaled_font;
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
};

// The pictures drawn last. The next time that a field is drawn it needs the same
// ones again, and to make one takes a fifth of a millisecond.
struct lnx_kept_picture
{
	uintptr_t face = 0;
	FT_UInt glyph = 0;
	MCGAffineTransform transform;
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

// The same as p_transform puts it on the device.
static bool lnx_transform_glyph_picture(const lnx_glyph_picture& p_picture, const MCGAffineTransform& p_transform, lnx_glyph_picture& r_picture)
{
	SkMatrix t_matrix;
	MCGAffineTransformToSkMatrix(p_transform, t_matrix);

	SkRect t_bounds;
	t_matrix . mapRect(&t_bounds, SkRect::MakeXYWH(p_picture . left, p_picture . top, p_picture . pixels . width(), p_picture . pixels . height()));
	SkIRect t_pixels;
	t_bounds . roundOut(&t_pixels);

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
static bool lnx_paint_glyph_picture(PangoFcFont *p_font, FT_Face p_face, FT_UInt p_glyph, const MCGAffineTransform& p_transform, lnx_glyph_picture& r_picture)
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
			SkRect::MakeXYWH(t_extents . x_bearing, t_extents . y_bearing, t_extents . width, t_extents . height) . roundOut(&t_bounds);
			t_success = cairo_status(t_cairo) == CAIRO_STATUS_SUCCESS && !t_bounds . isEmpty();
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
static bool lnx_get_glyph_picture(PangoFcFont *p_font, FT_Face p_face, FT_UInt p_glyph, MCGFloat p_size, const MCGAffineTransform& p_transform, lnx_glyph_picture& r_picture)
{
	MCGAffineTransform t_transform;
	t_transform = MCGAffineTransformMake(p_transform . a * p_size, p_transform . b * p_size, p_transform . c * p_size, p_transform . d * p_size, 0, 0);

	if (s_kept_pictures == NULL)
		s_kept_pictures = new (nothrow) lnx_kept_picture[kLnxKeptPictures];

	uintptr_t t_face;
	t_face = lnx_face_number(p_face);

	lnx_kept_picture *t_kept;
	t_kept = NULL;
	if (t_face != 0 && s_kept_pictures != NULL)
		t_kept = &s_kept_pictures[(t_face * 61 + p_glyph) % kLnxKeptPictures];

	if (t_kept != NULL && t_kept -> face == t_face && t_kept -> glyph == p_glyph &&
		MCGAffineTransformIsEqual(t_kept -> transform, t_transform))
	{
		r_picture = t_kept -> picture;
		return !r_picture . pixels . isNull();
	}

	lnx_glyph_picture t_picture;
	bool t_has_picture;
	t_has_picture = lnx_load_glyph_picture(p_face, p_glyph, t_picture);
	if (!t_has_picture)
		t_has_picture = lnx_paint_glyph_picture(p_font, p_face, p_glyph, t_transform, t_picture);
	// (A picture is as the font has it. Outlines are drawn as large as the text is,
	// and turned as it is)
	else if (!FT_IS_SCALABLE(p_face) && p_face -> size -> metrics . y_ppem != 0)
	{
		lnx_glyph_picture t_loaded;
		t_loaded = t_picture;
		MCGFloat t_scale;
		t_scale = 1.0f / p_face -> size -> metrics . y_ppem;
		t_has_picture = lnx_transform_glyph_picture(t_loaded, MCGAffineTransformPreScale(t_transform, t_scale, t_scale), t_picture);
	}

	if (!t_has_picture)
		t_picture = lnx_glyph_picture();

	if (t_kept != NULL && t_picture . pixels . width() <= kLnxKeptPictureSize && t_picture . pixels . height() <= kLnxKeptPictureSize)
	{
		t_kept -> face = t_face;
		t_kept -> glyph = p_glyph;
		t_kept -> transform = t_transform;
		t_kept -> picture = t_picture;
	}

	r_picture = t_picture;

	return t_has_picture;
}

// The glyphs of a line that have colors of their own, and where they are on the
// device. While one of these is there, the line has them no longer.
class lnx_colored_glyphs
{
public:
	~lnx_colored_glyphs(void)
	{
		for (int i = 0; i < m_glyphs . count(); i++)
			m_glyphs[i] . info -> glyph = m_glyphs[i] . glyph;
	}

	bool empty(void) const
	{
		return m_glyphs . empty();
	}

	// p_transform is from the line, whose letters are p_size large, to the device
	void take(PangoLayoutLine *p_line, MCGFloat p_size, const MCGAffineTransform& p_transform)
	{
		int t_x;
		t_x = 0;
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

				MCGPoint t_place;
				t_place = MCGPointMake((t_x + t_info -> geometry . x_offset) / MCGFloat(PANGO_SCALE), t_info -> geometry . y_offset / MCGFloat(PANGO_SCALE));
				t_x += t_info -> geometry . width;

				colored_glyph t_glyph;
				if (t_face == NULL || !FT_HAS_COLOR(t_face) ||
					t_info -> glyph == PANGO_GLYPH_EMPTY || (t_info -> glyph & PANGO_GLYPH_UNKNOWN_FLAG) != 0 ||
					!lnx_get_glyph_picture(t_font, t_face, t_info -> glyph, p_size, p_transform, t_glyph . picture))
					continue;

				// (Pango's renderer has each glyph on a whole pixel too)
				t_place = MCGPointApplyAffineTransform(t_place, p_transform);
				t_glyph . picture . left += int(floorf(t_place . x + 0.5f));
				t_glyph . picture . top += int(floorf(t_place . y + 0.5f));

				t_glyph . info = t_info;
				t_glyph . glyph = t_info -> glyph;
				m_glyphs . push_back(t_glyph);
				t_info -> glyph = PANGO_GLYPH_EMPTY;
			}

			if (t_face != NULL)
				pango_fc_font_unlock_face(t_font);
		}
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

	SkTArray<colored_glyph> m_glyphs;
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

void MCGPlatformInitialize(void)
{
	s_has_text_support = lnx_pango_initialize();
}

void MCGPlatformFinalize(void)
{
	lnx_pango_finalize();
}
////////////////////////////////////////////////////////////////////////////////

void MCGContextDrawPlatformText(MCGContextRef self, const unichar_t *p_text, uindex_t p_length, MCGPoint p_location, const MCGFont &p_font, bool p_rtl)
{
	// TODO: RTL
    
    // MW-2013-12-19: [[ Bug 11559 ]] Do nothing if no text support.
	if (!s_has_text_support)
		return;
	
	if (!MCGContextIsValid(self))
		return;	
	
	lnx_pango_follow_font_config();

	bool t_success;
	t_success = true;

	char *t_text;
	t_text = nil;
	if (t_success)
		t_success = MCCStringFromUnicodeSubstring(p_text, p_length / 2, t_text);
	
	MCGAffineTransform t_transform;
	t_transform = MCGContextGetDeviceTransform(self);

	// OXT-Beyond: [[ HiDPI ]] Pango's FT2 renderer scales the glyphs of a font
	// it loaded for a scaled context matrix a second time, so text drawn at a
	// scale (a HiDPI window's backing scale, or a stack's scaleFactor) came
	// out at twice its size, overlapping and cut off. For a scale without
	// rotation, lay the text out in device pixels instead: the font at the
	// scaled size, and a matrix that only translates. Text drawn at a scale
	// of 1 (or rotated, or skewed) takes the path it always took.
	MCGPoint t_location;
	t_location = p_location;
	PangoFontDescription *t_scaled_font;
	t_scaled_font = nil;
	MCGFloat t_scale;
	t_scale = 1;
	if (t_success)
		t_scaled_font = lnx_pango_copy_scaled_font(p_font, t_transform, t_scale);
	if (t_scaled_font != nil)
	{
		t_transform = MCGAffineTransformMakeTranslation(t_transform . tx, t_transform . ty);
		t_location = MCGPointMake(p_location . x * t_scale, p_location . y * t_scale);
	}

	PangoLayoutLine *t_line;
	t_line = nil;
	if (t_success)
	{
		// The transform needs to be applied before setting the text + font,
		// otherwise the glyph orientation will be incorrectly set from the
		// previous transform.
		PangoMatrix t_ptransform;
		t_ptransform = MCGAffineTransformToPangoMatrix(t_transform);
		pango_context_set_matrix(s_pango, &t_ptransform);

		pango_layout_set_font_description(s_layout, t_scaled_font != nil ? t_scaled_font : (PangoFontDescription *) p_font . fid);
		pango_layout_set_text(s_layout, t_text, -1);
		MCCStringFree(t_text);
		
		extern PangoLayoutLine *(*pango_layout_get_line_readonly_ptr)(PangoLayout *, int);
		if (pango_layout_get_line_readonly_ptr != nil)
			t_line = pango_layout_get_line_readonly_ptr(s_layout, 0);
		else
			t_line = pango_layout_get_line(s_layout, 0);
		t_success = t_line != nil;
	}
	
	MCGIntegerRectangle t_bitmap_bounds;
	if (t_success)
	{
		PangoRectangle t_pbounds;
		pango_layout_line_get_extents(t_line, NULL, &t_pbounds);
		
		MCGRectangle t_float_text_bounds;
		t_float_text_bounds = MCGRectangleFromPangoRectangle(t_pbounds);
		
		// Apply translation to put target location at the origin
		t_transform = MCGAffineTransformPostTranslate(t_transform, t_location.x, t_location.y);

		MCGRectangle t_device_text_bounds;
		t_device_text_bounds = MCGRectangleApplyAffineTransform(t_float_text_bounds, t_transform);
		
		MCGRectangle t_device_clip;
		t_device_clip = MCGContextGetDeviceClipBounds(self);

		t_bitmap_bounds = MCGRectangleGetBounds(MCGRectangleIntersection(t_device_text_bounds, t_device_clip));
		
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
		t_colored_glyphs . take(t_line, pango_font_description_get_size(t_font) / MCGFloat(PANGO_SCALE), t_transform);
	}

	void *t_data;
	t_data = nil;
	if (t_success)
		t_success = MCMemoryNew(t_bitmap_bounds.size.width * t_bitmap_bounds.size.height, t_data);
	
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
		t_transform = MCGAffineTransformPreTranslate(t_transform, -t_bitmap_bounds.origin.x, -t_bitmap_bounds.origin.y);
		
		PangoMatrix t_ptransform;
		t_ptransform = MCGAffineTransformToPangoMatrix(t_transform);
		pango_context_set_matrix(s_pango, &t_ptransform);
		
		pango_ft2_render_layout_line(&t_ftbitmap, t_line, 0, 0);
		
        // The paint containing the fill settings
        SkPaint t_paint;
        if (MCGContextSetupFill(self, t_paint))
        {
            SkImageInfo t_info = SkImageInfo::MakeA8(t_bitmap_bounds.size.width, t_bitmap_bounds.size.height);
            
            SkBitmap t_bitmap;
            t_bitmap.setInfo(t_info);
            t_bitmap.setPixels(t_data);

            SkAutoCanvasRestore t_restore(self->layer->canvas, true);
            self->layer->canvas->resetMatrix();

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
    
	MCMemoryDelete(t_data);
	// The layout keeps a copy of its font description, so ours can go.
	if (t_scaled_font != nil)
		pango_font_description_free(t_scaled_font);
	self -> is_valid = t_success;
}

MCGFloat __MCGContextMeasurePlatformText(MCGContextRef self, const unichar_t *p_text, uindex_t p_length, const MCGFont &p_font, const MCGAffineTransform &p_transform)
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
		t_success = MCCStringFromUnicodeSubstring(p_text, p_length / 2, t_text);
	
	MCGFloat t_width;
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
		MCGFloat t_scale;
		t_scale = 1;
		t_scaled_font = lnx_pango_copy_scaled_font(p_font, p_transform, t_scale);

		pango_layout_set_text(s_layout, t_text, -1);
		pango_layout_set_font_description(s_layout, t_scaled_font != nil ? t_scaled_font : (PangoFontDescription *) p_font . fid);
		
		PangoRectangle t_bounds;
		if (t_scaled_font != nil)
		{
			pango_layout_get_extents(s_layout, NULL, &t_bounds);
			t_width = t_bounds . width / (MCGFloat(PANGO_SCALE) * t_scale);
			pango_font_description_free(t_scaled_font);
		}
		else
		{
			pango_layout_get_pixel_extents(s_layout, NULL, &t_bounds);
			t_width = t_bounds . width;
		}
	}
	
	MCCStringFree(t_text);

	return t_width;
}

bool MCGContextMeasurePlatformTextImageBounds(MCGContextRef self, const unichar_t *p_text, uindex_t p_length, const MCGFont &p_font, const MCGAffineTransform &p_transform, MCGRectangle &r_bounds)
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
		t_success = MCCStringFromUnicodeSubstring(p_text, p_length / 2, t_text);
	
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
		
		r_bounds = MCGRectangleFromPangoRectangle(t_image_bounds);
	}
	
	MCCStringFree(t_text);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
