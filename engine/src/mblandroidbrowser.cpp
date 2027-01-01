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
#include "exec.h"


#include <jni.h>
#include "mblandroidjava.h"
#include "mblandroidcontrol.h"
#include "mblandroidutil.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);

////////////////////////////////////////////////////////////////////////////////

class OXTAndroidBrowserControl: public OXTAndroidControl
{
protected:
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    static OXTNativeControlActionInfo kActions[];
	static OXTNativeControlActionTable kActionTable;

public:
    OXTAndroidBrowserControl(void);
    
	virtual OXTNativeControlType GetType(void);
    virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    virtual const OXTNativeControlActionTable *getactiontable(void) const { return &kActionTable; }
    
    void SetUrl(OXTExecContext& ctxt, OXTStringRef p_url);
    void SetCanBounce(OXTExecContext& ctxt, bool p_value);
    void SetScrollingEnabled(OXTExecContext& ctxt, bool p_value);
    
    void GetUrl(OXTExecContext& ctxt, OXTStringRef& r_url);
    void GetCanBounce(OXTExecContext& ctxt, bool& r_value);
    void GetScrollingEnabled(OXTExecContext& ctxt, bool& r_value);
    void GetCanAdvance(OXTExecContext& ctxt, bool& r_value);
    void GetCanRetreat(OXTExecContext& ctxt, bool& r_value);
    
	// Browser-specific actions
	void ExecAdvance(OXTExecContext& ctxt, integer_t *p_steps);
	void ExecRetreat(OXTExecContext& ctxt, integer_t *p_steps);
	void ExecReload(OXTExecContext& ctxt);
    void ExecStop(OXTExecContext& ctxt);
	void ExecExecute(OXTExecContext& ctxt, OXTStringRef p_script);
	void ExecLoad(OXTExecContext& ctxt, OXTStringRef p_url, OXTStringRef p_html);
    
    void HandleStartEvent(const char *p_url);
	void HandleFinishEvent(const char *p_url);
    void HandleLoadFailed(const char *p_url, const char *p_error);

    static OXTStringRef s_js_tag;
    static OXTStringRef s_js_result;

protected:
    virtual ~OXTAndroidBrowserControl(void);
    virtual jobject CreateView(void);
    virtual void DeleteView(jobject view);
    
    bool ExecuteJavaScript(OXTStringRef p_javascript, OXTStringRef& r_result);
};

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTAndroidBrowserControl::kProperties[] =
{
    DEFINE_RW_CTRL_PROPERTY(P_URL, String, OXTAndroidBrowserControl, Url)
    DEFINE_RW_CTRL_PROPERTY(P_CAN_BOUNCE, Bool, OXTAndroidBrowserControl, CanBounce)
    DEFINE_RW_CTRL_PROPERTY(P_SCROLLING_ENABLED, Bool, OXTAndroidBrowserControl, ScrollingEnabled)
    DEFINE_RO_CTRL_PROPERTY(P_CAN_ADVANCE, Bool, OXTAndroidBrowserControl, CanAdvance)
    DEFINE_RO_CTRL_PROPERTY(P_CAN_RETREAT, Bool, OXTAndroidBrowserControl, CanRetreat)
};

OXTObjectPropertyTable OXTAndroidBrowserControl::kPropertyTable =
{
	&OXTAndroidControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

OXTNativeControlActionInfo OXTAndroidBrowserControl::kActions[] =
{
    DEFINE_CTRL_EXEC_UNARY_METHOD(Advance, OptInteger, OXTAndroidBrowserControl, OptionalInt32, Advance)
    DEFINE_CTRL_EXEC_UNARY_METHOD(Retreat, OptInteger, OXTAndroidBrowserControl, OptionalInt32, Retreat)
    DEFINE_CTRL_EXEC_METHOD(Reload, Void, OXTAndroidBrowserControl, Reload)
    DEFINE_CTRL_EXEC_METHOD(Stop, Void, OXTAndroidBrowserControl, Stop)
    DEFINE_CTRL_EXEC_BINARY_METHOD(Load, String_String, OXTAndroidBrowserControl, String, String, Load)
    DEFINE_CTRL_EXEC_UNARY_METHOD(Execute, String, OXTAndroidBrowserControl, String, Execute)
};

OXTNativeControlActionTable OXTAndroidBrowserControl::kActionTable =
{
    &OXTAndroidControl::kActionTable,
    sizeof(kActions) / sizeof(kActions[0]),
    &kActions[0],
};

////////////////////////////////////////////////////////////////////////////////

OXTStringRef OXTAndroidBrowserControl::s_js_tag = nil;
OXTStringRef OXTAndroidBrowserControl::s_js_result = nil;

OXTAndroidBrowserControl::OXTAndroidBrowserControl(void)
{
    s_js_tag = OXTValueRetain(kOXTEmptyString);
    s_js_result = OXTValueRetain(kOXTEmptyString);
}

OXTAndroidBrowserControl::~OXTAndroidBrowserControl(void)
{
    OXTValueRelease(s_js_tag);
    OXTValueRelease(s_js_result);
}

OXTNativeControlType OXTAndroidBrowserControl::GetType(void)
{
    return kOXTNativeControlTypeBrowser;
}

void OXTAndroidBrowserControl::SetUrl(OXTExecContext& ctxt, OXTStringRef p_url)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setUrl", "vx", nil, p_url);
}

void OXTAndroidBrowserControl::SetCanBounce(OXTExecContext& ctxt, bool p_value)
{
    // MW-2012-09-20: [[ Bug 10304 ]] Give access to bounce and scroll enablement of
    //   the WebView.
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setCanBounce", "vb", nil, p_value);
}

void OXTAndroidBrowserControl::SetScrollingEnabled(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setScrollingEnabled", "vb", nil, p_value);
}

void OXTAndroidBrowserControl::GetUrl(OXTExecContext& ctxt, OXTStringRef& r_url)
{
    jobject t_view;
    t_view = GetView();
    
    OXTAutoStringRef t_url;
    if (t_view != nil)
    {
        // PM-2015-06-12: [[ Bug 15494 ]] return type is stringref
        OXTAndroidObjectRemoteCall(t_view, "getUrl", "x", &(&t_url));
        r_url = OXTValueRetain(*t_url);
    }
}

void OXTAndroidBrowserControl::GetCanAdvance(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    bool t_can_retreat = false;
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "canGoForward", "b", &t_can_retreat);
    
    r_value = t_can_retreat;
}

void OXTAndroidBrowserControl::GetCanRetreat(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    bool t_can_retreat = false;
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "canGoBack", "b", &t_can_retreat);
    
    r_value = t_can_retreat;
}

void OXTAndroidBrowserControl::GetCanBounce(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    bool t_can_bounce = false;
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getCanBounce", "b", &t_can_bounce);
    
    r_value = t_can_bounce;
}

void OXTAndroidBrowserControl::GetScrollingEnabled(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    bool t_scroll_enabled = false;
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getScrollingEnabled", "b", &t_scroll_enabled);
    
    r_value = t_scroll_enabled;
}

// Browser-specific actions
void OXTAndroidBrowserControl::ExecAdvance(OXTExecContext& ctxt, integer_t *p_steps)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;

    OXTAndroidObjectRemoteCall(t_view, "goForward", "vi", nil, p_steps != nil ? *p_steps : 1);
}

void OXTAndroidBrowserControl::ExecRetreat(OXTExecContext& ctxt, integer_t *p_steps)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAndroidObjectRemoteCall(t_view, "goBack", "vi", nil, p_steps != nil ? *p_steps : 1);
}

void OXTAndroidBrowserControl::ExecReload(OXTExecContext& ctxt)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAndroidObjectRemoteCall(t_view, "reload", "v", nil);
}

void OXTAndroidBrowserControl::ExecLoad(OXTExecContext& ctxt, OXTStringRef p_url, OXTStringRef p_html)
{    
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAndroidObjectRemoteCall(t_view, "loadData", "vxx", nil, p_url, p_html);
}

void OXTAndroidBrowserControl::ExecStop(OXTExecContext& ctxt)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "stop", "v", nil);
}

void OXTAndroidBrowserControl::ExecExecute(OXTExecContext& ctxt, OXTStringRef p_script)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
    
    OXTAutoStringRef t_result;
    
    if (!ExecuteJavaScript(p_script, &t_result))
    {
        ctxt.SetTheResultToCString("error");
        return;
    }
    
    ctxt.SetTheResultToValue(*t_result);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidBrowserControl::ExecuteJavaScript(OXTStringRef p_script, OXTStringRef& r_result)
{
    if (!OXTStringIsEmpty(s_js_tag))
        return false;
    
    OXTAndroidObjectRemoteCall(GetView(), "executeJavaScript", "xx", &s_js_tag, p_script);
    
    // wait for result, timeout after 30 seconds    
    real8 t_current_time = OXTS_time();
    real8 t_timeout = t_current_time + 30.0;
    
    while (!OXTStringIsEmpty(s_js_tag) && t_current_time < t_timeout &&
           OXTAndroidWaitForAnswer(false, t_timeout - t_current_time))
        t_current_time = OXTS_time();
    
    if (!OXTStringIsEmpty(s_js_tag))
    {
        // timeout, or the app goes
        OXTValueRelease(s_js_tag);
        s_js_tag = OXTValueRetain(kOXTEmptyString);
        return false;
    }
    
    // There was no memory for the result
    if (s_js_result == nil)
        return false;

    r_result = s_js_result;
    s_js_result = nil;
    
    return true;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doJSExecutionResult(JNIEnv *env, jobject object, jstring tag, jstring result) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doJSExecutionResult(JNIEnv *env, jobject object, jstring tag, jstring result)
{
    OXTAutoStringRef t_tag;
    if (tag == nil || !OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), tag, &t_tag))
        return;

    if (OXTStringIsEmpty(OXTAndroidBrowserControl::s_js_tag) || !OXTStringIsEqualTo(OXTAndroidBrowserControl::s_js_tag, *t_tag, kOXTCompareExact))
        return;

    // Without memory for the result there is none, which ExecuteJavaScript says
    OXTAutoStringRef t_result;
    (void)OXTJavaStringToStringRef(OXTJavaGetThreadEnv(), result, &t_result);
    OXTValueRelease(OXTAndroidBrowserControl::s_js_result);
    OXTAndroidBrowserControl::s_js_result = t_result . Take();
    OXTValueAssign(OXTAndroidBrowserControl::s_js_tag, kOXTEmptyString);
}

////////////////////////////////////////////////////////////////////////////////

class OXTAndroidBrowserStartFinishEvent: public OXTCustomEvent
{
public:
	OXTAndroidBrowserStartFinishEvent(OXTAndroidBrowserControl *p_target, OXTAutoMallocPointer<char>&& p_url, bool p_finish)
		: m_url(std::move(p_url))
	{
		m_target = p_target;
		m_target -> Retain();
		m_finish = p_finish;
	}
	
	void Destroy(void)
	{
		m_target -> Release();
		delete this;
	}
	
	void Dispatch(void)
	{
		if (!m_finish)
			m_target -> HandleStartEvent(*m_url);
		else
			m_target -> HandleFinishEvent(*m_url);
	}
	
private:
	OXTAndroidBrowserControl *m_target;
	OXTAutoMallocPointer<char> m_url;
	bool m_finish;
};

class OXTAndroidBrowserLoadFailedEvent: public OXTCustomEvent
{
public:
	OXTAndroidBrowserLoadFailedEvent(OXTAndroidBrowserControl *p_target, OXTAutoMallocPointer<char>&& p_url, OXTAutoMallocPointer<char>&& p_error)
		: m_url(std::move(p_url)), m_error(std::move(p_error))
	{
		m_target = p_target;
		m_target -> Retain();
	}
	
	void Destroy(void)
	{
		m_target -> Release();
		delete this;
	}
	
	void Dispatch(void)
	{
		m_target -> HandleLoadFailed(*m_url, *m_error);
	}
	
private:
	OXTAndroidBrowserControl *m_target;
	OXTAutoMallocPointer<char> m_url;
	OXTAutoMallocPointer<char> m_error;
};

void OXTAndroidBrowserControl::HandleStartEvent(const char *p_url)
{
    OXTObject *t_target;
    t_target = GetOwner();
    if (t_target != nil)
    {
        OXTAutoStringRef t_url;
        if (!OXTStringCreateWithCString(p_url, &t_url))
            return;
        OXTNativeControl *t_old_target;
        t_old_target = ChangeTarget(this);
        t_target -> message_with_valueref_args(OXTM_browser_started_loading, *t_url);
        ChangeTarget(t_old_target);
    }
}

void OXTAndroidBrowserControl::HandleFinishEvent(const char *p_url)
{
    OXTObject *t_target;
    t_target = GetOwner();
    if (t_target != nil)
    {
        OXTAutoStringRef t_url;
        if (!OXTStringCreateWithCString(p_url, &t_url))
            return;
        OXTNativeControl *t_old_target;
        t_old_target = ChangeTarget(this);
        t_target -> message_with_valueref_args(OXTM_browser_finished_loading, *t_url);
        ChangeTarget(t_old_target);
    }
}

void OXTAndroidBrowserControl::HandleLoadFailed(const char *p_url, const char *p_error)
{
	OXTObject *t_target;
	t_target = GetOwner();
	if (t_target != nil)
	{
		OXTAutoStringRef t_url, t_error;
		if (!OXTStringCreateWithCString(p_url, &t_url) ||
			!OXTStringCreateWithCString(p_error, &t_error))
			return;
        OXTNativeControl *t_old_target;
		t_old_target = ChangeTarget(this);
		t_target -> message_with_valueref_args(OXTM_browser_load_failed, *t_url, *t_error);
		ChangeTarget(t_old_target);
	}
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doStartedLoading(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doStartedLoading(JNIEnv *env, jobject object, jstring url)
{
    OXTCustomEvent *t_event;
    OXTAndroidControl *t_control = nil;
    OXTAutoMallocPointer<char> t_url;
    
    if (OXTAndroidControl::FindByView(object, t_control) && OXTJavaStringToNative(env, url, &t_url))
    {
        t_event = new (nothrow) OXTAndroidBrowserStartFinishEvent((OXTAndroidBrowserControl*)t_control, std::move(t_url), false);
        OXTEventQueuePostCustom(t_event);
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doFinishedLoading(JNIEnv *env, jobject object, jstring url) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doFinishedLoading(JNIEnv *env, jobject object, jstring url)
{
    OXTCustomEvent *t_event;
    OXTAndroidControl *t_control = nil;
    OXTAutoMallocPointer<char> t_url;
    
    if (OXTAndroidControl::FindByView(object, t_control) && OXTJavaStringToNative(env, url, &t_url))
    {
        t_event = new (nothrow) OXTAndroidBrowserStartFinishEvent((OXTAndroidBrowserControl*)t_control, std::move(t_url), true);
        OXTEventQueuePostCustom(t_event);
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doLoadingError(JNIEnv *env, jobject object, jstring url, jstring error) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_BrowserControl_doLoadingError(JNIEnv *env, jobject object, jstring url, jstring error)
{
    OXTCustomEvent *t_event;
    OXTAndroidControl *t_control = nil;
    OXTAutoMallocPointer<char> t_url;
    OXTAutoMallocPointer<char> t_error;
    
    if (OXTAndroidControl::FindByView(object, t_control) &&
        OXTJavaStringToNative(env, url, &t_url) &&
        OXTJavaStringToNative(env, error, &t_error))
    {
        t_event = new (nothrow) OXTAndroidBrowserLoadFailedEvent((OXTAndroidBrowserControl*)t_control, std::move(t_url), std::move(t_error));
        OXTEventQueuePostCustom(t_event);
    }
}

////////////////////////////////////////////////////////////////////////////////

jobject OXTAndroidBrowserControl::CreateView(void)
{
    jobject t_view = nil;
    OXTAndroidEngineRemoteCall("createBrowserControl", "o", &t_view);
    return t_view;
}

void OXTAndroidBrowserControl::DeleteView(jobject p_view)
{
    JNIEnv *env;
    env = OXTJavaGetThreadEnv();
    
    env->DeleteGlobalRef(p_view);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTNativeBrowserControlCreate(OXTNativeControl *&r_control)
{
    r_control = new (nothrow) OXTAndroidBrowserControl();
    return r_control != nil;
}

////////////////////////////////////////////////////////////////////////////////
