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
#include "diagnostics.h"
#include "variable.h"
#include "util.h"
#include "mode.h"
#include "securemode.h"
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

	MCU_realloc((char **)&MCstacknames, MCnstacks, MCnstacks + 1, sizeof(MCStringRef));
	MCstacknames[MCnstacks++] = MCValueRetain(p_var);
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
    MCSLibraryCopyPath(*t_self,
                       MCcmd);
}

static void
X_initialize_mcappcodepath(const X_init_options& p_options)
{
    if (p_options.app_code_path != nullptr)
    {
        MCappcodepath = MCValueRetain(p_options.app_code_path);
        return;
    }
    
    MCU_path_split(MCcmd,
                   &MCappcodepath,
                   nullptr);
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
	if (MCresult != nil)
	{
		MCExecContext ctxt(nil, nil, nil);
		MCAutoValueRef t_result;
		MCAutoStringRef t_reason;
		MCresult -> eval(ctxt, &t_result);
		if (ctxt . ConvertToString(*t_result, &t_reason) && !MCStringIsEmpty(*t_reason))
		{
			r_reason = MCValueRetain(*t_reason);
			return;
		}
	}
	r_reason = MCValueRetain(MCSTR("unknown reason"));
}

bool X_init(const X_init_options& p_options)
{
    int argc = p_options.argc;
    MCStringRef *argv = p_options.argv;
    MCStringRef *envp = p_options.envp;

    void *t_bottom;
    MCstackbottom = (char *)&t_bottom;

    MCmainwindowcallback = p_options.main_window_callback;
	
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
	/* UNCHECKED */ MCVariable::create(MCresult);
#endif

#ifdef _WINDOWS_DESKTOP
	MCS_init();
#endif

    /* Set up MCcmd correctly - this is the path to the loadable object
     * containing this folder. */
    X_initialize_mccmd(p_options);
    
    /* Set up MCappcodepath correctly if not already set - on desktop this is
     * the folder containing MCcmd. */
    X_initialize_mcappcodepath(p_options);

#ifdef _WINDOWS_DESKTOP
	// (X_open makes them anew. If it does not come to that, main looks for the
	// result)
	delete MCperror;
	MCperror = nil;
	delete MCeerror;
	MCeerror = nil;
	delete MCresult;
	MCresult = nil;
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
            /* UNCHECKED */ MCStringConvertToCString(argv[i], MCdisplayname);
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-f", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-files", kMCCompareExact))

		{
			MCnofiles = True;
			MCsecuremode = MC_SECUREMODE_ALL;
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
			MCmmap = False;
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-n", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-nopixmaps", kMCCompareExact))
		{
			MCnopixmaps = True;
			continue;
		}
			
		if (MCStringIsEqualToCString(argv[i], "-x", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-xftoff", kMCCompareExact))
		{
			MCuseXft = False;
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
			MCshmoff = True;
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "+s", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "+sharedon", kMCCompareExact))
		{
			MCshmon = True;
			continue;
		}

		if (MCStringIsEqualToCString(argv[i], "-u", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-ui", kMCCompareExact))		{
			MCnoui = True;
			continue;
		}
		
		if (MCStringIsEqualToCString(argv[i], "-v", kMCCompareExact)
			|| MCStringIsEqualToCString(argv[i], "-visualid", kMCCompareExact))
		{
			uint4 visualid = 0;
			if (++i >= argc || MCStringGetCharAtIndex(argv[i], 0) == '-' || !MCU_stoui4(argv[i], visualid))
				return tell_startup_error("bad visual id");
			MCvisualid = visualid;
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
			        [stackname(s) | argument(s)]", MCNameGetString(MCN_version_string), MCcmd);

			return False;
		}
		
		create_var(argv[i]);
		/* UNCHECKED */ MCProperListPushElementOntoBack (*t_arguments, argv[i]);
	}
	create_var(nvars);
	/* UNCHECKED */ MCSCommandLineSetArguments (*t_arguments);

	if (!X_open(argc, argv, envp))
		return false;

	if (MCstacknames != NULL && MCModeShouldLoadStacksOnStartup())
	{
		for(int i = 0 ; i < MCnstacks ; i++)
		{
			MCStack *sptr;
			if (MCdispatcher->loadfile(MCstacknames[i], sptr) == IO_NORMAL)
				sptr->open();
            MCValueRelease(MCstacknames[i]);
		}
        MCnstacks = 0;
        delete[] MCstacknames; /* Allocated with new[] */
		MCstacknames = NULL;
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
    MCstackbottom = (char *)&t_bottom;

	////

	// Respring support — don't quit when stacks are empty during respring
	if (MCiconicstacks == 0 && !MCscreen->hasmessages() && MCstacks->isempty() && MCsockets.GetCount() == 0 && !MCRespringInProgress)
	{
		// MW-2005-11-01: We want to keep the result here so we call with send=True
		//   (the result is used by the development environment bootstrap code)
		MCdefaultstackptr->getcard()->message(MCM_shut_down, (MCParameter *)NULL, True, True);
		MCquit = True;
		return false;
	}
	MCscreen->wait(MCmaxwait, True, True);
	MCU_resetprops(True);
	// MW-2011-08-19: [[ Redraw ]] Make sure we flush any updates.
	MCRedrawUpdateScreen();
	MCabortscript = False;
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
	MCU_cleaninserted();
	MCscreen->siguser();
	MCdefaultstackptr = MCstaticdefaultstackptr;
	MCS_alarm(0.0);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////
