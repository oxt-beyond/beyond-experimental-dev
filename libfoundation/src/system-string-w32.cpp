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
// environment. On Windows they are in the encoding of the console.

#include <foundation.h>
#include <foundation-auto.h>

#include "foundation-private.h"

#include <windows.h>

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

    UINT t_codepage;
    t_codepage = GetConsoleOutputCP();
    
    int t_needed;
    t_needed = WideCharToMultiByte(t_codepage,
                                   WC_COMPOSITECHECK | WC_NO_BEST_FIT_CHARS,
                                   OXTStringGetCharPtr(p_string),
                                   -1,
                                   NULL,
                                   0,
                                   NULL,
                                   NULL);
    
    OXTAutoArray<char> t_bytes;
    if (!t_bytes . New(t_needed))
        return false;
    
    if (WideCharToMultiByte(t_codepage,
                            WC_COMPOSITECHECK | WC_NO_BEST_FIT_CHARS,
                            OXTStringGetCharPtr(p_string),
                            -1,
                            t_bytes . Ptr(),
                            t_needed,
                            NULL,
                            NULL) == 0)
        return false;
    
    uindex_t t_size;
    char *t_ptr;
    t_bytes . Take(t_ptr, t_size);
    
    r_system_string = t_ptr;
    
    // Account for the fact that array size includes the NUL byte.
    r_byte_count = t_size - 1;
    
    return true;
}
