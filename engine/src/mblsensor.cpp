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
#include "image.h"
#include "param.h"
#include "card.h"

#include "exec.h"

#include "eventqueue.h"

#include "mblsensor.h"
#include "mblsyntax.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

// This implements a simple singly-linked list with constant time pop front
// and push back. The list is bounded by a maximum length, elements are popped
// if the limit is exceeded until it reduces to the limit.
template<class T>
class OXTBoundedLinkedList
{
public:
    OXTBoundedLinkedList(void)
        : m_head(nil), m_tail(nil), m_count(0), m_limit(0)
    {
    }
    
    ~OXTBoundedLinkedList(void)
    {
        while(!IsEmpty())
        {
            T *t_top = Pop();
            delete t_top;
        }
    }
    
    bool IsEmpty(void) const
    {
        return m_head == nil;
    }
    
    size_t GetLength(void) const
    {
        return m_count;
    }
    
    size_t GetLimit(void) const
    {
        return m_limit;
    }
    
    void SetLimit(size_t p_limit)
    {
        m_limit = p_limit;
        
        Fit();
    }
    
    T *First(void) const
    {
        return m_head;
    }
    
    T *Last(void) const
    {
        return m_tail;
    }
    
    T *Pop(void)
    {
        if (IsEmpty())
            return nil;
        
        T *t_element;
        t_element = m_head;
        
        m_head = m_head -> next;
        if (m_head == nil)
            m_tail = nil;
        
        m_count -= 1;
        
        return t_element;
    }
    
    void Push(T *p_element)
    {
        if (m_tail != nil)
            m_tail -> next = p_element;
        else
            m_head = p_element;
        m_tail = p_element;
        m_count += 1;
        
        Fit();
    }
    
private:
    void Fit(void)
    {
        if (m_limit == 0)
            return;
        
        while(GetLength() > m_limit)
        {
            delete Pop();
        }
    }
    
    T *m_head;
    T *m_tail;
    size_t m_count;
    size_t m_limit;
};

////////////////////////////////////////////////////////////////////////////////

static bool s_sensor_message_pending[] = {false, false, false, false, false};

static OXTBoundedLinkedList<OXTSensorLocationReading> s_location_readings;

static OXTSensorHeadingReading *s_last_heading_reading = nil;
static OXTSensorAccelerationReading *s_last_acceleration_reading = nil;
static OXTSensorRotationRateReading *s_last_rotation_rate_reading = nil;

////////////////////////////////////////////////////////////////////////////////

// MM-2012-03-13: Added intialize and finalize calls to sensor module.
void OXTSensorInitialize(void)
{
    s_location_readings.SetLimit(1);
    
    s_last_heading_reading = nil;
    s_last_acceleration_reading = nil;
    s_last_rotation_rate_reading = nil;
    
    s_sensor_message_pending[kOXTSensorTypeUnknown] = false;
    s_sensor_message_pending[kOXTSensorTypeLocation] = false;
    s_sensor_message_pending[kOXTSensorTypeHeading] = false;
    s_sensor_message_pending[kOXTSensorTypeAcceleration] = false;
    s_sensor_message_pending[kOXTSensorTypeRotationRate] = false;
    
    OXTSystemSensorInitialize();
}

void OXTSensorFinalize(void)
{
    /* UNCHECKED */ OXTMemoryDelete(s_last_heading_reading);
    /* UNCHECKED */ OXTMemoryDelete(s_last_acceleration_reading);
    /* UNCHECKED */ OXTMemoryDelete(s_last_rotation_rate_reading);
    OXTSystemSensorFinalize();
}

////////////////////////////////////////////////////////////////////////////////

OXTSensorType OXTSensorTypeFromString(OXTStringRef p_string)
{
    if (OXTStringIsEqualToCString(p_string, "location", kOXTCompareCaseless))
        return kOXTSensorTypeLocation;
    else if (OXTStringIsEqualToCString(p_string, "heading", kOXTCompareCaseless))
        return kOXTSensorTypeHeading;
    else if (OXTStringIsEqualToCString(p_string, "acceleration", kOXTCompareCaseless))
        return kOXTSensorTypeAcceleration;
    else if (OXTStringIsEqualToCString(p_string, "rotation rate", kOXTCompareCaseless))
        return kOXTSensorTypeRotationRate;
    
    return kOXTSensorTypeUnknown;
}

OXTStringRef OXTSensorTypeToStringRef(OXTSensorType p_sensor)
{
    switch (p_sensor)
    {
        case kOXTSensorTypeLocation:
            return OXTSTR("location");
        case kOXTSensorTypeHeading:
            return OXTSTR("heading");
        case kOXTSensorTypeAcceleration:
            return OXTSTR("acceleration");
        case kOXTSensorTypeRotationRate:
            return OXTSTR("rotation rate");
        default:
			return OXTSTR("unknown");
    }
    return NULL;
}

////////////////////////////////////////////////////////////////////////////////

class OXTSensorErrorEvent: public OXTCustomEvent
{
public:
	OXTSensorErrorEvent(OXTSensorType p_sensor, OXTStringRef p_error)
	{
        m_sensor = p_sensor;
        m_error = OXTValueRetain(p_error);
	}
	
	~OXTSensorErrorEvent()
	{
		OXTValueRelease(m_error);
	}
	
	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
		OXTStringRef t_sensor;
        t_sensor = OXTSensorTypeToStringRef(m_sensor);   
        
        OXTDefaultStackGet()->getcurcard()->message_with_valueref_args(OXTM_tracking_error, t_sensor, m_error);
	}
	
private:
    OXTSensorType m_sensor;
    OXTStringRef m_error;
};

static bool location_reading_changed(OXTSensorLocationReading p_current_reading, OXTSensorLocationReading p_last_reading, double p_range)
{
    if ((fabs(p_current_reading.latitude - p_last_reading.latitude) > p_range) || (fabs(p_current_reading.longitude - p_last_reading.longitude) > p_range) || (fabs(p_current_reading.altitude - p_last_reading.altitude) > p_range)) 
        return true;
    else
        return false;
    
}

static bool heading_reading_changed(OXTSensorHeadingReading p_current_reading, OXTSensorHeadingReading p_last_reading, double p_range)
{
    if (fabs(p_current_reading.heading - p_last_reading.heading) > p_range) 
        return true;
    else
        return false;
    
}

static bool acceleration_reading_changed(OXTSensorAccelerationReading p_current_reading, OXTSensorAccelerationReading p_last_reading, double p_range)
{
    if ((fabs(p_current_reading.x - p_last_reading.x) > p_range) || (fabs(p_current_reading.y - p_last_reading.y) > p_range) || (fabs(p_current_reading.z - p_last_reading.z) > p_range)) 
        return true;
    else
        return false;
    
}

static bool rotation_rate_reading_changed(OXTSensorRotationRateReading p_current_reading, OXTSensorRotationRateReading p_last_reading, double p_range)
{
    if ((fabs(p_current_reading.x - p_last_reading.x) > p_range) || (fabs(p_current_reading.y - p_last_reading.y) > p_range) || (fabs(p_current_reading.z - p_last_reading.z) > p_range)) 
        return true;
    else
        return false;
    
}

class OXTSensorUpdateEvent: public OXTCustomEvent
{
public:    
	OXTSensorUpdateEvent(OXTSensorType p_sensor)
	{
        m_sensor = p_sensor;
	}
	
	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
        switch (m_sensor)
        {
            case kOXTSensorTypeLocation:
            {
                OXTSensorLocationReading t_reading;
                if (OXTSystemGetLocationReading(t_reading, false))
				{
                    OXTParameter p1, p2, p3;
                    p1.setn_argument(t_reading.latitude);
                    p1.setnext(&p2);
                    p2.setn_argument(t_reading.longitude);
                    p2.setnext(&p3);
                    p3.setn_argument(t_reading.altitude);
                    
                    OXTDefaultStackGet()->getcurcard()->message(OXTM_location_changed, &p1);
				}
                break;
            }                
            case kOXTSensorTypeHeading:
            {
                OXTSensorHeadingReading t_reading;
                if (OXTSystemGetHeadingReading(t_reading, false))
				{                
                    if (s_last_heading_reading == nil ||
                        heading_reading_changed(t_reading, *s_last_heading_reading, OXTSystemGetSensorDispatchThreshold(m_sensor)))
                    {
                        OXTParameter p1;
                        p1.setn_argument(t_reading.heading);
					
                        OXTDefaultStackGet()->getcurcard()->message(OXTM_heading_changed, &p1);

                        if (s_last_heading_reading == nil)
                            /* UNCHECKED */ OXTMemoryNew(s_last_heading_reading);
                    
                        *s_last_heading_reading = t_reading;
                    }
				}
                break;
            }                
           case kOXTSensorTypeAcceleration:
            {
                OXTSensorAccelerationReading t_reading;
                if (OXTSystemGetAccelerationReading(t_reading, false))
				{                
                    if (s_last_acceleration_reading == nil ||
                        acceleration_reading_changed(t_reading, *s_last_acceleration_reading, OXTSystemGetSensorDispatchThreshold(m_sensor)))
                    {
                        OXTParameter p1, p2, p3;
                        p1.setn_argument(t_reading.x);
                        p1.setnext(&p2);
                        p2.setn_argument(t_reading.y);
                        p2.setnext(&p3);
                        p3.setn_argument(t_reading.z);
					
                        OXTDefaultStackGet()->getcurcard()->message(OXTM_acceleration_changed, &p1);

                        if (s_last_acceleration_reading == nil)
                        /* UNCHECKED */ OXTMemoryNew(s_last_acceleration_reading);
                        
                        *s_last_acceleration_reading = t_reading;
                    }
				}
                break;
            }                
            case kOXTSensorTypeRotationRate:
            {
                OXTSensorRotationRateReading t_reading;
                if (OXTSystemGetRotationRateReading(t_reading, true))
				{                
                    if (s_last_rotation_rate_reading == nil || 
                        rotation_rate_reading_changed(t_reading, *s_last_rotation_rate_reading, OXTSystemGetSensorDispatchThreshold(m_sensor)))
                    {
                        OXTParameter p1, p2, p3;
                        p1.setn_argument(t_reading.x);
                        p1.setnext(&p2);
                        p2.setn_argument(t_reading.y);
                        p2.setnext(&p3);
                        p3.setn_argument(t_reading.z);
					
                        OXTDefaultStackGet()->getcurcard()->message(OXTM_rotation_rate_changed, &p1);
                        
                        if (s_last_rotation_rate_reading == nil)
                        /* UNCHECKED */ OXTMemoryNew(s_last_rotation_rate_reading);
                        
                        *s_last_rotation_rate_reading = t_reading;
                    }
				}
                break;
            }
            default:
                break;
        }
        s_sensor_message_pending[m_sensor] = false;
	}
	
private:
    OXTSensorType m_sensor;    
    
};

static OXTSensorUpdateEvent * FetchSensorEvent(OXTSensorType p_sensor)
{
    OXTSensorUpdateEvent *t_event = nil;
    if (!s_sensor_message_pending[p_sensor])
    {
        s_sensor_message_pending[p_sensor] = true;
        t_event = new (nothrow) OXTSensorUpdateEvent(p_sensor);
    }
    return t_event;        
}

////////////////////////////////////////////////////////////////////////////////

void OXTSensorAddLocationSample(const OXTSensorLocationReading& p_reading)
{
    if (!s_location_readings.IsEmpty())
    {
        if (!location_reading_changed(p_reading,
                                      *(s_location_readings.Last()),
                                      OXTSystemGetSensorDispatchThreshold(kOXTSensorTypeLocation)))
        {
            return;
        }
    }
    
    OXTSensorLocationReading *t_reading;
    t_reading = new (nothrow) OXTSensorLocationReading(p_reading);
    if (t_reading == nil)
        return;
    
    s_location_readings.Push(t_reading);
}

bool OXTSensorPopLocationSample(OXTSensorLocationReading& r_reading)
{
    OXTSensorLocationReading *t_sample;
    t_sample = s_location_readings.Pop();
    if (t_sample == nil)
        return false;
    
    r_reading = *t_sample;
    return true;
}

size_t OXTSensorGetLocationSampleLimit(void)
{
    return s_location_readings.GetLimit();
}

void OXTSensorSetLocationSampleLimit(size_t p_limit)
{
    s_location_readings.SetLimit(p_limit);
}

////////////////////////////////////////////////////////////////////////////////

void OXTSensorPostChangeMessage(OXTSensorType p_sensor)
{
    OXTCustomEvent *t_event = nil;
    t_event = FetchSensorEvent(p_sensor);
    if (t_event != nil)
        OXTEventQueuePostCustom(t_event);
}

////////////////////////////////////////////////////////////////////////////////
