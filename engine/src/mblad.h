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

#ifndef __OXT_MOBILE_AD__
#define __OXT_MOBILE_AD__

#include "mblsyntax.h"

enum OXTAdEventType {
    kOXTAdEventTypeReceive,
	kOXTAdEventTypeReceiveDefault,
	kOXTAdEventTypeReceiveFailed,
	kOXTAdEventTypeClick,
    kOXTAdEventTypeResizeStart,
    kOXTAdEventTypeResizeEnd,
    kOXTAdEventTypeExpandStart,
    kOXTAdEventTypeExpandEnd
};

class OXTAd
{
public:
	// Increment/decrement reference count. This count is used to control the
	// lifetime of the ad instance. This prevents an instance
	// being deleted while it is being referenced on the stack.
	void Retain(void);
	void Release(void);
	
	// Make sure the instance has a view and is active.
	virtual bool Create(void) = 0;
    
	// Delete the view associated with the control. This is usually called
	// in response to a 'delete control' call.
	virtual void Delete(void) = 0;
    
	// Get the native control id of the instance.
	uint32_t GetId(void);
	
	// Get the ad's name (if any)
	OXTStringRef GetName();
	
	// Set the native ad's name
	bool SetName(OXTStringRef name);
	
	// Get the owning object of the instance
	OXTObjectHandle GetOwner(void);
	
	// Set the owning object of the instance
	void SetOwner(OXTObjectHandle owner);
        
    // Return a pointer to the next ad
    OXTAd *GetNext();
    
    // Set the next ad
    void SetNext(OXTAd *p_next);
    
	// Look for an instance either by name or id
	static bool FindByNameOrId(OXTStringRef name_or_id, OXTAd *&r_ad);
    
	// Look for an instance with a given id
	static bool FindById(uint32_t p_id, OXTAd *&r_ad);

    // Return first add in list
    static OXTAd *GetFirst();
    
    // Clean up all ads
    static void Finalize(void);
    
    virtual bool GetVisible(void) = 0;
    virtual void SetVisible(bool p_visible) = 0;
    virtual OXTAdTopLeft GetTopLeft() = 0;
    virtual void SetTopLeft(OXTAdTopLeft p_top_left) = 0;
    
protected:
	// Constructor is not available to the outside.
	OXTAd(void);
	// Destructor is not available to the outside.
	virtual ~OXTAd(void);
    
private:
	// The chain of controls
	OXTAd *m_next;
	// The reference count for the instance
	uint32_t m_references;
	// The id of the instance
	uint32_t m_id;
	// The name of the instance
	OXTStringRef m_name;
	// The instance's owning object (handle)
	OXTObjectHandle m_object;
};

void OXTAdInitialize(void);
void OXTAdFinalize(void);

bool OXTAdInneractiveKeyIsNil(void);
bool OXTAdSetInneractiveKey(OXTStringRef p_new_key);

OXTAd* OXTAdGetStaticAdsPtr();
void OXTAdSetStaticAdsPtr(OXTAd* p_ads_ptr);

OXTAdType OXTAdTypeFromString(OXTStringRef p_string);

#endif //__OXT_MOBILE_AD__
