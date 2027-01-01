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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

// The window procedure: what each message of Windows is for. What there is to do for the
// keyboard is in w32-keyboard.cpp, for the mouse in w32-mouse.cpp, and what waits for
// its turn is in w32-eventqueue.cpp.

#include "prefix.h"
#include "w32dsk-legacy.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "stacklst.h"
#include "util.h"

#include "debug.h"
#include "osspec.h"
#include "redraw.h"

#include "oxttheme.h"

#include "globals.h"
#include "currentstacks.h"
#include "inputstate.h"
#include "engine-settings.h"
#include "interface-settings.h"

#include "w32-appearance.h"
#include "w32dc.h"
#include "w32-window.h"
#include "dskw32wait.h"
#include "socket.h"

Boolean OXTScreenDC::handle(real8 sleep, Boolean dispatch, Boolean anyevent,
                           Boolean &abort, Boolean &reset, const MSG *p_taken)
{
	MSG msg;
	OXTWindowsEventState oldinfo = m_event;
	m_event.abort = m_event.reset = False;
	m_event.dispatch = dispatch;
	m_event.handled = False;
	m_event.keysym = 0;
	m_event.key = 0;
	m_event.live = True;
	// SN-2014-09-10: [[ Bug 13348 ]] No key move by default
	m_event.keymove = KM_NO_KEY_MOVE;
	HANDLE t_wake_up = OXTWindowsGetWakeUpEvent();
	if (p_taken != NULL
	        || dispatch && pendingevents != NULL
	        || PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)
	        || sleep != 0
	        && MsgWaitForMultipleObjects(1, &t_wake_up, False,
	                                     (DWORD)(sleep * 1000.0), QS_ALLINPUT)
	        != WAIT_TIMEOUT && PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
	{
		if (p_taken != NULL)
			msg = *p_taken;
		else if (dispatch && pendingevents != NULL)
		{
			OXTEventnode *tptr = pendingevents->remove(pendingevents);;
			m_event.live = False;
			OXTInputSetModifiers(tptr->modifier);
			msg.hwnd = tptr->hwnd;
			msg.message = tptr->msg;
			msg.wParam = tptr->wParam;
			msg.lParam = tptr->lParam;
			msg.pt.x = msg.pt.y = 0;
            msg.time = tptr->time;
			m_event.keysym = tptr->keysym;
			m_event.key = tptr->key;
			m_event.keymove = tptr->keymove;
			delete tptr;
		}

		bool t_keymessage, t_syskeymessage;
		t_keymessage = msg.message == WM_KEYDOWN || msg.message == WM_KEYUP;
		t_syskeymessage = msg.message == WM_SYSKEYDOWN || msg.message == WM_SYSKEYUP;

		OXTInputSetEventTime(msg.time);
		if (t_keymessage || t_syskeymessage)
		{
			if (m_event.keysym == 0)
				m_event.keysym = getkeysym(msg.wParam, msg.lParam);
			m_event.key = msg.wParam;
		}
				
		// SN-2014-09-10: [[ Bug 13348 ]] Set the key move appropriately
		if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP)
			m_event.keymove = KM_KEY_UP;
		else if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN)
			m_event.keymove = KM_KEY_DOWN;

		// IM-2016-01-11: [[ Bug 16415 ]] Always use DispatchMessage for non-stack windows		
		bool t_foreign_window;
		t_foreign_window = OXTdispatcher->findstackwindowid((uintptr_t)msg.hwnd) == nil;
		bool t_os_dispatch;
		t_os_dispatch = !dispatch || t_foreign_window;

		// (One that has waited was translated when it came. The keyboard is not as it was
		// then: Control and a digit would type the digit.)
		if (m_event.live && (t_keymessage || t_syskeymessage))
		{
			// IM-2016-01-11: [[ Bug 16415 ]] Call TranslateMessage for any hwnd.
			//    Only remove WM_(SYS)KEYDOWN for stack windows.
			TranslateMessage(&msg);

			// If the window receiving the key message is a stack window then we
			// only want to see WM_CHAR and not WM_KEYDOWN. However, if it is a
			// non-stack window (like CEF Browser's) we don't want to fiddle with
			// the message flow.
			if (!t_foreign_window)
			{
				// SN-2014-09-05: [[ Bug 13348 ]] Remove the WM_KEYDOWN, WM_SYSKEYDOWN messages
				// in case TranslateMessage succeeded, and queued a WM_[SYS]CHAR message
				if (t_keymessage)
					PeekMessageW(&msg, NULL, WM_CHAR, WM_DEADCHAR, PM_REMOVE);				
				else if (t_syskeymessage)
					PeekMessageW(&msg, NULL, WM_SYSCHAR, WM_SYSDEADCHAR, PM_REMOVE);
			}
		}

		if (t_os_dispatch)
			DispatchMessageW(&msg);
		else
			OXTWindowProc(msg.hwnd, msg.message, msg.wParam, msg.lParam);
	}

	abort = m_event.abort;
	reset = m_event.reset;
	Boolean handled = m_event.handled;
	m_event = oldinfo;
	return handled;
}

void OXTScreenDC::handlebehindwakeups(Boolean dispatch, Boolean anyevent, Boolean &abort, Boolean &reset)
{
	MSG t_message;
	if (PeekMessageW(&t_message, NULL, 0, 0, PM_REMOVE | PM_QS_PAINT)
	        || PeekMessageW(&t_message, NULL, WM_TIMER, WM_TIMER, PM_REMOVE))
		handle(0, dispatch, anyevent, abort, reset, &t_message);
}

void OXTScreenDC::restackwindows(HWND p_window, UINT p_message, WPARAM p_wparam, LPARAM p_lparam)
{
	WINDOWPOS *t_info;
	OXTStack *t_stack;

	t_info = (WINDOWPOS *)p_lparam;
	t_stack = OXTdispatcher -> findstackwindowid((uintptr_t)p_window);

	if (t_stack != NULL && t_stack -> getflag(F_DECORATIONS) && (t_stack -> getdecorations() & WD_UTILITY) != 0)
		return;

	if ((t_info -> flags & SWP_NOZORDER) != 0 && (t_info -> flags & SWP_NOACTIVATE) != 0)
		return;

	// MW-2007-02-11: [[ Bug 3794 ]] Background windows comes to front unexpectedly
	if ((t_info -> flags & SWP_HIDEWINDOW) != 0)
		return;

	HWND t_after;
	if ((t_info -> flags & SWP_NOZORDER) != 0)
		t_after = HWND_TOP;
	else
		t_after = t_info -> hwndInsertAfter;

	if ((t_info -> flags & SWP_NOACTIVATE) == 0)
	{
		if (t_stack != NULL)
			OXTOpenStacksTop(t_stack);
		t_after = HWND_TOP;
	}

	// The stacks in front of this one
	uindex_t t_index;
	for (t_index = 0; t_index < OXTOpenStacksGetCount(); t_index++)
	{
		OXTStack *t_other = OXTOpenStacksGet(t_index);
		if (t_other == t_stack)
			break;

		Window t_current;
		if (!t_other -> isiconic())
			t_current = t_other -> getwindow();
		else
			t_current = NULL;

		if (t_current != NULL && IsWindowVisible((HWND)t_current -> handle . window) && (GetWindowLongA((HWND)t_current -> handle . window, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0)
		{
			if ((t_info -> flags & SWP_NOACTIVATE) == 0)
				SetWindowPos((HWND)t_current -> handle . window, t_after, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOSENDCHANGING);

			t_after = (HWND)t_current -> handle . window;
		}
	}

	if (p_window != backdrop_window && (backdrop_active || OXTInterfaceWindowSettings() . raise_windows))
	{
		// This one, and those behind it (none, if it is not open)
		for (; t_index < OXTOpenStacksGetCount(); t_index++)
		{
			OXTStack *t_other = OXTOpenStacksGet(t_index);
			Window t_current;

			if (!t_other -> isiconic())
				t_current = t_other -> getwindow();
			else
				t_current = NULL;

			// This one may be on its way to the screen, and is not visible before this message is
			// over. It needs its place now all the same, or it comes up where it was while it was
			// hidden, behind the backdrop. Windows gives it another place only when it activates it
			// afterwards, and it does not when the window is the active one already: a browser in
			// it can take the keyboard while the stack is still hidden.
			bool t_shown;
			t_shown = t_other == t_stack && (t_info -> flags & SWP_SHOWWINDOW) != 0;

			if (t_current != NULL && (t_shown || IsWindowVisible((HWND)t_current -> handle . window)) && (GetWindowLongA((HWND)t_current -> handle . window, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0)
			{
				// (one that comes to the screen is activated by what shows it)
				UINT t_flags;
				if (t_other == t_stack && !t_shown)
					t_flags = t_info -> flags & SWP_NOACTIVATE;
				else
					t_flags = SWP_NOACTIVATE;

				SetWindowPos((HWND)t_current -> handle . window, t_after, 0, 0, 0, 0, t_flags | SWP_NOMOVE | SWP_NOSIZE | SWP_NOSENDCHANGING);
				t_after = (HWND)t_current -> handle . window;
			}
		}

		if (IsWindowVisible(backdrop_window))
			SetWindowPos(backdrop_window, t_after, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOSENDCHANGING | SWP_NOOWNERZORDER);

		t_info -> flags |= SWP_NOACTIVATE | SWP_NOZORDER;
	}
	else
	{
		SetWindowPos(t_info -> hwnd, t_after, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOSENDCHANGING | SWP_NOOWNERZORDER);

		t_info -> flags |= SWP_NOZORDER;
	}

	return;
}

LRESULT CALLBACK OXTPlayerWindowProc(HWND hwnd, UINT msg, WPARAM wParam,
                                    LPARAM lParam)
{
	return DefWindowProcA(hwnd, msg, wParam, lParam);
}

#include <crtdbg.h>

// (w32-events.h)
bool OXTWindowsIsTraceWindow(HWND p_window)
{
	Window t_window = OXTDebugger::GetWindow();
	return t_window != DNULL && p_window == (HWND)t_window->handle.window;
}

// What Windows does itself with a message
static LRESULT default_window_proc(const MSG& p_message)
{
	return IsWindowUnicode(p_message.hwnd)
	       ? DefWindowProcW(p_message.hwnd, p_message.message, p_message.wParam, p_message.lParam)
	       : DefWindowProcA(p_message.hwnd, p_message.message, p_message.wParam, p_message.lParam);
}

LRESULT CALLBACK OXTWindowProc(HWND hwnd, UINT msg, WPARAM wParam,
                              LPARAM lParam)
{
	static Boolean isactive = True;
	OXTStack *target;
	OXTWindowsDrawable t_window(hwnd);
	Drawable dw = &t_window;
	OXTScreenDC *pms = (OXTScreenDC *)OXTscreen;

	MSG t_message = {hwnd, msg, wParam, lParam};
	OXTWindowsEventState& t_event = pms->getevent();

	switch (msg)
	{
#ifdef FEATURE_RELAUNCH_SUPPORT
	case WM_COPYDATA:
		return relaunch_receive((const COPYDATASTRUCT *)lParam);
#endif
	case CWM_TASKBAR_NOTIFICATION:
		pms -> processtaskbarnotify(hwnd, wParam, lParam);
		break;

	// OXT-Beyond: the engine read Windows' appearance and found it was not
	// the one its colours were set for (OXTWin32FollowSystemAppearance,
	// w32-appearance.cpp): the windows and the scripts follow now, from the message
	// loop. Nothing is left to do when Windows' own notice came first.
	case CWM_APPEARANCE_CHANGED:
	{
		if (hwnd == pms -> getinvisiblewindow())
			OXTWin32SystemAppearanceWasFound();
	}
	break;

	case WM_DISPLAYCHANGE:
	case WM_SETTINGCHANGE:
	{
		if (hwnd != pms -> getinvisiblewindow())
			break;

		if (msg == WM_SETTINGCHANGE)
			OXTWin32SystemSettingChanged(hwnd, (const void *)lParam);

		pms -> processdesktopchanged(true);
	}
	break;
	case WM_PALETTECHANGED:
		dw->handle.window = (OXTSysWindowHandle)wParam;
		if (OXTdispatcher->findstackd(dw) == NULL)
		{
			dw->handle.window = (OXTSysWindowHandle)hwnd;
			OXTStack *sptr = OXTdispatcher->findstackd(dw);
			if (sptr != NULL)
				sptr->dirtyall();
			}
		break;
	case WM_PAINT:
		{
			OXTStack *t_stack;
			t_stack = OXTdispatcher -> findstackd(dw);
			if (t_stack != nil)
				static_cast<OXTWindowsStackWindow&>(t_stack -> getstackwindow()).Paint();
		}
		break;

	case WM_SETFOCUS:
	case WM_KILLFOCUS:
		pms->HandleFocus(t_message);
		break;
	case WM_DEADCHAR:
	case WM_SYSDEADCHAR:
		pms->HandleDeadChar(t_message);
		break;
	case WM_CHAR:
	case WM_SYSCHAR:
	case WM_IME_CHAR:
		if (!pms->HandleChar(t_message))
			return default_window_proc(t_message);
		break;
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		if (!pms->HandleKeyDown(t_message))
			return default_window_proc(t_message);
		break;
	case WM_KEYUP:
	case WM_SYSKEYUP:
		pms->HandleKeyUp(t_message);
		break;
	case WM_IME_STARTCOMPOSITION:
	case WM_IME_ENDCOMPOSITION:
	case WM_IME_COMPOSITION:
		if (!pms->HandleComposition(t_message))
			return default_window_proc(t_message);
		break;
	case WM_IME_NOTIFY:
		pms->HandleInputMethodWindow(t_message);
		return default_window_proc(t_message);

	case WM_SETCURSOR:
		if (!pms->HandleSetCursor(t_message))
			return default_window_proc(t_message);
		break;
	case WM_CAPTURECHANGED:
		pms->HandleCaptureChanged(t_message);
		break;
	case WM_CANCELMODE:
		pms->HandleCancelMode(t_message);
		break;
	case WM_MOUSEMOVE:
	case WM_NCMOUSEMOVE:
		if (!pms->HandleMouseMove(t_message))
			return default_window_proc(t_message);
		break;
	case WM_APP:
		pms->HandleLeaveCheck();
		break;
	case WM_TIMER:
		pms->HandleTimer();
		break;
	case WM_LBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_MBUTTONUP:
	case WM_RBUTTONUP:
	case WM_LBUTTONDBLCLK:
	case WM_MBUTTONDBLCLK:
	case WM_RBUTTONDBLCLK:
		pms->HandleButton(t_message);
		break;
	case WM_MOUSEWHEEL:
	case WM_MOUSEHWHEEL:
		pms->HandleWheel(t_message);
		break;

	case WM_SIZE:
		{
			OXTStack *target = OXTdispatcher->findstackd(dw);
			if (target != NULL)
			{
				if (wParam == SIZE_MINIMIZED)
					target->iconify();
				else
					if (target->isiconic())
					{
						OXTOpenStacksRaisePalettes(target);
						OXTdispatcher->wreshape(dw);
						target->uniconify();
						SetWindowPos((HWND)target -> getwindow() -> handle . window, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
					}
					else
						OXTdispatcher->wreshape(dw);
				t_event.handled = True;
			}
		}
		break;
	case WM_MOVE:
		// IM-2016-04-14: [[ Bug 16749 ]] WM_MOVE can arrive before WM_SIZE when minimized.
		//   - check if window is minimized before reconfiguring the stack
		if (IsIconic(hwnd))
		{
			OXTStack *target = OXTdispatcher->findstackd(dw);
			if (target != NULL)
				target->iconify();
		}
		else
		{
			OXTdispatcher->wreshape(dw);
			t_event.handled = True;
		}
		break;
	case WM_CLOSE:
		OXTdispatcher->wclose(dw);
		t_event.handled = True;
		break;
	case WM_GETMINMAXINFO:
		target = OXTdispatcher->findstackd(dw);
		if (target != NULL)
			static_cast<OXTWindowsStackWindow&>(target->getstackwindow()).Constrain(lParam);
		break;
	case WM_ERASEBKGND:
		break;
	case WM_USER:
		// (OXTScreenDC::addmessage: there is a message for a script)
		OXTSocketsReadWhatIsLeft();
		t_event.handled = True;
		break;
	case WM_WINDOWPOSCHANGING:
	{
		pms -> restackwindows(hwnd, msg, wParam, lParam);
	}
	break;
	case WM_POWERBROADCAST:
		OXTS_reset_time();
		return TRUE;
	case WM_THEMECHANGED:
	case WM_SYSCOLORCHANGE:
		if (hwnd == pms->getinvisiblewindow() && OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN)
		{
			OXTThemeGetCurrent()->unload();
			OXTThemeGetCurrent()->load();

			// MW-2011-08-17: [[ Redraw ]] The theme has changed so redraw everything.
			OXTRedrawDirtyScreen();
		}
		break;
	case WM_ACTIVATEAPP:
		if ((wParam != FALSE) != (isactive != False))
		{
			OXTOpenStacksSetActive(wParam != FALSE);
			pms -> hidebackdrop(wParam == FALSE);
			if (OXTDefaultStackGet() != NULL)
				OXTDefaultStackGet()->getcard()->message(wParam ? OXTM_resume : OXTM_suspend);
			isactive = wParam;
			if (!wParam)
			{
				if (pms->taskbarhidden)
				{ //we are suspended, show menu bar for other process
					pms->showtaskbar();
					pms->taskbarhidden = True;
				}
			}
			else
			{
				if (pms->taskbarhidden)
				{
					pms->taskbarhidden = False;
					pms->hidetaskbar();
				}
			}
		}
		break;
	case WM_INPUTLANGCHANGE:
		{
			LCID t_locale_id;
			t_locale_id = MAKELCID(lParam, SORT_DEFAULT);
			
			char t_info[8];
			GetLocaleInfoA(t_locale_id, LOCALE_IDEFAULTANSICODEPAGE, t_info, 8);
			pms -> input_codepage = atoi(t_info);
		}
		break;

	case WM_NCACTIVATE:
		if (OXTInterfaceWindowSettings() . activate_palettes && wParam == FALSE && OXTOpenStacksIsActive())
		{
			OXTStack *sptr = OXTdispatcher->findstackd(dw);
			if (sptr != NULL && sptr->getmode() == WM_PALETTE)
				t_message.wParam = TRUE;
		}
		return default_window_proc(t_message);
	default:
		if (!OXTSocketsHandleWindowMessage(hwnd, msg, wParam, lParam))
			return default_window_proc(t_message);
		t_event.handled = True;
		break;
	}

	return 0;
}
