/* Copyright (C) 2015 LiveCode Ltd.
 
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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "util.h"
#include "oxterror.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "widget.h"
#include "param.h"
#include "osspec.h"
#include "cmds.h"
#include "scriptpt.h"
#include "hndlrlst.h"
#include "redraw.h"
#include "font.h"
#include "chunk.h"
#include "group.h"
#include "graphicscontext.h"

#include "graphics_util.h"

#include "globals.h"
#include "context.h"

#include "native-layer-win32.h"


OXTNativeLayerWin32::OXTNativeLayerWin32(OXTObject *p_object, HWND p_view) :
	m_hwnd(p_view),
	m_cached(NULL),
	m_viewport_hwnd(nil)
{
	m_object = p_object;
}

OXTNativeLayerWin32::~OXTNativeLayerWin32()
{
	if (m_viewport_hwnd != NULL)
	{
		if (m_hwnd != nil)
			doDetach();
		DestroyWindow(m_viewport_hwnd);
	}
	if (m_cached != NULL)
		DeleteObject(m_cached);
}

// IM-2016-01-19: [[ NativeLayer ]] Windows (prior to Windows 8) doesn't do transparent child windows
//    so instead we place each child window in its own container, sized to expose only the area that
//    should be visible when the native layer is clipped by the bounds of any groups it is in.
void OXTNativeLayerWin32::doAttach()
{
	HWND t_parent;
	t_parent = getStackWindow();

	// (Windows has only so many windows for a program. One without a container is not shown:
	// it would be a window of the desktop.)
	if (m_viewport_hwnd == nil && !CreateNativeContainer(m_object, (void*&)m_viewport_hwnd))
	{
		doSetVisible(false);
		return;
	}

	// Set the parent to the stack
	SetParent(m_viewport_hwnd, t_parent);

	SetParent(m_hwnd, m_viewport_hwnd);

	// Restore the state of the widget (in case it changed due to a
	// tool change while on another card - we don't get a message then)
	doSetViewportGeometry(m_viewport_rect);
	doSetGeometry(m_rect);
	doSetVisible(ShouldShowLayer());
}

void OXTNativeLayerWin32::doDetach()
{
    // Change the window to an invisible child of the desktop
	doSetVisible(false);
	SetParent(m_hwnd, NULL);
	SetParent(m_viewport_hwnd, NULL);
}

bool OXTNativeLayerWin32::doPaint(OXTGContextRef p_context)
{
	OXTRectangle t_rect;
	t_rect = m_rect;

	bool t_success;
	t_success = true;
	
	// Create a DC to use for the drawing operation. We create a new DC
	// compatible to the one that would normally be used for a paint operation.
	HDC t_hwindowdc;
	t_hwindowdc = GetDC(m_hwnd);
	
	HDC t_hdc;
	t_hdc = nil;
	if (t_success)
	{
		t_hdc = CreateCompatibleDC(t_hwindowdc);
		t_success = t_hdc != nil;
	}

	// Create a bitmap for the DC to draw into
	if (t_success && m_cached == NULL)
	{
		// Note: this *must* be the original DC because the compatible DC originally
		// has a monochrome (1BPP) bitmap selected into it and we don't want that.
		m_cached = CreateCompatibleBitmap(t_hwindowdc, t_rect.width, t_rect.height);
		t_success = m_cached != nil;
	}

	BITMAP t_bitmap;
	size_t t_pixel_count;
	t_pixel_count = 0;

	void *t_bits;
	t_bits = nil;
	
	if (t_success)
	{
		// Tell the DC to draw into the bitmap we've created
		SelectObject(t_hdc, m_cached);

		// Use the WM_PRINT message to get the control to draw. WM_PAINT should
		// only be called by the windowing system and MSDN recommends PRINT instead
		// if drawing into a specific DC is required.
		SendMessage(m_hwnd, WM_PRINT, (WPARAM)t_hdc, PRF_CHILDREN|PRF_CLIENT);

		// Get the information we need to turn this into a bitmap the engine can use
		GetObjectW(m_cached, sizeof(BITMAP), &t_bitmap);

		// Allocate some memory for capturing the bits from the bitmap
		t_pixel_count = (size_t)t_bitmap.bmWidth * t_bitmap.bmHeight;
		t_success = OXTMemoryAllocate(t_pixel_count * 4, t_bits);
	}

	OXTGImageRef t_gimage;
	t_gimage = nil;

	if (t_success)
	{
		// Describe the format of the device-independent bitmap we want
		BITMAPINFOHEADER t_bi;
		t_bi.biSize = sizeof(BITMAPINFOHEADER);
		t_bi.biWidth = t_bitmap.bmWidth;
		t_bi.biHeight = -t_bitmap.bmHeight;	// Negative: top-down (else bottom-up bitmap)
		t_bi.biPlanes = 1;
		t_bi.biBitCount = 32;
		t_bi.biCompression = BI_RGB;
		t_bi.biSizeImage = 0;
		t_bi.biXPelsPerMeter = 0;
		t_bi.biYPelsPerMeter = 0;
		t_bi.biClrUsed = 0;
		t_bi.biClrImportant = 0;

		// Finally, we can get the bits that were drawn.
		GetDIBits(t_hdc, m_cached, 0, t_bitmap.bmHeight, t_bits, (LPBITMAPINFO)&t_bi, DIB_RGB_COLORS);

		// Process the bits to handle the alpha channel
		uint32_t *t_argb;
		t_argb = reinterpret_cast<uint32_t*>(t_bits);
		for (size_t i = 0; i < t_pixel_count; i++)
		{
			// Set to fully-opaque (kOXTGRasterFormat_xRGB doesn't seem to work...)
			t_argb[i] |= 0xFF000000;
		}

		// Turn these bits into something the engine can draw
		OXTGRaster t_raster;
		OXTImageDescriptor t_descriptor;
		t_raster.format = kOXTGRasterFormat_ARGB;
		t_raster.width = t_bitmap.bmWidth;
		t_raster.height = t_bitmap.bmHeight;
		t_raster.stride = 4*t_bitmap.bmWidth;
		t_raster.pixels = t_bits;
		
		t_success = OXTGImageCreateWithRasterNoCopy(t_raster, t_gimage);
	}

	if (t_success)
	{
		// At last - we can draw it!
		OXTGRectangle rect = {{0, 0}, {OXTGFloat(t_rect.width), OXTGFloat(t_rect.height)}};
		OXTGContextDrawImage(p_context, t_gimage, rect, kOXTGImageFilterNone);
	}

	if (t_gimage != nil)
		OXTGImageRelease(t_gimage);

	// Clean up the drawing resources that we allocated
	if (t_bits != nil)
		OXTMemoryDeallocate(t_bits);

	if (t_hdc != nil)
		DeleteDC(t_hdc);

	ReleaseDC(m_hwnd, t_hwindowdc);
	
	return t_success;
}

void OXTNativeLayerWin32::updateViewGeometry()
{
	m_intersect_rect = OXTU_intersect_rect(m_viewport_rect, m_rect);

	// IM-2016-02-18: [[ Bug 16603 ]] Transform view rect to device coords
	OXTRectangle t_intersect_rect;
	t_intersect_rect = OXTRectangleGetTransformedBounds(m_intersect_rect, m_object->getstack()->getdevicetransform());

	// Move the window. Only trigger a repaint if not in edit mode
	MoveWindow(m_viewport_hwnd, t_intersect_rect.x, t_intersect_rect.y, t_intersect_rect.width, t_intersect_rect.height, ShouldShowLayer());

	// IM-2016-02-18: [[ Bug 16603 ]] Transform view rect to device coords
	OXTRectangle t_rect;
	t_rect = OXTRectangleGetTransformedBounds(m_rect, m_object->getstack()->getdevicetransform());

	t_rect.x -= t_intersect_rect.x;
	t_rect.y -= t_intersect_rect.y;

    // Move the window. Only trigger a repaint if not in edit mode
	MoveWindow(m_hwnd, t_rect.x, t_rect.y, t_rect.width, t_rect.height, ShouldShowLayer());

	// We need to delete the bitmap that we've been caching
	DeleteObject(m_cached);
	m_cached = NULL;
}

void OXTNativeLayerWin32::doSetViewportGeometry(const OXTRectangle &p_rect)
{
	m_viewport_rect = p_rect;
	updateViewGeometry();
}

void OXTNativeLayerWin32::doSetGeometry(const OXTRectangle& p_rect)
{
	m_rect = p_rect;
	updateViewGeometry();
}

void OXTNativeLayerWin32::doSetVisible(bool p_visible)
{
	// (doAttach)
	if (isAttached() && m_viewport_hwnd == nil)
		p_visible = false;

	ShowWindow(m_hwnd, p_visible ? SW_SHOWNOACTIVATE : SW_HIDE);
	ShowWindow(m_viewport_hwnd, p_visible ? SW_SHOWNOACTIVATE : SW_HIDE);
}

void OXTNativeLayerWin32::doRelayer()
{
    // Find which native layer this should be inserted after
	OXTObject *t_before;
	t_before = findNextLayerBelow(m_object);

	// Insert the widget in the correct place (but only if the card is current)
	if (isAttached() && m_object->getstack()->getcard() == m_object->getstack()->getcurcard())
	{
		HWND t_insert_after;
		if (t_before != NULL)
		{
			OXTNativeLayerWin32 *t_before_layer;
			t_before_layer = reinterpret_cast<OXTNativeLayerWin32*>(t_before->getNativeLayer());
			t_insert_after = t_before_layer->m_hwnd;
		}
		else
		{
			t_insert_after = HWND_BOTTOM;
		}

		// Only the window Z order needs to be adjusted
		SetWindowPos(m_hwnd, t_insert_after, 0, 0, 0, 0, SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
	}	
}

HWND OXTNativeLayerWin32::getStackWindow()
{
    return (HWND)m_object->getstack()->getrealwindow();
}

bool OXTNativeLayerWin32::GetNativeView(void *&r_view)
{
	r_view = m_hwnd;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTNativeLayer* OXTNativeLayer::CreateNativeLayer(OXTObject *p_object, void *p_view)
{
	return new OXTNativeLayerWin32(p_object, (HWND)p_view);
}

extern HINSTANCE OXThInst;
bool getcontainerclass(ATOM &r_class)
{
	static ATOM s_container_class = 0;

	if (s_container_class == 0)
	{
		WNDCLASSEX t_class;
		OXTMemoryClear(t_class);

		t_class.cbSize = sizeof(WNDCLASSEX);
		t_class.lpfnWndProc = DefWindowProc;
		t_class.hInstance = OXThInst;
		t_class.lpszClassName = "LCCONTAINER";

		s_container_class = RegisterClassEx(&t_class);

		DWORD t_err;
		t_err = GetLastError();

		if (s_container_class == 0)
			return false;
	}

	r_class = s_container_class;

	return true;
}

bool OXTNativeLayer::CreateNativeContainer(OXTObject *p_object, void *&r_container)
{
	ATOM t_class;
	if (!getcontainerclass(t_class))
		return false;

	HWND t_container;
	t_container = CreateWindow((LPCSTR)t_class, "Container", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 1, 1, (HWND)p_object->getstack()->getrealwindow(), nil, OXThInst, nil);

	DWORD t_err;
	t_err = GetLastError();

	if (t_container == nil)
		return false;

	r_container = t_container;
	return true;
}

void OXTNativeLayer::ReleaseNativeView(void *p_view)
{
	DestroyWindow((HWND)p_view);
}

////////////////////////////////////////////////////////////////////////////////
