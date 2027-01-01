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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "util.h"
#include "date.h"
#include "param.h"

#include "vclip.h"
#include "globals.h"
#include "inputstate.h"
#include "engine-settings.h"
#include "notify.h"
#include "osspec.h"

#include "w32dc.h"
#include "eventqueue.h"
#include "mode.h"
#include "redraw.h"

#include "meta.h"
#include "nomemory.h"

#include <strsafe.h>

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::expose()
{
	MSG msg;
	while (PeekMessageW(&msg, NULL, WM_PAINT, WM_PAINT, PM_REMOVE))
		DispatchMessageW(&msg);
}

void OXTScreenDC::addmessage(OXTObject *optr, OXTNameRef name, real8 time, OXTParameter *params)
{
	WaitForSingleObject(mutex, 1000);
	OXTUIDC::addmessage(optr, name, time, params);
	ReleaseMutex(mutex);
	PostMessageA(invisiblehwnd, WM_USER, 0, 0);
}

Boolean OXTScreenDC::wait(real8 duration, Boolean dispatch, Boolean anyevent)
{
    OXTDeletedObjectsEnterWait(dispatch);
    
	m_wait_depth++;
	real8 curtime = clocktime();
	if (duration < 0.0)
		duration = 0.0;
	real8 exittime = curtime + duration;
	Boolean abort = False;
	Boolean reset = False;
	Boolean done = False;
	do
	{
		// IM-2014-03-06: [[ revBrowserCEF ]] Call additional runloop callbacks
		DoRunloopActions();

		// Always handle notifications first.

		// MW-2009-08-26: Handle any pending notifications
		if (OXTNotifyDispatch(dispatch == True))
        {
            if (anyevent)
                break;
        }

		// MW-2014-04-16: [[ Bug 11690 ]] Work out the next pending message time.
		real8 t_pending_eventtime;
		if (m_messages.GetCount() == 0)
			t_pending_eventtime = exittime;
		else
			t_pending_eventtime = m_messages[0].m_time;

		// MW-2014-04-16: [[ Bug 11690 ]] Work out the next system event time.
		real8 t_system_eventtime;
		MSG t_msg;
		if (PeekMessageA(&t_msg, NULL, 0, 0, FALSE))
		{
			// OXT-Beyond: Windows hands out what has been posted before any input, and
			// addmessage posts a wake-up for each message that a script sends. While two
			// scripts send themselves messages and are always late, there is always one due
			// that is older than the wake-up that waits, so each turn went to a script and
			// took one wake-up, and the mouse and the keyboard were not heard until one of
			// the scripts stopped. It is the time of the input that counts: messages that
			// were due before it come first, then the wake-ups in front of it and the input
			// have their turns.
			MSG t_input;
			if (iswakeup(t_msg)
			        && PeekMessageA(&t_input, NULL, 0, 0, PM_NOREMOVE | PM_QS_INPUT)
			        && (LONG)(t_input . time - t_msg . time) < 0)
				t_msg . time = t_input . time;

			// MW-2014-04-16: [[ Bug 11690 ]] Event times are in ticks since system startup,
			//   but pending messages use real time. Thus we need to adjust for the difference,
			//   and take into account the potential wrapping of the system ticks.
			static real8 s_event_start = 0.0f;
			static DWORD s_event_start_ticks = 0xffffffffU;

			// If the start ticks > message time then tick counter has wrapped so re-sync.
			if (s_event_start_ticks > t_msg . time)
			{
				s_event_start = clocktime();
				s_event_start_ticks = GetTickCount();
			}

			// Compute the system event time in real time.
			t_system_eventtime = s_event_start + (t_msg . time - s_event_start_ticks) / 1000.0;
		}
		else
			t_system_eventtime = DBL_MAX;

		// MW-2014-04-16: [[ Bug 11690 ]] If the pending event time is less than system eventime
		//   then dispatch a pending message. Otherwise don't do that, and move directly to
		//   dispatching a system message.
		Boolean donepending;
		real8 waittime;
		if (t_pending_eventtime < t_system_eventtime)
		{
			real8 eventtime = exittime;
			donepending = handlepending(curtime, eventtime, dispatch);
			waittime = donepending ? 0.0 : eventtime - curtime;
		}
		else
		{
			donepending = False;
			waittime = t_pending_eventtime - curtime;
		}
		
		// MW-2014-08-20: [[ Bug 12361 ]] If the waittime is negative then it gets coerced
		//   to a large positive value which causes waits to stall until an event occurs.
		if (waittime < 0.0)
			waittime = 0.0;

		OXTModeQueueEvents();
		if (OXTEngineIsQuitting())
		{
			abort = True;
			break;
		}

		// OXT-Beyond: a script that had its turn has mostly sent the next message, and the
		// wake-up for that is all that Windows hands out now. What it keeps back while
		// something posted waits, and which has no time of its own that could be compared as
		// above (what is to be painted, and timers), has a turn beside it.
		MSG t_next;
		bool t_only_wakeup;
		t_only_wakeup = donepending
		                && PeekMessageW(&t_next, NULL, 0, 0, PM_NOREMOVE) && iswakeup(t_next);

		Boolean t_done;
		t_done = dispatch && OXTEventQueueDispatch() ||
			handle(waittime, dispatch, anyevent, abort, reset) ||
			donepending;

		if (t_only_wakeup && !abort)
			handlebehindwakeups(dispatch, anyevent, abort, reset);

		if (t_done && anyevent || abort)
			break;

		if (OXTEngineIsQuitting())
		{
			abort = True;
			break;
		}
		
		// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
		//   any engine event handling methods need us to.
		OXTRedrawUpdateScreen();

		curtime = clocktime();
	}
	while (curtime < exittime);
	m_wait_depth--;

	// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
	//   any engine event handling methods need us to.
	OXTRedrawUpdateScreen();

    OXTDeletedObjectsLeaveWait(dispatch);
    
	return abort;
}

// MW-2006-03-21: Bug 3408 - fix memory leak due to unused memory allocation
// MW-2006-03-24: Bug 3408 - fix resource leak due to non-deletion of font
uint1 OXTScreenDC::fontnametocharset(OXTStringRef p_font)
{
	HDC hdc = f_src_dc;
	LOGFONTW logfont;
	memset(&logfont, 0, sizeof(LOGFONTW));

	// (What is longer than the name of a font can be is cut off. Without a name it is
	// the font that Windows takes for one that it does not have.)
	OXTAutoStringRefAsWString t_font_wstr;
	if (t_font_wstr.Lock(p_font))
		StringCchCopyW(logfont.lfFaceName, LF_FACESIZE, *t_font_wstr);
	else
		OXTNoMemoryTellScript();

	//parse font and encoding
	logfont.lfCharSet = DEFAULT_CHARSET;
	HFONT newfont = CreateFontIndirectW(&logfont);
	HFONT oldfont = (HFONT)SelectObject(hdc, newfont);
	uint1 charset = OXTU_wincharsettocharset(GetTextCharset(hdc));
	SelectObject(hdc, oldfont);
	DeleteObject(newfont);
	return charset;
}
