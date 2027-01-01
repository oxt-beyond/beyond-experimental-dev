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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "lnxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtstring.h"
#include "globals.h"
#include "context.h"

#include "lnxdc.h"
#include "lnxtheme.h"

#include <gtk/gtk.h>

////////////////////////////////////////////////////////////////////////////////

struct OXTThemeObjectUnref
{
	template<typename T> void operator()(T *p_object) const
	{
		g_object_unref(p_object);
	}
};
template<typename T> using OXTThemeObjectRef = std::unique_ptr<T, OXTThemeObjectUnref>;

// The pictures of what the theme has drawn, for when the same is wanted again.
// They last until the theme is unloaded
typedef OXTThemePictures<GdkPixbuf, OXTThemeObjectUnref> OXTThemePixbufs;
static OXTThemePixbufs *s_pictures;

void OXTThemeGtkForgetPictures(void)
{
	delete s_pictures;
	s_pictures = nil;
}

////////////////////////////////////////////////////////////////////////////////

// The theme draws the widget as large as it is, and no more of it than there is place for
static void OXTThemeGtkPaint(const OXTThemeDrawInfo& p_info, OXTThemeDrawable *p_drawable)
{
	// (These are not const for GTK)
	GtkWidgetState t_state;
	t_state = p_info . picture . widget . state;
	GdkRectangle t_rect = { 0, 0, p_info . picture . width, p_info . picture . height };
	GdkRectangle t_clip = { 0, 0, p_info . rect . width, p_info . rect . height };
	moz_gtk_widget_paint(p_info . picture . widget . type, p_drawable, &t_rect, &t_clip, &t_state, p_info . picture . widget . flags);
}

#ifdef _LINUX_GTK3
// GTK 3 draws with an alpha channel of its own, so once is enough
static OXTThemePixbufs::PictureRef OXTThemeGtkMakePicture(const OXTThemeDrawInfo& p_info)
{
	int t_w = p_info . picture . width;
	int t_h = p_info . picture . height;

	cairo_surface_t *t_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, t_w, t_h);
	cairo_t *t_cr = cairo_create(t_surface);
	OXTThemeGtkPaint(p_info, t_cr);
	cairo_destroy(t_cr);
	cairo_surface_flush(t_surface);

	OXTThemePixbufs::PictureRef t_pixbuf;
	const uint8_t *t_src = cairo_image_surface_get_data(t_surface);
	if (t_src != NULL)
		t_pixbuf . reset(gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, t_w, t_h));
	if (t_pixbuf != nil)
	{
		// Both are premultiplied, as the GTK 2 build's are: a cairo pixel is
		// a 32-bit ARGB number, and a pixbuf's is the bytes R, G, B, A
		int t_src_stride = cairo_image_surface_get_stride(t_surface);
		int t_dst_stride = gdk_pixbuf_get_rowstride(t_pixbuf . get());
		uint8_t *t_dst = gdk_pixbuf_get_pixels(t_pixbuf . get());
		for (int y = 0; y < t_h; y++)
		{
			const uint32_t *t_from = (const uint32_t *)(t_src + y * t_src_stride);
			uint8_t *t_to = t_dst + y * t_dst_stride;
			for (int x = 0; x < t_w; x++, t_to += 4)
			{
				t_to[0] = t_from[x] >> 16;
				t_to[1] = t_from[x] >> 8;
				t_to[2] = t_from[x];
				t_to[3] = t_from[x] >> 24;
			}
		}
	}
	cairo_surface_destroy(t_surface);
	return t_pixbuf;
}
#else
static void fill_gdk_drawable(GdkDrawable *p_drawable, GdkColormap *p_colormap, guint16 p_grey, int p_width, int p_height)
{
	OXTThemeObjectRef<GdkGC> t_gc(gdk_gc_new(p_drawable));
	gdk_gc_set_colormap(t_gc . get(), p_colormap);

	GdkColor t_color;
	t_color . red = t_color . green = t_color . blue = p_grey;
	gdk_gc_set_rgb_fg_color(t_gc . get(), &t_color);
	gdk_draw_rectangle(p_drawable, t_gc . get(), TRUE, 0, 0, p_width, p_height);
}

// What the theme draws on black and what it draws on white differ where it lets through what is
// below it:
//
//   Dc' = Sc.Sa + (1 - Sa) * Dc
//
//   on black (Dc == 0):    Dc'b = Sc.Sa
//   on white (Dc == 1.0):  Dc'w = Sc.Sa + (1 - Sa)
//
//   so                     Sa = 1 - (Dc'w - Dc'b)   and   Sc.Sa = Dc'b
//
// The one on black has the colours as they are wanted, and lacks only its alpha channel.
static void set_alpha_from_pixbufs(GdkPixbuf *x_black, GdkPixbuf *p_white)
{
	int t_width, t_height;
	t_width = gdk_pixbuf_get_width(x_black);
	t_height = gdk_pixbuf_get_height(x_black);
	int t_black_channels, t_white_channels;
	t_black_channels = gdk_pixbuf_get_n_channels(x_black);
	t_white_channels = gdk_pixbuf_get_n_channels(p_white);

	for (int y = 0; y < t_height; y++)
	{
		guchar *t_black = gdk_pixbuf_get_pixels(x_black) + gdk_pixbuf_get_rowstride(x_black) * y;
		const guchar *t_white = gdk_pixbuf_get_pixels(p_white) + gdk_pixbuf_get_rowstride(p_white) * y;
		for (int x = 0; x < t_width; x++, t_black += t_black_channels, t_white += t_white_channels)
			t_black[3] = uint8_t(255 - t_white[0] + t_black[0]);
	}
}

static OXTThemePixbufs::PictureRef OXTThemeGtkMakePicture(const OXTThemeDrawInfo& p_info)
{
	int t_w = p_info . picture . width;
	int t_h = p_info . picture . height;

	// MM-2013-11-06: [[ Bug 11360 ]] Make sure we take into account the screen depth when creating pixmaps.
	uint4 t_screen_depth;
	t_screen_depth = ((OXTScreenDC*) OXTscreen) -> getdepth();

	// We need to attach a colourmap to the Drawables in GDK
	// OXT-Beyond: of a TrueColor visual. The best visual of a depth is
	// DirectColor where the X server has one, as Xvfb and many Xorg servers
	// do at depth 24 beside TrueColor (with a compositor the depth is 32,
	// where it is TrueColor). GDK draws an image with alpha onto a
	// DirectColor pixmap through a dithered colour cube, not XRender, so
	// the images of a pixmap theme came out wrong: Adwaita's field frames
	// and scrollbar troughs red. The widgets the theme draws are on the
	// same kind of visual (setup_widget_prototype, lnxgtkthemedrawing.cpp).
	GdkVisual *t_visual;
	t_visual = gdk_visual_get_best_with_both(t_screen_depth, GDK_VISUAL_TRUE_COLOR);
	if (t_visual == NULL)
		t_visual = gdk_visual_get_best_with_depth(t_screen_depth);
	if (t_visual == NULL)
		return nil;
	OXTThemeObjectRef<GdkColormap> t_colormap(gdk_colormap_new(t_visual, FALSE));

	const guint16 kGreys[] = { 65535, 0 };
	OXTThemeObjectRef<GdkPixmap> t_pixmaps[2];
	for (int i = 0; i < 2; i++)
	{
		t_pixmaps[i] . reset(gdk_pixmap_new(NULL, t_w, t_h, t_screen_depth));
		gdk_drawable_set_colormap(t_pixmaps[i] . get(), t_colormap . get());
		fill_gdk_drawable(t_pixmaps[i] . get(), t_colormap . get(), kGreys[i], t_w, t_h);
		OXTThemeGtkPaint(p_info, t_pixmaps[i] . get());
	}
	gdk_flush();

	// Convert the server-side pixmaps into client-side pixbufs. The black
	// pixbuf will need to have an alpha channel so that we can fill it in.
	OXTThemePixbufs::PictureRef t_pixbufs[2];
	for (int i = 0; i < 2; i++)
	{
		t_pixbufs[i] . reset(gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, t_w, t_h));
		if (t_pixbufs[i] == nil ||
			gdk_pixbuf_get_from_drawable(t_pixbufs[i] . get(), t_pixmaps[i] . get(), NULL, 0, 0, 0, 0, t_w, t_h) == NULL)
			return nil;
	}

	set_alpha_from_pixbufs(t_pixbufs[1] . get(), t_pixbufs[0] . get());
	return std::move(t_pixbufs[1]);
}
#endif

////////////////////////////////////////////////////////////////////////////////

bool OXTThemeDraw(OXTGContextRef p_context, OXTThemeDrawType p_type, OXTThemeDrawInfo *p_info)
{
	if (s_pictures == nil)
	{
		s_pictures = new (nothrow) OXTThemePixbufs;
		OXTMust(s_pictures != nil);
	}

	// (Check boxes and radio buttons are drawn anew each time)
	bool t_keep;
	t_keep = p_info -> picture . widget . type != MOZ_GTK_CHECKBUTTON && p_info -> picture . widget . type != MOZ_GTK_RADIOBUTTON;

	GdkPixbuf *t_picture;
	t_picture = t_keep ? s_pictures -> Find(p_info -> picture) : nil;

	// (One that is not kept is there until it is drawn)
	OXTThemePixbufs::PictureRef t_new_picture;
	if (t_picture == nil)
	{
		t_new_picture = OXTThemeGtkMakePicture(*p_info);
		if (t_new_picture == nil)
			return false;

		t_picture = t_new_picture . get();
		if (t_keep)
			s_pictures -> Keep(p_info -> picture, t_new_picture);
	}

	OXTGRaster t_raster;
	t_raster.width = gdk_pixbuf_get_width(t_picture);
	t_raster.height = gdk_pixbuf_get_height(t_picture);
	t_raster.stride = gdk_pixbuf_get_rowstride(t_picture);
	t_raster.pixels = gdk_pixbuf_get_pixels(t_picture);
	t_raster.format = kOXTGRasterFormat_ARGB;

	OXTGRectangle t_dest;
	t_dest.origin.x = p_info->rect.x;
	t_dest.origin.y = p_info->rect.y;
	t_dest.size.width = p_info->rect.width;
	t_dest.size.height = p_info->rect.height;

	// MM-2013-12-16: [[ Bug 11567 ]] Use bilinear filter when drawing theme elements.
    // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was bilinear).
	OXTGContextDrawPixels(p_context, t_raster, t_dest, kOXTGImageFilterMedium);

	return true;
}

////////////////////////////////////////////////////////////////////////////////
