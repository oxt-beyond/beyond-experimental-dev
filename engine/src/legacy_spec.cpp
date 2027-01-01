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
   Mark Wieder (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "parsedef.h"
#include "filedefs.h"
#include "osspec.h"

#include "scriptresult.h"
#include "variable.h"

#include "exec.h"

char *OXTS_getcurdir(void)
{
	OXTAutoStringRef t_current;
	char *t_cstring;
    OXTS_getcurdir(&t_current);
	if (OXTStringGetLength(*t_current) &&
        OXTStringConvertToCString(*t_current, t_cstring))
		return t_cstring;
	return NULL;
}

char *OXTS_resolvepath(const char* p_path)
{
	OXTAutoStringRef t_path;
	OXTAutoStringRef t_resolved;
	char *t_cstring;

	if (OXTStringCreateWithCString(p_path, &t_path) && OXTS_resolvepath(*t_path, &t_resolved) && OXTStringConvertToCString(*t_resolved, t_cstring))
		return t_cstring;

	return NULL;
}

const char *OXTS_tmpnam()
{
	// MW-2008-06-19: Make sure fname is stored in a static to keep the (rather
	//   unpleasant) current semantics of the call.
	static char *fname;
	if (NULL != fname)
	{
		delete fname;
		fname = NULL;
	}

	OXTAutoStringRef t_tmpname;
	OXTS_tmpnam(&t_tmpname);
    /* UNCHECKED */ OXTStringConvertToCString(*t_tmpname, fname);

	return fname;
}

Boolean OXTS_exists(const char *path, Boolean file)
{
	OXTAutoStringRef t_string;
	/* UNCHECKED */ OXTStringCreateWithCString(path, &t_string);

	return OXTS_exists(*t_string, file == True);
}
