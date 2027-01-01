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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "oxterror.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "messagepath.h"
#include "engine-settings.h"
#include "mainloop.h"
#include "diagnostics.h"
#include "callstack.h"
#include "exec.h"
#include "variable.h"
#include "util.h"
#include "saveprops.h"
#include "mode.h"
#include "securemode.h"
#include "startup.h"
#include "dispatch.h"
#include "stacklst.h"
#include "closedstacks.h"
#include "stack.h"
#include "debug.h"
#include "card.h"
#include "tooltip.h"
#include "osspec.h"
#include "redraw.h"
#include "socket_list.h"
#include "font.h"
#include "stacksecurity.h"
#include "system.h"
#include "eventqueue.h"
#include "uidc.h"

////////////////////////////////////////////////////////////////////////////////

static uint2 nvars;

static void create_var(OXTStringRef p_var)
{
	OXTAutoStringRef t_vname;
	OXTMust(OXTStringFormat(&t_vname, "$%d", nvars++));
	
	OXTVariable *tvar;
	OXTNewAutoNameRef t_name;
	OXTMust(OXTNameCreate(*t_vname, &t_name));
	OXTMust(OXTVariable::ensureglobal(*t_name, tvar));
	tvar->setvalueref(p_var);

	OXTStartupAddStack(p_var);
}

static void create_var(uint4 p_v)
{
	OXTVariable *tvar;
	OXTMust(OXTVariable::ensureglobal(OXTNAME("$#"), tvar));
	tvar->setnvalue(p_v);
}

////////////////////////////////////////////////////////////////////////////////

static void
X_initialize_mccmd(const X_init_options& p_options)
{
    OXTSAutoLibraryRef t_self;
    OXTSLibraryCreateWithAddress(reinterpret_cast<void *>(X_initialize_mccmd),
                                &t_self);
    OXTAutoStringRef t_path;
    if (OXTSLibraryCopyPath(*t_self,
                           &t_path))
        OXTStartupSetEnginePath(*t_path);
}

static void
X_initialize_mcappcodepath(const X_init_options& p_options)
{
    if (p_options.app_code_path != nullptr)
    {
        OXTStartupSetCodePath(p_options.app_code_path);
        return;
    }
    
    OXTAutoStringRef t_folder;
    if (OXTU_path_split(OXTStartupGetEnginePath(),
                       &(&t_folder),
                       nullptr))
        OXTStartupSetCodePath(*t_folder);
}

// What X_init has said on the terminal before there was a result to say it in,
// if that is why the engine does not start
static const char *s_told_startup_error = nullptr;

static bool tell_startup_error(const char *p_error)
{
	s_told_startup_error = p_error;
	OXTDiagnosticsWriteEngineLine("%s", p_error);
	return false;
}

void X_get_startup_error(OXTStringRef& r_reason, bool& r_is_told)
{
	r_is_told = s_told_startup_error != nullptr;
	if (r_is_told)
	{
		OXTMust(OXTStringCreateWithCString(s_told_startup_error, r_reason));
		return;
	}

	// Whoever failed has put why into the result, or has not
	OXTExecContext ctxt(nil, nil, nil);
	OXTAutoValueRef t_result;
	OXTAutoStringRef t_reason;
	if (OXTScriptResultCopy(&t_result) && ctxt . ConvertToString(*t_result, &t_reason) &&
	    !OXTStringIsEmpty(*t_reason))
	{
		r_reason = OXTValueRetain(*t_reason);
		return;
	}
	r_reason = OXTValueRetain(OXTSTR("unknown reason"));
}

bool X_init(const X_init_options& p_options)
{
    int argc = p_options.argc;
    OXTStringRef *argv = p_options.argv;
    OXTStringRef *envp = p_options.envp;

    void *t_bottom;
    OXTCallStackBegin(&t_bottom);

    X_screen_options& t_screen_options = OXTStartupResetScreenOptions();
    t_screen_options.main_window_callback = p_options.main_window_callback;
	
#ifdef _WINDOWS_DESKTOP
	// MW-2011-07-26: Make sure errno pointer is initialized - this won't be
	//   if the engine is running through the plugin.
	if (!OXTWindowsHasErrno())
		OXTWindowsUseErrnoOfThisThread();
#endif

	////
	
	X_clear_globals();
    
	////

#ifndef _WINDOWS_DESKTOP
	OXTS_init();
#endif
	
	////
	
	X_initialize_names();

	////
	
	// MW-2012-02-23: [[ FontRefs ]] Initialize the font module.
	OXTFontInitialize();
	// MW-2012-02-23: [[ FontRefs ]] Initialize the logical font table module.
	OXTLogicalFontTableInitialize();
	
	// Initialize the event queue
	OXTEventQueueInitialize();
	
	////

#ifdef _WINDOWS_DESKTOP
	// Make sure certain things are already created before OXTS_init. This is
	// required right now because the Windows OXTS_init uses OXTS_query_registry
	// which needs these things.
	OXTMust(OXTErrorsInitialize());
	OXTMust(OXTScriptResultInitialize());
#endif

#ifdef _WINDOWS_DESKTOP
	OXTS_init();
#endif

    /* Set up the path of the engine correctly - this is the path to the
     * loadable object containing this function. */
    X_initialize_mccmd(p_options);
    
    /* Set up the path of the app's code correctly if not already set - on
     * desktop this is the folder containing the engine. */
    X_initialize_mcappcodepath(p_options);

#ifdef _WINDOWS_DESKTOP
	// (X_open makes them anew. If it does not come to that, main looks for the
	// result)
	OXTErrorsFinalize();
	OXTScriptResultFinalize();
#endif

    if (!OXTStringsInitialize())
        return false;
		
	(void)OXTSCommandLineSetName (argv[0]);

	if (OXTModeIsExecutableFirstArgument())
		create_var(argv[0]);

	/* This list will be used to set the argument list returned by
	 * OXTSCommandLineGetArguments(). */
	OXTAutoProperListRef t_arguments;
	OXTMust(OXTProperListCreateMutable (&t_arguments));

	for (int i = 1; i < argc; i++)
	{
		if (OXTStringIsEqualToCString(argv[i], "-d", kOXTCompareExact)
		   || OXTStringIsEqualToCString(argv[i], "-display", kOXTCompareExact))
		{
			if (++i >= argc || OXTStringGetCharAtIndex(argv[i], 0) == '-')
				return tell_startup_error("bad display name");
            OXTMust(OXTStringConvertToCString(argv[i], t_screen_options.display_name));
			continue;
		}
		
		if (OXTStringIsEqualToCString(argv[i], "-f", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-files", kOXTCompareExact))

		{
			OXTSecureModeRemoveAll();
			continue;
		}

		/* TODO Remove -g,-geometry flag because it's not used any more */
		if (OXTStringIsEqualToCString(argv[i], "-g", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-geometry", kOXTCompareExact))
		{
			if (++i >= argc)
				return tell_startup_error("bad geometry");
			continue;
		}
		
		if (OXTStringIsEqualToCString(argv[i], "-m", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-mmap", kOXTCompareExact))
		{
			OXTStartupSetMapsFiles(false);
			continue;
		}
		
		if (OXTStringIsEqualToCString(argv[i], "-n", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-nopixmaps", kOXTCompareExact))
		{
			OXTExecContext ctxt(nil, nil, nil);
			OXTLegacySetNoPixmaps(ctxt, true);
			continue;
		}
			
		// OXT-Beyond: this option and the two pairs after it (sharedoff and
		// sharedon) chose how an engine drew that drew its text and its images
		// by itself on X11. They change nothing since GDK does that, and are
		// taken still, so that a command line which has them starts the same
		// stacks with the same arguments
		if (OXTStringIsEqualToCString(argv[i], "-x", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-xftoff", kOXTCompareExact))
		{
			continue;
		}
		
#ifdef _MAC_DESKTOP
		if (OXTStringIsEqualToCString(argv[i], "-psn", kOXTCompareExact))
		{
			// psn passed, skip it
			continue;
		}
#endif

		if (OXTStringIsEqualToCString(argv[i], "-s", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-sharedoff", kOXTCompareExact))
		{
			continue;
		}
		
		if (OXTStringIsEqualToCString(argv[i], "+s", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "+sharedon", kOXTCompareExact))
		{
			continue;
		}

		if (OXTStringIsEqualToCString(argv[i], "-u", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-ui", kOXTCompareExact))		{
			OXTStartupSetHasUI(false);
			continue;
		}
		
		if (OXTStringIsEqualToCString(argv[i], "-v", kOXTCompareExact)
			|| OXTStringIsEqualToCString(argv[i], "-visualid", kOXTCompareExact))
		{
			uint4 visualid = 0;
			if (++i >= argc || OXTStringGetCharAtIndex(argv[i], 0) == '-' || !OXTU_stoui4(argv[i], visualid))
				return tell_startup_error("bad visual id");
			t_screen_options.visual_id = visualid;
			continue;
		}
		
		if (OXTStringIsEqualToCString(argv[i], "-h", kOXTCompareExact)
			&& OXTGlobalVariablesGetNewest() == nil)
		{
			s_told_startup_error = "";
			OXTDiagnosticsWriteLine("LiveCode %@ Copyright 2003-2015 LiveCode Ltd\n\
			        Usage: %@ [-d[isplay] displayname] \n\
			        [-f[iles] (disable access to files and processes)\n\
			        [-g[eometry] ={+-}<xoffset>{+-}<yoffset>]\n\
			        [-i[nput] fd] read commands from fd (0 is stdin) or named pipe\n\
			        [-m[map]] (don't memory map files)\n\
			        [-n[opixmaps]] (draw direct to screen)\n\
			        [-p[ointerfocus]] (use active focus)\n\
			        [-s[haredoff]] (don't use shared memory server extension)\n\
			        [+s[haredon]] (use shared memory server extension)\n\
			        [-u[i]] (don't create graphical user interface)\n\
			        [-v[isualid] n] (use visual id n as listed from xdpyinfo)\n\
			        [-w[indowid] n] (watch window id n for commands)\n\
			        [stackname(s) | argument(s)]", OXTNameGetString(OXTN_version_string), OXTStartupGetEnginePath());

			return False;
		}
		
		create_var(argv[i]);
		OXTMust(OXTProperListPushElementOntoBack (*t_arguments, argv[i]));
	}
	create_var(nvars);
	OXTMust(OXTSCommandLineSetArguments (*t_arguments));

	if (!X_open(argc, argv, envp))
		return false;

	if (OXTStartupHadStacks() && OXTModeShouldLoadStacksOnStartup())
	{
		// (While one opens, a Mac may want another)
		while (OXTStartupCountStacks() > 0)
		{
			OXTAutoStringRef t_path;
			t_path = OXTStartupGetStack(0);
			OXTStartupRemoveStack();
			OXTStack *sptr;
			if (OXTdispatcher->loadfile(*t_path, sptr) == IO_NORMAL)
				sptr->open();
		}
		OXTeerror->clear();
	}
	
	return true;
}

bool X_main_loop_iteration()
{
    void *t_bottom;
    OXTCallStackBeginAgain(&t_bottom);

	////

	// Respring support — don't quit when stacks are empty during respring
	// (A stack that is minimized is in the list of the open stacks like any other that is open.
	// They were counted once more, and the count was wrong after a script had
	// minimized or restored one: such an app never quit)
	if (!OXTscreen->hasmessages() && OXTOpenStacksGetCount() == 0 && OXTsockets.GetCount() == 0 && !OXTMainLoopIsInRespring())
	{
		// MW-2005-11-01: We want to keep the result here so we call with send=True
		//   (the result is used by the development environment bootstrap code)
		OXTDefaultStackGet()->getcard()->message(OXTM_shut_down, (OXTParameter *)NULL, True, True);
		OXTEngineQuit();
		return false;
	}
	OXTscreen->wait(kOXTMaxWait, True, True);
	OXTU_resetprops(True);
	// MW-2011-08-19: [[ Redraw ]] Make sure we flush any updates.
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
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////
