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

// What is drawn into the window of a stack on Linux

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "dispatch.h"
#include "stack.h"
#include "stack-surface.h"
#include "card.h"
#include "group.h"
#include "image.h"
#include "field.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "handler.h"
#include "mcerror.h"
#include "param.h"
#include "util.h"
#include "debug.h"
#include "mode.h"
#include "player.h"
#include "globals.h"
#include "startup.h"
#include "region.h"
#include "redraw.h"

#include "lnxdc.h"
#include "graphicscontext.h"

#include "resolution.h"
#include "stacktile.h"
#include "graphics.h"
#include "graphics_util.h"

#include "license.h"
#include "osspec.h"
#include "revbuild.h"

////////////////////////////////////////////////////////////////////////////////

MCStack *MCStack::findstackd(Window w)
{
	if (w == DNULL)
		return NULL;
	
	if (w == window)
		return this;
	if (substacks != NULL)
	{
		MCStack *tptr = substacks;
		do
		{
			if (w == tptr->window)
				return tptr;
			tptr = (MCStack *)tptr->next();
		}
		while (tptr != substacks);
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////

void MCStack::start_externals()
{
    loadexternals();
}

void MCStack::stop_externals()
{
    destroywindowshape();
    unloadexternals();
}
 
void MCStack::applyscroll(void)
{
}

void MCStack::clearscroll(void)
{
}

////////////////////////////////////////////////////////////////////////////////

static inline MCRectangle MCGRectangleToMCRectangle(const MCGRectangle &p_rect)
{
	return MCU_make_rect(p_rect.origin.x, p_rect.origin.y, p_rect.size.width, p_rect.size.height);
}

////////////////////////////////////////////////////////////////////////////////

void MCX11PutImage(GdkDisplay *p_dpy, GdkDrawable* d, GdkRegion* p_clip_region, GdkPixbuf *source, int2 sx, int2 sy,
                          int2 dx, int2 dy, uint2 w, uint2 h)
{
	if (d == nil)
		return;

    // If we use gdk_draw_pixbuf, the pixbuf gets blended with the existing
    // contents of the window - something that we definitely do not want. We
    // need to use Cairo directly to do the drawing to the window surface.
    cairo_t *t_cr = gdk_cairo_create(d);
    cairo_set_operator(t_cr, CAIRO_OPERATOR_SOURCE);
    gdk_cairo_region(t_cr, p_clip_region);
    cairo_clip(t_cr);
    gdk_cairo_set_source_pixbuf(t_cr, source, dx-sx, dy-sy);
    cairo_paint(t_cr);
    cairo_destroy(t_cr);
}

bool MCLinuxMCGRegionToRegion(MCGRegionRef p_region, GdkRegion* &r_region);
void MCLinuxRegionDestroy(GdkRegion* p_region);

//////////

class MCLinuxStackSurface: public MCRasterStackSurface
{
public:
	MCLinuxStackSurface(MCStack *p_stack, MCGRegionRef p_region)
		: MCRasterStackSurface(p_region), m_stack(p_stack), m_region(p_region)
	{
	}

	bool Lock(void) override
	{
		MCGIntegerRectangle t_area = MCGRegionGetBounds(m_region);
		if (m_bitmap != nil || MCGIntegerRectangleIsEmpty(t_area))
			return false;

		m_bitmap = ((MCScreenDC *)MCscreen) -> createimage(32, t_area . size . width, t_area . size . height, false, 0x00);
		if (m_bitmap == nil)
			return false;

		// (what a stack draws is never clear, only its windowShape is)
		SetPixels(gdk_pixbuf_get_pixels(m_bitmap), gdk_pixbuf_get_rowstride(m_bitmap), t_area, kMCGRasterFormat_xRGB);
		return true;
	}

	void Unlock(void) override
	{
		if (m_bitmap == nil)
			return;

		MaskPixels(m_stack -> getwindowshape());

		GdkRegion *t_region = nil;
		/* UNCHECKED */ MCLinuxMCGRegionToRegion(m_region, t_region);

		const MCGIntegerRectangle& t_area = GetArea();
		MCX11PutImage(((MCScreenDC *)MCscreen) -> getDisplay(), m_stack -> getwindow(), t_region, m_bitmap, 0, 0,
			t_area . origin . x, t_area . origin . y, t_area . size . width, t_area . size . height);
		MCLinuxRegionDestroy(t_region);

		TakePixels();
		((MCScreenDC *)MCscreen) -> destroyimage(m_bitmap);
		m_bitmap = nil;
	}

private:
	MCStack *m_stack;
	MCGRegionRef m_region;
	MCBitmap *m_bitmap = nil;
};

// IM-2014-01-29: [[ HiDPI ]] Placeholder method for Linux HiDPI support
// OXT-Beyond: [[ HiDPI ]] The region to redraw is in logical coords: scale it
// to the window's backing buffer (as on Windows, w32stack.cpp).
void MCStack::view_platform_updatewindow(MCRegionRef p_region)
{
	MCGFloat t_surface_scale;
	t_surface_scale = view_getbackingscale();
	if (t_surface_scale == 1.0)
	{
		view_device_updatewindow(p_region);
		return;
	}

	MCGRegionRef t_scaled_region;
	t_scaled_region = nil;
	if (!MCGRegionCopyWithTransform((MCGRegionRef)p_region, MCGAffineTransformMakeScale(t_surface_scale, t_surface_scale), t_scaled_region))
		return;

	view_device_updatewindow((MCRegionRef)t_scaled_region);

	MCGRegionDestroy(t_scaled_region);
}

static bool filter_expose(GdkEvent *p_event, void *p_window)
{
    return p_event->any.window == p_window && (p_event->type == GDK_EXPOSE || p_event->type == GDK_DAMAGE);
}

void MCStack::view_device_updatewindow(MCRegionRef p_region)
{
	MCRegionRef t_update_region;
	t_update_region = nil;

    GdkEvent *t_event;
    while (((MCScreenDC*)MCscreen)->GetFilteredEvent(filter_expose, t_event, window))
    {
        if (t_update_region == nil)
            MCRegionCreate(t_update_region);
        
        MCRegionIncludeRect(t_update_region, MCU_make_rect(t_event->expose.area.x, t_event->expose.area.y, t_event->expose.area.width, t_event->expose.area.height));
    }
    
	if (t_update_region != nil)
		MCRegionAddRegion(t_update_region, p_region);
	else
		t_update_region = p_region;

	onexpose(t_update_region);

	if (t_update_region != p_region)
		MCRegionDestroy(t_update_region);
}

void MCStack::view_platform_updatewindowwithcallback(MCRegionRef p_region, MCStackUpdateCallback p_callback, void *p_context)
{
	MCStackPaintedBy t_painter(this, p_callback, p_context);
	view_platform_updatewindow(p_region);
}

void MCStack::onexpose(MCRegionRef p_region)
{
    MCLinuxStackSurface t_surface(this, (MCGRegionRef)p_region);
    if (t_surface.Lock())
    {
        view_surface_paint(&t_surface, (MCGRegionRef)p_region);
        t_surface.Unlock();
    }
}

////////////////////////////////////////////////////////////////////////////////

bool MCStack::configure_window_buffer()
{
	return true;
}

void MCStack::release_window_buffer()
{
}

////////////////////////////////////////////////////////////////////////////////
