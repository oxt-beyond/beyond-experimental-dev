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

#include "system.h"
#include "mblandroid.h"
#include "mblandroidutil.h"
#include "mblandroidjava.h"
#include "network-settings.h"

////////////////////////////////////////////////////////////////////////////////

// A URL that is on its way, and who is told of it
typedef struct _mcurlinfo
{
	uint32_t id;
    uint32_t upload_byte_count;
	// A put is over when Java says that all of it is sent, which is when the server has taken it.
	// What Java says after that is for nobody: whoever waited for it has gone on
	bool is_put;
    
	OXTSystemUrlCallback callback;
	void *context;

	struct _mcurlinfo *next;
} OXTUrlInfo;

static OXTUrlInfo* s_urlinfo_list = nil;

// No number comes twice, also when the app is closed and opened again: what Java still says of an
// earlier URL must not be taken for a later one
static uint32_t s_last_id = 0;

static bool getURLInfo(uint32_t p_id, OXTUrlInfo *&r_info)
{
	OXTUrlInfo *t_info = s_urlinfo_list;
	while (t_info != nil && t_info->id != p_id)
		t_info = t_info->next;

	r_info = t_info;
	return t_info != nil;
}

static bool storeURLInfo(OXTSystemUrlCallback p_callback, void *p_context, OXTUrlInfo *&r_info)
{
	OXTUrlInfo *t_info = nil;
	if (!OXTMemoryNew(t_info))
		return false;

	t_info->id = ++s_last_id;
	t_info->callback = p_callback;
	t_info->context = p_context;
	t_info->next = s_urlinfo_list;
	s_urlinfo_list = t_info;

	r_info = t_info;
	return true;
}

static void removeURLInfo(OXTUrlInfo *p_info)
{
	OXTUrlInfo **t_link = &s_urlinfo_list;
	while (*t_link != nil && *t_link != p_info)
		t_link = &(*t_link)->next;

	if (*t_link == nil)
		return;

	*t_link = p_info->next;
	OXTMemoryDelete(p_info);
}

void OXTSystemForgetUrl(void *p_context)
{
	OXTUrlInfo *t_info = s_urlinfo_list;
	while (t_info != nil && t_info->context != p_context)
		t_info = t_info->next;

	removeURLInfo(t_info);
}

bool OXTSystemWaitForUrl(void)
{
	return OXTAndroidWaitForAnswer(true);
}

void OXTAndroidForgetUrls(void)
{
	while (s_urlinfo_list != nil)
	{
		s_urlinfo_list->callback(s_urlinfo_list->context, kOXTSystemUrlStatusNone, nil);
		removeURLInfo(s_urlinfo_list);
	}
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemLoadUrl(OXTStringRef p_url, OXTSystemUrlCallback p_callback, void *p_context)
{
	bool t_success = true;
	
	OXTUrlInfo *t_info = nil;
	t_success = storeURLInfo(p_callback, p_context, t_info);

	if (t_success)
	{
		OXTAndroidEngineCall("setURLTimeout", "vi", nil, (int32_t)OXTNetworkConnectionSettings() . socket_timeout);
		OXTAndroidEngineCall("loadURL", "bixx", &t_success, t_info->id, p_url, OXTNetworkConnectionSettings() . http_headers);
		// (Then nothing is heard of it)
		if (!t_success)
			removeURLInfo(t_info);
	}

	return t_success;
}

bool OXTSystemPostUrl(OXTStringRef p_url, OXTDataRef p_data, uint32_t p_length, OXTSystemUrlCallback p_callback, void *p_context)
{
	bool t_success = true;

	OXTUrlInfo *t_info = nil;
	t_success = storeURLInfo(p_callback, p_context, t_info);

	if (t_success)
	{
		OXTAndroidEngineCall("setURLTimeout", "vi", nil, (int32_t)OXTNetworkConnectionSettings() . socket_timeout);
		OXTAndroidEngineCall("postURL", "bixxd", &t_success, t_info->id, p_url, OXTNetworkConnectionSettings() . http_headers, p_data);
		if (!t_success)
			removeURLInfo(t_info);
	}

	return t_success;
}

bool OXTSystemPutUrl(OXTStringRef p_url, OXTDataRef p_data, uint32_t p_length, OXTSystemUrlCallback p_callback, void *p_context)
{
    bool t_success = true;
    
    OXTUrlInfo *t_info = nil;
    t_success = storeURLInfo(p_callback, p_context, t_info);
    
    if (t_success)
    {
        t_info->upload_byte_count = p_length;
        t_info->is_put = true;
        
        OXTAndroidEngineCall("setURLTimeout", "vi", nil, (int32_t)OXTNetworkConnectionSettings() . socket_timeout);
        OXTAndroidEngineCall("putURLAndWait", "bixxd", &t_success, t_info->id, p_url, OXTNetworkConnectionSettings() . http_headers, p_data);
        if (!t_success)
            removeURLInfo(t_info);
    }
    
    return t_success;
}

// MW-2013-10-02: [[ MobileSSLVerify ]] Enable or disable SSL verification.
void OXTSystemSetUrlSSLVerification(bool enabled)
{
	OXTAndroidEngineCall("setURLSSLVerification", "vb", nil, enabled);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemLaunchUrl(OXTStringRef p_url)
{
	bool t_launched = false;
	OXTAndroidEngineCall("tryLaunchUrl", "bx", &t_launched, p_url);
	return t_launched;
}

////////////////////////////////////////////////////////////////////////////////

#include <jni.h>

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidStart(JNIEnv *env, jobject object, int id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidConnect(JNIEnv *env, jobject object, int id, int content_length) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidSendData(JNIEnv *env, jobject object, int id, int length) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidReceiveData(JNIEnv *env, jobject object, int id, jbyteArray bytes, int length) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidFinish(JNIEnv *env, jobject object, int id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlError(JNIEnv *env, jobject object, int id, jstring error_string) __attribute__((visibility("default")));

//public static native void doUrlDidStart(int id);
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidStart(JNIEnv *env, jobject object, int id)
{
	OXTUrlInfo *t_info = nil;

	if (getURLInfo(id, t_info))
	{
		t_info->callback(t_info->context, kOXTSystemUrlStatusStarted, nil);
	}
}

//public static native void doUrlDidSendData(int id, int bytes_sent);
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidSendData(JNIEnv *env, jobject object, int id, int bytes_sent)
{
	OXTUrlInfo *t_info = nil;
    
	if (getURLInfo(id, t_info))
	{
        if (t_info->upload_byte_count == (uint32_t)bytes_sent)
        {
            t_info->callback(t_info->context, kOXTSystemUrlStatusUploaded, &bytes_sent);
            if (t_info->is_put)
                removeURLInfo(t_info);
        }
        else
            t_info->callback(t_info->context, kOXTSystemUrlStatusUploading, &bytes_sent);
	}
}

//public static native void doUrlDidConnect(int id, int content_length);
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidConnect(JNIEnv *env, jobject object, int id, int content_length)
{
	OXTUrlInfo *t_info = nil;

	if (getURLInfo(id, t_info))
	{
		t_info->callback(t_info->context, kOXTSystemUrlStatusNegotiated, &content_length);
	}
}

//public static native void doUrlDidReceiveData(int id, byte data[], int length);
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidReceiveData(JNIEnv *env, jobject object, int id, jbyteArray bytes, int length)
{
	OXTUrlInfo *t_info = nil;

	if (getURLInfo(id, t_info))
	{
        // AL_2014-07-15: [[ Bug 12478 ]] Pass a DataRef to url callbacks
		// (Nil says that there was no memory for it)
		OXTAutoDataRef t_data;
		if (!OXTJavaByteArrayToDataRef(env, bytes, &t_data))
			t_data . Reset();
		t_info->callback(t_info->context, kOXTSystemUrlStatusLoading, *t_data);
	}
}

//public static native void doUrlDidFinish(int id);
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlDidFinish(JNIEnv *env, jobject object, int id)
{
	OXTUrlInfo *t_info = nil;

	if (getURLInfo(id, t_info))
	{
		t_info->callback(t_info->context, kOXTSystemUrlStatusFinished, nil);

		removeURLInfo(t_info);
	}
}

//public static native void doUrlError(int id, String error_str);
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUrlError(JNIEnv *env, jobject object, int id, jstring error_string)
{
	OXTLog("doUrlError(id=%d)", id);
	OXTUrlInfo *t_info = nil;

	if (getURLInfo(id, t_info))
	{
        // AL_2014-07-15: [[ Bug 12478 ]] Error is passed to callback as StringRef
		OXTAutoStringRef t_error;
        if (!OXTJavaStringToStringRef(env, error_string, &t_error) || *t_error == nil)
            t_error = kOXTEmptyString;
		t_info->callback(t_info->context, kOXTSystemUrlStatusError, *t_error);

		removeURLInfo(t_info);
	}
}

////////////////////////////////////////////////////////////////////////////////
