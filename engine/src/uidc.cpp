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

#include "sysdefs.h"
#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "sellst.h"
#include "undolst.h"
#include "util.h"
#include "saveprops.h"
#include "param.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "engine-settings.h"
#include "scriptflow.h"
#include "inputstate.h"
#include "menustate.h"
#include "interface-settings.h"

#include "object.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "field.h"
#include "paragraf.h"
#include "oxttheme.h"
#include "osspec.h"
#include "redraw.h"
#include "notify.h"
#include "dispatch.h"
#include "notify.h"
#include "usersignals.h"
#include "wakeup.h"
#include "socket_list.h"

#include "graphicscontext.h"

#include "resolution.h"
#include "screen-host.h"

#include "exec.h"
#include "async.h"

#if defined(_LINUX_SERVER)
#include <unistd.h>
#endif

static OXTScreenHost *s_screen_host = nil;

void OXTScreenSetHost(OXTScreenHost *p_host)
{
	s_screen_host = p_host;
}

////////////////////////////////////////////////////////////////////////////////

KeySym OXTKeySymToLower(KeySym p_key)
{
	if ((p_key & XK_Class_mask) == XK_Class_codepoint)
		return OXTS_tolower(p_key & XK_Codepoint_mask) | XK_Class_codepoint;
	else if (p_key < 0x80)
		return OXTS_tolower(p_key);
	else
		return p_key;
}

OXTMovingList::~OXTMovingList()
{
	// OXT-Beyond: pts is the array OXTInterfaceExecMoveObject made with new[]
	delete[] pts;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTUIDC::s_application_is_active = false;

OXTUIDC::OXTUIDC()
{
#if defined(FEATURE_NOTIFY)
	OXTNotifyInitialize();
#endif
    
	m_clock = &m_system_clock;
	m_wait_depth = OXTSemaphore("wait-depth");
	messageid = 0;
	moving = NULL;
	lockmoves = False;
	locktime = 0.0;
	lockmods = False;
    
	redbits = greenbits = bluebits = 8;
	redshift = 16;
	greenshift = 8;
	blueshift = 0;
	
	black_pixel.red = black_pixel.green = black_pixel.blue = 0;
	white_pixel.red = white_pixel.green = white_pixel.blue = 0xFFFF;
	
	gray_pixel.red = gray_pixel.green = gray_pixel.blue = 0x8080;
	
	OXTSystemColorSettings t_colors;
	t_colors . accent_color = t_colors . hilite_color;
	t_colors . selection_handle_color = black_pixel;
	OXTInterfaceChangeSystemColors(t_colors);
	
	background_pixel.red = background_pixel.green = background_pixel.blue = 0xC0C0;

	m_sound_internal = NULL ;

	// IM-2014-03-06: [[ revBrowserCEF ]] List of callback functions to call during wait()
	m_runloop_actions = nil;
    
    m_modal_loops = NULL;
}

OXTUIDC::~OXTUIDC()
{
#if defined(FEATURE_NOTIFY)
	OXTNotifyFinalize();
#endif
}


bool OXTUIDC::setbeepsound(OXTStringRef p_beep_sound) 
{
	if (OXTStringIsEqualToCString(p_beep_sound, "internal", kOXTCompareCaseless))
	{
		m_sound_internal = "internal";
		return true ;
	}
	
	if (OXTStringIsEqualToCString(p_beep_sound, "system", kOXTCompareCaseless))
	{
		m_sound_internal = "system" ;
		return true ;
	}
	return false ;
}

bool OXTUIDC::getbeepsound(OXTStringRef& r_beep_sound)
{
	if ( m_sound_internal == NULL )
		m_sound_internal = "system" ;
	return OXTStringCreateWithCString(m_sound_internal, r_beep_sound);
}


bool OXTUIDC::hasfeature(OXTPlatformFeature p_feature)
{
	return false;
}

Boolean OXTUIDC::open()
{
	return True;
}
Boolean OXTUIDC::close(Boolean force)
{
	return True;
}
OXTNameRef OXTUIDC::getdisplayname()
{
	return kOXTEmptyName;
}
void OXTUIDC::resetcursors()
{ }
void OXTUIDC::setcursor(Window w, OXTCursorRef c)
{ }
void OXTUIDC::grabpointer(Window w)
{ }
void OXTUIDC::ungrabpointer()
{ }
uint2 OXTUIDC::getwidthmm()
{
	return 1;
}
uint2 OXTUIDC::getheightmm()
{
	return 1;
}
// OXT-Beyond: as on the Mac. An engine without windows and a page draw polygons
// as the others do, and 1 left no room for a polygon's corners: the polySides
// was always 3, and the tools wrote each corner after the first past the end of
// their list
uint2 OXTUIDC::getmaxpoints()
{
	return 32767;
}
uint2 OXTUIDC::getvclass()
{
	return 1;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-07-09: [[ Bug 12602 ]] Standard DC does not scale
OXTPoint OXTUIDC::logicaltoscreenpoint(const OXTPoint &p_point)
{
	return p_point;
}

// IM-2014-07-09: [[ Bug 12602 ]] Standard DC does not scale
OXTPoint OXTUIDC::screentologicalpoint(const OXTPoint &p_point)
{
	return p_point;
}

// IM-2014-07-09: [[ Bug 12602 ]] Standard DC does not scale
OXTRectangle OXTUIDC::logicaltoscreenrect(const OXTRectangle &p_rect)
{
	return p_rect;
}

// IM-2014-07-09: [[ Bug 12602 ]] Standard DC does not scale
OXTRectangle OXTUIDC::screentologicalrect(const OXTRectangle &p_rect)
{
	return p_rect;
}

////////////////////////////////////////////////////////////////////////////////

void OXTUIDC::setmouseloc(OXTStack *p_target, OXTPoint p_loc)
{
	OXTPoint t_mouseloc;
	t_mouseloc = p_loc;

	if (p_target != nil)
		t_mouseloc = p_target->windowtostackloc(t_mouseloc);

	OXTInputSetMouseStack(p_target);
	OXTInputSetMouseLoc(t_mouseloc.x, t_mouseloc.y);
}

void OXTUIDC::getmouseloc(OXTStack *&r_target, OXTPoint &r_loc)
{
    r_loc = OXTPointMake(OXTInputGetMouseX(), OXTInputGetMouseY());
    r_target = OXTInputGetMouseStack();
    
    if (r_target != nil)
        r_loc = r_target->stacktowindowloc(r_loc);
}

void OXTUIDC::setclickloc(OXTStack *p_target, OXTPoint p_loc)
{
	OXTPoint t_clickloc;
	t_clickloc = p_loc;

	if (p_target != nil)
		t_clickloc = p_target->windowtostackloc(t_clickloc);

	OXTInputSetClickStack(p_target);
	OXTInputSetClickLoc(t_clickloc.x, t_clickloc.y);
}

void OXTUIDC::getclickloc(OXTStack *&r_target, OXTPoint &r_loc)
{
    r_loc = OXTPointMake(OXTInputGetClickX(), OXTInputGetClickY());
    r_target = OXTInputGetClickStack();
    
    if (r_target != nil)
        r_loc = r_target->stacktowindowloc(r_loc);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTUIDC::fullscreenwindows(void)
{
	return false;
}

OXTRectangle OXTUIDC::fullscreenrect(const OXTDisplay& p_display)
{
	return p_display . viewport;
}

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
uint2 OXTUIDC::getwidth()
{
	return platform_getwidth();
}

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
uint2 OXTUIDC::getheight()
{
	return platform_getheight();
}

//////////

uint16_t OXTUIDC::platform_getwidth()
{
	return 1;
}

uint16_t OXTUIDC::platform_getheight()
{
	return 1;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Refactor to implement caching of display info in OXTUIDC instead of subclasses
const OXTDisplayList& OXTUIDC::getdisplays(bool p_effective)
{
	if (p_effective != m_displays_effective || !platform_displayinfocacheable())
		cleardisplayinfocache();
	
	if (m_displays . get_count() == 0)
	{
		/* UNCHECKED */ platform_getdisplays(p_effective, m_displays);
		m_displays_effective = p_effective;
	}
	
	return m_displays;
}

void OXTUIDC::updatedisplayinfo(bool &r_changed)
{
	OXTDisplayList t_displays;
	/* UNCHECKED */ platform_getdisplays(m_displays_effective, t_displays);

	r_changed = t_displays != m_displays;
	m_displays = std::move(t_displays);
}

void OXTUIDC::cleardisplayinfocache(void)
{
	m_displays . clear();
}

bool OXTUIDC::platform_displayinfocacheable(void)
{
	return false;
}

bool OXTUIDC::getnearestdisplay(const OXTRectangle& p_rect, OXTDisplay& r_display)
{
	return getdisplays() . get_nearest(p_rect, r_display);
}

//////////

bool OXTUIDC::platform_getdisplays(bool p_effective, OXTDisplayList& x_displays)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
Boolean OXTUIDC::getwindowgeometry(Window p_window, OXTRectangle &r_rect)
{
	if (!platform_getwindowgeometry(p_window, r_rect))
		return False;
	
	return True;
}

//////////

bool OXTUIDC::platform_getwindowgeometry(Window p_window, OXTRectangle &r_rect)
{
	r_rect = OXTU_make_rect(0, 0, 32, 32);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
void OXTUIDC::boundrect(OXTRectangle &x_rect, Boolean p_title, Window_mode p_mode, Boolean p_resizable)
{
	platform_boundrect(x_rect, p_title, p_mode, p_resizable);
}

//////////

void OXTUIDC::platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable)
{ }

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
void OXTUIDC::querymouse(int2 &x, int2 &y)
{
	platform_querymouse(x, y);
}

//////////

void OXTUIDC::platform_querymouse(int2 &x, int2 &y)
{
    x = y = 0;
}

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
void OXTUIDC::setmouse(int2 x, int2 y)
{
	platform_setmouse(x, y);
}

//////////

void OXTUIDC::platform_setmouse(int2 x, int2 y)
{ }

////////////////////////////////////////////////////////////////////////////////

// IM-2014-01-24: [[ HiDPI ]] Change to use logical coordinates - device coordinate conversion no longer needed
OXTStack *OXTUIDC::getstackatpoint(int32_t x, int32_t y)
{
	return platform_getstackatpoint(x, y);
}

//////////

OXTStack *OXTUIDC::platform_getstackatpoint(int32_t x, int32_t y)
{
	return nil;
}

////////////////////////////////////////////////////////////////////////////////

void OXTUIDC::openwindow(Window w, Boolean override)
{ }
void OXTUIDC::closewindow(Window window)
{ }
void OXTUIDC::destroywindow(Window &window)
{ }
void OXTUIDC::raisewindow(Window window)
{ }
void OXTUIDC::iconifywindow(Window window)
{ }
void OXTUIDC::uniconifywindow(Window window)
{ }
void OXTUIDC::setname(Window window, OXTStringRef newname)
{ }
void OXTUIDC::sync(Window w)
{ }

void OXTUIDC::flush(Window w)
{ }

void OXTUIDC::beep()
{ }
void OXTUIDC::setinputfocus(Window window)
{ }

uint2 OXTUIDC::getdepth(void)
{
	return 0;
}

OXTColorTransformRef OXTUIDC::createcolortransform(const OXTColorSpaceInfo& info)
{
	return nil;
}

void OXTUIDC::destroycolortransform(OXTColorTransformRef transform)
{
}

bool OXTUIDC::transformimagecolors(OXTColorTransformRef transform, OXTImageBitmap *image)
{
	return false;
}

OXTCursorRef OXTUIDC::createcursor(OXTImageBitmap *p_image, int2 p_xhot, int2 p_yhot)
{
	return nil;
}

void OXTUIDC::freecursor(OXTCursorRef c)
{ }

uintptr_t OXTUIDC::dtouint(Drawable d)
{
	return 1;
}


Boolean OXTUIDC::uinttowindow(uintptr_t, Window &w)
{
	w = (Window)1;
	return True;
}

void *OXTUIDC::GetNativeWindowHandle(Window p_window)
{
	return nil;
}


void OXTUIDC::getbeep(uint4 property, int4& r_value)
{
	r_value = 0;
}

void OXTUIDC::setbeep(uint4 property, int4 beep)
{ }

OXTNameRef OXTUIDC::getvendorname(void)
{
	return kOXTEmptyName;
}

uint2 OXTUIDC::getpad()
{
	return 32;
}

Window OXTUIDC::getroot()
{
	return (Window)1;
}

OXTImageBitmap *OXTUIDC::snapshot(OXTRectangle &r, uint4 window,
                           OXTStringRef displayname, OXTPoint *size)
{
	return NULL;
}

OXTImageBitmap *OXTUIDC::snapshotforscript(OXTRectangle &r, uint4 window,
                           OXTStringRef displayname, OXTPoint *size, OXTSnapshotOutcome& r_outcome)
{
	r_outcome = kOXTSnapshotOutcomeComplete;
	return snapshot(r, window, displayname, size);
}

void OXTUIDC::enablebackdrop(void)
{
}

void OXTUIDC::disablebackdrop(void)
{
}

void OXTUIDC::configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern)
{
}

void OXTUIDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
}

void OXTUIDC::hidebackdrop(bool p_hide)
{
}

void OXTUIDC::placebackdrop(void)
{
}

void OXTUIDC::bringprogramtofront(void)
{
}

void OXTUIDC::hidemenu()
{ }
void OXTUIDC::showmenu()
{ }
void OXTUIDC::hidetaskbar()
{ }
void OXTUIDC::showtaskbar()
{ }

OXTColor *OXTUIDC::getaccentcolors()
{
	return NULL;
}

void OXTUIDC::expose()
{ }
Boolean OXTUIDC::abortkey()
{
	return False;
}

void OXTUIDC::waitfocus()
{ }
uint2 OXTUIDC::querymods()
{
	return 0;
}
Boolean OXTUIDC::getmouse(uint2 button, Boolean& r_abort)
{
	r_abort = False;
	return False;
}
Boolean OXTUIDC::getmouseclick(uint2 button, Boolean& r_abort)
{
	r_abort = False;
	return False;
}

Boolean OXTUIDC::wait(real8 duration, Boolean dispatch, Boolean anyevent)
{
	m_wait_depth++;
    OXTDeletedObjectsEnterWait(dispatch);
    
	real8 curtime = clocktime();
	if (duration < 0.0)
		duration = 0.0;
	real8 exittime = curtime + duration;
    Boolean abort = False;
	Boolean done = False;
	Boolean donepending = False;

	// OXT-Beyond: in the server engine on Linux "wait for messages" ends, and
	// "wait until" looks at its condition again, when there is something to read
	// from the standard input, or that is at its end. All waits looked there in
	// LiveCode, and nothing reads it: so a "wait 10 seconds" went round and round
	// until its time was over, with the input of a service or a cron job always.
	int t_input = -1;
#if defined(_LINUX_SERVER)
	if (anyevent)
		t_input = STDIN_FILENO;
#endif

	do
	{
		// IM-2014-03-06: [[ revBrowserCEF ]] call additional runloop callbacks
		DoRunloopActions();

		real8 eventtime = exittime;
        donepending = handlepending(curtime, eventtime, dispatch) ||
            (dispatch && s_screen_host != nil && s_screen_host -> DispatchEvent());
        
		bool t_signalled = siguser();
        
		if (s_screen_host != nil)
			s_screen_host -> QueueEvents();

		// OXT-Beyond: this can post a message (that a socket has been opened,
		// say), which is not in eventtime yet, and so can the script that a
		// signal had run. Then the wait below must not sleep until that time: it
		// only looks what has come, and the next pass sends the message.
		bool t_dispatched = false;
#if defined(FEATURE_NOTIFY)
		t_dispatched = OXTNotifyDispatch(dispatch == True);
		if ((t_dispatched || donepending) && anyevent)
			break;
#endif
		if (abort)
			break;
		if (OXTEngineIsQuitting())
            break;
        
		if (curtime < eventtime)
		{
			done = m_clock->Wait(donepending || t_dispatched || t_signalled ? 0 : eventtime - curtime, t_input);
			curtime = clocktime();
		}
		else
		{
			// OXT-Beyond: nothing to wait for, so read the clock all the
			// same. This pass's time was kept for the next one, and when
			// it was exactly a socket's time limit (IO_cleansockets gives
			// that limit as the time of the next event, and raises
			// socketTimeout only after it) every pass was at that same
			// instant: no timeout, no pending message ever came due, and
			// the wait went round for ever. Windows' clock here counts
			// whole milliseconds and a wait there ends on one, so a wait
			// without a user interface (-ui) hung there when a server did
			// not answer; with a finer clock the two are never equal.
			curtime = clocktime();
#if defined(TARGET_PLATFORM_WINDOWS)
			// OXT-Beyond: and look at the sockets. Nothing else does so on
			// Windows without windows: a script that only ever waited for no
			// time at all got no message of a socket there.
			if (dispatch && OXTsockets.GetCount() != 0)
				done = m_clock->Wait(0, -1);
#endif
		}
	}
	while (curtime < exittime  && !(anyevent && (done || donepending)));
    
    if (OXTEngineIsQuitting())
        abort = True;
    
    OXTDeletedObjectsLeaveWait(dispatch);
    m_wait_depth--;
    
	return abort;
}

void OXTUIDC::pingwait(void)
{
#if defined(_DESKTOP) && defined(FEATURE_NOTIFY)
	// MW-2013-06-14: [[ DesktopPingWait ]] Use the notify mechanism to wake up
	//   any running wait.
	OXTWakeUp();
#endif
}

void OXTUIDC::flushevents(uint2 e)
{ }
;

Boolean OXTUIDC::istripleclick()
{
	return OXTInputIsTripleClick();
}

bool OXTUIDC::getkeysdown(OXTListRef& r_list)
{
	r_list = OXTValueRetain(kOXTEmptyList);
	return true;
}

uint1 OXTUIDC::fontnametocharset(OXTStringRef p_fontname)
{
	return 0;
}

void OXTUIDC::activateIME(Boolean activate)
{}
void OXTUIDC::clearIME(Window w)
{}
void OXTUIDC::closeIME()
{}
void OXTUIDC::configureIME(int32_t x, int32_t y)
{}

void OXTUIDC::updatemenubar(Boolean force)
{
	OXTGroup *newMenuGroup;
	newMenuGroup = OXTMenusTakeMenubarToShow();
	if (newMenuGroup != NULL)
	{
		OXTButton *bptr;
		uint2 i = 0;
		uint2 which = 0;
		while ((bptr = (OXTButton *)newMenuGroup->findnum(CT_MENU, i)) != NULL)
		{
			bptr->findmenu();
			which++;
			i = which;
		}
	}
}

// MW-2014-04-16: [[ Bug 11690 ]] Rework pending message handling to take advantage
//   of messages[] now being a sorted list.
Boolean OXTUIDC::handlepending(real8& curtime, real8& eventtime, Boolean dispatch)
{
    Boolean t_handled;
    t_handled = False;

    // OXT-Beyond: what the background jobs (async.cpp) have ended with since
    // the last pass joins the pending messages here, due now, so that this
    // pass handles them as it would ones sent "in 0 seconds". One read of a
    // flag when no job has ended.
    OXTAsyncPostPending(curtime);

    for(uindex_t i = 0; i < m_messages.GetCount(); i++)
    {
        OXTPendingMessage t_msg = m_messages[i];
        
        // If the next message is later than curtime, we've not processed a message.
        if (t_msg.m_time > curtime)
            break;
        
        if (!dispatch && t_msg.m_id == 0 && OXTNameIsEqualToCaseless(*t_msg.m_message, OXTM_idle))
        {
            doshiftmessage(i, curtime + OXTInterfaceRateSettings() . idle_rate / 1000.0);
            continue;
        }
        
        if (dispatch || t_msg.m_id == 0)
        {
            // Remove this message from the queue
            cancelmessageindex(i, false);
            
            // If the object is still live, dispatch the message to it
            if (t_msg.m_object.IsValid())
            {
                OXTSaveprops sp;
                OXTU_saveprops(sp);
                OXTU_resetprops(False);
                t_msg.m_object->timer(*t_msg.m_message, t_msg.m_params);
                OXTU_restoreprops(sp);
                t_msg.DeleteParameters();
            }
            
            curtime = clocktime();
            
            t_handled = True;
            break;
        }
    }
    
    if (moving != NULL)
        handlemoves(curtime, eventtime);
    
	real8 stime = IO_cleansockets(curtime);
    if (stime < eventtime)
        eventtime = stime;
    
    // SN-2014-12-12: [[ Bug 13360 ]] We don't want to change the eventtime if the message is not forced to be dispatched nor internal
    if (m_messages.GetCount() > 0
            && (dispatch || m_messages[0].m_id == 0)
            && m_messages[0].m_time < eventtime)
        eventtime = m_messages[0].m_time;
    
    return t_handled;
}


Boolean OXTUIDC::getlockmoves() const
{
	return lockmoves;
}

void OXTUIDC::setlockmoves(Boolean b)
{
	if (lockmoves == b)
		return;

	lockmoves = b;

	if (lockmoves) {
		// then save the time the lock started
		locktime = clocktime(); 

	} else {
		// adjust the start time of each movement.
		real8 offset = clocktime() - locktime;
		if (moving != NULL)	{
			OXTMovingList *mptr = moving;
			do {
				mptr->starttime += offset;
				mptr = mptr->next();
			} while (mptr != moving);
		}
	}
}

void OXTUIDC::addmove(OXTObject *optr, OXTPoint *pts, uint2 npts,
                     real8 &duration, Boolean waiting)
{
	stopmove(optr, False);
	OXTMovingList *mptr = new (nothrow) OXTMovingList;
	mptr->appendto(moving);
	mptr->object = optr;
	mptr->pts = pts;
	mptr->lastpt = npts - 1;
	mptr->curpt = 0;
	mptr->dx = pts[1].x - pts[0].x;
	mptr->dy = pts[1].y - pts[0].y;
	mptr->donex = pts[1].x - (optr->getrect().width >> 1);
	mptr->doney = pts[1].y - (optr->getrect().height >> 1);
	mptr->waiting = waiting;

	real8 distance = 0.0;
	uint2 i;
	for (i = 0 ; i < mptr->lastpt ; i++)
	{
		real8 dx = pts[i + 1].x - pts[i].x;
		real8 dy = pts[i + 1].y - pts[i].y;
		distance += sqrt(dx * dx + dy * dy);
	}
	if (duration == 0.0)
	{
		// MW-2009-10-31: [[ Bug 8176 ]] Make sure we use a minimum of 1 in the divide!
		mptr->speed = OXTU_max(OXTInterfaceRateSettings() . move_speed, 1);
		duration = distance / mptr->speed;
	}
	else
		mptr->speed = distance / duration;
	mptr->duration = sqrt((double)(mptr->dx * mptr->dx
	                               + mptr->dy * mptr->dy)) / mptr->speed;
	OXTRectangle rect = optr->getrect();
	OXTRectangle newrect = rect;
	newrect.x = pts[0].x - (rect.width >> 1);
	newrect.y = pts[0].y - (rect.height >> 1);
	if (rect.x != newrect.x || rect.y != newrect.y)
	{
		// MW-2011-08-18: [[ Layers ]] Notify of position change.
		if (optr -> gettype() >= CT_GROUP)
			static_cast<OXTControl *>(optr)->layer_setrect(newrect, false);
		else
			optr -> setrect(newrect);
	}

	if (lockmoves) {
		mptr->starttime = locktime;
	} else {
		mptr->starttime = clocktime();
	}
}

bool OXTUIDC::listmoves(OXTExecContext& ctxt, OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	if (moving != NULL)
	{
		OXTMovingList *mptr = moving;
		do
		{
            if (mptr->object)
            {
                OXTAutoValueRef t_string;
                if (!mptr->object->names(P_LONG_ID, &t_string))
                    return false;
                if (!OXTListAppend(*t_list, *t_string))
                    return false;
            }
			mptr = mptr->next();
		}
		while (mptr != moving);
	}
	return OXTListCopy(*t_list, r_list);
}

void OXTUIDC::stopmove(OXTObject *optr, Boolean finish)
{
	if (moving != NULL)
	{
		OXTMovingList *mptr = moving;
		do
		{
			if (mptr->object.IsBoundTo(optr))
			{
				mptr->remove(moving);
				if (finish)
				{
					OXTRectangle rect = mptr->object->getrect();
					int2 donex = mptr->pts[mptr->lastpt].x - (rect.width >> 1);
					int2 doney = mptr->pts[mptr->lastpt].y - (rect.height >> 1);
					if (rect.x != donex || rect.y != doney)
					{
						OXTRectangle newrect = rect;
						newrect.x = donex;
						newrect.y = doney;

						// MW-2011-08-18: [[ Layers ]] Notify of position change.
						if (mptr->object -> gettype() >= CT_GROUP)
							mptr->object.GetAs<OXTControl>()->layer_setrect(newrect, false);
						else
							mptr->object->setrect(newrect);
					}
				}
				delete mptr;
				break;
			}
			mptr = mptr->next();
		}
		while (mptr != moving);
	}
}

void OXTUIDC::handlemoves(real8 &curtime, real8 &eventtime)
{
	if (lockmoves) 
		return;
	eventtime = curtime + (real8)OXTInterfaceRateSettings() . sync_rate / 1000.0;
	OXTMovingList *mptr = moving;
	Boolean moved = False;
	Boolean done = False;
	do
	{
        if (!mptr->object)
        {
            moving = mptr->prev();
            mptr->remove(moving);
            delete mptr;
            if (moving == NULL)
                mptr = NULL;
            else
                mptr = moving->next();
            continue;
        }
        
        OXTRectangle rect = mptr->object->getrect();
        OXTRectangle newrect = rect;
        real8 dt = 0.0;
        if (curtime >= mptr->starttime + mptr->duration
            || (rect.x == mptr->donex && rect.y == mptr->doney))
        {
            newrect.x = mptr->donex;
            newrect.y = mptr->doney;
            dt = curtime - (mptr->starttime + mptr->duration);
            done = True;
        }
        else
        {
            newrect.x = mptr->pts[mptr->curpt].x - (rect.width >> 1)
                        + (int2)(mptr->dx * (curtime - mptr->starttime) / mptr->duration);
            newrect.y = mptr->pts[mptr->curpt].y - (rect.height >> 1)
                        + (int2)(mptr->dy * (curtime - mptr->starttime) / mptr->duration);
        }
        if (newrect.x != rect.x || newrect.y != rect.y)
        {
            moved = True;
        
            // MW-2011-08-18: [[ Layers ]] Notify of position change.
            if (mptr->object -> gettype() >= CT_GROUP)
                mptr->object.GetAs<OXTControl>()->layer_setrect(newrect, false);
            else
                mptr->object->setrect(newrect);
        }

		if (done)
		{
			if (mptr->curpt < mptr->lastpt - 1)
			{
				do
				{
					mptr->curpt++;
					mptr->dx = mptr->pts[mptr->curpt + 1].x - mptr->pts[mptr->curpt].x;
					mptr->dy = mptr->pts[mptr->curpt + 1].y - mptr->pts[mptr->curpt].y;
					mptr->duration = sqrt((double)(mptr->dx * mptr->dx + mptr->dy
					                               * mptr->dy)) / mptr->speed;
					dt -= mptr->duration;
				}
				while (dt > 0.0 && mptr->curpt < mptr->lastpt - 1);
				mptr->duration = -dt;
				mptr->starttime = curtime;
				mptr->donex = mptr->pts[mptr->curpt + 1].x - (rect.width >> 1);
				mptr->doney = mptr->pts[mptr->curpt + 1].y - (rect.height >> 1);
			}
			else
			{
				moving = mptr->prev();
				mptr->remove(moving);
				if (!mptr->waiting)
                {
					if (OXTMessagesAreLocked())
						delaymessage(mptr->object, OXTM_move_stopped);
					else
						mptr->object->message(OXTM_move_stopped);
                }
				delete mptr;
				if (moving == NULL)
					mptr = NULL;
				else
					mptr = moving->next();
			}
			done = False;
		}
		else
			mptr = mptr->next();
	}
	while (mptr != NULL && mptr != moving);
		
	// MW-2012-12-09: [[ Bug 9905 ]] Make sure we update the screen if something
	//   moved (previously it only did so if there were still things to move also!).
	if (moved)
	{
		// MW-2011-09-08: [[ Redraw ]] Make sure the screen is updated.
		OXTRedrawUpdateScreen();
	}
}

bool OXTUIDC::siguser()
{
	bool t_sent = OXTUserSignalsAnswer();
#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)
	if (OXTS_answerendsignal())
		t_sent = true;
#endif
	return t_sent;
}

void OXTUIDC::seticon(uint4 p_icon)
{
}

void OXTUIDC::seticonmenu(OXTStringRef p_menu)
{
}

void OXTUIDC::configurestatusicon(uint32_t icon_id, OXTStringRef menu, OXTStringRef tooltip)
{
}

OXTPrinter *OXTUIDC::createprinter(void)
{
	return s_screen_host != nil ? s_screen_host -> CreateNullPrinter() : nil;
}

bool OXTUIDC::listprinters(OXTStringRef& r_printers)
{
	r_printers = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
	return true;
}

//

// TD-2013-07-01: [[ DynamicFonts ]]
bool OXTUIDC::loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle)
{
	return false;
}

bool OXTUIDC::unloadfont(OXTStringRef p_path, bool p_globally, void *r_loaded_font_handle)
{
	return false;
}

bool OXTUIDC::takechangedfonts(void)
{
	return false;
}

//

OXTDragAction OXTUIDC::dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint *p_image_offset)
{
	return DRAG_ACTION_NONE;
}

//

OXTScriptEnvironment *OXTUIDC::createscriptenvironment(OXTStringRef p_language)
{
	return NULL;
}

void OXTUIDC::enactraisewindows(void)
{

}
//

int32_t OXTUIDC::popupanswerdialog(OXTStringRef *p_buttons, uint32_t p_button_count, uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, bool p_blocking)
{
	return 0;
}

bool OXTUIDC::popupaskdialog(uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_initial, bool p_hint, OXTStringRef& r_result)
{
	return false;
}

//

void OXTUIDC::controlgainedfocus(OXTStack *s, uint32_t id)
{
}

void OXTUIDC::controllostfocus(OXTStack *s, uint32_t id)
{
}

//

void OXTUIDC::hidecursoruntilmousemoves(void)
{
    // Default action is to do nothing - Mac overrides and performs the
    // appropriate function.
}

int32_t OXTUIDC::getcursorextentbelowhotspot(void)
{
	// Unknown: the tooltip keeps the old distance (tooltip-placement.h).
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTUIDC::platform_get_display_handle(void *&r_display)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

void OXTUIDC::breakModalLoops()
{
    modal_loop* loop = m_modal_loops;
    while (loop != NULL)
    {
        loop->break_function(loop->context);
        loop->broken = true;
        loop = loop->chain;
    }
}

void OXTUIDC::modalLoopStart(modal_loop& info)
{
    info.chain = m_modal_loops;
    info.broken = false;
    m_modal_loops = &info;
}

void OXTUIDC::modalLoopEnd()
{
    m_modal_loops = m_modal_loops->chain;
}

////////////////////////////////////////////////////////////////////////////////

void OXTUIDC::getsystemappearance(OXTSystemAppearance &r_appearance)
{
	r_appearance = kOXTSystemAppearanceLight;
}

bool OXTUIDC::forcelightappearance(bool p_force)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////
