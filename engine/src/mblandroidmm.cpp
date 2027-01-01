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

#include "exec.h"
#include "scriptcontexts.h"
#include "engine-stop.h"
#include "globals.h"
#include "templateobjects.h"
#include "stack.h"
#include "system.h"
#include "player.h"
#include "eventqueue.h"
#include "osspec.h"

#include "mblevent.h"

#include "mblandroid.h"
#include "mblandroidutil.h"

#include <jni.h>

////////////////////////////////////////////////////////////////////////////////

bool path_to_apk_path(OXTStringRef p_path, OXTStringRef &r_apk_path);

static bool s_video_playing = false;

bool OXTSystemPlayVideo(OXTStringRef p_video)
{
	if (s_video_playing)
		return false;

	//OXTLog("OXTSystemplayVideo(\"%s\")", p_file);
	bool t_success = false;
	// Of p_video or one of the two after it
	OXTStringRef t_video_path = nil;
	OXTAutoStringRef t_resolved_path;
	OXTAutoStringRef t_asset_path;

	bool t_is_url = false;
	bool t_is_asset = false;

	if (OXTStringBeginsWithCString(p_video, (const char_t *)"http://", kOXTStringOptionCompareExact)
		|| OXTStringBeginsWithCString(p_video, (const char_t *)"https://", kOXTStringOptionCompareExact))
	{
		t_is_url = true;
		t_video_path = p_video;
	}
	else
	{
		if (!OXTS_resolvepath(p_video, &t_resolved_path))
			return false;
		t_is_asset = path_to_apk_path(*t_resolved_path, &t_asset_path);
		t_video_path = t_is_asset ? *t_asset_path : *t_resolved_path;
	}

	bool t_looping, t_show_controller;
	// set from showController, looping properties of the templatePlayer
	t_looping = OXTTemplatesGetPlayer() -> getflag(F_LOOPING) == True;
	t_show_controller = OXTTemplatesGetPlayer() -> getflag(F_SHOW_CONTROLLER) == True;

	s_video_playing = true;
	OXTAndroidEngineRemoteCall("playVideo", "bxbbbb", &t_success, t_video_path, t_is_asset, t_is_url, t_looping, t_show_controller);

	if (!t_success)
		s_video_playing = false;

	while (s_video_playing)
		if (!OXTAndroidWaitForAnswer(true) || OXTEngineIsQuitting())
			break;

	s_video_playing = false;

	return t_success;
}

void OXTSystemStopVideo(void)
{
	OXTLog("OXTSystemStopVideo()");
	OXTAndroidEngineRemoteCall("stopVideo", "v", nil);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMovieStopped(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMovieStopped(JNIEnv *env, jobject object)
{
	OXTLog("doMovieStopped");
	s_video_playing=false;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMovieTouched(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doMovieTouched(JNIEnv *env, jobject object)
{
	OXTLog("doMovieTouched");

	// (It is for the script that plays the movie and waits for its end. There is none
	// when that wait is over, as for an app that is to end, and the movie is still there)
	OXTExecContext *t_caller;
	t_caller = OXTScriptCaller::Get();
	if (t_caller != nil && t_caller -> GetObject() != nil)
		OXTEventQueuePostCustom(new OXTMovieTouchedEvent(t_caller -> GetObject()));
}

////////////////////////////////////////////////////////////////////////////////
