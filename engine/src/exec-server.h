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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_SERVER__
#define __MC_EXEC_SERVER__

// What a page of a server says and is asked.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

extern MCExecEnumTypeInfo *kMCServerErrorModeTypeInfo;
extern MCExecEnumTypeInfo *kMCServerOutputLineEndingsTypeInfo;
extern MCExecEnumTypeInfo *kMCServerOutputTextEncodingTypeInfo;
extern MCExecEnumTypeInfo *kMCServerSessionCookieSameSiteTypeInfo;

void MCServerExecPutHeader(MCExecContext& ctxt, MCStringRef value, bool as_new);
void MCServerExecPutBinaryOutput(MCExecContext& ctxt, MCDataRef value);
void MCServerExecPutContent(MCExecContext& ctxt, MCStringRef value);
void MCServerExecPutContentUnicode(MCExecContext& ctxt, MCDataRef value);
void MCServerExecPutMarkup(MCExecContext& ctxt, MCStringRef value);
void MCServerExecPutMarkupUnicode(MCExecContext& ctxt, MCDataRef value);
void MCServerExecPutCookie(MCExecContext& ctxt, MCStringRef name, MCStringRef value, uinteger_t expires, MCStringRef path, MCStringRef domain, bool is_secure, bool http_only);

void MCServerExecDeleteSession(MCExecContext& ctxt);
void MCServerExecStartSession(MCExecContext& ctxt);
void MCServerExecStopSession(MCExecContext& ctxt);

void MCServerExecInclude(MCExecContext& ctxt, MCStringRef filename, bool is_require);
void MCServerExecEcho(MCExecContext& ctxt, MCStringRef data);

void MCServerGetErrorMode(MCExecContext& ctxt, intenum_t& r_value);
void MCServerSetErrorMode(MCExecContext& ctxt, intenum_t p_value);
void MCServerGetOutputLineEnding(MCExecContext& ctxt, intenum_t& r_value);
void MCServerSetOutputLineEnding(MCExecContext& ctxt, intenum_t p_value);
void MCServerGetOutputTextEncoding(MCExecContext& ctxt, intenum_t& r_value);
void MCServerSetOutputTextEncoding(MCExecContext& ctxt, intenum_t p_value);
void MCServerGetSessionSavePath(MCExecContext& ctxt, MCStringRef &r_value);
void MCServerSetSessionSavePath(MCExecContext& ctxt, MCStringRef p_value);
void MCServerGetSessionLifetime(MCExecContext& ctxt, uinteger_t& r_value);
void MCServerSetSessionLifetime(MCExecContext& ctxt, uinteger_t p_value);
void MCServerGetSessionCookieName(MCExecContext& ctxt, MCStringRef &r_value);
void MCServerSetSessionCookieName(MCExecContext& ctxt, MCStringRef p_value);
void MCServerGetSessionId(MCExecContext& ctxt, MCStringRef &r_value);
void MCServerSetSessionId(MCExecContext& ctxt, MCStringRef p_value);
void MCServerGetSessionCookieSecure(MCExecContext& ctxt, bool& r_value);
void MCServerSetSessionCookieSecure(MCExecContext& ctxt, bool p_value);
void MCServerGetSessionCookieSameSite(MCExecContext& ctxt, intenum_t& r_value);
void MCServerSetSessionCookieSameSite(MCExecContext& ctxt, intenum_t p_value);
void MCServerGetSessionStrictMode(MCExecContext& ctxt, bool& r_value);
void MCServerSetSessionStrictMode(MCExecContext& ctxt, bool p_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_SERVER__
