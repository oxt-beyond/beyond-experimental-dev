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

#include <foundation.h>
#include <foundation-auto.h>

#include "foundation-private.h"

#include <CoreFoundation/CoreFoundation.h>

#if defined(DEBUG_LOG)

extern "C" void NSLog(CFStringRef format, ...);

void __OXTUnreachable(void)
{
	fprintf(stderr, "**** UNREACHABLE CODE EXECUTED ****\n");
	abort();
}

void __OXTAssert(const char *p_file, uint32_t p_line, const char *p_message)
{
    fprintf(stderr, "OXTAssert failed: %s:%u \"%s\"\n", p_file, p_line, p_message);
    abort();
}

void __OXTLogString(const char *p_file, uint32_t p_line, OXTStringRef p_message)
{
    CFStringRef t_cf_string;
    if (OXTStringConvertToCFStringRef(p_message, t_cf_string))
    {
        NSLog(CFSTR("%@"), t_cf_string);
        CFRelease(t_cf_string);
    }
}

#endif
