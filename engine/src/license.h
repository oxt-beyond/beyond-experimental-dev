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

////////////////////////////////////////////////////////////////////////////////
//
//  Private Header File:
//    license.h
//
//  Description:
//    This file contains the definitions for things relating to licensing mode.
//
//  Changes:
//    2009-07-01 Updated to use new edition/class enum values.
//               Removed obsolete licensing parameters.
//               Added externals/enable_externals licensing parameters.
//
////////////////////////////////////////////////////////////////////////////////

#ifndef __LICENSE_H
#define __LICENSE_H

enum
{
	kOXTLicenseDeployToWindows = 1 << 0,
	kOXTLicenseDeployToMacOSX = 1 << 1,
	kOXTLicenseDeployToLinux = 1 << 2,
	kOXTLicenseDeployToIOS = 1 << 3,
	kOXTLicenseDeployToAndroid = 1 << 4,
	kOXTLicenseDeployToWinMobile = 1 << 5,
	kOXTLicenseDeployToLinuxMobile = 1 << 6,
	kOXTLicenseDeployToServer = 1 << 7,
	kOXTLicenseDeployToIOSEmbedded = 1 << 8,
	kOXTLicenseDeployToAndroidEmbedded = 1 << 9,
    kOXTLicenseDeployToHTML5 = 1 << 10,
    kOXTLicenseDeployToFileMaker = 1 << 11,
};

enum OXTLicenseClass
{
	kOXTLicenseClassNone,
	kOXTLicenseClassCommunity,
    kOXTLicenseClassCommunityPlus,
    kOXTLicenseClassEvaluation,
	kOXTLicenseClassCommercial,
	kOXTLicenseClassProfessionalEvaluation,
	kOXTLicenseClassProfessional,
};

struct OXTLicenseParameters
{
    OXTStringRef license_token;
    OXTStringRef license_name;
    OXTStringRef license_organization;
	OXTLicenseClass license_class;
	uint4 license_multiplicity;

	// OXT-Beyond: four limits on dynamic scripting (lines of a script set
	// at run time, statements of a 'do', stacks in use, inserted scripts)
	// were here, for LiveCode's commercial licensing. Every engine started
	// with none (X_clear_globals clears this structure, over the installer
	// and test modes' initial values) and the environment stack set none,
	// so they are gone; "the scriptLimits" is 0,0,0,0, as it always was
	// and as its dictionary entry says.
	
	uint32_t deploy_targets;

	OXTArrayRef addons;
};

extern OXTLicenseParameters OXTlicenseparameters;

// Whether the engine runs the IDE's first stack, the one inside the engine. That stack alone
// can set the revLicenseLimits.
bool OXTLicenseIsEnvironmentActive(void);
void OXTLicenseSetEnvironmentActive(bool p_active);

void OXTLicenseSetRevLicenseLimits(OXTExecContext& ctxt, OXTArrayRef p_settings);
void OXTLicenseGetRevLicenseLimits(OXTExecContext& ctxt, OXTArrayRef& r_limits);
void OXTLicenseGetRevLicenseInfo(OXTExecContext& ctxt, OXTStringRef& r_info);
void OXTLicenseGetRevLicenseInfoByKey(OXTExecContext& ctxt, OXTNameRef p_key, OXTArrayRef& r_info);

static const struct { OXTLicenseClass license_class; const char *class_string; const char *edition_string; } s_class_map[] =
{
    { kOXTLicenseClassCommunity, "community", "community" },
    { kOXTLicenseClassCommunityPlus, "communityplus", "communityplus" },
    { kOXTLicenseClassEvaluation, "evaluation", "indy evaluation" },
    { kOXTLicenseClassCommercial, "commercial", "indy" },
    { kOXTLicenseClassProfessionalEvaluation, "professional evaluation", "business evaluation" },
    { kOXTLicenseClassProfessional, "professional", "business" },
    { kOXTLicenseClassNone, "", "" }
};

inline bool OXTStringToLicenseClass(OXTStringRef p_class, OXTLicenseClass &r_class)
{
    for(uindex_t t_index = 0; t_index < sizeof(s_class_map) / sizeof(s_class_map[0]); ++t_index)
    {
        if (OXTStringIsEqualToCString(p_class, s_class_map[t_index].class_string, kOXTCompareCaseless))
        {
            r_class = s_class_map[t_index].license_class;
            return true;
        }
    }
    
    return false;
}

inline bool OXTStringFromLicenseClass(OXTLicenseClass p_class, bool p_simplified, OXTStringRef &r_class)
{
    if (p_simplified && p_class == kOXTLicenseClassEvaluation)
    {
        p_class = kOXTLicenseClassCommercial;
    }
    else if (p_simplified && p_class == kOXTLicenseClassProfessionalEvaluation)
    {
        p_class = kOXTLicenseClassProfessional;
    }
    
    for(uindex_t t_index = 0; t_index < sizeof(s_class_map) / sizeof(s_class_map[0]); ++t_index)
    {
        if (s_class_map[t_index].license_class == p_class)
        {
            return OXTStringCreateWithCString(s_class_map[t_index].class_string, r_class);
        }
    }
    
    return false;
}

inline bool OXTEditionStringFromLicenseClass(OXTLicenseClass p_class, OXTStringRef &r_edition)
{
    if (p_class == kOXTLicenseClassEvaluation)
    {
        p_class = kOXTLicenseClassCommercial;
    }
    else if (p_class == kOXTLicenseClassProfessionalEvaluation)
    {
        p_class = kOXTLicenseClassProfessional;
    }
    else if (p_class == kOXTLicenseClassNone)
    {
		p_class = kOXTLicenseClassCommunity;
	}
    
    for(uindex_t t_index = 0; t_index < sizeof(s_class_map) / sizeof(s_class_map[0]); ++t_index)
    {
        if (s_class_map[t_index].license_class == p_class)
        {
            return OXTStringCreateWithCString(s_class_map[t_index].edition_string, r_edition);
        }
    }
    
    return false;
}

#endif
