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
#include "stack-surface.h"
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

// The part of a window that is painted in answer to WM_PAINT
class MCWindowsStackSurface: public MCRasterStackSurface
{
public:
	MCWindowsStackSurface(const MCWindowShape *p_shape, MCGRegionRef p_region, HDC p_dc, bool p_is_opaque)
		: MCRasterStackSurface(p_region), m_shape(p_shape), m_region(p_region), m_dc(p_dc), m_is_opaque(p_is_opaque)
	{
	}

	bool Lock(void) override
	{
		MCGIntegerRectangle t_area = MCGRegionGetBounds(m_region);
		if (m_bitmap != nil || MCGIntegerRectangleIsEmpty(t_area))
			return false;

		void *t_bits = nil;
		if (!MCGRegionCreate(m_drawn))
			return false;
		if (!create_temporary_dib(m_dc, t_area . size . width, t_area . size . height, m_bitmap, t_bits))
		{
			m_bitmap = nil;
			MCGRegionDestroy(m_drawn);
			return false;
		}

		SetPixels(t_bits, t_area . size . width * sizeof(uint32_t), t_area, m_is_opaque ? kMCGRasterFormat_xRGB : kMCGRasterFormat_ARGB);
		return true;
	}

	void Unlock(void) override
	{
		if (m_bitmap == nil)
			return;

		MaskPixels(m_shape);

		// (only what was drawn: the rest of the bitmap has nothing in it)
		HRGN t_drawn = NULL;
		/* UNCHECKED */ MCWin32MCGRegionToHRGN(m_drawn, t_drawn);
		HRGN t_old_clip = CreateRectRgn(0, 0, 0, 0);
		GetClipRgn(m_dc, t_old_clip);
		SelectClipRgn(m_dc, t_drawn);

		HDC t_src_dc = ((MCScreenDC *)MCscreen) -> getsrchdc();
		HGDIOBJ t_old_object = SelectObject(t_src_dc, m_bitmap);
		const MCGIntegerRectangle& t_area = GetArea();
		BitBlt(m_dc, t_area . origin . x, t_area . origin . y, t_area . size . width, t_area . size . height, t_src_dc, 0, 0, SRCCOPY);
		SelectObject(t_src_dc, t_old_object);

		SelectClipRgn(m_dc, t_old_clip);
		DeleteObject(t_old_clip);
		DeleteObject(t_drawn);

		TakePixels();
		MCGRegionDestroy(m_drawn);
		DeleteObject(m_bitmap);
		m_bitmap = nil;
	}

protected:
	void WillBeDrawnOn(const MCGIntegerRectangle& p_area) override
	{
		/* UNCHECKED */ MCGRegionAddRect(m_drawn, p_area);
	}

private:
	const MCWindowShape *m_shape;
	MCGRegionRef m_region;
	MCGRegionRef m_drawn = nil;
	HDC m_dc;
	HBITMAP m_bitmap = nil;
	bool m_is_opaque;
};

// The part of the picture of a window that is see-through (MCStack::composite shows it)
class MCWindowsLayeredStackSurface: public MCRasterStackSurface
{
public:
	MCWindowsLayeredStackSurface(const BITMAP& p_bitmap, const MCGIntegerRectangle& p_area, const MCWindowShape *p_shape, bool p_is_opaque)
		: m_shape(p_shape)
	{
		SetPixels((uint8_t *)p_bitmap . bmBits + p_area . origin . y * p_bitmap . bmWidthBytes + p_area . origin . x * sizeof(uint32_t),
			p_bitmap . bmWidthBytes, p_area, p_is_opaque ? kMCGRasterFormat_xRGB : kMCGRasterFormat_ARGB);
	}

	bool Lock(void) override
	{
		return HasPixels();
	}

	void Unlock(void) override
	{
		MaskPixels(m_shape);
		TakePixels();
	}

private:
	const MCWindowShape *m_shape;
};

////////////////////////////////////////////////////////////////////////////////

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

		MCWindowsLayeredStackSurface t_surface(t_bitmap_struct, t_region_bounds, m_window_shape, isopaque());
		if (t_surface.Lock())
		{
			view_surface_paint(&t_surface, t_surface_region);
			t_surface.Unlock();

			composite();
		}
	}

	// IM-2014-03-27: [[ Bug 12010 ]] Free the created surface region once the update is done.
	MCGRegionDestroy(t_scaled_region);
}

void MCStack::view_platform_updatewindowwithcallback(MCRegionRef p_region, MCStackUpdateCallback p_callback, void *p_context)
{
	MCStackPaintedBy t_painter(this, p_callback, p_context);
	view_platform_updatewindow(p_region);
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

	MCWindowsStackSurface t_surface(getwindowshape(), t_update_region, t_paint . hdc, isopaque());
	if (t_surface.Lock())
	{
		view_surface_paint(&t_surface, t_update_region);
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
