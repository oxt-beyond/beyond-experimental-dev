/*                                                                     -*-c++-*-
Copyright (C) 2003-2015 LiveCode Ltd.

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

// Strings as the system's own calls take and give them: names of files, commands and the
// environment. They are in UTF-8 everywhere but on Linux and Windows.

#include <foundation.h>
#include <foundation-auto.h>

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

bool
__OXTSystemStringInitialize(void)
{
    return true;
}

void
__OXTSystemStringFinalize(void)
{
}

bool OXTStringConvertToSysString(OXTStringRef p_string, char *& r_system_string, size_t& r_byte_count)
{
	__OXTAssertIsString(p_string);

    uindex_t t_byte_count;
    if (!OXTStringConvertToUTF8(p_string, r_system_string, t_byte_count))
        return false;
    r_byte_count = t_byte_count;
    return true;
}

bool
OXTStringCreateWithSysString(const char *p_sys_string,
                            OXTStringRef & r_string)
{
	/* Fast path for empty string */
	if (nil == p_sys_string || 0 == *p_sys_string)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	/* Count the number of chars */
	size_t t_byte_count;
	for (t_byte_count = 0; p_sys_string[t_byte_count] != '\0'; ++t_byte_count);

	return OXTStringCreateWithBytes((const byte_t *) p_sys_string,
	                               t_byte_count,
	                               kOXTStringEncodingUTF8,
	                               false, /* is_external_rep */
	                               r_string);
}
