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

// The pictures that scripts take of the screen on Windows, and the area of it that a user
// draws for one

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "image.h"
#include "util.h"
#include "cursors.h"

#include "w32dc.h"
#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

static Boolean snapdone;
static Boolean snapcancelled;
static Boolean rubbering;
static HDC snaphdc;
static HDC snapdesthdc;
static MCRectangle snaprect;
static int32_t snapoffsetx, snapoffsety;

MCImageBitmap *MCScreenDC::snapshot(MCRectangle &r, uint4 window, MCStringRef displayname, MCPoint *size)
{
	expose();
	//make the parent window to be the invisible window, so that the snapshot window icon
	//does not show up in the desktop taskbar.
	
	MCRectangle t_virtual_viewport;
	t_virtual_viewport = getdisplays() . get_bounds();

	// IM-2014-04-02: [[ Bug 12109 ]] Convert screenrect to screen coords
	MCRectangle t_device_viewport;
	t_device_viewport = logicaltoscreenrect(t_virtual_viewport);

	DWORD t_ex_options = WS_EX_TRANSPARENT | WS_EX_TOPMOST;
	// use layered if we don't need to select the snapshot area via cursor
	if (window != 0 || r.x != -32768)
	{
		t_ex_options |= WS_EX_LAYERED;
	}

	HWND hwndsnap = CreateWindowExA(t_ex_options,
	                               MC_SNAPSHOT_WIN_CLASS_NAME,"", WS_POPUP, t_device_viewport . x, t_device_viewport . y,
	                               t_device_viewport . width, t_device_viewport . height, invisiblehwnd,
	                               NULL, MChInst, NULL);
	SetWindowPos(hwndsnap, HWND_TOPMOST,
	             t_device_viewport . x, t_device_viewport . y, t_device_viewport . width, t_device_viewport . height, SWP_NOACTIVATE | SWP_SHOWWINDOW
	             | SWP_DEFERERASE | SWP_NOREDRAW);

	// (Windows puts the desktop together from the windows' own pictures, always
	// since Windows 8, so it is only the whole screen that has all of them)
	snaphdc = GetDC(NULL);
	snapoffsetx = t_device_viewport . x;
	snapoffsety = t_device_viewport . y;

	// IM-2014-04-02: [[ Bug 12109 ]] Calculate snapshot rect in screen coords
	MCRectangle t_device_snaprect;

	snapdone = False;
	snapcancelled = False;
	snapdesthdc = f_dst_dc;
	if (window == 0 && r.x == -32768)
	{
		snapdone = False;
		rubbering = False;
		SetFocus(hwndsnap);
		setcursor(nil, MCCursorsGetStandard(PI_CROSS));
		SetROP2(snaphdc, R2_NOT);
		SelectObject(snaphdc, GetStockObject(HOLLOW_BRUSH));
		MSG msg;
		while (!snapdone && GetMessageW(&msg, NULL, 0, 0))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		t_device_snaprect = snaprect;
	}
	else
	{
		if (r.x == -32768)
			r.x = r.y = 0;

		// IM-2014-04-02: [[ Bug 12109 ]] Convert snapshot rect to screen coords
		t_device_snaprect = logicaltoscreenrect(r);

		if (window != 0 || r.width == 0 || r.height == 0)
		{
			HWND w;
			if (window == 0)
			{
				POINT p;
				p.x = t_device_snaprect.x;
				p.y = t_device_snaprect.y;

				ShowWindow(hwndsnap, SW_HIDE);
				if ((w = WindowFromPoint(p)) == NULL)
				{
					ReleaseDC(NULL, snaphdc);
					DestroyWindow(hwndsnap);
					return NULL;
				}
				ShowWindow(hwndsnap, SW_SHOWNA);
			}
			else
				w = (HWND)window;
			RECT cr;
			GetClientRect(w, &cr);
			POINT p;
			p.x = p.y = 0;
			ClientToScreen(w, &p);
			if (r.width == 0 || r.height == 0)
				t_device_snaprect = MCRectangleMake(p.x, p.y, cr.right - cr.left, cr.bottom - cr.top);
			else
				t_device_snaprect = MCRectangleOffset(t_device_snaprect, p.x, p.y);
		}
	}
	
	int t_width, t_height;
	HBITMAP newimage = NULL;
	void *t_bits = nil;
	if (!snapcancelled)
	{
		t_device_snaprect = MCU_intersect_rect(t_device_snaprect, t_device_viewport);
		
		// IM-2014-04-02: [[ Bug 12109 ]] Convert screen coords back to logical
		r = screentologicalrect(t_device_snaprect);

		if (size != nil)
		{
			t_width = size -> x;
			t_height = size -> y;
		}
		else
		{
			t_width = r . width;
			t_height = r . height;
		}
		
		if (r.width != 0 && r.height != 0)
		{
			if (create_temporary_dib(snapdesthdc, t_width, t_height, newimage, t_bits))
			{
				HBITMAP obm = (HBITMAP)SelectObject(snapdesthdc, newimage);
				
				// MW-2012-09-19: [[ Bug 4173 ]] Add the 'CAPTUREBLT' flag to make sure
				//   layered windows are included.
				StretchBlt(snapdesthdc, 0, 0, t_width, t_height,
							snaphdc, t_device_snaprect . x, t_device_snaprect . y, t_device_snaprect . width, t_device_snaprect . height, CAPTUREBLT | SRCCOPY);
				SelectObject(snapdesthdc, obm);
			}
		}
	}

	MCRectangle t_screenrect;
	t_screenrect = MCRectangleMake(0, 0, getwidth(), getheight());

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	t_screenrect = logicaltoscreenrect(t_screenrect);

	SetWindowPos(hwndsnap, HWND_TOPMOST,
		t_screenrect.x, t_screenrect.y, t_screenrect.width, t_screenrect.height,
		SWP_HIDEWINDOW | SWP_DEFERERASE | SWP_NOREDRAW);
	ReleaseDC(NULL, snaphdc);
	DestroyWindow(hwndsnap);

	MCImageBitmap *t_bitmap = nil;
	if (newimage != NULL)
	{
		/* UNCHECKED */ MCImageBitmapCreate(t_width, t_height, t_bitmap);
		BITMAPINFOHEADER t_out_fmt;
		MCMemoryClear(&t_out_fmt, sizeof(BITMAPINFOHEADER));
		t_out_fmt.biSize = sizeof(BITMAPINFOHEADER);
		t_out_fmt.biWidth = t_width;
		t_out_fmt.biHeight = -(int32_t)t_height;
		t_out_fmt.biPlanes = 1;
		t_out_fmt.biBitCount = 32;
		t_out_fmt.biCompression = BI_RGB;
		GetDIBits(snapdesthdc, newimage, 0, t_height, t_bitmap->data, (BITMAPINFO*)&t_out_fmt, DIB_RGB_COLORS);
		DeleteObject(newimage);
		MCImageBitmapSetAlphaValue(t_bitmap, 0xFF);
	}
	return t_bitmap;
}

LRESULT CALLBACK MCSnapshotWindowProc(HWND hwnd, UINT msg, WPARAM wParam,
                                      LPARAM lParam)
{
	static int2 sx, sy;

	switch (msg)
	{
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE)
		{
			if (rubbering)
				Rectangle(snaphdc, snaprect.x, snaprect.y,
				          snaprect.x + snaprect.width, snaprect.y + snaprect.height);
			snapdone = True;
			snapcancelled = True;
		}
		break;
	case WM_MOUSEMOVE:
		if (rubbering)
		{
			Rectangle(snaphdc, snaprect.x, snaprect.y,
			          snaprect.x + snaprect.width, snaprect.y + snaprect.height);
			snaprect = MCU_compute_rect(sx, sy, LOWORD(lParam) + snapoffsetx, HIWORD(lParam) + snapoffsety);
			Rectangle(snaphdc, snaprect.x, snaprect.y,
			          snaprect.x + snaprect.width, snaprect.y + snaprect.height);
		}
		break;
	case WM_LBUTTONDOWN:
		sx = LOWORD(lParam) + snapoffsetx;
		sy = HIWORD(lParam) + snapoffsety;
		snaprect = MCU_compute_rect(sx, sy, sx, sy);
		Rectangle(snaphdc, snaprect.x, snaprect.y,
		          snaprect.x + snaprect.width, snaprect.y + snaprect.height);
		rubbering = True;
		break;
	case WM_LBUTTONUP:
		if (rubbering)
		{
			Rectangle(snaphdc, snaprect.x, snaprect.y,
			          snaprect.x + snaprect.width, snaprect.y + snaprect.height);
			snaprect = MCU_compute_rect(sx, sy, LOWORD(lParam) + snapoffsetx, HIWORD(lParam) + snapoffsety);
			if (snaprect.width < 4 && snaprect.height < 4)
				snaprect.width = snaprect.height = 0;
			snapdone = True;
		}
		break;
	case WM_SETCURSOR:
		MCscreen -> setcursor(nil, MCCursorsGetStandard(PI_CROSS));
		return 0;
	default:
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}
	return 0;
}
