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

#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "objectstream.h"
#include "oxtio.h"
#include "license.h"

#include "exec.h"

// (X_clear_globals sets all of it to nothing)
OXTLicenseParameters OXTlicenseparameters =
{
	NULL, NULL, NULL, kOXTLicenseClassNone, 0,
	0,
	NULL,
};

static bool s_environment_active = false;

bool OXTLicenseIsEnvironmentActive(void)
{
	return s_environment_active;
}

void OXTLicenseSetEnvironmentActive(bool p_active)
{
	s_environment_active = p_active;
}

void OXTLicenseSetRevLicenseLimits(OXTExecContext& ctxt, OXTArrayRef p_settings)
{
    if (!s_environment_active)
        return;
    
    bool t_case_sensitive = ctxt . GetCaseSensitive();
    OXTValueRef t_value;
    OXTStringRef t_string;
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("token"), t_value)
            && ctxt . ConvertToString(t_value, t_string))
    {
        OXTValueRelease(OXTlicenseparameters . license_token);
        OXTlicenseparameters . license_token = t_string;
    }
    
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("name"), t_value)
            && ctxt . ConvertToString(t_value, t_string))
    {
        OXTValueRelease(OXTlicenseparameters . license_name);
        OXTlicenseparameters . license_name = t_string;
    }
    
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("organization"), t_value)
            && ctxt . ConvertToString(t_value, t_string))
    {
        OXTValueRelease( OXTlicenseparameters . license_organization);
         OXTlicenseparameters . license_organization = t_string;
    }
    
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("class"), t_value))
    {
        OXTAutoStringRef t_class;
        OXTLicenseClass t_license_class;
        if (ctxt . ConvertToString(t_value, &t_class) && OXTStringToLicenseClass(*t_class, t_license_class))
        {
            OXTlicenseparameters . license_class = t_license_class;
        }
        else
            OXTlicenseparameters . license_class = kOXTLicenseClassNone;
    }
    
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("multiplicity"), t_value))
    {
	    OXTAutoNumberRef t_number;
	    if (ctxt.ConvertToNumber(t_value, &t_number))
	    {
		    OXTlicenseparameters . license_multiplicity = OXTNumberFetchAsUnsignedInteger(*t_number);
	    }
    }
    
    // OXT-Beyond: "scriptlimit", "dolimit", "usinglimit" and "insertlimit"
    // set LiveCode's limits on dynamic scripting, which are gone (see
    // license.h); they are not read
    
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("deploy"), t_value))
    {
        static struct { const char *tag; uint32_t value; } s_deploy_map[] =
        {
            { "windows", kOXTLicenseDeployToWindows },
            { "macosx", kOXTLicenseDeployToMacOSX },
            { "linux", kOXTLicenseDeployToLinux },
            { "ios", kOXTLicenseDeployToIOS },
            { "android", kOXTLicenseDeployToAndroid },
            { "winmobile", kOXTLicenseDeployToWinMobile },
            { "meego", kOXTLicenseDeployToLinuxMobile },
            { "server", kOXTLicenseDeployToServer },
            { "ios-embedded", kOXTLicenseDeployToIOSEmbedded },
            { "android-embedded", kOXTLicenseDeployToIOSEmbedded },
            { "html5", kOXTLicenseDeployToHTML5 },
            { "filemaker", kOXTLicenseDeployToFileMaker },
        };
        
        OXTlicenseparameters . deploy_targets = 0;
        
        OXTAutoStringRef t_params;
        if (ctxt . ConvertToString(t_value, &t_params))
        {
            OXTAutoArrayRef t_split_strings;
            OXTValueRef t_fetched_string;
            if (OXTStringSplit(*t_params, OXTSTR(","), nil, kOXTCompareExact, &t_split_strings))
            {
                for(uint32_t i = 0; i < OXTArrayGetCount(*t_split_strings); i++)
                {
                    // Fetch the string value created with OXTStringSplit
                    (void)OXTArrayFetchValueAtIndex(*t_split_strings, i+1, t_fetched_string);
                    
                    for(uint32_t j = 0; j < sizeof(s_deploy_map) / sizeof(s_deploy_map[0]); j++)
                        if (OXTStringIsEqualToCString((OXTStringRef)t_fetched_string, s_deploy_map[j] . tag, kOXTStringOptionCompareCaseless))
                        {
                            OXTlicenseparameters . deploy_targets |= s_deploy_map[j] . value;
                            break;
                        }
                }
            }
        }
    }
    
    if (OXTArrayFetchValue(p_settings, t_case_sensitive, OXTNAME("addons"), t_value) && OXTValueIsArray(t_value))
    {
        OXTValueRelease(OXTlicenseparameters . addons);
        OXTMust(OXTArrayCopy((OXTArrayRef)t_value, OXTlicenseparameters . addons));
    }
}

void OXTLicenseGetRevLicenseLimits(OXTExecContext& ctxt, OXTArrayRef& r_limits)
{
    r_limits = OXTValueRetain(kOXTEmptyArray);
}

void OXTLicenseGetRevLicenseInfo(OXTExecContext& ctxt, OXTStringRef& r_info)
{
    static const char *s_deploy_targets[] =
    {
        "Windows",
        "Mac OS X",
        "Linux",
        "iOS",
        "Android",
        "Windows Mobile",
        "Linux Mobile",
        "Server",
        "iOS Embedded",
        "Android Embedded",
        "HTML5",
        "FileMaker",
    };
    
    bool t_success;
    
    OXTAutoStringRef t_info;
    t_success = OXTStringCreateMutable(0, &t_info);
    
    OXTStringRef t_license_name;
    t_license_name = OXTlicenseparameters . license_name;
    if (t_license_name == nil)
        t_license_name = kOXTEmptyString;

    OXTStringRef t_license_org;
    t_license_org = OXTlicenseparameters . license_organization;
    if (t_license_org == nil)
        t_license_org = kOXTEmptyString;

    OXTAutoStringRef t_class;
    if (t_success)
        t_success = OXTStringFromLicenseClass(OXTlicenseparameters . license_class, false, &t_class);
    
    if (t_success)
        t_success = OXTStringAppendFormat(*t_info, "%@\n%@\n%@\n%u\n",
                                         t_license_name, t_license_org,
                                         *t_class,
                                         OXTlicenseparameters . license_multiplicity);
    
    if (OXTlicenseparameters . deploy_targets != 0)
    {
        bool t_first;
        t_first = true;
        for(uint32_t i = 0; t_success && i < sizeof(s_deploy_targets) / sizeof(s_deploy_targets[0]); i++)
        {
            if ((OXTlicenseparameters . deploy_targets & (1 << i)) != 0)
            {
                t_success = OXTStringAppendFormat(*t_info, t_first ? "%s" : ",%s", s_deploy_targets[i]);
                t_first = false;
            }
        }
    }
    
    // AL-2014-11-04: [[ Bug 13865 ]] Don't add an extra line between deploy targets and addons

    if (t_success && OXTlicenseparameters . addons != nil)
    {
        OXTAutoStringRef t_keys;
        t_success = (OXTArrayListKeys(OXTlicenseparameters . addons, ',', &t_keys) &&
                    OXTStringAppendFormat(*t_info, "\n%@", *t_keys));
    }
    
    if (t_success)
        if (OXTStringAppendFormat(*t_info, "\n%s", OXTStringIsEmpty(OXTlicenseparameters . license_token) ? "Global" : "Local") &&
                OXTStringCopy(*t_info, r_info))
            return;
    
    ctxt . Throw();
}

// MW-2015-03-09: [[ Bug 14139 ]] Fixed licensing issue with thirdparties
void OXTLicenseGetRevLicenseInfoByKey(OXTExecContext& ctxt, OXTNameRef p_key, OXTArrayRef& r_info)
{
    OXTValueRef t_value;
    if (OXTlicenseparameters . addons == nil ||
        !OXTArrayFetchValue(OXTlicenseparameters . addons, ctxt . GetCaseSensitive(), p_key, t_value))
        {
            r_info = OXTValueRetain(kOXTEmptyArray);
            return;
        }
    
    if (ctxt . ConvertToArray(t_value, r_info))
        return;
    
    ctxt . Throw();
}

