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

#ifndef __MC_SCRIPT_DEBUGGER__
#define __MC_SCRIPT_DEBUGGER__

#include "exec-context.h"

class MCStatement;

// What the script language tells the debugger, and asks it.
//
// The debugger itself is made of scripts: those of the IDE's Script Editor, or of any stack
// that has handlers for "trace", "traceBreak", "traceError", "updateVariable" and "traceDone".
// debug.cpp sends one of these to the object whose script it is about, and the script stands
// still until "the traceReturn" is true. What the rest of the engine has to do with the
// debugger is in debug.h.

////////////////////////////////////////////////////////////////////////////////

class MCScriptDebugger
{
public:
	// Whether it is to hear of each statement: it goes through a script step by step, or
	// there is a breakpoint somewhere. (This is asked before every statement that runs)
	static bool IsFollowing(void) { return s_is_stepping || s_breakpoint_count != 0; }

	// Whether it is to hear of the new values of a variable
	static bool IsWatching(void) { return s_watch_count != 0; }

protected:
	static bool s_is_stepping;
	static uindex_t s_breakpoint_count;
	static uindex_t s_watch_count;
};

////////////////////////////////////////////////////////////////////////////////

// If it follows: what is at this place in the script runs next. (Column 0 is where a handler
// begins or ends)
extern void MCB_trace(MCExecContext &ctxt, uint2 line, uint2 pos);

// The script has a "breakpoint" here
extern void MCB_break(MCExecContext &ctxt, uint2 line, uint2 pos);

// If it watches: the variable p_name of this script has a new value
extern void MCB_variablechanged(MCExecContext &ctxt, MCNameRef p_name, bool p_is_global, const MCExecValue& p_value);

////////////////////////////////////////////////////////////////////////////////

// What fails in a script comes to the debugger first, if there is one: as soon
// as there is a breakpoint anywhere (the IDE has one from the start). It has
// traceError then, and the script stands still until the debugger lets it go.
//
// These say whether it is told of an error, and tell it. It is not told of what
// a try will catch, nor of what is to be kept quiet, nor of what only fails
// because the script has ended: after an "exit to top" in a function, a
// statement goes on without the function's value. p_own_try is 1 for what is in
// the catch or finally part of a try, which that try does not catch.
//
// What has failed is run again only when the debugger goes on from there step
// by step, for then it may have put right what was wrong. When it lets the
// script go on, ends it or has nothing to do with the error, nothing runs
// twice: what comes before the error in a statement (the handler of a function,
// say) has been done.
extern bool MCB_wantserror(uint2 p_own_try = 0);
extern bool MCB_error(MCExecContext &ctxt, uint2 line, uint2 pos, uint2 id);

// True if it is to be tried once more
extern bool MCB_retry(MCExecContext &ctxt, uint2 line, uint2 pos, uint2 id, uint2 p_own_try = 0);

// The same for a statement that has failed, and runs it once more. Returns what
// it came to in the end.
extern Exec_stat MCB_retrystatement(MCExecContext &ctxt, MCStatement *p_statement, uint2 id, uint2 p_own_try = 0);

////////////////////////////////////////////////////////////////////////////////

// (This one is for the message box, not for the debugger.) A script has given "msg" a new
// text: the IDE is told, or it goes to the terminal where nobody shows it
extern void MCB_setmsg(MCExecContext &ctxt, MCStringRef p_string);

////////////////////////////////////////////////////////////////////////////////

#endif
