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

//
// ScreenDC event and signal handling functions
//
#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "util.h"
#include "date.h"
#include "param.h"

#include "notify.h"
#include "eventqueue.h"
#include "region.h"
#include "osspec.h"
#include "mode.h"
#include "globals.h"
#include "inputstate.h"
#include "engine-settings.h"
#include "notify.h"
#include "redraw.h"

#include "lnxdc.h"

#include "resolution.h"
#include "graphics_util.h"
#include "interface-settings.h"

#include <gdk/gdkkeysyms.h>

// dsklnx.cpp: tells the players whose mplayer has ended
extern void OXTS_handlechildexits(void);

// OXT-Beyond: [[ HiDPI ]] The pointer's position in logical coords
void OXTScreenDC::platform_querymouse(int16_t &x, int16_t &y)
{
	device_querymouse(x, y);

	OXTPoint t_loc;
	t_loc = screentologicalpoint(OXTPointMake(x, y));
	x = t_loc.x;
	y = t_loc.y;
}

void OXTScreenDC::device_querymouse(int2 &x, int2 &y)
{
	gint rx, ry;
    gdk_display_get_pointer(dpy, NULL, &rx, &ry, NULL);
    x = rx;
    y = ry;
}

// OXT-Beyond: [[ HiDPI ]] Move the pointer to a position in logical coords
void OXTScreenDC::platform_setmouse(int16_t x, int16_t y)
{
	OXTPoint t_loc;
	t_loc = logicaltoscreenpoint(OXTPointMake(x, y));
	device_setmouse(t_loc.x, t_loc.y);
}

void OXTScreenDC::device_setmouse(int2 x, int2 y)
{
	gdk_display_warp_pointer(dpy, gdk_display_get_default_screen(dpy), x, y);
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
    
    GdkModifierType state;
    gdk_display_get_pointer(dpy, NULL, NULL, NULL, &state);

    // OXT-Beyond: 1 is the left button, 2 the middle and 3 the right one, as on the
    // other platforms and as up to LiveCode 6. (Each number then meant the button
    // after it.) With no number it is the left one.
    switch (button)
    {
        case 0:
        case 1:
            return !!(state & GDK_BUTTON1_MASK);
            
        case 2:
            return !!(state & GDK_BUTTON2_MASK);
            
        case 3:
            return !!(state & GDK_BUTTON3_MASK);
            
        case 4:
            return !!(state & GDK_BUTTON4_MASK);
            
        case 5:
            return !!(state & GDK_BUTTON5_MASK);
            
        default:
            return false;
    }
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
	modalclosed = False;
	Boolean done = False;
	Boolean donepending = False;
	do
	{
		// IM-2014-03-06: [[ revBrowserCEF ]] Call additional runloop callbacks
		{
			OXTLinuxTermHold t_hold;
			DoRunloopActions();
		}

		real8 eventtime = exittime;
		donepending = handlepending(curtime, eventtime, dispatch);
		LookAtWindows(curtime, eventtime);
		bool t_signalled = siguser();
		
		// MM-2012-09-04: Make sure OXTModeQueueEvents is called.  This is used by the property listener feature.
		OXTModeQueueEvents();
		
		// OXT-Beyond: what the SIGCHLD handler left to do (dsklnx.cpp)
		OXTS_handlechildexits();
		if (OXTPlayer::getplayers() != nil)
			IO_cleanprocesses();

		if (modalclosed)
			break;

		// OXT-Beyond: any of this can post a message (that a socket has been
		// opened, say, or one that the handler of an event sends), which is not
		// in eventtime yet, and so can the script that a signal had run. Then
		// the wait below must not sleep until that time: it only looks what has
		// come, and the next pass sends the message.
		bool t_dispatched;
		t_dispatched = OXTNotifyDispatch(dispatch == True) ||
		               (dispatch && (OXTEventQueueDispatch() || handle(abort)));

		// OXT-Beyond: Control-period stops a script while it waits, as on Windows
		// and macOS. The events of a "wait" without messages only wait for their
		// turn here, and abortkey(), which looks for the key among them, does so
		// twice a second at most, and never as long as the script waits.
		if (!dispatch)
		{
			EnqueueGdkEvents();
			if (takeabortkey())
				abort = True;
		}

		// OXT-Beyond: among the events can have been a window manager's answer that a
		// window stays where it was, which is believed some time later. The wait below
		// must not go on longer than that. (A stack that KDE's window manager did not
		// let go off the screen had the rect it was given, and no moveStack, until
		// something else happened.)
		LookAtWindows(curtime, eventtime);

		if (((t_dispatched || donepending) && anyevent) || abort)
			break;

		if (OXTEngineIsQuitting())
			break;

		// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
		//   any engine event handling methods need us to.
		OXTRedrawUpdateScreen();

		if (curtime < eventtime)
        {
            // If there are run loop actions, ensure they are run occasionally
            real64_t t_sleep;
            t_sleep = eventtime - curtime;
            if (HasRunloopActions())
                t_sleep = OXTMin(t_sleep, 0.01);
            
            // OXT-Beyond: (with nothing left to do, the place where one writes stays as it is)
            if (!donepending && !t_dispatched && !t_signalled && !IME_IsAwaited(t_sleep))
                IME_TellPlace();
            
            sync(DNULL);
            done = m_clock->Wait(donepending || t_dispatched || t_signalled ? 0 : t_sleep, x11::XConnectionNumber(x11::gdk_x11_display_get_xdisplay(dpy)));
        }
		curtime = clocktime();
	}
	while (curtime < exittime && !(anyevent && (done || donepending)));
	if (OXTEngineIsQuitting())
		abort = True;
	m_wait_depth--;
	
	// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
	//   any engine event handling methods need us to.
	OXTRedrawUpdateScreen();

    OXTDeletedObjectsLeaveWait(dispatch);
    
	return abort;
}
