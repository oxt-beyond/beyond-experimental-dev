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

#include "osspec.h"
#include "startup.h"
#include "uidc.h"
#include "util.h"

#include "mblandroidutil.h"

// What the app is told of the device and by Android as it starts, and what Android may let it do

////////////////////////////////////////////////////////////////////////////////

void OXTAndroidInitEngine()
{
    OXTAndroidEngineCall("onAppLaunched", "v", nil);
}

IO_handle android_get_mainstack_stream(void)
{
	// I.M.  01/06/2011
	// open main stack through asset path rather than apk file + offset

	OXTAutoStringRef t_asset_filename;

	if (!OXTStringFormat(&t_asset_filename, "%@/revandroidmain.rev", OXTStartupGetEnginePath()))
		return nil;
    
    return OXTS_open(*t_asset_filename, kOXTOpenFileModeRead, False, False, 0);
}

bool revandroid_loadExternalLibrary(OXTStringRef p_external, OXTStringRef &r_path)
{
	OXTAndroidEngineRemoteCall("loadExternalLibrary", "xx", &r_path, p_external);
	
    return !OXTStringIsEmpty(r_path);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTAndroidGetBuildInfo(OXTStringRef p_key, OXTStringRef& r_value)
{
	OXTAndroidEngineCall("getBuildInfo", "xx", &r_value, p_key);

    return !OXTStringIsEmpty(r_value);
}

////////////////////////////////////////////////////////////////////////////////

typedef enum
{
	kOXTBuildInfoKeyManufacturer,
	kOXTBuildInfoKeyModel,
	kOXTBuildInfoKeyDevice,
	kOXTBuildInfoKeyVersionRelease,
	kOXTBuildInfoKeyVersionIncremental,

	kOXTBuildInfoKeyCount
} OXTAndroidBuildInfoKey;

static const char *s_build_keys[] = {
	"MANUFACTURER",
	"MODEL",
	"DEVICE",
	"VERSION.RELEASE",
	"VERSION.INCREMENTAL",
};

static OXTStringRef *s_build_info = NULL;

// The rotations of the screen for the four orientations, on a device whose own are others
static int s_orientation_map[4] = {0, 0, 0, 0};
static bool s_have_orientation_map = false;

const int *OXTAndroidGetOrientationMap(void)
{
	return s_have_orientation_map ? s_orientation_map : nullptr;
}

bool OXTAndroidInitBuildInfo()
{
	if (s_build_info != NULL)
		return true;

	OXTAutoStringRefArray t_build_info;
	if (!t_build_info . New(kOXTBuildInfoKeyCount))
		return false;

	for (uindex_t i = 0; i < kOXTBuildInfoKeyCount; i++)
		if (!OXTAndroidGetBuildInfo(OXTSTR(s_build_keys[i]), t_build_info[i]))
			return false;

	uindex_t t_count;
	t_build_info . Take(s_build_info, t_count);
	return true;
}

void OXTAndroidFinalizeBuildInfo()
{
    if (s_build_info != NULL)
    {
        uint32_t t_count;
        t_count = kOXTBuildInfoKeyCount;
        for (uint32_t i = 0; i < t_count; i++)
        {
            OXTValueRelease(s_build_info[i]);
        }
        OXTMemoryDeleteArray(s_build_info);
        // AL-2014-10-08: [[ Bug 13626 ]] Set s_build_info back to NULL when finalizing
        s_build_info = NULL;
    }
}

bool OXTAndroidSignatureMatch(const char *p_signature)
{
    OXTAutoStringRef t_signature;
    OXTAutoArrayRef t_signature_array;
    if (!OXTStringCreateWithCString(p_signature, &t_signature) ||
        !OXTStringSplit(*t_signature, OXTSTR("|"), nil, kOXTCompareExact, &t_signature_array))
        return false;

    // A signature with more parts than a device has is that of none
    uindex_t t_count;
	t_count = OXTArrayGetCount(*t_signature_array);
	if (t_count > kOXTBuildInfoKeyCount)
		return false;

	for (uindex_t i = 0; i < t_count; i++)
	{
		OXTValueRef t_val;
        if (!OXTArrayFetchValueAtIndex(*t_signature_array, i + 1, t_val))
            return false;
        OXTStringRef t_val_str = (OXTStringRef)t_val;
        OXTLog("testing component (%@)", t_val_str);
        if (!OXTStringIsEqualTo(t_val_str, s_build_info[i], kOXTCompareCaseless))
            return false;
    }
    return true;
}

bool OXTAndroidSetOrientationMap(int p_map[4], const char *p_mapping)
{
	OXTLog("OXTAndroidSetOrientationMap(%s)", p_mapping);
	bool t_success = true;

	int16_t t_portrait, t_landscape;

	t_success = OXTU_stoi2x2(OXTString(p_mapping), t_portrait, t_landscape);

	if (t_success)
		t_success = (t_portrait == 0) || (t_portrait == 90) || (t_portrait == 180) || (t_portrait == 270);
	if (t_success)
		t_success = (t_landscape == 0) || (t_landscape == 90) || (t_landscape == 180) || (t_landscape == 270);

	if (t_success)
		t_success = (t_landscape % 180) != (t_portrait % 180);

	if (t_success)
	{
		p_map[0] = t_portrait;
		p_map[1] = (t_landscape + 180) % 360;
		p_map[2] = (t_portrait + 180) % 360;
		p_map[3] = t_landscape;
	}
	return t_success;
}

// called on init, check for existance of device configuration file and read in
// device-specific orientation mappings
//
// identify device / android version by:
//    MANUFACTURER|MODEL|DEVICE|VERSION.RELEASE|VERSION.INCREMENTAL


bool OXTAndroidLoadDeviceConfiguration()
{
	bool t_success = true;
	bool t_this_device = false;


	OXTAutoStringRef t_config_file_path;

	uint32_t t_filesize;
	t_filesize = 0;

	IO_handle t_filehandle = NULL;
	OXTAutoMallocPointer<char> t_file_buffer;
	OXTAutoCustomPointerArray<char *, OXTCStringFree> t_lines;

	if (t_success)
		t_success = OXTAndroidInitBuildInfo();

	if (t_success)
		t_success = OXTStringFormat(&t_config_file_path, "%@/lc_device_config.txt", OXTStartupGetEnginePath());

	if (t_success)
	{
        t_filehandle = OXTS_open(*t_config_file_path, kOXTOpenFileModeRead, false, false, 0);
		t_success = t_filehandle != NULL;
	}

	if (t_success)
	{
		t_filesize = OXTS_fsize(t_filehandle);
		// +1 for terminating null byte
		t_success = OXTMemoryAllocate(t_filesize + 1, &t_file_buffer);
	}

	if (t_success)
        if (OXTS_readfixed(*t_file_buffer, t_filesize, t_filehandle) != IO_NORMAL)
            t_success = false;

	if (t_success)
	{
		(*t_file_buffer)[t_filesize] = '\0';
		t_success = OXTCStringSplit(*t_file_buffer, '\n', t_lines . PtrRef(), t_lines . SizeRef());
	}

	if (t_success)
	{
		for (uindex_t i = 0; i < t_lines . Size(); i++)
		{
			// check for CRLF line endings
			uint32_t t_line_length = OXTCStringLength(t_lines[i]);
			if (t_line_length > 0 && t_lines[i][t_line_length - 1] == '\r')
				t_lines[i][t_line_length - 1] = '\0';

			if (OXTCStringBeginsWith(t_lines[i], "device="))
			{
				t_this_device = (OXTAndroidSignatureMatch(t_lines[i] + 7));
			}
			else if (t_this_device)
			{
				if (OXTCStringBeginsWith(t_lines[i], "orientation_map="))
				{
					if (OXTAndroidSetOrientationMap(s_orientation_map, t_lines[i] + 16))
						s_have_orientation_map = true;
				}
			}
		}
	}

	if (t_filehandle != NULL)
		OXTS_close(t_filehandle);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static bool s_in_permission_dialog = false;
static bool s_permission_granted = false;

OXT_DLLEXPORT_DEF
bool OXTAndroidCheckRuntimePermission(OXTStringRef p_permission)
{
    bool t_result;
    s_in_permission_dialog = true;
    bool t_asked = OXTAndroidEngineRemoteCall("askPermission", "bx", &t_result, p_permission);
    
    // (If nobody could be asked, or the app goes before the user has answered, it has none)
    while (s_in_permission_dialog)
        if (!t_asked || !OXTAndroidWaitForAnswer(false))
        {
            s_in_permission_dialog = false;
            s_permission_granted = false;
        }

    return s_permission_granted;
}

OXT_DLLEXPORT_DEF
bool OXTAndroidCheckPermissionExists(OXTStringRef p_permission)
{
    bool t_result;
    OXTAndroidEngineRemoteCall("checkPermissionExists", "bx", &t_result, p_permission);
    
    return t_result;
}

OXT_DLLEXPORT_DEF
bool OXTAndroidHasPermission(OXTStringRef p_permission)
{
    bool t_result;
    OXTAndroidEngineRemoteCall("checkHasPermissionGranted", "bx", &t_result, p_permission);
    
    return t_result;
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAskPermissionDone(JNIEnv *env, jobject object, bool granted) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_Engine_doAskPermissionDone(JNIEnv *env, jobject object, bool granted)
{
    s_in_permission_dialog = false;
    s_permission_granted = granted;
    OXTAndroidBreakWait();
}
