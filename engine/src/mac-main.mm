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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "typedefs.h"
#include "platform.h"
#include "platform-internal.h"
#include "platform-host.h"

#include "mac-internal.h"

#include "libscript/script.h"

////////////////////////////////////////////////////////////////////////////////

// Where the engine begins on the Mac

static void display_reconfiguration_callback(CGDirectDisplayID display, CGDisplayChangeSummaryFlags flags, void *userInfo)
{
	OXTMacPlatformHandleScreensChanged();
}

////////////////////////////////////////////////////////////////////////////////

int platform_main(int argc, char *argv[], char *envp[])
{
	// (The system may tell something before the engine has started: a document to open)
	OXTEngineConnectPlatform();

	extern bool OXTS_mac_elevation_bootstrap_main(int argc, char* argv[]);
	if (argc == 2 && strcmp(argv[1], "-elevated-slave") == 0)
		if (!OXTS_mac_elevation_bootstrap_main(argc, argv))
			return -1;
	
	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
	OXTMacPlatformInitializeBreakWait();
	OXTMacPlatformAfterMessageDialog(OXTMacPlatformSyncMouseAfterModal);
    
	// Create the normal NSApplication object.
	NSApplication *t_application;
	t_application = [OXTApplication sharedApplication];
	
	// Register for reconfigurations.
	CGDisplayRegisterReconfigurationCallback(display_reconfiguration_callback, nil);
    
	if (!OXTInitialize() ||
        !OXTSInitialize() ||
	    !OXTScriptInitialize())
		exit(-1);
    
	// On OSX, argv and envp are encoded as UTF8
	// (The system gives a program less than a megabyte of them together. A program that can't
	// have them can't start)
	OXTAutoStringRefArray t_new_argv;
	OXTMust(t_new_argv . New(argc));
	for (int i = 0; i < argc; i++)
		OXTMust(OXTStringCreateWithBytes((const byte_t *)argv[i], strlen(argv[i]), kOXTStringEncodingUTF8, false, t_new_argv[i]));

	// (with a nil after the last)
	uindex_t t_envp_count = 0;
	while (envp[t_envp_count] != NULL)
		t_envp_count++;

	OXTAutoStringRefArray t_new_envp;
	OXTMust(t_new_envp . New(t_envp_count + 1));
	for (uindex_t i = 0; i < t_envp_count; i++)
		OXTMust(OXTStringCreateWithBytes((const byte_t *)envp[i], strlen(envp[i]), kOXTStringEncodingUTF8, false, t_new_envp[i]));

	// Setup our delegate
	OXTApplicationDelegate *t_delegate;
	t_delegate = [[OXTApplicationDelegate alloc] initWithArgc: argc argv: *t_new_argv envp: *t_new_envp];
	
	// Assign our delegate
	[t_application setDelegate: t_delegate];
	
	// Run the application - this never returns!
	[t_application run];    
	
	t_new_argv . Reset();
	t_new_envp . Reset();
	
	// Drain the autorelease pool.
	[t_pool release];
	
    OXTScriptFinalize();
	OXTFinalize();
	
	return 0;
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
