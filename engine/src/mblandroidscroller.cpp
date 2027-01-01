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

#include "resolution.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);

////////////////////////////////////////////////////////////////////////////////

class OXTAndroidScrollerControl: public OXTAndroidControl
{
protected:
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    static OXTNativeControlActionInfo kActions[];
	static OXTNativeControlActionTable kActionTable;
    
public:
    OXTAndroidScrollerControl(void);
    
	virtual OXTNativeControlType GetType(void);
    
    virtual const OXTNativeControlActionTable *getactiontable(void) const { return &kActionTable; }
    virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }

    void SetContentRect(OXTExecContext& ctxt, integer_t p_rect[4]);
    void GetContentRect(OXTExecContext& ctxt, integer_t r_rect[4]);
  
    void SetHScroll(OXTExecContext& ctxt, integer_t p_scroll);
    void GetHScroll(OXTExecContext& ctxt, integer_t& r_scroll);
    void SetVScroll(OXTExecContext& ctxt, integer_t p_scroll);
    void GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll);
    void SetScrollingEnabled(OXTExecContext& ctxt, bool p_value);
    void GetScrollingEnabled(OXTExecContext& ctxt, bool& r_value);
    void SetShowHorizontalIndicator(OXTExecContext& ctxt, bool p_value);
    void GetShowHorizontalIndicator(OXTExecContext& ctxt, bool& r_value);
    void SetShowVerticalIndicator(OXTExecContext& ctxt, bool p_value);
    void GetShowVerticalIndicator(OXTExecContext& ctxt, bool& r_value);
    
    void GetTracking(OXTExecContext& ctxt, bool& r_value);
    void GetDragging(OXTExecContext& ctxt, bool& r_value);
    
    void HandleScrollEvent(void);
    void HandleEvent(OXTNameRef p_message);
    
    bool CanPostScrollEvent(void) { return m_post_scroll_event; }
    void SetCanPostScrollEvent(bool p_post) { m_post_scroll_event = p_post; }
    
protected:
    virtual ~OXTAndroidScrollerControl(void);
    virtual jobject CreateView(void);
    virtual void DeleteView(jobject view);
    
private:
    OXTRectangle32 m_content_rect;
    bool m_post_scroll_event;
};

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTAndroidScrollerControl::kProperties[] =
{
    DEFINE_RW_CTRL_PROPERTY(P_CONTENT_RECT, Int32X4, OXTAndroidScrollerControl, ContentRect)
    DEFINE_RW_CTRL_PROPERTY(P_HSCROLL, Int32, OXTAndroidScrollerControl, HScroll)
    DEFINE_RW_CTRL_PROPERTY(P_VSCROLL, Int32, OXTAndroidScrollerControl, VScroll)
    DEFINE_RW_CTRL_PROPERTY(P_SCROLLING_ENABLED, Bool, OXTAndroidScrollerControl, ScrollingEnabled)
    DEFINE_RW_CTRL_PROPERTY(P_SHOW_HORIZONTAL_INDICATOR, Bool, OXTAndroidScrollerControl, ShowHorizontalIndicator)
    DEFINE_RW_CTRL_PROPERTY(P_SHOW_VERTICAL_INDICATOR, Bool, OXTAndroidScrollerControl, ShowVerticalIndicator)
    DEFINE_RO_CTRL_PROPERTY(P_TRACKING, Bool, OXTAndroidScrollerControl, Tracking)
    DEFINE_RO_CTRL_PROPERTY(P_DRAGGING, Bool, OXTAndroidScrollerControl, Dragging)
};

OXTObjectPropertyTable OXTAndroidScrollerControl::kPropertyTable =
{
	&OXTAndroidControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

OXTNativeControlActionInfo OXTAndroidScrollerControl::kActions[] =
{
};

OXTNativeControlActionTable OXTAndroidScrollerControl::kActionTable =
{
    &OXTAndroidControl::kActionTable,
    0,
    nil,
};

////////////////////////////////////////////////////////////////////////////////

OXTAndroidScrollerControl::OXTAndroidScrollerControl(void)
{
    m_content_rect.width = m_content_rect.height = m_content_rect.x = m_content_rect.y = 0;
    m_post_scroll_event = true;
}

OXTAndroidScrollerControl::~OXTAndroidScrollerControl(void)
{
    
}

OXTNativeControlType OXTAndroidScrollerControl::GetType(void)
{
    return kOXTNativeControlTypeScroller;
}

////////////////////////////////////////////////////////////////////////////////

// SN-2014-11-27: [[ Bug 14046 ]] Add declarations for the OXTScrollView* functions
bool OXTScrollViewGetHScroll(jobject p_view, int32_t &r_hscroll);
bool OXTScrollViewGetVScroll(jobject p_view, int32_t &r_vscroll);
bool OXTScrollViewSetHScroll(jobject p_view, int32_t p_hscroll);
bool OXTScrollViewSetVScroll(jobject p_view, int32_t p_vscroll);

void OXTAndroidScrollerControl::SetContentRect(OXTExecContext& ctxt, integer_t p_rect[4])
{
    jobject t_view;
    t_view = GetView();
	
    // SN-2014-11-27: [[ Bug 14046 ]] m_content_rect stores user-pixel values
    m_content_rect . x = p_rect[0];
    m_content_rect . y = p_rect[1];
    m_content_rect . width = p_rect[2] - p_rect[0];
    m_content_rect . height = p_rect[3] - p_rect[1];
    
	// PM-2016-01-14: [[Bug 16705]] Pass the correct width and height
    if (t_view != nil)
	{
		// SN-2014-11-27: [[ Bug 14046 ]] Apply the fix for the bug 11485.
		OXTGRectangle t_rect;
		t_rect = OXTNativeControlUserRectToDeviceRect(OXTGRectangleMake(p_rect[0], p_rect[1], p_rect[2], p_rect[3]));
        OXTAndroidObjectRemoteCall(t_view, "setContentSize", "vii", nil, (integer_t)(t_rect.size.width), (integer_t)(t_rect.size.height));
	}
}

void OXTAndroidScrollerControl::GetContentRect(OXTExecContext& ctxt, integer_t r_rect[4])
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        // SN-2014-11-27: [[ Bug 14046 ]] m_content_rect stores user-pixel values
        r_rect[0] = m_content_rect . x;
        r_rect[1] = m_content_rect . y;
        r_rect[2] = m_content_rect . x + m_content_rect . width;
        r_rect[3] = m_content_rect . y + m_content_rect . height;
    }
}

void OXTAndroidScrollerControl::SetHScroll(OXTExecContext& ctxt, integer_t p_scroll)
{
    jobject t_view;
    t_view = GetView();
    
    // SN-2014-11-27: [[ Bug 14046 ]] Apply the fix for the bug 11485.
    if (t_view)
        OXTScrollViewSetHScroll(t_view, p_scroll);
}

void OXTAndroidScrollerControl::GetHScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
    jobject t_view;
    t_view = GetView();
    
    // SN-2014-11-27: [[ Bug 14046 ]] Apply the fix for the bug 11485.
    if (t_view)
        OXTScrollViewGetHScroll(t_view, r_scroll);
    else
        r_scroll = 0;
}

void OXTAndroidScrollerControl::SetVScroll(OXTExecContext& ctxt, integer_t p_scroll)
{
    jobject t_view;
    t_view = GetView();
    
    // SN-2014-11-27: [[ Bug 14046 ]] Apply the fix for the bug 11485.
    if (t_view)
        OXTScrollViewSetVScroll(t_view, p_scroll);
}

void OXTAndroidScrollerControl::GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
    jobject t_view;
    t_view = GetView();
    
    // SN-2014-11-27: [[ Bug 14046 ]] Apply the fix for the bug 11485.
    if (t_view)
        OXTScrollViewGetVScroll(t_view, r_scroll);
    else
        r_scroll = 0;
}

void OXTAndroidScrollerControl::SetScrollingEnabled(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "setScrollingEnabled", "vb", nil, p_value);
}

void OXTAndroidScrollerControl::GetScrollingEnabled(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "getScrollingEnabled", "b", &r_value);
}

void OXTAndroidScrollerControl::SetShowHorizontalIndicator(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "setHorizontalIndicator", "vb", nil, p_value);
}

void OXTAndroidScrollerControl::GetShowHorizontalIndicator(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "getHorizontalIndicator", "b", &r_value);
    else
        r_value = false;
}

void OXTAndroidScrollerControl::SetShowVerticalIndicator(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "setVerticalIndicator", "vb", nil, p_value);
}

void OXTAndroidScrollerControl::GetShowVerticalIndicator(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "getVerticalIndicator", "b", &r_value);
    else
        r_value = false;
}

void OXTAndroidScrollerControl::GetTracking(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "isTracking", "b", &r_value);
}

void OXTAndroidScrollerControl::GetDragging(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view)
        OXTAndroidObjectRemoteCall(t_view, "isDragging", "b", &r_value);
}

bool OXTScrollViewGetHScroll(jobject p_view, int32_t &r_hscroll)
{
    if (p_view == nil)
		return false;

    // MM-2013-11-26: [[ Bug 11485 ]] The native control stores the scroll in device pixels, but the user expects in user pixels, so convert.
    int32_t t_hscroll;
    OXTAndroidObjectRemoteCall(p_view, "getHScroll", "i", &t_hscroll);
    r_hscroll = OXTNativeControlUserXLocFromDeviceXLoc(t_hscroll);
	return true;
}

bool OXTScrollViewGetVScroll(jobject p_view, int32_t &r_vscroll)
{
    if (p_view == nil)
		return false;

    // MM-2013-11-26: [[ Bug 11485 ]] The native control stores the scroll in device pixels, but the user expects in user pixels, so convert.
    int32_t t_vscroll;
    OXTAndroidObjectRemoteCall(p_view, "getVScroll", "i", &t_vscroll);
    r_vscroll = OXTNativeControlUserYLocFromDeviceYLoc(t_vscroll);
	return true;
}

bool OXTScrollViewSetHScroll(jobject p_view, int32_t p_hscroll)
{
    if (p_view == nil)
        return false;
    
    // MM-2013-11-26: [[ Bug 11485 ]] The native control expects the scroll in device pixels, but the user expects in user pixels, so convert.
    int32_t t_hscroll;
    t_hscroll = OXTNativeControlUserXLocToDeviceXLoc(p_hscroll);
    OXTAndroidObjectRemoteCall(p_view, "setHScroll", "vi", nil, t_hscroll);
    return true;
}

bool OXTScrollViewSetVScroll(jobject p_view, int32_t p_vscroll)
{
    if (p_view == nil)
        return false;
    
    // MM-2013-11-26: [[ Bug 11485 ]] The native control expects the scroll in device pixels, but the user expects in user pixels, so convert.
    int32_t t_vscroll;
    t_vscroll = OXTNativeControlUserYLocToDeviceYLoc(p_vscroll);
    OXTAndroidObjectRemoteCall(p_view, "setVScroll", "vi", nil, t_vscroll);
    return true;
}

bool OXTScrollViewGetContentOffset(jobject p_view, int32_t &r_x, int32_t &r_y)
{
    return OXTScrollViewGetHScroll(p_view, r_x) && OXTScrollViewGetVScroll(p_view, r_y);
}

////////////////////////////////////////////////////////////////////////////////

class OXTNativeScrollerScrollEvent : public OXTCustomEvent
{
public:
	OXTNativeScrollerScrollEvent(OXTAndroidScrollerControl *p_target)
	{
		m_target = p_target;
		m_target->Retain();
	}
	
	void Destroy(void)
	{
		m_target->Release();
		delete this;
	}
	
	void Dispatch(void)
	{
		m_target->HandleScrollEvent();
	}
	
private:
	OXTAndroidScrollerControl *m_target;
};

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidScrollerControl::HandleScrollEvent(void)
{
	OXTObject *t_target;
	t_target = GetOwner();
	
	int32_t t_x, t_y;
    SetCanPostScrollEvent(true);
	if (t_target != nil && OXTScrollViewGetContentOffset(GetView(), t_x, t_y))
	{
		OXTNativeControl *t_old_target;
		t_old_target = ChangeTarget(this);
		// PM-2016-01-14: [[Bug 16705]] Pass the correct offset - relative to the contentRect
		t_target->message_with_args(OXTM_scroller_did_scroll, t_x, t_y);
		ChangeTarget(t_old_target);
	}
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_ScrollerControl_doScrollChanged(JNIEnv *env, jobject object, jint left, jint top) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_ScrollerControl_doScrollChanged(JNIEnv *env, jobject object, jint left, jint top)
{
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
    {
        OXTAndroidScrollerControl *t_scroller = (OXTAndroidScrollerControl*)t_control;
        if (t_scroller->CanPostScrollEvent())
        {
            t_scroller->SetCanPostScrollEvent(false);
            OXTCustomEvent *t_event;
            t_event = new (nothrow) OXTNativeScrollerScrollEvent(t_scroller);
            OXTEventQueuePostCustom(t_event);
        }
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_ScrollerControl_doScrollBeginDrag(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_ScrollerControl_doScrollBeginDrag(JNIEnv *env, jobject object)
{
    OXTLog("scrollViewBeginDrag");
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_scroller_begin_drag);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_ScrollerControl_doScrollEndDrag(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_ScrollerControl_doScrollEndDrag(JNIEnv *env, jobject object)
{
    OXTLog("scrollViewEndDrag");
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_scroller_end_drag);
}

////////////////////////////////////////////////////////////////////////////////

jobject OXTAndroidScrollerControl::CreateView(void)
{
    jobject t_view = nil;
    OXTAndroidEngineRemoteCall("createScrollerControl", "o", &t_view);
    return t_view;
}

void OXTAndroidScrollerControl::DeleteView(jobject p_view)
{
    JNIEnv *env;
    env = OXTJavaGetThreadEnv();
    
    env->DeleteGlobalRef(p_view);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTNativeScrollerControlCreate(OXTNativeControl *&r_control)
{
    r_control = new (nothrow) OXTAndroidScrollerControl();
    return r_control != nil;
}

////////////////////////////////////////////////////////////////////////////////
