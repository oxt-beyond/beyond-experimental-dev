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

#include <android/log.h>

#if defined(DEBUG_LOG)

void __OXTAssert(const char *p_file, uint32_t p_line, const char *p_message)
{
}

void __OXTLogString(const char *p_file, uint32_t p_line, OXTStringRef p_message)
{
    OXTAutoStringRefAsSysString t_string_sys;
    if (!t_string_sys.Lock(p_message))
        return;
    __android_log_print(ANDROID_LOG_INFO, "revandroid", "%s", *t_string_sys);
}

void __OXTUnreachable(void)
{
    __android_log_print(ANDROID_LOG_ERROR, "revandroid",
                        "**** UNREACHABLE CODE EXECUTED ****");
	abort();
}

#endif
