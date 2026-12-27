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
#include "osspec.h"
#include "typedefs.h"
#include "parsedef.h"
#include "mode.h"


#include "scriptpt.h"
#include "mcerror.h"
#include "exec-keywords.h"
#include "globals.h"
#include "engine-settings.h"
#include "diagnostics.h"
#include "util.h"
#include "variable.h"
#include "libscript/script.h"

#include <locale.h>

////////////////////////////////////////////////////////////////////////////////

extern "C" void initialise_required_weak_link_glib();

extern Boolean (*MCRespringIsPendingPtr)(void);
extern Boolean (*MCRespringDoRespringPtr)(void);
extern Boolean MCRespringInProgress;

void X_main_loop(void)
{
	while (!MCEngineIsQuitting() || MCRespringInProgress)
	{
		// Same respring hook as dskw32main.cpp (development builds only)
		if (MCRespringIsPendingPtr != nil && MCRespringIsPendingPtr())
		{
			MCRespringInProgress = True;
			MCRespringDoRespringPtr();
			MCRespringInProgress = False;
			MCEngineCancelQuit();
			MCexitall = False;
			continue;
		}
		if (MCEngineIsQuitting())
			break;
		X_main_loop_iteration();
	}
}

int platform_main(int argc, char *argv[], char *envp[])
{
	// On Linux, the argv and envp could be in pretty much any format. The
	// safest thing to do is let the C library's iconv convert to a known
	// format. To do this, the system locale needs to be retrieved.
	setlocale(LC_ALL, "");
		
	if (!MCInitialize())
	{
		fprintf(stderr, "Fatal: initialization failed\n");
		exit(-1);
	}
	
	if (!MCSInitialize())
	{
		fprintf(stderr, "Fatal: platform initialization failed\n");
		exit(-1);
	}
	
	if (!MCScriptInitialize())
	{
		fprintf(stderr, "Fatal: script initialization failed\n");
		exit(-1);
	}
	
	// Linux needs the platform layer to be initialised early so that it can
	// use it to load the weakly-linked dynamic libraries that the engine
	// depends on.
	MCS_preinit();
		
	// Core initialisation complete; 
	// This depends on libFoundation and MCsystem being initialised first
	initialise_required_weak_link_glib();
	
	// Convert the argv array to StringRefs. (An argument can be the name of a file
	// that is not text in the encoding of the system. It has a U+FFFD for each
	// byte that is no part of a char then, as in the files. It was no string at
	// all, which ended the engine.)
    MCAutoStringRefArray t_argv;
    /* UNCHECKED */ t_argv.New(argc);
	for (int i = 0; i < argc; i++)
	{
        /* UNCHECKED */ MCStringCreateWithSysStringLossy(argv[i], t_argv[i]);
	}
	
	// Convert the envp array to StringRefs
    int envc = 0;
    while (envp[envc] != nullptr)
        ++envc;
    MCAutoStringRefArray t_envp;
    /* UNCHECKED */ t_envp.New(envc + 1);
    for (int i = 0; envp[i] != nullptr; ++i)
    {
        /* UNCHECKED */ MCStringCreateWithSysStringLossy(envp[i], t_envp[i]);
    }

	// Terminate the envp array
	t_envp[envc] = nil;
	
	extern int MCSystemElevatedMain(int, char* argv[]);
	if (argc == 3&& strcmp(argv[1], "-elevated-slave") == 0)
		return MCSystemElevatedMain(argc, argv);
	
    struct X_init_options t_options;
    t_options.argc = argc;
    t_options.argv = *t_argv;
    t_options.envp = *t_envp;
    t_options.app_code_path = nullptr;
	if (!X_init(t_options))
    {
		bool t_is_told;
		MCAutoStringRef t_reason;
		X_get_startup_error(&t_reason, t_is_told);
		if (!t_is_told)
			MCDiagnosticsWriteLine("Startup error - %@", *t_reason);
		
		exit(-1);
	}
	
	X_main_loop();
	
	int t_exit_code = X_close();

	MCScriptFinalize();
	MCFinalize();

	exit(t_exit_code);
}
