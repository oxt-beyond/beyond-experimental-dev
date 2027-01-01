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
#include "oxtio.h"

#include "globals.h"
#include "currentstacks.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "param.h"
#include "exec.h"

#include "eventqueue.h"

#include "mblsyntax.h"
#include "mblnotification.h"
#include "mblnames.h"

#include <stdarg.h>

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

static void OXTParameterDeleteList(OXTParameter *p_params)
{
	while (p_params != nil)
	{
		OXTParameter *t_param;
		t_param = p_params;
		p_params = p_params->getnext();
		delete t_param;
	}
}

class OXTNotificationEvent: public OXTCustomEvent
{
private:
    OXTNameRef m_message;
	OXTParameter *m_params;
	
public:
	OXTNotificationEvent (OXTNameRef p_message, OXTParameter *p_params)
	{
        m_message = OXTValueRetain(p_message);
		m_params = p_params;
	}
	
	~OXTNotificationEvent()
	{
		OXTValueRelease(m_message);
		OXTParameterDeleteList(m_params);
	}
	
	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
		OXTDefaultStackGet() -> getcurcard() -> message(m_message, m_params);
	}
};

bool OXTNotificationPostCustom(OXTNameRef p_name, uint32_t p_param_count, ...)
{
	bool t_success;
	t_success = true;
	
	OXTParameter *t_param_list;
	t_param_list = nil;
	
	OXTParameter *t_param;
	t_param = nil;
	
	va_list t_args;
	va_start(t_args, p_param_count);
	
	for (uint32_t i = 0; t_success && i < p_param_count; i++)
	{
		OXTValueRef t_value;
		t_value = va_arg(t_args, OXTValueRef);
		
		OXTParameter *t_new_param;
		t_new_param = new (nothrow) OXTParameter();
		t_success = t_new_param != nil;
		
		if (t_success)
		{
			t_new_param->setvalueref_argument(t_value);
			if (t_param != nil)
				t_param->setnext(t_new_param);
			t_param = t_new_param;
			
			if (t_param_list == nil)
				t_param_list = t_param;
		}
	}
	
	va_end(t_args);
	
	OXTNotificationEvent *t_event;
	t_event = nil;
	
	if (t_success)
	{
		t_event = new (nothrow) OXTNotificationEvent(p_name, t_param_list);
		t_success = t_event != nil;
	}
	
	if (t_success)
		t_success = OXTEventQueuePostCustom(t_event);

	if (!t_success)
	{
		if (t_event != nil)
			delete t_event;
		else
			OXTParameterDeleteList(t_param_list);
	}
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// What the system tells the app becomes a message. A message is small, so there is memory for it.

void OXTNotificationPostLocalNotificationEvent(OXTStringRef p_payload)
{
	OXTMust(OXTNotificationPostCustom(OXTM_local_notification_received, 1, p_payload));
}

void OXTNotificationPostPushNotificationEvent(OXTStringRef p_payload)
{
	OXTMust(OXTNotificationPostCustom(OXTM_push_notification_received, 1, p_payload));
}

void OXTNotificationPostPushRegistered (OXTStringRef p_registration_text)
{
	OXTMust(OXTNotificationPostCustom(OXTM_push_notification_registered, 1, p_registration_text));
}

void OXTNotificationPostPushRegistrationError (OXTStringRef p_error_text)
{
	OXTMust(OXTNotificationPostCustom(OXTM_push_notification_registration_error, 1, p_error_text));
}

void OXTNotificationPostUrlWakeUp (OXTStringRef p_url_wake_up_text)
{
	OXTMust(OXTNotificationPostCustom(OXTM_url_wake_up, 1, p_url_wake_up_text));
}

void OXTNotificationPostLaunchDataChanged()
{
	OXTMust(OXTNotificationPostCustom(OXTM_launch_data_changed, 0));
}

void OXTNotificationPostSystemAppearanceChanged()
{
	OXTMust(OXTNotificationPostCustom(OXTM_system_appearance_changed, 0));
}

////////////////////////////////////////////////////////////////////////////////
