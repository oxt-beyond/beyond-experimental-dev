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
#include "currentstacks.h"
#include "messagepath.h"
#include "engine-settings.h"
#include "exec.h"
#include "variable.h"
#include "util.h"
#include "saveprops.h"
#include "mode.h"
#include "securemode.h"
#include "startup.h"
#include "dispatch.h"
#include "stacklst.h"
#include "stack.h"
#include "closedstacks.h"
#include "card.h"
#include "tooltip.h"
#include "osspec.h"
#include "redraw.h"
#include "socket_list.h"
#include "system.h"
#include "font.h"
#include "debug.h"
#include "eventqueue.h"
#include "uidc.h"
#include "hooks.h"
#include "param.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

static uint2 nvars;

static void create_var(OXTStringRef p_var)
{
	OXTAutoStringRef t_vname;
	/* UNCHECKED */ OXTStringFormat(&t_vname, "$%d", nvars++);
	
	OXTVariable *tvar;
	OXTNewAutoNameRef t_name;
	/* UNCHECKED */ OXTNameCreate(*t_vname, &t_name);
	/* UNCHECKED */ OXTVariable::ensureglobal(*t_name, tvar);
	tvar->setvalueref(p_var);
	
	OXTStartupAddStack(p_var);
}

static void create_var(uint4 p_v)
{
	OXTVariable *tvar;
	/* UNCHECKED */ OXTVariable::ensureglobal(OXTNAME("$#"), tvar);
	tvar->setnvalue(p_v);
}

////////////////////////////////////////////////////////////////////////////////

// The commands and functions that only phones have (mblhandlers.cpp)
extern bool OXTIsPlatformMessage(OXTNameRef name);
extern bool OXTHandlePlatformMessage(OXTNameRef name, OXTParameter *parameters, Exec_stat& r_result);
static OXTHookGlobalHandlersDescriptor s_global_handlers_desc =
{
    OXTIsPlatformMessage,
    OXTHandlePlatformMessage,
};

static bool
X_initialize_mccmd(const X_init_options& p_options)
{
    OXTAutoStringRef t_path;
    if (!OXTsystem->PathFromNative(p_options.argv[0],
                                  &t_path))
        return false;
    OXTStartupSetEnginePath(*t_path);
    return true;
}

/* Compute the app code path - on mobile this is the folder containing
 * the executable. */
static bool
X_initialize_mcappcodepath(const X_init_options& p_options)
{
    OXTSAutoLibraryRef t_self;
    OXTAutoStringRef t_lib_path;
    OXTAutoStringRef t_folder;
    if (!OXTSLibraryCreateWithAddress(reinterpret_cast<void *>(X_initialize_mcappcodepath),
                                     &t_self) ||
        !OXTSLibraryCopyPath(*t_self,
                            &t_lib_path) ||
        !OXTU_path_split(*t_lib_path,
                        &(&t_folder),
                        nullptr))
        return false;
    OXTStartupSetCodePath(*t_folder);
    return true;
}

bool X_init(const X_init_options& p_options)
{
    int argc = p_options.argc;
    OXTStringRef *argv = p_options.argv;
    OXTStringRef *envp = p_options.envp;

	X_clear_globals();
	
	////	
	
	OXTS_init();

    OXTHookRegister(kOXTHookGlobalHandlers, &s_global_handlers_desc);
	
    X_initialize_mccmd(p_options);
    
    X_initialize_mcappcodepath(p_options);
    
	////

	X_initialize_names();
	OXTMobileNamesInitialize();
	
	// MW-2012-02-23: [[ FontRefs ]] Initialize the font module.
	OXTFontInitialize();
	// MW-2012-02-23: [[ FontRefs ]] Initialize the logical font table module.
	OXTLogicalFontTableInitialize();

	// Initialize the event queue
	OXTEventQueueInitialize();

    // MM-2014-02-10: [[ LipOpenSSL 1.0.1e ]] Attempt load revsecurity library on Java side.
#if defined(TARGET_SUBPLATFORM_ANDROID)
	extern bool revandroid_loadExternalLibrary(OXTStringRef p_external, OXTStringRef& r_filename);
    OXTAutoStringRef t_filename;
    revandroid_loadExternalLibrary(OXTSTR("revsecurity"), &t_filename);
#endif
    
	////
	
    if (!OXTStringsInitialize())
        return false;
    
	// Create the $<n> variables.
	for(int i = 2; i < argc; ++i)
		if (argv[i] != nil)
			create_var(argv[i]);
	create_var(nvars);

	////
	
	return X_open(argc, argv, envp);
}

bool X_main_loop_iteration(void)
{
	if (!OXTscreen->hasmessages() && OXTOpenStacksGetCount() == 0 && OXTsockets.GetCount() == 0)
	{
		OXTEngineQuit();
		return false;
	}
	OXTscreen->wait(kOXTMaxWait, True, True);
	OXTU_resetprops(True);
	// MW-2011-08-26: [[ Redraw ]] Make sure we flush any updates.
	OXTRedrawUpdateScreen();
	OXTEngineEndAbort();
	OXTDebugger::NoneRuns();
	if (OXTClosedStacksIsWaiting())
    {
        OXTTooltipClear();
        OXTClosedStacksDestroy();
    }
	OXTMessagePathClean();
	OXTscreen->siguser();
	OXTDefaultStackReset();
	OXTS_alarm(0.0);
	
	if (OXTEngineIsQuitting())
		return false;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////
