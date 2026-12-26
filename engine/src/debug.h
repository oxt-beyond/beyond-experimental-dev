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

#ifndef __MC_DEBUG_H__
#define __MC_DEBUG_H__

#include "objecthandle.h"
#include "scriptdebugger.h"
#include "sysdefs.h"

class MCHandler;
class MCParameter;

// What the debugger has to do with the rest of the engine: with its properties, with the
// commands that it does not follow, with the windows, and with the end of the engine. What the
// script language tells it is in scriptdebugger.h, which says too what the debugger is.
//
// All of it is on the thread that scripts run on.

class MCDebugger : public MCScriptDebugger
{
public:
	// (an engine can start in a process that had one before)
	static void Initialize(void);
	static void Finalize(void);

	// Whether it is told of the next statement, whichever handler that is in. (For what sends
	// the debugger its messages: debug.cpp, and srvdebug.cpp on a server)
	static bool IsStepping(void) { return s_is_stepping; }
	static void SetIsStepping(bool p_is_stepping) { s_is_stepping = p_is_stepping; }

	// "the traceStack": the handlers of this stack are gone through step by step, from their
	// first statement on, and so is what they call. nil if there is none
	static MCStack *GetTraceStack(void);
	static void SetTraceStack(MCStack *p_stack);

	// Whether there is one now. If so, a handler that a message has found runs with Run, and
	// not by itself
	static bool HasTraceStack(void) { return s_trace_stack.IsValid() && s_trace_return; }
	static Exec_stat Run(MCHandler *p_handler, MCExecContext& ctxt, MCParameter *p_parameters);

	// "the traceReturn": false while a script stands still. The debugger sets it to true, and
	// the script goes on
	static bool GetTraceReturn(void) { return s_trace_return; }
	static void SetTraceReturn(bool p_return) { s_trace_return = p_return; }

	// "the traceAbort": true if a script that stands still is to end when it goes on
	static bool GetTraceAbort(void);
	static void SetTraceAbort(bool p_abort);

	// "the traceUntil": it hears of the next statement only when so many handlers wait again
	// (MCScriptContexts), which is how it steps over a call and out of a handler. 65535 if it
	// hears of the next one in any case
	static uint4 GetTraceUntil(void);
	static void SetTraceUntil(uint4 p_until);

	// "the breakpoints" and "the watchedVariables", as text
	static bool CopyBreakpoints(MCStringRef& r_text);
	static void SetBreakpoints(MCExecContext& ctxt, MCStringRef p_text);
	static bool CopyWatchedVariables(MCStringRef& r_text);
	static void SetWatchedVariables(MCExecContext& ctxt, MCStringRef p_text);

	// p_object is being deleted, and with its script the breakpoints in there
	static void ForgetObject(MCObject *p_object);

	// The window of the script that stands still, or nil. It gets no clicks and no keys until
	// the script goes on, and what is in it gets none of the engine's messages
	static Window GetWindow(void) { return s_window; }
	// This window is there no longer
	static void ForgetWindow(Window p_window);

	// The engine is to end. A script that stands still does not wait for the debugger any
	// longer, and ends
	static void LetGo(void);

	// The main loop says so each time that no handler runs any more. If a script has stood
	// still since the last time, the debugger hears that it is over (traceDone)
	static void NoneRuns(void);

private:
	static MCObjectProxy<MCStack>::Handle s_trace_stack;
	static bool s_trace_return;
	static Window s_window;

	friend Exec_stat MCB_message(MCExecContext &ctxt, MCNameRef message, MCParameter *p);
};

// While there is one of these, the debugger does not step: what a statement sets off by itself,
// such as the messages of a stack that it opens, just runs. (There can be a breakpoint in it all
// the same.) After that, the debugger is where it was.
class MCDebuggerPause
{
public:
	MCDebuggerPause(void)
		: m_was_stepping(MCDebugger::IsStepping())
	{
		MCDebugger::SetIsStepping(false);
	}

	~MCDebuggerPause(void)
	{
		if (!m_is_over)
			End();
	}

	void End(void)
	{
		MCDebugger::SetIsStepping(m_was_stepping);
		m_is_over = true;
	}

private:
	MCDebuggerPause(const MCDebuggerPause&) = delete;
	MCDebuggerPause& operator = (const MCDebuggerPause&) = delete;

	bool m_was_stepping;
	bool m_is_over = false;
};

////////////////////////////////////////////////////////////////////////////////

#endif
