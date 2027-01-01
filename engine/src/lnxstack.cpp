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
#include "oxterror.h"
#include "param.h"
#include "util.h"
#include "mode.h"
#include "player.h"
#include "globals.h"
#include "startup.h"
#include "region.h"
#include "redraw.h"

#include "lnxdc.h"
#include "lnx-window.h"
#include "graphicscontext.h"

#include "resolution.h"
#include "stacktile.h"
#include "graphics.h"
#include "graphics_util.h"

#include "license.h"
#include "osspec.h"
#include "oxtbuild.h"

////////////////////////////////////////////////////////////////////////////////

void OXTX11PutImage(GdkDisplay *p_dpy, GdkDrawable* d, GdkRegion* p_clip_region, GdkPixbuf *source, int32_t sx, int32_t sy,
                          int32_t dx, int32_t dy, int32_t w, int32_t h)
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

bool OXTLinuxOXTGRegionToRegion(OXTGRegionRef p_region, GdkRegion* &r_region);
void OXTLinuxRegionDestroy(GdkRegion* p_region);

//////////

class OXTLinuxStackSurface: public OXTRasterStackSurface
{
public:
	OXTLinuxStackSurface(OXTStack *p_stack, OXTGRegionRef p_region)
		: OXTRasterStackSurface(p_region), m_stack(p_stack), m_region(p_region)
	{
	}

	bool Lock(void) override
	{
		OXTGIntegerRectangle t_area = OXTGRegionGetBounds(m_region);
		if (m_bitmap != nil || OXTGIntegerRectangleIsEmpty(t_area))
			return false;

		m_bitmap = ((OXTScreenDC *)OXTscreen) -> createimage(32, t_area . size . width, t_area . size . height, false, 0x00);
		if (m_bitmap == nil)
			return false;

		// (what a stack draws is never clear, only its windowShape is)
		SetPixels(gdk_pixbuf_get_pixels(m_bitmap), gdk_pixbuf_get_rowstride(m_bitmap), t_area, kOXTGRasterFormat_xRGB);
		return true;
	}

	void Unlock(void) override
	{
		if (m_bitmap == nil)
			return;

		MaskPixels(m_stack -> getwindowshape());

		GdkRegion *t_region = nil;
		OXTMust(OXTLinuxOXTGRegionToRegion(m_region, t_region));

		const OXTGIntegerRectangle& t_area = GetArea();
		OXTX11PutImage(((OXTScreenDC *)OXTscreen) -> getDisplay(), m_stack -> getwindow(), t_region, m_bitmap, 0, 0,
			t_area . origin . x, t_area . origin . y, t_area . size . width, t_area . size . height);
		OXTLinuxRegionDestroy(t_region);

		TakePixels();
		((OXTScreenDC *)OXTscreen) -> destroyimage(m_bitmap);
		m_bitmap = nil;
	}

private:
	OXTStack *m_stack;
	OXTGRegionRef m_region;
	OXTBitmap *m_bitmap = nil;
};

// IM-2014-01-29: [[ HiDPI ]] Placeholder method for Linux HiDPI support
// OXT-Beyond: [[ HiDPI ]] The region to redraw is in logical coords: scale it
// to the window's backing buffer (as on Windows, w32stack.cpp).
void OXTLinuxStackWindow::Draw(OXTRegionRef p_region)
{
	OXTGFloat t_surface_scale;
	t_surface_scale = m_stack.view_getbackingscale();
	if (t_surface_scale == 1.0)
	{
		DrawOnScreen(p_region);
		return;
	}

	OXTAutoCustomPointer<__OXTGRegion, OXTGRegionDestroy> t_scaled_region;
	if (!OXTGRegionCopyWithTransform((OXTGRegionRef)p_region, OXTGAffineTransformMakeScale(t_surface_scale, t_surface_scale), &t_scaled_region))
		return;

	DrawOnScreen((OXTRegionRef)*t_scaled_region);
}

static bool filter_expose(GdkEvent *p_event, void *p_window)
{
    return p_event->any.window == p_window && (p_event->type == GDK_EXPOSE || p_event->type == GDK_DAMAGE);
}

void OXTLinuxStackWindow::DrawOnScreen(OXTRegionRef p_region)
{
	// What has to be drawn besides p_region, if anything
	OXTAutoCustomPointer<__OXTRegion, OXTRegionDestroy> t_update_region;

    GdkEvent *t_event;
    while (((OXTScreenDC*)OXTscreen)->GetFilteredEvent(filter_expose, t_event, m_handle))
    {
        if (!t_update_region)
            OXTMust(OXTRegionCreate(&t_update_region));
        
        // OXT-Beyond: (a large window has places that an OXTRectangle has no room for)
        const GdkRectangle& t_area = t_event->expose.area;
        OXTGRegionAddRect((OXTGRegionRef)*t_update_region, OXTGIntegerRectangleMake(t_area.x, t_area.y, t_area.width, t_area.height));
    }
    
	if (t_update_region)
	{
		OXTRegionAddRegion(*t_update_region, p_region);
		p_region = *t_update_region;
	}

	Paint(p_region);
}

void OXTLinuxStackWindow::Paint(OXTRegionRef p_region)
{
    OXTLinuxStackSurface t_surface(&m_stack, (OXTGRegionRef)p_region);
    if (t_surface.Lock())
    {
        m_stack.view_surface_paint(&t_surface, (OXTGRegionRef)p_region);
        t_surface.Unlock();
    }
}

////////////////////////////////////////////////////////////////////////////////
