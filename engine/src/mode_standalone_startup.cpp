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

// How a standalone starts on Linux, macOS and Windows

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "image.h"
#include "osspec.h"
#include "util.h"

#include "currentstacks.h"
#include "engine-settings.h"
#include "globals.h"
#include "license.h"
#include "scriptresult.h"
#include "startup.h"

#include "mode_standalone.h"

////////////////////////////////////////////////////////////////////////////////

extern void send_startup_message(bool p_do_relaunch = true);

IO_stat OXTDispatch::startup(void)
{
	OXTMust(OXTStringConvertToCString(OXTStartupGetEnginePath(), enginedir));
	startdir = OXTS_getcurdir();
	char *eptr = strrchr(enginedir, PATH_SEPARATOR);
	if (eptr != NULL)
		*eptr = '\0';
	else
		*enginedir = '\0';

#ifdef _DEBUG
	// MW-2013-06-13: [[ CloneAndRun ]] When compiling in DEBUG mode, first check
	//   to see if there is an environment TEST_STACK specified; otherwise read
	//   from the capsule.
	
    OXTAutoStringRef t_env;
    if (OXTS_getenv(OXTSTR("TEST_STACK"), &t_env) && !OXTStringIsEmpty(*t_env))
    {
	    OXTStack *t_stack;
	    t_stack = nullptr;
	    if (OXTdispatcher->loadfile(*t_env, t_stack) != IO_NORMAL)
	    {
		    OXTScriptResultSet("failed to read TEST_STACK stackfile");
		    return IO_ERROR;
	    }

	    // OXT-Beyond: a file that is neither a stack nor a script-only stack
	    // (a script without its script "name" first line) gives back no
	    // stack, which the engine crashed on below (see mode_development_startup.cpp's
	    // OXTDispatch::startup)
	    if (t_stack == nullptr)
	    {
		    OXTScriptResultSet("TEST_STACK is not a stack (a script-only stack's first line is script \"name\")");
		    return IO_ERROR;
	    }

		OXTDefaultStackSetForGood(t_stack);

		OXTscreen -> resetcursors();
		OXTImage::init();

		OXTEngineChangeAllowInterrupts(false);

		t_stack -> extraopen(false);

		send_startup_message();
		if (!OXTEngineIsQuitting())
			t_stack -> open();

		return IO_NORMAL;
	}
#endif
	
	// MW-2013-11-07: [[ CmdLineStack ]] If there is a capsule, load the mainstack
	//   from that. Otherwise, if there is at least one argument, load that as the
	//   stack. Otherwise it's an error.
	OXTStack *t_mainstack;
	t_mainstack = nil;
	
	// The info structure that will be filled in while parsing the capsule.
	OXTStandaloneCapsuleInfo t_info;
	memset(&t_info, 0, sizeof(OXTStandaloneCapsuleInfo));
	
	if (OXTStandaloneGetCapsuleInfo() . size != 0)
	{

		// Create a capsule and fill with the standalone data
		OXTCapsuleRef t_capsule;
		t_capsule = nil;
		if (!OXTCapsuleOpen(OXTStandaloneCapsuleCallback, &t_info, t_capsule))
			return IO_ERROR;

		if (((OXTStandaloneGetCapsuleInfo() . size) & (1U << 31)) == 0)
		{
			// Capsule is not spilled - just use the project section.
			// MW-2010-05-08: Capsule size includes 'size' field, so need to adjust
			if (!OXTCapsuleFillNoCopy(t_capsule, (const void *)&OXTStandaloneGetCapsuleInfo() . data, OXTStandaloneGetCapsuleInfo() . size - sizeof(uint32_t), true))
			{
				OXTCapsuleClose(t_capsule);
				return IO_ERROR;
			}
		}
		else
		{
			// Capsule is spilled fill from:
			//   0..2044 from project section
			//   spill file
			//   rest from project section
			OXTAutoStringRef t_spill;
			if (!OXTStringFormat(&t_spill, "%@.dat", OXTStartupGetEnginePath()) ||
				!OXTCapsuleFillFromFile(t_capsule, *t_spill, 0, true))
			{
				OXTCapsuleClose(t_capsule);
				return IO_ERROR;
			}
		}

		// Process the capsule. (One without a stack has nothing to open)
		if (!OXTCapsuleProcess(t_capsule) || t_info . stack == nullptr)
		{
			OXTCapsuleClose(t_capsule);
			return IO_ERROR;
		}
		
		OXTCapsuleClose(t_capsule);
		
        t_mainstack = t_info . stack;
	}
	else if (OXTStartupCountStacks() > 1 && OXTlicenseparameters . license_class == kOXTLicenseClassCommunity)
	{
		OXTStack *sptr;
		sptr = nullptr;
		if (OXTdispatcher -> loadfile(OXTStartupGetStack(1), sptr) != IO_NORMAL)
		{
			OXTScriptResultSet("failed to read stackfile");
			return IO_ERROR;
		}
		
		// OXT-Beyond: no stack from a file that is not one (see above)
		if (sptr == nullptr)
		{
			OXTScriptResultSet("file is not a stack (a script-only stack's first line is script \"name\")");
			return IO_ERROR;
		}
		
		t_mainstack = sptr;
		
		OXTStartupRemoveStack();
	}
	else
	{
		OXTScriptResultSet("no stackfile to run");
		return IO_ERROR;
	}
	
	OXTDefaultStackSetForGood(t_mainstack);

	// Initialization required.
	OXTscreen -> resetcursors();
	OXTImage::init();

	// MW-2010-10-22: [[ Bug 8352 ]] Make sure allowInterrupts is off by default.
	OXTEngineChangeAllowInterrupts(false);

	// OXT-Beyond: a trial build showed its banner stack here and set its
	// time limit; OXT-Beyond builds none
	
	// Now open the main stack.
	t_mainstack-> extraopen(false);
    
    OXTdispatcher->resolveparentscripts();
    
	send_startup_message();
	if (!OXTEngineIsQuitting())
		t_mainstack -> open();

	return IO_NORMAL;
}
