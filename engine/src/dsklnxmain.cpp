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
#include "oxterror.h"
#include "globals.h"
#include "engine-settings.h"
#include "mainloop.h"
#include "diagnostics.h"
#include "util.h"
#include "variable.h"
#include "libscript/script.h"

#include <locale.h>

////////////////////////////////////////////////////////////////////////////////

extern "C" void initialise_required_weak_link_glib();

void X_main_loop(void)
{
	while (!OXTEngineIsQuitting() || OXTMainLoopIsInRespring())
	{
		if (OXTMainLoopRunRespring())
			continue;
		if (OXTEngineIsQuitting())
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
		
	if (!OXTInitialize())
	{
		fprintf(stderr, "Fatal: initialization failed\n");
		exit(-1);
	}
	
	if (!OXTSInitialize())
	{
		fprintf(stderr, "Fatal: platform initialization failed\n");
		exit(-1);
	}
	
	if (!OXTScriptInitialize())
	{
		fprintf(stderr, "Fatal: script initialization failed\n");
		exit(-1);
	}
	
	// Linux needs the platform layer to be initialised early so that it can
	// use it to load the weakly-linked dynamic libraries that the engine
	// depends on.
	OXTS_preinit();
		
	// Core initialisation complete; 
	// This depends on libFoundation and OXTsystem being initialised first
	initialise_required_weak_link_glib();
	
	// Convert the argv array to StringRefs. (An argument can be the name of a file
	// that is not text in the encoding of the system. It has a U+FFFD for each
	// byte that is no part of a char then, as in the files. It was no string at
	// all, which ended the engine.)
    OXTAutoStringRefArray t_argv;
    OXTMust(t_argv.New(argc));
	for (int i = 0; i < argc; i++)
	{
        OXTMust(OXTStringCreateWithSysStringLossy(argv[i], t_argv[i]));
	}
	
	// Convert the envp array to StringRefs
	// OXT-Beyond: with one value that is no text in the system's encoding, a
	// script had none of the variables that come after it
    int envc = 0;
    while (envp[envc] != nullptr)
        ++envc;
    OXTAutoStringRefArray t_envp;
    OXTMust(t_envp.New(envc + 1));
    for (int i = 0; envp[i] != nullptr; ++i)
    {
        OXTMust(OXTStringCreateWithSysStringLossy(envp[i], t_envp[i]));
    }

	// Terminate the envp array
	t_envp[envc] = nil;
	
	extern int OXTSystemElevatedMain(int, char* argv[]);
	if (argc == 3&& strcmp(argv[1], "-elevated-slave") == 0)
		return OXTSystemElevatedMain(argc, argv);
	
    struct X_init_options t_options;
    t_options.argc = argc;
    t_options.argv = *t_argv;
    t_options.envp = *t_envp;
    t_options.app_code_path = nullptr;
	if (!X_init(t_options))
    {
		bool t_is_told;
		OXTAutoStringRef t_reason;
		X_get_startup_error(&t_reason, t_is_told);
		if (!t_is_told)
			OXTDiagnosticsWriteLine("Startup error - %@", *t_reason);
		
		exit(-1);
	}
	
	X_main_loop();
	
	int t_exit_code = X_close();

	OXTScriptFinalize();
	OXTFinalize();

	exit(t_exit_code);
}
