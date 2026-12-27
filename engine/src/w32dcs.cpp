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


#include "exec.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "util.h"
#include "date.h"
#include "player.h"

#include "sellst.h"
#include "stacklst.h"
#include "card.h"
#include "globals.h"
#include "cursors.h"
#include "interface-settings.h"
#include "osspec.h"

#include "w32-appearance.h"
#include "w32dc.h"
#include "resource.h"
#include "meta.h"
#include "mode.h"

#include "w32text.h"
#include "w32compat.h"

#include "graphicscontext.h"
#include "graphics_util.h"

#ifndef CS_DROPSHADOW
#define CS_DROPSHADOW   0x00020000
#endif

uint4 MCScreenDC::image_inks[] =
    {
        BLACKNESS, SRCAND, SRCERASE,
        SRCCOPY, 0x00220326, 0x00AA0029, SRCINVERT, SRCPAINT, NOTSRCERASE,
        SRCINVERT, DSTINVERT, 0x00DD0228, NOTSRCCOPY, MERGEPAINT,
        0x007700E6, WHITENESS
    };

static MCColor vgapalette[16] =
    {
        {0x0000, 0x0000, 0x0000},
		{0x8080, 0x0000, 0x0000},
        {0x0000, 0x8080, 0x0000},
		{0x0000, 0x0000, 0x8080},
        {0x8080, 0x8080, 0x0000},
		{0x8080, 0x0000, 0x8080},
        {0x0000, 0x8080, 0x8080},
		{0x8080, 0x8080, 0x8080},
        {0xC0C0, 0xC0C0, 0xC0C0},
		{0xFFFF, 0x0000, 0x0000},
        {0x0000, 0xFFFF, 0x0000},
		{0x0000, 0x0000, 0xFFFF},
        {0xFFFF, 0xFFFF, 0x0000},
		{0xFFFF, 0x0000, 0xFFFF},
        {0x0000, 0xFFFF, 0xFFFF},
		{0xFFFF, 0xFFFF, 0xFFFF},
    };

void MCScreenDC::setstatus(MCStringRef status)
{ //No action
}

Boolean MCScreenDC::open()
{
	WNDCLASSA  wc;  //window class

	// Fill in window class structure with parameters that describe
	// the MAIN window.
	//
	// MW-2006-01-04: This used to have CS_CLASSDC - but this causes problems
	//   with certain kinds of window. Also, given we always double-buffer rendering
	//   now, the only thing we have to (potentially) setup a DC with is a palette.
	wc.style         = CS_DBLCLKS;
	wc.lpfnWndProc   = (WNDPROC)MCWindowProc;
	wc.cbClsExtra    = 0;
	wc.cbWndExtra    = 4;
	wc.hInstance     = MChInst;
	wc.hIcon         = LoadIconA(MChInst, MAKEINTRESOURCEA(IDI_ICON1));
	wc.hCursor       = NULL;
	wc.hbrBackground = NULL;
	wc.lpszMenuName  = MC_APP_NAME;
	wc.lpszClassName = MC_WIN_CLASS_NAME;

	WNDCLASSW wwc;
	wwc.style         = CS_DBLCLKS;
	wwc.lpfnWndProc   = (WNDPROC)MCWindowProc;
	wwc.cbClsExtra    = 0;
	wwc.cbWndExtra    = 4;
	wwc.hInstance     = MChInst;
	wwc.hIcon         = LoadIconA(MChInst, MAKEINTRESOURCEA(IDI_ICON1));
	wwc.hCursor       = NULL;
	wwc.hbrBackground = NULL;
	wwc.lpszMenuName  = MC_APP_NAME_W;
	wwc.lpszClassName = MC_WIN_CLASS_NAME_W;

	// Register the window class and return success/failure code.
	if (RegisterClassW(&wwc) == 0)
		return FALSE;

	if (RegisterClassA(&wc) == 0)
		return FALSE;
	wc.style |= CS_SAVEBITS;
	wc.lpszClassName = MC_POPUP_WIN_CLASS_NAME;
	if (RegisterClassA(&wc) == 0)
		return FALSE;
	wc.lpszClassName = MC_MENU_WIN_CLASS_NAME;

	HINSTANCE tdll = LoadLibraryA("UxTheme.dll");
	if (tdll)
	{
		wc.style |= CS_DROPSHADOW;
		FreeLibrary(tdll);
	}
	if (RegisterClassA(&wc) == 0)
		return FALSE;
	// Define the VIDEO CLIP window. Has its own DC
	wc.style         = /*CS_OWNDC | */CS_VREDRAW | CS_HREDRAW;
	wc.lpfnWndProc   = (WNDPROC)MCPlayerWindowProc;
	wc.lpszClassName = MC_VIDEO_WIN_CLASS_NAME;  //video class
	if (RegisterClassA(&wc) == 0)
		return FALSE;


	// Define Snapshot window. Has its own window proc
	wc.style         = CS_DBLCLKS | CS_CLASSDC;
	wc.lpfnWndProc   = (WNDPROC)MCSnapshotWindowProc;
	wc.lpszClassName = MC_SNAPSHOT_WIN_CLASS_NAME;  //snapshot class
	if (RegisterClassA(&wc) == 0)
		return FALSE;

	// Define backdrop window class. Has its own window proc
	wc.style         = CS_CLASSDC;
	wc.lpfnWndProc   = (WNDPROC)MCBackdropWindowProc;
	wc.lpszClassName = MC_BACKDROP_WIN_CLASS_NAME;  //backdrop class
	if (RegisterClassA(&wc) == 0)
		return FALSE;

	f_src_dc = CreateCompatibleDC(NULL);
	f_dst_dc = CreateCompatibleDC(NULL);

	vis = new (nothrow) MCVisualInfo;

	ncolors = 0;
			redbits = greenbits = bluebits = 8;
			redshift = 16;
			greenshift = 8;
			blueshift = 0;
			vis->red_mask = 0x00FF0000;
			vis->green_mask = 0x0000FF00;
			vis->blue_mask = 0x000000FF;

	black_pixel.red = black_pixel.green = black_pixel.blue = 0;
	white_pixel.red = white_pixel.green = white_pixel.blue = 0xFFFF;

	gray_pixel.red = gray_pixel.green = gray_pixel.blue = 0x8080;
	
	MCSystemColorSettings t_colors;
	t_colors . selection_handle_color = black_pixel;

    MCExecContext ctxt(nil, nil, nil);
    MCStringRef t_key;
    t_key = MCSTR("HKEY_CURRENT_USER\\Control Panel\\Colors\\Hilight");
    MCAutoValueRef t_value;
    MCAutoStringRef t_type, t_error;
    /* UNCHECKED */ MCS_query_registry(t_key, &t_value, &t_type, &t_error);

	if (*t_value != nil && !MCValueIsEmpty(*t_value))
	{
		MCAutoStringRef t_string;
		/* UNCHECKED */ ctxt . ConvertToString(*t_value, &t_string);
		MCAutoStringRef t_string_mutable;
		MCStringMutableCopy(*t_string, &t_string_mutable);
		/* UNCHECKED */ MCStringFindAndReplaceChar(*t_string_mutable, ' ', ',', kMCCompareExact);
		/* UNCHECKED */ parsecolor(*t_string_mutable, t_colors . hilite_color);
	}
	
	t_colors . accent_color = t_colors . hilite_color;
	MCInterfaceChangeSystemColors(t_colors);
	
	//-- tperry 8th November 2025: Set colors based on dark/light mode at startup
	// Use system colors instead of registry values
	MCWin32UpdateSystemColors();
	
	SetBkMode(f_dst_dc, OPAQUE);
	SetBkColor(f_dst_dc, MCColorGetPixel(black_pixel));
	SetTextColor(f_dst_dc, MCColorGetPixel(white_pixel));
	SetBkMode(f_src_dc, OPAQUE);
	SetBkColor(f_src_dc, MCColorGetPixel(black_pixel));
	SetTextColor(f_src_dc, MCColorGetPixel(white_pixel));

	mousetimer = 0;
	grabbed = False;

	//create an invisible main window for all the dlgs, secondary windows to use as their
	//parent window, so that they will not have icons show up in the desktop taskbar
	//use video class window which has it's own DC
	invisiblehwnd = CreateWindowA(MC_WIN_CLASS_NAME, "MCdummy",
	                             WS_POPUP, 0, 0, 8, 8,
	                             NULL, NULL, MChInst, NULL);
	mutex = CreateMutexA(NULL, False, NULL);

	MCInterfaceSetBlinkRate(ctxt, GetCaretBlinkTime());
	MCInterfaceSetDoubleTime(ctxt, GetDoubleClickTime());
	opened++;

	/* Fetch any system metrics we need which are updated on WM_SETTINGCHANGE or 
	 * WM_DISPLAYCHANGE. */
	updatemetrics();

	MCInterfaceChangeWindowBoundingRect(getdisplays() . get_main() . workarea);
	owndnd = False;

	// The System and Input codepages are used to translate input characters.
	// A keyboard layout will present characters via WM_CHAR in the
	// input_codepage, while LiveCode is running in the system_codepage.
	//
	system_codepage = GetACP();

	char t_info[8];
	t_info[0] = '\0';
	GetLocaleInfoA(MAKELCID(LOWORD(GetKeyboardLayout(NULL)), SORT_DEFAULT), LOCALE_IDEFAULTANSICODEPAGE, t_info, 8);
	input_codepage = atoi(t_info);

	// OK-2007-08-03 : Bug 5265
	input_default_keyboard = GetKeyboardLayout(0);

	// Make sure we initialize the dragDelta property
	MCInterfaceSetDragDelta(ctxt, MCU_max(GetSystemMetrics(SM_CYDRAG), GetSystemMetrics(SM_CXDRAG)));

	// MW-2009-12-10: Colorspace support
	PROFILE t_profile_info;
	t_profile_info . dwType = PROFILE_FILENAME;
	t_profile_info . pProfileData = "sRGB Color Space Profile.icm";
	t_profile_info . cbDataSize = strlen((char *)t_profile_info . pProfileData) + 1;
	m_srgb_profile = OpenColorProfileA(&t_profile_info, PROFILE_READ, FILE_SHARE_READ, OPEN_EXISTING);

	return True;
}

Boolean MCScreenDC::close(Boolean force)
{
	if (m_srgb_profile != nil)
	{
		CloseColorProfile(m_srgb_profile);
		m_srgb_profile = nil;
	}

	if (f_has_icon)
		configurestatusicon(0, nil, nil);

	disablebackdrop();
	finalisebackdrop();

	DeleteDC(f_src_dc);
	DeleteDC(f_dst_dc);

	if (m_printer_dc != NULL)
		DeleteDC(m_printer_dc);

	delete vis;
	opened = False;

	if (mousetimer != 0)
		if (MCLegacyUsesLowResolutionTimers())
			KillTimer(NULL, mousetimer);
		else
			timeKillEvent(mousetimer);
	timeEndPeriod(1);
	opened = 0;

	DestroyWindow(invisiblehwnd);
	invisiblehwnd = NULL;

	return True;
}

MCNameRef MCScreenDC::getdisplayname()
{
	return MCN_local_win32;
}

void MCScreenDC::grabpointer(Window w)
{
	if (MCModeMakeLocalWindows())
	{
		if (w != nil)
			SetCapture((HWND)w->handle.window);
		grabbed = True;
	}
}

void MCScreenDC::ungrabpointer()
{
	if (MCModeMakeLocalWindows())
	{
		grabbed = False;
		ReleaseCapture();
	}
}

uint2 MCScreenDC::getwidthmm()
{
	HDC winhdc = GetDC(NULL);
	uint2 widthmm = (uint2)GetDeviceCaps(winhdc, HORZSIZE);
	ReleaseDC(NULL, winhdc);
	return widthmm;
}

uint2 MCScreenDC::getheightmm()
{
	HDC winhdc = GetDC(NULL);
	uint2 heightmm = (uint2)GetDeviceCaps(winhdc, VERTSIZE);
	ReleaseDC(NULL, winhdc);
	return heightmm;
}

uint2 MCScreenDC::getdepth()
{
	return 32;
}

uint2 MCScreenDC::getmaxpoints()
{ //max points defined in a polygon
	return MAX_POINT_IN_POLYGON;
}

uint2 MCScreenDC::getvclass()
{
	return DirectColor;
}

void MCScreenDC::setcmap(MCStack *sptr)
{}

void MCScreenDC::sync(Window w)
{
	GdiFlush();
}

static BOOL IsRemoteSession(void)
{
   return GetSystemMetrics(SM_REMOTESESSION);
}

void MCScreenDC::beep()
{
	bool t_use_internal = false ;
	if ( m_sound_internal != NULL ) 
		t_use_internal = (MCString(m_sound_internal) == "internal") == True;
	
	if ( t_use_internal || IsRemoteSession())
		Beep(beeppitch, beepduration);
	else 
		MessageBeep(-1);
}

void MCScreenDC::setgraphicsexposures(Boolean on, MCStack *sptr)
{
	exposures = on;
}

void MCScreenDC::copyarea(Drawable s, Drawable d, int2 depth, int2 sx, int2 sy,
                          uint2 sw, uint2 sh, int2 dx, int2 dy, uint4 rop)
{
	if (s == DNULL || d == DNULL)
		return;

	if (s == d && s->type == DC_WINDOW)
	{
		RECT wrect;
		wrect.left = sx;
		wrect.top = sy;
		wrect.right = sx + sw;
		wrect.bottom = sy + sh;
		if (ScrollWindowEx((HWND)s->handle.window, dx - sx, dy - sy, &wrect, NULL, NULL,
		                   NULL, exposures ? SW_INVALIDATE : 0) == COMPLEXREGION)
			expose();
	}
	else
	{
		HDC t_src_dc, t_dst_dc;
		HGDIOBJ t_old_src, t_old_dst;

		if (s -> type == DC_WINDOW)
			t_src_dc = GetDC((HWND)s -> handle . window); // Released
		else
			t_old_src = SelectObject(f_src_dc, s -> handle . pixmap), t_src_dc = f_src_dc;

		if (d -> type == DC_WINDOW)
			t_dst_dc = GetDC((HWND)d -> handle . window); // Released
		else
			t_old_dst = SelectObject(f_dst_dc, d -> handle . pixmap), t_dst_dc = f_dst_dc;

		BitBlt(t_dst_dc, dx, dy, sw, sh, t_src_dc, sx, sy, image_inks[rop]);

		if (d -> type == DC_WINDOW)
			ReleaseDC((HWND)d -> handle . window, t_dst_dc);
		else
			SelectObject(f_dst_dc, t_old_dst);

		if (s -> type == DC_WINDOW)
			ReleaseDC((HWND)s -> handle . window, t_src_dc);
		else
			SelectObject(f_src_dc, t_old_src);
	}
}

static void fixdata(uint4 *bits, uint2 width, uint2 height)
{
	uint4 mask = width == 16 ? 0xFFFF0000 : 0xFF000000;
	while (height--)
		*bits++ |= mask;
}

void MCScreenDC::getbeep(uint4 property, int4& r_value)
{
	switch (property)
	{
	case P_BEEP_LOUDNESS:
		r_value = 100;
		break;
	case P_BEEP_PITCH:
		r_value = beeppitch;
		break;
	case P_BEEP_DURATION:
		r_value = beepduration;
		break;
	}
}

void MCScreenDC::setbeep(uint4 which, int4 beep)
{
	switch (which)
	{
	case P_BEEP_LOUDNESS:
		break;
	case P_BEEP_PITCH:
		if (beep == -1)
			beeppitch = 1440;
		else
			beeppitch = beep;
		break;
	case P_BEEP_DURATION:
		if (beep == -1)
			beepduration = 1000;
		else
			beepduration = beep;
		break;
	}
}

MCNameRef MCScreenDC::getvendorname(void)
{
	return MCN_win32;
}

uint2 MCScreenDC::getpad()
{
	return 32;
}

Window MCScreenDC::getroot()
{
	static Meta::static_ptr_t<_Drawable> mydrawable;
	if (mydrawable == DNULL)
		mydrawable = new (nothrow) _Drawable;
	mydrawable->type = DC_WINDOW;
	mydrawable->handle.window = (MCSysWindowHandle)GetDesktopWindow();
	return mydrawable;
}

// MW-2014-02-20: [[ Bug 11811 ]] Updated to scale snapshot to requested size.
void MCScreenDC::settaskbarstate(bool p_visible)
{
	HWND taskbarwnd = FindWindowA("Shell_traywnd", "");
	SetWindowPos(taskbarwnd, 0, 0, 0, 0, 0, SWP_NOACTIVATE | (p_visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));

	if (MCOSVersionGetCurrent() >= MCOSVersionMake(6,0,0))
	{
		HWND t_start_window;
		t_start_window = FindWindowExA(NULL, NULL, "Button", "Start");
		SetWindowPos(t_start_window, 0, 0, 0, 0, 0, SWP_NOACTIVATE | (p_visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
		if (p_visible)
		{
			InvalidateRect(t_start_window, NULL, TRUE);
			UpdateWindow(t_start_window);
		}
	}

	// Don't notify or update fonts when changing titlebar visibility
	processdesktopchanged(false, false);
}

void MCScreenDC::showtaskbar()
{
	if (!taskbarhidden && !backdrop_active) //if the menu bar is already showing, bail out
		return;

	taskbarhidden = False;
	settaskbarstate(true);
}

void MCScreenDC::hidetaskbar()
{
	if (taskbarhidden && !backdrop_active)
		return;

	taskbarhidden = True;
	settaskbarstate(false);
}

// MW-2006-05-26: [[ Bug 3642 ]] Changed global allocation routines to use malloc
HRGN MCScreenDC::BitmapToRegion(MCImageBitmap *p_bitmap)
{
	HRGN hRgn = NULL;

	if (p_bitmap)
	{
		// For better performances, we will use the ExtCreateRegion() function
		// to create the region. This function take a RGNDATA structure on
		// entry. We will add rectangles by amount of ALLOC_UNIT number in
		// this structure.
#define ALLOC_UNIT 100

		DWORD maxRects = ALLOC_UNIT;
		RGNDATA *pData;
		pData = (RGNDATA *)malloc(sizeof(RGNDATAHEADER) + (sizeof(RECT) * maxRects));
		if (pData == NULL)
			goto no_mem_error;

		pData->rdh.dwSize = sizeof(RGNDATAHEADER);
		pData->rdh.iType = RDH_RECTANGLES;
		pData->rdh.nCount = pData->rdh.nRgnSize = 0;
		SetRect(&pData->rdh.rcBound, MAXLONG, MAXLONG, 0, 0);

		// Scan each bitmap row from top to bottom
		uint8_t *t_src_ptr = (uint8_t*)p_bitmap->data;
		for (int y = 0; y < p_bitmap->height; y++)
		{
			uint32_t *t_src_row = (uint32_t*)t_src_ptr;
			// Scan each bitmap pixel from left to right
			for (int x = 0; x < p_bitmap->width; x++)
			{
				// Search for a continuous range of "non transparent pixels"
				int x0 = x;
				uint32_t *t_src_pixel = t_src_row + x;
				while (x < p_bitmap->width)
				{
					uint8_t t_alpha = *t_src_pixel++ >> 24;
					if (t_alpha == 0)
						// This pixel is "transparent"
						break;
					x++;
				}

				if (x > x0)
				{
					// Add the pixels (x0, y) to (x, y+1) as a new
					// rectangle in the region
					if (pData->rdh.nCount >= maxRects)
					{
						maxRects += ALLOC_UNIT;
						pData = (RGNDATA *)realloc(pData, sizeof(RGNDATAHEADER) + (sizeof(RECT) * maxRects));
						if (pData == NULL)
							goto no_mem_error;
					}
					RECT *pr = (RECT *)&pData->Buffer;
					SetRect(&pr[pData->rdh.nCount], x0, y, x, y+1);
					if (x0 < pData->rdh.rcBound.left)
						pData->rdh.rcBound.left = x0;
					if (y < pData->rdh.rcBound.top)
						pData->rdh.rcBound.top = y;
					if (x > pData->rdh.rcBound.right)
						pData->rdh.rcBound.right = x;
					if (y+1 > pData->rdh.rcBound.bottom)
						pData->rdh.rcBound.bottom = y+1;
					pData->rdh.nCount++;

					// On Windows98, ExtCreateRegion() may fail if the
					// number of rectangles is too large (ie: >
					// 4000). Therefore, we have to create the region by
					// multiple steps.
					if (pData->rdh.nCount == 2000)
					{
						HRGN h = ExtCreateRegion(NULL, sizeof(RGNDATAHEADER)
						                         + (sizeof(RECT) * maxRects), pData);
						if (hRgn)
						{
							CombineRgn(hRgn, hRgn, h, RGN_OR);
							DeleteObject(h);
						}
						else
							hRgn = h;
						pData->rdh.nCount = 0;
						SetRect(&pData->rdh.rcBound, MAXLONG, MAXLONG, 0, 0);
					}
				}
			}

			// Go to next row
			t_src_ptr += p_bitmap->stride;
		}

		// Create or extend the region with the remaining rectangles
		HRGN h = ExtCreateRegion(NULL, sizeof(RGNDATAHEADER)
		                         + (sizeof(RECT) * maxRects), pData);
		if (hRgn)
		{
			CombineRgn(hRgn, hRgn, h, RGN_OR);
			DeleteObject(h);
		}
		else
			hRgn = h;

		// Clean up
no_mem_error:
		if (pData != NULL)
			free(pData);
		else if (hRgn != NULL)
		{
			DeleteObject(hRgn);
			hRgn = NULL;
		}
	}


	return hRgn;
}

void MCScreenDC::enactraisewindows(void)
{
}


////////////////////////////////////////////////////////////////////////////////
