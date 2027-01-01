/*                                                                     -*-c++-*-
Copyright (C) 2015 LiveCode Ltd.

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

#include "system-private.h"

#include <foundation-auto.h>

#include <windows.h>
#include <shellapi.h>

/* This is needed for CommandLineToArgvW */
#pragma comment(lib, "shell32.lib")

/* An argument given to OXTSCommandLineCapture(), which is in UTF-8. (The
 * system's own are in UTF-16: see below) */
bool
__OXTSCommandLineStringCreate (const char *p_argument, OXTStringRef & r_string)
{
	return OXTStringCreateWithBytes ((const byte_t *)p_argument,
	                                (uindex_t)strlen (p_argument),
	                                kOXTStringEncodingUTF8, false, r_string);
}

static bool
__OXTSCommandLineCaptureWideStrings (uindex_t p_count, LPWSTR p_arguments[])
{
	OXTAutoStringRefArray t_strings;
	if (!t_strings.New (p_count))
		return false;

	for (uindex_t i = 0; i < p_count; ++i)
	{
		if (!OXTStringCreateWithWString (p_arguments[i], t_strings[i]))
			return false;
	}

	return __OXTSCommandLineSetStrings (p_count, t_strings.Ptr ());
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineCaptureWindows (void)
{
	int t_count;
	LPWSTR *t_arguments = CommandLineToArgvW (GetCommandLineW (), &t_count);
	if (NULL == t_arguments)
		return false; /* FIXME proper error */

	bool t_success = __OXTSCommandLineCaptureWideStrings (t_count, t_arguments);

	LocalFree (t_arguments);

	return t_success;
}
