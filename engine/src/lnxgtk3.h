/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// The GDK 2 names that the Linux engine uses and GDK 3 no longer has, for the
// build with GTK 3 (_LINUX_GTK3, set by the gyp variable linux_gtk). With it
// one source builds for both, and the GTK 2 build compiles what it always did.
// Only what GDK 3 does in the same way under another name is here; where the
// two differ, the engine's own code says so with an #ifdef.

#ifndef __MC_LNXGTK3__
#define __MC_LNXGTK3__

#ifdef _LINUX_GTK3

#include <gdk/gdk.h>
#include <cairo.h>

// A GDK 2 drawable was a window or a pixmap. GDK 3 has only windows; what was
// a pixmap is a cairo surface.
typedef GdkWindow GdkDrawable;
typedef cairo_surface_t GdkPixmap;

// Regions are cairo's
typedef cairo_region_t GdkRegion;

static inline GdkRegion *gdk_region_new(void)
{
	return cairo_region_create();
}

static inline void gdk_region_destroy(GdkRegion *p_region)
{
	cairo_region_destroy(p_region);
}

static inline void gdk_region_union_with_rect(GdkRegion *p_region, const GdkRectangle *p_rect)
{
	cairo_region_union_rectangle(p_region, p_rect);
}

// The rectangles are the caller's to g_free, as GDK 2's were
static inline void gdk_region_get_rectangles(GdkRegion *p_region, GdkRectangle **r_rects, gint *r_count)
{
	int t_count = cairo_region_num_rectangles(p_region);
	GdkRectangle *t_rects = (GdkRectangle *)g_malloc((t_count > 0 ? t_count : 1) * sizeof(GdkRectangle));
	for (int i = 0; i < t_count; i++)
		cairo_region_get_rectangle(p_region, i, &t_rects[i]);
	*r_rects = t_rects;
	*r_count = t_count;
}

// The X window of a GDK window
#define gdk_x11_drawable_get_xid gdk_x11_window_get_xid

#endif

#endif
