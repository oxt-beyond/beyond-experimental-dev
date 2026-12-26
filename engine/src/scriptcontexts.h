/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef __MC_SCRIPT_CONTEXTS__
#define __MC_SCRIPT_CONTEXTS__

#include "exec-context.h"

// Which handlers are running, and whose script has called what runs now.
//
// Each run of a handler has a context (MCExecContext), which lives on the stack of the
// function that runs it. What is noted here are the contexts themselves, not copies: they
// are there for as long as they are noted.

////////////////////////////////////////////////////////////////////////////////

// The handlers that have called another one, or sent a message, and wait for it: the
// outermost first. "the executionContexts" shows them to a script, "do ... in caller"
// runs a text in the last but one, and the debugger, which steps over a call, knows from
// how many there are when it is back.
class MCScriptContexts
{
public:
	// No more than this are noted. What is called deeper runs all the same.
	enum { kMost = 100 };

	static uindex_t GetCount(void) { return s_count; }

	// From 0, the outermost one, to GetCount() - 1
	static MCExecContext *Get(uindex_t p_index) { return s_contexts[p_index]; }

	// The one that the debugger looks at ("the debugContext"): what it runs with debugDo
	// has that handler's variables. nil if it looks at none, or at one that has ended.
	static MCExecContext *GetDebugged(void);
	static void SetDebugged(uindex_t p_index);
	static void SetNoneDebugged(void);

private:
	friend class MCScriptContextsEntry;

	static MCExecContext *s_contexts[kMost];
	static uindex_t s_count;
	static uindex_t s_debugged;
};

// While there is one of these, the handler of ctxt is noted as the last one
class MCScriptContextsEntry
{
public:
	explicit MCScriptContextsEntry(MCExecContext& ctxt)
		: m_is_noted(MCScriptContexts::s_count < MCScriptContexts::kMost)
	{
		if (m_is_noted)
			MCScriptContexts::s_contexts[MCScriptContexts::s_count++] = &ctxt;
	}

	// ...which has come to this place in its script
	MCScriptContextsEntry(MCExecContext& ctxt, uint2 p_line, uint2 p_pos)
		: MCScriptContextsEntry(ctxt)
	{
		if (m_is_noted)
			ctxt.SetLineAndPos(p_line, p_pos);
	}

	~MCScriptContextsEntry(void)
	{
		if (m_is_noted)
			MCScriptContexts::s_count--;
	}

private:
	MCScriptContextsEntry(const MCScriptContextsEntry&);
	MCScriptContextsEntry& operator = (const MCScriptContextsEntry&);

	bool m_is_noted;
};

////////////////////////////////////////////////////////////////////////////////

// The script that has called what runs now: an external, a handler of an extension, or a
// function of the engine that is not told who asks. While there is one of these, it is the
// script of ctxt.
class MCScriptCaller
{
public:
	explicit MCScriptCaller(MCExecContext& ctxt)
		: m_previous(s_caller)
	{
		s_caller = &ctxt;
	}

	~MCScriptCaller(void)
	{
		s_caller = m_previous;
	}

	// nil if nobody has: in a widget that draws itself, for example
	static MCExecContext *Get(void) { return s_caller; }

	// Whether it is a script. (For a message that none has sent, its object stands in:
	// MCMessageCaller)
	static bool IsScript(void);

private:
	MCScriptCaller(const MCScriptCaller&);
	MCScriptCaller& operator = (const MCScriptCaller&);

	static MCExecContext *s_caller;
	MCExecContext *m_previous;
};

// For what a message has led to and that is no script: a handler of an extension or of an
// external. While there is one of these, that has a caller. It is the script that has called,
// or, if none has (a message of the engine's own, or "send ... in 5 seconds" when its time has
// come), the object that the message is for. (MCObject::message keeps that one for as long as
// the message is on its way.)
//
// (A script may be the caller although it only waits, and the message is someone else's: "send"
// does not change who has called. What goes wrong need not be that script's fault, then.)
class MCMessageCaller
{
public:
	explicit MCMessageCaller(MCObject *p_target);

	MCExecContext& GetContext(void) { return m_ctxt; }

private:
	MCMessageCaller(const MCMessageCaller&);
	MCMessageCaller& operator = (const MCMessageCaller&);

	// The object's, made only when no script has called
	MCAutoPointer<MCExecContext> m_target;
	MCExecContext& m_ctxt;
	MCScriptCaller m_caller;
};

// While there is one of these, what goes wrong with ctxt is no error of the script that has
// it: that one may only wait, or has a "try" that has seen to it
class MCExecStatOfOthers
{
public:
	explicit MCExecStatOfOthers(MCExecContext& ctxt)
		: m_ctxt(ctxt), m_stat(ctxt.GetExecStat())
	{
		m_ctxt.SetExecStat(ES_NORMAL);
	}

	~MCExecStatOfOthers(void)
	{
		m_ctxt.SetExecStat(m_stat);
	}

private:
	MCExecStatOfOthers(const MCExecStatOfOthers&);
	MCExecStatOfOthers& operator = (const MCExecStatOfOthers&);

	MCExecContext& m_ctxt;
	Exec_stat m_stat;
};

////////////////////////////////////////////////////////////////////////////////

#endif
