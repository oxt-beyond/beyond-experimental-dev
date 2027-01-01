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
#include "mblcalendar.h"

#include <string.h>

#include <jni.h>

typedef enum
{
    kOXTAndroidCalendarEventWaiting,
    kOXTAndroidCalendarEventDone,
    kOXTAndroidCalendarEventCanceled,
} OXTAndroidCalendarEventStatus;


static OXTAndroidCalendarEventStatus s_calendar_event_status = kOXTAndroidCalendarEventWaiting; 
static OXTStringRef s_calendar_event_selected;
static OXTStringRef s_calendar_events_selected;
static OXTCalendar s_calendar_event_data;

bool OXTSystemShowEvent(OXTStringRef p_calendar_event_id, OXTStringRef& r_result)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    OXTLog("OXTSystemShowCalendarEvent");
    OXTAndroidEngineRemoteCall("showCalendarEvent", "vx", nil, p_calendar_event_id);
    s_calendar_event_status = kOXTAndroidCalendarEventWaiting;
    while (s_calendar_event_status == kOXTAndroidCalendarEventWaiting)
        OXTscreen->wait(60.0, False, True);
	r_result = OXTValueRetain(s_calendar_event_selected);
    OXTLog("OXTSystemShowCalendarEvent - finished");
    return true;
}

void OXTAndroidShowCalendarEventDone(OXTStringRef p_calendar_event_id)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    s_calendar_event_selected = OXTValueRetain(p_calendar_event_id);
    OXTLog("OXTAndroidShowCalendarEventDone() called %@", p_calendar_event_id);
	s_calendar_event_status = kOXTAndroidCalendarEventDone;
}

void OXTAndroidShowCalendarEventCanceled(OXTStringRef p_calendar_event_id)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    s_calendar_event_selected = OXTValueRetain(p_calendar_event_id);
    OXTLog("OXTAndroidShowCalendarEventCanceled() called %@", p_calendar_event_id);
	s_calendar_event_status = kOXTAndroidCalendarEventCanceled;
}

bool OXTSystemCreateEvent(OXTStringRef& r_result)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    OXTLog("OXTSystemCreateCalendarEvent");
    OXTAndroidEngineRemoteCall("createCalendarEvent", "v", nil);
    s_calendar_event_status = kOXTAndroidCalendarEventWaiting;
    while (s_calendar_event_status == kOXTAndroidCalendarEventWaiting)
        OXTscreen->wait(60.0, False, True);
    OXTLog("OXTSystemCreateCalendarEvent - finished");
    return true;
}

void OXTAndroidCreateCalendarEventDone(OXTStringRef p_calendar_event_id)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    s_calendar_event_selected = OXTValueRetain(p_calendar_event_id);
    OXTLog("OXTAndroidCreateCalendarEventDone() called %@", p_calendar_event_id);
	s_calendar_event_status = kOXTAndroidCalendarEventDone;
}

void OXTAndroidCreateCalendarEventCanceled(OXTStringRef p_calendar_event_id)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    s_calendar_event_selected = OXTValueRetain(p_calendar_event_id);
    OXTLog("OXTAndroidCreateCalendarEventCanceled() called %@", p_calendar_event_id);
	s_calendar_event_status = kOXTAndroidCalendarEventCanceled;
}

bool OXTSystemUpdateEvent(OXTStringRef p_new_calendar_event_data, OXTStringRef& r_result)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    OXTLog("OXTSystemUpdateCalendarEvent");
    OXTAndroidEngineRemoteCall("updateCalendarEvent", "vx", nil, p_new_calendar_event_data);
    s_calendar_event_status = kOXTAndroidCalendarEventWaiting;
    while (s_calendar_event_status == kOXTAndroidCalendarEventWaiting)
        OXTscreen->wait(60.0, False, True);
    
	r_result = OXTValueRetain(s_calendar_event_selected);
    OXTLog("OXTSystemUpdateCalendarEvent - finished");

    return true;
}

void OXTAndroidUpdateCalendarEventDone(OXTStringRef p_calendar_event_id)
{
// STILL TO BE IMPLEMENTED IPA LEVEL 14
    s_calendar_event_selected = OXTValueRetain(p_calendar_event_id);
    OXTLog("OXTAndroidUpdateCalendarEventDone() called %@", p_calendar_event_id);
	s_calendar_event_status = kOXTAndroidCalendarEventDone;
}

void OXTAndroidUpdateCalendarEventCanceled(OXTStringRef p_calendar_event_id)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    s_calendar_event_selected = OXTValueRetain(p_calendar_event_id);
    OXTLog("OXTAndroidUpdateCalendarEventCanceled() called %@", p_calendar_event_id);
	s_calendar_event_status = kOXTAndroidCalendarEventCanceled;
}

bool OXTSystemGetEventData(OXTExecContext &r_ctxt, OXTStringRef p_calendar_event_id, OXTArrayRef &r_calendar_event_data)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    OXTLog("OXTSystemGetEventData: %@", p_calendar_event_id);
    OXTAndroidEngineRemoteCall("getCalendarEventData", "vx", nil, p_calendar_event_id);
    OXTCalendarToArrayData (r_ctxt, s_calendar_event_data, r_calendar_event_data); 
    return true;
}

bool OXTSystemRemoveEvent(OXTStringRef p_calendar_event_id, bool p_reoccurring, OXTStringRef& r_calendar_event_id_deleted)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    OXTLog("OXTSystemRemoveCalendarEvent: %@", p_calendar_event_id);
    OXTAndroidEngineRemoteCall("removeCalendarEvent", "xx", r_calendar_event_id_deleted, p_calendar_event_id);
    
	r_calendar_event_id_deleted = OXTValueRetain(s_calendar_event_selected);
    return true;
}

bool OXTSystemAddEvent(OXTCalendar p_new_calendar_event_data, OXTStringRef& r_result)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    OXTLog("OXTSystemAddCalendarEvent");
    OXTAndroidEngineRemoteCall("addCalendarEvent", "xxxxxbbbbiixiix", &r_result,
                              p_new_calendar_event_data.mceventid, p_new_calendar_event_data.mctitle,
                              p_new_calendar_event_data.mcnote, p_new_calendar_event_data.mclocation,
                              p_new_calendar_event_data.mcalldayset, p_new_calendar_event_data.mcallday,
                              p_new_calendar_event_data.mcstartdateset,
                              p_new_calendar_event_data.mcenddateset,
                              p_new_calendar_event_data.mcalert1, p_new_calendar_event_data.mcalert2, 
                              p_new_calendar_event_data.mcfrequency, p_new_calendar_event_data.mcfrequencycount,
                              p_new_calendar_event_data.mcfrequencyinterval, p_new_calendar_event_data.mccalendar);  

	r_result = OXTValueRetain(s_calendar_event_selected);
    return true;
    
}

bool OXTSystemGetCalendarsEvent(OXTStringRef& r_result)
{
	// TODO - IMPLEMENT SUPPORT FOR API LEVEL 14
    return false;
}

// Get data from Java and assign the values to class values that are then returned to the
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doGetCalendarEventData(JNIEnv *env, jobject object,
                                                                                        jstring p_eventid, jstring p_title,
                                                                                        jstring p_note, jstring p_location,
                                                                                        bool p_alldayset, bool p_allday,
                                                                                        bool p_startdateset, jint p_startdate, 
                                                                                        bool p_enddateset, jint p_enddate, 
                                                                                        jint p_alert1, jint p_alert2, 
                                                                                        jstring p_frequency, jint p_frequencycount,
                                                                                        jint p_frequencyinterval, jstring p_calendar) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateCalendarEventDone(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateCalendarEventCanceled(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateCalendarEventDone(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateCalendarEventCanceled(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowCalendarEventDone(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowCalendarEventCanceled(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAddCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doFindCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_events_found) __attribute__((visibility("default")));
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRemoveCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_event_id) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doGetCalendarEventData(JNIEnv *env, jobject object,
                                                                             jstring p_eventid, jstring p_title,
                                                                             jstring p_note, jstring p_location,
                                                                             bool p_alldayset, bool p_allday,
                                                                             bool p_startdateset, int p_startdate, 
                                                                             bool p_enddateset, int p_enddate,
                                                                             jint p_alert1, jint p_alert2, 
                                                                             jstring p_frequency, jint p_frequencycount,
                                                                             jint p_frequencyinterval, jstring p_calendar)
{
    OXTValueRelease(s_calendar_event_data.mceventid);
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_eventid, s_calendar_event_data.mceventid);
    
    OXTValueRelease(s_calendar_event_data.mctitle);
	OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_title, s_calendar_event_data.mctitle);
    
    OXTValueRelease(s_calendar_event_data.mcnote);
	OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_note, s_calendar_event_data.mcnote);
	
    OXTValueRelease(s_calendar_event_data.mclocation);
	OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_location, s_calendar_event_data.mclocation);
    
    s_calendar_event_data.mcalert1 = p_alert1;
    s_calendar_event_data.mcalert2 = p_alert2;
    
    OXTValueRelease(s_calendar_event_data.mcfrequency);
	OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_frequency, s_calendar_event_data.mcfrequency);
      
    s_calendar_event_data.mcfrequencycount = p_frequencycount;
    s_calendar_event_data.mcfrequencyinterval = p_frequencyinterval;
    
    OXTValueRelease(s_calendar_event_data.mccalendar);
	OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar, s_calendar_event_data.mccalendar);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateCalendarEventDone(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTAutoStringRef t_mcstring;
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, &t_mcstring);
    OXTAndroidUpdateCalendarEventDone(*t_mcstring);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doUpdateCalendarEventCanceled(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTAutoStringRef t_mcstring;
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, &t_mcstring);
    OXTAndroidUpdateCalendarEventCanceled(*t_mcstring);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateCalendarEventDone(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTAutoStringRef t_mcstring;
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, &t_mcstring);
    OXTAndroidCreateCalendarEventDone(*t_mcstring);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doCreateCalendarEventCanceled(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTAutoStringRef t_mcstring;
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, &t_mcstring);
    OXTAndroidCreateCalendarEventCanceled(*t_mcstring);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowCalendarEventDone(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTAutoStringRef t_mcstring;
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, &t_mcstring);
    OXTAndroidShowCalendarEventDone(*t_mcstring);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doShowCalendarEventCanceled(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTAutoStringRef t_mcstring;
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, &t_mcstring);
    OXTAndroidShowCalendarEventCanceled(*t_mcstring);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAddCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, s_calendar_event_selected);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doFindCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_events_found)
{
	OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_events_found, s_calendar_events_selected);
}

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRemoveCalendarEvent(JNIEnv *env, jobject object, jstring p_calendar_event_id)
{
    OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), p_calendar_event_id, s_calendar_event_selected);
}
