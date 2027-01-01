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

#include "globals.h"
#include "cursors.h"
#include "dispatch.h"
#include "image.h"

#include "lnxdc.h"
#include "util.h"

#include <gtk/gtk.h>

const guint kOXTDefaultCursorSize = 64;

////////////////////////////////////////////////////////////////////////////////

typedef void (*g_object_getPTR) (void *widget, const gchar *first_property_name, ...);
extern g_object_getPTR g_object_get_ptr;

////////////////////////////////////////////////////////////////////////////////

// The <id> field holds the PI_* index of the required cursor. The handle is
// the XCursor that we want to use. If <handle> is nil, then it means this
// cursor has yet to be resolved (will be nil initially for all 'standard'
// cursors).
struct OXTCursor
{
	Pixmap_ids id;
	GdkCursor *handle;
};

static OXTCursorRef create_cursor(Pixmap_ids p_id, GdkCursor *p_cursor)
{
	OXTCursorRef t_cursor;
	t_cursor = new (nothrow) OXTCursor;
	OXTMust(t_cursor != nil);
	t_cursor -> id = p_id;
	t_cursor -> handle = p_cursor;
	return t_cursor;
}

////////////////////////////////////////////////////////////////////////////////

static GdkCursorType cursorlist[PI_NCURSORS] =
    {
        GDK_BLANK_CURSOR, GDK_LEFT_PTR, GDK_X_CURSOR, GDK_SPRAYCAN, GDK_X_CURSOR, GDK_COFFEE_MUG,
        GDK_CLOCK, GDK_CROSS, GDK_HAND1, GDK_XTERM, GDK_HAND2, GDK_PENCIL, GDK_GUMBY,
        GDK_CROSSHAIR, GDK_WATCH, GDK_QUESTION_ARROW
    };

////////////////////////////////////////////////////////////////////////////////

static GdkCursor* fetch_standard_cursor(GdkDisplay *dpy, GdkCursorType index)
{
	return gdk_cursor_new_for_display(dpy, index);
}

// OXT-Beyond: how far the cursor reaches below its hot spot, so that a
// tooltip opens clear of it (tooltip-placement.h). X cursor themes draw the
// arrow at the top left of a square of the desktop's cursor size (24 pixels
// unless XCURSOR_SIZE or Xft.cursorSize says otherwise, 48 on most HiDPI
// desktops), so the whole size is taken, as GTK's own tooltips take it. The
// size is in screen pixels, the result in logical ones.
int32_t OXTScreenDC::getcursorextentbelowhotspot(void)
{
	if (dpy == nil)
		return 0;

	guint t_size;
	t_size = gdk_display_get_default_cursor_size(dpy);
	if (t_size == 0)
		return 0;

	OXTRectangle t_rect;
	OXTU_set_rect(t_rect, 0, 0, 1, (int32_t)t_size);
	return screentologicalrect(t_rect) . height;
}

void OXTScreenDC::resetcursors()
{
	// MW-2010-09-10: Make sure no stacks reference one of the standard cursors
	OXTdispatcher -> clearcursors();

	// Query cursor properties
	OXTCursorSupport t_support;

	// X11 natively supports bicolor (not necessary monochrome!) cursors...
	// Although this is breaking at the moment so we will force b&w...
	t_support . black_and_white = true;

	// Colour and alpha support can be queried from GDK
	t_support . color = gdk_display_supports_cursor_color(dpy);
	t_support . alpha = gdk_display_supports_cursor_alpha(dpy);

	// Get the maximum cursor size
	guint width, height;
	gdk_display_get_maximal_cursor_size(dpy, &width, &height);
	if (0 == width || 0 == height)
		t_support . largest = kOXTDefaultCursorSize;
	else
		t_support . largest = OXTU_max(width, height);

	OXTCursorsSetSupport(t_support);
	
    // TODO: do we need to do this?
	/*if (hasfeature(PLATFORM_FEATURE_NATIVE_THEMES))
	{
		GtkSettings *t_settings;
		t_settings = gtk_settings_get_default();
		
		gchar *theme;
		gint size;
		theme = nil;
		size = 0;
  
		if (t_settings != nil)
			g_object_get_ptr(t_settings, 
				"gtk-cursor-theme-name", &theme,
				"gtk-cursor-theme-size", &size,
				NULL);

		if (theme != nil)
			XcursorSetTheme(dpy, theme);
		if (size > 0)
			XcursorSetDefaultSize(dpy, size);
		
		g_free(theme);
	}*/

	uint2 i;
	OXTImage *im;
	for (i = 0 ; i < PI_NCURSORS ; i++)
	{
		OXTCursorsSetStandard(i, nil);

        OXTCursorRef t_cursor = nil;
        if ((im = (OXTImage *)OXTdispatcher->getobjid(CT_IMAGE, i)) != NULL)
            t_cursor = im->createcursor();
        else if (i < PI_BUSY1)
            t_cursor = create_cursor((Pixmap_ids)i, fetch_standard_cursor(dpy, cursorlist[i]));
        else if (i >= PI_BUSY1 && i <= PI_BUSY8)
            t_cursor = create_cursor(PI_BUSY, fetch_standard_cursor(dpy, cursorlist[PI_BUSY]));
        OXTCursorsSetStandard(i, t_cursor);
	}
}

void OXTScreenDC::setcursor(Window w, OXTCursorRef c)
{
	if (c == nil)
		c = OXTCursorsGetStandard(PI_NONE);

	if (c != nil)
	{
		if (c -> handle != nil)
            gdk_window_set_cursor(w, c->handle);
        
		gdk_display_flush(dpy);
	}
}

OXTCursorRef OXTScreenDC::createcursor(OXTImageBitmap *p_image, int2 p_xhot, int2 p_yhot)
{
	if (p_image == nil)
        return nil;
	
	// OXT-Beyond: [[ HiDPI ]] An X cursor is in the screen's pixels, so on a
	// desktop at 200% a cursor made from an image (the IDE's pointing hand and
	// grab hand, any image a script sets the cursor to) came out at half the
	// size of the desktop's own cursors, which the cursor theme draws at the
	// desktop's size. Such an image is now scaled by the stacks' scale, as
	// far as the largest cursor the display allows, its hot spot with it.
	// Nearest-neighbour, as an image larger than that size is scaled down
	// (OXTImage::createcursor), so its pixels stay sharp. At a scale of 1 the
	// image is used as it is, as before.
	OXTImageBitmap *t_scaled = nil;
	OXTGFloat t_scale;
	t_scale = OXTLinuxGetLogicalToScreenScale();
	if (t_scale > 1.0 && p_image->width > 0 && p_image->height > 0)
	{
		uint32_t t_largest_side;
		t_largest_side = OXTMax(p_image->width, p_image->height);
		int32_t t_largest;
		t_largest = OXTCursorsGetSupport() . largest;
		if (t_largest_side * t_scale > t_largest)
			t_scale = t_largest / (OXTGFloat)t_largest_side;
		
		if (t_scale > 1.0)
		{
			uindex_t t_width, t_height;
			t_width = (uindex_t)(p_image->width * t_scale);
			t_height = (uindex_t)(p_image->height * t_scale);
			if (OXTImageScaleBitmap(p_image, t_width, t_height, INTERPOLATION_NEAREST, t_scaled))
			{
				p_image = t_scaled;
				p_xhot = (int2)(p_xhot * t_scale);
				p_yhot = (int2)(p_yhot * t_scale);
			}
			else
				t_scaled = nil;
		}
	}
		
	// Create a pixbuf from the image data
    GdkPixbuf *t_cursor_pixbuf;
    t_cursor_pixbuf = gdk_pixbuf_new_from_data((const guchar*)p_image->data, GDK_COLORSPACE_RGB, true, 8, p_image->width, p_image->height, p_image->stride, NULL, NULL);
    
    // Turn the pixbuf into a cursor. If GDK cannot create an RGBA cursor, it will
    // instead use a monochrome approximation of it.
    GdkCursor *t_cursor;
    t_cursor = gdk_cursor_new_from_pixbuf(dpy, t_cursor_pixbuf, p_xhot, p_yhot);
    
    // We don't need the pixmap any more
    g_object_unref(t_cursor_pixbuf);
    
    // Nor the scaled image (GDK has copied the pixels into the cursor)
    if (t_scaled != nil)
        OXTImageFreeBitmap(t_scaled);
    
	return create_cursor(PI_NONE, t_cursor);
}

void OXTScreenDC::freecursor(OXTCursorRef c)
{
	if (c == nil)
		return;

	if (c -> handle != nil)
		gdk_cursor_unref(c->handle);

	delete c;
}
