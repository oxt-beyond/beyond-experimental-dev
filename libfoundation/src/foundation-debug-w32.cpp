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

#include <windows.h>
#include <crtdbg.h>

void __OXTAssert(const char *p_file, uint32_t p_line, const char *p_message)
{
	_CrtDbgReport(_CRT_ASSERT, p_file, p_line, NULL, "%s", p_message);
}

void __OXTLogString(const char *p_file, uint32_t p_line, OXTStringRef p_message)
{
    OXTAutoStringRef t_file;
    OXTAutoStringRefAsWString t_file_w;
    OXTAutoStringRef t_string;
    OXTAutoStringRefAsWString t_wstring;
    // (without memory for the line, the log is without it)
    if (!OXTStringCreateWithCString(p_file, &t_file) ||
        !t_file_w.Lock(*t_file) ||
        !OXTStringFormat(&t_string, "[%u] %@\n", GetCurrentProcessId(), p_message) ||
        !t_wstring.Lock(*t_string))
        return;
    _CrtDbgReportW(_CRT_WARN, *t_file_w, p_line, NULL, *t_wstring);
}

void __OXTUnreachable(void)
{
	// fprintf(stderr, "**** UNREACHABLE CODE EXECUTED ****\n");
	abort();
}

#endif
