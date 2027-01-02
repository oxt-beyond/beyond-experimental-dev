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

#include "globals.h"
#include "object.h"
#include "mbldc.h"

#include "mblandroid.h"
#include "mblandroidutil.h"

#include "mblsyntax.h"
#include "mblsensor.h"

#include <jni.h>

static OXTSensorAccelerationReading *s_acceleration_reading = nil;
static OXTSensorLocationReading *s_location_reading = nil;
static OXTSensorHeadingReading *s_heading_reading = nil;
static OXTSensorRotationRateReading *s_rotation_rate_reading = nil;

////////////////////////////////////////////////////////////////////////////////

// MM-2012-03-13: Added intialize and finalize calls to sensor module.
void OXTSystemSensorInitialize(void)
{
    s_acceleration_reading = nil;
    s_location_reading = nil;
    s_heading_reading = nil;
    s_rotation_rate_reading = nil;
}

void OXTSystemSensorFinalize(void)
{
    OXTMemoryDelete(s_acceleration_reading);
    OXTMemoryDelete(s_location_reading);
    OXTMemoryDelete(s_heading_reading);
    OXTMemoryDelete(s_rotation_rate_reading);
}

////////////////////////////////////////////////////////////////////////////////
extern bool OXTAndroidCheckRuntimePermission(OXTStringRef p_permission);

bool OXTSystemGetSensorAvailable(OXTSensorType p_sensor, bool& r_available)
{
    if (p_sensor == kOXTSensorTypeLocation)
    {
        bool t_success = OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.ACCESS_COARSE_LOCATION")) && \
        OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.ACCESS_FINE_LOCATION"));
        if (!t_success)
            return false;
    }
    
    OXTAndroidEngineRemoteCall("isSensorAvailable", "bi", &r_available, (int32_t)p_sensor);
    return true;
}

void OXTSystemAllowBackgroundLocationUpdates(bool p_allow)
{
    // not implemented
}

////////////////////////////////////////////////////////////////////////////////
/*
bool OXTSystemStartTrackingSensor(OXTSensorType p_sensor, bool p_loosely)
{
    switch (p_sensor)
    {
        case kOXTSensorTypeLocation:
            return OXTAndroidStartTrackingLocation(p_loosely);
        case kOXTSensorTypeHeading:
            return OXTAndroidStartTrackingHeading(p_loosely);
        case kOXTSensorTypeAcceleration:
            return OXTAndroidStartTrackingAcceleration(p_loosely);
        case kOXTSensorTypeRotationRate:
            return OXTAndroidStartTrackingRotationRate(p_loosely);
            
        default:
            // unknown
            return false;
    }
}

bool OXTSystemStopTrackingSensor(OXTSensorType p_sensor)
{
    switch (p_sensor)
    {
        case kOXTSensorTypeLocation:
            return OXTAndroidStopTrackingLocation();
        case kOXTSensorTypeHeading:
            return OXTAndroidStopTrackingHeading();
        case kOXTSensorTypeAcceleration:
            return OXTAndroidStopTrackingAcceleration();
        case kOXTSensorTypeRotationRate:
            return OXTAndroidStopTrackingRotationRate();
            
        default:
            // unknown
            return false;
    }
}
*/
bool OXTSystemGetLocationReading(OXTSensorLocationReading &r_reading, bool p_detailed)
{
    if (s_location_reading == nil)
        return false;
    
    OXTMemoryCopy(&r_reading, s_location_reading, sizeof(OXTSensorLocationReading));
    return true;
}

bool OXTSystemGetHeadingReading(OXTSensorHeadingReading &r_reading, bool p_detailed)
{
    if (s_heading_reading == nil)
        return false;
    
    OXTMemoryCopy(&r_reading, s_heading_reading, sizeof(OXTSensorHeadingReading));
    return true;
}

bool OXTSystemGetAccelerationReading(OXTSensorAccelerationReading &r_reading, bool p_detailed)
{
    if (s_acceleration_reading == nil)
        return false;
    
    OXTMemoryCopy(&r_reading, s_acceleration_reading, sizeof(OXTSensorAccelerationReading));
    return true;
}

bool OXTSystemGetRotationRateReading(OXTSensorRotationRateReading &r_reading, bool p_detailed)
{
    if (s_rotation_rate_reading == nil)
        return false;
    
    OXTMemoryCopy(&r_reading, s_rotation_rate_reading, sizeof(OXTSensorRotationRateReading));
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemStartTrackingLocation(bool p_loosely)
{
    bool t_success = true;
        
    if (t_success)
        OXTAndroidEngineRemoteCall("startTrackingLocation", "bb", &t_success, p_loosely);
    
    return t_success;
}

bool OXTSystemStopTrackingLocation()
{
    bool t_success = true;
    
    OXTAndroidEngineRemoteCall("stopTrackingLocation", "b", &t_success);
    return t_success;
}

bool OXTSystemStartTrackingHeading(bool p_loosely)
{
    bool t_success = true;
    
    if (s_heading_reading == nil)
        t_success = OXTMemoryNew(s_heading_reading);
    
    if (t_success)
        OXTAndroidEngineRemoteCall("startTrackingHeading", "bb", &t_success, p_loosely);
    
    return t_success;
}

bool OXTSystemStopTrackingHeading()
{
    bool t_success = true;
    
    OXTAndroidEngineRemoteCall("stopTrackingHeading", "b", &t_success);
    return t_success;
}

bool OXTSystemStartTrackingAcceleration(bool p_loosely)
{
    bool t_success = true;
    
    if (t_success)
        OXTAndroidEngineRemoteCall("startTrackingAcceleration", "bb", &t_success, p_loosely);
    
    return t_success;
}

bool OXTSystemStopTrackingAcceleration()
{
    bool t_success = true;
    
    OXTAndroidEngineRemoteCall("stopTrackingAcceleration", "b", &t_success);
    return t_success;
}

bool OXTSystemStartTrackingRotationRate(bool p_loosely)
{
    bool t_success = true;
        
    if (t_success)
        OXTAndroidEngineRemoteCall("startTrackingRotationRate", "bb", &t_success, p_loosely);
    
    return t_success;
}

bool OXTSystemStopTrackingRotationRate()
{
    bool t_success = true;
    
    OXTAndroidEngineRemoteCall("stopTrackingRotationRate", "b", &t_success);
    return t_success;
}

// SN-2014-10-15: [[ Merge-6.7.0-rc-3 ]]
bool OXTSystemGetLocationAuthorizationStatus(OXTStringRef& r_status)
{
    // Non implemented on Android
    return false;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAccelerationChanged(JNIEnv *env, jobject object, jfloat x, jfloat y, jfloat z, jdouble timestamp) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAccelerationChanged(JNIEnv *env, jobject object, jfloat x, jfloat y, jfloat z, jdouble timestamp)
{
    // MM-2012-03-13: Create first reading value only when we get a callback.  
    //     This means we can properly handle the case where the user requests a reading before one has been taken.
    if (!OXTAndroidEngineIsOpen() || (s_acceleration_reading == nil && !OXTMemoryNew(s_acceleration_reading)))
        return;
    
    s_acceleration_reading->x = x;
    s_acceleration_reading->y = y;
    s_acceleration_reading->z = z;
    s_acceleration_reading->timestamp = timestamp;
    
    OXTSensorPostChangeMessage(kOXTSensorTypeAcceleration);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLocationChanged(JNIEnv *env, jobject object, jdouble latitude, jdouble longitude, jdouble altitude, jdouble timestamp, jfloat accuracy, jdouble speed, jdouble course) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doLocationChanged(JNIEnv *env, jobject object, jdouble latitude, jdouble longitude, jdouble altitude, jdouble timestamp, jfloat accuracy, jdouble speed, jdouble course)
{
    // MM-2012-03-13: Create first reading value only when we get a callback.  
    //     This means we can properly handle the case where the user requests a reading before one has been taken.
    if (!OXTAndroidEngineIsOpen() || (s_location_reading == nil && !OXTMemoryNew(s_location_reading)))
        return;
    
    s_location_reading->latitude = latitude;
    s_location_reading->longitude = longitude;
    s_location_reading->altitude = altitude;
    s_location_reading->timestamp = timestamp;
    s_location_reading->horizontal_accuracy = accuracy;
    s_location_reading->vertical_accuracy = 0;
    
    // MM-2013-02-21: Added speed and course to location sensor readings.
    s_location_reading->speed = speed;
    s_location_reading->course = course;
    
    OXTSensorAddLocationSample(*s_location_reading);
    OXTSensorPostChangeMessage(kOXTSensorTypeLocation);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doHeadingChanged(JNIEnv *env, jobject object, jdouble heading, jdouble magnetic_heading, jdouble true_heading, jdouble timestamp, jfloat x, jfloat y, jfloat z, jfloat accuracy) __attribute__((visibility("default")));

JNIEXPORT void JNICALL JNICALL Java_com_runrev_android_Engine_doHeadingChanged(JNIEnv *env, jobject object, jdouble heading, jdouble magnetic_heading, jdouble true_heading, jdouble timestamp, jfloat x, jfloat y, jfloat z, jfloat accuracy)
{
    // MM-2012-03-13: Create first reading value only when we get a callback.  
    //     This means we can properly handle the case where the user requests a reading before one has been taken.
    if (!OXTAndroidEngineIsOpen() || (s_heading_reading == nil && !OXTMemoryNew(s_heading_reading)))
        return;

    s_heading_reading->heading = heading;
    s_heading_reading->magnetic_heading = magnetic_heading;
    s_heading_reading->true_heading = true_heading;
    s_heading_reading->timestamp = timestamp;
    s_heading_reading->x = x;
    s_heading_reading->y = y;
    s_heading_reading->z = z;
    s_heading_reading->accuracy = accuracy;
    
    OXTSensorPostChangeMessage(kOXTSensorTypeHeading);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRotationRateChanged(JNIEnv *env, jobject object, jfloat x, jfloat y, jfloat z, jdouble timestamp) __attribute__((visibility("default")));

JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doRotationRateChanged(JNIEnv *env, jobject object, jfloat x, jfloat y, jfloat z, jdouble timestamp)
{
    // MM-2012-03-13: Create first reading value only when we get a callback.  
    //     This means we can properly handle the case where the user requests a reading before one has been taken.
    if (!OXTAndroidEngineIsOpen() || (s_rotation_rate_reading == nil && !OXTMemoryNew(s_rotation_rate_reading)))
        return;
    
    s_rotation_rate_reading->x = x;
    s_rotation_rate_reading->y = y;
    s_rotation_rate_reading->z = z;
    s_rotation_rate_reading->timestamp = timestamp;
    
    OXTSensorPostChangeMessage(kOXTSensorTypeRotationRate);
}

////////////////////////////////////////////////////////////////////////////////

double OXTSystemGetSensorDispatchThreshold(OXTSensorType p_sensor)
{
    switch (p_sensor)
    {
        case kOXTSensorTypeLocation:
            return 0.00001;
        case kOXTSensorTypeHeading:
            return 0.0;
        case kOXTSensorTypeAcceleration:
            return 0.04; // 0.01 iPad, 0.04 iPhone 3G
        case kOXTSensorTypeRotationRate:
            return 0.05;
        default:
            break;
    }
    return 0.0;
}

////////////////////////////////////////////////////////////////////////////////
// COMPATIBILITY

bool OXTSystemSetLocationCalibrationTimeout(int32_t p_timeout)
{
    return true;
}

bool OXTSystemGetLocationCalibrationTimeout(int32_t& r_timeout)
{
    return true;
}
