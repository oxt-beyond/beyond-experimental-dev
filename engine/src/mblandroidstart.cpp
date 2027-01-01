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
#include "globals.h"
#include "engine-settings.h"
#include "scriptresult.h"
#include "callstack.h"
#include "dispatch.h"
#include "stack.h"
#include "osspec.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "mblandroidthreads.h"
#include "mblandroidwindow.h"

#include <signal.h>

#include "libscript/script.h"

// The start and the end of the engine in an app: what its thread runs, and Java's calls as the
// activity begins and ends

////////////////////////////////////////////////////////////////////////////////

void send_startup_message(bool p_do_relaunch = true);
bool OXTAndroidGetLibraryPath(OXTStringRef &r_path);
void OXTAndroidCustomFontsLoad();

static void empty_signal_handler(int)
{
}

static void *mobile_main(void *arg)
{
	if (!OXTAndroidEngineThreadBegin())
		return (void *)1;

    // PM-2015-02-19: [[ Bug 14489 ]] Init statics on restart of an app
    JNIEnv *t_env = (JNIEnv *)OXTAndroidGetScriptJavaEnv();
    if (!OXTJavaInitialize(t_env))
    {
		co_leave_engine();
		return (void *)1;
	}
    
    OXTAutoStringRef t_lib_path;
    if (!OXTSInitialize() ||
        !OXTAndroidGetLibraryPath(&t_lib_path) ||
        !(OXTSLibraryAndroidSetNativeLibPath(*t_lib_path), true) ||
        !OXTScriptInitialize())
    {
        co_leave_engine();
        return (void *)1;
    }
    
	// MW-2011-08-11: [[ Bug 9671 ]] Make sure we say where the stack begins.
	int i;
	OXTCallStackBegin(&i);

	OXTAndroidViewChangesBegin();
	
	// Make sure when a 'SIGINT' is sent to this thread, it causes any system
	// calls to be interrupted (this thread will spend much of its time in a
	// 'select' loop).
	struct sigaction t_sig_action;
	t_sig_action . sa_handler = empty_signal_handler;
	t_sig_action . sa_flags = 0;
	sigaction(SIGINT, &t_sig_action, nil);

	// We don't care too much about args and env vars at the moment.
	// (The only argument is the name and there are no env vars)
	OXTStringRef t_args[1], t_envp[1];
	int argc = 1;
	t_args[0] = nil;
	OXTAndroidEngineCall("getPackagePath", "x", &t_args[0]);
	if (t_args[0] == nil)
		t_args[0] = OXTValueRetain(kOXTEmptyString);
	t_envp[0] = nil;

	OXTLog("args[0] = %@", t_args[0]);

	// Make sure that nothing says quit before we start running things
	OXTEngineCancelQuit();
	OXTExitToTop::SetAsked(false);

	// Initialize and the run the main loop

	OXTLog("Calling X_init");

    struct X_init_options t_options;
    t_options.argc = argc;
    t_options.argv = t_args;
    t_options.envp = t_envp;
    t_options.app_code_path = nullptr;
	if (!X_init(t_options))
	{
		OXTLog("X_init failed %@", OXTScriptResultGet());

		// IM-2013-05-01: [[ BZ 10586 ]] signal java ui thread to exit
		// finish LiveCodeActivity
		OXTAndroidEngineRemoteCall("finishActivity", "v", nil);
		
		// Yield for now as we don't detect error states correctly.
		co_yield_to_android();

        // Free global refs
        OXTJavaFinalize(t_env);
        
		// Now detach (will be called as a result of doDestroy)
		OXTAndroidEngineThreadEnd();

		return (void *)1;
	}

	OXTAndroidEngineSetOpen(true);

	OXTLog("Calling mode initialize");

	// Load device-specific configuration
	OXTAndroidLoadDeviceConfiguration();
    
    // MM-2012-03-05: Load any custom fonts included in the package
    OXTAndroidCustomFontsLoad();

	// MW-2011-10-01: [[ Bug 9772 ]] Switch to the android thread until we get
	//   a bitmap to render into!
	// OXT-Beyond: or until the activity is destroyed first (doDestroy): the
	//   project is not started, and the engine finishes. Before, it waited
	//   here for a bitmap that never came, and Android's thread with it
	while(OXTAndroidWindowGetBitmap().bitmap == nil && OXTAndroidEngineIsRunning())
		co_yield_to_android();

	if (OXTAndroidEngineIsRunning())
	{
		OXTLog("Starting up project");
		send_startup_message(false);

		// PM-2015-02-02: [[ Bug 14456 ]] Make sure the billing provider is properly initialized before a preopenstack/openstack message is sent
		OXTAndroidInitEngine();

		if (!OXTEngineIsQuitting())
			OXTdispatcher -> gethome() -> open();

		OXTLog("Hiding splash screen");
		OXTAndroidEngineRemoteCall("hideSplashScreen", "v", nil);
	}

	while(OXTAndroidEngineIsRunning())
	{
		if (!X_main_loop_iteration())
			break;
	}

	OXTLog("Shutting down project");
	
	// (When a handler of the start has ended at a wait, as Android had destroyed the
	// activity, the stacks still hear that they close)
	OXTExitToTop::SetAsked(false);

	OXTLog("Calling X_close");
	X_close();
	OXTAndroidEngineSetOpen(false);
	OXTAndroidForgetUrls();

	// IM-2013-05-01: [[ BZ 10586 ]] signal java ui thread
	// and wait for it to exit
	OXTAndroidEngineRemoteCall("finishActivity", "v", nil);
	
	while (OXTAndroidEngineIsRunning())
		co_yield_to_android();
	
	// Free arguments and environment vars
	for (int i = 0; i < argc; i++)
		OXTValueRelease(t_args[i]);
	for (int i = 0; t_envp[i] != nullptr; i++)
		OXTValueRelease(t_envp[i]);

    // Free global refs
    OXTJavaFinalize(t_env);
	// We have finished with the engine now, so detach from the thread
	OXTAndroidEngineThreadEnd();

	return (void *)0;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreate(JNIEnv *env, jobject object, jobject activity, jobject container, jobject view) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doDestroy(JNIEnv *env, jobject object) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreate(JNIEnv *env, jobject object, jobject activity, jobject container, jobject view)
{
    if (!OXTInitialize())
        return;
    
	OXTLog("doCreate called");

	if (!OXTAndroidThreadsBegin(env, activity, container, view, mobile_main))
		return;

	OXTAndroidWindowBegin();

	// Next we yield to engine which will run until the creation phase is done.
	OXTLog("Yielding to engine thread to perform initialization phase", 0);
	co_yield_to_engine();
	OXTLog("Engine has initialized");
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doDestroy(JNIEnv *env, jobject object)
{
	OXTLog("doDestroy called");

	if (!OXTAndroidThreadsFinish())
		return;

	OXTAndroidWindowEnd(env);
	OXTAndroidThreadsEnd(env);
}
