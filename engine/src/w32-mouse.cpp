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
#include "stack-window.h"
#include "card.h"
#include "util.h"
#include "graphics_util.h"
#include "debug.h"
#include "osspec.h"

#include "globals.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "interface-settings.h"

#include "w32dc.h"

#define LEAVE_CHECK_INTERVAL 500

void OXTScreenDC::platform_querymouse(int2 &x, int2 &y)
{
	POINT p;
	if (GetCursorPos(&p))
	{
		OXTPoint t_loc;
		t_loc = OXTPointMake(p.x, p.y);

		// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
		t_loc = screentologicalpoint(t_loc);

		x = t_loc.x;
		y = t_loc.y;
	}
}

void OXTScreenDC::platform_setmouse(int2 x, int2 y)
{
	OXTPoint t_loc;
	t_loc = OXTPointMake(x, y);

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	t_loc = logicaltoscreenpoint(t_loc);

	SetCursorPos(t_loc.x, t_loc.y);
}

Boolean OXTScreenDC::getmouse(uint2 button, Boolean& r_abort)
{
	static real8 lasttime;
	real8 newtime = clocktime();
	real8 sr = (real8)9.0 / 1000.0;
	if ((newtime - lasttime) < sr)
	{
		r_abort = OXTscreen->wait(sr, False, False);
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
	OXTInputRemoveButtons(t_buttons & ~m_mouse.down);
	return False;
}

////////////////////////////////////////////////////////////////////////////////

void CALLBACK mouseproc(UINT id, UINT msg, DWORD_PTR user, DWORD_PTR dw1, DWORD_PTR dw2)
{
	OXTScreenDC *pms = (OXTScreenDC *)OXTscreen;
	pms->setmousetimer(0);
	PostMessageA(pms->getinvisiblewindow(), WM_APP, 0, 0);
}

// Looks again in a while whether the mouse is still in the window (HandleLeaveCheck)
void OXTScreenDC::startleavecheck(void)
{
	setmousetimer(timeSetEvent(LEAVE_CHECK_INTERVAL, 100,
	                           mouseproc, 0, TIME_ONESHOT));
}

// Where in the window the mouse was at the message
static OXTPoint mouse_loc(const MSG& p_message)
{
	// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
	return OXTscreen->screentologicalpoint(OXTPointMake(LOWORD(p_message.lParam), HIWORD(p_message.lParam)));
}

// Takes one of the messages that were kept while the mouse rested (NULL: there is none)
static MSG take_message(MSG& x_message)
{
	MSG t_message = x_message;
	x_message.hwnd = NULL;
	return t_message;
}

// OXT-Beyond: when a window opens or closes under the mouse, or takes it for itself as a menu does, Windows
//   says where the mouse is, as it does when it has moved. While a script pressed a button somewhere, that
//   moved it from there to where the mouse itself happened to rest: the menu that the script had clicked
//   closed at once, or chose what was there, and what it dragged jumped (inherited from LiveCode).
//
// So that is kept until the script is through. Then it comes once more, as if Windows said it only now.
void OXTScreenDC::setscriptpress(bool p_presses)
{
	if (p_presses)
	{
		if (m_mouse.presses++ == 0)
			m_mouse.rests = GetCursorPos(&m_mouse.rest) != FALSE;
	}
	else if (--m_mouse.presses == 0)
		for (MSG *t_kept : {&m_mouse.restcursor, &m_mouse.restmove})
		{
			MSG t_message = take_message(*t_kept);
			if (t_message.hwnd != NULL)
				PostMessageW(t_message.hwnd, t_message.message, t_message.wParam, t_message.lParam);
		}
}

bool OXTScreenDC::restsduringpress(void)
{
	if (m_mouse.presses == 0 || !m_mouse.rests)
		return false;
	POINT t_mouse;
	if (GetCursorPos(&t_mouse) && t_mouse.x == m_mouse.rest.x && t_mouse.y == m_mouse.rest.y)
		return true;

	// It has moved, and what Windows said before is over. (A handler that hears of the press can wait for
	// somebody who uses the mouse, as in a dialog.)
	m_mouse.rests = false;
	take_message(m_mouse.restcursor);
	take_message(m_mouse.restmove);
	return false;
}

void OXTScreenDC::mouseisused(void)
{
	m_mouse.rests = false;
	MSG t_cursor = take_message(m_mouse.restcursor);
	MSG t_move = take_message(m_mouse.restmove);
	if (t_cursor.hwnd != NULL)
		HandleSetCursor(t_cursor);
	if (t_move.hwnd != NULL)
		HandleMouseMove(t_move);
}

// It is over a part of a window: which cursor is it to have?
bool OXTScreenDC::HandleSetCursor(const MSG& p_message)
{
	if (m_event.live && !isgrabbed() && LOWORD(p_message.lParam) != HTCLIENT)
		return false;

	OXTWindowsDrawable t_window(p_message.hwnd);
	OXTStack *t_stack = OXTdispatcher->findstackd(&t_window);
	if (t_stack != nil)
	{
		t_stack->resetcursor(True);
		if (getmousetimer() == 0)
			startleavecheck();
	}
	if (restsduringpress())
	{
		m_mouse.restcursor = p_message;
		return true;
	}

	OXTStack *omousestack = OXTInputGetMouseStack();
	OXTInputSetMouseStack(t_stack);
	if (OXTInputGetMouseStack() != omousestack)
	{
		// (where in this one is news then, also if it is the place of its last move)
		m_mouse.window = NULL;
		if (omousestack != NULL && omousestack != OXTDebugger::GetTraceStack())
			omousestack->munfocus();
		if (OXTInputGetMouseStack() && OXTInputGetMouseStack() != OXTDebugger::GetTraceStack())
			OXTInputGetMouseStack()->enter();
	}
	return true;
}

// Another window gets what the mouse does from now on
void OXTScreenDC::HandleCaptureChanged(const MSG& p_message)
{
	if (!m_event.live || !isgrabbed())
		return;

	OXTInputPress t_press(kOXTInputPresserMouse);
	OXTWindowsDrawable t_window(p_message.hwnd);
	OXTStack *sptr = OXTdispatcher->findstackd(&t_window);
	if (sptr != NULL)
	{
		if (m_mouse.lastdown != 0)
			sptr->mup(m_mouse.lastdown, false);
		{
			OXTMessagesLocked t_locked;
			sptr->kdown(OXTSTR("\x1B"), XK_Escape);
			sptr->kup(OXTSTR("\x1B"), XK_Escape);
		}
		sptr->munfocus();
		setgrabbed(False);
		m_event.handled = True;
	}
	m_mouse.capturehwnd = NULL;
}

// Windows has a menu or a message of its own to show, so an open menu closes
void OXTScreenDC::HandleCancelMode(const MSG& p_message)
{
	if (!isgrabbed())
		return;

	OXTWindowsDrawable t_window(p_message.hwnd);
	{
		OXTMessagesLocked t_locked;
		OXTdispatcher->wkdown(&t_window, OXTSTR("\x1B"), XK_Escape);
		OXTdispatcher->wkup(&t_window, OXTSTR("\x1B"), XK_Escape);
	}
	m_event.handled = True;
	setgrabbed(False);
	OXTInputSetMouseLoc(-1, -1); // prevent button msg from reopening menu
	OXTdispatcher->wmfocus(&t_window, OXTInputGetMouseX(), OXTInputGetMouseY());
}

bool OXTScreenDC::HandleMouseMove(const MSG& p_message)
{
	bool t_in_title_bar;
	t_in_title_bar = p_message.message == WM_NCMOUSEMOVE;

	if (restsduringpress())
	{
		m_mouse.restmove = p_message;
		return !t_in_title_bar;
	}

	OXTPoint t_mouseloc;
	t_mouseloc = mouse_loc(p_message);

	// IM-2013-09-23: [[ FullscreenMode ]] Update mouseloc with OXTscreen getters & setters
	OXTStack *t_old_mousestack;
	OXTPoint t_old_mouseloc;
	OXTscreen->getmouseloc(t_old_mousestack, t_old_mouseloc);
	// OXT-Beyond: the same place in another window is another place. And one that has waited for its turn was
	//   news when it came: the engine knows since then where the mouse is, but nothing that is there does.
	//   (What was under the mouse did not know of it then until it moved by a pixel: inherited from LiveCode.)
	//   While a button is down it stays as it was: where a script has looked at the mouse itself meanwhile, the
	//   object that was pressed gets mouseUp wherever the button came up, and not mouseRelease.
	if ((m_event.live || OXTInputGetButtons() != 0) && t_old_mouseloc.x == t_mouseloc.x && t_old_mouseloc.y == t_mouseloc.y
	        && (t_in_title_bar || p_message.hwnd == m_mouse.window))
		return !t_in_title_bar;

	OXTscreen->setmouseloc(t_old_mousestack, t_mouseloc);
	m_mouse.window = t_in_title_bar ? NULL : p_message.hwnd;
	if (!m_event.dispatch)
	{
		queueevent(p_message);
		return !t_in_title_bar;
	}

	OXTWindowsDrawable t_window(p_message.hwnd);
	if (!t_in_title_bar)
		OXTscreen->setmouseloc(OXTdispatcher->findstackd(&t_window), t_mouseloc);
	if (OXTWindowsIsTraceWindow(p_message.hwnd))
		return !t_in_title_bar;

	if (t_old_mousestack != NULL && OXTInputGetMouseStack() != t_old_mousestack)
		t_old_mousestack->munfocus();
	if (!t_in_title_bar)
	{
		OXTPoint t_clickloc;
		OXTStack *t_stackptr;
		OXTscreen->getclickloc(t_stackptr, t_clickloc);

		// (a handler that waits for messages lets later ones go first, and what they
		// say of the mouse is newer then: a press at another place begins no drag here)
		uint4 t_told = ++m_mouse.told;
		OXTdispatcher->wmfocus(&t_window, t_mouseloc.x, t_mouseloc.y);
		if (t_told == m_mouse.told && m_mouse.capturehwnd != NULL && OXTInputGetButtons() != 0 && !m_mouse.dragclick && (OXTU_abs(t_mouseloc.x - t_clickloc.x) >= OXTInterfacePointerSettings() . drag_delta || OXTU_abs(t_mouseloc.y - t_clickloc.y) >= OXTInterfacePointerSettings() . drag_delta))
		{
			m_mouse.dragclick = True;
			OXTdispatcher -> wmdrag(&t_window);
		}
	}
	else
		if (OXTInputGetMouseStack())
			OXTInputGetMouseStack()->munfocus();
	m_event.handled = True;
	return !t_in_title_bar;
}

// Whether the mouse is still in the window that it was in (every half a second)
void OXTScreenDC::HandleLeaveCheck(void)
{
	if (restsduringpress())
		startleavecheck();
	else if (OXTInputGetMouseStack() && OXTdispatcher->getmenu() == NULL)
	{
		// IM-2014-04-17: [[ Bug 12227 ]] Convert logical stack rect to screen coords when testing for mouse intersection
		// IM-2014-08-01: [[ Bug 13058 ]] Use stack view rect to get logical window rect
		OXTRectangle t_rect;
		t_rect = logicaltoscreenrect(OXTInputGetMouseStack()->view_getrect());

		POINT p;
		if (!GetCursorPos(&p)
		        || !OXTU_point_in_rect(t_rect,
		                              (int2)p.x, (int2)p.y))
		{
			if (OXTInputGetMouseStack() != OXTDebugger::GetTraceStack())
				OXTInputGetMouseStack()->munfocus();
		}
		else
			startleavecheck();
	}
	m_event.handled = True;
}

void OXTScreenDC::HandleTimer(void)
{
	m_event.handled = True;
	if (OXTInputGetMouseStack() && OXTdispatcher->getmenu() == NULL && !restsduringpress())
	{
		int2 x, y;
		querymouse(x, y);
		if (OXTInputGetMouseStack()->getw() != nil
		        && m_mouse.capturehwnd == NULL && !getgrabbed()
		        && !OXTU_point_in_rect(OXTInputGetMouseStack()->getstackwindow().GetRect(), x, y))
		{
			OXTInputGetMouseStack()->munfocus();
			OXTInputSetMouseStack(nil);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWindowsGetButton(UINT p_message, uint2& r_button, bool& r_down, bool& r_twice)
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
		OXTInputAddButtons(p_bits);
	else
		OXTInputRemoveButtons(p_bits);
}

void OXTScreenDC::tellbutton(UINT p_message)
{
	uint2 t_button;
	bool t_down, t_twice;
	if (!OXTWindowsGetButton(p_message, t_button, t_down, t_twice))
		return;
	tell_bits(1 << (t_button - 1), t_down);
	set_bits(m_mouse.doubledown, 1 << (t_button - 1), t_twice);
}

void OXTScreenDC::HandleButton(const MSG& p_message)
{
	uint2 button;
	bool down, twice;
	if (!OXTWindowsGetButton(p_message.message, button, down, twice))
		return;
	uint2 t_bit = 1 << (button - 1);

	// (one that comes up can be down since before the script began to press)
	if (down && m_mouse.presses != 0)
		mouseisused();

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

	OXTInputPress t_press(kOXTInputPresserMouse);
	m_mouse.told++;
	m_mouse.seenup &= ~t_bit;
	bool t_was_twice = (m_mouse.doubledown & t_bit) != 0;
	tellbutton(p_message.message);

	if (!OXTWindowsIsTraceWindow(p_message.hwnd))
	{
		OXTWindowsDrawable t_window(p_message.hwnd);
		if (twice)
			OXTdispatcher->wdoubledown(&t_window, button);
		else if (down)
		{
			OXTPoint t_mouseloc;
			t_mouseloc = mouse_loc(p_message);
			OXTInputSetTripleClick(m_mouse.doubleclick == button && OXTInputGetEventTime() - m_mouse.clicktime < OXTInterfacePointerSettings() . double_time
			        && OXTU_abs(OXTInputGetClickX() - t_mouseloc.x) < OXTInterfacePointerSettings() . double_delta
			        && OXTU_abs(OXTInputGetClickY() - t_mouseloc.y) < OXTInterfacePointerSettings() . double_delta);
			m_mouse.doubleclick = 0;
			// IM-2013-09-23: [[ FullscreenMode ]] Update clickloc with OXTscreen getters & setters
			OXTscreen->setclickloc(OXTInputGetMouseStack(), t_mouseloc);
			m_mouse.dragclick = False;
			OXTdispatcher->wmfocus(&t_window, t_mouseloc.x, t_mouseloc.y);
			OXTdispatcher->wmdown(&t_window, button);
		}
		else if (t_was_twice)
		{
			m_mouse.doubleclick = button;
			m_mouse.clicktime = OXTInputGetEventTime();
			OXTdispatcher->wdoubleup(&t_window, button);
		}
		else
			OXTdispatcher->wmup(&t_window, button);
	}
	m_event.handled = m_event.reset = True;
}

void OXTScreenDC::HandleWheel(const MSG& p_message)
{
	if (m_mouse.presses != 0)
		mouseisused();

	if (OXTInputGetMouseStack() == nil)
		return;

	OXTObject *mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
	if (mfocused == NULL)
		mfocused = OXTInputGetMouseStack() -> getcard();
	if (mfocused == NULL)
		return;

	int4 val = (short)HIWORD(p_message.wParam);
	if (p_message.message == WM_MOUSEWHEEL)
	{
		if (val < 0)
			mfocused->kdown(kOXTEmptyString, XK_WheelUp);
		else
			mfocused->kdown(kOXTEmptyString, XK_WheelDown);
	}
	else
	{
		if (val < 0)
			mfocused->kdown(kOXTEmptyString, XK_WheelLeft);
		else
			mfocused->kdown(kOXTEmptyString, XK_WheelRight);
	}
}
