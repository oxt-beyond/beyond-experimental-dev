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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "urlresult.h"

#include "exec-context.h"
#include "variable.h"

////////////////////////////////////////////////////////////////////////////////

// What the last URL gave (urlresult.h)
static OXTVariable *s_url_result = nil;

void OXTUrlResultInitialize(void)
{
	OXTMust(OXTVariable::createwithname(OXTNAME("MCurlresult"), s_url_result));
}

void OXTUrlResultFinalize(void)
{
	delete s_url_result;
	s_url_result = nil;
}

void OXTUrlResultClear(void)
{
	s_url_result -> clear();
}

bool OXTUrlResultSet(OXTValueRef p_value)
{
	return s_url_result -> setvalueref(p_value);
}

bool OXTUrlResultAppend(OXTStringRef p_text)
{
	OXTExecContext ctxt;
	return s_url_result -> set(ctxt, p_text, kOXTVariableSetAfter);
}

OXTValueRef OXTUrlResultGet(void)
{
	return s_url_result -> getvalueref();
}

bool OXTUrlResultCopy(OXTValueRef& r_value)
{
	return s_url_result -> copyasvalueref(r_value);
}

////////////////////////////////////////////////////////////////////////////////
