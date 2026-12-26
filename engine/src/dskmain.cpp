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
#include "mcio.h"

#include "mcerror.h"
#include "globals.h"
#include "scriptresult.h"
#include "messagepath.h"
#include "engine-settings.h"
#include "diagnostics.h"
#include "callstack.h"
#include "exec.h"
#include "variable.h"
#include "util.h"
#include "mode.h"
#include "securemode.h"
#include "startup.h"
#include "dispatch.h"
#include "stacklst.h"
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

static void create_var(MCStringRef p_var)
{
	MCAutoStringRef t_vname;
	/* UNCHECKED */ MCStringFormat(&t_vname, "$%d", nvars++);
	
	MCVariable *tvar;
	MCNewAutoNameRef t_name;
	/* UNCHECKED */ MCNameCreate(*t_vname, &t_name);
	/* UNCHECKED */ MCVariable::ensureglobal(*t_name, tvar);
	tvar->setvalueref(p_var);

	MCStartupAddStack(p_var);
}

static void create_var(uint4 p_v)
{
	MCVariable *tvar;
	/* UNCHECKED */ MCVariable::ensureglobal(MCNAME("$#"), tvar);
	tvar->setnvalue(p_v);
}

static Boolean byte_swapped()
{
	uint2 test = 1;
	return *((uint1 *)&test);
}

////////////////////////////////////////////////////////////////////////////////

static void
X_initialize_mccmd(const X_init_options& p_options)
{
    MCSAutoLibraryRef t_self;
    MCSLibraryCreateWithAddress(reinterpret_cast<void *>(X_initialize_mccmd),
                                &t_self);
    MCAutoStringRef t_path;
    if (MCSLibraryCopyPath(*t_self,
                           &t_path))
        MCStartupSetEnginePath(*t_path);
}

static void
X_initialize_mcappcodepath(const X_init_options& p_options)
{
    if (p_options.app_code_path != nullptr)
    {
        MCStartupSetCodePath(p_options.app_code_path);
        return;
    }
    
    MCAutoStringRef t_folder;
    if (MCU_path_split(MCStartupGetEnginePath(),
                       &(&t_folder),
                       nullptr))
        MCStartupSetCodePath(*t_folder);
}

// What was asked of the screen (X_screen_options). X_init is what sets them
static X_screen_options s_screen_options;

const X_screen_options& X_get_screen_options(void)
{
	return s_screen_options;
}

// What X_init has said on the terminal before there was a result to say it in,
// if that is why the engine does not start
static const char *s_told_startup_error = nullptr;

static bool tell_startup_error(const char *p_error)
{
	s_told_startup_error = p_error;
	MCDiagnosticsWriteEngineLine("%s", p_error);
	return false;
}

void X_get_startup_error(MCStringRef& r_reason, bool& r_is_told)
{
	r_is_told = s_told_startup_error != nullptr;
	if (r_is_told)
	{
		/* UNCHECKED */ MCStringCreateWithCString(s_told_startup_error, r_reason);
		return;
	}

	// Whoever failed has put why into the result, or has not
	MCExecContext ctxt(nil, nil, nil);
	MCAutoValueRef t_result;
	MCAutoStringRef t_reason;
	if (MCScriptResultCopy(&t_result) && ctxt . ConvertToString(*t_result, &t_reason) &&
	    !MCStringIsEmpty(*t_reason))
	{
		r_reason = MCValueRetain(*t_reason);
		return;
	}
	r_reason = MCValueRetain(MCSTR("unknown reason"));
}

bool X_init(const X_init_options& p_options)
{
    int argc = p_options.argc;
    MCStringRef *argv = p_options.argv;
    MCStringRef *envp = p_options.envp;

    void *t_bottom;
    MCCallStackBegin(&t_bottom);

    s_screen_options = X_screen_options();
    s_screen_options.main_window_callback = p_options.main_window_callback;
	
#ifdef _WINDOWS_DESKTOP
	// MW-2011-07-26: Make sure errno pointer is initialized - this won't be
	//   if the engine is running through the plugin.
	extern int *g_mainthread_errno;
	if (g_mainthread_errno == nil)
		g_mainthread_errno = _errno();
#endif

	////
	
	X_clear_globals();
    
	////

#ifndef _WINDOWS_DESKTOP
	MCS_init();
#endif
	
	////
	
	X_initialize_names();

	////
	
	// MW-2012-02-23: [[ FontRefs ]] Initialize the font module.
	MCFontInitialize();
	// MW-2012-02-23: [[ FontRefs ]] Initialize the logical font table module.
	MCLogicalFontTableInitialize();
	
	// Initialize the event queue
	MCEventQueueInitialize();
	
	////

	MCswapbytes = byte_swapped();
	MCtruemcstring = MCtruestring;
	MCfalsemcstring = MCfalsestring;
	MCnullmcstring = MCnullmcstring;

#ifdef _WINDOWS_DESKTOP
	// Make sure certain things are already created before MCS_init. This is
	// required right now because the Windows MCS_init uses MCS_query_registry
	// which needs these things.
	MCperror = new (nothrow) MCError();
	MCeerror = new (nothrow) MCError();
	/* UNCHECKED */ MCScriptResultInitialize();
#endif

#ifdef _WINDOWS_DESKTOP
	MCS_init();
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
	delete MCperror;
	MCperror = nil;
	delete MCeerror;
	MCeerror = nil;
	MCScriptResultFinalize();
#endif

    // Create the basic locale and the system locale
    if (!MCLocaleCreateWithName(MCSTR("en_US"), kMCBasicLocale))
        return false;
    kMCSystemLocale = MCS_getsystemlocale();
    if (kMCSystemLocale == nil)
        return false;
		
	MCSCommandLineSetName (argv[0]);

	if (MCModeIsExecutableFirstArgument())
		create_var(argv[0]);

	/* This list will be used to set the argument list returned by
	 * MCSCommandLineGetArguments(). */
	MCAutoProperListRef t_arguments;
	/* UNCHECKED */ MCProperListCreateMutable (&t_arguments);

	for (int i = 1; i < argc; i++)
	{
		if (MCStringIsEqualToCString(argv[i], "-d", kMCCompareExact)
		   || MCStringIsEqualToCString(argv[i], "-display", kMCCompareExact))
		{
			if (++i >= argc || MCStringGetCharAtIndex(argv[i], 0) == '-')
				return tell_startup_error("bad display name");
            /* UNCHECKED */ MCStringConvertToCString(argv[i], s_screen_options.display_name);
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-f", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-files", kMCCompareExact))

		{
			MCSecureModeRemoveAll();
			continue;
		}

		/* TODO Remove -g,-geometry flag because it's not used any more */
		if (MCStringIsEqualToCString(argv[i], "-g", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-geometry", kMCCompareExact))
		{
			if (++i >= argc)
				return tell_startup_error("bad geometry");
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-m", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-mmap", kMCCompareExact))
		{
			MCStartupSetMapsFiles(false);
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-n", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-nopixmaps", kMCCompareExact))
		{
			MCExecContext ctxt(nil, nil, nil);
			MCLegacySetNoPixmaps(ctxt, true);
			continue;
		}
			
		// OXT-Beyond: this option and the two pairs after it (sharedoff and
		// sharedon) chose how an engine drew that drew its text and its images
		// by itself on X11. They change nothing since GDK does that, and are
		// taken still, so that a command line which has them starts the same
		// stacks with the same arguments
		if (MCStringIsEqualToCString(argv[i], "-x", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-xftoff", kMCCompareExact))
		{
			continue;
		}
		
#ifdef _MAC_DESKTOP
		if (MCStringIsEqualToCString(argv[i], "-psn", kMCCompareExact))
		{
			// psn passed, skip it
			continue;
		}
#endif

		if (MCStringIsEqualToCString(argv[i], "-s", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-sharedoff", kMCCompareExact))
		{
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "+s", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "+sharedon", kMCCompareExact))
		{
			continue;
		}

		if (MCStringIsEqualToCString(argv[i], "-u", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-ui", kMCCompareExact))		{
			MCStartupSetHasUI(false);
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-v", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-visualid", kMCCompareExact))
		{
			uint4 visualid = 0;
			if (++i >= argc || MCStringGetCharAtIndex(argv[i], 0) == '-' || !MCU_stoui4(argv[i], visualid))
				return tell_startup_error("bad visual id");
			s_screen_options.visual_id = visualid;
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-h", kMCCompareExact)
			&& MCglobals == NULL)
		{
			s_told_startup_error = "";
			MCDiagnosticsWriteLine("LiveCode %@ Copyright 2003-2015 LiveCode Ltd\n\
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
			        [stackname(s) | argument(s)]", MCNameGetString(MCN_version_string), MCStartupGetEnginePath());

			return False;
		}
		
		create_var(argv[i]);
		/* UNCHECKED */ MCProperListPushElementOntoBack (*t_arguments, argv[i]);
	}
	create_var(nvars);
	/* UNCHECKED */ MCSCommandLineSetArguments (*t_arguments);

	if (!X_open(argc, argv, envp))
		return false;

	if (MCStartupHadStacks() && MCModeShouldLoadStacksOnStartup())
	{
		// (While one opens, a Mac may want another)
		while (MCStartupCountStacks() > 0)
		{
			MCAutoStringRef t_path;
			t_path = MCStartupGetStack(0);
			MCStartupRemoveStack();
			MCStack *sptr;
			if (MCdispatcher->loadfile(*t_path, sptr) == IO_NORMAL)
				sptr->open();
		}
		MCeerror->clear();
	}
	
	return true;
}

// Respring support — function pointers set by respring.cpp in development
// builds; shared by every desktop platform's X_main_loop.
Boolean (*MCRespringIsPendingPtr)(void) = nil;
Boolean (*MCRespringDoRespringPtr)(void) = nil;
Boolean MCRespringInProgress = False;

bool X_main_loop_iteration()
{
    void *t_bottom;
    MCCallStackBegin(&t_bottom);

	////

	// Respring support — don't quit when stacks are empty during respring
	// (A stack that is minimized is in MCstacks like any other that is open.
	// They were counted once more, and the count was wrong after a script had
	// minimized or restored one: such an app never quit)
	if (!MCscreen->hasmessages() && MCstacks->isempty() && MCsockets.GetCount() == 0 && !MCRespringInProgress)
	{
		// MW-2005-11-01: We want to keep the result here so we call with send=True
		//   (the result is used by the development environment bootstrap code)
		MCdefaultstackptr->getcard()->message(MCM_shut_down, (MCParameter *)NULL, True, True);
		MCEngineQuit();
		return false;
	}
	MCscreen->wait(kMCMaxWait, True, True);
	MCU_resetprops(True);
	// MW-2011-08-19: [[ Redraw ]] Make sure we flush any updates.
	MCRedrawUpdateScreen();
	MCEngineEndAbort();
	if (MCtracedobject)
	{
		MCtracedobject->message(MCM_trace_done);
		MCtracedobject = nil;
	}
    if (!MCtodestroy -> isempty())
    {
        MCtooltip -> cleartip();
        MCtodestroy -> destroy();
    }
	MCMessagePathClean();
	MCscreen->siguser();
	MCdefaultstackptr = MCstaticdefaultstackptr;
	MCS_alarm(0.0);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////
