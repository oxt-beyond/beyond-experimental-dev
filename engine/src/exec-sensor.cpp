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
#include "handler.h"
#include "mblsensor.h"

#include "exec.h"

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTSensorTypeElementInfo[] =
{
	{ "unknown", kOXTSensorTypeUnknown, true },
    { "location", kOXTSensorTypeLocation, false },
    { "heading", kOXTSensorTypeHeading, false },
    { "acceleration", kOXTSensorTypeAcceleration, false },
    { "rotation rate", kOXTSensorTypeRotationRate, false }
};

static OXTExecEnumTypeInfo _kOXTSensorTypeTypeInfo =
{
	"Sensor.Type",
	sizeof(_kOXTSensorTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTSensorTypeElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTSensorTypeTypeInfo = &_kOXTSensorTypeTypeInfo;

//////////

void OXTSensorExecStartTrackingSensor(OXTExecContext& ctxt, intenum_t p_sensor, bool p_loosely)
{
    OXTSensorType t_sensor;
    t_sensor = (OXTSensorType)p_sensor;
    
    switch (t_sensor)
    {
        case kOXTSensorTypeLocation:
            OXTSystemStartTrackingLocation(p_loosely);
            break;
        case kOXTSensorTypeHeading:
            OXTSystemStartTrackingHeading(p_loosely);
            break;
        case kOXTSensorTypeAcceleration:
            OXTSystemStartTrackingAcceleration(p_loosely);
            break;
        case kOXTSensorTypeRotationRate:
            OXTSystemStartTrackingRotationRate(p_loosely);
            break;
        default:
            break;
    }
}

void OXTSensorExecStopTrackingSensor(OXTExecContext& ctxt, intenum_t p_sensor)
{
    OXTSensorType t_sensor;
    t_sensor = (OXTSensorType)p_sensor;
    
    switch (t_sensor)
    {
        case kOXTSensorTypeLocation:
            OXTSystemStopTrackingLocation();
            break;
        case kOXTSensorTypeHeading:
            OXTSystemStopTrackingHeading();
            break;
        case kOXTSensorTypeAcceleration:
            OXTSystemStopTrackingAcceleration();
            break;
        case kOXTSensorTypeRotationRate:
            OXTSystemStopTrackingRotationRate();
            break;
        default:
            break;
    }
}

void OXTSensorAllowBackgroundLocationUpdates(OXTExecContext& ctxt, bool p_allow)
{
    OXTSystemAllowBackgroundLocationUpdates(p_allow);
}

void OXTSensorGetSensorAvailable(OXTExecContext& ctxt, intenum_t p_sensor, bool& r_available)
{
    OXTSystemGetSensorAvailable((OXTSensorType)p_sensor, r_available);
}

////////////////////////////////////////////////////////////////////////////////

// One value of a reading
static bool OXTSensorStoreNumber(OXTArrayRef x_reading, OXTNameRef p_key, double p_value)
{
    OXTAutoNumberRef t_value;
    return OXTNumberCreateWithReal(p_value, &t_value) &&
        OXTArrayStoreValue(x_reading, false, p_key, *t_value);
}

static bool __OXTSensorGetDetailedLocationArray(const OXTSensorLocationReading& p_reading, OXTArrayRef& r_detailed_location)
{
    OXTAutoArrayRef t_location_array;
    if (!OXTArrayCreateMutable(&t_location_array) ||
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("latitude"), p_reading.latitude) ||
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("longitude"), p_reading.longitude) ||
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("altitude"), p_reading.altitude))
        return false;
    
    // MM-2013-02-21: Add speed and course to detailed location readings.
    if (p_reading.speed >= 0.0f &&
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("speed"), p_reading.speed))
        return false;
    if (p_reading.course >= 0.0f &&
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("course"), p_reading.course))
        return false;
    
    if (!OXTSensorStoreNumber(*t_location_array, OXTNAME("timestamp"), p_reading.timestamp) ||
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("horizontal accuracy"), p_reading.horizontal_accuracy) ||
        !OXTSensorStoreNumber(*t_location_array, OXTNAME("vertical accuracy"), p_reading.vertical_accuracy))
        return false;
    
    r_detailed_location = t_location_array.Take();
    
    return true;
}

void OXTSensorGetDetailedLocationOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_location)
{
	OXTSensorLocationReading t_reading;
    if (OXTSystemGetLocationReading(t_reading, true))
    {
        if (!__OXTSensorGetDetailedLocationArray(t_reading, r_detailed_location))
            ctxt.Throw();
    }
}

void OXTSensorGetLocationHistoryOfDevice(OXTExecContext& ctxt, OXTArrayRef& r_location_history)
{
    OXTAutoArrayRef t_history;
    if (!OXTArrayCreateMutable(&t_history))
        return;
    
    uindex_t t_index;
    t_index = 1;
    for(;;)
    {
        OXTSensorLocationReading t_reading;
        if (!OXTSensorPopLocationSample(t_reading))
            break;
        
        OXTAutoArrayRef t_sample;
        if (!__OXTSensorGetDetailedLocationArray(t_reading,
                                                &t_sample))
            return;
        
        if (!OXTArrayStoreValueAtIndex(*t_history,
                                      t_index,
                                      *t_sample))
            return;
        
        t_index += 1;
    }
    
    r_location_history = t_history.Take();
}

void OXTSensorGetLocationOfDevice(OXTExecContext& ctxt, OXTStringRef &r_location)
{
    OXTSensorLocationReading t_reading;
    if (OXTSystemGetLocationReading(t_reading, false))
    {
        bool t_success = true;
        OXTAutoStringRef t_location(kOXTEmptyString);
        t_success = t_location.MakeMutable();
        if (t_success)
        {
            if (isfinite(t_reading.latitude))
                t_success = OXTStringAppendFormat(*t_location, "%lf,", t_reading.latitude);
            else
                t_success = OXTStringAppendChar(*t_location, ',');
        }
        if (t_success)
        {
            if (isfinite(t_reading.longitude))
                t_success = OXTStringAppendFormat(*t_location, "%lf,", t_reading.longitude);
            else
                t_success = OXTStringAppendChar(*t_location, ',');
        }
        if (t_success)
        {
            if (isfinite(t_reading.altitude))
                t_success = OXTStringAppendFormat(*t_location, "%lf", t_reading.altitude);
        }
        
        if (t_success)
            t_success = t_location.MakeImmutable();
        
        if (t_success)
            r_location = OXTValueRetain(*t_location);
        else
            ctxt.Throw();
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTSensorGetDetailedHeadingOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_heading)
{
    OXTSensorHeadingReading t_reading;
    if (OXTSystemGetHeadingReading(t_reading, true))
    {
        OXTAutoArrayRef t_heading_array;
        if (!OXTArrayCreateMutable(&t_heading_array) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("heading"), t_reading.heading) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("magnetic heading"), t_reading.magnetic_heading) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("true heading"), t_reading.true_heading) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("x"), t_reading.x) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("y"), t_reading.y) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("z"), t_reading.z) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("timestamp"), t_reading.timestamp) ||
            !OXTSensorStoreNumber(*t_heading_array, OXTNAME("accuracy"), t_reading.accuracy))
        {
            ctxt.Throw();
            return;
        }
        
        r_detailed_heading = t_heading_array.Take();
    }
}

void OXTSensorGetHeadingOfDevice(OXTExecContext& ctxt, OXTStringRef &r_heading)
{
    OXTSensorHeadingReading t_reading;
    if (OXTSystemGetHeadingReading(t_reading, true))
        // PM-2014-10-09: [[ Bug 12142 ]] The old %Lf format worked for device but failed on simulator.
        //  Currently, simulator does not support heading, acceleration or rotation, but since this might
        //  change in the future, use %lf instead
        OXTStringFormat(r_heading, "%lf", t_reading.heading);
}

void OXTSensorGetDetailedAccelerationOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_acceleration)
{
    OXTSensorAccelerationReading t_reading;
    if (OXTSystemGetAccelerationReading(t_reading, true))
    {
        OXTAutoArrayRef t_acceleration_array;
        if (!OXTArrayCreateMutable(&t_acceleration_array) ||
            !OXTSensorStoreNumber(*t_acceleration_array, OXTNAME("x"), t_reading.x) ||
            !OXTSensorStoreNumber(*t_acceleration_array, OXTNAME("y"), t_reading.y) ||
            !OXTSensorStoreNumber(*t_acceleration_array, OXTNAME("z"), t_reading.z) ||
            !OXTSensorStoreNumber(*t_acceleration_array, OXTNAME("timestamp"), t_reading.timestamp))
        {
            ctxt.Throw();
            return;
        }
        
        r_detailed_acceleration = t_acceleration_array.Take();
	}
}

void OXTSensorGetAccelerationOfDevice(OXTExecContext& ctxt, OXTStringRef &r_acceleration)
{
    OXTSensorAccelerationReading t_reading;
    if (OXTSystemGetAccelerationReading(t_reading, true))
        // PM-2014-10-09: [[ Bug 12142 ]] The old %Lf format worked for device but failed on simulator.
        //  Currently, simulator does not support heading, acceleration or rotation, but since this might
        //  change in the future, use %lf instead
        OXTStringFormat(r_acceleration, "%lf,%lf,%lf", t_reading.x, t_reading.y, t_reading.z);
}

void OXTSensorGetDetailedRotationRateOfDevice(OXTExecContext& ctxt, OXTArrayRef &r_detailed_rotation_rate)
{
    OXTSensorRotationRateReading t_reading;
    if (OXTSystemGetRotationRateReading(t_reading, true))
    {
        OXTAutoArrayRef t_rotation_array;
        if (!OXTArrayCreateMutable(&t_rotation_array) ||
            !OXTSensorStoreNumber(*t_rotation_array, OXTNAME("x"), t_reading.x) ||
            !OXTSensorStoreNumber(*t_rotation_array, OXTNAME("y"), t_reading.y) ||
            !OXTSensorStoreNumber(*t_rotation_array, OXTNAME("z"), t_reading.z) ||
            !OXTSensorStoreNumber(*t_rotation_array, OXTNAME("timestamp"), t_reading.timestamp))
        {
            ctxt.Throw();
            return;
        }
        
        r_detailed_rotation_rate = t_rotation_array.Take();
	}
}

void OXTSensorGetRotationRateOfDevice(OXTExecContext& ctxt, OXTStringRef &r_rotation_rate)
{
    OXTSensorRotationRateReading t_reading;
    if (OXTSystemGetRotationRateReading(t_reading, true))
    {
        r_rotation_rate = nil;
        // PM-2014-10-09: [[ Bug 12142 ]] The old %Lf format worked for device but failed on simulator.
        //  Currently, simulator does not support heading, acceleration or rotation, but since this might
        //  change in the future, use %lf instead
        OXTStringFormat(r_rotation_rate, "%lf,%lf,%lf", t_reading.x, t_reading.y, t_reading.z);
    }
}

// MM-2012-02-11: Added support for iPhoneGet/SetCalibrationTimeout
void OXTSensorSetLocationCalibrationTimeout(OXTExecContext& ctxt, int32_t p_timeout)
{
    OXTSystemSetLocationCalibrationTimeout(p_timeout);
}

void OXTSensorGetLocationCalibrationTimeout(OXTExecContext& ctxt, int32_t& r_timeout)
{
    OXTSystemGetLocationCalibrationTimeout(r_timeout);
}

// SN-2014-10-15: [[ Merge-6.7.0-rc-3 ]]
void OXTSensorGetLocationAuthorizationStatus(OXTExecContext& ctxt, OXTStringRef &r_status)
{
    if (OXTSystemGetLocationAuthorizationStatus(r_status))
        return;

    ctxt . Throw();
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
