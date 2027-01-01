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

#include "actions.h"
#include "nomemory.h"
#include "oxterror.h"
#include "scriptflow.h"
#include "statemnt.h"

#include "scriptdebugger.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTScriptDebugger::s_is_stepping = false;
uindex_t OXTScriptDebugger::s_breakpoint_count = 0;
uindex_t OXTScriptDebugger::s_watch_count = 0;

static OXTScriptDebuggerHost *s_debugger_host = nil;

void OXTScriptDebuggerSetHost(OXTScriptDebuggerHost *p_host)
{
	s_debugger_host = p_host;
}

////////////////////////////////////////////////////////////////////////////////

void OXTB_trace(OXTExecContext &ctxt, uint2 line, uint2 pos)
{
	if (s_debugger_host != nil)
		s_debugger_host -> Trace(ctxt, line, pos);
}

void OXTB_break(OXTExecContext &ctxt, uint2 line, uint2 pos)
{
	if (s_debugger_host != nil)
		s_debugger_host -> Break(ctxt, line, pos);
}

void OXTB_variablechanged(OXTExecContext &ctxt, OXTNameRef p_name, bool p_is_global, const OXTExecValue& p_value)
{
	if (s_debugger_host != nil)
		s_debugger_host -> VariableChanged(ctxt, p_name, p_is_global, p_value);
}

bool OXTB_error(OXTExecContext &ctxt, uint2 line, uint2 pos, uint2 id)
{
	return s_debugger_host != nil && s_debugger_host -> Error(ctxt, line, pos, id);
}

void OXTB_setmsg(OXTExecContext &ctxt, OXTStringRef p_string)
{
	if (s_debugger_host != nil)
		s_debugger_host -> SetMessageBox(ctxt, p_string);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTB_wantserror(uint2 p_own_try)
{
	return OXTScriptDebugger::IsFollowing() &&
		OXTOpenTry::Count() == p_own_try && !OXTErrorDialogsAreLocked() && !OXTExitToTop::IsAsked();
}

bool OXTB_retry(OXTExecContext &ctxt, uint2 line, uint2 pos, uint2 id, uint2 p_own_try)
{
	if (!OXTB_wantserror(p_own_try))
		return false;

	// The debugger looks at the script's variables with debugDo, which runs in
	// this context: in a state of error, not even the first of them would.
	ctxt . IgnoreLastError();

	// (Whether it steps on from there is up to the debugger)
	return OXTB_error(ctxt, line, pos, id) && OXTScriptDebugger::IsStepping();
}

Exec_stat OXTB_retrystatement(OXTExecContext &ctxt, OXTStatement *p_statement, uint2 id, uint2 p_own_try)
{
	Exec_stat t_stat;
	t_stat = ES_ERROR;
	while (t_stat == ES_ERROR &&
		   OXTB_retry(ctxt, p_statement -> getline(), p_statement -> getpos(), id, p_own_try))
	{
		p_statement -> exec_ctxt(ctxt);
		t_stat = OXTNoMemoryAfterStatement(ctxt, ctxt . GetExecStat());
		ctxt . IgnoreLastError();

		OXTActionsRunAfterStatement();
	}

	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////
