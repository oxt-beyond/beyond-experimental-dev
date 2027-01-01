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
#include "stack.h"
#include "system.h"
#include "player.h"
#include "eventqueue.h"
#include "osspec.h"

#include "mblandroid.h"
#include "mblandroidutil.h"
#include "mblandroidjava.h"

#include "mblsyntax.h"

#include <jni.h>

bool path_to_apk_path(OXTStringRef p_path, OXTStringRef &r_apk_path);

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemSetPlayLoudness(uint2 p_loudness)
{
	bool t_success;
	OXTAndroidEngineCall("setPlayLoudness", "bi", &t_success, p_loudness);
	return t_success;
}

bool OXTSystemGetPlayLoudness(uint2& r_loudness)
{
	int32_t t_loudness;
	OXTAndroidEngineCall("getPlayLoudness", "i", &t_loudness);
	r_loudness = t_loudness;
	return true;
}

static OXTStringRef s_sound_file = nil;

bool OXTSystemSoundInitialize()
{
	s_sound_file = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool OXTSystemSoundFinalize()
{
	OXTValueRelease(s_sound_file);
	return true;
}

bool OXTSystemPlaySound(OXTStringRef p_file, bool p_looping)
{
	//OXTLog("OXTSystemPlaySound(%s, %s)", p_file, p_looping?"true":"false");
	bool t_success = false;
	
	OXTAutoStringRef t_file;
	if (!OXTS_resolvepath(p_file, &t_file))
		return false;
	OXTValueAssign(s_sound_file, *t_file);
    
	OXTAutoStringRef t_apk_file;
	if (path_to_apk_path(s_sound_file, &t_apk_file))
		OXTAndroidEngineCall("playSound", "bxbb", &t_success, *t_apk_file, true, p_looping);
	else
		OXTAndroidEngineCall("playSound", "bxbb", &t_success, s_sound_file, false, p_looping);
	if (!t_success)
	{
		OXTValueAssign(s_sound_file, kOXTEmptyString);
	}
    
	return t_success;
}

void OXTSystemGetPlayingSound(OXTStringRef &r_sound)
{
	r_sound = OXTValueRetain(s_sound_file);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemPlaySoundOnChannel(OXTStringRef p_channel, OXTStringRef p_file, OXTSoundChannelPlayType p_type, OXTObjectHandle p_object)
{
    // IM-2013-11-13: [[ Bug 11428 ]] Resolve path to make sure asset paths are valid
    OXTAutoStringRef t_resolved;
    if (!OXTS_resolvepath(p_file, &t_resolved))
        return false;
    
    OXTAutoStringRef t_apk_file;
    bool t_is_asset = path_to_apk_path(*t_resolved, &t_apk_file);
    
    // Retain a reference to the object on behalf of the Java code, which gives it back when it is done
    // with the sound (doSoundReleaseCallbackHandle). It is a number of 64 bits there, also where an
    // address has 32
    jlong t_proxy = reinterpret_cast<intptr_t>(p_object.ExternalRetain());
    
    bool t_success = false;
    OXTAndroidEngineRemoteCall("playSoundOnChannel", "bxxxibj", &t_success, p_channel, t_is_asset ? *t_apk_file : *t_resolved, p_file, (int32_t) p_type, t_is_asset, t_proxy);
    
    // (Java keeps nothing of a sound that it can't play)
    if (!t_success)
        p_object.ExternalRelease();
    
    return t_success;
}

bool OXTSystemStopSoundChannel(OXTStringRef p_channel)
{
    bool t_success;
    t_success = true;    
    if (t_success)
        OXTAndroidEngineRemoteCall("stopSoundOnChannel", "bx", &t_success, p_channel);
    return t_success;
}

bool OXTSystemPauseSoundChannel(OXTStringRef p_channel)
{
    bool t_success;
    t_success = true;    
    if (t_success)
        OXTAndroidEngineRemoteCall("pauseSoundOnChannel", "bx", &t_success, p_channel);    
    return t_success;
}

bool OXTSystemResumeSoundChannel(OXTStringRef p_channel)
{
    bool t_success;
    t_success = true;    
    if (t_success)
        OXTAndroidEngineRemoteCall("resumeSoundOnChannel", "bx", &t_success, p_channel);    
    return t_success;
}

bool OXTSystemDeleteSoundChannel(OXTStringRef p_channel)
{
    bool t_success;
    t_success = true;    
    if (t_success)
        OXTAndroidEngineRemoteCall("deleteSoundChannel", "bx", &t_success, p_channel);    
    return t_success;
}

bool OXTSystemSetSoundChannelVolume(OXTStringRef p_channel, int32_t p_volume)
{
    bool t_success;
    t_success = true;    
    if (t_success)
        OXTAndroidEngineRemoteCall("setSoundChannelVoulme", "bxi", &t_success, p_channel, p_volume);    
    return t_success;
}

bool OXTSystemSoundChannelVolume(OXTStringRef p_channel, int32_t& r_volume)
{
    bool t_success;
    t_success = true;    
    if (t_success)
    {
        int32_t t_volume;
        OXTAndroidEngineRemoteCall("getSoundChannelVolume", "ix", &t_volume, p_channel);
        if (t_volume >= 0)
            r_volume = t_volume;
        else
            t_success = false;
    }
    return t_success;
}

bool OXTSystemSoundChannelStatus(OXTStringRef p_channel, intenum_t& r_status)
{
    bool t_success;
    t_success = true;    
    if (t_success)
    {
        int32_t t_status;
        OXTAndroidEngineRemoteCall("getSoundChannelStatus", "ix", &t_status, p_channel);
        if (t_status >= 0)
            r_status = t_status;
        else
            t_success = false;
    }
    return t_success;
}

bool OXTSystemSoundOnChannel(OXTStringRef p_channel, OXTStringRef &r_sound)
{
    OXTAndroidEngineRemoteCall("getSoundOnChannel", "xx", &r_sound, p_channel);
    return true;
}

bool OXTSystemNextSoundOnChannel(OXTStringRef p_channel, OXTStringRef &r_sound)
{
    OXTAndroidEngineRemoteCall("getNextSoundOnChannel", "xx", &r_sound, p_channel);
    return true;
}

bool OXTSystemListSoundChannels(OXTStringRef &r_channels)
{
    OXTAndroidEngineRemoteCall("getSoundChannels", "x", &r_channels);
    return true;
}

bool OXTSystemSetAudioCategory(intenum_t p_category)
{
    return true;
}

////////////////////////////////////////////////////////////////////////////////

extern void OXTSoundPostSoundFinishedOnChannelMessage(OXTStringRef p_channel, OXTStringRef p_sound, OXTObjectHandle p_object);

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_SoundModule_doSoundFinishedOnChannel(JNIEnv *env, jobject object, jstring channel, jstring sound, jlong object_handle) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_SoundModule_doSoundFinishedOnChannel(JNIEnv *env, jobject object, jstring channel, jstring sound, jlong object_proxy)
{
	OXTAutoStringRef t_channel;
	OXTAutoStringRef t_sound;
	if (!OXTAndroidEngineIsOpen() ||
		!OXTJavaStringToStringRef(env, channel, &t_channel) ||
		!OXTJavaStringToStringRef(env, sound, &t_sound))
		return;
	
	// Notify the callback object that the sound has finished playing.
	// Don't release the handle here, as it is released via
	// doSoundReleaseCallbackHandle when the player is subsequently
	// reset.
    OXTObjectHandle t_object_handle = reinterpret_cast<OXTObjectProxy<>*> (object_proxy);
    OXTSoundPostSoundFinishedOnChannelMessage(*t_channel, *t_sound, t_object_handle);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_SoundModule_doSoundReleaseCallbackHandle(JNIEnv *env, jobject object, jlong object_handle) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_SoundModule_doSoundReleaseCallbackHandle(JNIEnv *env, jobject object, jlong object_proxy)
{    
	// Convert to an object handle and release the reference that was retained
	// on behalf of the Java world.
	OXTObjectHandle t_object = reinterpret_cast<OXTObjectProxy<>*> (object_proxy);
    t_object.ExternalRelease();
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_SoundModule_doSoundStopped(JNIEnv *env, jobject object) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_SoundModule_doSoundStopped(JNIEnv *env, jobject object)
{
	//OXTLog("doSoundStopped", nil);
	if (OXTAndroidEngineIsOpen())
		OXTValueAssign(s_sound_file, kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////
