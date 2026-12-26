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

extern void surface_merge_with_alpha(void *p_pixels, uint4 p_pixel_stride, void *p_alpha, uint4 p_alpha_stride, uint4 p_width, uint4 p_height);

////////////////////////////////////////////////////////////////////////////////

static MCStackUpdateCallback s_update_callback = nil;
static void *s_update_context = nil;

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

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to use the new stack surface API.
class MCLinuxStackSurface: public MCStackSurface
{
	MCStack *m_stack;
	MCGRegionRef m_region;
	
	MCBitmap *m_bitmap;
	MCGIntegerRectangle m_area;
    MCGRaster m_raster;
    
public:
	MCLinuxStackSurface(MCStack *p_stack, MCGRegionRef p_region)
	{
		m_stack = p_stack;
		m_region = p_region;
		m_bitmap = nil;
    }

	bool Lock(void)
	{
		if (m_bitmap != nil)
			return false;
			
		MCGIntegerRectangle t_actual_area;
		t_actual_area = MCGRegionGetBounds(m_region);
		if (MCGIntegerRectangleIsEmpty(t_actual_area))
			return false;

        //fprintf(stderr, "MCLinuxStackSurface::lock(): %d,%d,%d,%d\n", t_actual_area.x, t_actual_area.y, t_actual_area.width, t_actual_area.height);
        
		bool t_success = true;

		if (t_success)
			t_success = nil != (m_bitmap = ((MCScreenDC*)MCscreen)->createimage(32, t_actual_area.size.width, t_actual_area.size.height, false, 0x00));

		if (t_success)
		{
			m_raster . format = kMCGRasterFormat_ARGB;
			m_raster . width = t_actual_area.size.width;
			m_raster . height = t_actual_area.size.height;
			m_raster . stride = gdk_pixbuf_get_rowstride(m_bitmap);
			m_raster . pixels = gdk_pixbuf_get_pixels(m_bitmap);
			m_area = t_actual_area;

			return true;
		}

		if (m_bitmap != nil)
			((MCScreenDC*)MCscreen)->destroyimage(m_bitmap);
		m_bitmap = nil;

		return false;
	}
	
	void Unlock(void)
	{
		Unlock(true);
	}

	void Unlock(bool p_update)
	{
		if (m_bitmap == nil)
			return;

		if (p_update)
		{
			MCWindowShape *t_mask;
			t_mask = m_stack -> getwindowshape();
			if (t_mask != nil && !t_mask -> is_sharp)
			{
				// OXT-Beyond: what is right of and below the shape's
				// picture is clear. The bitmap holds m_area only, so the
				// picture's edges are counted from there: they were
				// counted from the window's corner, and another window
				// moving over a stack larger than its windowShape wrote
				// past the end of the bitmap and ended the program.
				if (m_area.origin.x + (int32_t) m_area.size.width > (int32_t) t_mask->width)
					MCGRasterClearRect(m_raster, MCGIntegerRectangleMakeLTRB(t_mask->width - m_area.origin.x, 0, m_area.size.width, m_area.size.height));
				if (m_area.origin.y + (int32_t) m_area.size.height > (int32_t) t_mask->height)
					MCGRasterClearRect(m_raster, MCGIntegerRectangleMakeLTRB(0, t_mask->height - m_area.origin.y, m_area.size.width, m_area.size.height));
					
				uint32_t t_width = 0;
				uint32_t t_height = 0;
				if (t_mask->width > m_area.origin.x)
					t_width = MCMin((uint32_t)(t_mask->width - m_area.origin.x), m_area.size.width);
				if (t_mask->height > m_area.origin.y)
					t_height = MCMin((uint32_t)(t_mask->height - m_area.origin.y), m_area.size.height);
					
				void *t_src_ptr;
				t_src_ptr = t_mask -> data + m_area.origin.y * t_mask -> stride + m_area.origin.x;
				surface_merge_with_alpha(m_raster.pixels, m_raster.stride, t_src_ptr, t_mask -> stride, t_width, t_height);
			}

			GdkRegion* t_region;
			t_region = nil;
			
			/* UNCHECKED */ MCLinuxMCGRegionToRegion(m_region, t_region);
			
			MCX11PutImage(((MCScreenDC*)MCscreen)->getDisplay(), m_stack->getwindow(), t_region, m_bitmap, 0, 0, m_area.origin.x, m_area.origin.y, m_area.size.width, m_area.size.height);
			
			MCLinuxRegionDestroy(t_region);
		}

		((MCScreenDC*)MCscreen)->destroyimage(m_bitmap);
		m_bitmap = nil;
	}
	
	bool LockGraphics(MCGIntegerRectangle p_area, MCGContextRef& r_context, MCGRaster &r_raster)
	{
		MCGRaster t_raster;
		MCGIntegerRectangle t_locked_area;
		if (LockPixels(p_area, t_raster, t_locked_area))
		{
            MCGContextRef t_context;
			if (MCGContextCreateWithRaster(t_raster, t_context))
			{
				// Set origin
				MCGContextTranslateCTM(t_context, -t_locked_area . origin.x, -t_locked_area . origin.y);

				// Set clipping rect
                MCGContextClipToRegion(t_context, m_region);
				MCGContextClipToRect(t_context, MCGIntegerRectangleToMCGRectangle(t_locked_area));
				
				r_context = t_context;
                r_raster = t_raster;
				
				return true;
			}
			
			UnlockPixels(t_locked_area, t_raster);
		}
		
		return false;
	}

	void UnlockGraphics(MCGIntegerRectangle p_area, MCGContextRef p_context, MCGRaster &p_raster)
	{
		if (p_context == nil)
			return;
		
		MCGContextRelease(p_context);
		UnlockPixels(p_area, p_raster);
	}

	bool LockPixels(MCGIntegerRectangle p_area, MCGRaster &r_raster, MCGIntegerRectangle &r_locked_area)
	{
		if (m_bitmap == nil)
			return false;

        MCGIntegerRectangle t_bounds;
        t_bounds = MCGRegionGetBounds(m_region);
        
        MCGIntegerRectangle t_actual_area;
        t_actual_area = MCGIntegerRectangleIntersection(p_area, MCGRegionGetBounds(m_region));
        
        if (MCGIntegerRectangleIsEmpty(t_actual_area))
            return false;
        
        uint8_t *t_bits;
        t_bits = (uint8_t*) m_raster . pixels + (t_actual_area . origin . y - t_bounds . origin . y) * m_raster.stride + (t_actual_area . origin . x - t_bounds . origin . x) * sizeof(uint32_t);
        r_raster . width = t_actual_area . size . width ;
        r_raster . height = t_actual_area . size . height;
        r_raster . stride = m_raster . stride;
        r_raster . format = kMCGRasterFormat_xRGB;
        r_raster . pixels = t_bits;

		r_locked_area = t_actual_area;

        return true;
	}

	void UnlockPixels(MCGIntegerRectangle p_area, MCGRaster &p_raster)
	{

	}
	
	bool LockTarget(MCStackSurfaceTargetType p_type, void*& r_context)
	{
		return false;
	}
	
	void UnlockTarget(void)
	{
	}

	bool Composite(MCGRectangle p_dst_rect, MCGImageRef p_src, MCGRectangle p_src_rect, MCGFloat p_alpha, MCGBlendMode p_blend)
	{
		bool t_success = true;

        MCGIntegerRectangle t_bounds;
        MCGContextRef t_context = nil;
        MCGRaster t_raster;
		if (t_success)
        {
            t_bounds = MCGRectangleGetBounds(p_dst_rect);
            t_success = LockGraphics(t_bounds, t_context, t_raster);
        }
		
		if (t_success)
		{
            // MW-2013-11-08: [[ Bug ]] Make sure we set the blend/alpha on the context.
			MCGContextSetBlendMode(t_context, p_blend);
			MCGContextSetOpacity(t_context, p_alpha);

            // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
			MCGContextDrawRectOfImage(t_context, p_src, p_src_rect, p_dst_rect, kMCGImageFilterNone);
		}
		
		UnlockGraphics(t_bounds, t_context, t_raster);
        
		return t_success;
	}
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
	s_update_callback = p_callback;
	s_update_context = p_context;
	view_platform_updatewindow(p_region);
	s_update_callback = nil;
	s_update_context = nil;
}

void MCStack::onexpose(MCRegionRef p_region)
{
    MCLinuxStackSurface t_surface(this, (MCGRegionRef)p_region);
    if (t_surface.Lock())
    {
        if (s_update_callback == nil)
            view_surface_redrawwindow(&t_surface, (MCGRegionRef)p_region);
        else
            s_update_callback(&t_surface, p_region, s_update_context);
        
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
