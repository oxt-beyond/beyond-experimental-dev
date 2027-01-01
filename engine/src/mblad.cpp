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
#include "stack.h"
#include "image.h"
#include "param.h"
#include "card.h"

#include "oxterror.h"

#include "printer.h"
#include "globals.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"

#include "mblad.h"
#include "mblnames.h"
#include "currentstacks.h"

////////////////////////////////////////////////////////////////////////////////

//bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);
void OXTSystemInneractiveAdInit();

////////////////////////////////////////////////////////////////////////////////

static OXTAd *s_ads = nil;
static uint32_t s_last_ad_id = 0;

static OXTStringRef s_inneractive_ad_key;

void OXTAdInitialize(void)
{
    s_ads = nil;
    s_last_ad_id = 0;
    s_inneractive_ad_key  = OXTValueRetain(kOXTEmptyString);
	
	OXTSystemInneractiveAdInit();
}

void OXTAdFinalize(void)
{
    OXTValueRelease(s_inneractive_ad_key);
    OXTAd::Finalize();
    s_ads = nil;
    s_last_ad_id = 0;  
}

////////////////////////////////////////////////////////////////////////////////

OXTAdType OXTAdTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "banner", kOXTCompareCaseless))
        return kOXTAdTypeBanner;
    else if (OXTStringIsEqualToCString(p_string, "text", kOXTCompareCaseless))
        return kOXTAdTypeText;
    else if (OXTStringIsEqualToCString(p_string, "full screen", kOXTCompareCaseless))
        return kOXTAdTypeFullscreen;    
    return kOXTAdTypeUnknown;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAdInneractiveKeyIsNil(void)
{
    return s_inneractive_ad_key == nil || OXTStringIsEmpty(s_inneractive_ad_key);
}

bool OXTAdSetInneractiveKey(OXTStringRef p_new_key)
{
    if (p_new_key != nil)
        OXTValueRelease(s_inneractive_ad_key);
    
    return OXTStringCopy(p_new_key, s_inneractive_ad_key);
}

////////////////////////////////////////////////////////////////////////////////

OXTAd* OXTAdGetStaticAdsPtr()
{
    return s_ads;
}

void OXTAdSetStaticAdsPtr(OXTAd* p_ads_ptr)
{
    s_ads = p_ads_ptr;
}

////////////////////////////////////////////////////////////////////////////////

class OXTAdEvent: public OXTCustomEvent
{
public:
	OXTAdEvent(OXTAd *p_target, OXTAdEventType p_event)
	{
		m_target = p_target;
        if (m_target != nil)
		m_target -> Retain();
		m_event = p_event;
	}
	
	void Destroy(void)
	{
        if (m_target != nil)
		m_target -> Release();
		delete this;
	}
	
	void Dispatch(void)
	{
        if (m_target == nil)
        {
            switch(m_event)
            {
                case kOXTAdEventTypeReceive:
                    OXTDefaultStackGet()->getcurcard()->message_with_valueref_args(OXTM_ad_loaded, kOXTFalse);
                    break;
                case kOXTAdEventTypeReceiveDefault:
                    OXTDefaultStackGet()->getcurcard()->message_with_valueref_args(OXTM_ad_loaded, kOXTTrue);
                    break;
                case kOXTAdEventTypeReceiveFailed:
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_ad_load_failed);
                    break;
                case kOXTAdEventTypeClick:
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_ad_clicked);
                    break;
                case kOXTAdEventTypeResizeStart:
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_ad_resize_start);
                    break;
                case kOXTAdEventTypeResizeEnd:
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_ad_resize_end);
                    break;
                case kOXTAdEventTypeExpandStart:
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_ad_expand_start);
                    break;
                case kOXTAdEventTypeExpandEnd:
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_ad_expand_end);
                    break;
            }
        }
        else
        {
        OXTObjectHandle t_object = m_target->GetOwner();
        if (t_object.IsValid())
        {
            switch(m_event)
            {
                case kOXTAdEventTypeReceive:
                    t_object->message_with_valueref_args(OXTM_ad_loaded, m_target->GetName(), kOXTFalse);
                    break;
                case kOXTAdEventTypeReceiveDefault:
                    t_object->message_with_valueref_args(OXTM_ad_loaded, m_target->GetName(), kOXTTrue);
                    break;
                case kOXTAdEventTypeReceiveFailed:
                    t_object->message_with_valueref_args(OXTM_ad_load_failed, m_target->GetName());
                    break;
                case kOXTAdEventTypeClick:
                    t_object->message_with_valueref_args(OXTM_ad_clicked, m_target->GetName());
                    break;
                default:
                    break;
            }
        }
	}
	}
	
private:
    OXTAd *m_target;
    OXTAdEventType m_event;
};

////////////////////////////////////////////////////////////////////////////////

OXTAd::OXTAd(void) :
  m_next(nil),
  m_references(1),
  m_id(++s_last_ad_id),
  m_name(OXTValueRetain(kOXTEmptyString)),
  m_object(nil)
{
}

OXTAd::~OXTAd(void)
{
	OXTValueRelease(m_name);
    
	if (s_ads == this)
		s_ads = m_next;
	else
		for(OXTAd *t_previous = s_ads; t_previous != nil; t_previous = t_previous -> m_next)
			if (t_previous -> m_next == this)
			{
				t_previous -> m_next = m_next;
				break;
			}
}

void OXTAd::Retain(void)
{
	m_references += 1;
}

void OXTAd::Release(void)
{
	m_references -= 1;
	if (m_references == 0)
    {
        Delete();
		delete this;
    }
}

uint32_t OXTAd::GetId(void)
{
	return m_id;
}

OXTStringRef OXTAd::GetName()
{
	return m_name;
}

OXTObjectHandle OXTAd::GetOwner(void)
{
	return m_object;
}

void OXTAd::SetOwner(OXTObjectHandle p_owner)
{
	m_object = p_owner;
}

bool OXTAd::SetName(OXTStringRef p_name)
{
	OXTValueAssign(m_name, p_name);
	return true;
}

OXTAd *OXTAd::GetFirst()
{
    return s_ads;
}

bool OXTAd::FindByNameOrId(OXTStringRef p_name, OXTAd *&r_ad)
{
	integer_t t_id;
    if (OXTStringToInteger(p_name, t_id))
		return FindById(t_id, r_ad);
	
	for(OXTAd *t_ad = s_ads; t_ad != nil; t_ad = t_ad -> m_next)
		if (OXTStringIsEqualTo(p_name, t_ad->GetName(), kOXTStringOptionCompareCaseless))
		{
			r_ad = t_ad;
			return true;
		}
	
	return false;
}

bool OXTAd::FindById(uint32_t p_id, OXTAd *&r_ad)
{
	for(OXTAd *t_ad = s_ads; t_ad != nil; t_ad = t_ad -> m_next)
		if (t_ad -> GetId() == p_id)
		{
			r_ad = t_ad;
			return true;
		}
	
	return false;
}

OXTAd *OXTAd::GetNext()
{
    return m_next;
}

void OXTAd::SetNext(OXTAd *p_next)
{
    m_next = p_next;
}

void OXTAd::Finalize(void)
{
    for(OXTAd *t_ad = s_ads; t_ad != nil;)
    {
        OXTAd *t_next_ad;
        t_next_ad = t_ad->m_next;
        delete t_ad;
        t_ad = t_next_ad;
    }
}

////////////////////////////////////////////////////////////////////////////////
