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

// The mouse: where it is, which of its buttons are down, and the messages of Windows
// about it

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "util.h"
#include "graphics_util.h"
#include "debug.h"
#include "osspec.h"

#include "globals.h"
#include "inputstate.h"
#include "interface-settings.h"

#include "w32dc.h"

#define LEAVE_CHECK_INTERVAL 500

Boolean tripleclick;

Boolean MCScreenDC::istripleclick()
{
	return tripleclick;
}

void MCScreenDC::platform_querymouse(int2 &x, int2 &y)
{
	POINT p;
	if (GetCursorPos(&p))
	{
		MCPoint t_loc;
		t_loc = MCPointMake(p.x, p.y);

		// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
		t_loc = screentologicalpoint(t_loc);

		x = t_loc.x;
		y = t_loc.y;
	}
}

void MCScreenDC::platform_setmouse(int2 x, int2 y)
{
	MCPoint t_loc;
	t_loc = MCPointMake(x, y);

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	t_loc = logicaltoscreenpoint(t_loc);

	SetCursorPos(t_loc.x, t_loc.y);
}

Boolean MCScreenDC::getmouse(uint2 button, Boolean& r_abort)
{
	static real8 lasttime;
	real8 newtime = clocktime();
	real8 sr = (real8)9.0 / 1000.0;
	if ((newtime - lasttime) < sr)
	{
		r_abort = MCscreen->wait(sr, False, False);
		if (r_abort)
			return False;
	}
	else
		r_abort = False;
	lasttime = newtime;

	// (what Windows calls the right button is the first one when they are swapped)
	bool t_swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
	const int t_keys[] = {t_swapped ? VK_RBUTTON : VK_LBUTTON, VK_MBUTTON, t_swapped ? VK_LBUTTON : VK_RBUTTON};
	uint2 t_buttons = button >= 1 && button <= 3 ? 1 << (button - 1) : 7;
	for (int i = 0; i < 3; i++)
		if ((t_buttons & (1 << i)) != 0 && (GetAsyncKeyState(t_keys[i]) & 0x8000) != 0)
			return True;

	// A script that has seen for itself that the button is up is not told of it once more.
	// It never was: old scripts have a handler of mouseDown that looks until then, and one
	// of mouseUp for other cases.
	m_mouse.seenup |= t_buttons;
	MCInputRemoveButtons(t_buttons & ~m_mouse.down);
	return False;
}

////////////////////////////////////////////////////////////////////////////////

void CALLBACK mouseproc(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR dw1, DWORD_PTR dw2)
{
	MCScreenDC *pms = (MCScreenDC *)MCscreen;
	pms->setmousetimer(0);
	PostMessageA(pms->getinvisiblewindow(), WM_APP, 0, 0);
}

// Looks again in a while whether the mouse is still in the window (HandleLeaveCheck)
void MCScreenDC::startleavecheck(void)
{
	setmousetimer(timeSetEvent(LEAVE_CHECK_INTERVAL, 100,
	                           mouseproc, 0, TIME_ONESHOT));
}

// Where in the window the mouse was at the message
static MCPoint mouse_loc(const MSG& p_message)
{
	// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
	return MCscreen->screentologicalpoint(MCPointMake(LOWORD(p_message.lParam), HIWORD(p_message.lParam)));
}

// It is over a part of a window: which cursor is it to have?
bool MCScreenDC::HandleSetCursor(const MSG& p_message)
{
	if (m_event.live && !isgrabbed() && LOWORD(p_message.lParam) != HTCLIENT)
		return false;

	MCStack *omousestack = MCInputGetMouseStack();
	MCWindowsDrawable t_window(p_message.hwnd);
	MCInputSetMouseStack(MCdispatcher->findstackd(&t_window));
	if (MCInputGetMouseStack())
	{
		MCInputGetMouseStack()->resetcursor(True);
		if (getmousetimer() == 0)
			startleavecheck();
	}
	if (MCInputGetMouseStack() != omousestack)
	{
		if (omousestack != NULL && omousestack != MCDebugger::GetTraceStack())
			omousestack->munfocus();
		if (MCInputGetMouseStack() && MCInputGetMouseStack() != MCDebugger::GetTraceStack())
			MCInputGetMouseStack()->enter();
	}
	return true;
}

// Another window gets what the mouse does from now on
void MCScreenDC::HandleCaptureChanged(const MSG& p_message)
{
	if (!m_event.live || !isgrabbed())
		return;

	MCWindowsDrawable t_window(p_message.hwnd);
	MCStack *sptr = MCdispatcher->findstackd(&t_window);
	if (sptr != NULL)
	{
		if (m_mouse.lastdown != 0)
			sptr->mup(m_mouse.lastdown, false);
		Boolean oldlock = MClockmessages;
		MClockmessages = True;
		sptr->kdown(MCSTR("\x1B"), XK_Escape);
		sptr->kup(MCSTR("\x1B"), XK_Escape);
		MClockmessages = oldlock;
		sptr->munfocus();
		setgrabbed(False);
		m_event.handled = True;
	}
	m_mouse.capturehwnd = NULL;
}

// Windows has a menu or a message of its own to show, so an open menu closes
void MCScreenDC::HandleCancelMode(const MSG& p_message)
{
	if (!isgrabbed())
		return;

	MCWindowsDrawable t_window(p_message.hwnd);
	Boolean oldlock = MClockmessages;
	MClockmessages = True;
	MCdispatcher->wkdown(&t_window, MCSTR("\x1B"), XK_Escape);
	MCdispatcher->wkup(&t_window, MCSTR("\x1B"), XK_Escape);
	MClockmessages = oldlock;
	m_event.handled = True;
	setgrabbed(False);
	MCInputSetMouseLoc(-1, -1); // prevent button msg from reopening menu
	MCdispatcher->wmfocus(&t_window, MCInputGetMouseX(), MCInputGetMouseY());
}

bool MCScreenDC::HandleMouseMove(const MSG& p_message)
{
	bool t_in_title_bar;
	t_in_title_bar = p_message.message == WM_NCMOUSEMOVE;

	MCPoint t_mouseloc;
	t_mouseloc = mouse_loc(p_message);

	// IM-2013-09-23: [[ FullscreenMode ]] Update mouseloc with MCscreen getters & setters
	MCStack *t_old_mousestack;
	MCPoint t_old_mouseloc;
	MCscreen->getmouseloc(t_old_mousestack, t_old_mouseloc);
	if (t_old_mouseloc.x == t_mouseloc.x && t_old_mouseloc.y == t_mouseloc.y)
		return !t_in_title_bar;

	MCscreen->setmouseloc(t_old_mousestack, t_mouseloc);
	if (!m_event.dispatch)
	{
		queueevent(p_message);
		return !t_in_title_bar;
	}

	MCWindowsDrawable t_window(p_message.hwnd);
	if (!t_in_title_bar)
		MCscreen->setmouseloc(MCdispatcher->findstackd(&t_window), t_mouseloc);
	if (MCWindowsIsTraceWindow(p_message.hwnd))
		return !t_in_title_bar;

	if (t_old_mousestack != NULL && MCInputGetMouseStack() != t_old_mousestack)
		t_old_mousestack->munfocus();
	if (!t_in_title_bar)
	{
		MCPoint t_clickloc;
		MCStack *t_stackptr;
		MCscreen->getclickloc(t_stackptr, t_clickloc);

		// (a handler that waits for messages lets later ones go first, and what they
		// say of the mouse is newer then: a press at another place begins no drag here)
		uint4 t_told = ++m_mouse.told;
		MCdispatcher->wmfocus(&t_window, t_mouseloc.x, t_mouseloc.y);
		if (t_told == m_mouse.told && m_mouse.capturehwnd != NULL && MCInputGetButtons() != 0 && !m_mouse.dragclick && (MCU_abs(t_mouseloc.x - t_clickloc.x) >= MCInterfacePointerSettings() . drag_delta || MCU_abs(t_mouseloc.y - t_clickloc.y) >= MCInterfacePointerSettings() . drag_delta))
		{
			m_mouse.dragclick = True;
			MCdispatcher -> wmdrag(&t_window);
		}
	}
	else
		if (MCInputGetMouseStack())
			MCInputGetMouseStack()->munfocus();
	m_event.handled = True;
	return !t_in_title_bar;
}

// Whether the mouse is still in the window that it was in (every half a second)
void MCScreenDC::HandleLeaveCheck(void)
{
	if (MCInputGetMouseStack() && MCdispatcher->getmenu() == NULL)
	{
		// IM-2014-04-17: [[ Bug 12227 ]] Convert logical stack rect to screen coords when testing for mouse intersection
		// IM-2014-08-01: [[ Bug 13058 ]] Use stack view rect to get logical window rect
		MCRectangle t_rect;
		t_rect = logicaltoscreenrect(MCInputGetMouseStack()->view_getrect());

		POINT p;
		if (!GetCursorPos(&p)
		        || !MCU_point_in_rect(t_rect,
		                              (int2)p.x, (int2)p.y))
		{
			if (MCInputGetMouseStack() != MCDebugger::GetTraceStack())
				MCInputGetMouseStack()->munfocus();
		}
		else
			startleavecheck();
	}
	m_event.handled = True;
}

void MCScreenDC::HandleTimer(void)
{
	m_event.handled = True;
	if (MCInputGetMouseStack() && MCdispatcher->getmenu() == NULL)
	{
		int2 x, y;
		querymouse(x, y);
		MCRectangle rect;
		if (getwindowgeometry(MCInputGetMouseStack()->getw(), rect)
		        && m_mouse.capturehwnd == NULL && !getgrabbed()
		        && !MCU_point_in_rect(rect, x, y))
		{
			MCInputGetMouseStack()->munfocus();
			MCInputSetMouseStack(nil);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

bool MCWindowsGetButton(UINT p_message, uint2& r_button, bool& r_down, bool& r_twice)
{
	static const struct
	{
		UINT message;
		uint2 button;
		bool down;
		bool twice;
	}
	s_messages[] =
	{
		{WM_LBUTTONDOWN, 1, true, false},
		{WM_LBUTTONDBLCLK, 1, true, true},
		{WM_LBUTTONUP, 1, false, false},
		{WM_MBUTTONDOWN, 2, true, false},
		{WM_MBUTTONDBLCLK, 2, true, true},
		{WM_MBUTTONUP, 2, false, false},
		{WM_RBUTTONDOWN, 3, true, false},
		{WM_RBUTTONDBLCLK, 3, true, true},
		{WM_RBUTTONUP, 3, false, false},
	};

	for (const auto& t_message : s_messages)
		if (t_message.message == p_message)
		{
			r_button = t_message.button;
			r_down = t_message.down;
			r_twice = t_message.twice;
			return true;
		}
	return false;
}

static void set_bits(uint2& x_state, uint2 p_bits, bool p_on)
{
	if (p_on)
		x_state |= p_bits;
	else
		x_state &= ~p_bits;
}

// What scripts are told of the buttons that are down
static void tell_bits(uint2 p_bits, bool p_on)
{
	if (p_on)
		MCInputAddButtons(p_bits);
	else
		MCInputRemoveButtons(p_bits);
}

void MCScreenDC::tellbutton(UINT p_message)
{
	uint2 t_button;
	bool t_down, t_twice;
	if (!MCWindowsGetButton(p_message, t_button, t_down, t_twice))
		return;
	tell_bits(1 << (t_button - 1), t_down);
	set_bits(m_mouse.doubledown, 1 << (t_button - 1), t_twice);
}

void MCScreenDC::HandleButton(const MSG& p_message)
{
	uint2 button;
	bool down, twice;
	if (!MCWindowsGetButton(p_message.message, button, down, twice))
		return;
	uint2 t_bit = 1 << (button - 1);

	// While a button is down, the window gets what the mouse does outside of it, too
	if (m_event.live && !isgrabbed())
	{
		if (down)
		{
			SetCapture(p_message.hwnd);
			m_mouse.capturehwnd = p_message.hwnd;
			m_mouse.lastdown = button;
		}
		else if ((p_message.wParam & (MK_LBUTTON | MK_MBUTTON | MK_RBUTTON)) == 0)
		{
			ReleaseCapture();
			m_mouse.capturehwnd = NULL;
		}
	}
	if (m_event.live && !down)
		m_mouse.lastdown = 0;

	set_bits(m_mouse.down, t_bit, down);
	if (!m_event.dispatch)
	{
		if ((m_mouse.seenup & t_bit) != 0)
			tell_bits(t_bit, down);
		queueevent(p_message);
		return;
	}

	m_mouse.told++;
	m_mouse.seenup &= ~t_bit;
	bool t_was_twice = (m_mouse.doubledown & t_bit) != 0;
	tellbutton(p_message.message);

	if (!MCWindowsIsTraceWindow(p_message.hwnd))
	{
		MCWindowsDrawable t_window(p_message.hwnd);
		if (twice)
			MCdispatcher->wdoubledown(&t_window, button);
		else if (down)
		{
			MCPoint t_mouseloc;
			t_mouseloc = mouse_loc(p_message);
			tripleclick = m_mouse.doubleclick == button && MCInputGetEventTime() - m_mouse.clicktime < MCInterfacePointerSettings() . double_time
			        && MCU_abs(MCInputGetClickX() - t_mouseloc.x) < MCInterfacePointerSettings() . double_delta
			        && MCU_abs(MCInputGetClickY() - t_mouseloc.y) < MCInterfacePointerSettings() . double_delta;
			m_mouse.doubleclick = 0;
			// IM-2013-09-23: [[ FullscreenMode ]] Update clickloc with MCscreen getters & setters
			MCscreen->setclickloc(MCInputGetMouseStack(), t_mouseloc);
			m_mouse.dragclick = False;
			MCdispatcher->wmfocus(&t_window, t_mouseloc.x, t_mouseloc.y);
			MCdispatcher->wmdown(&t_window, button);
		}
		else if (t_was_twice)
		{
			m_mouse.doubleclick = button;
			m_mouse.clicktime = MCInputGetEventTime();
			MCdispatcher->wdoubleup(&t_window, button);
		}
		else
			MCdispatcher->wmup(&t_window, button);
	}
	m_event.handled = m_event.reset = True;
}

void MCScreenDC::HandleWheel(const MSG& p_message)
{
	if (MCInputGetMouseStack() == nil)
		return;

	MCObject *mfocused = MCInputGetMouseStack()->getcard()->getmfocused();
	if (mfocused == NULL)
		mfocused = MCInputGetMouseStack() -> getcard();
	if (mfocused == NULL)
		return;

	int4 val = (short)HIWORD(p_message.wParam);
	if (p_message.message == WM_MOUSEWHEEL)
	{
		if (val < 0)
			mfocused->kdown(kMCEmptyString, XK_WheelUp);
		else
			mfocused->kdown(kMCEmptyString, XK_WheelDown);
	}
	else
	{
		if (val < 0)
			mfocused->kdown(kMCEmptyString, XK_WheelLeft);
		else
			mfocused->kdown(kMCEmptyString, XK_WheelRight);
	}
}
