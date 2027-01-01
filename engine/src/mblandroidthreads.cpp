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

#include "scriptflow.h"
#include "uidc.h"
#include "wakeup.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblandroidthreads.h"

#include <jni.h>
#include "oxtmanagedpthread.h"
#include <atomic>

// The two threads of an app, and the calls of Java that they make (mblandroidthreads.h)

// The android port uses two threads in a co-operative fashion to handle the
// fact we don't have direct access to the run-loop. The Android UI runs on one
// thread, while the engine runs on its own.

static OXTManagedPThread s_android_ui_thread;
static OXTManagedPThread s_android_engine_thread;

static OXTManagedPThread *s_coroutine_thread;
static pthread_mutex_t s_coroutine_mutex;
static pthread_cond_t s_coroutine_condition;

// Resolved method ids
static jmethodID s_schedule_wakeup_method = 0;
// OXT-Beyond: Engine.breakWait, or 0 with Classes that have none
static jmethodID s_break_wait_method = 0;
static jmethodID s_invalidate_method = 0;

// The Java VM that we are bound to. This is set in the JNI_OnLoad startup
// function.
static JavaVM *s_java_vm = nullptr;
// The JNIEnv for the android UI thread.
static JNIEnv *s_android_ui_env = nullptr;
// The JNI environment pointer *for our auxiliary thread*. This only has lifetime
// as long as 'mobile_main' is running.
static JNIEnv *s_java_env = nullptr;

// Wakeup vars - used to determine whether to post a wakeup message on yield
// to android.
static bool s_schedule_wakeup = false;
static uint32_t s_schedule_wakeup_timeout = 0;
static bool s_schedule_wakeup_breakable = false;
static bool s_schedule_wakeup_was_broken = false;

static co_yield_callback_t s_yield_callback = nullptr;
static void *s_yield_callback_context = nullptr;

// What has changed in the bitmap of the view, for Android to draw
static OXTGRegionRef s_android_bitmap_dirty_region = nil;

// This is the JNI reference to our display/view instance.
static jobject s_android_activity = nullptr;
static jobject s_android_container = nullptr;
static jobject s_android_view = nullptr;
static jobject s_android_view_class = nullptr;
static jobject s_android_class_loader = nullptr;

// If this is false, then it means the engine broke somehow.
static bool s_engine_running = false;

// OXT-Beyond: whether the engine thread has finished (co_leave_engine),
// which doDestroy waits for
static bool s_engine_left = false;

// Whether it has started and not closed yet (OXTAndroidEngineIsOpen)
static bool s_engine_open = false;

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) __attribute__((visibility("default")));

// This is called when our native bundle is loaded. We use it to cache the JavaVM
// pointer.
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved)
{
	s_java_vm = vm;
	vm -> GetEnv((void **)&s_android_ui_env, JNI_VERSION_1_2);

	return JNI_VERSION_1_2;
}

JNIEnv *OXTJavaGetThreadEnv()
{
    JNIEnv *t_env = nil;
    s_java_vm->GetEnv((void**)&t_env, JNI_VERSION_1_2);
    return t_env;
}

JNIEnv *OXTJavaAttachCurrentThread()
{
    JNIEnv *t_env;
    t_env = nil;
    if (s_java_vm -> AttachCurrentThread(&t_env, nil) < 0)
        return nil;
    return t_env;
}

void OXTJavaDetachCurrentThread()
{
    s_java_vm -> DetachCurrentThread();
}

////////////////////////////////////////////////////////////////////////////////

static void co_yield(OXTManagedPThread & p_yieldee)
{
	pthread_mutex_lock(&s_coroutine_mutex);
	s_coroutine_thread = &p_yieldee;
	pthread_mutex_unlock(&s_coroutine_mutex);

	pthread_cond_signal(&s_coroutine_condition);

	pthread_mutex_lock(&s_coroutine_mutex);
	while (!s_coroutine_thread->IsCurrent())
		pthread_cond_wait(&s_coroutine_condition, &s_coroutine_mutex);
	pthread_mutex_unlock(&s_coroutine_mutex);
}

static void co_enter_engine(void)
{
	pthread_mutex_lock(&s_coroutine_mutex);
	while (!s_coroutine_thread->IsCurrent())
		pthread_cond_wait(&s_coroutine_condition, &s_coroutine_mutex);
	pthread_mutex_unlock(&s_coroutine_mutex);
}

void co_leave_engine(void)
{
	pthread_mutex_lock(&s_coroutine_mutex);
	s_engine_left = true;
	s_coroutine_thread = &s_android_ui_thread;
	pthread_mutex_unlock(&s_coroutine_mutex);

	pthread_cond_signal(&s_coroutine_condition);
}

static bool invalidate_rect(void *p_context, const OXTGIntegerRectangle &p_rect)
{
	s_android_ui_env -> CallVoidMethod(s_android_view, s_invalidate_method,
									   p_rect.origin.x, p_rect.origin.y,
									   p_rect.origin.x + p_rect.size.width,
									   p_rect.origin.y + p_rect.size.height);

	return true;
}

// IM-2014-06-11: [[ GraphicsPerformance ]] Call invalidate method on Java bitmap view
static void invalidate_region(OXTGRegionRef p_region)
{
	OXTGRegionIterate(p_region, invalidate_rect, nil);
}

void co_yield_to_engine(void)
{
	// (Nobody gives this thread its turn back when the engine's thread has finished. The surface of an
	// OpenGL view can go later than that)
	if (s_engine_left)
		return;

	co_yield(s_android_engine_thread);

	// Service callbacks while we have them.
	while(s_yield_callback != nil)
	{
		co_yield_callback_t t_callback;
		void *t_context;

		t_callback = s_yield_callback;
		t_context = s_yield_callback_context;

		s_yield_callback = nil;
		s_yield_callback_context = nil;

		t_callback(t_context);

		co_yield(s_android_engine_thread);
	}

	// If a wakeup should be scheduled, inform the engine view
	if (s_schedule_wakeup)
	{
		s_schedule_wakeup = false;
		s_android_ui_env -> CallVoidMethod(s_android_view, s_schedule_wakeup_method, s_schedule_wakeup_timeout, s_schedule_wakeup_breakable);
	}

	// If the screen needs updating, post an invalidate event.
	if (!OXTGRegionIsEmpty(s_android_bitmap_dirty_region))
	{
		invalidate_region(s_android_bitmap_dirty_region);
		OXTGRegionSetEmpty(s_android_bitmap_dirty_region);
	}
}

void co_yield_to_engine_and_call(co_yield_callback_t callback, void *context)
{
	s_yield_callback = callback;
	s_yield_callback_context = context;
	co_yield_to_engine();
}

void co_yield_to_android(void)
{
	co_yield(s_android_ui_thread);

	// Service callbacks while we have them.
	while(s_yield_callback != nil)
	{
		co_yield_callback_t t_callback;
		void *t_context;

		t_callback = s_yield_callback;
		t_context = s_yield_callback_context;

		s_yield_callback = nil;
		s_yield_callback_context = nil;

		t_callback(t_context);

		co_yield(s_android_ui_thread);
	}
}

bool co_yield_to_android_and_wait(double p_sleep, bool p_wake_on_event)
{
	s_schedule_wakeup = true;
	s_schedule_wakeup_timeout = (uint32_t)(p_sleep * 1000.0);
	s_schedule_wakeup_breakable = p_wake_on_event;
	co_yield_to_android();
	s_schedule_wakeup = false;
	return s_schedule_wakeup_was_broken;
}

void co_yield_to_android_and_call(co_yield_callback_t callback, void *context)
{
	s_schedule_wakeup = false;
	s_yield_callback = callback;
	s_yield_callback_context = context;
	co_yield_to_android();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidThreadsBegin(JNIEnv *env, jobject activity, jobject container, jobject view, void *(*p_engine_main)(void *))
{
	// Make sure the engine isn't running
	s_engine_running = false;
	s_engine_left = false;
	s_engine_open = false;

	// The android ui thread is this one
	OXTMemoryReinit(s_android_ui_thread);
	s_android_ui_thread = pthread_self();

	// Initialize our mutex, condition and initial coroutine
	pthread_mutex_init(&s_coroutine_mutex, NULL);
	pthread_cond_init(&s_coroutine_condition, NULL);
	s_coroutine_thread = &s_android_ui_thread;

	// Now we must create the engine thread, it will immediately yield.
	OXTMemoryReinit(s_android_engine_thread);

	s_android_engine_thread.Create(nil, p_engine_main, nil);
	if (!s_android_engine_thread)
	{
		s_engine_running = false;
		return false;
	}

	// We now have an engine thread, and are running.
	s_engine_running = true;

	// The android activity - make sure we hold a global ref.
	s_android_activity = env -> NewGlobalRef(activity);
	OXTLog("Got global android activity: %p\n", s_android_activity);
	
    // Cache the class loader
    jclass t_object_class = env->FindClass("java/lang/Object");
    
    jmethodID t_get_class = env->GetMethodID(t_object_class, "getClass",
                                             "()Ljava/lang/Class;");
    
    jobject t_activity_class =
        env->CallObjectMethod(s_android_activity, t_get_class);
    
    jclass t_class_class = env->FindClass("java/lang/Class");
    
    jmethodID t_get_class_loader =
        env->GetMethodID(t_class_class, "getClassLoader",
                                  "()Ljava/lang/ClassLoader;");
    
    jobject t_class_loader =
        env->CallObjectMethod(t_activity_class, t_get_class_loader);
    
    OXTLog("Got class loader: %p\n", t_class_loader);
    
    // The class loader - make sure we hold a global ref.
    s_android_class_loader = env->NewGlobalRef(t_class_loader);
    
	// The android container - make sure we hold a global ref.
	s_android_container = env -> NewGlobalRef(container);
	OXTLog("Got global android activity: %p\n", s_android_container);
	
	// The android view - make sure we hold a global ref.
	s_android_view = env -> NewGlobalRef(view);
	OXTLog("Got global android view: %p\n", s_android_view);

	s_android_view_class = env -> NewGlobalRef( env -> GetObjectClass(view) );
	OXTLog("Got global android view class reference: %p\n", s_android_view_class);

	// Now get the schedule wakeup method ID
	s_schedule_wakeup_method = env -> GetMethodID(env -> GetObjectClass(view), "scheduleWakeUp", "(IZ)V");
	OXTLog("Got scheduleWakeUp method id: %p\n", s_schedule_wakeup_method);
	// OXT-Beyond: Classes built before breakWait have none: the wait is
	// then broken as it was (OXTAndroidBreakWait)
	s_break_wait_method = env -> GetMethodID(env -> GetObjectClass(view), "breakWait", "(Z)V");
	if (s_break_wait_method == 0)
		env -> ExceptionClear();

	// Get the invalidate method ID
	s_invalidate_method = env -> GetMethodID(env -> GetObjectClass(view), "invalidateBitmap", "(IIII)V");
	OXTLog("Got invalidate method id: %p\n", s_invalidate_method);

	return true;
}

bool OXTAndroidThreadsFinish(void)
{
	if (!s_engine_running)
		return false;

	s_engine_running = false;

	// OXT-Beyond: as an event breaks a wait for any event (OXTAndroidEngineProcess), so
	// that the main loop's wait ends at once
	s_schedule_wakeup_was_broken = true;

	// IM-2013-05-01: [[ BZ 10586 ]] we should now only be called when the
	// engine thread is about to exit, so set s_engine_running to false & yield
	// so it can finish terminating
	// OXT-Beyond: yield until it has finished (co_leave_engine), as it can
	// yield to this thread again first: in the middle of drawing (the screen
	// flush of OXTScreenDC::updatewindow), in a script's wait, which then
	// ends at once (OXTScreenDC::wait), or before it had a bitmap. After one yield, as before,
	// this thread went on to join an engine thread that was waiting for its
	// turn, and the app hung there for good (Android 16 relaunching the
	// activity for a density change in run 42416576870)
	OXTLog("Yielding to engine thread to perform finalization phase", 0);
	while (!s_engine_left)
		co_yield_to_engine();

	return true;
}

void OXTAndroidThreadsEnd(JNIEnv *env)
{
	// Free the global ref
	env -> DeleteGlobalRef(s_android_view);
	s_android_view = nullptr;
	env -> DeleteGlobalRef(s_android_view_class);
	s_android_view_class = nullptr;
	env -> DeleteGlobalRef(s_android_container);
	s_android_container = nullptr;
    env -> DeleteGlobalRef(s_android_class_loader);
    s_android_class_loader = nullptr;
	env -> DeleteGlobalRef(s_android_activity);
	s_android_activity = nullptr;

	void *t_result;
	OXTLog("Engine has finalized");
	s_android_engine_thread.Join(&t_result);

	pthread_cond_destroy(&s_coroutine_condition);
	pthread_mutex_destroy(&s_coroutine_mutex);
}

void OXTAndroidEngineProcess(bool p_timed_out)
{
	// MW-2012-10-04: [[ Bug 10439 ]] If the engine thread isn't running, then do nothing.
	if (!s_engine_running)
		return;

	s_schedule_wakeup_was_broken = !p_timed_out || s_schedule_wakeup_was_broken;
	co_yield_to_engine();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidEngineThreadBegin(void)
{
	co_enter_engine();

	// We are now running on a nice, shiny, native thread. However, Dalvik is
	// completely unaware that we exist. This is not good, since we will want
	// to call into Dalvik via the JNI from this thread. So we need to bind
	// our current thread to the VM.
    
	OXTLog("Attaching thread to VM %p", s_java_vm);

	// Attach ourselves to the JVM - if we fail, we just return.
	if (s_java_vm -> AttachCurrentThread(&s_java_env, nil) < 0)
	{
		co_leave_engine();
		return false;
	}

	return true;
}

void OXTAndroidEngineThreadEnd(void)
{
	s_java_vm -> DetachCurrentThread();
	co_leave_engine();
}

bool OXTAndroidEngineIsRunning(void)
{
	return s_engine_running;
}

void OXTAndroidEngineSetOpen(bool p_open)
{
	s_engine_open = p_open;
}

bool OXTAndroidEngineIsOpen(void)
{
	return s_engine_open;
}

// (It is here so that none of the files which ask something needs the screen's own file)
bool OXTAndroidWaitForAnswer(bool p_dispatch, double p_seconds)
{
	OXTscreen -> wait(p_seconds, p_dispatch, True);
	if (OXTAndroidEngineIsRunning())
		return true;

	OXTExitToTop::SetAsked(true);
	return false;
}

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidViewChangesBegin(void)
{
	// IM-2014-06-11: [[ GraphicsPerformance ]] Create initially empty redraw region
	s_android_bitmap_dirty_region = nil;
	OXTMust(OXTGRegionCreate(s_android_bitmap_dirty_region));
}

void OXTAndroidViewRectChanged(const OXTGIntegerRectangle& p_rect)
{
	OXTGRegionAddRect(s_android_bitmap_dirty_region, p_rect);
}

void OXTAndroidViewRegionChanged(OXTGRegionRef p_region)
{
	OXTGRegionAddRegion(s_android_bitmap_dirty_region, p_region);
}

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidBreakWait(void)
{
    // (When the activity is gone, nobody waits any more. Something of it can still
    // come, such as the end of the dialog that was open)
    if (s_android_view == nullptr)
        return;

    // MM-2015-06-08: [[ MobileSockets ]] Make sure we execute on the UI thread.
    //   Calling scheduleWakeUp indirectly has this effect.
    s_schedule_wakeup_was_broken = true;
    JNIEnv *t_env;
    t_env = OXTJavaGetThreadEnv();
    if (t_env == nil)
        t_env = s_android_ui_env;
    // OXT-Beyond: Engine.breakWait, so that the wake-up the engine's thread
    // asks for as it yields does not take this one away (Engine.java says
    // how a wait stood still for a minute in LiveCode 9.6.3)
    if (s_break_wait_method != 0)
        t_env -> CallVoidMethod(s_android_view, s_break_wait_method, s_schedule_wakeup_breakable);
    else
        t_env -> CallVoidMethod(s_android_view, s_schedule_wakeup_method, 0, s_schedule_wakeup_breakable);
}

// Whether the wait has been broken since it last looked what there is to do. It
// need not be broken again then, which is a call of Java each time.
static std::atomic<bool> s_woken(false);

bool OXTWakeUpInitialize(void)
{
	return true;
}

void OXTWakeUp(void)
{
	if (!s_woken.exchange(true))
		OXTAndroidBreakWait();
}

void OXTAndroidWaitLooks(void)
{
	s_woken.exchange(false);
}

////////////////////////////////////////////////////////////////////////////////

struct OXTAndroidEngineCallThreadContext
{
	const char *method;
	void *return_value;

	const char *java_class;
	
    jobject object;
    bool is_static;
    OXTJavaMethodParams *params;

    // Whether Java did it
    bool done;
};

static void OXTAndroidEngineCallThreadCallback(void *p_context)
{
	OXTAndroidEngineCallThreadContext *context;
	context = (OXTAndroidEngineCallThreadContext *)p_context;

	bool t_success = true;

    JNIEnv *t_env;
    t_env = OXTJavaGetThreadEnv();

    OXTJavaMethodParams *t_params = nil;

    t_params = context->params;

    jmethodID t_method_id;
	t_method_id = 0;

    jclass t_class = nil;

	if (t_success)
	{
		if (context->is_static)
			t_class = t_env->FindClass(context->java_class);
		else
			t_class = t_env->GetObjectClass(context->object);
		t_success = t_class != nil;
	}
	
    if (t_success)
	{
		if (context->is_static)
			t_method_id = t_env->GetStaticMethodID(t_class, context->method, t_params->signature);
		else
			t_method_id = t_env -> GetMethodID(t_class, context -> method, t_params->signature);
		if (t_method_id == 0)
			t_success = false;
	}

	if (t_success)
	{
		switch(t_params->return_type)
		{
		case kOXTJavaTypeVoid:
			if (context->is_static)
				t_env->CallStaticVoidMethodA(t_class, t_method_id, t_params->params);
			else
				t_env -> CallVoidMethodA(context->object, t_method_id, t_params->params);
			if (t_env -> ExceptionCheck())
				t_success = false;
			break;
		case kOXTJavaTypeInt:
			if (context->is_static)
				*((int32_t *)(context->return_value)) = t_env->CallStaticIntMethodA(t_class, t_method_id, t_params->params);
			else
				*((int32_t *)(context -> return_value)) = t_env -> CallIntMethodA(context->object, t_method_id, t_params->params);
			if (t_env -> ExceptionCheck())
				t_success = false;
			break;
        case kOXTJavaTypeLong:
			if (context->is_static)
				*((int64_t *)(context -> return_value)) = t_env -> CallStaticLongMethodA(t_class, t_method_id, t_params->params);
			else
				*((int64_t *)(context -> return_value)) = t_env -> CallLongMethodA(context->object, t_method_id, t_params->params);
            if (t_env -> ExceptionCheck())
                t_success = false;
            break;
        case kOXTJavaTypeFloat:
			if (context->is_static)
				*((float*)(context -> return_value)) = t_env -> CallStaticFloatMethodA(t_class, t_method_id, t_params->params);
			else
				*((float*)(context -> return_value)) = t_env -> CallFloatMethodA(context->object, t_method_id, t_params->params);
            if (t_env -> ExceptionCheck())
                t_success = false;
            break;
        case kOXTJavaTypeDouble:
			if (context->is_static)
				*((double *)(context -> return_value)) = t_env -> CallStaticDoubleMethodA(t_class, t_method_id, t_params->params);
			else
				*((double *)(context -> return_value)) = t_env -> CallDoubleMethodA(context->object, t_method_id, t_params->params);
            if (t_env -> ExceptionCheck())
                t_success = false;
            break;
		case kOXTJavaTypeBoolean:
			if (context->is_static)
				*((bool *)(context -> return_value)) = JNI_TRUE == t_env -> CallStaticBooleanMethodA(t_class, t_method_id, t_params->params);
			else
				*((bool *)(context -> return_value)) = JNI_TRUE == t_env -> CallBooleanMethodA(context->object, t_method_id, t_params->params);
			if (t_env -> ExceptionCheck())
				t_success = false;
			break;
		case kOXTJavaTypeCString:
		{
			jstring t_java_string;
			if (context->is_static)
				t_java_string = (jstring)t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
			else
				t_java_string = (jstring)t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
			if (t_env -> ExceptionCheck())
				t_success = false;

            char *t_cstring = nil;
			if (t_success)
                t_success = OXTJavaStringToNative(t_env, t_java_string, t_cstring);
            if (t_success)
                *(char **)(context -> return_value) = t_cstring;

			t_env -> DeleteLocalRef(t_java_string);
		}
		break;
		case kOXTJavaTypeUtf8CString:
		{
			jstring t_java_string;
			if (context->is_static)
				t_java_string = (jstring)t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
			else
				t_java_string = (jstring)t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
			if (t_env -> ExceptionCheck())
				t_success = false;

            char *t_utf8_string = nil;
			if (t_success)
                t_success = OXTJavaStringToUTF8(t_env, t_java_string, t_utf8_string);
            if (t_success)
                *(char **)(context -> return_value) = t_utf8_string;

			t_env -> DeleteLocalRef(t_java_string);
		}
		break;
		case kOXTJavaTypeOXTString:
			{
				jstring t_java_string;
				if (context->is_static)
					t_java_string = (jstring)t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
				else
					t_java_string = (jstring)t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
				if (t_env -> ExceptionCheck())
					t_success = false;

                char *t_cstring;
				if (t_success)
                    t_success = OXTJavaStringToNative(t_env, t_java_string, t_cstring);
                if (t_success)
                    ((OXTString*)context -> return_value) -> set(t_cstring, OXTCStringLength(t_cstring));

				t_env -> DeleteLocalRef(t_java_string);
			}
			break;
		case kOXTJavaTypeOXTStringUnicode:
			{
				jstring t_java_string;
				if (context->is_static)
					t_java_string = (jstring)t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
				else
					t_java_string = (jstring)t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
				if (t_env -> ExceptionCheck())
					t_success = false;

                unichar_t *t_unicode_string = nil;
                uint32_t t_unicode_length = 0;
				if (t_success)
                    t_success = OXTJavaStringToUnicode(t_env, t_java_string, t_unicode_string, t_unicode_length);
                if (t_success)
                    ((OXTString*)context -> return_value) -> set((char*)t_unicode_string, t_unicode_length * 2);

				t_env -> DeleteLocalRef(t_java_string);
			}
			break;
		case kOXTJavaTypeOXTStringRef:
			{
				jstring t_java_string;
				if (context->is_static)
					t_java_string = (jstring)t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
				else
					t_java_string = (jstring)t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
				if (t_env -> ExceptionCheck())
					t_success = false;
            
                OXTStringRef t_string;
                if (t_success)
                    t_success = OXTJavaStringToStringRef(t_env, t_java_string, t_string);
                
                if (t_success)
					*((OXTStringRef *)context -> return_value) = t_string;

				t_env -> DeleteLocalRef(t_java_string);
			}
			break;
		case kOXTJavaTypeByteArray:
			{
				jbyteArray t_byte_array;
				if (context->is_static)
					t_byte_array = (jbyteArray)t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
				else
					t_byte_array = (jbyteArray)t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
				if (t_env -> ExceptionCheck())
					t_success = false;

                OXTDataRef t_data;
				if (t_success)
                    t_success = OXTJavaByteArrayToDataRef(t_env, t_byte_array, t_data);
                if (t_success)
					*((OXTDataRef *)context -> return_value) = t_data;

				t_env -> DeleteLocalRef(t_byte_array);
			}
			break;
        case kOXTJavaTypeOXTValueRef:
            {
                jobject t_object;
				if (context->is_static)
					t_object = t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
				else
					t_object = t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
                if (t_env -> ExceptionCheck())
                    t_success = false;
                
                OXTValueRef t_value;
                if (t_success)
                    t_success = OXTJavaObjectToValueRef(t_env, t_object, t_value);
                if (t_success)
                    *((OXTValueRef *)context -> return_value) = t_value;
                
                t_env -> DeleteLocalRef(t_object);
            }
            break;
        case kOXTJavaTypeObject:
		case kOXTJavaTypeMap:
            {
                jobject t_object;
				if (context->is_static)
					t_object = t_env -> CallStaticObjectMethodA(t_class, t_method_id, t_params->params);
				else
					t_object = t_env -> CallObjectMethodA(context->object, t_method_id, t_params->params);
                if (t_env -> ExceptionCheck())
                    t_success = false;

                // All object return values need to be passed through as global refs as we may be
                // switching threads on return
                if (t_success)
                    *((jobject*)(context->return_value)) = t_env->NewGlobalRef(t_object);

                t_env->DeleteLocalRef(t_object);
            }
			break;
		default:
			// No other type can come back from Java this way.
			break;
		}
	}
	
	if (t_class != nil)
		t_env->DeleteLocalRef(t_class);

	// (Also for a method that isn't there, and for what there was no memory for. Java can do nothing
	// else before what was thrown is forgotten)
	if (t_env -> ExceptionCheck())
	{
		OXTLog("unhandled exception in %s", context -> method);
#ifdef _DEBUG
		t_env -> ExceptionDescribe();
#endif
		t_env -> ExceptionClear();
	}

	context -> done = t_success;
}

// If object is nil then call class static method. Whether Java did it
static bool OXTAndroidJavaMethodCall(const char *p_class, jobject p_object, const char *p_method, void *p_return_value, OXTJavaMethodParams *p_params, bool p_on_engine_thread)
{
	OXTAndroidEngineCallThreadContext t_context;
	t_context . java_class = p_class;
	t_context . is_static = p_object == nil;
    t_context . object = p_object;
	t_context . method = p_method;
	t_context . return_value = p_return_value;
    t_context . params = p_params;
    t_context . done = false;

    if (p_on_engine_thread)
    {
        OXTAndroidEngineCallThreadCallback(&t_context);
    }
    else
    {
        co_yield_to_android_and_call(OXTAndroidEngineCallThreadCallback, &t_context);
    }

    return t_context . done;
}

// What a method of this type gives that returns null or 0. Nobody looks at anything else after a call
// that failed
static void OXTAndroidJavaReturnNothing(char p_type, void *r_value)
{
	if (r_value == nil)
		return;

	switch (p_type)
	{
	case 'b':
		*static_cast<bool *>(r_value) = false;
		break;
	case 'i':
		*static_cast<int32_t *>(r_value) = 0;
		break;
	case 'j':
		*static_cast<int64_t *>(r_value) = 0;
		break;
	case 'f':
		*static_cast<float *>(r_value) = 0;
		break;
	case 'r':
		*static_cast<double *>(r_value) = 0;
		break;
	case 's':
	case 't':
		*static_cast<char **>(r_value) = nil;
		break;
	case 'S':
	case 'U':
		static_cast<OXTString *>(r_value) -> set(nil, 0);
		break;
	case 'x':
		*static_cast<OXTStringRef *>(r_value) = OXTValueRetain(kOXTEmptyString);
		break;
	case 'd':
		*static_cast<OXTDataRef *>(r_value) = OXTValueRetain(kOXTEmptyData);
		break;
	case '@':
		*static_cast<OXTValueRef *>(r_value) = nil;
		break;
	case 'l':
	case 'm':
	case 'o':
		*static_cast<jobject *>(r_value) = nil;
		break;
	default:
		break;
	}
}

// Of the object, or of the class if there is one
static bool OXTAndroidCallWithArgs(const char *p_class, jobject p_object, const char *p_method, const char *p_signature, void *p_return_value, bool p_on_engine_thread, va_list p_args)
{
	JNIEnv *t_env = OXTJavaGetThreadEnv();

    OXTJavaMethodParams *t_params = nil;

    // (There is no view before the activity has started, and none when it is gone)
    bool t_success = (p_class != nil || p_object != nil) &&
        OXTJavaConvertParameters(t_env, p_signature, p_args, t_params, !p_on_engine_thread) &&
        OXTAndroidJavaMethodCall(p_class, p_object, p_method, p_return_value, t_params, p_on_engine_thread);

    if (!t_success)
    {
        // (What the parameters had no memory for)
        if (t_env -> ExceptionCheck())
            t_env -> ExceptionClear();
        OXTAndroidJavaReturnNothing(*p_signature, p_return_value);
    }

    OXTJavaMethodParamsFree(t_env, t_params, !p_on_engine_thread);

    return t_success;
}

void OXTAndroidObjectRemoteCall(jobject p_object, const char *p_method, const char *p_signature, void *p_return_value, ...)
{
	va_list args;

	va_start(args, p_return_value);
    OXTAndroidCallWithArgs(nil, p_object, p_method, p_signature, p_return_value, false, args);
	va_end(args);
}

bool OXTAndroidEngineCall(const char *p_method, const char *p_signature, void *p_return_value, ...)
{
	va_list args;

	va_start(args, p_return_value);
    bool t_success = OXTAndroidCallWithArgs(nil, s_android_view, p_method, p_signature, p_return_value, true, args);
	va_end(args);

	return t_success;
}

bool OXTAndroidEngineRemoteCall(const char *p_method, const char *p_signature, void *p_return_value, ...)
{
	va_list args;

	va_start(args, p_return_value);
    bool t_success = OXTAndroidCallWithArgs(nil, s_android_view, p_method, p_signature, p_return_value, false, args);
	va_end(args);

	return t_success;
}

void OXTAndroidStaticRemoteCall(const char *p_class_name, const char *p_method, const char *p_signature, void *p_return_value, ...)
{
	va_list args;
	va_start(args, p_return_value);
	OXTAndroidCallWithArgs(p_class_name, nil, p_method, p_signature, p_return_value, false, args);
	va_end(args);
}

////////////////////////////////////////////////////////////////////////////////

void *OXTAndroidGetActivity(void)
{
	return (void *)s_android_activity;
}

void *OXTAndroidGetContainer(void)
{
	return (void *)s_android_container;
}

void *OXTAndroidGetClassLoader(void)
{
    return (void *)s_android_class_loader;
}

// MW-2013-06-14: [[ ExternalsApiV5 ]] Return the JavaEnv of the Android system
//   thread.
void *OXTAndroidGetSystemJavaEnv(void)
{
	return s_android_ui_env;
}

// MW-2013-06-14: [[ ExternalsApiV5 ]] Return the JavaEnv of the engine's script
//   thread.
void *OXTAndroidGetScriptJavaEnv(void)
{
	return s_java_env;
}

// MW-2013-07-25: [[ ExternalsApiV5 ]] Return the engine object (EngineApi really)
void *OXTAndroidGetEngine(void)
{
	return s_android_view;
}

bool OXTAndroidIsOnEngineThread(void)
{
    return s_android_engine_thread.IsCurrent();
}

bool OXTAndroidIsOnAndroidThread(void)
{
    return s_android_ui_thread.IsCurrent();
}
