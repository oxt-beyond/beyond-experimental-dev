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


#include "dispatch.h"
#include "stack.h"
#include "tooltip.h"
#include "card.h"
#include "field.h"
#include "button.h"
#include "image.h"
#include "aclip.h"
#include "vclip.h"
#include "stacklst.h"
#include "oxterror.h"
#include "hc.h"
#include "util.h"
#include "param.h"
#include "statemnt.h"
#include "funcs.h"
#include "magnify.h"
#include "sellst.h"
#include "undolst.h"
#include "styledtext.h"
#include "property.h"
#include "osspec.h"

#include "system.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "securemode.h"
#include "startup.h"
#include "engine-settings.h"
#include "license.h"
#include "mode.h"
#include "oxtbuild.h"
#include "deploy.h"
#include "capsule.h"
#include "mode_standalone.h"
#include "player.h"
#include "internal.h"

#include "resolution.h"
#include "libscript/script.h"
#include <libscript/script-auto.h>

////////////////////////////////////////////////////////////////////////////////
//
//  Globals specific to STANDALONE mode
//

#if defined(_WINDOWS)
#pragma section(".project", read, discard)
__declspec(allocate(".project")) volatile OXTCapsuleInfo OXTcapsule = {0, {0, 0, 0}};
#elif defined(_LINUX)
__attribute__((section(".project"))) volatile OXTCapsuleInfo OXTcapsule = {0, {0, 0, 0}};
#elif defined(_MACOSX)
__attribute__((section("__PROJECT,__project"))) volatile OXTCapsuleInfo OXTcapsule = {0, {0, 0, 0}};
#elif defined(TARGET_SUBPLATFORM_ANDROID)
__attribute__((section(".project"))) volatile OXTCapsuleInfo OXTcapsule = {0, {0, 0, 0}};
#elif defined(__EMSCRIPTEN__)
volatile OXTCapsuleInfo OXTcapsule = {0, {0, 0, 0}};
#endif

const volatile OXTCapsuleInfo& OXTStandaloneGetCapsuleInfo(void)
{
	return OXTcapsule;
}

////////////////////////////////////////////////////////////////////////////////
//
//  Property tables specific to STANDALONE mode
//

OXTPropertyTable OXTProperty::kModePropertyTable =
{
	0,
	nil,
};

////////////////////////////////////////////////////////////////////////////////
//
//  What the capsule of a standalone holds. (How a standalone starts with it is in
//  mode_standalone_startup.cpp, mode_standalone_startup-android.cpp and em-standalone-startup.cpp.)
//

extern IO_stat readheader(IO_handle& stream, char *version);

bool OXTStandaloneCapsuleReadString(IO_handle p_stream, uint32_t p_length, OXTStringRef &r_string)
{
	bool t_success;
	t_success = true;
	
	char *t_cstring;
	t_cstring = nil;
	
	if (t_success)
		t_success = OXTMemoryAllocate(p_length, t_cstring);
	
	if (t_success)
		t_success = IO_read(t_cstring, p_length, p_stream) == IO_NORMAL;
	
	if (t_success)
		t_success = OXTStringCreateWithCString(t_cstring, r_string);
	
	if (t_cstring != nil)
		OXTMemoryDeallocate(t_cstring);
	
	return t_success;
}

bool OXTStandaloneCapsuleCallback(void *p_self, const uint8_t *p_digest, OXTCapsuleSectionType p_type, uint32_t p_length, IO_handle p_stream)
{
	OXTStandaloneCapsuleInfo *self;
	self = static_cast<OXTStandaloneCapsuleInfo *>(p_self);
	
	// If we've already seen the epilogue, we are done.
	if (self -> done)
	{
		OXTScriptResultSet("unexpected data encountered");
		return false;
	}

	switch(p_type)
	{
	case kOXTCapsuleSectionTypeEpilogue:
		self -> done = true;
		break;

	case kOXTCapsuleSectionTypePrologue:
	{
		// OXT-Beyond: the prologue holds a trial build's banner time and
		// time limit, which LiveCode's evaluation licences wrote. OXT-Beyond
		// builds no trials (both are 0), so they are read past
		OXTCapsulePrologueSection t_prologue;
		if (IO_read(&t_prologue, sizeof(t_prologue), p_stream) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read standalone prologue");
			return false;
		}
	}
	break;

	case kOXTCapsuleSectionTypeRedirect:
	{
		char *t_redirect;
		t_redirect = new (nothrow) char[p_length];
		if (IO_read(t_redirect, p_length, p_stream) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read redirect ref");
			return false;
		}
		

		delete[] t_redirect;
	}
	break;
            
    case kOXTCapsuleSectionTypeFontmap:
    {
        char *t_fontmap;
        t_fontmap = new (nothrow) char[p_length];
        if (IO_read(t_fontmap, p_length, p_stream) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read fontmap");
            return false;
        }
        
        
        delete[] t_fontmap;
    }
    break;
        
	case kOXTCapsuleSectionTypeMainStack:
		if (OXTdispatcher -> readstartupstack(p_stream, self -> stack) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read standalone stack");
			return false;
		}
		
		// MW-2012-10-25: [[ Bug ]] Make sure we set these to the main stack so that
		//   the startup script and such work.
		OXTDefaultStackSetForGood(self -> stack);
	break;
            
    case kOXTCapsuleSectionTypeScriptOnlyMainStack:
        if (OXTdispatcher -> readscriptonlystartupstack(p_stream, p_length, self -> stack) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read standalone stack");
            return false;
        }
            
        // MW-2012-10-25: [[ Bug ]] Make sure we set these to the main stack so that
        //   the startup script and such work.
        OXTDefaultStackSetForGood(self -> stack);
        break;
            
	case kOXTCapsuleSectionTypeExternal:
	{
		OXTAutoStringRef t_external_str;
        OXTAutoStringRef t_resolved_external_str;
		if (!OXTStandaloneCapsuleReadString(p_stream, p_length, &t_external_str) ||
            !OXTStringFormat(&t_resolved_external_str,
                            "./%@",
                            *t_external_str))
		{
			OXTScriptResultSet("failed to read external ref");
			return false;
		}
		
		if (!OXTdispatcher -> loadexternal(*t_resolved_external_str))
		{
            OXTAutoStringRef t_error;
            if (!OXTStringFormat(&t_error, "failed to load external: %@", *t_external_str))
                OXTScriptResultSet("failed to load external");
            else
                OXTScriptResultSetValue(*t_error);
			return false;
		}
	}
	break;

    // AL-2015-02-10: [[ Standalone Inclusions ]] Fetch a resource mapping and add it to the array stored in OXTdispatcher.
    case kOXTCapsuleSectionTypeLibrary:
    {
		OXTAutoStringRef t_mapping_str;
		if (!OXTStandaloneCapsuleReadString(p_stream, p_length, &t_mapping_str))
        {
            OXTScriptResultSet("failed to read library mapping");
            return false;
        }
        
        OXTdispatcher -> addlibrarymapping(*t_mapping_str);
    }
        break;
            
	case kOXTCapsuleSectionTypeStartupScript:
	{
		OXTAutoStringRef t_script_str;
		if (!OXTStandaloneCapsuleReadString(p_stream, p_length, &t_script_str))
		{
			OXTScriptResultSet("failed to read startup script");
			return false;
		}

		// Execute the startup script at this point since we have loaded
		// all stacks.
		self -> stack -> domess(*t_script_str);
	}
	break;
			
    case kOXTCapsuleSectionTypeAuxiliaryStack:
    {
        OXTStack *t_aux_stack;
        const char *t_result;
        if (OXTdispatcher -> trytoreadbinarystack(kOXTEmptyString,
                                                 kOXTEmptyString,
                                                 p_stream, nullptr,
                                                 t_aux_stack, t_result) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read auxillary stack");
            return false;
        }
        OXTdispatcher -> processstack(kOXTEmptyString, t_aux_stack);
    }
        break;

    case kOXTCapsuleSectionTypeScriptOnlyAuxiliaryStack:
    {
        OXTStack *t_aux_stack;
        const char *t_result;
        if (OXTdispatcher -> trytoreadscriptonlystackofsize(kOXTEmptyString,
                                                           p_stream,
                                                           p_length,
                                                           nullptr,
                                                           t_aux_stack,
                                                           t_result)
            != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read auxillary stack");
            return false;
        }
        OXTdispatcher -> processstack(kOXTEmptyString, t_aux_stack);
    }
    break;
            
    case kOXTCapsuleSectionTypeModule:
    {
		OXTAutoByteArray t_module_data;
		if (!t_module_data.New(p_length))
		{
			OXTScriptResultSet("out of memory");
			return false;
		}
		
        if (IO_read(t_module_data.Bytes(), p_length, p_stream) != IO_NORMAL)
        {
            OXTScriptResultSet("failed to read module");
            return false;
        }
        
        // This section is raw file data either a module or a name to resolve which should
        // have been added as a builtin
        bool t_is_module = true;
        if (p_length >= 4 &&
            !(t_module_data.Bytes()[0] == 'L' &&
            t_module_data.Bytes()[1] == 'C' &&
            t_module_data.Bytes()[2] == ((kOXTScriptCurrentModuleVersion >> 0) & 0xFF) &&
            t_module_data.Bytes()[3] == ((kOXTScriptCurrentModuleVersion >> 8) & 0xFF)))
        {
            t_is_module = false;
        }
        
        OXTAutoScriptModuleRefArray t_modules;
        OXTScriptModuleRef t_main;
        
        if (t_is_module)
        {
            OXTAutoValueRefBase<OXTStreamRef> t_stream;
            if (!OXTMemoryInputStreamCreate(t_module_data.Bytes(),
                                           p_length, &t_stream))
            {
                OXTScriptResultSet("out of memory");
                return false;
            }
            
            if (!OXTScriptCreateModulesFromStream(*t_stream, t_modules))
            {
                OXTAutoErrorRef t_error;
                if (OXTErrorCatch(&t_error))
                    OXTScriptResultSetValue(OXTErrorGetMessage(*t_error));
                else
                    OXTScriptResultSet("out of memory");
                
                return false;
            }
            
            t_main = t_modules[0];
        }
        else
        {
            OXTNewAutoNameRef t_name;
            if (!OXTNameCreateWithNativeChars(t_module_data.Bytes(), p_length, &t_name))
            {
                OXTScriptResultSet("out of memory");
                return false;
            }
            
            if (!OXTScriptLookupModule(*t_name, t_main))
            {
                // (What is longer than a name can be is a file that is no module)
                OXTAutoStringRef t_reason;
                if (p_length > 255)
                    OXTScriptResultSet("not a module");
                else if (OXTStringFormat(&t_reason, "unknown module '%@'", *t_name))
                    OXTScriptResultSetValue(*t_reason);
                else
                    OXTScriptResultSet("out of memory");
                return false;
            }
            
            if (!t_modules.Push(t_main))
            {
                OXTScriptResultSet("out of memory");
                return false;
            }
        }
        
        OXTAutoStringRef t_module_resources;
        if (!OXTStringFormat(&t_module_resources, "%@/resources",
                            OXTScriptGetNameOfModule(t_main)))
        {
            OXTScriptResultSet("out of memory");
            return false;
        }

        OXTAutoStringRef t_resources_path;
        OXTAutoStringRef t_resolved_path;
        if (OXTdispatcher -> fetchlibrarymapping(*t_module_resources,
                                                &t_resources_path))
        {
            // Resolve the relative path
            if (OXTStringBeginsWith(*t_resources_path, OXTSTR("./"),
                                   kOXTStringOptionCompareExact) && OXTStartupGetEnginePath())
            {
                uindex_t t_last_slash_index;
                // On Android, we need to substitute in the whole path of the engine so
                // that the apk path resolution works
#ifndef TARGET_SUBPLATFORM_ANDROID
                if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash_index))
#endif
                    t_last_slash_index = OXTStringGetLength(OXTStartupGetEnginePath());
                
                OXTRange t_range;
                t_range = OXTRangeMake(0, t_last_slash_index);
                if (!OXTStringFormat(&t_resolved_path, "%*@/%@", &t_range, OXTStartupGetEnginePath(), *t_resources_path))
                {
                    OXTScriptResultSet("out of memory");
                    return false;
                }
            }
            else
                t_resolved_path = *t_resources_path;
            
#ifdef _MACOSX
            // As we are in a standalone we need to redirect the path on macOS to Resources/_MacOS
            extern bool OXTS_apply_redirect(OXTStringRef p_path, bool p_is_file, OXTStringRef& r_redirected);
            OXTAutoStringRef t_redirected_path;
            if (OXTS_apply_redirect(*t_resolved_path, false, &t_redirected_path))
            {
                t_resolved_path.Reset(*t_redirected_path);
            }
#endif
        }
        
        extern void OXTEngineAddExtensionsFromModulesArray(OXTAutoScriptModuleRefArray&, OXTStringRef, OXTStringRef&);
        
        OXTAutoStringRef t_error;
        OXTEngineAddExtensionsFromModulesArray(t_modules, *t_resolved_path, &t_error);
        if (*t_error != nullptr)
        {
            OXTScriptResultSetValue(*t_error);
            return false;
        }
    }
    break;

	case kOXTCapsuleSectionTypeDigest:
		uint8_t t_read_digest[16];
		if (IO_read(t_read_digest, 16, p_stream) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read standalone checksum");
			return false;
		}
		if (memcmp(t_read_digest, p_digest, 16) != 0)
		{
			OXTScriptResultSet("standalone checksum mismatch");
			return false;
		}
		break;
    
    case kOXTCapsuleSectionTypeLicense:
    {
        uint8_t t_class;
        OXTAutoValueRef t_addons;
        if (IO_read(&t_class, 1, p_stream) != IO_NORMAL ||
            (p_length > 1 && IO_read_valueref_new(&t_addons, p_stream) != IO_NORMAL))
        {
            OXTScriptResultSet("failed to read license");
            return false;
        }
        
        OXTlicenseparameters.license_class = (OXTLicenseClass)t_class;

        if (t_addons.IsSet())
        {
            OXTValueAssign(OXTlicenseparameters . addons, static_cast<OXTArrayRef>(*t_addons));
        }
        
    }
    break;
			
	case kOXTCapsuleSectionTypeBanner:
	{
		// OXT-Beyond: a trial build's banner stack. OXT-Beyond writes none;
		// one in a standalone is read past and not shown
		void *t_data;
		if (OXTMemoryAllocate(p_length, t_data))
		{
			bool t_read = IO_read(t_data, p_length, p_stream) == IO_NORMAL;
			OXTMemoryDeallocate(t_data);
			if (!t_read)
			{
				OXTScriptResultSet("failed to read banner stack");
				return false;
			}
		}
		else
		{
			OXTScriptResultSet("out of memory");
			return false;
		}
	}
	break;
	
	default:
		OXTScriptResultSet("unrecognized section encountered");
		return false;
	}
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////
//
//  Implementation of mode hooks for STANDALONE mode.
//

// In standalone mode, the standalone stack built into the engine cannot
// be saved.
IO_stat OXTModeCheckSaveStack(OXTStack *sptr, const OXTStringRef p_filename)
{
	if (sptr == OXTdispatcher -> getstacks())
	{
		OXTScriptResultSet("can't save into standalone");
		return IO_ERROR;
	}

	return IO_NORMAL;
}

// In standalone mode, we say what went wrong.
void OXTModeGetStartupErrorMessage(OXTStringRef p_reason, OXTStringRef& r_caption, OXTStringRef& r_text)
{
	r_caption = OXTValueRetain(OXTSTR("Initialization Error"));
	r_text = OXTValueRetain(p_reason);
}

OXTStatement *OXTModeNewCommand(int2 which)
{
	return NULL;
}

OXTExpression *OXTModeNewFunction(int2 which)
{
	return NULL;
}

bool OXTModeShouldQueueOpeningStacks(void)
{
	return OXTscreen == NULL;
}

Window OXTModeGetParentWindow(void)
{
	Window t_window;
	t_window = OXTDefaultStackGet() -> getwindow();
	if (t_window == NULL && OXTTopStackGet() != nil)
		t_window = OXTTopStackGet() -> getwindow();
	return t_window;
}

void OXTModeQueueEvents(void)
{
}

void OXTModeActivateIme(OXTStack *p_stack, bool p_activate)
{
	OXTscreen -> activateIME(p_activate);
}

void OXTModeConfigureIme(OXTStack *p_stack, bool p_enabled, int32_t x, int32_t y)
{
	if (!p_enabled)
		OXTscreen -> clearIME(p_stack -> getwindow());
    else
        OXTscreen -> configureIME(x, y);
}

void OXTModeFinalize(void)
{
    
}

////////////////////////////////////////////////////////////////////////////////
//
//  Implementation of remote dialog methods
//
