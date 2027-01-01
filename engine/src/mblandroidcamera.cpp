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
#include "interface-settings.h"
#include "stack.h"
#include "system.h"
#include "player.h"
#include "eventqueue.h"
#include "osspec.h"
#include "nomemory.h"

#include "mblandroid.h"
#include "mblandroidutil.h"

#include "mblandroidjava.h"
#include "mblsyntax.h"

#include <jni.h>
#include "mblandroidjava.h"

#include "mblad.h"

///////////////////////////////////////////////////////////////////////////////

OXTCameraFeaturesType OXTSystemGetSpecificCameraFeatures(OXTCameraSourceType p_source)
{
    OXTAutoStringRef t_camera_dir;
	uindex_t t_offset = 0;
    
	OXTAndroidEngineCall("getCameraDirections", "x", &(&t_camera_dir));
    
    bool t_cam_exists = false;

    if (p_source == kOXTCameraSourceTypeFront)
        t_cam_exists = OXTStringFirstIndexOfChar(*t_camera_dir, 'f', 0, kOXTCompareCaseless, t_offset);
    else if (p_source == kOXTCameraSourceTypeRear)
        t_cam_exists = OXTStringFirstIndexOfChar(*t_camera_dir, 'b', 0, kOXTCompareCaseless, t_offset);
    
    if (t_cam_exists)
        return kOXTCameraFeaturePhoto;
    
    return 0;
}

OXTCamerasFeaturesType OXTSystemGetAllCameraFeatures()
{
    OXTAutoStringRef t_camera_dir;
	uindex_t t_offset = 0;
    
	OXTAndroidEngineCall("getCameraDirections", "x", &(&t_camera_dir));
    
    uint32_t t_features;
    t_features = 0;
    
    if (OXTStringFirstIndexOfChar(*t_camera_dir, 'f', 0, kOXTCompareCaseless, t_offset))
        t_features |= kOXTCamerasFeatureFrontPhoto;
    if (OXTStringFirstIndexOfChar(*t_camera_dir, 'b', 0, kOXTCompareCaseless, t_offset))
        t_features |= kOXTCamerasFeatureRearPhoto;
    
    return t_features;
}

extern bool OXTAndroidCheckRuntimePermission(OXTStringRef p_permission);
bool OXTAndroidPickPhoto(const char *p_source, int32_t p_max_width, int32_t p_max_height)
{
    if (!OXTAndroidCheckRuntimePermission(OXTSTR("android.permission.CAMERA")))
        return false;
    
    // SN-2014-09-03: [[ Bug 13329 ]] OXTAndroidPickPhoto's return value is ignored in 6.x,
    // but not in 7.0 - whence the failure in mobilePickPhoto
    return OXTAndroidEngineCall("showPhotoPicker", "vsiii", nil, p_source, p_max_width, p_max_height, OXTInterfaceFormatSettings() . jpeg_quality);
}

static char *s_pick_photo_data = nil;
static uint32_t s_pick_photo_size = 0;
static char *s_pick_photo_err = nil;
static bool s_pick_photo_returned = false;

static const char *OXTPhotoSourceTypeToCString(OXTPhotoSourceType p_source)
{
    switch (p_source)
    {
        case kOXTPhotoSourceTypeLibrary:
            return "library";
        case kOXTPhotoSourceTypeAlbum:
            return "album";
        case kOXTPhotoSourceTypeCamera:
			return "camera";
		case kOXTPhotoSourceTypeRearCamera:
            return "rear camera";
		case kOXTPhotoSourceTypeFrontCamera:
			return "front camera";
		default:
            OXTUnreachableReturn("unknown");
    }

}

bool OXTSystemAcquirePhoto(OXTPhotoSourceType p_source, int32_t p_max_width, int32_t p_max_height, void*& r_image_data, size_t& r_image_data_size, OXTStringRef& r_result)
{
    // SN-2014-09-03: [[ Bug 13329 ]] We need to initialise the photo_returned variable
    s_pick_photo_returned = false;
    
	if (!OXTAndroidPickPhoto(OXTPhotoSourceTypeToCString(p_source), p_max_width, p_max_height))
        return false;
    
	// (If the app goes first, it is as if the user had taken none)
	while (!s_pick_photo_returned)
		if (!OXTAndroidWaitForAnswer(false))
			return OXTStringCreateWithCString("cancel", r_result);

	if (s_pick_photo_data != nil)
	{
		r_image_data = (void *)s_pick_photo_data;
        r_image_data_size = s_pick_photo_size;
	}
	else
	{
        bool t_success = OXTStringCreateWithCString(s_pick_photo_err != nil ? s_pick_photo_err : "cancel", r_result);
        OXTCStringFree(s_pick_photo_err);
        s_pick_photo_err = nil;
        if (!t_success)
            return false;
	}
    
	return true;
}

bool OXTSystemCanAcquirePhoto(OXTPhotoSourceType p_source)
{
    if (p_source == kOXTPhotoSourceTypeUnknown)
        return false;
    
    return true;
}

void OXTAndroidPhotoPickDone(const char *p_data, uint32_t p_size)
{
	if (s_pick_photo_data != nil)
	{
		OXTMemoryDeallocate(s_pick_photo_data);
		s_pick_photo_data = nil;
	}
    
	if (p_data != nil)
	{
		OXTOrTellScript(OXTMemoryAllocateCopy(p_data, p_size, (void*&)s_pick_photo_data));
		s_pick_photo_size = p_size;
	}
	s_pick_photo_returned = true;
}

void OXTAndroidPhotoPickError(const char *p_error)
{
	if (s_pick_photo_data != nil)
	{
		OXTMemoryDeallocate(s_pick_photo_data);
		s_pick_photo_data = nil;
	}
	OXTCStringFree(s_pick_photo_err);
	s_pick_photo_err = nil;
	OXTMust(OXTCStringClone(p_error, s_pick_photo_err));
	s_pick_photo_returned = true;
}

void OXTAndroidPhotoPickCanceled()
{
	OXTAndroidPhotoPickError("cancel");
}
