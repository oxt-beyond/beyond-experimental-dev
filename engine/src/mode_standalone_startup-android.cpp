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

// How a standalone starts on Android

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

IO_stat OXTDispatch::startup(void)
{
	startdir = OXTS_getcurdir();
	OXTMust(OXTStringConvertToCString(OXTStartupGetEnginePath(), enginedir));
	char *eptr = strrchr(enginedir, PATH_SEPARATOR);
	if (eptr != NULL)
		*eptr = '\0';
	else
		*enginedir = '\0';

	// set up image cache before the first stack is opened
	OXTCachedImageRep::init();
	
#if defined(_DEBUG) || defined(_SHARK)
	// MW-2013-06-13: [[ CloneAndRun ]] If there is no capsule and we are in profile/debug mode then
	//   use a file directly.
	if (OXTStandaloneGetCapsuleInfo() . size == 0)
	{
		IO_handle t_stream;
	
		// In debug mode, we (for now) load a fixed stack
        extern IO_handle android_get_mainstack_stream();
        t_stream = android_get_mainstack_stream();
		
		if (t_stream == NULL)
        {
		    OXTScriptResultSet("unable to open startup stack");
			return IO_ERROR;
        }
		
		OXTStack *t_stack;
		if (readstartupstack(t_stream, t_stack) != IO_NORMAL)
        {
		    OXTScriptResultSet("unable to read startup stack");
			return IO_ERROR;
        }
		
		OXTS_close(t_stream);
		
		OXTDefaultStackSetForGood(t_stack);
		
		t_stack -> extraopen(false);
		
        OXTdispatcher->resolveparentscripts();
        
		OXTscreen->resetcursors();
		OXTImage::init();
		
        OXTdispatcher -> loadexternal(OXTSTR("revzip"));
        OXTdispatcher -> loadexternal(OXTSTR("revdb"));
        OXTdispatcher -> loadexternal(OXTSTR("revxml"));
        OXTdispatcher -> loadexternal(OXTSTR("dbsqlite"));
        OXTdispatcher -> loadexternal(OXTSTR("dbmysql"));
		
		// MW-2010-12-18: Startup message / stack init now down in 'main'
		return IO_NORMAL;
	}
#endif
	
	// The info structure that will be filled in while parsing the capsule.
	OXTStandaloneCapsuleInfo t_info;
	memset(&t_info, 0, sizeof(OXTStandaloneCapsuleInfo));

	// Create a capsule and fill with the standalone data
	OXTCapsuleRef t_capsule;
	t_capsule = nil;
	if (!OXTCapsuleOpen(OXTStandaloneCapsuleCallback, &t_info, t_capsule))
		return IO_ERROR;
	
	if (((OXTStandaloneGetCapsuleInfo() . size) & (1 << 31U)) == 0)
	{
		// Capsule is not spilled - just use the project section.
		if (!OXTCapsuleFillNoCopy(t_capsule, (const void *)&OXTStandaloneGetCapsuleInfo() . data[0], OXTStandaloneGetCapsuleInfo() . size, true))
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
			!OXTCapsuleFillNoCopy(t_capsule, (const void *)&OXTStandaloneGetCapsuleInfo() . data, 2044, false) ||
			!OXTCapsuleFillFromFile(t_capsule, *t_spill, 0, false) ||
			!OXTCapsuleFillNoCopy(t_capsule, (const uint8_t *)&OXTStandaloneGetCapsuleInfo() . data + 2044, 2048, true))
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

	OXTDefaultStackSetForGood(t_info . stack);
	OXTCapsuleClose(t_capsule);
	
	// OXT-Beyond: a trial build showed its banner here and set its time
	// limit; OXT-Beyond builds none
	
	if (!OXTEngineIsQuitting())
	{
		t_info . stack -> extraopen(false);
	
        OXTdispatcher->resolveparentscripts();
        
		OXTscreen->resetcursors();
		OXTImage::init();
	}
	
	// MW-2010-12-18: Startup message / stack init now down in 'main'
    
	return IO_NORMAL;
}
