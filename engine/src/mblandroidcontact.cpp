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

#include "oxterror.h"

#include "printer.h"
#include "globals.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"
#include "osspec.h"

#include "date.h"

#include "mbldc.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"

#include "mblsyntax.h"
#include "mblcontact.h"

#include <string.h>

#include <jni.h>

typedef enum
{
    kOXTAndroidContactWaiting,
    kOXTAndroidContactDone,
    kOXTAndroidContactCanceled,
} OXTAndroidContactStatus;

static OXTAndroidContactStatus s_contact_status = kOXTAndroidContactWaiting; 
static int32_t s_contact_selected = 0;
static OXTStringRef s_contacts_selected = nil;

// Waits for what the user does in the app that has the contacts (p_asked: whether Java has asked for
// it). Gives the contact that comes from there, or 0, as it does when this app goes first
static int32_t wait_for_contact(bool p_asked)
{
    while (s_contact_status == kOXTAndroidContactWaiting)
        if (!p_asked || !OXTAndroidWaitForAnswer(false))
            return 0;

    return s_contact_selected;
}

extern bool OXTAndroidCheckRuntimePermission(OXTStringRef p_permission);
bool OXTSystemPickContact(int32_t& r_result)
{
    OXTLog("OXTSystemPickContact");
    
    s_contact_status = kOXTAndroidContactWaiting;
    bool t_asked = OXTAndroidEngineRemoteCall("pickContact", "i", &r_result);
    r_result = wait_for_contact(t_asked);
    return true;
}

void OXTAndroidPickContactDone(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidPickContactDone() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactDone;
}

void OXTAndroidPickContactCanceled(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidPickContactCanceled() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactCanceled;
}

bool OXTSystemShowContact(int32_t p_contact_id, int32_t& r_result)
{
    OXTLog("OXTSystemShowContact: %d", p_contact_id);
    s_contact_status = kOXTAndroidContactWaiting;
    bool t_asked = OXTAndroidEngineRemoteCall("showContact", "ii", &r_result, p_contact_id);
    r_result = wait_for_contact(t_asked);
    return true;
}

void OXTAndroidShowContactDone(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidShowContactDone() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactDone;
}

void OXTAndroidShowContactCanceled(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidShowContactCanceled() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactCanceled;
}

bool OXTSystemCreateContact(int32_t& r_result)
{
    OXTLog("OXTSystemCreateContact");
    s_contact_status = kOXTAndroidContactWaiting;
    bool t_asked = OXTAndroidEngineRemoteCall("createContact", "i", &r_result);
    r_result = wait_for_contact(t_asked);
    return true;
}

void OXTAndroidCreateContactDone(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidCreateContactDone() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactDone;
}

void OXTAndroidCreateContactCanceled(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidCreateContactCanceled() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactCanceled;
}

// 

bool OXTAndroidContactToJavaMap(OXTArrayRef p_contact, jobject &r_map)
{
	bool t_success = true;
	
	JNIEnv *t_env = OXTJavaGetThreadEnv();
	
	t_success = OXTJavaMapFromArrayRef(t_env, p_contact, r_map);
	
	return t_success;
}

bool OXTAndroidContactFromJavaMap(jobject p_map, OXTArrayRef &r_contact)
{
	JNIEnv *t_env = OXTJavaGetThreadEnv();	
	return OXTJavaMapToArrayRef(t_env, p_map, r_contact);
}

bool OXTSystemUpdateContact(OXTArrayRef p_contact,
						   OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_alternate_name,
						   int32_t &r_result)
{
    if (!(OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.WRITE_CONTACTS"))))
        return false;
    
    OXTLog("OXTSystemUpdateContact");
	bool t_success = true;
	
	jobject t_map = nil;
	// convert contact to java map
	t_success = OXTAndroidContactToJavaMap(p_contact, t_map);
	if (t_success)
	{
		s_contact_status = kOXTAndroidContactWaiting;
		bool t_asked = OXTAndroidEngineRemoteCall("updateContact", "vmxxx", nil, t_map, p_title, p_message, p_alternate_name);
		OXTJavaFreeMap(OXTJavaGetThreadEnv(), t_map);
		r_result = wait_for_contact(t_asked);
		return true;
	}

	return false;
}

void OXTAndroidUpdateContactDone(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidUpdateContactDone() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactDone;
}

void OXTAndroidUpdateContactCanceled(int32_t p_contact_id)
{
    s_contact_selected = p_contact_id;
    OXTLog("OXTAndroidUpdateContactCanceled() called %d", p_contact_id);
	s_contact_status = kOXTAndroidContactCanceled;
}

bool OXTSystemGetContactData(int32_t p_contact_id, OXTArrayRef &r_contact_data)
{
    OXTLog("OXTSystemGetContactData: %d", p_contact_id);
    
    if (!(OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.READ_CONTACTS"))))
        return false;
    
	jobject t_jmap = nil;
    OXTAndroidEngineRemoteCall("getContactData", "mi", &t_jmap, p_contact_id);
	OXTLog("contact map: %p", t_jmap);
	
	if (t_jmap == nil)
		return false;
	
	bool t_success = OXTAndroidContactFromJavaMap(t_jmap, r_contact_data);
	if (t_jmap != nil)
		OXTJavaGetThreadEnv()->DeleteGlobalRef(t_jmap);
	
	return t_success;
}

bool OXTSystemRemoveContact(int32_t p_contact_id)
{
    OXTLog("OXTSystemRemoveContact: %d", p_contact_id);
    
    if (!(OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.WRITE_CONTACTS"))))
        return false;
    
    OXTAndroidEngineRemoteCall("removeContact", "vi", nil, p_contact_id);
    return true;
}

bool OXTSystemAddContact(OXTArrayRef p_contact, int32_t &r_result)
{
    OXTLog("OXTSystemAddContact");
    
    if (!(OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.WRITE_CONTACTS"))))
        return false;
	
	bool t_success = true;
	jobject t_map = nil;
	// convert contact to java map
	t_success = OXTAndroidContactToJavaMap(p_contact, t_map);
	if (t_success)
	{
		OXTAndroidEngineRemoteCall("addContact", "im", &r_result, t_map);
		OXTJavaFreeMap(OXTJavaGetThreadEnv(), t_map);
		return true;
	}
	return false;
}


bool OXTSystemFindContact(OXTStringRef p_contact_name, OXTStringRef& r_result)
{
    if (!(OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.READ_CONTACTS"))))
        return false;
    
    // (Java says which they are before it returns, or does not get that far)
    OXTValueAssign(s_contacts_selected, kOXTEmptyString);
    OXTAndroidEngineRemoteCall("findContact", "vx", nil, p_contact_name);
    r_result = OXTValueRetain(s_contacts_selected);
    return true;
}

// Get data from Java and assign the values to class values that are then returned to the 
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPickContactDone(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPickContactCanceled(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowContact(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateContactDone(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateContactCanceled(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateContactDone(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateContactCanceled(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowContactDone(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowContactCanceled(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAddContact(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doFindContact(JNIEnv *env, jobject object, jstring p_contacts_found) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRemoveContact(JNIEnv *env, jobject object, jint p_contact_id) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPickContactDone(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidPickContactDone (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doPickContactCanceled(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidPickContactCanceled (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateContactDone(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidUpdateContactDone (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateContactCanceled(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidUpdateContactCanceled (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateContactDone(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidCreateContactDone (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateContactCanceled(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidCreateContactCanceled (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowContactDone(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidShowContactDone (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowContactCanceled(JNIEnv *env, jobject object, jint p_contact_id)
{
    OXTAndroidShowContactCanceled (p_contact_id);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doFindContact(JNIEnv *env, jobject object, jstring p_contacts_found)
{
    // (The ids of the contacts. Without the memory for them none is found)
    OXTAutoStringRef t_found;
    if (!OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_contacts_found, &t_found))
        t_found = kOXTEmptyString;
    OXTValueAssign(s_contacts_selected, *t_found);
}
