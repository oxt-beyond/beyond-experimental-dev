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

#include "uidc.h"

#include "globals.h"
#include "stack.h"

#include "exec.h"
#include "mblsyntax.h"

#include "mblandroidutil.h"
#include "mblandroidjava.h"

#include "mblnotification.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemCreateLocalNotification (OXTStringRef p_alert_body, OXTStringRef p_alert_action, OXTStringRef p_user_info, OXTDateTime p_date, bool p_play_sound, int32_t p_badge_value, int32_t &r_id)
{
    int64_t t_id = -1;
    int32_t t_seconds;
	OXTExecContext ctxt(nil, nil, nil);
    
    OXTAutoValueRef t_val;
	if (!OXTD_convert_from_datetime(ctxt, p_date, CF_SECONDS, CF_UNDEFINED, &t_val) ||
		!ctxt.ConvertToInteger(*t_val, t_seconds))
		return false;

    OXTAndroidEngineRemoteCall("createLocalNotification", "jxxxibi", &t_id, p_alert_body, p_alert_action, p_user_info, t_seconds, p_play_sound, p_badge_value);
    r_id = (int32_t) t_id;
    return t_id >= 0;
}

bool OXTSystemGetRegisteredNotifications (OXTStringRef &r_registered_alerts)
{
    OXTAutoMallocPointer<char> t_notifications;
    
    OXTAndroidEngineRemoteCall("getRegisteredNotifications", "s", &(&t_notifications));
    
//    OXTLog("got list of notifications: %s", *t_notifications);
    return t_notifications && OXTStringCreateWithCString(*t_notifications, r_registered_alerts);
}

static OXTNotification *s_notification = nil;
bool OXTSystemGetNotificationDetails(int32_t p_id, OXTNotification &r_notification)
{
    s_notification = &r_notification;
    bool t_success = true;
    
    OXTAndroidEngineRemoteCall("getNotificationDetails", "bj", &t_success, (int64_t)p_id);
    return t_success;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doReturnNotificationDetails(JNIEnv *env, jobject object, jstring body, jstring action, jstring user_info, jlong time, jboolean play_sound, jint badge_value) __attribute__((visibility("default")));
JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doReturnNotificationDetails(JNIEnv *env, jobject object, jstring body, jstring action, jstring user_info, jlong time, jboolean play_sound, jint badge_value)
{
    bool t_success = true;
    
    OXTAutoMallocPointer<char> t_body;
    OXTAutoMallocPointer<char> t_action;
    OXTAutoMallocPointer<char> t_user_info;
    
    t_success = OXTJavaStringToNative(env, body, &t_body) && OXTJavaStringToNative(env, action, &t_action) && OXTJavaStringToNative(env, user_info, &t_user_info);
    
    if (t_success)
    {
//        OXTLog("doReturnNotificationDetails(%s, %s, %s, %lld, %d, %d", t_body, t_action, t_user_info, time, play_sound, badge_value);
        // (What the notification was made without is empty)
        t_success = OXTStringCreateWithCString(t_body ? *t_body : "", s_notification->body) &&
            OXTStringCreateWithCString(t_action ? *t_action : "", s_notification->action) &&
            OXTStringCreateWithCString(t_user_info ? *t_user_info : "", s_notification->user_info);
        s_notification->time = (uint32_t)(time / 1000);
        s_notification->play_sound = play_sound;
        s_notification->badge_value = badge_value;
    }
    
    return t_success;
}


bool OXTSystemCancelLocalNotification(uint32_t p_alert_descriptor)
{
    bool t_success = true;
    OXTAndroidEngineRemoteCall("cancelLocalNotification", "bj", &t_success, (int64_t)p_alert_descriptor);
    
    return t_success;
}

bool OXTSystemCancelAllLocalNotifications()
{
    bool t_success = true;
    OXTAndroidEngineRemoteCall("cancelAllLocalNotifications", "b", &t_success);
    
    return t_success;
}

bool OXTSystemGetNotificationBadgeValue (uint32_t &r_badge_value)
{
    return false;
}

bool OXTSystemSetNotificationBadgeValue (uint32_t p_badge_value)
{
    return false;
}

bool OXTSystemGetDeviceToken (OXTStringRef& r_device_token)
{
    bool t_success = true;
    OXTAutoStringRef t_registration_id;
    
    OXTAndroidEngineRemoteCall("getRemoteNotificationId", "x", &(&t_registration_id));
    
    t_success = *t_registration_id != nil;
    
    if (t_success)
        r_device_token = OXTValueRetain(*t_registration_id);
    
    return t_success;
}

bool OXTSystemGetLaunchUrl (OXTStringRef& r_launch_url)
{
    OXTAutoMallocPointer<char> t_launch_url;
    
    OXTAndroidEngineRemoteCall("getLaunchUri", "s", &(&t_launch_url));
    return t_launch_url && OXTStringCreateWithCString(*t_launch_url, r_launch_url);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doLocalNotification(JNIEnv *env, jobject object, jstring user_info) __attribute__((visibility("default")));
JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doLocalNotification(JNIEnv *env, jobject object, jstring user_info)
{
    OXTAutoStringRef t_user_info;
    if (!OXTAndroidEngineIsOpen() || !OXTJavaStringToStringRef(env, user_info, &t_user_info))
        return false;

    OXTNotificationPostLocalNotificationEvent(*t_user_info);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doRemoteNotification(JNIEnv *env, jobject object, jstring user_info) __attribute__((visibility("default")));
JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doRemoteNotification(JNIEnv *env, jobject object, jstring user_info)
{
    OXTAutoStringRef t_user_info;
    if (!OXTAndroidEngineIsOpen() || !OXTJavaStringToStringRef(env, user_info, &t_user_info))
        return false;

    OXTNotificationPostPushNotificationEvent(*t_user_info);
    return true;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doRemoteRegistrationError(JNIEnv *env, jobject object, jstring error) __attribute__((visibility("default")));
JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doRemoteRegistrationError(JNIEnv *env, jobject object, jstring error)
{
	OXTAutoStringRef t_error_str;
    if (!OXTAndroidEngineIsOpen() || !OXTJavaStringToStringRef(env, error, &t_error_str))
        return false;

    OXTNotificationPostPushRegistrationError(*t_error_str);
    return true;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doRemoteRegistration(JNIEnv *env, jobject object, jstring registration_id) __attribute__((visibility("default")));
JNIEXPORT jboolean JNICALL Java_com_runrev_android_NotificationModule_doRemoteRegistration(JNIEnv *env, jobject object, jstring registration_id)
{
	OXTAutoStringRef t_id_str;
    if (!OXTAndroidEngineIsOpen() || !OXTJavaStringToStringRef(env, registration_id, &t_id_str))
        return false;

    OXTNotificationPostPushRegistered(*t_id_str);
    return true;
}
