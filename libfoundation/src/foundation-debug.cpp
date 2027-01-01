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

#if defined(DEBUG_LOG)

void __OXTLog(const char *p_file, uint32_t p_line, const char *p_format, ...)
{
    OXTAutoStringRef t_message;

    va_list t_args;
    va_start(t_args, p_format);
    bool t_success;
    t_success = OXTStringFormatV(&t_message, p_format, t_args);
    va_end(t_args);

    // (without memory for the line, the log is without it)
    if (t_success)
        __OXTLogString(p_file, p_line, *t_message);
}

#endif
