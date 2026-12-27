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
#include "graphicscontext.h"
#include "image.h"
#include "interface-settings.h"
#include "mode.h"
#include "stack.h"
#include "stacklst.h"

#include "w32dc.h"

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::enablebackdrop(bool p_hard)
{
	if (!MCModeMakeLocalWindows())
		return;
	
	bool t_error;
	t_error = false;
	
	if (p_hard && backdrop_hard)
		return;

	if (!p_hard && backdrop_active)
		return;
	
	if (p_hard)
		backdrop_hard = true;
	else
		backdrop_active = True;
		
	if (backdrop_window != NULL)
	{
		finalisebackdrop();
		backdrop_window = NULL;
	}

	if (backdrop_window == NULL)
		t_error = !initialisebackdrop();
	
	if (!t_error)
	{
		InvalidateRect(backdrop_window, NULL, TRUE);
		ShowWindow(backdrop_window, SW_SHOW);
	}
	else
	{
		backdrop_active = false;
		finalisebackdrop();
	}
}

void MCScreenDC::disablebackdrop(bool p_hard)
{
	if (!MCModeMakeLocalWindows())
		return;
	
	if (!backdrop_hard && p_hard)
		return;

	if (!backdrop_active && !p_hard)
		return;

	if (p_hard)
		backdrop_hard = false;
	else
		backdrop_active = False;

	if (!backdrop_active && !backdrop_hard)
	{
		ShowWindow(backdrop_window, SW_HIDE);
	}
	else
		InvalidateRect(backdrop_window, NULL, TRUE);
}

// MM-2014-04-08: [[ Bug 12058 ]] Update prototype to take a MCPatternRef.
void MCScreenDC::configurebackdrop(const MCColor& p_colour, MCPatternRef p_pattern, MCImage *p_badge)
{
	if (backdrop_badge != p_badge || backdrop_pattern != p_pattern || backdrop_colour . red != p_colour . red || backdrop_colour . green != p_colour . green || backdrop_colour . blue != p_colour . blue)
	{
		backdrop_badge = p_badge;
		backdrop_pattern = p_pattern;
		backdrop_colour = p_colour;
	
		if (backdrop_active || backdrop_hard)
			InvalidateRect(backdrop_window, NULL, TRUE);
	}
}

void MCScreenDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
}

bool MCScreenDC::initialisebackdrop(void)
{
	MCDisplay t_display = getdisplays() . get_main();

	MCRectangle t_rect;

	// MW-2012-10-08: [[ Bug 10286 ]] If the taskbar is hidden then show it and then
	//   present the backdrop as fullscreen.
	if (taskbarhidden)
	{
		settaskbarstate(true);
		taskbarhidden = false;
		t_rect = t_display.viewport;
	}
	else
	{
		t_rect = t_display.workarea;
		if (t_rect.height == t_display.viewport . height)
			t_rect.height -= 2;
	}

	// IM-2014-04-17: [[ Bug 12223 ]] Record the backdrop rect and scale
	m_backdrop_rect = MCRectangleMake(0, 0, t_rect.width, t_rect.height);
	m_backdrop_scale = t_display.pixel_scale;

	// IM-2014-04-17: [[ Bug 12223 ]] Convert window rect to screen coords
	t_rect = logicaltoscreenrect(m_backdrop_rect);

	backdrop_window = CreateWindowExA(0, MC_BACKDROP_WIN_CLASS_NAME, "", WS_POPUP, t_rect . x, t_rect . y, t_rect . width, t_rect . height, invisiblehwnd, NULL, MChInst, NULL);

	return true;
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
		MCGContextAddRectangle(t_context, MCRectangleToMCGRectangle(m_backdrop_rect));
		MCGContextFill(t_context);

		if (backdrop_badge != NULL && backdrop_hard)
		{
			MCContext *t_gfxcontext = nil;
			t_success = nil != (t_gfxcontext = new (nothrow) MCGraphicsContext(t_context));

			if (t_success)
			{
				MCRectangle t_rect;
				t_rect = backdrop_badge -> getrect();
				backdrop_badge -> drawme(t_gfxcontext, 0, 0, t_rect . width, t_rect . height, 32, m_backdrop_rect.height - 32 - t_rect . height, t_rect . width, t_rect . height);
			}

			delete t_gfxcontext;
		}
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

void MCScreenDC::hidebackdrop(Boolean p_hide)
{
	if (!MCInterfaceWindowSettings() . hide_backdrop)
		return;

	if (!backdrop_active && !backdrop_hard)
		return;

	if (p_hide && IsWindowVisible(backdrop_window))
		ShowWindow(backdrop_window, SW_HIDE);
	else if (!p_hide && !IsWindowVisible(backdrop_window))
		SetWindowPos(backdrop_window, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
}

////////////////////////////////////////////////////////////////////////////////

LRESULT CALLBACK MCBackdropWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	uint4 mbutton;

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
			if (MCtopstackptr != NULL && MCtopstackptr -> getwindow() != NULL && IsWindowVisible((HWND)MCtopstackptr -> getwindow() -> handle . window))
				SetActiveWindow((HWND)MCtopstackptr -> getwindow() -> handle . window);
			else
			{
				MCStacknode *t_node;
				t_node = MCstacks -> topnode();
				do
				{
					if (t_node -> getstack() -> getwindow() != NULL && IsWindowVisible((HWND)t_node -> getstack() -> getwindow() -> handle . window))
					{
						SetActiveWindow((HWND)t_node -> getstack() -> getwindow() -> handle . window);
						break;
					}

					t_node = t_node -> next();
				}
				while(t_node != MCstacks -> topnode());
			}

			if (msg == WM_LBUTTONDOWN)
				mbutton = 1;
			else if (msg = WM_MBUTTONDOWN)
				mbutton = 2;
			else
				mbutton = 3;
			MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_down_in_backdrop, mbutton);
		return 0;
	
		case WM_LBUTTONUP:
		case WM_MBUTTONUP:
		case WM_RBUTTONUP:
			if (msg == WM_LBUTTONUP)
				mbutton = 1;
			else if (msg = WM_MBUTTONUP)
				mbutton = 2;
			else
				mbutton = 3;
			MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_up_in_backdrop, mbutton);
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
