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
#include "currentstacks.h"
#include "engine-settings.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "eventqueue.h"
#include "osspec.h"
#include "redraw.h"
#include "exec-interface.h"
#include "graphics_util.h"

#include "mbldc.h"
#include "mblnotification.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblandroidthreads.h"
#include "mblandroidwindow.h"
#include "mblandroidopengl.h"
#include "nomemory.h"

#include <jni.h>
#include <android/log.h>

// What Android tells the engine: the functions that Java calls, on Android's thread, while the
// engine's stands still (mblandroidthreads.h). Those of the start and the end of the app are in
// mblandroidstart.cpp.

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRestart(JNIEnv *env, jobject object, jobject view) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doStart(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doStop(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPause(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doResume(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLowMemory(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doProcess(JNIEnv *env, jobject object, bool timedout) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doWait(JNIEnv *env, jobject object, double time, bool dispatch, bool anyevent) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doReconfigure(JNIEnv *env, jobject object, int x, int y, int w, int h, jobject bitmap) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doTouch(JNIEnv *env, jobject object, int action, int id, int timestamp, int x, int y) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doKeyPress(JNIEnv *env, jobject object, int modifiers, int char_code, int key_code) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShake(JNIEnv *env, jobject object, int action, jlong timestamp) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPhotoPickerCanceled(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPhotoPickerDone(JNIEnv *env, jobject object, jbyteArray data, jint size) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPhotoPickerError(JNIEnv *env, jobject object, jstring error) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMailDone(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMailCanceled(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doBackPressed(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMenuKey(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doSearchKey(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doOrientationChanged(JNIEnv *env, jobject object, jint orientation) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doSystemAppearanceChanged(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doTextDone(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doTextCanceled(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMediaDone(JNIEnv *env, jobject object, jstring p_media_content) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMediaCanceled(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doKeyboardShown(JNIEnv *env, jobject object, int height) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doKeyboardHidden(JNIEnv *env, jobject object) __attribute__((visibility("default")));
extern "C" JNIEXPORT jobject JNICALL Java_com_runrev_android_Engine_doGetFocusedRect(JNIEnv *env, jobject object) __attribute__((visibility("default")));

////////////////////////////////////////////////////////////////////////////////

static void quit(void)
{
	// IM-2013-05-01: [[ BZ 10586 ]] send shutdown message when closing due
	// to unhandled backKey message
	if (OXTDefaultStackGet() != nil)
		OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
	OXTEngineQuitAndExitHandlers();
	// IM-2013-05-01: [[ BZ 10586 ]] No longer call finishActivity from here,
	// instead wait for main loop to terminate in mobile_main() (mblandroidstart.cpp)
}

class OXTMessageEvent : public OXTCustomEvent
{
public:
	template <class C>
	static OXTMessageEvent* create(OXTObjectHandle p_object, const char *p_message)
	{
		OXTAutoPointer<C> t_event;
		t_event = new (nothrow) C;
		if (!t_event || !t_event->setMessage(p_message))
			return nil;

		t_event->setObject(p_object);

		return t_event . Release();
	}
    
    static OXTMessageEvent* create(OXTObjectHandle p_object, const char *p_message)
    {
        return create<OXTMessageEvent>(p_object, p_message);
    }

	void Dispatch(void)
	{
        //OXTLog("dispatch message \"%@\"", OXTNameGetString(m_message));
		if (m_object.IsValid())
			m_object -> message(*m_message);
	}

	void Destroy(void)
	{
		delete this;
	}

protected:
	OXTNewAutoNameRef m_message;
	OXTObjectHandle m_object;

	bool setMessage(const char *p_message)
	{
		return OXTNameCreateWithNativeChars((const char_t*)p_message, strlen(p_message), &m_message);
	}

	bool setObject(OXTObjectHandle p_object)
	{
		m_object = p_object;
		return true;
	}
};

class OXTBackPressedEvent : public OXTMessageEvent
{
public:
	void Dispatch()
	{
		//OXTLog("dispatching backPressed event", nil);
		if (m_object.IsValid())
		{
			Exec_stat t_stat = m_object -> message(*m_message);
			//OXTLog("message result: %d", t_stat);
			if (ES_PASS == t_stat || ES_NOT_HANDLED == t_stat)
			{
				//OXTLog("quiting", nil);
				quit();
			}
		}
	}
};

static void OXTAndroidBackPressed()
{
	if (OXTDefaultStackGet() == nil)
		return;

	OXTMessageEvent *t_event;
	OXTObjectHandle t_handle;
	t_handle = OXTDefaultStackGet()->getcurcard()->GetHandle();
	t_event = OXTMessageEvent::create<OXTBackPressedEvent>(t_handle, "backKey");
	OXTEventQueuePostCustom(t_event);
}

static void OXTAndroidMenuKey()
{
    if (OXTDefaultStackGet() == nil)
        return;
    
    OXTMessageEvent *t_event;
    OXTObjectHandle t_handle;
    t_handle = OXTDefaultStackGet()->getcurcard()->GetHandle();
    t_event = OXTMessageEvent::create(t_handle, "menuKey");
    OXTEventQueuePostCustom(t_event);
}

static void OXTAndroidSearchKey()
{
    if (OXTDefaultStackGet() == nil)
        return;
    
    //OXTLog("OXTAndroidSearchKey()", nil);
    OXTMessageEvent *t_event;
    OXTObjectHandle t_handle;
    t_handle = OXTDefaultStackGet()->getcurcard()->GetHandle();
    t_event = OXTMessageEvent::create(t_handle, "searchKey");
    OXTEventQueuePostCustom(t_event);
}

////////////////////////////////////////////////////////////////////////////////

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRestart(JNIEnv *env, jobject object, jobject view)
{
	OXTLog("doRestart called");
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doStart(JNIEnv *env, jobject object)
{
	OXTLog("doStart called");
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doStop(JNIEnv *env, jobject object)
{
	OXTLog("doStop called");
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPause(JNIEnv *env, jobject object)
{
	OXTLog("doPause called");
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doResume(JNIEnv *env, jobject object)
{
	OXTLog("doResume called");
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLowMemory(JNIEnv *env, jobject object)
{
	OXTLog("doLowMemory called");
	if (!OXTAndroidEngineIsOpen())
		return;
	static_cast<OXTScreenDC *>(OXTscreen) -> compact_memory();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doProcess(JNIEnv *env, jobject object, bool timedout)
{
	OXTAndroidEngineProcess(timedout);
}

// MW-2013-08-07: [[ ExternalsApiV5 ]] Native implementation of the Engine 'doWait'
//   method - just calls OXTScreenDC::wait().
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doWait(JNIEnv *env, jobject object, double time, bool dispatch, bool anyevent)
{
	if (!OXTAndroidEngineIsRunning() || !OXTAndroidEngineIsOpen())
		return;
	
	OXTscreen -> wait(time, dispatch, anyevent);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doReconfigure(JNIEnv *env, jobject object, int x, int y, int w, int h, jobject bitmap)
{
	OXTLog("doReconfigure(%d, %d, %d, %d, %p)", x, y, w, h, bitmap);

	if (!OXTAndroidEngineIsOpen())
		return;

	bool t_resizing_bitmap;
	t_resizing_bitmap = OXTAndroidWindowSetBitmap(env, x, y, bitmap);

    bool t_updated;
    static_cast<OXTScreenDC *>(OXTscreen) -> updatedisplayinfo(t_updated);

	// MW-2011-10-01: [[ Bug 9772 ]] If we are resizing, we do a 'fit window', else
	//   we yield to engine.
	if (t_resizing_bitmap)
		static_cast<OXTScreenDC *>(OXTscreen) -> do_fit_window();
	else
		co_yield_to_engine();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doTouch(JNIEnv *env, jobject object, int action, int id, int timestamp, int x, int y)
{
	if (!OXTAndroidEngineIsOpen())
		return;

	OXTEventTouchPhase t_phase;
	switch(action)
	{
		case 0: // DOWN
		case 5: // NON-PRIMARY DOWN
			t_phase = kOXTEventTouchPhaseBegan;
			break;
		case 1: // UP
		case 6: // NON-PRIMARY UP
			t_phase = kOXTEventTouchPhaseEnded;
			break;
		case 2: // MOVE
			t_phase = kOXTEventTouchPhaseMoved;
			break;
		case 3: // CANCEL
			t_phase = kOXTEventTouchPhaseCancelled;
			break;
		default:
			return;
	}

	OXTPoint t_loc;
	t_loc = OXTPointMake(x, y);
	
	// IM-2014-01-31: [[ HiDPI ]] Convert screen to logical coords
	t_loc = OXTscreen -> screentologicalpoint(t_loc);
	
	// MW-2014-01-06: [[ Bug 11641 ]] Make sure we use 'id + 1' for the id as it needs to be non-zero
	//   (non-nil) for 'getmouse()'. (Android touch ids are 0 based).
	static_cast<OXTScreenDC *>(OXTscreen) -> handle_touch(t_phase, (void *)(intptr_t)(id + 1), timestamp, t_loc.x, t_loc.y);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doKeyPress(JNIEnv *env, jobject object, int modifiers, int char_code, int key_code)
{
	//OXTLog("doTouch(%d, %d, %d, %d, %d)", action, id, timestamp, x, y);
	if (!OXTAndroidEngineIsOpen())
		return;
	static_cast<OXTScreenDC *>(OXTscreen) -> handle_key_press(modifiers, char_code, key_code);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShake(JNIEnv *env, jobject object, int action, jlong timestamp)
{
	OXTLog("doShake(%d, %d)", action, timestamp);
	if (!OXTAndroidEngineIsOpen())
		return;
	static_cast<OXTScreenDC *>(OXTscreen) -> handle_motion((OXTEventMotionType)action, timestamp);
}

void OXTAndroidPhotoPickCanceled();
void OXTAndroidPhotoPickDone(const char *p_data, uint32_t p_size);
void OXTAndroidPhotoPickError(const char *p_error);

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPhotoPickerCanceled(JNIEnv *env, jobject object)
{
	OXTAndroidPhotoPickCanceled();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPhotoPickerDone(JNIEnv *env, jobject object, jbyteArray data, jint size)
{
	jbyte *t_bytes = env->GetByteArrayElements(data, nil);
	OXTAndroidPhotoPickDone((char *)t_bytes, size);
	env->ReleaseByteArrayElements(data, t_bytes, 0);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPhotoPickerError(JNIEnv *env, jobject object, jstring error)
{
	const char *t_err_str = nil;
	t_err_str = env->GetStringUTFChars(error, nil);
	OXTAndroidPhotoPickError(t_err_str);
	env->ReleaseStringUTFChars(error, t_err_str);
}

void OXTAndroidMailDone();
void OXTAndroidMailCanceled();

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMailDone(JNIEnv *env, jobject object)
{
	OXTAndroidMailDone();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMailCanceled(JNIEnv *env, jobject object)
{
	OXTAndroidMailCanceled();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doBackPressed(JNIEnv *env, jobject object)
{
	if (OXTAndroidEngineIsOpen())
		OXTAndroidBackPressed();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMenuKey(JNIEnv *env, jobject object)
{
	if (OXTAndroidEngineIsOpen())
		OXTAndroidMenuKey();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doSearchKey(JNIEnv *env, jobject object)
{
	if (OXTAndroidEngineIsOpen())
		OXTAndroidSearchKey();
}

void OXTAndroidOrientationChanged(int orientation);

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doOrientationChanged(JNIEnv *env, jobject object, jint orientation)
{
	if (OXTAndroidEngineIsOpen())
		OXTAndroidOrientationChanged(orientation);
}

//////////

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doSystemAppearanceChanged(JNIEnv *env, jobject object)
{
	if (OXTAndroidEngineIsOpen())
		OXTNotificationPostSystemAppearanceChanged();
}

//////////

struct OXTKeyboardActivatedEvent: public OXTCustomEvent
{
	OXTKeyboardActivatedEvent(float p_height)
	{
		m_height = p_height;
	}

	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
        OXTscreen -> cleardisplayinfocache();
        OXTDefaultStackGet() -> getcurcard() -> message(OXTM_keyboard_activated);
	}
	
private:
	float m_height;
};

struct OXTKeyboardDeactivatedEvent: public OXTCustomEvent
{
	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
        OXTscreen -> cleardisplayinfocache();
        OXTDefaultStackGet() -> getcurcard() -> message(OXTM_keyboard_deactivated);
	}
};

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doKeyboardShown(JNIEnv *env, jobject object, int height)
{
	if (OXTAndroidEngineIsOpen())
		OXTEventQueuePostCustom(new OXTKeyboardActivatedEvent(height));
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doKeyboardHidden(JNIEnv *env, jobject object)
{
	if (OXTAndroidEngineIsOpen())
		OXTEventQueuePostCustom(new OXTKeyboardDeactivatedEvent);
}

//////////

void OXTAndroidTextDone();
void OXTAndroidTextCanceled();

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doTextDone(JNIEnv *env, jobject object)
{
	OXTAndroidTextDone();
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doTextCanceled(JNIEnv *env, jobject object)
{
	OXTAndroidTextCanceled();
}

void OXTAndroidMediaDone(OXTStringRef s_media_content);
void OXTAndroidMediaCanceled();

static OXTStringRef s_media_content = nil;

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMediaDone(JNIEnv *env, jobject object, jstring p_media_content)
{
	OXTLog("doMediaDone called - passing arg");

    if (s_media_content != nil)
        OXTValueRelease(s_media_content);
    s_media_content = nil;
    
    if (p_media_content != nil)
	{
		OXTOrTellScript(OXTJavaStringToStringRef(env, p_media_content, s_media_content));
	}

	OXTAndroidMediaDone(s_media_content);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMediaCanceled(JNIEnv *env, jobject object)
{
	OXTAndroidMediaCanceled();
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLaunchFromUrl(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLaunchFromUrl(JNIEnv *env, jobject object, jstring url)
{
	OXTAutoStringRef t_url_str;
    if (OXTAndroidEngineIsOpen() && OXTJavaStringToStringRef(env, url, &t_url_str))
        OXTNotificationPostUrlWakeUp(*t_url_str);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLaunchDataChanged(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLaunchDataChanged(JNIEnv *env, jobject object)
{
	if (OXTAndroidEngineIsOpen())
		OXTNotificationPostLaunchDataChanged();
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_OpenGLView_doSurfaceCreated(JNIEnv *env, jobject object, jobject view) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_OpenGLView_doSurfaceDestroyed(JNIEnv *env, jobject object, jobject view) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_OpenGLView_doSurfaceChanged(JNIEnv *env, jobject object, jobject view) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_OpenGLView_doSurfaceCreated(JNIEnv *env, jobject object, jobject p_view)
{
	OXTLog("doSurfaceCreated called");

	OXTAndroidOpenGLSurfaceCreated(env, p_view);
}

static void doSurfaceDestroyedCallback(void *)
{
	// Make sure we do a full redraw when we get the surface back. We must do this
	// before we finish the OpenGL context as we could make OpenGL calls at this
	// point.
	if (OXTAndroidEngineIsOpen() && OXTAndroidOpenGLIsOn())
		OXTRedrawDirtyScreen();

	OXTAndroidOpenGLSurfaceLost();
}

JNIEXPORT void JNICALL Java_com_runrev_android_OpenGLView_doSurfaceDestroyed(JNIEnv *env, jobject object, jobject p_view)
{
	OXTLog("doSurfaceDestroyed called");

	co_yield_to_engine_and_call(doSurfaceDestroyedCallback, nil);

	OXTAndroidOpenGLForgetView(env);
}

static void doSurfaceChangedCallback(void *p_is_init)
{
	bool t_is_init;
	t_is_init = (bool)p_is_init;

	OXTAndroidOpenGLSurfaceReady(t_is_init);

	// Force a redraw of the current window. If this is an initializing change,
	// re-render the whole screen.
	if (t_is_init)
		OXTRedrawUpdateScreen();
	else
		static_cast<OXTScreenDC *>(OXTscreen) -> refresh_current_window();
}

JNIEXPORT void JNICALL Java_com_runrev_android_OpenGLView_doSurfaceChanged(JNIEnv *env, jobject object, jobject p_view)
{
	OXTLog("doSurfaceChanged called");

	if (!OXTAndroidEngineIsOpen())
		return;

	bool t_is_init;
	t_is_init = OXTAndroidOpenGLSetView(env, p_view);

	co_yield_to_engine_and_call(doSurfaceChangedCallback, (void *)t_is_init);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT jstring JNICALL Java_com_runrev_android_Engine_doGetCustomPropertyValue(JNIEnv *env, jobject object, jstring set, jstring property) __attribute__((visibility("default")));
JNIEXPORT jstring JNICALL Java_com_runrev_android_Engine_doGetCustomPropertyValue(JNIEnv *env, jobject object, jstring set, jstring property)
{
    // (There is no stack yet before the first one opens)
    if (!OXTAndroidEngineIsOpen() || OXTDefaultStackGet() == nil)
        return nil;

    bool t_success = true;

    jstring t_js = nil;

    OXTAutoStringRef t_property, t_set;

    t_success = OXTJavaStringToStringRef(env, set, &t_set) && OXTJavaStringToStringRef(env, property, &t_property);

    OXTNewAutoNameRef t_set_name, t_prop_name;
    t_success = t_success &&
        OXTNameCreate(*t_set, &t_set_name) &&
        OXTNameCreate(*t_property, &t_prop_name);

    OXTExecValue t_value;
    OXTExecContext ctxt(nil, nil, nil);
    
    if (t_success && OXTDefaultStackGet() -> getcustomprop(ctxt, *t_set_name, *t_prop_name, nil, t_value))
    {
        OXTAutoStringRef t_string_value;
        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , kOXTExecValueTypeStringRef, &(&t_string_value));

        if (!ctxt . HasError())
            t_success = OXTJavaStringFromStringRef(env, *t_string_value, t_js);
    }

    return t_js;
}

////////////////////////////////////////////////////////////////////////////////

JNIEXPORT jobject JNICALL Java_com_runrev_android_Engine_doGetFocusedRect(JNIEnv *env, jobject object)
{
    if (!OXTAndroidEngineIsOpen() || OXTDefaultStackGet() == nil)
        return nullptr;

    OXTObject *t_object = OXTField::getactive();
    if (t_object == nullptr)
    {
        t_object = OXTDefaultStackGet()->getcard()->getkfocused();
    }
    
    if (t_object == nullptr)
    {
        t_object = OXTDefaultStackGet()->getcard();
    }
    
    if (t_object == nullptr)
    {
        return nullptr;
    }
    
    OXTRectangle t_object_rect = t_object -> getrect();
    OXTGAffineTransform t_transform = OXTDefaultStackGet()->getdevicetransform();
    
    OXTRectangle t_transformed_object_rect =
            OXTRectangleGetTransformedBounds(t_object_rect, t_transform);
    
    jclass t_class = env->FindClass("android/graphics/Rect");
    if (t_class == nullptr)
    {
        return nullptr;
    }
    
    jmethodID t_constructor = env->GetMethodID(t_class, "<init>", "(IIII)V");
    if (t_constructor == nullptr)
    {
        return nullptr;
    }
    jobject t_rect = env->NewObject(t_class,
                                    t_constructor,
                                    t_transformed_object_rect.x,
                                    t_transformed_object_rect.y,
                                    t_transformed_object_rect.x + t_transformed_object_rect.width,
                                    t_transformed_object_rect.y + t_transformed_object_rect.height);

    return t_rect;
}

////////////////////////////////////////////////////////////////////////////////

// What an external or another thread wants to have run on one of the two (externalv1.cpp)

bool android_run_on_main_thread(void *p_callback, void *p_callback_state, int p_options);

typedef void (*OXTExternalThreadOptionalCallback)(void *state);
typedef void (*OXTExternalThreadRequiredCallback)(void *state, int flags);
enum
{
	// Post the callback and wait until the callback is invoked
	kOXTExternalRunOnMainThreadSend = 0 << 0,
	// Post the callback and return immediately
	kOXTExternalRunOnMainThreadPost = 1 << 0,
	// The callback does not have to be executed
	kOXTExternalRunOnMainThreadOptional = 0 << 1,
	// The callback has to be executed (changes signature)
	kOXTExternalRunOnMainThreadRequired = 1 << 1,
	// The callback should be invoked in a script-safe environment
	kOXTExternalRunOnMainThreadSafe = 0 << 2,
	// The callback should can be invoked in a non-script-safe environment
	kOXTExternalRunOnMainThreadUnsafe = 1 << 2,
	// The callback should be invoked as soon as possible
	kOXTExternalRunOnMainThreadImmediate = 0 << 3,
	// The callback should be invoked synchronized to the event queue
	kOXTExternalRunOnMainThreadDeferred = 1 << 3,
	// Call the callback on the UI thread (Android only at the moment).
	kOXTExternalRunOnMainThreadJumpToUI = 1 << 4,
	// Call the callback on the Engine thread (Android only at the moment).
	kOXTExternalRunOnMainThreadJumpToEngine = 2 << 4,
};

class OXTRunOnMainThreadEvent: public OXTCustomEvent
{
public:
	OXTRunOnMainThreadEvent(void *p_callback, void *p_callback_context, int p_options)
	{
		m_callback = p_callback;
		m_callback_context = p_callback_context;
		m_options = p_options;
		m_dispatched = false;
	}
	
	void Destroy(void)
	{
		if (!m_dispatched && (m_options & kOXTExternalRunOnMainThreadRequired) != 0)
			((OXTExternalThreadRequiredCallback)m_callback)(m_callback_context, 1);
		delete this;
	}
	
	void Dispatch(void)
	{
		m_dispatched = true;
		
		if ((m_options & kOXTExternalRunOnMainThreadRequired) != 0)
			((OXTExternalThreadRequiredCallback)m_callback)(m_callback_context, 0);
		else
			((OXTExternalThreadOptionalCallback)m_callback)(m_callback_context);
	}
	
private:
	void *m_callback;
	void *m_callback_context;
	int m_options;
	bool m_dispatched;
};

class OXTRunOnMainThreadHelper
{
public:
	OXTRunOnMainThreadHelper(void *p_callback, void *p_callback_context, int p_options)
	{
		m_callback = p_callback;
		m_callback_context = p_callback_context;
		m_options = p_options;
	}
	
	void Dispatch(void)
	{
		android_run_on_main_thread(m_callback, m_callback_context, m_options);
	}
	
	static void DispatchThunk(void *self)
	{
		((OXTRunOnMainThreadHelper *)self) -> Dispatch();
		delete ((OXTRunOnMainThreadHelper *)self);
	}
	
private:
	void *m_callback;
	void *m_callback_context;
	int m_options;
};

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doNativeNotify(JNIEnv *env, jobject object, jlong p_callback, jlong p_context) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doNativeNotify(JNIEnv *env, jobject object, jlong p_callback, jlong p_context)
{
	// (The external whose function it is has gone with the engine)
	if (OXTAndroidEngineIsOpen())
		co_yield_to_engine_and_call((co_yield_callback_t)p_callback, (void *)p_context);
}

bool android_run_on_main_thread(void *p_callback, void *p_callback_state, int p_options)
{
	// If this is a jump, then handle things differently.
	if ((p_options & (kOXTExternalRunOnMainThreadJumpToUI | kOXTExternalRunOnMainThreadJumpToEngine)) != 0)
	{
		if ((p_options & ~(kOXTExternalRunOnMainThreadJumpToUI | kOXTExternalRunOnMainThreadJumpToEngine)) != 0)
			return false;
		
		if ((p_options & kOXTExternalRunOnMainThreadJumpToUI) != 0)
		{
			if (OXTAndroidIsOnAndroidThread())
				((co_yield_callback_t)p_callback)(p_callback_state);
			else
				co_yield_to_android_and_call((co_yield_callback_t)p_callback, p_callback_state);
		}
		else
		{
			if (OXTAndroidIsOnEngineThread())
				((co_yield_callback_t)p_callback)(p_callback_state);
			else
				co_yield_to_engine_and_call((co_yield_callback_t)p_callback, p_callback_state);
		}
		
		return true;
	}
	
	// If the current thread is not the engine thread, then we must poke
	// the main thread (i.e. we are on a non-main thread).
	if (!OXTAndroidIsOnEngineThread() &&
	    !OXTAndroidIsOnAndroidThread())
	{
		if ((p_options & kOXTExternalRunOnMainThreadPost) == 0)
		{
			__android_log_print(ANDROID_LOG_INFO, "LiveCode", "RunOnMainThread send from non-main thread not implemented.");
			abort();
			return false;
		}
		
		OXTRunOnMainThreadHelper *t_helper;
		t_helper = new (nothrow) OXTRunOnMainThreadHelper(p_callback, p_callback_state, p_options);
		OXTAndroidEngineCall("nativeNotify", "vjj", nil, reinterpret_cast<jlong>(OXTRunOnMainThreadHelper::DispatchThunk), reinterpret_cast<jlong>(t_helper));
        return true;
	}
	
	// Unsafe and immediate -> queue and perform
	if ((p_options & (kOXTExternalRunOnMainThreadDeferred | kOXTExternalRunOnMainThreadUnsafe)) == (kOXTExternalRunOnMainThreadUnsafe | kOXTExternalRunOnMainThreadImmediate))
	{
		if ((p_options & kOXTExternalRunOnMainThreadPost) == 0)
		{
			if ((p_options & kOXTExternalRunOnMainThreadRequired) != 0)
				((OXTExternalThreadRequiredCallback)p_callback)(p_callback_state, 0);
			else
				((OXTExternalThreadOptionalCallback)p_callback)(p_callback_state);
			return true;
		}
		
		OXTRunOnMainThreadHelper *t_helper;
		t_helper = new (nothrow) OXTRunOnMainThreadHelper(p_callback, p_callback_state, p_options & ~kOXTExternalRunOnMainThreadPost);
		OXTAndroidEngineCall("nativeNotify", "vjj", nil, reinterpret_cast<jlong>(OXTRunOnMainThreadHelper::DispatchThunk), reinterpret_cast<jlong>(t_helper));
        return true;
	}
	
	// Safe and immediate -> post to front of event queue
	// Unsafe/Safe and deferred -> post to back of event queue
	OXTRunOnMainThreadEvent *t_event;
	t_event = new (nothrow) OXTRunOnMainThreadEvent(p_callback, p_callback_state, p_options);
	if ((p_options & kOXTExternalRunOnMainThreadDeferred) != 0)
		OXTEventQueuePostCustom(t_event);
	else
		OXTEventQueuePostCustomAtFront(t_event);
	
	return true;
}
