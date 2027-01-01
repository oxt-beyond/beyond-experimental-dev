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

// How a standalone starts in a web page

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
#include "stacksecurity.h"

////////////////////////////////////////////////////////////////////////////////

extern void send_startup_message(bool p_do_relaunch = true);

#define kOXTEmscriptenBootStackFilename "/boot/standalone/__boot.livecode"
#define kOXTEmscriptenStartupCapsuleFilename "/boot/__startup.data"

IO_stat
OXTDispatch::startup()
{
	/* The standalone data should already have been unpacked by now */

	/* Load the standalone capsule data */

	// The info structure that will be filled in while parsing the capsule.
	OXTStandaloneCapsuleInfo t_info;
	memset(&t_info, 0, sizeof(OXTStandaloneCapsuleInfo));

	// Create a capsule and fill with the standalone data
	OXTCapsuleRef t_capsule;
	t_capsule = nil;
	if (!OXTCapsuleOpen(OXTStandaloneCapsuleCallback, &t_info, t_capsule))
	{
		OXTScriptResultSet("failed to create startup capsule");
		return IO_ERROR;
	}
	
	if (!OXTCapsuleFillFromFile(t_capsule, OXTSTR(kOXTEmscriptenStartupCapsuleFilename), 4, true))
	{
		OXTScriptResultSet("failed to read startup data file");
		OXTCapsuleClose(t_capsule);
		return IO_ERROR;
	}
	
	// Process the capsule. (One without a stack has nothing to open)
	if (!OXTCapsuleProcess(t_capsule) || t_info . stack == nullptr)
	{
		OXTLog("failed to process startup data file");
		OXTScriptResultSet("failed to process startup data file");
		OXTCapsuleClose(t_capsule);
		return IO_ERROR;
	}

	OXTStack *t_stack = t_info . stack;
	OXTCapsuleClose(t_capsule);

	OXTDefaultStackSetForGood(t_stack);
    
    // the first auxiliary stack loaded during startup will currently be the home stack
    // we want it to be the initial stack
    OXTdispatcher->changehome(t_stack);

	/* Complete startup tasks and send the startup message */

	OXTscreen -> resetcursors();
	OXTImage::init();

	OXTEngineChangeAllowInterrupts(false);

	OXTDefaultStackGet()->extraopen(false);

    OXTdispatcher->resolveparentscripts();
    
	send_startup_message();

	if (!OXTEngineIsQuitting())
	{
		OXTDefaultStackGet()->open();
	}

	return IO_NORMAL;
}
