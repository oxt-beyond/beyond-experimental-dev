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

// The backdrop on Windows: the colour or the picture behind all stacks

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "cursors.h"
#include "globals.h"
#include "graphics_util.h"
#include "interface-settings.h"
#include "stack.h"
#include "stacklst.h"

#include "w32dc.h"

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::enablebackdrop(void)
{
	if (backdrop_active)
		return;
	
	// (it is made anew each time: the taskbar and the screen may be others by now)
	finalisebackdrop();
	initialisebackdrop();
	backdrop_active = true;

	HWND t_active;
	t_active = GetActiveWindow();
	if (t_active == NULL || !IsWindowVisible(t_active))
	{
		// Nothing of the program has the keyboard: it comes to the front with its backdrop
		ShowWindow(backdrop_window, SW_SHOW);
		return;
	}

	// The window that has the keyboard keeps it. All stacks come to the front, and the backdrop
	// behind them
	WINDOWPOS t_info = {};
	t_info . hwnd = backdrop_window;
	t_info . hwndInsertAfter = HWND_TOP;
	t_info . flags = SWP_NOMOVE | SWP_NOSIZE;
	restackwindows(backdrop_window, WM_WINDOWPOSCHANGING, 0, (LPARAM)&t_info);
	ShowWindow(backdrop_window, SW_SHOWNA);
}

void MCScreenDC::disablebackdrop(void)
{
	if (!backdrop_active)
		return;

	backdrop_active = false;
	ShowWindow(backdrop_window, SW_HIDE);
}

// MM-2014-04-08: [[ Bug 12058 ]] Update prototype to take a MCPatternRef.
void MCScreenDC::configurebackdrop(const MCColor& p_colour, MCPatternRef p_pattern)
{
	if (backdrop_pattern != p_pattern || backdrop_colour . red != p_colour . red || backdrop_colour . green != p_colour . green || backdrop_colour . blue != p_colour . blue)
	{
		backdrop_pattern = p_pattern;
		backdrop_colour = p_colour;
	
		if (backdrop_active)
			InvalidateRect(backdrop_window, NULL, TRUE);
	}
}

void MCScreenDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
}

MCRectangle MCWindowsGetRectOfBackdrop(const MCDisplay& p_main, bool p_over_taskbar)
{
	if (p_over_taskbar)
		return p_main . viewport;

	MCRectangle t_rect;
	t_rect = p_main . workarea;

	// (a taskbar that hides itself comes back when the mouse is at the edge that stays free)
	if (t_rect . height == p_main . viewport . height)
		t_rect . height -= 2;
	return t_rect;
}

void MCScreenDC::initialisebackdrop(void)
{
	// MW-2012-10-08: [[ Bug 10286 ]] If the taskbar is hidden then show it and then
	//   present the backdrop as fullscreen.
	m_backdrop_over_taskbar = taskbarhidden;
	if (taskbarhidden)
	{
		settaskbarstate(true);
		taskbarhidden = false;
	}

	backdrop_window = CreateWindowExA(0, MC_BACKDROP_WIN_CLASS_NAME, "", WS_POPUP, 0, 0, 0, 0, invisiblehwnd, NULL, MChInst, NULL);
	placebackdrop();
}

void MCScreenDC::placebackdrop(void)
{
	// IM-2014-04-17: [[ Bug 12223 ]] Record the backdrop rect and scale
	MCDisplay t_main = getdisplays() . get_main();
	m_backdrop_rect = MCWindowsGetRectOfBackdrop(t_main, m_backdrop_over_taskbar);
	m_backdrop_scale = t_main . pixel_scale;

	// IM-2014-04-17: [[ Bug 12223 ]] Convert window rect to screen coords
	MCRectangle t_rect;
	t_rect = logicaltoscreenrect(m_backdrop_rect);
	SetWindowPos(backdrop_window, NULL, t_rect . x, t_rect . y, t_rect . width, t_rect . height, SWP_NOACTIVATE | SWP_NOZORDER);
	InvalidateRect(backdrop_window, NULL, TRUE);
}

void MCScreenDC::finalisebackdrop(void)
{
	if (backdrop_window != NULL)
	{
		DestroyWindow(backdrop_window);
		backdrop_window = NULL;
	}
}

void MCScreenDC::redrawbackdrop(void)
{
	bool t_success = true;

	RECT t_winrect;
	HBITMAP t_bitmap = nil;
	void *t_bits;
	MCGContextRef t_context = nil;
	uint32_t t_width, t_height;

	// IM-2014-04-17: [[ Bug 12223 ]] Account for pixelScale when drawing backdrop
	MCGAffineTransform t_transform;
	t_transform = MCGAffineTransformMakeScale(m_backdrop_scale, m_backdrop_scale);

	GetClientRect(backdrop_window, &t_winrect);
	t_width = t_winrect.right - t_winrect.left;
	t_height = t_winrect.bottom - t_winrect.top;

	t_success = create_temporary_dib(getdsthdc(), t_width, t_height, t_bitmap, t_bits);
	if (t_success)
		t_success = MCGContextCreateWithPixels(t_width, t_height, t_width * sizeof(uint32_t), t_bits, true, t_context);

	if (t_success)
	{
		MCGContextConcatCTM(t_context, t_transform);

		// MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was nearest).
		// MM-2014-04-08: [[ Bug 12058 ]] Update back_pattern to be a MCPatternRef.
		if (backdrop_pattern != nil)
		{
			MCGImageRef t_image;
			MCGAffineTransform t_pattern_transform;
			// IM-2014-05-13: [[ HiResPatterns ]] Update pattern access to use lock function
			if (MCPatternLockForContextTransform(backdrop_pattern, t_transform, t_image, t_pattern_transform))
			{
				MCGContextSetFillPattern(t_context, t_image, t_pattern_transform, kMCGImageFilterNone);
				MCPatternUnlock(backdrop_pattern, t_image);
			}
		}
		else
			MCGContextSetFillRGBAColor(t_context, backdrop_colour.red / 65535.0, backdrop_colour.green / 65535.0, backdrop_colour.blue / 65535.0, 1.0);
		MCGContextAddRectangle(t_context, MCGRectangleMake(0, 0, m_backdrop_rect . width, m_backdrop_rect . height));
		MCGContextFill(t_context);
	}

	MCGContextRelease(t_context);

	// draw to backdrop window
	HDC t_dc = nil;
	HDC t_src_dc = nil;
	if (t_success)
		t_success = nil != (t_dc = GetDC(backdrop_window));
	if (t_success)
		t_success = nil != (t_src_dc = getsrchdc());

	if (t_success)
	{
		HGDIOBJ t_old_obj;
		t_old_obj = SelectObject(t_src_dc, t_bitmap);
		BitBlt(t_dc, 0, 0, t_width, t_height, t_src_dc, 0, 0, SRCCOPY);
		SelectObject(t_src_dc, t_old_obj);
	}

	if (t_dc != nil)
		ReleaseDC(backdrop_window, t_dc);

	if (t_bitmap != nil)
		DeleteObject(t_bitmap);
}

void MCScreenDC::hidebackdrop(bool p_hide)
{
	if (!MCInterfaceWindowSettings() . hide_backdrop)
		return;

	if (!backdrop_active)
		return;

	// (the user has given the keyboard to one of the stacks when it comes back)
	if (p_hide && IsWindowVisible(backdrop_window))
		ShowWindow(backdrop_window, SW_HIDE);
	else if (!p_hide && !IsWindowVisible(backdrop_window))
		ShowWindow(backdrop_window, SW_SHOWNA);
}

////////////////////////////////////////////////////////////////////////////////

// A click on the backdrop gives the keyboard to the topStack, or else to the frontmost stack on the
// screen. Those that a dialog has disabled come last: the dialog keeps it
static void MCWindowsActivateStackOverBackdrop(void)
{
	HWND t_disabled = NULL;
	auto t_activate = [&t_disabled](Window p_window) -> bool
	{
		if (p_window == NULL || !IsWindowVisible((HWND)p_window -> handle . window))
			return false;

		if (!IsWindowEnabled((HWND)p_window -> handle . window))
		{
			if (t_disabled == NULL)
				t_disabled = (HWND)p_window -> handle . window;
			return false;
		}

		SetActiveWindow((HWND)p_window -> handle . window);
		return true;
	};

	if (MCtopstackptr . IsValid() && t_activate(MCtopstackptr -> getwindow()))
		return;

	MCStacknode *t_top = MCstacks -> topnode();
	if (t_top != NULL)
	{
		MCStacknode *t_node = t_top;
		do
		{
			if (t_activate(t_node -> getstack() -> getwindow()))
				return;
			t_node = t_node -> next();
		}
		while(t_node != t_top);
	}

	if (t_disabled != NULL)
		SetActiveWindow(t_disabled);
}

LRESULT CALLBACK MCBackdropWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch(msg)
	{
		case WM_ERASEBKGND:
		{
			((MCScreenDC *)MCscreen) -> redrawbackdrop();
		}
		return 1;

		case WM_WINDOWPOSCHANGING:
		{
			((MCScreenDC *)MCscreen) -> restackwindows(hwnd, msg, wParam, lParam);
			return DefWindowProcA(hwnd, msg, wParam, lParam);
		}

		case WM_LBUTTONDOWN:
		case WM_MBUTTONDOWN:
		case WM_RBUTTONDOWN:
			MCWindowsActivateStackOverBackdrop();
			MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_down_in_backdrop,
				msg == WM_LBUTTONDOWN ? Button1 : msg == WM_MBUTTONDOWN ? Button2 : Button3);
		return 0;
	
		case WM_LBUTTONUP:
		case WM_MBUTTONUP:
		case WM_RBUTTONUP:
			MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_up_in_backdrop,
				msg == WM_LBUTTONUP ? Button1 : msg == WM_MBUTTONUP ? Button2 : Button3);
		return 0;

		case WM_SETCURSOR:
		{
			// MW-2008-01-11: [[ Bug 4336 ]] Resize cursor sticks over backdrop on Windows
			MCscreen -> setcursor(NULL, MCCursorsChoose(MCCursorsGetDefault()));
		}
		return 0;
	}

	return DefWindowProcA(hwnd, msg, wParam, lParam);
}
