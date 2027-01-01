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

#ifndef __OXT_MOBILE_ANDROID_UTIL__
#define __OXT_MOBILE_ANDROID_UTIL__

#include <jni.h>

// This method causes a current wait on the engine thread to be broken.
// In particular, the given OXTScreenDC::wait() invocation will be exited if
// 'anyevent' was specified.
//
// ONLY CALL THIS FROM THE ANDROID UI THREAD
//
void OXTAndroidBreakWait();

// Waits until something comes, with p_dispatch also for messages, and not longer than p_seconds.
// Whoever has asked the user or another app for something calls it until the answer is there.
//
// False when Android has destroyed the activity, which can come while another app is in front: there
// will be no answer then. Each wait is over at once from then on, and Android's thread stands still
// until the engine has finished (doDestroy), so that whoever went on asking would hang the app for
// good. All handlers end where they are then, as for "exit to top".
//
// ONLY CALL THIS FROM THE ENGINE THREAD
//
bool OXTAndroidWaitForAnswer(bool p_dispatch, double p_seconds = 60.0);

// Whether the engine has started and has not closed yet. Android goes on telling things for a moment
// after that: the activity goes later than the engine when a script quits, and its process can stay
// when Android has destroyed it. Nobody is there then for the finger that is still on the screen, for
// the keyboard that goes, for a sensor or a notification, and all that they use has been given back.
bool OXTAndroidEngineIsOpen(void);

// The engine has finished, and nobody is told any more of the URLs that are still on their way
// (mblandroidurl.cpp). What was kept for them goes.
void OXTAndroidForgetUrls(void);

// This method executes a (non-static) Java method of the Engine instance
// to be invoked. The Remote form does a context switch to the UI thread.
// The non-Remote form may or may not do a context-switch :o)
//
// ONLY CALL THESE FROM THE ENGINE THREAD
//
// Here the 'signature' is a sequence of chars as follows:
//   'v' : void return value
//   's' : const char * in native encoding -> String object type
//   'S' : const OXTString * in native encoding -> String object type
//   'U' : const OXTString * in unicode encoding -> String object type
//   'd' : OXTDataRef containing binary data -> byte[] object type
//   'i' : int32_t -> int type
//   'j' : int64_t -> int type
//   'b' : bool -> boolean type
//   'l' : JNE object reference -> java.util.List object type
//   'm' : JNE object reference -> java.util.Map object type
//   'o' : JNE object reference -> java.lang.Object object type
//   'f' : float -> float type
//   'r' : double -> double type
//
// The signature must be at least one char long - the return type being
// the first char.
//
// If the return-type char is not void, the 'return_value' must be a pointer
// to the appropriate type.
//
// If the return-type is a char *, it must be freed by the caller using
// OXTCStringFree.
//
// False if Java did not do it: what it threw is forgotten (the log names the method), or there was no
// memory for the parameters. The return value is then what a method gives that returns null or 0: an
// empty string, no data, 0, false or nil. Whoever waits for an answer that Java gives later looks
// at it, as none will come.
//
bool OXTAndroidEngineCall(const char *method, const char *signature, void *return_value, ...);
bool OXTAndroidEngineRemoteCall(const char *method, const char *signature, void *return_value, ...);
// (The same, for a method of another object, without saying so. Nothing is done if there is no object)
void OXTAndroidObjectRemoteCall(jobject p_object, const char *p_method, const char *p_signature, void *p_return_value, ...);

bool OXTAndroidGetBuildInfo(OXTStringRef t_key, OXTStringRef &r_value);
extern "C" OXT_DLLEXPORT
bool OXTAndroidCheckRuntimePermission(OXTStringRef p_permission);
extern "C" OXT_DLLEXPORT
bool OXTAndroidCheckPermissionExists(OXTStringRef p_permission);
extern "C" OXT_DLLEXPORT
bool OXTAndroidHasPermission(OXTStringRef p_permission);

// this method reads the device configuration file from a standard location
// within the apk package, containing device specific information not
// discernable from the standard APIs.  If an entry matches the current
// device fingerprint, that entry is parsed and kept
// currently this contains the screen rotation -> orientation mapping
// for devices with non-standard orientations
bool OXTAndroidLoadDeviceConfiguration();

// That mapping: the rotation for each of the four orientations. nil on a device with the usual
// ones
const int *OXTAndroidGetOrientationMap(void);

void OXTAndroidInitEngine();

#endif
