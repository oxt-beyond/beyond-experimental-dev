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

#ifndef __OXT_ANDROID_THREADS__
#define __OXT_ANDROID_THREADS__

// An app on Android has two threads that take turns. On Android's own runs Java, which calls the
// engine, and on the engine's the main loop and every script. Only one of them runs at a time: it
// goes on when the other yields to it, and stands still when it has yielded itself.
//
// This is for the files that the app itself is made of. What only asks Java for something needs
// mblandroidutil.h, where the calls are.

#include <jni.h>
#include "graphics.h"

typedef void (*co_yield_callback_t)(void *);

////////// From Android's thread

// The activity begins: makes the engine's thread, which runs p_engine_main when Android's yields to
// it for the first time. Keeps the activity, the container and the view
bool OXTAndroidThreadsBegin(JNIEnv *env, jobject activity, jobject container, jobject view, void *(*p_engine_main)(void *));

// The activity ends: has the engine's thread run until it has finished. Whether there was one
bool OXTAndroidThreadsFinish(void);

// The rest of that end, when nothing needs the view any more
void OXTAndroidThreadsEnd(JNIEnv *env);

void co_yield_to_engine(void);
void co_yield_to_engine_and_call(co_yield_callback_t callback, void *context);

// An event has come, or (p_timed_out) the time is over that the engine wanted to sleep
void OXTAndroidEngineProcess(bool p_timed_out);

////////// From the engine's thread

// The start of it. False if Java does not know the thread, which has to end then
bool OXTAndroidEngineThreadBegin(void);

// The end of it, after which only Android's thread runs. (co_leave_engine is all of that for a
// thread that could not start)
void OXTAndroidEngineThreadEnd(void);
void co_leave_engine(void);

// The engine has started (X_init), or has closed (X_close)
void OXTAndroidEngineSetOpen(bool p_open);

void co_yield_to_android(void);
bool co_yield_to_android_and_wait(double sleep, bool wake_on_event);
void co_yield_to_android_and_call(co_yield_callback_t callback, void *context);

// A wait looks what there is to do now: what comes from here on breaks it again (OXTWakeUp)
void OXTAndroidWaitLooks(void);

// What has changed in the bitmap of the view (mblandroidwindow.cpp). Android draws that when its
// thread has the turn again
void OXTAndroidViewChangesBegin(void);
void OXTAndroidViewRectChanged(const OXTGIntegerRectangle& rect);
void OXTAndroidViewRegionChanged(OXTGRegionRef region);

////////// From both

// False when the activity is gone, or is about to be
bool OXTAndroidEngineIsRunning(void);

bool OXTAndroidIsOnEngineThread(void);
bool OXTAndroidIsOnAndroidThread(void);
void *OXTAndroidGetSystemJavaEnv(void);
void *OXTAndroidGetScriptJavaEnv(void);
void *OXTAndroidGetContainer(void);

#endif
