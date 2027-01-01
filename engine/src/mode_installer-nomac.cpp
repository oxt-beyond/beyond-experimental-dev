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

// What an installer installs on Linux and Windows is in the program itself

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "osspec.h"
#include "scriptresult.h"

#include "mode_installer.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTInstallerFindPayload(const void *&r_payload_data, uint32_t &r_payload_size)
{
	OXTCapsuleInfo *t_info;
	t_info = OXTInstallerFindPayloadSection();
	if (t_info != nil && t_info -> size > sizeof(OXTCapsuleInfo))
	{
		r_payload_data = t_info -> data;
		r_payload_size = t_info -> size;
		return true;
	}

#ifdef _DEBUG
	// An installer that is being debugged takes its payload from a file
	static OXTDataRef s_test_payload = nil;
	OXTValueRelease(s_test_payload);
	s_test_payload = nil;

	OXTAutoStringRef t_payload_file;
	if (!OXTS_getenv(OXTSTR("TEST_PAYLOAD"), &t_payload_file) ||
		!OXTS_loadbinaryfile(*t_payload_file, s_test_payload) ||
		OXTDataIsEmpty(s_test_payload))
	{
		OXTScriptResultSet("could not load payload");
		return false;
	}

	r_payload_data = OXTDataGetBytePtr(s_test_payload);
	r_payload_size = OXTDataGetLength(s_test_payload);
	return true;
#else
	OXTScriptResultSet("could not find payload");
	return false;
#endif
}

////////////////////////////////////////////////////////////////////////////////
