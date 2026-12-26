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

#ifndef __MC_EXEC_DEBUGGING__
#define __MC_EXEC_DEBUGGING__

// Breakpoints, and what the debugger is told.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

// (an engine can start in a process that had one before)
void MCDebuggingInitialize(void);
void MCDebuggingFinalize(void);

// The command that "log" stands for: "the logMessage"
MCNameRef MCDebuggingGetLogMessageName(void);

void MCDebuggingExecBreakpoint(MCExecContext& ctxt, uinteger_t p_line, uinteger_t p_pos);
void MCDebuggingExecDebugDo(MCExecContext& ctxt, MCStringRef p_script, uinteger_t p_line, uinteger_t p_pos);
void MCDebuggingExecAssert(MCExecContext& ctxt, int type, bool p_eval_success, bool p_result);

void MCDebuggingGetTraceAbort(MCExecContext& ctxtm, bool& r_value);
void MCDebuggingSetTraceAbort(MCExecContext& ctxtm, bool p_value);
void MCDebuggingGetTraceDelay(MCExecContext& ctxt, uinteger_t& r_value);
void MCDebuggingSetTraceDelay(MCExecContext& ctxt, uinteger_t p_value);
void MCDebuggingGetTraceReturn(MCExecContext& ctxtm, bool& r_value);
void MCDebuggingSetTraceReturn(MCExecContext& ctxtm, bool p_value);
void MCDebuggingGetTraceStack(MCExecContext& ctxt, MCStringRef& r_value);
void MCDebuggingSetTraceStack(MCExecContext& ctxt, MCStringRef p_value);
void MCDebuggingGetTraceUntil(MCExecContext& ctxt, uinteger_t& r_value);
void MCDebuggingSetTraceUntil(MCExecContext& ctxt, uinteger_t p_value);
void MCDebuggingGetMessageMessages(MCExecContext& ctxtm, bool& r_value);
void MCDebuggingSetMessageMessages(MCExecContext& ctxtm, bool p_value);

void MCDebuggingGetBreakpoints(MCExecContext& ctxt, MCStringRef& r_value);
void MCDebuggingSetBreakpoints(MCExecContext& ctxt, MCStringRef p_value);
void MCDebuggingGetDebugContext(MCExecContext& ctxt, MCStringRef& r_value);
void MCDebuggingSetDebugContext(MCExecContext& ctxt, MCStringRef p_value);
void MCDebuggingGetExecutionContexts(MCExecContext& ctxt, MCStringRef& r_value);
void MCDebuggingGetWatchedVariables(MCExecContext& ctxt, MCStringRef& r_value);
void MCDebuggingSetWatchedVariables(MCExecContext& ctxt, MCStringRef p_value);
void MCDebuggingExecPutIntoMessage(MCExecContext& ctxt, MCStringRef value, int where);
void MCDebuggingGetLogMessage(MCExecContext& ctxt, MCStringRef& r_value);
void MCDebuggingSetLogMessage(MCExecContext& ctxt, MCStringRef p_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_DEBUGGING__
