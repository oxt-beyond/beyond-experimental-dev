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

#include "globals.h"
#include "engine-settings.h"
#include "stack.h"
#include "field.h"
#include "notify.h"
#include "eventqueue.h"
#include "redraw.h"
#include "scriptflow.h"
#include "exec-interface.h"

#include "mbldc.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblandroidthreads.h"
#include "nomemory.h"

#include <jni.h>
#include <android/bitmap.h>

////////////////////////////////////////////////////////////////////////////////

Boolean OXTScreenDC::open(void)
{
	common_open();

	// We don't need to do anything to initialize the view, as that is done
	// by the Java wrapper.

	return True;
}

Boolean OXTScreenDC::close(Boolean p_force)
{
	return True;
}

//////////

bool OXTScreenDC::hasfeature(OXTPlatformFeature p_feature)
{
	return false;
}

OXTNameRef OXTScreenDC::getdisplayname(void)
{
	return OXTN_android;
}

OXTNameRef OXTScreenDC::getvendorname(void)
{
	return OXTN_android;
}

uint2 OXTScreenDC::getwidthmm()
{
	return 32;
}

uint2 OXTScreenDC::getheightmm()
{
	return 48;
}

uint2 OXTScreenDC::getmaxpoints()
{
	return 4096;
}

uint2 OXTScreenDC::getvclass()
{
	return TrueColor;
}

uint2 OXTScreenDC::getdepth()
{
	return 32;
}

uint2 OXTScreenDC::getpad()
{
	return 32;
}

Window OXTScreenDC::getroot()
{
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////

void *OXTScreenDC::GetNativeWindowHandle(Window p_window)
{
	if (p_window == nil)
		return nil;
	
	return OXTAndroidGetContainer();
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::beep(void)
{
	OXTAndroidEngineRemoteCall("doBeep", "vi", nil, 1);
}

bool OXTScreenDC::setbeepsound(OXTStringRef p_beep_sound)
{
	return false;
}

bool OXTScreenDC::getbeepsound(OXTStringRef& r_beep_sound)
{
	r_beep_sound = OXTValueRetain(kOXTEmptyString);
	return true;
}

void OXTScreenDC::getbeep(uint4 property, int4& r_value)
{
	// (Android has none of these settings)
	r_value = 0;
}

void OXTScreenDC::setbeep(uint4 property, int4 beep)
{
}

////////////////////////////////////////////////////////////////////////////////

OXTImageBitmap *OXTScreenDC::snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size)
{
	// scale rectangle from logical -> device coords
	OXTRectangle t_rect;
	t_rect = logicaltoscreenrect(r);
	
	// don't scale size - we want the bitmap to be sized to logical coords.
	int16_t t_size_width, t_size_height;
	if (size != nil)
	{
		t_size_width = size->x;
		t_size_height = size->y;
	}
	else
	{
		t_size_width = r.width;
		t_size_height = r.height;
	}
	
	jobject t_bitmap;
	// get snapshot image as java Bitmap object
	OXTAndroidEngineRemoteCall("getSnapshotBitmapAtSize", "oiiiiii", &t_bitmap, t_rect.x, t_rect.y, t_rect.width, t_rect.height, t_size_width, t_size_height);
	if (t_bitmap == nil)
		return nil;
	
	// read Bitmap info & data into OXTImageBitmap struct
	JNIEnv *env;
	env = OXTJavaGetThreadEnv();
	AndroidBitmapInfo t_info;
	AndroidBitmap_getInfo(env, t_bitmap, &t_info);
	
	OXTImageBitmap t_imagebitmap;
	t_imagebitmap.width = t_info.width;
	t_imagebitmap.height = t_info.height;
	t_imagebitmap.stride = t_info.stride;
	
	if (AndroidBitmap_lockPixels(env, t_bitmap, (void**)&t_imagebitmap.data) < 0)
		return nil;
	
	OXTImageBitmapCheckTransparency(&t_imagebitmap);
	
	OXTImageBitmap *t_copy;
	t_copy = nil;
	
	// return a copy of the image bitmap
	OXTOrTellScript(OXTImageCopyBitmap(&t_imagebitmap, t_copy));
	
	AndroidBitmap_unlockPixels(env, t_bitmap);
	
	return t_copy;
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTScreenDC::wait(real8 duration, Boolean dispatch, Boolean anyevent)
{
    OXTDeletedObjectsEnterWait(dispatch);
    
	real8 curtime = clocktime();

	if (duration < 0.0)
		duration = 0.0;

	real8 exittime = curtime + duration;

	Boolean abort = False;
	Boolean done = False;

	m_wait_depth++;

	JNIEnv *t_env;
	t_env = (JNIEnv *)OXTAndroidGetScriptJavaEnv();

	do
	{
		t_env->PushLocalFrame(0);

		// IM-2014-03-06: [[ revBrowserCEF ]] Call additional runloop callbacks
		DoRunloopActions();

        // MM-2015-06-05: [[ MobileSockets ]] Dispatch any waiting notifications.
        // (What comes from now on breaks the wait again.)
        OXTAndroidWaitLooks();
        if (OXTNotifyDispatch(dispatch == True) && anyevent)
        {
			t_env->PopLocalFrame(nullptr);
            break;
        }

		real8 eventtime = exittime;
		if (handlepending(curtime, eventtime, dispatch))
		{
			if (anyevent)
				done = True;

			if (OXTEngineIsQuitting())
			{
			t_env->PopLocalFrame(nullptr);
				abort = True;
				break;
			}
		}

		if (dispatch && OXTEventQueueDispatch())
		{
			if (anyevent)
			{
				t_env->PopLocalFrame(nullptr);
				done = True;
				break;
			}

			if (OXTEngineIsQuitting())
			{
				t_env->PopLocalFrame(nullptr);
				abort = True;
				break;
			}
		}

		// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
		//   any engine event handling methods need us to.
		OXTRedrawUpdateScreen();

		t_env->PopLocalFrame(nullptr);

		// Get the time now
		curtime = clocktime();

		// And work out how long to sleep for.
		real8 t_sleep;
		t_sleep = 0.0;
		if (curtime >= exittime)
			done = True;
		else if (!done && eventtime > curtime)
			t_sleep = OXTMin(eventtime - curtime, exittime - curtime);

		// At this point we yield to android, requesting that we get control back
		// within the specified time.
		bool t_broken;
		//OXTLog("Yielding to android for %lf (anyevent = %d)", t_sleep, anyevent);
		t_broken = co_yield_to_android_and_wait(t_sleep, anyevent);
		//OXTLog("Control returned to engine (broken = %d)", t_broken);

		// If the wait was broken before timeout and we are qutting on any
		// event, we are done.
		if (t_broken && anyevent)
			done = True;

		// If 'quit' has been set then we must have got a finalization request
		// OXT-Beyond: and so has the engine once Android has destroyed the
		// activity (doDestroy): a wait ends there, aborted as for quit, and
		// a script's wait raises the wait error ("wait: aborted") where it
		// waited out its time before, while doDestroy held Android's thread,
		// and Android called the app not responding (a density change in the
		// probe's 20 s wait, run 42558963714 of android-engine.yml). In
		// LiveCode 9.6.3 the app hung there for good (doDestroy says why), so
		// no script went on after its wait either
		if (OXTEngineIsQuitting() || !OXTAndroidEngineIsRunning())
		{
			abort = True;
			break;
		}
	}
	while(!done);

	m_wait_depth--;

	// MW-2012-09-19: [[ Bug 10218 ]] Make sure we update the screen in case
	//   any engine event handling methods need us to.
	OXTRedrawUpdateScreen();
    
    OXTDeletedObjectsLeaveWait(dispatch);
    
	return abort;
}

bool OXTAndroidWaitForAnswer(bool p_dispatch, double p_seconds)
{
	OXTscreen -> wait(p_seconds, p_dispatch, True);
	if (OXTAndroidEngineIsRunning())
		return true;

	OXTExitToTop::SetAsked(true);
	return false;
}

// MW-2011-08-16: [[ Wait ]] This is a no-op on Android at the moment.
void OXTScreenDC::pingwait(void)
{
	OXTAndroidEngineRemoteCall("wakeEngineThread", "v", nil);
}

////////////////////////////////////////////////////////////////////////////////

extern int32_t OXTInterfaceAndroidKeyboardEnumFromOXTExecEnum(OXTInterfaceKeyboardType p_type);
extern int32_t OXTInterfaceAndroidReturnKeyTypeEnumFromOXTExecEnum(OXTInterfaceReturnKeyType p_type);
void OXTScreenDC::activateIME(Boolean activate)
{
    int32_t t_keyboard_type = 0;
    intenum_t t_field_keyboard_type = kOXTInterfaceKeyboardTypeNone;
    
    int32_t t_return_key_type = 0;
    intenum_t t_field_return_key_type = kOXTInterfaceReturnKeyTypeNone;
    
    if (OXTField *t_field = OXTField::getactive())
    {
        t_field_keyboard_type = t_field->getkeyboardtype();
        t_field_return_key_type = t_field->getreturnkeytype();
    }
    
    if (t_field_keyboard_type != kOXTInterfaceKeyboardTypeNone)
    {
        t_keyboard_type = OXTInterfaceAndroidKeyboardEnumFromOXTExecEnum(static_cast<OXTInterfaceKeyboardType>(t_field_keyboard_type));
    }
    
    if (t_field_return_key_type != kOXTInterfaceReturnKeyTypeNone)
    {
        t_return_key_type = OXTInterfaceAndroidReturnKeyTypeEnumFromOXTExecEnum(static_cast<OXTInterfaceReturnKeyType>(t_field_return_key_type));
    }
    
    OXTAndroidEngineRemoteCall("setTextInputVisible", "vbii", nil, activate, t_keyboard_type, t_return_key_type);
}

void OXTScreenDC::closeIME()
{
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::do_take_focus(void)
{
}

void OXTScreenDC::refresh_current_window(void)
{
    if (m_current_window == nil)
        return;
    
    OXTStack *t_stack = (OXTStack *)m_current_window;
    
    t_stack -> dirtyrect(t_stack -> view_getstackvisiblerect());
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::getsystemappearance(OXTSystemAppearance &r_appearance)
{
	int t_system_appearance;
	OXTAndroidEngineRemoteCall("getSystemAppearance", "i", &t_system_appearance);
	
	r_appearance = static_cast<OXTSystemAppearance>(t_system_appearance);
}

////////////////////////////////////////////////////////////////////////////////

OXTUIDC *OXTCreateScreenDC(void)
{
	return new OXTScreenDC;
}

////////////////////////////////////////////////////////////////////////////////
