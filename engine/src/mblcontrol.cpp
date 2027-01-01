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
#include "hooks.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"
#include "exec.h"

#include "mblcontrol.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTNativeControl::kProperties[] =
{
    DEFINE_RW_CTRL_PROPERTY(P_NAME, OptionalString, OXTNativeControl, Name)
    DEFINE_RO_CTRL_PROPERTY(P_ID, UInt32, OXTNativeControl, Id)
};

OXTObjectPropertyTable OXTNativeControl::kPropertyTable =
{
	nil,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

OXTNativeControlActionInfo OXTNativeControl::kActions[] =
{
};

OXTNativeControlActionTable OXTNativeControl::kActionTable =
{
/*
	&OXTNativeControl::kActionTable,
	sizeof(kActions) / sizeof(kActions[0]),
	&kActions[0],
 */
    nil,
    0,
    nil,
};

////////////////////////////////////////////////////////////////////////////////

static OXTNativeControl *s_native_controls = nil;
static uint32_t s_last_native_control_id = 0;

static OXTNativeControl *s_native_control_target = nil;

// MM-2012-02-22: Added module initialisation and clean up so static variables are managed correctly on Android
void OXTNativeControlInitialize(void)
{
    s_native_controls = nil;
    s_last_native_control_id = 0;
    s_native_control_target = nil;
}

void OXTNativeControlFinalize(void)
{
    OXTNativeControl::Finalize();
    s_native_controls = nil;
    s_last_native_control_id = 0;
    s_native_control_target = nil;
}

////////////////////////////////////////////////////////////////////////////////


OXTNativeControl::OXTNativeControl(void) :
  m_deleted(false),
  m_next(nil),
  m_references(1),
  m_id(++s_last_native_control_id),
  m_name(OXTValueRetain(kOXTEmptyString)),
  m_object(nil)
{
}

OXTNativeControl::~OXTNativeControl(void)
{
	if (!OXTStringIsEmpty(m_name))
	{
		OXTValueRelease(m_name);
	}
    
	if (s_native_controls == this)
		s_native_controls = m_next;
	else
		for(OXTNativeControl *t_previous = s_native_controls; t_previous != nil; t_previous = t_previous -> m_next)
			if (t_previous -> m_next == this)
			{
				t_previous -> m_next = m_next;
				break;
			}
}

void OXTNativeControl::Retain(void)
{
	m_references += 1;
}

void OXTNativeControl::Release(void)
{
	m_references -= 1;
	if (m_references == 0)
    {
        // IM 2012-01-27
        // need to move Delete() call here as virtual functions cannot be called from the destructor
        // (nor should they be called from non-virtual functions called by the destructor)
        Delete();
		delete this;
    }
}

uint32_t OXTNativeControl::GetId(void)
{
	return m_id;
}

void OXTNativeControl::GetName(OXTStringRef &r_name)
{
        r_name = OXTValueRetain(m_name);
}

OXTObject *OXTNativeControl::GetOwner(void)
{
	return m_object.IsValid() ? m_object.Get() : nil;
}

void OXTNativeControl::SetOwner(OXTObject *p_owner)
{
	m_object = p_owner->GetHandle();
}

bool OXTNativeControl::SetName(OXTStringRef p_name)
{
	if (!OXTStringIsEmpty(m_name))
	{
		OXTValueRelease(m_name);
		m_name = OXTValueRetain(kOXTEmptyString);
	}
	
	if (p_name != nil)
		OXTValueAssign(m_name, p_name);
	
	return true;
}

OXTNativeControl *OXTNativeControl::ChangeTarget(OXTNativeControl *p_new_target)
{
	OXTNativeControl *t_last_target;
	t_last_target = s_native_control_target;
	s_native_control_target = p_new_target;
	return t_last_target;
}

OXTNativeControl *OXTNativeControl::CurrentTarget(void)
{
	return s_native_control_target;
}

////////////////////////////////////////////////////////////////////////////////

static const struct {const char *name; OXTNativeControlType type;} s_native_control_types[] =
{
	{"browser", kOXTNativeControlTypeBrowser},
	{"scroller", kOXTNativeControlTypeScroller},
	{"player", kOXTNativeControlTypePlayer},
	{"input", kOXTNativeControlTypeInput},
	{"multiline", kOXTNativeControlTypeMultiLineInput},
	{nil, kOXTNativeControlTypeUnknown}
};

static const struct {const char *name; Properties property;} s_native_control_properties[] =
{
	{"id", P_ID},
	{"name", P_NAME},
	
	{"rect", P_RECTANGLE},
	{"rectangle", P_RECTANGLE},
	{"visible", P_VISIBLE},
	{"opaque", P_OPAQUE},
	{"alpha", P_ALPHA},
	{"backgroundColor", P_BACKGROUND_COLOR},
    // PM-2014-12-08: [[ Bug 13659 ]] New property of iOS native controls to allow them interact with Voice Over
    {"ignoreVoiceOverSensitivity", P_IGNORE_VOICE_OVER_SENSITIVITY},
	
	{"dataDetectorTypes", P_DATA_DETECTOR_TYPES},
	
	{"url", P_URL},
	{"canadvance", P_CAN_ADVANCE},
	{"canretreat", P_CAN_RETREAT},
	{"autofit", P_AUTO_FIT},
	{"delayrequests", P_DELAY_REQUESTS},
	{"allowsInlineMediaPlayback", P_ALLOWS_INLINE_MEDIA_PLAYBACK},
	{"mediaPlaybackRequiresUserAction", P_MEDIA_PLAYBACK_REQUIRES_USER_ACTION},
	
	{"contentrect", P_CONTENT_RECT},
	{"contentrectangle", P_CONTENT_RECT},
	{"canbounce", P_CAN_BOUNCE},
	{"vscroll", P_VSCROLL},
	{"hscroll", P_HSCROLL},
	{"canscrolltotop", P_CAN_SCROLL_TO_TOP},
	{"cancanceltouches", P_CAN_CANCEL_TOUCHES},
	{"delaytouches", P_DELAY_TOUCHES},
	{"decelerationrate", P_DECELERATION_RATE},
	{"indicatorstyle", P_INDICATOR_STYLE},
	{"indicatorinsets", P_INDICATOR_INSETS},
	{"pagingenabled", P_PAGING_ENABLED},
	{"scrollingenabled", P_SCROLLING_ENABLED},
	{"hIndicator", P_SHOW_HORIZONTAL_INDICATOR},
	{"vIndicator", P_SHOW_VERTICAL_INDICATOR},
	{"lockdirection", P_LOCK_DIRECTION},
	{"tracking", P_TRACKING},
	{"dragging", P_DRAGGING},
	{"decelerating", P_DECELERATING},
	
	{"filename", P_CONTENT},
	{"naturalsize", P_NATURAL_SIZE},
	{"fullscreen", P_FULLSCREEN},
	{"preserveaspect", P_PRESERVE_ASPECT},
	{"showcontroller", P_SHOW_CONTROLLER},
	{"duration", P_DURATION},
	{"playableduration", P_PLAYABLE_DURATION},
	{"starttime", P_START_TIME},
	{"endtime", P_END_TIME},
	{"currenttime", P_CURRENT_TIME},
	{"autoplay", P_SHOULD_AUTOPLAY},
	{"looping", P_LOOPING},
	
    {"playbackstate", P_PLAYBACK_STATE},
    
    // MM-2013-02-21: [[ Bug 10632 ]] Added playRate property for native player.
    {"playrate", P_PLAY_RATE},
    
	{"loadstate", P_LOAD_STATE},
    {"useapplicationaudiosession", P_USE_APPLICATION_AUDIO_SESSION},
    // PM-2015-07-09: [[ Bug 9744 ]] Added readyForDisplay property for native player
    {"readyForDisplay", P_READY_FOR_DISPLAY},
	{"allowsairplay", P_ALLOWS_AIR_PLAY},
	
	{"enabled", P_ENABLED},
	
	{"text", P_TEXT},
	{"unicodetext", P_UNICODE_TEXT},
	{"textcolor", P_TEXT_COLOR},
	{"textalign", P_TEXT_ALIGN},
	{"fontname", P_FONT_NAME},
	{"fontsize", P_FONT_SIZE},
	{"editing", P_EDITING},
    
	{"minimumfontsize", P_MINIMUM_FONT_SIZE},
    {"maximumtextlength", P_MAXIMUM_TEXT_LENGTH},

	{"autoclear", P_AUTO_CLEAR},
	{"clearbuttonmode", P_CLEAR_BUTTON_MODE},
	{"borderstyle", P_BORDER_STYLE},
	{"verticaltextalign", P_VERTICAL_TEXT_ALIGN},
	
	{"editable", P_EDITABLE},
	{"selectedrange", P_SELECTED_RANGE},
	
	{"autocapitalizationtype", P_AUTO_CAPITALIZATION_TYPE},
	{"autocorrectiontype", P_AUTOCORRECTION_TYPE},
	{"managereturnkey", P_MANAGE_RETURN_KEY},
	{"keyboardtype", P_KEYBOARD_TYPE},
	{"keyboardstyle", P_KEYBOARD_STYLE},
	{"returnkeytype", P_RETURN_KEY_TYPE},
	{"contenttype", P_CONTENT_TYPE},
	
    {"multiline", P_MULTI_LINE},
    
	{nil, P_UNDEFINED}
};

static const struct {const char *name; OXTNativeControlAction action;} s_native_control_actions[] =
{
	{"advance", kOXTNativeControlActionAdvance},
	{"retreat", kOXTNativeControlActionRetreat},
	{"reload", kOXTNativeControlActionReload},
	{"stop", kOXTNativeControlActionStop},
	{"execute", kOXTNativeControlActionExecute},
	{"load", kOXTNativeControlActionLoad},
	
	{"flashscrollindicators", kOXTNativeControlActionFlashScrollIndicators},
	
	{"play", kOXTNativeControlActionPlay},
	{"pause", kOXTNativeControlActionPause},
	{"prepare", kOXTNativeControlActionPrepareToPlay},
	{"begin seeking backward", kOXTNativeControlActionBeginSeekingBackward},
	{"begin seeking forward", kOXTNativeControlActionBeginSeekingForward},
	{"end seeking", kOXTNativeControlActionEndSeeking},
	{"snapshot", kOXTNativeControlActionSnapshot},
	{"snapshot exactly", kOXTNativeControlActionSnapshotExactly},
	
	{"focus", kOXTNativeControlActionFocus},
	
	{"scrollrangetovisible", kOXTNativeControlActionScrollRangeToVisible},
	
	{nil, kOXTNativeControlActionUnknown}
};

bool OXTNativeControl::LookupProperty(OXTStringRef p_property, Properties& r_prop)
{
	for(uint32_t i = 0; s_native_control_properties[i] . name != nil; i++)
		if (OXTStringIsEqualToCString(p_property, s_native_control_properties[i] . name, kOXTCompareCaseless))
		{
			r_prop = s_native_control_properties[i] . property;
			return true;
		}
    
	return false;
}

bool OXTNativeControl::LookupAction(OXTStringRef p_action, OXTNativeControlAction& r_action)
{
	for(uint32_t i = 0; s_native_control_actions[i] . name != nil; i++)
		if (OXTStringIsEqualToCString(p_action, s_native_control_actions[i] . name, kOXTCompareCaseless))
		{
			r_action = s_native_control_actions[i] . action;
			return true;
		}
	return false;
}

bool OXTNativeControl::LookupType(OXTStringRef p_type, OXTNativeControlType& r_type)
{
	for(uint32_t i = 0; s_native_control_types[i] . name != nil; i++)
		if (OXTStringIsEqualToCString(p_type, s_native_control_types[i] . name, kOXTCompareCaseless))
		{
			r_type = s_native_control_types[i] . type;
			return true;
		}
	return false;
}

bool OXTNativeControl::FindByNameOrId(OXTStringRef p_name, OXTNativeControl*& r_control)
{
	integer_t t_id;
	if (/* CTXT */ OXTStringToInteger(p_name, t_id))
		return FindById(t_id, r_control);
	
	for(OXTNativeControl *t_control = s_native_controls; t_control != nil; t_control = t_control -> m_next)
    {
        OXTAutoStringRef t_name;
        t_control -> GetName(&t_name);
		if (!t_control -> m_deleted && !OXTStringIsEmpty(*t_name) && OXTStringIsEqualTo(p_name, *t_name, kOXTCompareCaseless))
		{
			r_control = t_control;
			return true;
		}
    }
	
	return false;
}

bool OXTNativeControl::FindById(uint32_t p_id, OXTNativeControl*& r_control)
{
	for(OXTNativeControl *t_control = s_native_controls; t_control != nil; t_control = t_control -> m_next)
		if (!t_control -> m_deleted && t_control -> GetId() == p_id)
		{
			r_control = t_control;
			return true;
		}
	
	return false;
}

void OXTNativeControl::Finalize(void)
{
    for(OXTNativeControl *t_control = s_native_controls; t_control != nil;)
    {
        OXTNativeControl *t_next_control;
        t_next_control = t_control->m_next;
        delete t_control;
        t_control = t_next_control;
    }    
}

////////////////////////////////////////////////////////////////////////////////

bool OXTNativeControl::List(OXTNativeControlListCallback p_callback, void *p_context)
{
	// MERG-2013-06-10: [[ Bug 10945 ]] Make sure we only list controls that haven't
	//   been deleted.
	for(OXTNativeControl *t_control = s_native_controls; t_control != nil; t_control = t_control -> m_next)
		if (!t_control -> m_deleted)
            if (!p_callback(p_context, t_control))
                return false;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

extern bool OXTNativeBrowserControlCreate(OXTNativeControl*& r_control);
extern bool OXTNativeScrollerControlCreate(OXTNativeControl *&r_control);
extern bool OXTNativePlayerControlCreate(OXTNativeControl *&r_control);
extern bool OXTNativeInputControlCreate(OXTNativeControl *&r_control);
extern bool OXTNativeMultiLineInputControlCreate(OXTNativeControl *&r_control);

bool OXTNativeControlCreate(OXTNativeControlType p_type, OXTNativeControl*& r_control)
{
    bool t_success = true;
    OXTNativeControl *t_control = nil;
    switch(p_type)
    {
        case kOXTNativeControlTypeBrowser:
            t_success = OXTNativeBrowserControlCreate(t_control);
            break;
        case kOXTNativeControlTypeScroller:
            t_success = OXTNativeScrollerControlCreate(t_control);
            break;
        case kOXTNativeControlTypePlayer:
            t_success = OXTNativePlayerControlCreate(t_control);
            break;
        case kOXTNativeControlTypeInput:
            t_success = OXTNativeInputControlCreate(t_control);
            break;
        case kOXTNativeControlTypeMultiLineInput:
            t_success = OXTNativeMultiLineInputControlCreate(t_control);
            break;
            
        default:
            t_success = false;
            break;
    }
    
    if (!t_success)
        return false;
    
    r_control = t_control;
    return true;
}

bool OXTNativeControl::CreateWithType(OXTNativeControlType p_type, OXTNativeControl*& r_control)
{
    bool t_success = true;
    OXTNativeControl *t_control = nil;
    
    if (t_success)
        t_success = OXTCreateNativeControl(p_type, (void*&)t_control);
    
    if (t_success)
        t_success = t_control->Create();
    
    if (t_success)
    {
        t_control->m_next = s_native_controls;
        s_native_controls = t_control;
        
        r_control = t_control;
    }
    else if (t_control != nil)
        t_control->Release();
    
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

void OXTNativeControl::GetId(OXTExecContext& ctxt, uinteger_t& r_id)
{
    r_id = m_id;
}

void OXTNativeControl::GetName(OXTExecContext& ctxt, OXTStringRef& r_name)
{
    if (!OXTStringIsEmpty(m_name))
        r_name = OXTValueRetain(m_name);
      
    return;  
}

void OXTNativeControl::SetName(OXTExecContext& ctxt, OXTStringRef p_name)
{
    if (!OXTStringIsEmpty(m_name))
	{
		OXTValueRelease(m_name);
		m_name = OXTValueRetain(kOXTEmptyString);
	}
	
	if (p_name != nil)
		m_name = OXTValueRetain(p_name);

    return;
}

////////////////////////////////////////////////////////////////////////////////

// MM-2013-11-26: [[ Bug 11485 ]] Added functions for converting between user and device space.

OXTGRectangle OXTNativeControlUserRectToDeviceRect(const OXTGRectangle &p_user_rect)
{
    OXTGAffineTransform t_transform;
    t_transform = OXTNativeControlUserToDeviceTransform();
    return OXTGRectangleApplyAffineTransform(p_user_rect, t_transform);
}

OXTGRectangle OXTNativeControlUserRectFromDeviceRect(const OXTGRectangle &p_device_rect)
{
    OXTGAffineTransform t_transform;
    t_transform = OXTNativeControlUserFromDeviceTransform();
    return OXTGRectangleApplyAffineTransform(p_device_rect, t_transform);
}

OXTGPoint OXTNativeControlUserPointToDevicePoint(const OXTGPoint &p_user_point)
{
    OXTGAffineTransform t_transform;
    t_transform = OXTNativeControlUserToDeviceTransform();
    return OXTGPointApplyAffineTransform(p_user_point, t_transform);
}

OXTGPoint OXTNativeControlUserPointFromDevicePoint(const OXTGPoint &p_device_point)
{
    OXTGAffineTransform t_transform;
    t_transform = OXTNativeControlUserFromDeviceTransform();
    return OXTGPointApplyAffineTransform(p_device_point, t_transform);
}

int32_t OXTNativeControlUserXLocToDeviceXLoc(int32_t p_user_x_loc)
{
    OXTGPoint t_loc;
    t_loc = OXTNativeControlUserPointToDevicePoint(OXTGPointMake((OXTGFloat) p_user_x_loc, 0.0f));
    return (int32_t) t_loc . x;
}

int32_t OXTNativeControlUserXLocFromDeviceXLoc(int32_t p_device_x_loc)
{
    OXTGPoint t_loc;
    t_loc = OXTNativeControlUserPointFromDevicePoint(OXTGPointMake((OXTGFloat) p_device_x_loc, 0.0f));
    return (int32_t) t_loc . x;
}

int32_t OXTNativeControlUserYLocToDeviceYLoc(int32_t p_user_y_loc)
{
    OXTGPoint t_loc;
    t_loc = OXTNativeControlUserPointToDevicePoint(OXTGPointMake(0.0f, (OXTGFloat) p_user_y_loc));
    return (int32_t) t_loc . y;
}

int32_t OXTNativeControlUserYLocFromDeviceYLoc(int32_t p_device_y_loc)
{
    OXTGPoint t_loc;
    t_loc = OXTNativeControlUserPointFromDevicePoint(OXTGPointMake(0.0f, (OXTGFloat) p_device_y_loc));
    return (int32_t) t_loc . y;
}

////////////////////////////////////////////////////////////////////////////////
