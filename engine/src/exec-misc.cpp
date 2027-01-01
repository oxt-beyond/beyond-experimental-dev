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
#include "globals.h"
#include "messagepath.h"
#include "handler.h"
#include "eventqueue.h"
#include "globals.h"
#include "mbldc.h"
#include "chunk.h"
#include "scriptpt.h"
#include "osspec.h"


#include "image.h"
#include "widget-events.h"

#include "mblsyntax.h"
#include "mbltouch.h"
#include "exec.h"

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTMiscStatusBarStyleElementInfo[] =
{
    { "default", kOXTMiscStatusBarStyleDefault, false},
    { "translucent", kOXTMiscStatusBarStyleTranslucent, false},
    { "opaque", kOXTMiscStatusBarStyleOpaque, false},
    { "solid", kOXTMiscStatusBarStyleSolid, false}
};

static OXTExecEnumTypeInfo _kOXTMiscStatusBarStyleTypeInfo =
{
    "Misc.StatusBarStyle",
    sizeof(_kOXTMiscStatusBarStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTMiscStatusBarStyleElementInfo
};

OXTExecEnumTypeInfo* kOXTMiscStatusBarStyleTypeInfo = &_kOXTMiscStatusBarStyleTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTMiscGetDeviceToken(OXTExecContext& ctxt, OXTStringRef& r_token)
{
    if(OXTSystemGetDeviceToken(r_token))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetTrackingAuthorizationStatus(OXTExecContext& ctxt, OXTStringRef& r_status)
{
    if(OXTSystemGetTrackingAuthorizationStatus(r_status))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetLaunchUrl(OXTExecContext& ctxt, OXTStringRef& r_url)
{
    if(OXTSystemGetLaunchUrl(r_url))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetLaunchData(OXTExecContext &ctxt, OXTArrayRef &r_launch_data)
{
	if (OXTSystemGetLaunchData(r_launch_data))
		return;
	
	ctxt.Throw();
}

void OXTMiscExecBeep(OXTExecContext& ctxt, int32_t* p_number_of_times)
{
    int32_t t_number_of_times = 1;
    
    if (p_number_of_times != nil)
        t_number_of_times = *p_number_of_times;
    
    if (OXTSystemBeep(t_number_of_times))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecVibrate(OXTExecContext& ctxt, int32_t* p_number_of_times)
{
    int32_t t_number_of_times = 1;
    
    if (p_number_of_times != nil)
        t_number_of_times = *p_number_of_times;
    
    if (OXTSystemVibrate(t_number_of_times))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetDeviceModel(OXTExecContext& ctxt, OXTStringRef& r_model)
{
    if(OXTSystemGetDeviceModel(r_model))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetDeviceResolution(OXTExecContext& ctxt, OXTStringRef& r_resolution)
{
    if(OXTSystemGetDeviceResolution(r_resolution))
        return;
    
    ctxt.Throw();
}

void OXTMiscSetUseDeviceResolution(OXTExecContext& ctxt, bool p_use_device_res, bool p_use_control_device_res)
{
    if (OXTSystemSetDeviceUseResolution(p_use_device_res, p_use_control_device_res))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetDeviceScale(OXTExecContext& ctxt, real64_t& r_scale)
{
    if(OXTSystemGetDeviceScale(r_scale))
        return;
    
    ctxt.Throw();
}


void OXTMiscGetPixelDensity(OXTExecContext& ctxt, real64_t& r_density)
{
    if (OXTSystemGetPixelDensity(r_density))
        return;

    ctxt.Throw();
}

void OXTMiscSetStatusBarStyle(OXTExecContext& ctxt, intenum_t p_style)
{
    if (OXTSystemSetStatusBarStyle(p_style))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecShowStatusBar(OXTExecContext& ctxt)
{
    if (OXTSystemShowStatusBar())
        return;
    
    ctxt.Throw();
}

void OXTMiscExecHideStatusBar(OXTExecContext& ctxt)
{
    if (OXTSystemHideStatusBar())
        return;
    
    ctxt.Throw();
}

void OXTMiscSetKeyboardType(OXTExecContext& ctxt, intenum_t p_keyboard_type)
{
    if (OXTSystemSetKeyboardType(p_keyboard_type))
        return;
    
    ctxt.Throw();
}

void OXTMiscSetKeyboardReturnKey(OXTExecContext& ctxt, intenum_t p_keyboard_return_key)
{
    if (OXTSystemSetKeyboardReturnKey(p_keyboard_return_key))
        return;

    ctxt.Throw();
}

static intenum_t s_current_keyboard_display = 0;

void OXTMiscExecSetKeyboardDisplay(OXTExecContext& ctxt, intenum_t p_mode)
{
    if (OXTSystemSetKeyboardDisplay(p_mode))
    {
        s_current_keyboard_display = p_mode;
        return;
    }
    
    ctxt.Throw();
}

void OXTMiscExecGetKeyboardDisplay(OXTExecContext& ctxt, intenum_t& r_mode)
{
    r_mode = s_current_keyboard_display;
}

void OXTMiscGetPreferredLanguages(OXTExecContext& ctxt, OXTStringRef& r_languages)
{
    if (OXTSystemGetPreferredLanguages(r_languages))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetCurrentLocale(OXTExecContext& ctxt, OXTStringRef& r_current_locale)
{
    if (OXTSystemGetCurrentLocale(r_current_locale))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecClearTouches(OXTExecContext& ctxt)
{
    OXTscreen -> wait(1/25.0, False, False);
    static_cast<OXTScreenDC *>(OXTscreen) -> clear_touches();
    OXTTouchForgetAll();
    OXTEventQueueClearTouches();

    // OXT-Beyond: and a widget that has fingers or the mouse doesn't wait for the end of it
    OXTWidgetGetEventManager() -> event_cancel_all();

    // PM-2015-03-16: [[ Bug 14333 ]] Make sure the object that triggered a mouse down msg is not focused, as this stops later mouse downs from working
    if (OXTMessagePathGetTarget())
        OXTMessagePathGetTarget() -> munfocus();
}

void OXTMiscGetSystemIdentifier(OXTExecContext& ctxt, OXTStringRef& r_identifier)
{
    if (OXTSystemGetSystemIdentifier(r_identifier))
        return;
        
    ctxt.Throw();
}

void OXTMiscGetApplicationIdentifier(OXTExecContext& ctxt, OXTStringRef& r_identifier)
{
    if (OXTSystemGetApplicationIdentifier(r_identifier))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetIdentifierForVendor(OXTExecContext& ctxt, OXTStringRef& r_identifier)
{
    if (OXTSystemGetIdentifierForVendor(r_identifier))
        return;
    
    ctxt . Throw();
}

void OXTMiscSetReachabilityTarget(OXTExecContext& ctxt, OXTStringRef p_hostname)
{
    if (OXTSystemSetReachabilityTarget(p_hostname))
        return;
    
    ctxt.Throw();
}


void OXTMiscGetReachabilityTarget(OXTExecContext& ctxt, OXTStringRef& r_hostname)
{
    if (OXTSystemGetReachabilityTarget(r_hostname))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecLibUrlDownloadToFile(OXTExecContext& ctxt, OXTStringRef p_url, OXTStringRef p_filename)
{
    OXTS_downloadurl(OXTMessagePathGetTarget(), p_url, p_filename);
}

void OXTMiscExecLibUrlSetSSLVerification(OXTExecContext& ctxt, bool p_enabled)
{
    extern void OXTS_seturlsslverification(bool enabled);
    OXTS_seturlsslverification(p_enabled);
}

//////////////////////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////

void OXTMiscExecExportImageToAlbum(OXTExecContext& ctxt, OXTStringRef p_data_or_id, OXTStringRef p_file_name)
{
    bool t_is_raw_data = false;
    bool t_extension_found = false;
    OXTAutoStringRef t_file_extension;
    
    // SN-2014-12-18: [[ Bug 13860 ]] Update the way images data are created.
    OXTAutoDataRef t_raw_data, t_converted_data;
    OXTAutoStringRef t_save_result;
    
    if (ctxt . ConvertToData(p_data_or_id, &t_converted_data))
    {
        if (OXTImageDataIsPNG(*t_converted_data))
        {
            t_extension_found = OXTStringCreateWithCString(".png\n", &t_file_extension);
        }
        else if (OXTImageDataIsGIF(*t_converted_data))
        {
            t_extension_found = OXTStringCreateWithCString(".gif\n", &t_file_extension);
        }
        else if (OXTImageDataIsJPEG(*t_converted_data))
        {
            t_extension_found = OXTStringCreateWithCString(".jpg\n", &t_file_extension);
        }
    }
    
    if (!t_extension_found)
    {
        OXTLog("Type not found");
		uint4 parid;
		OXTObject *objptr;
		OXTScriptPoint sp(p_data_or_id);
		bool t_is_object;
		{
			// (Only here: what goes wrong after this is told of again)
			OXTErrorsLocked t_locked;
			OXTAutoPointer<OXTChunk> tchunk = new (nothrow) OXTChunk(False);
			t_is_object = tchunk->parse(sp, False) == PS_NORMAL &&
				tchunk->getobj(ctxt, objptr, parid, True);
		}
		if (!t_is_object)
		{
            OXTLog("could not find image");
			ctxt.SetTheResultToStaticCString("could not find image");
            return;
		}
		
		if (objptr -> gettype() != CT_IMAGE)
		{
            OXTLog("not an image");
			ctxt.SetTheResultToStaticCString("not an image");
            return;
		}
		
		OXTImage *t_image;
		t_image = static_cast<OXTImage *>(objptr);
		// OXT-Beyond: pixels held uncompressed are exported as they would save.
		t_image -> ensurecompressed();
		if (t_image -> getcompression() == F_PNG)
        {
            /* UNCHECKED */ OXTStringCreateWithCString(".png\n", &t_file_extension);
        }
        else if (t_image -> getcompression() == F_JPEG)
        {
            /* UNCHECKED */ OXTStringCreateWithCString(".jpg\n", &t_file_extension);
        }
        else if (t_image -> getcompression() == F_GIF)
		{
            /* UNCHECKED */ OXTStringCreateWithCString(".gif\n", &t_file_extension);
        }
        else
        {
            OXTLog("not a supported image");
            ctxt.SetTheResultToStaticCString("not a supported format");
			return;
		}

        // SN-2014-12-18: [[ Bug 13860 ]] Only allow the use of the dataref as storing a filename for iOS
        t_image -> getrawdata(&t_raw_data);
    }
    // SN-2014-12-18: [[ Bug 13860 ]] If an extension was found, then we have raw data
    else
    {
        t_raw_data = *t_converted_data;
        t_is_raw_data = true;
    }
    
    // SN-2014-12-18: [[ Bug 13860 ]] Parameter added in case it's a filename, not raw data, in the DataRef
    OXTSystemExportImageToAlbum(&t_save_result, *t_raw_data, p_file_name, *t_file_extension, t_is_raw_data);
    
    if (!OXTStringIsEmpty(p_file_name))
    {
        if (*t_save_result != nil)
            ctxt.SetTheResultToValue(*t_save_result);
        else
            ctxt.SetTheResultToStaticCString("export failed");
    }
    else
        ctxt . SetTheResultToEmpty();
}

void OXTMiscSetRedrawInterval(OXTExecContext& ctxt, int32_t p_interval)
{
    if (OXTSystemSetRedrawInterval(p_interval))
        return;
    
    ctxt.Throw();
}

void OXTMiscSetAnimateAutorotation(OXTExecContext& ctxt, bool p_enabled)
{
    if (OXTSystemSetAnimateAutorotation(p_enabled))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetDoNotBackupFile(OXTExecContext& ctxt, OXTStringRef p_path, bool& r_no_backup)
{
    if (OXTSystemFileGetDoNotBackup(p_path, r_no_backup))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecRequestPermission(OXTExecContext& ctxt, OXTStringRef p_permission, bool& r_granted)
{
    if (OXTSystemRequestPermission(p_permission, r_granted))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecPermissionExists(OXTExecContext& ctxt, OXTStringRef p_permission, bool& r_exists)
{
    if (OXTSystemPermissionExists(p_permission, r_exists))
        return;
    
    ctxt.Throw();
}

void OXTMiscExecHasPermission(OXTExecContext& ctxt, OXTStringRef p_permission, bool& r_permission_granted)
{
    if (OXTSystemHasPermission(p_permission, r_permission_granted))
        return;
    
    ctxt.Throw();
}


void OXTMiscSetDoNotBackupFile(OXTExecContext& ctxt, OXTStringRef p_path, bool p_no_backup)
{
    if (OXTSystemFileSetDoNotBackup(p_path, p_no_backup))
        return;
    
    ctxt.Throw();
}

void OXTMiscGetFileDataProtection(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef& p_protection_string)
{
    if (OXTSystemFileGetDataProtection(p_path, p_protection_string))
        return;
    
    ctxt.Throw();
}

void OXTMiscSetFileDataProtection(OXTExecContext& ctxt, OXTStringRef p_path, OXTStringRef p_protection_string)
{
    OXTAutoStringRef t_status;
    if (OXTSystemFileSetDataProtection(p_path, p_protection_string, &t_status))
        return;
    
    ctxt.SetTheResultToValue(* t_status);
    ctxt.Throw();
}

void OXTMiscGetBuildInfo(OXTExecContext& ctxt, OXTStringRef p_key, OXTStringRef& r_value)
{
    if(OXTSystemBuildInfo(p_key, r_value))
        return;
    
    ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTMiscExecEnableRemoteControl(OXTExecContext& ctxt)
{
    if (OXTSystemEnableRemoteControl())
        return;
    
    ctxt . Throw();
}

void OXTMiscExecDisableRemoteControl(OXTExecContext& ctxt)
{
    if (OXTSystemDisableRemoteControl())
        return;
    
    ctxt . Throw();
}

void OXTMiscGetRemoteControlEnabled(OXTExecContext& ctxt, bool& r_enabled)
{
    if (OXTSystemGetRemoteControlEnabled(r_enabled))
        return;
    
    ctxt . Throw();
}

void OXTMiscSetRemoteControlDisplayProperties(OXTExecContext& ctxt, OXTArrayRef p_props)
{
    if (OXTSystemSetRemoteControlDisplayProperties(ctxt, p_props))
        return;
    
    ctxt . Throw();
}
