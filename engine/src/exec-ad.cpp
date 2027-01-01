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

#include "oxterror.h"
#include "exec.h"
#include "eventqueue.h"
#include "stack.h"
#include "card.h"

#include "mblad.h"
#include "mblsyntax.h"


////////////////////////////////////////////////////////////////////////////////

static void OXTAdTopLeftParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTAdTopLeft& r_output)
{
    OXTAutoStringRefAsUTF8String t_input_utf8;
    /* UNCHECKED */ t_input_utf8 . Lock(p_input);
    if (sscanf(*t_input_utf8, "%u,%u", &r_output.x, &r_output.y))
        return;
    
    ctxt . Throw();
}

static void OXTAdTopLeftFormat(OXTExecContext& ctxt, const OXTAdTopLeft& p_input, OXTStringRef& r_output)
{
    if (OXTStringFormat(r_output, "%u,%u", p_input . x, p_input . y))
        return;
    
    ctxt . Throw();
}

static void OXTAdTopLeftFree(OXTExecContext& ctxt, OXTAdTopLeft& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTAdTopLeftTypeInfo =
{
	"Ad.TopLeft",
	sizeof(OXTAdTopLeft),
	(void *)OXTAdTopLeftParse,
	(void *)OXTAdTopLeftFormat,
	(void *)OXTAdTopLeftFree
};

////////////////////////////////////////////////////////////////////////////////

OXTExecCustomTypeInfo *kOXTAdTopLeftTypeInfo = &_kOXTAdTopLeftTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTAdExecRegisterWithInneractive(OXTExecContext& ctxt, OXTStringRef p_key)
{
    if (OXTAdSetInneractiveKey(p_key))
        return;
    
    ctxt.Throw();
}

void OXTAdExecCreateAd(OXTExecContext& ctxt, OXTStringRef p_name, OXTStringRef p_type, OXTAdTopLeft p_topleft, OXTArrayRef p_metadata)
{
    bool t_success;
    t_success = true;
    
    if (OXTAdInneractiveKeyIsNil())
    {
        ctxt.SetTheResultToStaticCString("not registered with ad service");
        t_success = false;;
    }
    
    OXTAd *t_ad;
    t_ad = nil;
    
    if (t_success)
        if (OXTAd::FindByNameOrId(p_name, t_ad))
        {
            ctxt.SetTheResultToStaticCString("ad already exists");            
            t_success = false;
        }
    
    if (t_success)
    {
        uint32_t t_timeout;
        OXTAdType t_type;
        t_type = OXTAdTypeFromString(p_type);
        
        if (t_success)
        {
            t_timeout = 0;
            
            OXTValueRef t_value;
            
            if (p_metadata != nil && OXTArrayFetchValue(p_metadata, false, OXTNAME("refresh"), t_value))
            {
                // (Text that is a number, too. What is none leaves it at 0.)
                bool t_converted;
                uinteger_t t_refresh;
                if (ctxt.TryToConvertToUnsignedInteger(t_value, t_converted, t_refresh) && t_converted)
                    t_timeout = t_refresh;
            }
            if (t_type == kOXTAdTypeFullscreen)
                t_timeout = 0;
            else if (t_timeout < 30 || t_timeout > 500)
                t_timeout = 120;
        }
        
        if (t_success)
            t_success = OXTSystemInneractiveAdCreate(ctxt, t_ad, t_type, p_topleft.x, p_topleft.y, t_timeout, p_metadata);
        
        if (t_success)
            t_success = t_ad->Create();
        
        if (t_success)
        {
            t_ad->SetNext(OXTAdGetStaticAdsPtr());
            t_ad->SetName(p_name);
            t_ad->SetOwner(ctxt.GetHandleOfCaller());
            OXTAdSetStaticAdsPtr(t_ad);
            
            return;
        }
        else if (t_ad != nil)
            t_ad->Release();
        
        ctxt.SetTheResultToStaticCString("could not create ad");
    }
    
    ctxt.Throw();
}

void OXTAdExecDeleteAd(OXTExecContext& ctxt, OXTStringRef p_name)
{
    if (OXTAdInneractiveKeyIsNil())
    {
        ctxt.SetTheResultToStaticCString("not registered with ad service");
        return;
    }
    
    OXTAd *t_ad;
    t_ad = nil;
    if (OXTAd::FindByNameOrId(p_name, t_ad))
    {
        t_ad->Release();
        return;
    }
    
    ctxt.SetTheResultToStaticCString("could not find ad");
    ctxt.Throw();
}

void OXTAdGetTopLeftOfAd(OXTExecContext& ctxt, OXTStringRef p_name, OXTAdTopLeft& r_topleft)
{
    if (OXTAdInneractiveKeyIsNil())
    {
        ctxt.SetTheResultToStaticCString("not registered with ad service");
        ctxt.Throw();
        return;
    }
    
    OXTAd *t_ad;
    t_ad = nil;
    if (OXTAd::FindByNameOrId(p_name, t_ad))
    {
        r_topleft = t_ad->GetTopLeft();
        return;
    }
    
    ctxt.SetTheResultToStaticCString("could not find ad");
    ctxt.Throw();
}

void OXTAdSetTopLeftOfAd(OXTExecContext& ctxt, OXTStringRef p_name, const OXTAdTopLeft& p_topleft)
{
    if (OXTAdInneractiveKeyIsNil())
    {
        ctxt.SetTheResultToStaticCString("not registered with ad service");
        return;
    }
    
    OXTAd *t_ad;
    t_ad = nil;
    if (OXTAd::FindByNameOrId(p_name, t_ad))
    {
        t_ad->SetTopLeft(p_topleft);
        
        return;
    }
    
    ctxt.SetTheResultToStaticCString("could not find ad");
    ctxt.Throw();
}

void OXTAdGetVisibleOfAd(OXTExecContext& ctxt,  OXTStringRef p_name, bool &r_visible)
{
    if (OXTAdInneractiveKeyIsNil())
    {
        ctxt.SetTheResultToStaticCString("not registered with ad service");
        ctxt.Throw();
        return;
    }
    
    OXTAd *t_ad;
    t_ad = nil;
    if (OXTAd::FindByNameOrId(p_name, t_ad))
    {
        r_visible = t_ad->GetVisible();
        return;
    }
    
    ctxt.SetTheResultToStaticCString("could not find ad");
    ctxt.Throw();
}

void OXTAdSetVisibleOfAd(OXTExecContext& ctxt, OXTStringRef p_name, bool p_visible)
{
    if (OXTAdInneractiveKeyIsNil())
    {
        ctxt.SetTheResultToStaticCString("not registered with ad service");
        ctxt.Throw();
        return;
    }
    
    OXTAd *t_ad;
    t_ad = nil;
    if (OXTAd::FindByNameOrId(p_name, t_ad))
    {
        t_ad->SetVisible(p_visible);
        return;
    }
    
    ctxt.SetTheResultToStaticCString("could not find ad");
    ctxt.Throw();
}

void OXTAdGetAds(OXTExecContext& ctxt, OXTStringRef& r_ads)
{
    OXTAutoListRef t_ads;
    bool t_success = OXTListCreateMutable('\n', &t_ads);
	
	for(OXTAd *t_ad = OXTAdGetStaticAdsPtr(); t_ad != nil && t_success; t_ad = t_ad->GetNext())
    {
		t_success = OXTListAppend(*t_ads, t_ad->GetName());
    }
    
    if (t_success && OXTListCopyAsString(*t_ads, r_ads))
	{
        return;
    }

    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////
