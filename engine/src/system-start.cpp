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

#include "osspec.h"
#include "stacksecurity.h"

#include "system.h"

#include "foundation.h"
#include "foundation-system.h"

// The start and the end of the system's functions (osspec.h) in an engine: which system it is,
// and what the engine wants of it before anything else

////////////////////////////////////////////////////////////////////////////////

void OXTS_common_init(void)
{
	OXTsystem -> Initialize();    
    OXTsystem -> SetErrno(errno);

	OXTStackSecurityInit();
}

void OXTS_preinit()
{
	OXTsystem = OXTSystemCreate();
}

void OXTS_init()
{
    // Do the pre-init if not already complete
    if (OXTsystem == nil)
        OXTS_preinit();

	OXTS_common_init();
}

void OXTS_shutdown(void)
{
	OXTsystem -> Finalize();
}

////////////////////////////////////////////////////////////////////////////////
