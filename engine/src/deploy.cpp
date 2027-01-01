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
//  Private Source File:
//    deploy.cpp
//
//  Description:
//    This file contains common methods for use by the various deploy modules.
//    In particular, it contains the implementation of the OXTDeployFile
//    abstraction, and implementation of the ide 'deploy' command.
//
//  Changes:
//    2009-06-20 MW Created.
//    2009-06-22 MW Committed first working version.
//    2009-06-23 MW Refactored common project writing code to here.
//    2009-06-24 MW Expanded OXTDeployWriteProject to allow creation of more
//                  robust project info suitable for both revlets and exes.
//    2009-06-25 MW Added error catching to the deploy command.
//                  Fixed glitch in md5_append_file to make sure stream begins
//                  at start.
//    2009-06-26 MW Fixed error in OXTDeployCompress* methods causing wrong data
//                  to be used (buffer overwritten in wrong place).
//    2009-06-29 MW Added in native path conversion to file paths in deploy.
//                  Added implementation of OXTDeployCatch - used to get the last
//                  error thrown by a deploy method.
//                  Added OXTDeployErrorToString - used to get a human-readable
//                  account of a deploy error.
//                  Added setting of 'version_info' member of params to enable
//                  creation of VERSIONINFO resource on Windows.
//    2009-06-30 MW Restructed projectinfo output to use new extensible section
//                  based format.
//    2009-07-01 MW Added check for media edition in deploy command.
//    2009-07-04 MW Rewrote project generation portion to use new capsule
//                  abstraction.
//    2009-07-07 MW Added support for manifest embedding on Windows (currently
//                  Enterprise only).
//                  Added support spill file creation.
//    2009-07-12 MW Added support for _internal sign command for Windows
//                  Authenticode signing.
//    2010-05-08 MW Added support for payload option when building installers.
//                  Adjusted icon and manifest option fetching to use filepath
//                  routines.
//    2010-09-06 MW Removed edition restrictions for switch to LiveCode.
//
////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "exec.h"
#include "scriptcontexts.h"

#include "handler.h"
#include "scriptpt.h"
#include "variable.h"
#include "statemnt.h"
#include "globals.h"
#include "startup.h"
#include "param.h"
#include "dispatch.h"
#include "osspec.h"

#include "ide.h"
#include "deploy.h"
#include "mode.h"
#include "nomemory.h"
#include "license.h"
#include "stacksecurity.h"


#include "capsule.h"

////////////////////////////////////////////////////////////////////////////////

extern Boolean InitSSLCrypt(void);

////////////////////////////////////////////////////////////////////////////////

static const char *kOXTDeployArchitectureStrings[] =
{
    "",
    "i386",
    "x86-64",
    "armv6",
    "armv7",
    "armv7s",
    "arm64",
    "ppc",
    "ppc64",
    nil,
};

typedef struct
{
    OXTDeployParameters* params;
    OXTExecContext* ctxt;
}
OXTDeployArrayApplyCallbackContext;

static bool OXTDeployMapArchitectureString(OXTStringRef p_string, OXTDeployArchitecture& r_architecture)
{
    for(uindex_t i = 0; kOXTDeployArchitectureStrings[i] != nil; i++)
    {
        // As 'p_string' is an OXTString the '==' operator does a caseless comparison.
        if (OXTStringIsEqualToCString(p_string, kOXTDeployArchitectureStrings[i], kOXTStringOptionCompareCaseless))
        {
            r_architecture = (OXTDeployArchitecture)i;
            return true;
        }
    }

    return false;
}

static bool OXTDeployPushMinOSVersion(OXTDeployParameters* p_params, OXTDeployArchitecture p_arch, OXTStringRef p_vers_string)
{
    // Use sscanf to parse out the version string. We don't check the return value of
    // sscanf as we don't care - any malformed / missing components will come out as
    // 0.
    int t_major, t_minor, t_inc;
    t_major = t_minor = t_inc = 0;

    OXTAutoMallocPointer<char> t_native_string;
    if (!OXTStringConvertToCString(p_vers_string, &t_native_string))
        return false;
    sscanf(*t_native_string, "%d.%d.%d", &t_major, &t_minor, &t_inc);

    uint32_t t_version;
    t_version = (uint32_t)(t_major & 0xFFFF) << 16;
    t_version |= (t_minor & 0xFF) << 8;
    t_version |= (t_inc & 0xFF) << 0;

    OXTDeployMinOSVersion t_entry;
    t_entry . architecture = p_arch;
    t_entry . version = t_version;
    return p_params -> min_os_versions . Push(t_entry);
}

static bool OXTDeployGetArchitectures(void *context, OXTArrayRef array, OXTNameRef key, OXTValueRef value)
{
    OXTDeployArrayApplyCallbackContext *t_context;
    t_context = (OXTDeployArrayApplyCallbackContext*)context;

    OXTAutoStringRef t_value_as_string;
    OXTDeployArchitecture t_arch;

    if (!t_context -> ctxt -> ConvertToString(value, &t_value_as_string))
        return false;

    if (!OXTDeployMapArchitectureString(OXTNameGetString(key), t_arch))
        return false;

    if (!OXTDeployPushMinOSVersion(t_context -> params, t_arch, *t_value_as_string))
        return false;

    return true;
}

// What the command is given under p_key goes into x_path, x_text or x_lines. It can always be
// missing: that is empty. Where it can't be read as such a thing the command fails.

static bool OXTDeployFetchPath(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTAutoStringRef& x_path)
{
	OXTAutoStringRef t_path;
	if (!ctxt . CopyOptElementAsFilepath(p_array, p_key, false, &t_path))
		return false;
	x_path . Reset(*t_path);
	return true;
}

static bool OXTDeployFetchPaths(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTAutoArrayRef& x_paths)
{
	OXTAutoArrayRef t_paths;
	if (!ctxt . CopyOptElementAsFilepathArray(p_array, p_key, false, &t_paths))
		return false;
	x_paths . Reset(*t_paths);
	return true;
}

static bool OXTDeployFetchText(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTAutoStringRef& x_text)
{
	OXTAutoStringRef t_text;
	if (!ctxt . CopyOptElementAsString(p_array, p_key, false, &t_text))
		return false;
	x_text . Reset(*t_text);
	return true;
}

// (What the IDE lists is LF separated)
static bool OXTDeployFetchLines(OXTExecContext& ctxt, OXTArrayRef p_array, OXTNameRef p_key, OXTAutoArrayRef& x_lines)
{
	OXTAutoStringRef t_text;
	OXTAutoArrayRef t_lines;
	if (!ctxt . CopyOptElementAsString(p_array, p_key, false, &t_text) ||
		!OXTStringSplit(*t_text, OXTSTR("\n"), nil, kOXTStringOptionCompareExact, &t_lines))
		return false;
	x_lines . Reset(*t_lines);
	return true;
}

bool OXTDeployParameters::InitWithArray(OXTExecContext &ctxt, OXTArrayRef p_array)
{
	if (!OXTDeployFetchPath(ctxt, p_array, OXTNAME("engine_ppc"), engine_ppc) ||
		!OXTDeployFetchPath(ctxt, p_array, OXTNAME("engine_x86"), engine_x86))
		return false;
	
	// (Where it is the only one, it has to be there)
	if (OXTStringIsEmpty(*engine_ppc) && OXTStringIsEmpty(*engine_x86))
	{
		OXTAutoStringRef t_engine;
		if (!ctxt.CopyElementAsFilepath(p_array, OXTNAME("engine"), false, &t_engine))
			return false;
		engine . Reset(*t_engine);
	}
	
	if (!OXTDeployFetchPath(ctxt, p_array, OXTNAME("stackfile"), stackfile) ||
		!OXTDeployFetchPaths(ctxt, p_array, OXTNAME("auxiliary_stackfiles"), auxiliary_stackfiles) ||
		!OXTDeployFetchLines(ctxt, p_array, OXTNAME("externals"), externals) ||
		!OXTDeployFetchText(ctxt, p_array, OXTNAME("startup_script"), startup_script) ||
		!OXTDeployFetchLines(ctxt, p_array, OXTNAME("redirects"), redirects) ||
		!OXTDeployFetchPath(ctxt, p_array, OXTNAME("appicon"), app_icon) ||
		!OXTDeployFetchPath(ctxt, p_array, OXTNAME("docicon"), doc_icon) ||
		!OXTDeployFetchPath(ctxt, p_array, OXTNAME("manifest"), manifest) ||
		!OXTDeployFetchPath(ctxt, p_array, OXTNAME("payload"), payload) ||
		!OXTDeployFetchPath(ctxt, p_array, OXTNAME("spill"), spill))
		return false;
	
	OXTAutoStringRef t_output;
	if (!ctxt.CopyElementAsFilepath(p_array, OXTNAME("output"), false, &t_output))
		return false;
	output . Reset(*t_output);
	
	OXTAutoArrayRef t_version;
	if (!ctxt.CopyOptElementAsArray(p_array, OXTNAME("version"), false, &t_version))
		return false;
	version_info . Reset(*t_version);

    // AL-2015-02-10: [[ Standalone Inclusions ]] Fetch the resource mappings, if any.
    // SN-2015-02-16: [[ iOS Font mapping ]] Read the fontmappings options from the deploy parameters.
    if (!OXTDeployFetchLines(ctxt, p_array, OXTNAME("library"), library) ||
        !OXTDeployFetchLines(ctxt, p_array, OXTNAME("fontmappings"), fontmappings))
        return false;

    // The 'min_os_version' is either a string or an array. If it is a string then
    // it encodes the version against the 'Unknown' architecture which is interpreted
    // by the deploy command to mean all architectures. Otherwise, the keys in the
    // array are assumed to be architecture names and each is pushed on the array.
    // If the 'min_os_version' is empty, then no change is brought to the binaries.
    // If multiple entries are present, then the 'unknown' mapping is used for any
    // architecture not explicitly specified. The current architecture strings that are
    // known are:
    //   i386, x86-64, armv6, armv7, armv7s, arm64, ppc, ppc64
    // The empty string is taken to be 'unknown'.
    OXTAutoArrayRef t_min_os_versions;
    if (!ctxt . CopyOptElementAsArray(p_array, OXTNAME("min_os_version"), false, &t_min_os_versions))
        return false;

    // SN-2015-02-04: [[ Merge-6.7.2 ]] If the array is empty, try to convert to a string.
    if (!OXTArrayIsEmpty(*t_min_os_versions))
    {
        OXTDeployArrayApplyCallbackContext t_context;
        t_context . ctxt = &ctxt;
        t_context . params = this;

        if (!OXTArrayApply(*t_min_os_versions, OXTDeployGetArchitectures, (void*)&t_context))
            return false;
    }
    else
    {
        OXTAutoStringRef t_min_os_version;
        if (!OXTDeployFetchText(ctxt, p_array, OXTNAME("min_os_version"), t_min_os_version))
            return false;
        
        if (!OXTStringIsEmpty(*t_min_os_version) &&
            !OXTDeployPushMinOSVersion(this, kOXTDeployArchitecture_Unknown, *t_min_os_version))
            return false;
    }
	
	if (!OXTDeployFetchPaths(ctxt, p_array, OXTNAME("modules"), modules))
		return false;
    
    OXTAutoStringRef t_architectures_string;
    if (!ctxt.CopyOptElementAsString(p_array, OXTNAME("architectures"), false, &t_architectures_string))
        return false;
    if (!OXTStringIsEmpty(*t_architectures_string))
    {
        // Split the string up into items
        OXTAutoProperListRef t_architectures;
        if (!OXTStringSplitByDelimiter(*t_architectures_string, OXTSTR(","), kOXTStringOptionCompareExact, &t_architectures))
            return false;
        
        // Process the architectures
        OXTValueRef t_architecture;
        for (uindex_t i = 0; i < OXTProperListGetLength(*t_architectures); i++)
        {
            // Fetch this item and make sure it is a string
            t_architecture = OXTProperListFetchElementAtIndex(*t_architectures, i);
            if (t_architecture == nil || OXTValueGetTypeCode(t_architecture) != kOXTValueTypeCodeString)
                return false;
            
            // Map it to an architecture ID
            OXTDeployArchitecture t_id;
            if (!OXTDeployMapArchitectureString((OXTStringRef)t_architecture, t_id))
                return false;
            
            // Append it to the list of desired architectures
            if (!architectures.Push(t_id))
                return false;
        }
    }
	
	// OXT-Beyond: a 'banner_class' element asked LiveCode's commercial and
	// professional licences for a trial build, with a banner and a time
	// limit. The licence is Community (the environment stack sets it), for
	// which LiveCode ignored it, so it is not read at all.
	
    
    return OXTDeployFetchText(ctxt, p_array, OXTNAME("uuid"), uuid);
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTDeployWriteDefinePrologueSection(const OXTDeployParameters& p_params, OXTDeployCapsuleRef p_capsule)
{
	// OXT-Beyond: the two timeouts were a trial build's (see
	// OXTIdeDeploy::exec_ctxt); a standalone has neither. The section keeps
	// its layout, so that standalones read it as before
	OXTCapsulePrologueSection t_prologue;
	t_prologue . banner_timeout = 0;
	t_prologue . program_timeout = 0;
	
	OXTDeployByteSwapRecord(true, "ll", &t_prologue, sizeof(t_prologue));
	
	return OXTDeployCapsuleDefine(p_capsule, kOXTCapsuleSectionTypePrologue, &t_prologue, sizeof(t_prologue));
}

static bool OXTDeployWriteDefineLicenseSection(const OXTDeployParameters& p_params, OXTDeployCapsuleRef p_capsule)
{
    // (What is written is written to memory, so a step can only fail for want of it)
    IO_handle t_stream_handle;
    t_stream_handle = OXTS_fakeopenwrite();
    if (t_stream_handle == nullptr)
        return OXTDeployThrow(kOXTDeployErrorNoMemory);
    
    bool t_success;
    t_success = IO_write_uint1((uint1)OXTlicenseparameters . license_class, t_stream_handle) == IO_NORMAL;
    
    if (t_success && OXTlicenseparameters . addons != nullptr)
    {
        t_success = IO_write_valueref_new(OXTlicenseparameters . addons, t_stream_handle) == IO_NORMAL;
    }
    
    //////////
    
    OXTAutoMallocPointer<void> t_buffer;
    size_t t_length = 0;
    if (t_success)
        t_success = OXTS_closetakingbuffer(t_stream_handle, &t_buffer, t_length) == IO_NORMAL;
    else
        OXTS_close(t_stream_handle);
    
    if (!t_success)
        return OXTDeployThrow(kOXTDeployErrorNoMemory);
    
    return OXTDeployCapsuleDefine(p_capsule,
								 kOXTCapsuleSectionTypeLicense,
								 *t_buffer,
								 uint32_t(t_length));
}

// This method generates the standalone specific capsule elements. This is
// just a Standalone Prologue section at the moment.
static bool OXTDeployWriteCapsuleDefineStandaloneSections(const OXTDeployParameters& p_params, OXTDeployCapsuleRef p_capsule)
{
	bool t_success;
	t_success = true;
	
	// First emit the prologue.
	if (t_success)
		t_success = OXTDeployWriteDefinePrologueSection(p_params, p_capsule);

    // Next emit the license info.
    if (t_success)
		t_success = OXTDeployWriteDefineLicenseSection(p_params, p_capsule);
	
	// OXT-Beyond: a trial build's banner stack came next; there is none
	
	return t_success;
}

static bool OXTDeployCapsuleDefineFromStackFile(OXTDeployCapsuleRef p_self, OXTStringRef p_filename, OXTDeployFileRef p_file, bool p_mainstack)
{
    OXTAutoDataRef t_contents;
    if (!OXTS_loadbinaryfile(p_filename, &t_contents))
        return OXTDeployThrow(p_mainstack ? kOXTDeployErrorNoStackfile : kOXTDeployErrorNoAuxStackfile);
    
    IO_handle t_stream = nil;
    t_stream = OXTS_fakeopen(OXTDataGetBytePtr(*t_contents),OXTDataGetLength(*t_contents));
    
    if (t_stream == nil)
        return OXTDeployThrow(kOXTDeployErrorNoMemory);
    
    bool t_script_only = OXTdispatcher -> streamstackisscriptonly(t_stream);
    OXTS_close(t_stream);
    
    OXTCapsuleSectionType t_type;
    if (p_mainstack)
    {
        if (t_script_only)
        {
            t_type = kOXTCapsuleSectionTypeScriptOnlyMainStack;
        }
        else
        {
            t_type = kOXTCapsuleSectionTypeMainStack;
        }
    }
    else
    {
        if (t_script_only)
        {
            t_type = kOXTCapsuleSectionTypeScriptOnlyAuxiliaryStack;
        }
        else
        {
            t_type = kOXTCapsuleSectionTypeAuxiliaryStack;
        }
    }
    
    return OXTDeployCapsuleDefineFromFile(p_self, t_type, p_file);
}

// The text at p_index, from 0, of a list that InitWithArray has made: all of them are there, so
// only for want of memory can it not be found
static bool OXTDeployFetchFromList(OXTArrayRef p_list, uindex_t p_index, OXTStringRef& r_text)
{
	OXTValueRef t_text;
	if (!OXTArrayFetchValueAtIndex(p_list, p_index + 1, t_text))
		return OXTDeployThrow(kOXTDeployErrorNoMemory);
	r_text = (OXTStringRef)t_text;
	return true;
}

// Each text of a list goes into the capsule, in a section of its own
static bool OXTDeployCapsuleDefineFromList(OXTDeployCapsuleRef p_self, OXTCapsuleSectionType p_type, OXTArrayRef p_list)
{
	for (uindex_t i = 0; i < OXTArrayGetCount(p_list); i++)
	{
		OXTStringRef t_text = nil;
		if (!OXTDeployFetchFromList(p_list, i, t_text) ||
			!OXTDeployCapsuleDefineString(p_self, p_type, t_text))
			return false;
	}
	return true;
}

// This method constructs and then writes out a capsule to the given output file.
// The capsule contents is derived from the deploy parameters structure.
// The offset in the file after writing is returned in x_offset.
bool OXTDeployWriteCapsule(const OXTDeployParameters& p_params, OXTDeployFileRef p_output, uint32_t& x_offset)
{
	bool t_success;
	t_success = true;

	// Open the stackfile.
	OXTDeployFileRef t_stackfile;
	t_stackfile = NULL;
	if (t_success && !OXTDeployFileOpen(*p_params . stackfile, kOXTOpenFileModeRead, t_stackfile))
		t_success = OXTDeployThrow(kOXTDeployErrorNoStackfile);

	// Open the spill file, if required
	OXTDeployFileRef t_spill;
	t_spill = NULL;
	if (t_success && !OXTStringIsEmpty(*p_params . spill) && !OXTDeployFileOpen(*p_params . spill, kOXTOpenFileModeCreate, t_spill))
		t_success = OXTDeployThrow(kOXTDeployErrorNoSpill);

	// First create our deployment capsule
	OXTAutoCustomPointer<OXTDeployCapsule, OXTDeployCapsuleDestroy> t_capsule;
	if (t_success)
		t_success = OXTDeployCapsuleCreate(&t_capsule);

	// Next, the first thing to do is to add the the header section.
	if (t_success)
		t_success = OXTDeployWriteCapsuleDefineStandaloneSections(p_params, *t_capsule);

	// Add any redirects
	if (t_success)
		t_success = OXTDeployCapsuleDefineFromList(*t_capsule, kOXTCapsuleSectionTypeRedirect, *p_params.redirects);

    ////////
    
    // AL-2015-02-10: [[ Standalone Inclusions ]] Add the resource mappings, if any.
    if (t_success)
        t_success = OXTDeployCapsuleDefineFromList(*t_capsule, kOXTCapsuleSectionTypeLibrary, *p_params.library);
    
    ////////
    
    // Add all the modules before the stacks, this is so that widgets can resolve
    // themselves on load.
    OXTAutoArray<OXTDeployFileRef> t_module_files;
	if (t_success)
		t_success = t_module_files . New(OXTArrayGetCount(*p_params . modules));
    if (t_success)
        for(uindex_t i = 0; i < OXTArrayGetCount(*p_params.modules) && t_success; i++)
        {
            OXTStringRef t_module_filename = nil;
            t_success = OXTDeployFetchFromList(*p_params .modules, i, t_module_filename);
			if (t_success && !OXTDeployFileOpen(t_module_filename, kOXTOpenFileModeRead, t_module_files[i]))
				t_success = OXTDeployThrow(kOXTDeployErrorNoModule);
            if (t_success)
                t_success = OXTDeployCapsuleDefineFromFile(*t_capsule, kOXTCapsuleSectionTypeModule, t_module_files[i]);
        }
    
    ////////
    
			
    // Add any font mappings
    if (t_success)
        t_success = OXTDeployCapsuleDefineFromList(*t_capsule, kOXTCapsuleSectionTypeFontmap, *p_params.fontmappings);

	// Now we add the main stack
	if (t_success)
		t_success = OXTDeployCapsuleDefineFromStackFile(*t_capsule, *p_params . stackfile, t_stackfile, true);

	// Now we add the auxillary stackfiles, if any
	OXTAutoArray<OXTDeployFileRef> t_aux_stackfiles;
	if (t_success)
        t_success = t_aux_stackfiles . New(OXTArrayGetCount(*p_params . auxiliary_stackfiles));
	if (t_success)
        for(uindex_t i = 0; i < OXTArrayGetCount(*p_params.auxiliary_stackfiles) && t_success; i++)
		{
			OXTStringRef t_filename = nil;
			t_success = OXTDeployFetchFromList(*p_params.auxiliary_stackfiles, i, t_filename);
			if (t_success && !OXTDeployFileOpen(t_filename, kOXTOpenFileModeRead, t_aux_stackfiles[i]))
				t_success = OXTDeployThrow(kOXTDeployErrorNoAuxStackfile);
			if (t_success)
                t_success = OXTDeployCapsuleDefineFromStackFile(*t_capsule, t_filename, t_aux_stackfiles[i], false);
		}

	// Now add the externals, if any
	if (t_success)
		t_success = OXTDeployCapsuleDefineFromList(*t_capsule, kOXTCapsuleSectionTypeExternal, *p_params.externals);
			
	// Now add the startup script, if any.
	if (t_success && (!OXTStringIsEmpty(*p_params . startup_script)))
		t_success = OXTDeployCapsuleDefineString(*t_capsule, kOXTCapsuleSectionTypeStartupScript, *p_params . startup_script);
    
	// Now a digest
	if (t_success)
		t_success = OXTDeployCapsuleChecksum(*t_capsule);

	// Finally the epilogue
	if (t_success)
		t_success = OXTDeployCapsuleDefine(*t_capsule, kOXTCapsuleSectionTypeEpilogue, nil, 0);

	// Now we write it
	if (t_success)
		t_success = OXTDeployCapsuleGenerate(*t_capsule, p_output, t_spill, x_offset);

	for(uindex_t i = 0; i < t_aux_stackfiles . Size(); i++)
		OXTDeployFileClose(t_aux_stackfiles[i]);
    for(uindex_t i = 0; i < t_module_files . Size(); i++)
        OXTDeployFileClose(t_module_files[i]);
	OXTDeployFileClose(t_spill);
	OXTDeployFileClose(t_stackfile);

	return t_success;
}

// This method writes out a project capsule. This consists of a length uint32_t
// followed by the capsule data. The size returned always falls on a 4-byte
// boundary.
bool OXTDeployWriteProject(const OXTDeployParameters& p_params, bool p_to_network, OXTDeployFileRef p_output, uint32_t p_output_offset, uint32_t& r_project_size)
{
	bool t_success;
	t_success = true;

	// A capsule struct is simply a uint32_t followed by the data
	uint32_t t_offset;
	t_offset = p_output_offset + sizeof(uint32_t);

	// First write the capsule to the output file, leaving room for the size field.
	// Note that a capsule is always a multiple of four bytes in length, so offset
	// will be rounded to a nice value.
	if (t_success)
		t_success = OXTDeployWriteCapsule(p_params, p_output, t_offset);

	// Work out the size of the capsule struct (including size field)
	uint32_t t_project_size;
	if (t_success)
		t_project_size = t_offset - p_output_offset;

	// Now write out the size field
	if (t_success)
	{
		uint32_t t_swapped_size;
		t_swapped_size = t_project_size;
		if (!OXTStringIsEmpty(*p_params . spill))
			t_swapped_size |= 1U << 31;
		OXTDeployByteSwap32(p_to_network, t_swapped_size); 
		t_success = OXTDeployFileWriteAt(p_output, &t_swapped_size, sizeof(uint32_t), p_output_offset);
	}

	// Return the project size 
	if (t_success)
		r_project_size = t_project_size;

	return t_success;
}

// This method writes out a payload capsule. This is a length uint32_t followed
// by the contents of the given file. The size returned always falls on a 4-byte
// boundary.
bool OXTDeployWritePayload(const OXTDeployParameters& p_params, bool p_to_network, OXTDeployFileRef p_output, uint32_t p_output_offset, uint32_t& r_payload_size)
{
	bool t_success;
	t_success = true;

	// First try to open the payload file
	OXTDeployFileRef t_payload;
	t_payload = nil;
	if (t_success && !OXTDeployFileOpen(*p_params . payload, kOXTOpenFileModeRead, t_payload))
		t_success = OXTDeployThrow(kOXTDeployErrorNoPayload);

	// Next measure the file to find out how big it is
	uint32_t t_payload_size;
	t_payload_size = 0;
	if (t_success)
		t_success = OXTDeployFileMeasure(t_payload, t_payload_size);

	// Now write out the uint32_t size field (including itself)
	if (t_success)
	{
		uint32_t t_swapped_size;
		t_swapped_size = t_payload_size + sizeof(uint32_t);
		OXTDeployByteSwap32(p_to_network, t_swapped_size);
		t_success = OXTDeployFileWriteAt(p_output, &t_swapped_size, sizeof(uint32_t), p_output_offset);
	}
	
	// Next copy across the payload data
	if (t_success)
		t_success = OXTDeployFileCopy(p_output, p_output_offset + sizeof(uint32_t), t_payload, 0, t_payload_size);

	// Return the actual payload size, including padding up to nearest 4 byte
	// boundary.
	if (t_success)
	{
		t_payload_size += sizeof(uint32_t);
		t_payload_size = (t_payload_size + 3) & ~3;
		r_payload_size = t_payload_size;
	}

	// Close any file that we open
	if (t_payload != nil)
		OXTDeployFileClose(t_payload);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

// What went wrong, if anything did. A step that had no memory for what it does has not always
// said more than that it failed, or what the step that it was part of could not do because of it.
static OXTDeployError OXTDeployCatchFrom(Exec_stat p_stat)
{
	OXTDeployError t_error;
	t_error = OXTDeployCatch();
	if (p_stat != ES_NORMAL && OXTNoMemoryIsWhy())
		return kOXTDeployErrorNoMemory;
	return t_error;
}

static void OXTDeploySetResult(OXTExecContext& ctxt, Exec_stat p_stat)
{
	OXTDeployError t_error;
	t_error = OXTDeployCatchFrom(p_stat);
	if (t_error != kOXTDeployErrorNone)
		ctxt . SetTheResultToCString(OXTDeployErrorToString(t_error));
	else
		ctxt . SetTheResultToEmpty();
}

OXTIdeDeploy::OXTIdeDeploy(void)
{
    m_platform = PLATFORM_NONE;
}

OXTIdeDeploy::~OXTIdeDeploy(void)
{
}

Parse_stat OXTIdeDeploy::parse(OXTScriptPoint& sp)
{
	Symbol_type t_type;
	if (sp . next(t_type) == PS_NORMAL && t_type == ST_ID)
	{
		if (sp . token_is_cstring("windows"))
			m_platform = PLATFORM_WINDOWS;
		else if (sp . token_is_cstring("linux"))
			m_platform = PLATFORM_LINUX;
		else if (sp . token_is_cstring("macosx"))
			m_platform = PLATFORM_MACOSX;
		else if (sp . token_is_cstring("ios"))
			m_platform = PLATFORM_IOS;
		else if (sp . token_is_cstring("android"))
			m_platform = PLATFORM_ANDROID;
		else if (sp . token_is_cstring("winmobile"))
			m_platform = PLATFORM_WINMOBILE;
		else if (sp . token_is_cstring("linuxmobile"))
			m_platform = PLATFORM_LINUXMOBILE;
		else if (sp . token_is_cstring("iosembedded"))
			m_platform = PLATFORM_IOS_EMBEDDED;
		else if (sp . token_is_cstring("androidembedded"))
			m_platform = PLATFORM_ANDROID_EMBEDDED;
		else if (sp . token_is_cstring("emscripten"))
			m_platform = PLATFORM_EMSCRIPTEN;
		else
			return PS_ERROR;
	}
	else
		return PS_ERROR;

	return sp . parseexp(False, True, &(&m_params));
}

void OXTIdeDeploy::exec_ctxt(OXTExecContext& ctxt)
{
    bool t_soft_error;
    t_soft_error = false;
    bool t_has_error;
    
    // Clear the result as we return an error there
	ctxt . SetTheResultToEmpty();
    
    OXTAutoArrayRef t_array;
    if (!ctxt . EvalExprAsArrayRef(*m_params, EE_UNDEFINED, &t_array))
        return;

    OXTDeployParameters t_params;
    t_has_error = !t_params.InitWithArray(ctxt, *t_array);
	
	// If platform is iOS and we are not Mac then error
#ifndef _MACOSX
	if (!t_has_error && (m_platform == PLATFORM_IOS || m_platform == PLATFORM_IOS_EMBEDDED))
	{
		ctxt . SetTheResultToCString("ios deployment not supported on this platform");
		t_soft_error = true;
        t_has_error = true;
	}
#endif

	// OXT-Beyond: LiveCode's evaluation licences built trials here: a
	// banner before the stack opened and a time limit after it, and its
	// commercial licences could ask for one with 'banner_class'. The
	// licence is Community, which never built one, so that is gone.
	
	// Now, if we are not licensed for a target, then its an error.
	bool t_is_licensed;
	t_is_licensed = false;
	
    if (!OXTStartupHasUI() && OXTlicenseparameters . license_class == kOXTLicenseClassCommunity)
        t_is_licensed = true;
	else if (m_platform == PLATFORM_WINDOWS)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToWindows) != 0;
	else if (m_platform == PLATFORM_MACOSX)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToMacOSX) != 0;
	else if (m_platform == PLATFORM_LINUX)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToLinux) != 0;
	else if (m_platform == PLATFORM_IOS)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToIOS) != 0;
	else if (m_platform == PLATFORM_ANDROID)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToAndroid) != 0;
	else if (m_platform == PLATFORM_IOS_EMBEDDED)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToIOSEmbedded) != 0;
	else if (m_platform == PLATFORM_ANDROID_EMBEDDED)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToAndroidEmbedded) != 0;
	else if (m_platform == PLATFORM_EMSCRIPTEN)
		t_is_licensed = (OXTlicenseparameters . deploy_targets & kOXTLicenseDeployToHTML5) != 0;

	if (!t_is_licensed)
	{
		ctxt . SetTheResultToCString("not licensed to deploy to target platform");
		t_soft_error = true;
		t_has_error = true;
	}
	
	uint32_t t_platform = PLATFORM_NONE;
	switch(m_platform)
	{
		case PLATFORM_MACOSX:
			t_platform = kOXTLicenseDeployToMacOSX;
			break;
		case PLATFORM_WINDOWS:
			t_platform = kOXTLicenseDeployToWindows;
			break;
		case PLATFORM_LINUX:
			t_platform = kOXTLicenseDeployToLinux;
			break;
		case PLATFORM_IOS:
			t_platform = kOXTLicenseDeployToIOS;
			break;
		case PLATFORM_ANDROID:
			t_platform = kOXTLicenseDeployToAndroid;
			break;
		case PLATFORM_IOS_EMBEDDED:
			t_platform = kOXTLicenseDeployToIOSEmbedded;
			break;
		case PLATFORM_ANDROID_EMBEDDED:
			t_platform = kOXTLicenseDeployToAndroidEmbedded;
			break;
		case PLATFORM_EMSCRIPTEN:
			t_platform = kOXTLicenseDeployToHTML5;
			break;
	}
	
	if (!t_has_error)
	{
		// Pass the deploy parameters through any stack security related steps.
		if (!OXTStackSecurityPreDeploy(t_platform, t_params))
		{
			t_soft_error = true;
			t_has_error = true;
		}
	}
	
	if (!t_has_error)
	{
		Exec_stat t_stat;
		t_stat = ES_NORMAL;
		if (m_platform == PLATFORM_WINDOWS)
			t_stat = OXTDeployToWindows(t_params);
		else if (m_platform == PLATFORM_LINUX)
			t_stat = OXTDeployToLinux(t_params);
		else if (m_platform == PLATFORM_MACOSX)
			t_stat = OXTDeployToMacOSX(t_params);
		else if (m_platform == PLATFORM_IOS)
			t_stat = OXTDeployToIOS(t_params, false);
		else if (m_platform == PLATFORM_ANDROID)
			t_stat = OXTDeployToAndroid(t_params);
		else if (m_platform == PLATFORM_IOS_EMBEDDED)
			t_stat = OXTDeployToIOS(t_params, true);
		else if (m_platform == PLATFORM_EMSCRIPTEN)
			t_stat = OXTDeployToEmscripten(t_params);
		
		OXTDeploySetResult(ctxt, t_stat);
    }
    
    if (t_has_error && !t_soft_error)
        ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

OXTIdeSign::OXTIdeSign(void)
{
    m_platform = PLATFORM_NONE;
}

OXTIdeSign::~OXTIdeSign(void)
{
}

Parse_stat OXTIdeSign::parse(OXTScriptPoint& sp)
{
	Symbol_type t_type;

	if (sp . next(t_type) == PS_NORMAL && t_type == ST_ID)
	{
		if (sp . token_is_cstring("windows"))
			m_platform = PLATFORM_WINDOWS;
		else if (sp . token_is_cstring("linux"))
			m_platform = PLATFORM_LINUX;
		else if (sp . token_is_cstring("macosx"))
			m_platform = PLATFORM_MACOSX;
		else
			return PS_ERROR;
	}
	else
		return PS_ERROR;

	return sp . parseexp(False, True, &(&m_params));
}

void OXTIdeSign::exec_ctxt(OXTExecContext &ctxt)
{
	// Clear the result as we return an error there
	ctxt . SetTheResultToEmpty();

    OXTAutoArrayRef t_array;
    if (!ctxt . EvalExprAsArrayRef(*m_params, EE_UNDEFINED, &t_array))
        return;
    OXTDeploySignParameters t_params;

	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsString(*t_array, OXTNAME("passphrase"), false, t_params.passphrase))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsFilepath(*t_array, OXTNAME("certificate"), false, t_params.certificate))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsFilepath(*t_array, OXTNAME("privatekey"), false, t_params.privatekey))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsFilepath(*t_array, OXTNAME("certstore"), false, t_params.certstore))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsString(*t_array, OXTNAME("timestamper"), false, t_params.timestamper))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsString(*t_array, OXTNAME("description"), false, t_params.description))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsString(*t_array, OXTNAME("url"), false, t_params.url))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyElementAsFilepath(*t_array, OXTNAME("input"), false, t_params.input))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyElementAsFilepath(*t_array, OXTNAME("output"), false, t_params.output))
			ctxt . Throw();
	
	if (!ctxt . HasError())
		if (!OXTValueIsEmpty(t_params . certstore) && (!OXTValueIsEmpty(t_params . certificate) || !OXTValueIsEmpty(t_params . privatekey)))
			ctxt . Throw();

	if (!ctxt . HasError())
		if (OXTValueIsEmpty(t_params . certstore) && (OXTValueIsEmpty(t_params . certificate) || OXTValueIsEmpty(t_params . privatekey)))
			ctxt . Throw();

	bool t_can_sign;
	t_can_sign = true;
	if (!ctxt . HasError() && !InitSSLCrypt())
	{
		ctxt . SetTheResultToCString("could not initialize SSL");
		t_can_sign = false;
	}

	if (t_can_sign && !ctxt . HasError())
	{
		bool t_signed;
		t_signed = true;
		if (m_platform == PLATFORM_WINDOWS)
		{
			// (who sends for the time stamp)
			OXTScriptCaller t_caller(ctxt);
			t_signed = OXTDeploySignWindows(t_params);
		}

		OXTDeploySetResult(ctxt, t_signed ? ES_NORMAL : ES_ERROR);
	}

	return;
}

////////////////////////////////////////////////////////////////////////////////

OXTIdeDiet::OXTIdeDiet(void)
{
    m_platform = PLATFORM_NONE;
}

OXTIdeDiet::~OXTIdeDiet(void)
{
}

Parse_stat OXTIdeDiet::parse(OXTScriptPoint& sp)
{
	Symbol_type t_type;

	if (sp . next(t_type) == PS_NORMAL && t_type == ST_ID)
	{
		if (sp . token_is_cstring("windows"))
			m_platform = PLATFORM_WINDOWS;
		else if (sp . token_is_cstring("linux"))
			m_platform = PLATFORM_LINUX;
		else if (sp . token_is_cstring("macosx"))
			m_platform = PLATFORM_MACOSX;
		else
			return PS_ERROR;
	}
	else
		return PS_ERROR;

	return sp . parseexp(False, True, &(&m_params));
}

void OXTIdeDiet::exec_ctxt(OXTExecContext& ctxt)
{
	// Clear the result as we return an error there
	ctxt . SetTheResultToEmpty();
    
    OXTAutoArrayRef t_array;
    if (!ctxt . EvalExprAsArrayRef(*m_params, EE_UNDEFINED, &t_array))
        return;

	OXTDeployDietParameters t_params;

	if (!ctxt . HasError())
		if (!ctxt.CopyElementAsFilepath(*t_array, OXTNAME("input"), false, &t_params.input))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyElementAsFilepath(*t_array, OXTNAME("output"), false, &t_params.output))
            ctxt . Throw();	
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsBoolean(*t_array, OXTNAME("keep_x86"), false, &t_params.keep_x86))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsBoolean(*t_array, OXTNAME("keep_x86_64"), false, &t_params.keep_x86_64))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsBoolean(*t_array, OXTNAME("keep_ppc"), false, &t_params.keep_ppc))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsBoolean(*t_array, OXTNAME("keep_ppc64"), false, &t_params.keep_ppc64))
			ctxt . Throw();
	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsBoolean(*t_array, OXTNAME("keep_arm"), false, &t_params.keep_arm))
			ctxt . Throw();

	if (!ctxt . HasError())
		if (!ctxt.CopyOptElementAsBoolean(*t_array, OXTNAME("keep_debug_symbols"), false, &t_params.keep_debug_symbols))
			ctxt . Throw();

	if (!ctxt . HasError())
	{
		Exec_stat t_stat;
		t_stat = ES_NORMAL;
		if (m_platform == PLATFORM_MACOSX)
			t_stat = OXTDeployDietMacOSX(t_params);
		
		OXTDeploySetResult(ctxt, t_stat);
	}
}

////////////////////////////////////////////////////////////////////////////////

OXTIdeDmgDump::OXTIdeDmgDump(void)
{
}

OXTIdeDmgDump::~OXTIdeDmgDump(void)
{
}

Parse_stat OXTIdeDmgDump::parse(OXTScriptPoint& sp)
{
	return sp . parseexp(False, True, &(&m_filename));
}

void OXTIdeDmgDump::exec_ctxt(OXTExecContext &ctxt)
{
	// Clear the result as we return an error there
	ctxt . SetTheResultToEmpty();

    OXTAutoStringRef t_string;
    if (!ctxt . EvalExprAsStringRef(*m_filename, EE_UNDEFINED, &t_string))
        return;

    // (What a disk image holds was never written anywhere that a script can
    // read: the command does nothing with a file name that is one)
}

////////////////////////////////////////////////////////////////////////////////

OXTIdeDmgBuild::OXTIdeDmgBuild(void)
{
}

OXTIdeDmgBuild::~OXTIdeDmgBuild(void)
{
}

Parse_stat OXTIdeDmgBuild::parse(OXTScriptPoint& sp)
{
	if (sp . parseexp(False, True, &(&m_items)) != PS_NORMAL)
		return PS_ERROR;
	if (sp . skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
		return PS_ERROR;
	if (sp . parseexp(False, True, &(&m_filename)) != PS_NORMAL)
		return PS_ERROR;
	return PS_NORMAL;
}

void OXTIdeDmgBuild::exec_ctxt(OXTExecContext& ctxt)
{
    // Clear the result as we return an error there
	ctxt . SetTheResultToEmpty();

	/////////

    OXTAutoArrayRef t_array;
    if (!ctxt . EvalExprAsArrayRef(*m_items, EE_UNDEFINED, &t_array))
        return;
    
    if (!OXTArrayIsSequence(*t_array))
    {
        ctxt . Throw();
        return;
    }

    // (No disk image was ever made here: whatever it is given, the command
    // ends in an error, as it always did)
    ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

OXTIdeExtract::OXTIdeExtract(void)
{
}

OXTIdeExtract::~OXTIdeExtract(void)
{
}

// _internal extract x y from z
Parse_stat OXTIdeExtract::parse(OXTScriptPoint& sp)
{
	if (sp . parseexp(False, True, &(&m_segment_name)) != PS_NORMAL)
		return PS_ERROR;
	if (sp . parseexp(False, True, &(&m_section_name)) != PS_NORMAL)
		return PS_ERROR;
	if (sp . skip_token(SP_FACTOR, TT_FROM, PT_FROM) != PS_NORMAL)
		return PS_ERROR;
	if (sp . parseexp(False, True, &(&m_filename)) != PS_NORMAL)
		return PS_ERROR;
	
	return PS_NORMAL;
}

void OXTIdeExtract::exec_ctxt(OXTExecContext& ctxt)
{
	
	OXTAutoStringRef t_segment;
    if (!ctxt . EvalExprAsStringRef(*m_segment_name, EE_IDE_EXTRACT_BADSEGMENT, &t_segment))
        return;
	
	OXTAutoStringRef t_section;
    if (!ctxt . EvalExprAsStringRef(*m_section_name, EE_IDE_EXTRACT_BADSECTION, &t_section))
        return;
	
	OXTAutoStringRef t_filename;
    if (!ctxt . EvalExprAsStringRef(*m_filename, EE_IDE_EXTRACT_BADFILENAME, &t_filename))
        return;

	OXTAutoMallocPointer<void> t_data;
	uint32_t t_data_size;
    Exec_stat t_stat;
    t_stat = OXTDeployExtractMacOSX(*t_filename, *t_segment, *t_section, &t_data, t_data_size);
    if (t_stat == ES_NORMAL)
    {
        OXTAutoStringRef t_string;
        if (!OXTStringCreateWithNativeChars((const char_t*)*t_data, t_data_size, &t_string))
        {
            ctxt . Throw();
            return;
        }
        ctxt . SetItToValue(*t_string);
    }
    else if (OXTDeployCatchFrom(t_stat) == kOXTDeployErrorNoMemory)
        ctxt . LegacyThrow(EE_NO_MEMORY);
    else
    {
        // Nothing in it is the answer. (The error would be the next command's, if it
        // had not been taken here)
        ctxt . SetItToEmpty();
    }
}

////////////////////////////////////////////////////////////////////////////////
