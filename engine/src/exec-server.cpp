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

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "osspec.h"
#include "scriptflow.h"
#include "exec.h"

#include "srvsession.h"

#ifdef _SERVER
#include "srvoutput.h"
#include "srvscript.h"
#include "nomemory.h"
#endif

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTServerErrorModeTypeElementInfo[] =
{
	{ "", kOXTSErrorModeNone, true },
	{ "quiet", kOXTSErrorModeQuiet, false },
	{ "stderr", kOXTSErrorModeStderr, false },
	{ "inline", kOXTSErrorModeInline, false },
	{ "debugger", kOXTSErrorModeDebugger, true },
};

static OXTExecEnumTypeInfo _kOXTServerErrorModeTypeInfo =
{
	"Server.ErrorMode",
	sizeof(_kOXTServerErrorModeTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTServerErrorModeTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTServerOutputLineEndingsTypeElementInfo[] =
{
	{ "lf", kOXTSOutputLineEndingsLF, false },
	{ "cr", kOXTSOutputLineEndingsCR, false },
	{ "crlf", kOXTSOutputLineEndingsCRLF, false },
};

static OXTExecEnumTypeInfo _kOXTServerOutputLineEndingsTypeInfo =
{
	"Server.OutputLineEndings",
	sizeof(_kOXTServerOutputLineEndingsTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTServerOutputLineEndingsTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTServerOutputTextEncodingTypeElementInfo[] =
{
	{ "windows-1252", kOXTSOutputTextEncodingWindows1252, false },
	{ "windows", kOXTSOutputTextEncodingWindows1252, false },
	{ "macintosh", kOXTSOutputTextEncodingMacRoman, false },
	{ "macroman", kOXTSOutputTextEncodingMacRoman, false },
	{ "mac", kOXTSOutputTextEncodingMacRoman, false },
	{ "iso-8859-1", kOXTSOutputTextEncodingISO8859_1, false },
	{ "linux", kOXTSOutputTextEncodingISO8859_1, false },
	{ "utf-8", kOXTSOutputTextEncodingUTF8, false },
	{ "utf8", kOXTSOutputTextEncodingUTF8, false },
	{ "native", kOXTSOutputTextEncodingNative, false },
};

static OXTExecEnumTypeInfo _kOXTServerOutputTextEncodingTypeInfo =
{
	"Server.OutputTextEncoding",
	sizeof(_kOXTServerOutputTextEncodingTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTServerOutputTextEncodingTypeElementInfo
};

//////////

// OXT-Beyond: the sessionCookieSameSite. Empty, the default, sends no
// SameSite attribute. The values are those of OXTServerCookieSameSite
// (srvoutput.h), which only the server engine includes.
static OXTExecEnumTypeElementInfo _kOXTServerSessionCookieSameSiteTypeElementInfo[] =
{
	{ "", 0, false },
	{ "lax", 1, false },
	{ "strict", 2, false },
	{ "none", 3, false },
};

static OXTExecEnumTypeInfo _kOXTServerSessionCookieSameSiteTypeInfo =
{
	"Server.SessionCookieSameSite",
	sizeof(_kOXTServerSessionCookieSameSiteTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTServerSessionCookieSameSiteTypeElementInfo
};

//////////

OXTExecEnumTypeInfo *kOXTServerSessionCookieSameSiteTypeInfo = &_kOXTServerSessionCookieSameSiteTypeInfo;
OXTExecEnumTypeInfo *kOXTServerErrorModeTypeInfo = &_kOXTServerErrorModeTypeInfo;
OXTExecEnumTypeInfo *kOXTServerOutputLineEndingsTypeInfo = &_kOXTServerOutputLineEndingsTypeInfo;
OXTExecEnumTypeInfo *kOXTServerOutputTextEncodingTypeInfo = &_kOXTServerOutputTextEncodingTypeInfo;

////////////////////////////////////////////////////////////////////////////////

bool OXTServerDeleteSession();

void OXTServerExecDeleteSession(OXTExecContext& ctxt)
{
#ifdef _SERVER
	if (!OXTServerDeleteSession())
		ctxt . LegacyThrow(EE_UNDEFINED);
#endif
}

////////////////////////////////////////////////////////////////////////////////

bool OXTServerStartSession(OXTExecContext &ctxt);

void OXTServerExecStartSession(OXTExecContext& ctxt)
{
#ifdef _SERVER
    if (!OXTServerStartSession(ctxt))
		ctxt . LegacyThrow(EE_UNDEFINED);
#endif
}

////////////////////////////////////////////////////////////////////////////////

bool OXTServerStopSession();

void OXTServerExecStopSession(OXTExecContext& ctxt)
{
#ifdef _SERVER
	if (!OXTServerStopSession())
		ctxt . LegacyThrow(EE_UNDEFINED);
#endif
}

////////////////////////////////////////////////////////////////////////////////

void OXTServerExecInclude(OXTExecContext& ctxt, OXTStringRef p_filename, bool p_is_require)
{
#ifdef _SERVER
	OXTServerScript *t_script;
	t_script = static_cast<OXTServerScript *>(ctxt . GetObject());

	if (t_script -> GetIncludeDepth() > 16)
	{
		ctxt . LegacyThrow(EE_INCLUDE_TOOMANY);
		return;
	}
	
	if (!t_script -> Include(ctxt, p_filename, p_is_require))
	{
		ctxt . LegacyThrow(EE_SCRIPT_ERRORPOS);
		return;
	}
#else
	ctxt . LegacyThrow(p_is_require ? EE_REQUIRE_BADCONTEXT : EE_INCLUDE_BADCONTEXT);
#endif
}

void OXTServerExecEcho(OXTExecContext& ctxt, OXTStringRef p_data)
{
    if (!OXTS_put(ctxt, kOXTSPutOutput, p_data))
		OXTExitToTop::SetAsked(true);
}

////////////////////////////////////////////////////////////////////////////////

void OXTServerExecPutHeader(OXTExecContext& ctxt, OXTStringRef p_value, bool p_as_new)
{
    if (!OXTS_put(ctxt, p_as_new ? kOXTSPutNewHeader : kOXTSPutHeader, p_value))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTServerExecPutBinaryOutput(OXTExecContext& ctxt, OXTDataRef p_value)
{
    if (!OXTS_put_binary(ctxt, kOXTSPutBinaryOutput, p_value))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTServerExecPutContent(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (!OXTS_put(ctxt, kOXTSPutContent, p_value))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTServerExecPutContentUnicode(OXTExecContext& ctxt, OXTDataRef p_value)
{
	OXTAutoStringRef t_string;
	if (!OXTStringCreateWithChars((const unichar_t*)OXTDataGetBytePtr(p_value), OXTDataGetLength(p_value)/sizeof(unichar_t), &t_string)
		|| !OXTS_put(ctxt, kOXTSPutContent, *t_string))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTServerExecPutMarkup(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (!OXTS_put(ctxt, kOXTSPutMarkup, p_value))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTServerExecPutMarkupUnicode(OXTExecContext& ctxt, OXTDataRef p_value)
{
	OXTAutoStringRef t_string;
	if (!OXTStringCreateWithChars((const unichar_t*)OXTDataGetBytePtr(p_value), OXTDataGetLength(p_value)/sizeof(unichar_t), &t_string)
		|| !OXTS_put(ctxt, kOXTSPutMarkup, *t_string))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}

void OXTServerExecPutCookie(OXTExecContext& ctxt, OXTStringRef p_name, OXTStringRef p_value, uinteger_t p_expires, OXTStringRef p_path, OXTStringRef p_domain, bool p_is_secure, bool p_http_only)
{
#ifdef _SERVER
	OXTOrTellIfNoMemory(OXTServerSetCookie(p_name, p_value, p_expires, p_path, p_domain, p_is_secure, p_http_only));
#endif
}

////////////////////////////////////////////////////////////////////////////////

void OXTServerGetErrorMode(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = (intenum_t)OXTS_get_errormode();
}

void OXTServerSetErrorMode(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTS_set_errormode((OXTSErrorMode)p_value);
}

void OXTServerGetOutputTextEncoding(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = (intenum_t)OXTS_get_outputtextencoding();
}

void OXTServerSetOutputTextEncoding(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTS_set_outputtextencoding((OXTSOutputTextEncoding) p_value);
}

void OXTServerGetOutputLineEnding(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = (intenum_t)OXTS_get_outputlineendings();
}

void OXTServerSetOutputLineEnding(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTS_set_outputlineendings((OXTSOutputLineEndings) p_value);
}

void OXTServerGetSessionSavePath(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	if (OXTS_get_session_save_path(r_value))
		return;

	ctxt . Throw();
}

void OXTServerSetSessionSavePath(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (OXTS_set_session_save_path(p_value))
		return;

	ctxt . Throw();
}

void OXTServerGetSessionLifetime(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTS_get_session_lifetime();
}

void OXTServerSetSessionLifetime(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTS_set_session_lifetime(p_value);
}

void OXTServerGetSessionCookieName(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	if (OXTS_get_session_name(r_value))
		return;

	ctxt . Throw();
}

void OXTServerSetSessionCookieName(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (OXTS_set_session_name(p_value))
		return;

	ctxt . Throw();
}

void OXTServerGetSessionId(OXTExecContext& ctxt, OXTStringRef &r_value)
{
	if (OXTS_get_session_id(r_value))
		return;

	ctxt . Throw();
}

void OXTServerSetSessionId(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (OXTS_set_session_id(p_value))
		return;

	ctxt . Throw();
}

// OXT-Beyond: the sessionCookieSecure and the sessionCookieSameSite. Like the
// other session properties they can be read and set in every engine, and
// only the server engine has a session cookie to give them to. All are off
// unless a script sets them, so sessions and their cookie are LiveCode's
// until then.
static OXTServerSessionSettings s_session_settings = {false, 0, false};

const OXTServerSessionSettings &OXTServerGetSessionSettings(void)
{
	return s_session_settings;
}

void OXTServerGetSessionCookieSecure(OXTExecContext& ctxt, bool& r_value)
{
	r_value = s_session_settings . cookie_secure;
}

void OXTServerSetSessionCookieSecure(OXTExecContext& ctxt, bool p_value)
{
	s_session_settings . cookie_secure = p_value;
}

void OXTServerGetSessionCookieSameSite(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = s_session_settings . cookie_same_site;
}

void OXTServerSetSessionCookieSameSite(OXTExecContext& ctxt, intenum_t p_value)
{
	s_session_settings . cookie_same_site = p_value;
}

// OXT-Beyond: the sessionStrictMode (OXTSessionStart), read and set as the
// two above are.
void OXTServerGetSessionStrictMode(OXTExecContext& ctxt, bool& r_value)
{
	r_value = s_session_settings . strict_mode;
}

void OXTServerSetSessionStrictMode(OXTExecContext& ctxt, bool p_value)
{
	s_session_settings . strict_mode = p_value;
}
