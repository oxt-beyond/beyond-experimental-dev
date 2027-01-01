/*                                                                     -*-c++-*-
Copyright (C) 2016 LiveCode Ltd.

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

OXT_DLLEXPORT_DEF void
OXTSErrorReset ()
{
	SetLastError (0);
}

OXT_DLLEXPORT_DEF uint32_t
OXTSErrorGetCode ()
{
	return GetLastError ();
}

OXT_DLLEXPORT_DEF bool
OXTSErrorGetDescription (uint32_t p_code,
                        OXTStringRef& r_description)
{
	/* OXT-Beyond: the code that was asked for, and not the one that the last
	 * call of the system gave */
	DWORD t_code = p_code;

	/* No error has been recorded */
	if (0 == t_code)
	{
		return OXTStringCopy (kOXTEmptyString, r_description);
	}

	LPWSTR t_message_buffer = nil;

	DWORD t_message_len = FormatMessageW (
		(FORMAT_MESSAGE_ALLOCATE_BUFFER |
		 FORMAT_MESSAGE_FROM_SYSTEM |
		 FORMAT_MESSAGE_IGNORE_INSERTS), /* dwFlags */
		nil,    /* lpSource */
		t_code, /* dwMessageId */
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), /* dwLanguageId */
		reinterpret_cast<LPWSTR>(&t_message_buffer), /* lpBuffer */
		0,      /* nSize */
		nil);   /* arguments... */

	bool t_success = true;
	OXTAutoStringRef t_description;

	if (t_success)
		t_success = OXTStringCreateWithChars(t_message_buffer,
		                                    t_message_len,
		                                    &t_description);

	LocalFree(t_message_buffer);

	return OXTStringCopy(*t_description, r_description);
}
