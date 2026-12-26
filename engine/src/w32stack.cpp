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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "player.h"
#include "image.h"
#include "field.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "mcerror.h"
#include "param.h"
#include "handler.h"
#include "util.h"
#include "mctheme.h"
#include "license.h"
#include "mode.h"
#include "globals.h"
#include "startup.h"
#include "context.h"
#include "region.h"
#include "redraw.h"
#include "tilecache.h"

#include "graphicscontext.h"

#include "w32dc.h"
#include "w32text.h"
#include "w32dnd.h"

#include "resolution.h"

#include "graphics_util.h"
#include "interface-settings.h"

////////////////////////////////////////////////////////////////////////////////

// MW-2011-09-14: [[ Redraw ]] If non-nil, this pixmap is used in the next
//   onpaint update.
// IM-2013-06-19: [[ RefactorGraphics]] replace update pixmap with callback
static MCStackUpdateCallback s_update_callback = nil;
static void *s_update_context = nil;

////////////////////////////////////////////////////////////////////////////////

extern void surface_merge_with_alpha(void *p_pixels, uint4 p_pixel_stride, void *p_alpha, uint4 p_alpha_stride, uint4 p_width, uint4 p_height);

extern void MCWin32RegionDestroy(HRGN p_region);

extern bool MCWin32MCGRegionToHRGN(MCGRegionRef p_region, HRGN &r_region);
extern bool MCWin32HRGNToMCGRegion(HRGN p_region, MCGRegionRef &r_region);

////////////////////////////////////////////////////////////////////////////////

static bool MCWin32GetBitmapSize(HBITMAP p_bitmap, uint32_t &r_width, uint32_t &r_height)
{
	if (p_bitmap == NULL)
		return false;

	BITMAP t_bitmap_struct;
	GetObjectA(p_bitmap, sizeof(BITMAP), &t_bitmap_struct);

	r_width = t_bitmap_struct.bmWidth;
	r_height = MCAbs(t_bitmap_struct.bmHeight);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

MCStack *MCStack::findstackd(Window w)
{
    // IM-2014-07-09: [[ Bug 12225 ]] Use window ID to find stack
    return findstackwindowid(MCscreen->dtouint((Drawable)w));
}

void MCStack::applyscroll(void)
{
}

void MCStack::clearscroll(void)
{
}

void MCStack::start_externals()
{
	loadexternals();

	if (MCStartupHasUI() && window != DNULL)
	{
		droptarget = new (nothrow) CDropTarget;
		droptarget->setstack(this);
		CoLockObjectExternal(droptarget, TRUE, TRUE);
		RegisterDragDrop((HWND)window->handle.window, droptarget);
	}
}

void MCStack::stop_externals()
{
	Boolean oldlock = MClockmessages;
	MClockmessages = True;
    
    MCPlayer::StopPlayers(this);

	if (MCStartupHasUI() && window != DNULL)
	{
		RevokeDragDrop((HWND)window->handle.window);
		CoLockObjectExternal(droptarget, FALSE, TRUE);
		droptarget->setstack(NULL);
		// (It is still at work when it is a handler for something that is dragged
		// across the stack which closes it.)
		droptarget->Release();
		droptarget = nil;
	}

	destroywindowshape();
	release_window_buffer();

	MClockmessages = oldlock;

	unloadexternals();
}

////////////////////////////////////////////////////////////////////////////////

bool __MCApplyMaskCallback(void *p_context, const MCGIntegerRectangle &p_rect)
{
	MCGContextRef t_context = static_cast<MCGContextRef>(p_context);

	MCGContextAddRectangle(t_context, MCGIntegerRectangleToMCGRectangle(p_rect));
	MCGContextFill(t_context);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to implement the new stack surface API.
class MCWindowsStackSurface: public MCStackSurface
{
	MCStack *m_stack;
	MCGRegionRef m_region;
	HDC m_dc;

	MCGRaster *m_mask;

	MCGRegionRef m_redraw_region;
	MCGIntegerRectangle m_area;

	HBITMAP m_bitmap;
	MCGRaster m_raster;

	bool m_is_opaque;

public:
	MCWindowsStackSurface(MCGRaster *p_mask, MCGRegionRef p_region, HDC p_dc, bool p_is_opaque)
	{
		m_region = p_region;
		m_dc = p_dc;

		m_mask = p_mask;

		m_bitmap = nil;

		m_is_opaque = p_is_opaque;
	}

	bool Lock(void)
	{
		if (m_bitmap != nil)
			return false;

		MCGIntegerRectangle t_actual_area;
		t_actual_area = MCGRegionGetBounds(m_region);
		if (MCGIntegerRectangleIsEmpty(t_actual_area))
			return false;

		bool t_success = true;

		void *t_bits = nil;

		if (t_success)
			t_success = MCGRegionCreate(m_redraw_region);

		if (t_success)
			t_success = create_temporary_dib(m_dc, t_actual_area . size . width, t_actual_area . size . height, m_bitmap, t_bits);

		if (t_success)
		{
			m_raster . format = kMCGRasterFormat_ARGB;
			m_raster . width = t_actual_area . size . width;
			m_raster . height = t_actual_area . size . height;
			m_raster . stride = t_actual_area . size . width * sizeof(uint32_t);
			m_raster . pixels = t_bits;

			m_area = t_actual_area;

			return true;
		}

		MCGRegionDestroy(m_redraw_region);
		m_redraw_region = nil;

		if (m_bitmap != nil)
			DeleteObject(m_bitmap);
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
			if (m_mask != nil)
				MCGRasterApplyAlpha(m_raster, *m_mask, m_area.origin);

			HDC t_src_dc = ((MCScreenDC *)MCscreen) -> getsrchdc();

			HGDIOBJ t_old_object;
			HRGN t_old_clip, t_clip;

			/* UNCHECKED */ MCWin32MCGRegionToHRGN(m_redraw_region, t_clip);

			t_old_clip = CreateRectRgn(0, 0, 0, 0);
			GetClipRgn(m_dc, t_old_clip);
			t_old_object = SelectObject(t_src_dc, m_bitmap);
			SelectClipRgn(m_dc, t_clip);

			BitBlt(m_dc, m_area.origin.x, m_area.origin.y, m_area.size.width, m_area.size.height, t_src_dc, 0, 0, SRCCOPY);

			SelectClipRgn(m_dc, t_old_clip);
			SelectObject(t_src_dc, t_old_object);

			DeleteObject(t_old_clip);
			DeleteObject(t_clip);
		}

		MCGRegionDestroy(m_redraw_region);
		DeleteObject(m_bitmap);
		m_bitmap = nil;
	}

    bool LockGraphics(MCGIntegerRectangle p_area, MCGContextRef &r_context, MCGRaster &r_raster)
	{
		MCGRaster t_raster;
		MCGIntegerRectangle t_locked_area;
		if (LockPixels(p_area, t_raster, t_locked_area))
		{
            MCGContextRef t_context;
            if (MCGContextCreateWithRaster(t_raster, t_context))
			{
				// Set origin
                MCGContextTranslateCTM(t_context, -t_locked_area . origin . x, -t_locked_area . origin . y);
                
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

    bool LockPixels(MCGIntegerRectangle p_area, MCGRaster& r_raster, MCGIntegerRectangle &r_locked_area)
    {
		if (m_bitmap == nil)
			return false;

		MCGIntegerRectangle t_bounds;
		t_bounds = MCGRegionGetBounds(m_region);

        MCGIntegerRectangle t_actual_area;
        t_actual_area = MCGIntegerRectangleIntersection(p_area, t_bounds);
        
        if (MCGIntegerRectangleIsEmpty(t_actual_area))
            return false;

		/* UNCHECKED */ MCGRegionAddRect(m_redraw_region, t_actual_area);
        
        r_raster . width = t_actual_area . size . width ;
        r_raster . height = t_actual_area . size . height;
        r_raster . stride = m_raster . stride;
		r_raster . format = m_is_opaque ? kMCGRasterFormat_xRGB : kMCGRasterFormat_ARGB;
		r_raster . pixels = (uint8_t*)m_raster . pixels + (t_actual_area . origin . y - t_bounds . origin.y) * m_raster . stride + (t_actual_area . origin . x - t_bounds . origin . x) * sizeof(uint32_t);

		r_locked_area = t_actual_area;

        return true;
	}

	void UnlockPixels(MCGIntegerRectangle p_area, MCGRaster& p_raster)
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

// MM-2014-07-31: [[ ThreadedRendering ]] Updated to implement the new stack surface API.
class MCWindowsLayeredStackSurface: public MCStackSurface
{
	MCGIntegerPoint m_raster_offset;
	MCGRaster m_raster;
	MCGRaster *m_mask;
	MCGRegionRef m_redraw_region;

	bool m_locked;
	bool m_is_opaque;

public:
	MCWindowsLayeredStackSurface(MCGRaster p_raster, const MCGIntegerPoint &p_raster_offset, MCGRaster *p_mask)
	{
		m_raster = p_raster;
		m_raster_offset = p_raster_offset;
		m_mask = p_mask;
		m_redraw_region = nil;
		m_locked = false;
	}

	bool Lock()
	{
		if (m_locked)
			return false;

		if (!MCGRegionCreate(m_redraw_region))
			return false;

		m_locked = true;

		return true;
	}

	void Unlock(void)
	{
		if (!m_locked)
			return;

		Unlock(true);

		MCGRegionDestroy(m_redraw_region);
		m_redraw_region = nil;
		m_locked = false;
	}

	void Unlock(bool p_update)
	{
		if (p_update)
		{
			void *t_src_ptr, *t_dst_ptr;
			if (m_mask != nil)
				MCGRasterApplyAlpha(m_raster, *m_mask, MCGIntegerPointMake(-m_raster_offset.x, -m_raster_offset.y));
		}
	}

	
    bool LockGraphics(MCGIntegerRectangle p_area, MCGContextRef &r_context, MCGRaster &r_raster)
	{
		MCGRaster t_raster;
		MCGIntegerRectangle t_locked_area;
		if (LockPixels(p_area, t_raster, t_locked_area))
		{
            MCGContextRef t_context;
            if (MCGContextCreateWithRaster(t_raster, t_context))
			{
				// Set origin
                MCGContextTranslateCTM(t_context, -t_locked_area . origin . x, -t_locked_area . origin . y);
                
				// Set clipping rect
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
	
    bool LockPixels(MCGIntegerRectangle p_area, MCGRaster& r_raster, MCGIntegerRectangle &r_locked_area)
    {
		if (m_raster . pixels == nil)
			return false;

        MCGIntegerRectangle t_actual_area;
        t_actual_area = MCGIntegerRectangleIntersection(p_area, MCGIntegerRectangleMake(m_raster_offset.x, m_raster_offset.y, m_raster . width, m_raster . height));
        
        if (MCGIntegerRectangleIsEmpty(t_actual_area))
            return false;

		/* UNCHECKED */ MCGRegionAddRect(m_redraw_region, t_actual_area);
        
        r_raster . width = t_actual_area . size . width ;
        r_raster . height = t_actual_area . size . height;
        r_raster . stride = m_raster . stride;
        r_raster . format = m_raster . format;
		r_raster . pixels = (uint8_t*) m_raster . pixels + (t_actual_area . origin . y - m_raster_offset.y) * m_raster . stride + (t_actual_area . origin . x - m_raster_offset.x) * sizeof(uint32_t);

		r_locked_area = t_actual_area;

        return true;
	}
	
	void UnlockPixels(MCGIntegerRectangle p_area, MCGRaster& p_raster)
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

bool MCWin32GetWindowShapeAlphaMask(MCWindowShape *p_shape, MCGRaster &r_mask)
{
	if (p_shape == nil || p_shape->data == nil || p_shape->is_sharp)
		return false;

	r_mask.width = p_shape->width;
	r_mask.height = p_shape->height;
	r_mask.pixels = p_shape->data;
	r_mask.stride = p_shape->stride;
	r_mask.format = kMCGRasterFormat_A;

	return true;
}

void MCStack::view_platform_updatewindow(MCRegionRef p_region)
{
	// IM-2014-01-28: [[ HiDPI ]] Create surface at the view's backing scale
	MCGFloat t_surface_scale;
	t_surface_scale = view_getbackingscale();

	MCGAffineTransform t_surface_transform;
	t_surface_transform = MCGAffineTransformMakeScale(t_surface_scale, t_surface_scale);

	MCGRegionRef t_surface_region, t_scaled_region;
	t_surface_region = t_scaled_region = nil;

	if (MCGAffineTransformIsIdentity(t_surface_transform))
		t_surface_region = (MCGRegionRef)p_region;
	else
	{
		/* UNCHECKED */ MCGRegionCopyWithTransform((MCGRegionRef)p_region, t_surface_transform, t_scaled_region);
		t_surface_region = t_scaled_region;
	}

	if (isopaque() && (m_window_shape == nil || m_window_shape -> is_sharp))
	{
		HRGN t_hrgn;
		/* UNCHECKED */ MCWin32MCGRegionToHRGN(t_surface_region, t_hrgn);

		// TODO - Windows 8.1 per-monitor DPI-awareness may require the update region be in logical coords
		InvalidateRgn((HWND)window -> handle . window, t_hrgn, FALSE);
		UpdateWindow((HWND)window -> handle . window);

		MCWin32RegionDestroy(t_hrgn);
	}
	else
	{
		MCGIntegerRectangle t_region_bounds = MCGRegionGetBounds(t_surface_region);

		/* UNCHECKED */ configure_window_buffer();

		HBITMAP t_bitmap;
		t_bitmap = (HBITMAP)m_window_buffer;

		BITMAP t_bitmap_struct;
		GetObjectA(t_bitmap, sizeof(BITMAP), &t_bitmap_struct);

		t_region_bounds = MCGIntegerRectangleIntersection(t_region_bounds, MCGIntegerRectangleMake(0, 0, t_bitmap_struct.bmWidth, t_bitmap_struct.bmHeight));

		MCGRaster t_raster;
		t_raster.width = t_region_bounds.size.width;
		t_raster.height = t_region_bounds.size.height;
		t_raster.stride = t_bitmap_struct.bmWidthBytes;
		t_raster.pixels = ((uint8_t*)t_bitmap_struct.bmBits) + t_region_bounds.origin.y * t_raster.stride + t_region_bounds.origin.x * sizeof(uint32_t);
		t_raster.format = isopaque() ? kMCGRasterFormat_xRGB : kMCGRasterFormat_ARGB;

		MCGRaster *t_mask_ptr;
		t_mask_ptr = nil;

		MCGRaster t_mask;
		if (m_window_shape != nil && MCWin32GetWindowShapeAlphaMask(m_window_shape, t_mask))
			t_mask_ptr = &t_mask;

		MCWindowsLayeredStackSurface t_surface(t_raster, t_region_bounds.origin, t_mask_ptr);

		if (t_surface.Lock())
		{
			if (s_update_callback == nil)
				view_surface_redrawwindow(&t_surface, t_surface_region);
			else
				s_update_callback(&t_surface, (MCRegionRef)t_surface_region, s_update_context);

			t_surface.Unlock();

			composite();
		}
	}

	// IM-2014-03-27: [[ Bug 12010 ]] Free the created surface region once the update is done.
	MCGRegionDestroy(t_scaled_region);
}

void MCStack::view_platform_updatewindowwithcallback(MCRegionRef p_region, MCStackUpdateCallback p_callback, void *p_context)
{
	s_update_callback = p_callback;
	s_update_context = p_context;
	view_platform_updatewindow(p_region);
	s_update_callback = nil;
	s_update_context = nil;
}

void MCStack::onpaint(void)
{
	HRGN t_hrgn;
	t_hrgn = CreateRectRgn(0, 0, 0, 0);
	GetUpdateRgn((HWND)window -> handle . window, t_hrgn, FALSE);

	MCGRegionRef t_update_region;
	t_update_region = nil;

	/* UNCHECKED */ MCWin32HRGNToMCGRegion(t_hrgn, t_update_region);
	DeleteObject(t_hrgn);

	PAINTSTRUCT t_paint;
	BeginPaint((HWND)window -> handle . window, &t_paint);

	MCGRaster t_mask;
	MCGRaster *t_mask_ptr;

	if (MCWin32GetWindowShapeAlphaMask(getwindowshape(), t_mask))
		t_mask_ptr = &t_mask;
	else
		t_mask_ptr = nil;

	MCWindowsStackSurface t_surface(t_mask_ptr, t_update_region, t_paint . hdc, isopaque());

	if (t_surface.Lock())
	{
		if (s_update_callback == nil)
			view_surface_redrawwindow(&t_surface, t_update_region);
		else
			s_update_callback(&t_surface, (MCRegionRef)t_update_region, s_update_context);

		t_surface.Unlock();
	}

	EndPaint((HWND)window -> handle . window, &t_paint);

	MCGRegionDestroy(t_update_region);
}

void MCStack::composite(void)
{
	if (m_window_buffer == nil)
		return;

	POINT t_offset;
	POINT t_location;
	SIZE t_size;

	HDC t_dst_dc;
	t_dst_dc = ((MCScreenDC *)MCscreen) -> getdsthdc();

	HGDIOBJ t_old_dst;
	HBITMAP t_bitmap;
	t_bitmap = (HBITMAP)m_window_buffer;
	t_old_dst = SelectObject(t_dst_dc, t_bitmap);

	MCRectangle t_device_stack_rect;
	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	t_device_stack_rect = MCscreen->logicaltoscreenrect(rect);

	uint32_t t_width, t_height;
	/* UNCHECKED */ MCWin32GetBitmapSize(t_bitmap, t_width, t_height);

	MCRectangle t_device_shape_rect;
	t_device_shape_rect = MCRectangleMake(0, 0, t_width, t_height);

	t_offset . x = 0;
	t_offset . y = 0;
	t_location . x = t_device_stack_rect . x;
	t_location . y = t_device_stack_rect . y;
	t_size . cx = t_width;;
	t_size . cy = t_height;

	BLENDFUNCTION t_blend;
	t_blend . BlendOp = AC_SRC_OVER;
	t_blend . BlendFlags = 0;
	t_blend . SourceConstantAlpha = blendlevel * 255 / 100;
	t_blend . AlphaFormat = AC_SRC_ALPHA;

	UpdateLayeredWindow((HWND)window -> handle . window, t_dst_dc, &t_location, &t_size, t_dst_dc, &t_offset, 0, &t_blend, ULW_ALPHA);

	SelectObject(t_dst_dc, t_old_dst);
}

////////////////////////////////////////////////////////////////////////////////

bool MCStack::configure_window_buffer()
{
	bool t_need_buffer;
	t_need_buffer = false;

	uint32_t t_width, t_height;

	if (!isopaque())
	{
		t_need_buffer = true;
		t_width = rect.width;
		t_height = rect.height;
	}
	else if (m_window_shape != nil && !m_window_shape->is_sharp)
	{
		t_need_buffer = true;
		t_width = m_window_shape->width;
		t_height = m_window_shape->height;
	}
	else
		t_need_buffer = false;

	if (!t_need_buffer)
	{
		release_window_buffer();
		return true;
	}

	if (m_window_buffer != nil)
	{
		uint32_t t_buffer_width, t_buffer_height;
		if (MCWin32GetBitmapSize((HBITMAP)m_window_buffer, t_buffer_width, t_buffer_height) &&
			t_buffer_width == t_width && t_buffer_height == t_height)
			return true;

		release_window_buffer();
	}

	HBITMAP t_bitmap;
	t_bitmap = nil;
	void *t_bits = nil;

	if (!create_temporary_dib(((MCScreenDC*)MCscreen)->getdsthdc(), t_width, t_height, t_bitmap, t_bits))
		return false;

	m_window_buffer = (MCSysBitmapHandle)t_bitmap;
	return true;
}

void MCStack::release_window_buffer()
{
	if (m_window_buffer == NULL)
		return;

	DeleteObject((HBITMAP)m_window_buffer);
	m_window_buffer = nil;
}

////////////////////////////////////////////////////////////////////////////////
