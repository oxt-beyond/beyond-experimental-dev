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

#include "system.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "printer.h"
#include "globals.h"
#include "currentstacks.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"

#include "mblandroid.h"
#include "mblandroidutil.h"
#include "mblsyntax.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

typedef enum
{
	kOXTDisplayFormatUnknown,
	kOXTDisplayFormatPortrait,
	kOXTDisplayFormatLandscape,
	kOXTDisplayFormatSquare,
} OXTAndroidDisplayFormat;

typedef enum
{
    // AL-2014-10-24 : [[ Bug 13780 ]] Make sure Android orientation enum matches the orientation map
	kOXTDisplayOrientationPortrait,
    kOXTDisplayOrientationLandscapeLeft,
	kOXTDisplayOrientationPortraitUpsideDown,
	kOXTDisplayOrientationLandscapeRight,
	kOXTDisplayOrientationFaceUp,
} OXTAndroidDisplayOrientation;

static uint32_t s_allowed_orientations = 0;
static uint32_t s_orientation_lock = 0;

////////////////////////////////////////////////////////////////////////////////

static OXTAndroidDisplayFormat android_get_display_format()
{
	int32_t t_display_format = 0;
	OXTAndroidEngineCall("getDisplayOrientation", "i", &t_display_format);
//	OXTLog("getDisplayOrientation() == %d", t_display_format);
	return (OXTAndroidDisplayFormat)t_display_format;
}

static int android_get_display_rotation()
{
	int32_t t_display_rotation = 0;
	OXTAndroidEngineCall("getDisplayRotation", "i", &t_display_rotation);
//	OXTLog("getDisplayRotation() == %d", t_display_rotation);
	return t_display_rotation;
}

static int android_get_device_rotation()
{
	int32_t t_dev_rotation = 0;
	OXTAndroidEngineCall("getDeviceRotation", "i", &t_dev_rotation);
//	OXTLog("getDeviceRotation() == %d", t_dev_rotation);
	return t_dev_rotation;
}

static void android_set_display_orientation(OXTAndroidDisplayOrientation p_orientation)
{
//	OXTLog("setDisplayOrientation(%d)", p_orientation);
	OXTAndroidEngineCall("setDisplayOrientation", "vi", nil, (int)p_orientation);
}

////////////////////////////////////////////////////////////////////////////////

// natural display format of device
static OXTAndroidDisplayFormat android_device_format_from_rotation(OXTAndroidDisplayFormat p_screen_format, int p_rotation)
{
	if (p_rotation == 0 || p_rotation == 180)
		return p_screen_format;

	switch (p_screen_format)
	{
	case kOXTDisplayFormatPortrait:
		return kOXTDisplayFormatLandscape;
	case kOXTDisplayFormatLandscape:
		return kOXTDisplayFormatPortrait;
	default:
		return p_screen_format;
	}
}

static OXTAndroidDisplayFormat android_get_device_format()
{
	int32_t t_ui_rotation;
	OXTAndroidDisplayFormat t_ui_format;

	t_ui_rotation = android_get_display_rotation();
	t_ui_format = android_get_display_format();

	return android_device_format_from_rotation(t_ui_format, t_ui_rotation);
}

////////////////////////////////////////////////////////////////////////////////

static OXTAndroidDisplayOrientation s_portrait_display_map[] = {
	kOXTDisplayOrientationPortrait,
	kOXTDisplayOrientationPortrait,
	kOXTDisplayOrientationPortraitUpsideDown,
	kOXTDisplayOrientationPortraitUpsideDown,
};
static OXTAndroidDisplayOrientation s_landscape_display_map[] = {
	kOXTDisplayOrientationLandscapeRight,
	kOXTDisplayOrientationLandscapeLeft,
	kOXTDisplayOrientationLandscapeLeft,
	kOXTDisplayOrientationLandscapeRight
};

static OXTAndroidDisplayOrientation android_display_orientation_from_rotation(OXTAndroidDisplayFormat p_format, int p_rotation)
{
	const int *t_map = OXTAndroidGetOrientationMap();
	if (t_map != nullptr)
	{
		for (uint32_t i = 0; i < 4; i++)
			if (t_map[i] == p_rotation)
				return (OXTAndroidDisplayOrientation) i;
	}
    
	switch (p_format)
	{
        case kOXTDisplayFormatPortrait:
            return s_portrait_display_map[p_rotation / 90];
        case kOXTDisplayFormatLandscape:
            return s_landscape_display_map[p_rotation / 90];
        case kOXTDisplayFormatSquare:
        case kOXTDisplayFormatUnknown:
            return (OXTAndroidDisplayOrientation) (p_rotation / 90);
	}
}

static OXTAndroidDisplayOrientation android_device_orientation_from_rotation(OXTAndroidDisplayFormat p_device_format, int p_rotation)
{
	if (p_rotation == -1)
		return kOXTDisplayOrientationFaceUp;

	const int *t_map = OXTAndroidGetOrientationMap();
	if (t_map != nullptr)
	{
		for (uint32_t i = 0; i < 4; i++)
			if (t_map[i] == p_rotation)
				return (OXTAndroidDisplayOrientation) i;
	}

	switch (p_device_format)
	{
	case kOXTDisplayFormatPortrait:
	case kOXTDisplayFormatSquare:
	case kOXTDisplayFormatUnknown:
        return (OXTAndroidDisplayOrientation) (p_rotation / 90);
    case kOXTDisplayFormatLandscape:
        return (OXTAndroidDisplayOrientation) (((270 + p_rotation) % 360) / 90);
	}
}

////////////////////////////////////////////////////////////////////////////////

struct OXTOrientationChangedEvent: public OXTCustomEvent
{
	void Destroy(void)
	{
		delete this;
	}
	
	void Dispatch(void)
	{
		OXTDefaultStackGet() -> getcurcard() -> message(OXTM_orientation_changed);

		if (s_orientation_lock > 0)
			return;

		OXTAndroidDisplayFormat t_dev_format = android_get_device_format();
		int t_dev_rotation = android_get_device_rotation();
		OXTAndroidDisplayOrientation t_dev_orientation = android_device_orientation_from_rotation(t_dev_format, t_dev_rotation);
        // AL-2014-09-22: [[ Bug 13426 ]] Revert bugfix 13057 now that orientation enum is as before
		if ((1 << (int)(t_dev_orientation)) & s_allowed_orientations)
			android_set_display_orientation(t_dev_orientation);
	}
};

void OXTAndroidOrientationChanged(int orientation)
{
//	OXTLog("OXTAndroidOrientationChanged(%d)", orientation);
	OXTCustomEvent *t_orientation_event = new (nothrow) OXTOrientationChangedEvent();
	OXTEventQueuePostCustom(t_orientation_event);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

OXTOrientation get_orientation(OXTAndroidDisplayOrientation p_orientation)
{
    // AL-2014-09-19; [[ Bug 13426 ]] Return the bits for orientation enum, rather than the bit-shifted values
	switch (p_orientation)
	{
	case kOXTDisplayOrientationPortrait:
		return ORIENTATION_PORTRAIT_BIT;
	case kOXTDisplayOrientationPortraitUpsideDown:
		return ORIENTATION_PORTRAIT_UPSIDE_DOWN_BIT;
	case kOXTDisplayOrientationLandscapeRight:
		return ORIENTATION_LANDSCAPE_RIGHT_BIT;
	case kOXTDisplayOrientationLandscapeLeft:
		return ORIENTATION_LANDSCAPE_LEFT_BIT;
	case kOXTDisplayOrientationFaceUp:
		return ORIENTATION_FACE_UP_BIT;
	default:
		return ORIENTATION_UNKNOWN_BIT;
	}
}

uint32_t get_orientation_set(uint32_t p_orientations)
{
	uint32_t t_orientations = 0;
	if (p_orientations & (1 << kOXTDisplayOrientationPortrait))
		t_orientations |= ORIENTATION_PORTRAIT;
	if (p_orientations & (1 << kOXTDisplayOrientationPortraitUpsideDown))
		t_orientations |= ORIENTATION_PORTRAIT_UPSIDE_DOWN;
	if (p_orientations & (1 << kOXTDisplayOrientationLandscapeRight))
		t_orientations |= ORIENTATION_LANDSCAPE_RIGHT;
	if (p_orientations & (1 << kOXTDisplayOrientationLandscapeLeft))
		t_orientations |= ORIENTATION_LANDSCAPE_LEFT;
	if (p_orientations & (1 << kOXTDisplayOrientationFaceUp))
		t_orientations |= ORIENTATION_FACE_UP;

	return t_orientations;
}

uint32_t get_android_orientations(uint32_t p_orientations)
{
	uint32_t t_orientations = 0;
	if (p_orientations & (ORIENTATION_PORTRAIT))
		t_orientations |= 1 << kOXTDisplayOrientationPortrait;
	if (p_orientations & (ORIENTATION_PORTRAIT_UPSIDE_DOWN))
		t_orientations |= 1 << kOXTDisplayOrientationPortraitUpsideDown;
	if (p_orientations & (ORIENTATION_LANDSCAPE_RIGHT))
		t_orientations |= 1 << kOXTDisplayOrientationLandscapeRight;
	if (p_orientations & (ORIENTATION_LANDSCAPE_LEFT))
		t_orientations |= 1 << kOXTDisplayOrientationLandscapeLeft;
	if (p_orientations & (ORIENTATION_FACE_UP))
		t_orientations |= 1 << kOXTDisplayOrientationFaceUp;

	return t_orientations;
}

void OXTSystemGetAllowedOrientations(uint32_t& r_orientations)
{
	r_orientations = get_orientation_set(s_allowed_orientations);
}

void OXTSystemSetAllowedOrientations(uint32_t p_orientations)
{
	s_allowed_orientations = get_android_orientations(p_orientations);
    
    OXTAndroidDisplayFormat t_dev_format = android_get_device_format();
    int t_dev_rotation = android_get_device_rotation();
    OXTAndroidDisplayOrientation t_dev_orientation = android_device_orientation_from_rotation(t_dev_format, t_dev_rotation);
    OXTAndroidDisplayOrientation t_new_orientation = t_dev_orientation;
    
    if (!((1 << (int)(t_new_orientation)) & s_allowed_orientations))
    {
        // check landscape v portrait first
        if (t_dev_orientation == kOXTDisplayOrientationLandscapeLeft ||
            t_dev_orientation == kOXTDisplayOrientationLandscapeRight)
        {
            if ((1 << (int)(kOXTDisplayOrientationLandscapeLeft)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationLandscapeLeft;
            }
            else if ((1 << (int)(kOXTDisplayOrientationLandscapeRight)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationLandscapeRight;
            }
        }
        else if (t_dev_orientation == kOXTDisplayOrientationPortrait ||
            t_dev_orientation == kOXTDisplayOrientationPortraitUpsideDown)
        {
            if ((1 << (int)(kOXTDisplayOrientationPortrait)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationPortrait;
            }
            else if ((1 << (int)(kOXTDisplayOrientationPortraitUpsideDown)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationPortraitUpsideDown;
            }
        }
        
        // if we have not found an appropriate orientation then try them in order
        if (t_new_orientation == t_dev_orientation)
        {
            if ((1 << (int)(kOXTDisplayOrientationPortrait)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationPortrait;
            }
            else if ((1 << (int)(kOXTDisplayOrientationLandscapeLeft)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationLandscapeLeft;
            }
            else if ((1 << (int)(kOXTDisplayOrientationLandscapeRight)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationLandscapeRight;
            }
            else if ((1 << (int)(kOXTDisplayOrientationPortraitUpsideDown)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationPortraitUpsideDown;
            }
            else if ((1 << (int)(kOXTDisplayOrientationFaceUp)) & s_allowed_orientations)
            {
                t_new_orientation = kOXTDisplayOrientationFaceUp;
            }
        }
    }
    
    // set orientation regardless of whether we have changed it because
    // it may have already been in a supported orientation but not
    // set to it because it was previouslu not allowed
    android_set_display_orientation(t_new_orientation);
}

void OXTSystemGetOrientation(OXTOrientation& r_orientation)
{
	int32_t t_rotation;
	OXTAndroidDisplayFormat t_format;

	t_rotation = android_get_display_rotation();
	t_format = android_get_display_format();

	if (t_format == kOXTDisplayFormatUnknown)
		r_orientation = ORIENTATION_UNKNOWN_BIT;
	else
		r_orientation = get_orientation(android_display_orientation_from_rotation(t_format, t_rotation));
}

void OXTSystemGetDeviceOrientation(OXTOrientation& r_orientation)
{
	int32_t t_dev_rotation;
	OXTAndroidDisplayFormat t_dev_format;

	t_dev_rotation = android_get_device_rotation();
	t_dev_format = android_get_device_format();

	r_orientation = get_orientation(android_device_orientation_from_rotation(t_dev_format, t_dev_rotation));
}

void OXTSystemLockOrientation()
{
	if (s_orientation_lock < MAXUINT4)
		s_orientation_lock++;
}

void OXTSystemUnlockOrientation()
{
	if (s_orientation_lock > 0)
		s_orientation_lock--;
}

void OXTSystemGetOrientationLocked(bool &r_locked)
{
	r_locked = s_orientation_lock > 0;
}
