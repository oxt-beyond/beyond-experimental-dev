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
//#include "mblevent.h"
#include "param.h"
#include "eventqueue.h"
#include "osspec.h"
#include "exec.h"

#include <jni.h>
#include "mblandroidjava.h"
#include "mblandroidcontrol.h"
#include "mblandroidutil.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

bool path_to_apk_path(OXTStringRef p_path, OXTStringRef &r_apk_path);

////////////////////////////////////////////////////////////////////////////////

class OXTAndroidPlayerControl: public OXTAndroidControl
{
protected:
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    static OXTNativeControlActionInfo kActions[];
	static OXTNativeControlActionTable kActionTable;
    
public:
    OXTAndroidPlayerControl(void);
    
    virtual OXTNativeControlType GetType(void);
    
    virtual const OXTNativeControlActionTable *getactiontable(void) const { return &kActionTable; }
    virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }

    void SetContent(OXTExecContext& ctxt, OXTStringRef p_content);
    void GetContent(OXTExecContext& ctxt, OXTStringRef& r_content);
    void SetShowController(OXTExecContext& ctxt, bool p_value);
    void GetShowController(OXTExecContext& ctxt, bool& r_value);
    void SetCurrentTime(OXTExecContext& ctxt, integer_t p_time);
    void GetCurrentTime(OXTExecContext& ctxt, integer_t& r_time);
    void SetLooping(OXTExecContext& ctxt, bool p_value);
    void GetLooping(OXTExecContext& ctxt, bool& r_value);
    
    void GetDuration(OXTExecContext& ctxt, integer_t& r_duration);
    void GetNaturalSize(OXTExecContext& ctxt, integer_t r_size[2]);
    // // PM-2015-09-15: [[ Bug 15925 ]] Add "playableDuration" prop to Android native player
    void GetPlayableDuration(OXTExecContext& ctxt, integer_t& r_duration);
    
	// Player-specific actions
	void ExecPlay(OXTExecContext& ctxt);
	void ExecPause(OXTExecContext& ctxt);
    void ExecStop(OXTExecContext& ctxt);
    
    void HandlePropertyAvailableEvent(const char *property);
    
protected:
    virtual ~OXTAndroidPlayerControl(void);
    virtual jobject CreateView(void);
    virtual void DeleteView(jobject view);
    
private:
    OXTAutoMallocPointer<char> m_path;
};

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTAndroidPlayerControl::kProperties[] =
{
    DEFINE_RW_CTRL_PROPERTY(P_CONTENT, String, OXTAndroidPlayerControl, Content)
    DEFINE_RW_CTRL_PROPERTY(P_SHOW_CONTROLLER, Bool, OXTAndroidPlayerControl, ShowController)
    DEFINE_RW_CTRL_PROPERTY(P_CURRENT_TIME, Int32, OXTAndroidPlayerControl, CurrentTime)
    DEFINE_RW_CTRL_PROPERTY(P_LOOPING, Bool, OXTAndroidPlayerControl, Looping)
    DEFINE_RO_CTRL_PROPERTY(P_DURATION, Int32, OXTAndroidPlayerControl, Duration)
    DEFINE_RO_CTRL_PROPERTY(P_PLAYABLE_DURATION, Int32, OXTAndroidPlayerControl, PlayableDuration)
    DEFINE_RO_CTRL_PROPERTY(P_NATURAL_SIZE, Int32X2, OXTAndroidPlayerControl, NaturalSize)
};

OXTObjectPropertyTable OXTAndroidPlayerControl::kPropertyTable =
{
	&OXTAndroidControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

OXTNativeControlActionInfo OXTAndroidPlayerControl::kActions[] =
{
    DEFINE_CTRL_EXEC_METHOD(Play, Void, OXTAndroidPlayerControl, Play)
    DEFINE_CTRL_EXEC_METHOD(Pause, Void, OXTAndroidPlayerControl, Pause)
    DEFINE_CTRL_EXEC_METHOD(Stop, Void, OXTAndroidPlayerControl, Stop)
};

OXTNativeControlActionTable OXTAndroidPlayerControl::kActionTable =
{
    &OXTAndroidControl::kActionTable,
    sizeof(kActions) / sizeof(kActions[0]),
    &kActions[0],
};

////////////////////////////////////////////////////////////////////////////////

OXTAndroidPlayerControl::OXTAndroidPlayerControl(void)
{
}

OXTAndroidPlayerControl::~OXTAndroidPlayerControl(void)
{
}

////////////////////////////////////////////////////////////////////////////////

OXTNativeControlType OXTAndroidPlayerControl::GetType(void)
{
    return kOXTNativeControlTypePlayer;
}


void OXTAndroidPlayerControl::SetContent(OXTExecContext& ctxt, OXTStringRef p_content)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAutoMallocPointer<char> t_new_path;
    if (!OXTStringConvertToCString(p_content, &t_new_path))
    {
        ctxt . Throw();
        return;
    }
    m_path = std::move(t_new_path);

    bool t_success = true;
    if (OXTCStringBeginsWith(*m_path, "http://") || OXTCStringBeginsWith(*m_path, "https://"))
    {
        OXTAndroidObjectRemoteCall(t_view, "setUrl", "bs", &t_success, *m_path);
    }
    else
    {
        OXTAutoStringRef t_resolved_path;
        OXTAutoStringRef t_path;
        bool t_is_asset = false;
        OXTAutoStringRef t_asset_path;
        
        if (!OXTStringCreateWithCString(*m_path, &t_path) ||
            !OXTS_resolvepath(*t_path, &t_resolved_path))
        {
            ctxt . Throw();
            return;
        }
        t_is_asset = path_to_apk_path(*t_resolved_path, &t_asset_path);
        
        OXTAndroidObjectRemoteCall(t_view, "setFile", "bxb", &t_success, t_is_asset ? *t_asset_path : *t_resolved_path, t_is_asset);
    }
}

void OXTAndroidPlayerControl::GetContent(OXTExecContext& ctxt, OXTStringRef& r_content)
{
    if (OXTStringCreateWithCString(*m_path, r_content))
        return;
    
    ctxt . Throw();
}

void OXTAndroidPlayerControl::SetShowController(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "setShowController", "vb", nil, p_value);
}

void OXTAndroidPlayerControl::GetShowController(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "getShowController", "b", &r_value);
}

void OXTAndroidPlayerControl::SetCurrentTime(OXTExecContext& ctxt, integer_t p_time)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "setCurrentTime", "vi", nil, p_time);
}

void OXTAndroidPlayerControl::GetCurrentTime(OXTExecContext& ctxt, integer_t& r_time)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "getCurrentTime", "i", &r_time);
}

void OXTAndroidPlayerControl::SetLooping(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "setLooping", "vb", nil, p_value);
}

void OXTAndroidPlayerControl::GetLooping(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "getLooping", "b", &r_value);
}

void OXTAndroidPlayerControl::GetDuration(OXTExecContext& ctxt, integer_t& r_duration)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAndroidObjectRemoteCall(t_view, "getDuration", "i", &r_duration);
}

// PM-2015-09-15: [[ Bug 15925 ]] Allow mobileControlGet(myPlayer, "playableDuration" on Android
void OXTAndroidPlayerControl::GetPlayableDuration(OXTExecContext& ctxt, integer_t& r_duration)
{
    jobject t_view;
    t_view = GetView();

    OXTAndroidObjectRemoteCall(t_view, "getPlayableDuration", "i", &r_duration);
}

void OXTAndroidPlayerControl::GetNaturalSize(OXTExecContext& ctxt, integer_t r_size[2])
{
    jobject t_view;
    t_view = GetView();
    
    int32_t t_width = 0, t_height = 0;
    OXTAndroidObjectRemoteCall(t_view, "getVideoWidth", "i", &t_width);
    OXTAndroidObjectRemoteCall(t_view, "getVideoHeight", "i", &t_height);
    r_size[0] = t_width;
    r_size[1] = t_height;
}

// Player-specific actions
void OXTAndroidPlayerControl::ExecPlay(OXTExecContext& ctxt)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAndroidObjectRemoteCall(t_view, "start", "v", nil);
}

void OXTAndroidPlayerControl::ExecPause(OXTExecContext& ctxt)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAndroidObjectRemoteCall(t_view, "pause", "v", nil);
}

void OXTAndroidPlayerControl::ExecStop(OXTExecContext& ctxt)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAndroidObjectRemoteCall(t_view, "stop", "v", nil);
}

////////////////////////////////////////////////////////////////////////////////

jobject OXTAndroidPlayerControl::CreateView(void)
{
    jobject t_view = nil;
    OXTAndroidEngineRemoteCall("createPlayerControl", "o", &t_view);
    return t_view;
}

void OXTAndroidPlayerControl::DeleteView(jobject p_view)
{
    JNIEnv *env;
    env = OXTJavaGetThreadEnv();
    
    env->DeleteGlobalRef(p_view);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTNativePlayerControlCreate(OXTNativeControl *&r_control)
{
    r_control = new (nothrow) OXTAndroidPlayerControl();
    return r_control != nil;
}

////////////////////////////////////////////////////////////////////////////////

class OXTNativePlayerPropertyAvailableEvent: public OXTCustomEvent
{
public:
	// Note that we require p_property to be a C-string constant as we don't
	// copy it.
	OXTNativePlayerPropertyAvailableEvent(OXTAndroidPlayerControl *p_target, const char *p_property)
	{
		m_target = p_target;
		m_target -> Retain();
		m_property = p_property;
	}
	
	void Destroy(void)
	{
		m_target -> Release();
		delete this;
	}
	
	void Dispatch(void)
	{
		m_target -> HandlePropertyAvailableEvent(m_property);
	}
	
private:
	OXTAndroidPlayerControl *m_target;
	const char *m_property;
};


void OXTAndroidPlayerControl::HandlePropertyAvailableEvent(const char *p_property)
{
	OXTObject *t_target;
	t_target = GetOwner();
	if (t_target != nil)
	{
		OXTAutoStringRef t_property;
        OXTMust(OXTStringCreateWithCString(p_property, &t_property));
        OXTNativeControl *t_old_target;
		t_old_target = ChangeTarget(this);
		t_target -> message_with_valueref_args(OXTM_player_property_available, *t_property);
		ChangeTarget(t_old_target);
	}
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doPlayerFinished(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doPlayerFinished(JNIEnv *env, jobject object)
{
    OXTLog("doPlayerFinished");
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_player_finished);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doPlayerError(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doPlayerError(JNIEnv *env, jobject object)
{
    OXTLog("doPlayerError");
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_player_error);
}

typedef enum
{
    kOXTPlayerAvailablePropertyDuration = 1,
    kOXTPlayerAvailablePropertyNaturalSize = 2,
} player_available_property;

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doPropertyAvailable(JNIEnv *env, jobject object, jint availableProperty) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doPropertyAvailable(JNIEnv *env, jobject object, jint availableProperty)
{
    OXTLog("doPropertyAvailable");
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
    {
        const char *t_prop_name = nil;
        switch (availableProperty)
        {
            case kOXTPlayerAvailablePropertyDuration:
                t_prop_name = "duration";
                break;
            case kOXTPlayerAvailablePropertyNaturalSize:
                t_prop_name = "naturalSize";
                break;
        }
        OXTAndroidPlayerControl *t_player = (OXTAndroidPlayerControl*)t_control;
        OXTCustomEvent *t_event;
        t_event = new (nothrow) OXTNativePlayerPropertyAvailableEvent(t_player, t_prop_name);
        OXTEventQueuePostCustom(t_event);
    }
}

// PM-2014-09-11: [[ Bug 13048 ]] Send movieTouched msg when touching the video screen
extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doMovieTouched(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_VideoControl_doMovieTouched(JNIEnv *env, jobject object)
{
    OXTLog("doMovieTouched");
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_movie_touched);
    
}
