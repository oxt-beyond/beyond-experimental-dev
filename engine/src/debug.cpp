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
#include "oxtio.h"


#include "hndlrlst.h"
#include "handler.h"
#include "param.h"
#include "oxterror.h"
#include "object.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "util.h"
#include "saveprops.h"
#include "debug.h"
#include "debuggerstate.h"
#include "language-host.h"
#include "parentscript.h"
#include "chunk.h"
#include "scriptpt.h"
#include "dispatch.h"

#include "scriptflow.h"
#include "globals.h"
#include "scriptresult.h"
#include "scriptcontexts.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "startup.h"
#include "callstack.h"
#include "mode.h"
#include "exec.h"
#include "nomemory.h"
#include "system.h"

////////////////////////////////////////////////////////////////////////////////

void OXTDebugger::NoneRuns(void)
{
	if (!OXTDebuggerGetState().stopped_object)
		return;

	OXTDebuggerGetState().stopped_object->message(OXTM_trace_done);
	OXTDebuggerGetState().stopped_object = nil;
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

// What the script language tells the debugger (scriptdebugger.h)
class EngineDebugger : public OXTScriptDebuggerHost
{
public:
	void Trace(OXTExecContext &ctxt, uint2 line, uint2 pos) override;
	void Break(OXTExecContext &ctxt, uint2 line, uint2 pos) override;
	void VariableChanged(OXTExecContext &ctxt, OXTNameRef p_name, bool p_is_global, const OXTExecValue& p_value) override;
	bool Error(OXTExecContext &ctxt, uint2 line, uint2 pos, uint2 id) override;
	void SetMessageBox(OXTExecContext &ctxt, OXTStringRef p_string) override;
};

} // namespace

OXTScriptDebuggerHost *OXTEngineGetDebugger(void)
{
	static EngineDebugger s_debugger;
	return &s_debugger;
}

////////////////////////////////////////////////////////////////////////////////

#if defined(_SERVER)

#include "srvdebug.h"

void EngineDebugger::SetMessageBox(OXTExecContext& ctxt, OXTStringRef p_string)
{
	// At some point we will add the ability to manipulate/look at the 'message box' in a
	// remote debugging session.
}

void EngineDebugger::Trace(OXTExecContext &ctxt, uint2 line, uint2 pos)
{
	OXTServerDebugTrace(ctxt, line, pos);
}

void EngineDebugger::Break(OXTExecContext &ctxt, uint2 line, uint2 pos)
{
	OXTServerDebugBreak(ctxt, line, pos);
}

bool EngineDebugger::Error(OXTExecContext &ctxt, uint2 line, uint2 pos, uint2 id)
{
	OXTServerDebugError(ctxt, line, pos, id);
	
	// Increasing the error lock means that more OXTB_error invocations won't occur as
	// we step back up the (script) call stack.
	OXTErrorsLocked::StayLocked();

	return true;
}

static void OXTB_done(OXTExecContext &ctxt)
{
}

static void OXTB_setvalue(OXTExecContext &ctxt, const OXTExecValue& p_value, OXTNameRef name)
{
}

#else

void EngineDebugger::SetMessageBox(OXTExecContext &ctxt, OXTStringRef p_string)
{
    Exec_stat t_stat = ES_NOT_HANDLED;
    
    OXTObject *t_target = nil;
    if (ctxt.GetObject() != nil)
        t_target = ctxt.GetObject();
    else if (OXTDefaultStackGet() != nil)
        t_target = OXTDefaultStackGet();
    
    if (t_target != nil)
    {
		OXTMessagesUnlocked t_unlocked;

        OXTAutoStringRef t_handler;
        t_handler = OXTNameGetString(ctxt.GetHandler()->getname());
        OXTParameter t_handler_parameter;
        t_handler_parameter.setvalueref_argument(*t_handler);
        
        OXTAutoNumberRef t_line;
        OXTParameter t_line_parameter;
        if (OXTNumberCreateWithUnsignedInteger(ctxt.GetLine(), &t_line))
        {
            t_line_parameter.setvalueref_argument(*t_line);
            t_handler_parameter.setnext(&t_line_parameter);
        }
        
        // (a context without an object has no place that a script could be told)
        if (ctxt.GetObject() != nil)
        {
            OXTScriptContextsEntry t_entry(ctxt);
            t_stat = t_target -> message(OXTM_msgchanged, &t_handler_parameter, True, True, False);
        }
        else
            t_stat = t_target -> message(OXTM_msgchanged, &t_handler_parameter, True, True, False);
    }
    
    if (t_stat == ES_NOT_HANDLED || t_stat == ES_PASS)
    {
        if (!OXTStartupHasUI())
        {
            OXTAutoStringRefAsCString t_output;
            if (!t_output . Lock(p_string))
            {
                OXTNoMemoryTellScript();
                return;
            }
            OXTS_write(*t_output, sizeof(char), OXTCStringLength(*t_output), IO_stdout);
            uint4 length = OXTStringGetLength(p_string);
            if (length && OXTStringGetCharAtIndex(p_string, length - 1) != '\n')
                OXTS_write("\n", sizeof(char), 1, IO_stdout);
            return;
        }
        else
        {
            OXTsystem -> Debug(p_string);
        }
    }
    
}

// Sends the debugger a message about the script of ctxt. If it has a handler for it, the
// script stands still until the debugger lets it go.
Exec_stat OXTB_message(OXTExecContext &ctxt, OXTNameRef mess, OXTParameter *p)
{
	Exec_stat t_stat = ES_NOT_HANDLED;

	bool exitall = OXTExitToTop::IsAsked();
	OXTSaveprops sp;
	OXTU_saveprops(sp);
	OXTU_resetprops(True);

	OXTDebugger::SetIsStepping(false);
	if (OXTDebugger::GetTraceStack() != nil)
		OXTDebugger::s_window = OXTDebugger::GetTraceStack()->getw();
	else
		OXTDebugger::s_window = ctxt.GetObject()->getw();
	OXTScriptResultKeeper t_result;
	OXTDebugger::SetTraceReturn(false);
	OXTDebuggerGetState().trace_abort = false;

	// OK-2008-05-19 : Bug 3915. If the object is disabled, message() will not send messages to it
	// unless the "send" parameter is specified.

	// OK-2008-11-28: [[Bug 7491]] - It seems that using the "send" parameter causes problems with the MetaCard debugger
	// So instead of doing that, I've added a new optional parameter to OXTObject::send, called p_force, and used this instead.

	{
		// (the debugger can be asked for where the script it is to show is too deep)
		OXTNoRecursionLimit t_no_limit;
		t_stat = ctxt.GetObject() -> message(mess, p, True, False, True);
	}
	if (t_stat == ES_NORMAL)
	{
		while (!OXTDebugger::GetTraceReturn())
		{
			OXTU_resetprops(True);
			OXTscreen->wait(REFRESH_INTERVAL, True, True);
		}
		
		if (!OXTDebuggerGetState().stopped_object)
			OXTDebuggerGetState().stopped_object = ctxt.GetObject();

		if (OXTDebuggerGetState().trace_abort)
		{
			OXTDebuggerGetState().trace_abort = false;
			exitall = True;
		}
		else
			if (OXTDebugger::GetTraceStack() != nil)
				OXTDebugger::SetIsStepping(true);
	}
	OXTDebugger::s_window = nil;
	OXTU_restoreprops(sp);
	OXTExitToTop::SetAsked(exitall);

	return t_stat;
}

static Exec_stat OXTB_prepmessage(OXTExecContext &ctxt, OXTNameRef mess, uint2 line, uint2 pos, uint2 id, OXTStringRef p_info = kOXTEmptyString)
{
	Exec_stat t_stat = ES_NOT_HANDLED;

	OXTScriptContextsEntry t_entry(ctxt, line, pos);
	OXTParameter p1, p2, p3, p4;
	p1.setvalueref_argument(ctxt.GetHandler()->getname());
	p1.setnext(&p2);
	p2.setn_argument((real8)line);
	p2.setnext(&p3);
	p3.setn_argument((real8)pos);
	if (id != 0)
	{
		p3.setnext(&p4);
		OXTeerror->add(id, line, pos);

		OXTAutoValueRef t_val;
		ctxt.GetObject()->names(P_LONG_ID, &t_val);
		OXTeerror->add(EE_OBJECT_NAME, 0, 0, *t_val);

		OXTAutoStringRef t_error;
		OXTeerror -> copyasstringref(&t_error);
		p4.setvalueref_argument(*t_error);
	}
	else if (!OXTStringIsEmpty(p_info))
	{
		p3.setnext(&p4);
		p4.setvalueref_argument(p_info);
	}

	OXTDeletedObjectsFreezePool();
	t_stat = OXTB_message(ctxt, mess, &p1);
	OXTDeletedObjectsThawPool();

	if (id != 0)
		OXTeerror->clear();

	return t_stat;
}

void EngineDebugger::Trace(OXTExecContext &ctxt, uint2 line, uint2 pos)
{
    // MW-2015-03-03: [[ Bug 13110 ]] If this is an internal handler as a result of do
    //   then *don't* debug it.
    if (ctxt . GetHandler() -> getname() == OXTM_message)
        return;
	
	OXTDebuggerState& t_state = OXTDebuggerGetState();
    if (OXTDebugger::IsStepping() && (t_state.trace_until == MAXUINT2 || OXTScriptContexts::GetCount() == t_state.trace_until))
	{
		t_state.trace_until = MAXUINT2;
		OXTB_prepmessage(ctxt, OXTM_trace, line, pos, 0);
	}
	else
	{
		// MW-2009-01-28: [[ Inherited parentScripts ]]
		// If in parentScript context, we check against the parentScript's object
		// rather than the ep's object.
		// (The debugger can set other ones while the script stands still)
		for (size_t i = 0 ; i < t_state.breakpoints.size() ; i++)
			if (t_state.breakpoints[i].line == line)
			{
				bool t_is_parentscript;
				t_is_parentscript = ctxt . GetParentScript() != NULL;
				if (t_state.breakpoints[i].object == (t_is_parentscript ? ctxt.GetParentScriptObject() : ctxt.GetObject()))
                    OXTB_prepmessage(ctxt, OXTM_trace_break, line, pos, 0, *t_state.breakpoints[i].info);
			}
	}
}

void EngineDebugger::Break(OXTExecContext &ctxt, uint2 line, uint2 pos)
{
    // We hit a breakpoint - end all modal loops
    OXTscreen->breakModalLoops();
    
    OXTB_prepmessage(ctxt, OXTM_trace_break, line, pos, 0);
}

bool EngineDebugger::Error(OXTExecContext &ctxt, uint2 line, uint2 pos, uint2 id)
{
	// An unhandled error has been thrown - end all modal loops
	OXTscreen->breakModalLoops();

	// OK-2009-03-25: [[Bug 7517]] - The crash described in this bug report is probably caused by a stack overflow. This overflow is due to
	// errors being thrown in the IDE (or in this case GLX2) component of the debugger. This should prevent traceError from recursing.
	if (OXTDebuggerGetState().in_trace_error)
		return false;


	// OXTB_error should not be called again if 'traceError' was not handled
	bool t_handled;
	OXTDebuggerGetState().in_trace_error = true;
	t_handled = OXTB_prepmessage(ctxt, OXTM_trace_error, line, pos, id) == ES_NORMAL;
	OXTDebuggerGetState().in_trace_error = false;
	OXTErrorsLocked::StayLocked(); // suppress errors as stack unwinds

	return t_handled;
}

static void OXTB_done(OXTExecContext &ctxt)
{
	OXTB_message(ctxt, OXTM_trace_done, NULL);
}

static void OXTB_setvalue(OXTExecContext &ctxt, const OXTExecValue& p_value, OXTNameRef name)
{
	OXTScriptContextsEntry t_entry(ctxt);
    
	OXTParameter p1, p2, p3;
    OXTExecValue t_copy;
    p1.setn_argument(ctxt . GetLine());
	p1.setnext(&p2);
	p2.setvalueref_argument(name);
	p2.setnext(&p3);
    // (Without memory for it, the debugger shows what the variable had)
    if (!OXTExecTypeCopy(p_value, t_copy))
        return;
	p3.give_exec_argument(t_copy);
	OXTB_message(ctxt, OXTM_update_var, &p1);
}

#endif

////////////////////////////////////////////////////////////////////////////////

Exec_stat OXTDebugger::Run(OXTHandler *p_handler, OXTExecContext& ctxt, OXTParameter *p_parameters)
{
	// (The stack of the object that has the message, wherever its behavior is)
	bool t_was_stepping = s_is_stepping;
	if (s_trace_stack == ctxt.GetObject()->getstack())
		s_is_stepping = true;

	Exec_stat t_stat = p_handler->exec(ctxt, p_parameters);

	if (s_is_stepping && !t_was_stepping)
	{
		OXTB_done(ctxt);
		s_is_stepping = false;
	}
	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////

// Whether this is the variable p_name of the handler that ctxt runs
static bool OXTB_iswatched(const OXTWatchedVariable& p_watched, OXTExecContext& ctxt, OXTNameRef p_name, bool p_is_global)
{
	if (!OXTNameIsEqualToCaseless(p_name, *p_watched.varname))
		return false;

	if (!p_watched.object.IsBound())
		return p_is_global;

	// (it may have been deleted since)
	if (!p_watched.object.IsValid())
		return false;

	// The script is that of the object, or of its behavior
	if (!p_watched.object.IsBoundTo(ctxt.GetObject())
		&& !(ctxt.GetParentScript() != nil && p_watched.object.IsBoundTo(ctxt.GetParentScriptObject())))
		return false;

	return !p_watched.handlername.IsSet()
		|| (ctxt.GetHandler() != nil && ctxt.GetHandler()->hasname(*p_watched.handlername));
}

// Whether a condition is true in the handler that ctxt runs. It is not if there is something
// wrong with it: that is no error of the script, which goes on
static bool OXTB_conditionistrue(OXTExecContext& ctxt, OXTStringRef p_condition)
{
	OXTExecContext t_ctxt(ctxt);
	OXTScriptResultKeeper t_result;
	OXTObjectHandle t_error_object(OXTErrorsGetObject());
	OXTErrorsLocked t_locked;
	OXTOpenTry t_try;

	OXTAutoValueRef t_value;
	OXTAutoBooleanRef t_is_true;
	t_ctxt.eval(t_ctxt, p_condition, &t_value);
	bool t_success = !t_ctxt.HasError() && t_ctxt.ConvertToBoolean(*t_value, &t_is_true);

	OXTErrorsSetObject(t_error_object);
	return t_success && *t_is_true == kOXTTrue;
}

void EngineDebugger::VariableChanged(OXTExecContext &ctxt, OXTNameRef p_name, bool p_is_global, const OXTExecValue& p_value)
{
	// (The first that there is for it counts)
	for (const OXTWatchedVariable& t_watched : OXTDebuggerGetState().watched_variables)
	{
		if (!OXTB_iswatched(t_watched, ctxt, p_name, p_is_global))
			continue;

		// (What the condition calls, and the debugger, can watch other ones: t_watched may be
		// gone after this)
		OXTAutoStringRef t_condition;
		t_condition.Reset(*t_watched.expression);
		if (OXTStringIsEmpty(*t_condition) || OXTB_conditionistrue(ctxt, *t_condition))
			OXTB_setvalue(ctxt, p_value, p_name);
		return;
	}
}
