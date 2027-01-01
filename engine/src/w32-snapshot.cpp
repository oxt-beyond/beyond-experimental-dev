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
#include "areachoice.h"
#include "image.h"
#include "util.h"
#include "cursors.h"

#include "w32dc.h"
#include "graphics_util.h"

#include <windowsx.h>

////////////////////////////////////////////////////////////////////////////////

// The outline of what the user draws, on the screen itself
class OXTWin32AreaChoice: public OXTAreaChoice
{
public:
	OXTWin32AreaChoice(HDC p_screen)
		: m_screen(p_screen)
	{
		SetROP2(m_screen, R2_NOT);
		SelectObject(m_screen, GetStockObject(HOLLOW_BRUSH));
	}

protected:
	virtual void InvertOutline(const OXTRectangle& p_area)
	{
		Rectangle(m_screen, p_area . x, p_area . y, p_area . x + p_area . width, p_area . y + p_area . height);
	}

private:
	HDC m_screen;
};

// The window over the screens that has the mouse and the keyboard while the user draws. What
// is drawn belongs to it
LRESULT CALLBACK OXTSnapshotWindowProc(HWND hwnd, UINT msg, WPARAM wParam,
                                      LPARAM lParam)
{
	OXTWin32AreaChoice *t_choice;
	t_choice = (OXTWin32AreaChoice *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

	if (t_choice != nil && (msg == WM_LBUTTONDOWN || msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP))
	{
		POINT t_point = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
		ClientToScreen(hwnd, &t_point);

		OXTPoint t_place;
		t_place = OXTPointMake(t_point . x, t_point . y);
		if (msg == WM_LBUTTONDOWN)
			t_choice -> Press(t_place);
		else if (msg == WM_LBUTTONUP)
			t_choice -> Release(t_place);
		else
			t_choice -> Move(t_place);
		return 0;
	}

	switch (msg)
	{
	case WM_KEYDOWN:
		if (t_choice != nil && wParam == VK_ESCAPE)
			t_choice -> Cancel();
		return 0;
	case WM_SETCURSOR:
		OXTWin32SetCursor(OXTCursorsGetStandard(PI_CROSS));
		return 0;
	default:
		return DefWindowProcA(hwnd, msg, wParam, lParam);
	}
}

// The area of the screen that a user draws, in pixels. An empty one when there is none
static OXTRectangle OXTWin32LetUserDrawArea(HWND p_parent, const OXTRectangle& p_screens, HDC p_screen)
{
	// A window over all the screens that shows nothing, so that the mouse and the keyboard
	// are there and not in what lies below. (With a parent it is not in the taskbar)
	HWND t_window;
	t_window = CreateWindowExA(WS_EX_TRANSPARENT | WS_EX_TOPMOST, OXT_SNAPSHOT_WIN_CLASS_NAME, "", WS_POPUP,
		p_screens . x, p_screens . y, p_screens . width, p_screens . height, p_parent, NULL, OXThInst, NULL);
	if (t_window == NULL)
		return kOXTEmptyRectangle;

	OXTWin32AreaChoice t_choice(p_screen);
	SetWindowLongPtrW(t_window, GWLP_USERDATA, (LONG_PTR)&t_choice);
	SetWindowPos(t_window, HWND_TOPMOST, p_screens . x, p_screens . y, p_screens . width, p_screens . height,
		SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_DEFERERASE | SWP_NOREDRAW);
	SetFocus(t_window);
	OXTWin32SetCursor(OXTCursorsGetStandard(PI_CROSS));

	MSG t_message;
	while (!t_choice . IsDone() && GetMessageW(&t_message, NULL, 0, 0))
	{
		TranslateMessage(&t_message);
		DispatchMessageW(&t_message);
	}

	SetWindowLongPtrW(t_window, GWLP_USERDATA, 0);
	SetWindowPos(t_window, HWND_TOPMOST, p_screens . x, p_screens . y, p_screens . width, p_screens . height,
		SWP_HIDEWINDOW | SWP_DEFERERASE | SWP_NOREDRAW);
	DestroyWindow(t_window);

	if (!t_choice . IsDone() || t_choice . IsCancelled())
		return kOXTEmptyRectangle;
	return t_choice . GetArea();
}

// What a window shows: where it is on the screen, without its frame. False when there is no
// such window
static bool OXTWin32GetClientArea(HWND p_window, OXTRectangle& r_area)
{
	RECT t_client;
	POINT t_corner = {0, 0};
	if (!GetClientRect(p_window, &t_client) || !ClientToScreen(p_window, &t_corner))
		return false;

	r_area = OXTRectangleMake(t_corner . x, t_corner . y, t_client . right - t_client . left, t_client . bottom - t_client . top);
	return true;
}

// An image of that size of what is in an area of the screen. Nil when it can't be made
static OXTImageBitmap *OXTWin32GetImageOfScreen(HDC p_screen, const OXTRectangle& p_area, int32_t p_width, int32_t p_height)
{
	HDC t_dc;
	t_dc = OXTWin32GetScreenDestinationDC();

	HBITMAP t_picture;
	void *t_bits;
	if (!create_temporary_dib(t_dc, p_width, p_height, t_picture, t_bits))
		return nil;

	// MW-2012-09-19: [[ Bug 4173 ]] Add the 'CAPTUREBLT' flag to make sure
	//   layered windows are included.
	HGDIOBJ t_old_picture;
	t_old_picture = SelectObject(t_dc, t_picture);
	StretchBlt(t_dc, 0, 0, p_width, p_height, p_screen, p_area . x, p_area . y, p_area . width, p_area . height, CAPTUREBLT | SRCCOPY);
	SelectObject(t_dc, t_old_picture);

	OXTImageBitmap *t_image;
	t_image = nil;
	if (OXTImageBitmapCreate(p_width, p_height, t_image))
	{
		BITMAPINFOHEADER t_format;
		OXTMemoryClear(&t_format, sizeof(BITMAPINFOHEADER));
		t_format . biSize = sizeof(BITMAPINFOHEADER);
		t_format . biWidth = p_width;
		t_format . biHeight = -p_height;
		t_format . biPlanes = 1;
		t_format . biBitCount = 32;
		t_format . biCompression = BI_RGB;
		GetDIBits(t_dc, t_picture, 0, p_height, t_image -> data, (BITMAPINFO *)&t_format, DIB_RGB_COLORS);
		OXTImageBitmapSetAlphaValue(t_image, 0xFF);
	}

	DeleteObject(t_picture);
	return t_image;
}

OXTImageBitmap *OXTScreenDC::snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size)
{
	expose();

	// (Windows puts the desktop together from the windows' own pictures, always
	// since Windows 8, so it is only the whole screen that has all of them)
	HDC t_screen;
	t_screen = GetDC(NULL);

	// IM-2014-04-02: [[ Bug 12109 ]] All the screens, in their pixels, as the areas below are
	OXTRectangle t_screens;
	t_screens = logicaltoscreenrect(getdisplays() . get_bounds());

	OXTRectangle t_area, t_client;
	t_area = kOXTEmptyRectangle;
	if (window == 0)
	{
		if (r . x == -32768)
		{
			// What comes for the stacks meanwhile has just come, and has not waited for its
			// turn. (So one in which a button is down has the mouse only until it is released)
			Boolean t_was_live = m_event . live;
			m_event . live = True;
			t_area = OXTWin32LetUserDrawArea(invisiblehwnd, t_screens, t_screen);
			m_event . live = t_was_live;
		}
		else
			t_area = logicaltoscreenrect(r);
	}
	else if (OXTWin32GetClientArea((HWND)(uintptr_t)window, t_client))
	{
		if (r . x == -32768)
			t_area = t_client;
		else
			t_area = OXTRectangleOffset(logicaltoscreenrect(r), t_client . x, t_client . y);
	}

	// IM-2014-04-02: [[ Bug 12109 ]] Convert screen coords back to logical
	t_area = OXTU_intersect_rect(t_area, t_screens);
	r = screentologicalrect(t_area);

	OXTImageBitmap *t_image;
	t_image = nil;
	if (r . width != 0 && r . height != 0)
	{
		if (size != nil)
			t_image = OXTWin32GetImageOfScreen(t_screen, t_area, size -> x, size -> y);
		else
			t_image = OXTWin32GetImageOfScreen(t_screen, t_area, r . width, r . height);
	}

	ReleaseDC(NULL, t_screen);
	return t_image;
}
