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

#include "globals.h"
#include "currentstacks.h"
#include "debug.h"
#include "debuggerstate.h"
#include "handler.h"

#include "exec.h"

#include "stack.h"
#include "util.h"
#include "parentscript.h"
#include "oxterror.h"
#include "param.h"

#include "chunk.h"
#include "scriptpt.h"
#include "scriptcontexts.h"
#include "messagepath.h"
#include "osspec.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// "the traceDelay": how long the debugger is to wait from one statement to the next, in
// milliseconds. The engine only keeps it
static uint2 s_trace_delay;

// "the logMessage": the command that "log" stands for
static OXTNewAutoNameRef s_log_message;

void OXTDebuggingInitialize(void)
{
	s_trace_delay = 500;
	s_log_message.Reset(OXTNAME("log"));
}

void OXTDebuggingFinalize(void)
{
	s_log_message.Reset();
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingExecDebugDo(OXTExecContext& ctxt, OXTStringRef p_script, uinteger_t p_line, uinteger_t p_pos)
{
	OXTScriptContextsEntry t_entry(ctxt, p_line, p_pos);

	// (This handler itself, if the debugger looks at none)
	if (OXTScriptContexts::GetDebugged() == nil)
		OXTScriptContexts::SetDebugged(OXTScriptContexts::GetCount() - 1);

	OXTExecContext *t_ctxt_ptr;
	t_ctxt_ptr = OXTScriptContexts::GetDebugged();

    // Do not permit script to be executed in an inaccessible context
    if (t_ctxt_ptr->GetObject()->getstack()->iskeyed())
        t_ctxt_ptr->doscript(*t_ctxt_ptr, p_script, p_line, p_pos);
    else
        ctxt.LegacyThrow(EE_STACK_NOKEY);
    
    // AL-2014-03-21: [[ Bug 11940 ]] Ensure the debug context is not permanently in a state of error.
    t_ctxt_ptr -> IgnoreLastError();
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingExecBreakpoint(OXTExecContext& ctxt, uinteger_t p_line, uinteger_t p_pos)
{
    // Ignore breakpoints in inaccessible stacks
    if (ctxt.GetObject()->getstack()->iskeyed())
        OXTB_break(ctxt, p_line, p_pos);
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingGetTraceAbort(OXTExecContext& ctxtm, bool& r_value)
{
	r_value = OXTDebugger::GetTraceAbort();
}

void OXTDebuggingSetTraceAbort(OXTExecContext& ctxtm, bool p_value)
{
	OXTDebugger::SetTraceAbort(p_value);
}

void OXTDebuggingGetTraceDelay(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_trace_delay;
}

void OXTDebuggingSetTraceDelay(OXTExecContext& ctxt, uinteger_t p_value)
{
	s_trace_delay = p_value;
}

void OXTDebuggingGetTraceReturn(OXTExecContext& ctxtm, bool& r_value)
{
	r_value = OXTDebugger::GetTraceReturn();
}

void OXTDebuggingSetTraceReturn(OXTExecContext& ctxtm, bool p_value)
{
	OXTDebugger::SetTraceReturn(p_value);
}

void OXTDebuggingGetTraceStack(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTStack *t_stack = OXTDebugger::GetTraceStack();
	if (t_stack == nil)
	{
		r_value = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
		return;
	}

	OXTAutoValueRef t_value;
	if (t_stack -> names(P_NAME, &t_value))
		if (ctxt.ConvertToString(*t_value, r_value))
		return;

	ctxt . Throw();
}

void OXTDebuggingSetTraceStack(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (OXTStringGetLength(p_value) == 0)
	{
		OXTDebugger::SetTraceStack(nil);
		return;
	}

	OXTStack *sptr;
	sptr = OXTDefaultStackGet()->findstackname_string(p_value);
	
	if (sptr == nil)
	{
		ctxt . LegacyThrow(EE_PROPERTY_NODEFAULTSTACK);
		return;
	}

	OXTDebugger::SetTraceStack(sptr);
}

void OXTDebuggingGetTraceUntil(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTDebugger::GetTraceUntil();
}

void OXTDebuggingSetTraceUntil(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTDebugger::SetTraceUntil(p_value);
}

void OXTDebuggingGetMessageMessages(OXTExecContext& ctxtm, bool& r_value)
{
	r_value = OXTMessageWatcher::IsTold();
}

void OXTDebuggingSetMessageMessages(OXTExecContext& ctxtm, bool p_value)
{
	OXTMessageWatcher::SetIsTold(p_value);
}

////////////////////////////////////////////////////////////////////////////////

// The two lists of the debugger (debug.h), from a text that names each object as a script does

void OXTDebugger::SetBreakpoints(OXTExecContext& ctxt, OXTStringRef p_input)
{
	OXTDebuggerGetState().breakpoints.clear();
	s_breakpoint_count = 0;

	uindex_t t_return_offset = 0;
	uindex_t t_last_offset = 0;
	uindex_t t_input_length;

	t_input_length = OXTStringGetLength(p_input);
	
	bool t_found;
	t_found = true;
	
	bool t_success;
	t_success = true;

	while (t_found && t_success)
	{
		uindex_t t_length;
		OXTAutoStringRef t_break;
		t_found = OXTStringFirstIndexOfChar(p_input, '\n', t_last_offset, kOXTCompareExact, t_return_offset);

		if (!t_found) //last line
			t_length = t_input_length - t_last_offset;
		else
			t_length = t_return_offset - t_last_offset;

		t_success = OXTStringCopySubstring(p_input, OXTRangeMake(t_last_offset, t_length), &t_break);

		bool t_in_quotes;
		t_in_quotes = false;
		uindex_t t_offset;

		if (t_success)
		{
			for (t_offset = 0; t_offset < t_length; t_offset++)
			{
				if (!t_in_quotes && OXTStringGetCharAtIndex(*t_break, t_offset) == ',')
					break;

				if (OXTStringGetCharAtIndex(*t_break, t_offset) == '"')
					t_in_quotes = !t_in_quotes;
			}
		}

		if (t_success && t_offset < t_length)
		{
			OXTAutoStringRef t_head;
			OXTAutoStringRef t_tail;
			OXTObjectPtr t_object;		

			if (t_success)
				t_success = OXTStringDivideAtIndex(*t_break, t_offset, &t_head, &t_tail);

			OXTAutoStringRef t_line_string;
			OXTAutoStringRef t_info;

			if (t_success)
				t_success = OXTStringDivideAtChar(*t_tail, ',', kOXTCompareExact, &t_line_string, &t_info);
			
            // AL-2015-07-31: [[ Bug 15822 ]] Don't abort parsing if a given line is not correctly formatted
            bool t_valid_break;
            t_valid_break = t_success;
            
            if (t_valid_break)
                t_valid_break = OXTInterfaceTryToResolveObject(ctxt, *t_head, t_object);
            
			int32_t t_line;
            t_line = 0;
            
			if (t_valid_break)
                t_valid_break = OXTU_strtol(*t_line_string, t_line) && t_line > 0;
            
            if (t_valid_break)
			{
				OXTBreakpoint t_breakpoint;
				t_breakpoint.object = t_object.object;
				t_breakpoint.line = t_line;
				t_breakpoint.info.Reset(*t_info);
				OXTDebuggerGetState().breakpoints.push_back(t_breakpoint);
				s_breakpoint_count = (uindex_t)OXTDebuggerGetState().breakpoints.size();
			}
		}
		t_last_offset = t_return_offset + 1;
	}
}

void OXTDebugger::SetWatchedVariables(OXTExecContext& ctxt, OXTStringRef p_input)
{
	OXTDebuggerGetState().watched_variables.clear();
	s_watch_count = 0;

	uindex_t t_return_offset = 0;
	uindex_t t_last_offset = 0;
	uindex_t t_input_length;

	t_input_length = OXTStringGetLength(p_input);
	
	if (t_input_length == 0)
		return;
	
	bool t_found;
	t_found = true;

	bool t_success;
	t_success = true;

	while (t_found && t_success)
	{
		uindex_t t_length;
		OXTAutoStringRef t_watch;
		t_found = OXTStringFirstIndexOfChar(p_input, '\n', t_last_offset, kOXTCompareExact, t_return_offset);

		if (!t_found) //last line
			t_length = t_input_length - t_last_offset;
		else
			t_length = t_return_offset - t_last_offset;

		t_success = OXTStringCopySubstring(p_input, OXTRangeMake(t_last_offset, t_length), &t_watch);

		OXTAutoStringRef t_obj;
		OXTAutoStringRef t_obj_tail;

		if (t_success)
			t_success = OXTStringDivideAtChar(*t_watch, ',', kOXTCompareExact, &t_obj, &t_obj_tail);

        // SN-2014-09-18: [[ Bug 13453 ]] The input is object, handler, variable, condition
		OXTAutoStringRef t_hname;
		OXTAutoStringRef t_hname_tail;

		if (t_success)
			t_success = OXTStringDivideAtChar(*t_obj_tail, ',', kOXTCompareExact, &t_hname, &t_hname_tail);

		OXTAutoStringRef t_vname;
		OXTAutoStringRef t_express;

		if (t_success)
			t_success = OXTStringDivideAtChar(*t_hname_tail, ',', kOXTCompareExact, &t_vname, &t_express);

        OXTObjectPtr t_object;
		bool t_resolved_object;
		if (t_success)
			t_resolved_object = OXTInterfaceTryToResolveObject(ctxt, *t_obj, t_object);
        
        if (t_success)
        {
			// OK-2010-01-14: [[Bug 6506]] - Allow globals in watchedVariables
			//   If the object and handler are empty we assume its a global, otherwise
			//   do the previous behavior.

			if ((OXTStringIsEmpty(*t_obj) && OXTStringIsEmpty(*t_hname)) ||
				t_object . object != nil)
			{
				OXTWatchedVariable t_watched;
				if (t_resolved_object)
					t_watched.object = t_object.object;
				t_success = (OXTStringIsEmpty(*t_hname) || OXTNameCreate(*t_hname, &t_watched.handlername)) &&
						OXTNameCreate(*t_vname, &t_watched.varname);
				if (!t_success)
					break;
				t_watched.expression.Reset(*t_express);
				OXTDebuggerGetState().watched_variables.push_back(t_watched);
				s_watch_count = (uindex_t)OXTDebuggerGetState().watched_variables.size();
			}
		}
		t_last_offset = t_return_offset + 1;
	}

	if (!t_success)
		ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingGetBreakpoints(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (OXTDebugger::CopyBreakpoints(r_value))
		return;

	r_value = OXTValueRetain(kOXTEmptyString);
}

void OXTDebuggingSetBreakpoints(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTDebugger::SetBreakpoints(ctxt, p_value);
}

void OXTDebuggingGetDebugContext(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	// (After a debugDo it can be this handler, which is noted only while it waits)
	OXTScriptContextsEntry t_entry(ctxt);

	OXTExecContext *t_debugged = OXTScriptContexts::GetDebugged();
	if (t_debugged == nil)
	{
		r_value = OXTValueRetain(kOXTEmptyString);
		return;
	}

	bool t_success;
	t_success = true;

	OXTAutoListRef t_list;

	if (t_success)
		t_success = OXTListCreateMutable(',', &t_list);

	if (t_success)
	{
		OXTAutoValueRef t_context_id;
		t_success = t_debugged->GetObject()->names(P_LONG_ID, &t_context_id) &&
					OXTListAppend(*t_list, *t_context_id);
	}
	
    // Don't display the handler name if the stack script is not available
    if (t_debugged->GetObject()->getstack()->iskeyed())
    {
        // (A page of the server's has no handler)
        if (t_success && t_debugged->GetHandler() != nil)
            t_success = OXTListAppend(*t_list, t_debugged->GetHandler()->getname());

        if (t_success)
            t_success = OXTListAppendInteger(*t_list, t_debugged -> GetLine());
    }
    else
    {
        if (t_success)
            t_success = OXTListAppend(*t_list, OXTNAME("<protected>")) && OXTListAppendInteger(*t_list, 0);
    }
	
	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_value);
	
	if (t_success)
		return;
	
	ctxt . Throw();
}

void OXTDebuggingSetDebugContext(OXTExecContext& ctxt, OXTStringRef p_value)
{
	uindex_t t_length = OXTStringGetLength(p_value);
	uindex_t t_offset;

	if (OXTStringLastIndexOfChar(p_value, ',', t_length, kOXTStringOptionCompareExact, t_offset))
	{
		OXTAutoStringRef t_head;
		OXTAutoStringRef t_tail;
		int4 t_line;
		OXTObjectPtr t_object;		

		if (OXTStringDivideAtIndex(p_value, t_offset, &t_head, &t_tail) &&
			OXTInterfaceTryToResolveObject(ctxt, *t_head, t_object) &&
			OXTU_strtol(*t_tail, t_line))
		{
            // If this object isn't debuggable, fail
            if (!t_object.object->getstack()->iskeyed())
            {
                ctxt.LegacyThrow(EE_STACK_NOKEY);
                return;
            }
            
			for (uindex_t i = 0; i < OXTScriptContexts::GetCount(); i++)
			{
				OXTExecContext *t_context = OXTScriptContexts::Get(i);
				if (t_context -> GetObject() == t_object . object &&
					t_context -> GetLine() == t_line)
				{
					OXTScriptContexts::SetDebugged(i);
					break;
				}
			}
			return;
		}
	}
	else
	{
		int4 i;
		if (OXTU_strtol(p_value, i) && i >= 1 && uindex_t(i) <= OXTScriptContexts::GetCount())
			OXTScriptContexts::SetDebugged(i - 1);
		else
			OXTScriptContexts::SetNoneDebugged();
		return;
	}

	ctxt . Throw();
}

void OXTDebuggingGetExecutionContexts(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTScriptContextsEntry t_entry(ctxt);

	bool t_success;
	t_success = true;

	OXTAutoListRef t_context_list;
	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_context_list);

	if (t_success)
	{
		for (uindex_t i = 0; i < OXTScriptContexts::GetCount(); i++)
		{
			OXTExecContext *t_waiting = OXTScriptContexts::Get(i);
			OXTAutoListRef t_context;
			t_success = OXTListCreateMutable(',', &t_context);
			
            // Don't display context information when not available
            if (t_waiting->GetObject()->getstack()->iskeyed())
            {
                if (t_success)
                {
                    OXTAutoValueRef t_context_id;
                    t_success = t_waiting->GetObject()->names(P_LONG_ID, &t_context_id) &&
                                OXTListAppend(*t_context, *t_context_id);
                }
                
                // PM-2014-04-14: [[Bug 12125]] Do this check to avoid a crash in LC server
                if (t_success && t_waiting->GetHandler() != NULL)
                    t_success = OXTListAppend(*t_context, t_waiting->GetHandler()->getname());
                
                if (t_success)
                {
                    OXTAutoStringRef t_line;
                    t_success = OXTStringFormat(&t_line, "%d", t_waiting -> GetLine()) &&
                                OXTListAppend(*t_context, *t_line);
                }
                
                if (t_success && t_waiting -> GetParentScript() != NULL)
                {
                    OXTAutoValueRef t_parent;
                    t_success = t_waiting -> GetParentScriptObject() -> names(P_LONG_ID, &t_parent) &&
                                OXTListAppend(*t_context, *t_parent);
                }
            }
            else
            {
                if (t_success)
                {
                    OXTAutoValueRef t_context_id;
                    t_success = t_waiting->GetObject()->names(P_LONG_ID, &t_context_id)
                                && OXTListAppend(*t_context, *t_context_id)
                                && OXTListAppend(*t_context, OXTNAME("<protected>"))
                                && OXTListAppendInteger(*t_context, 0);
                }
 
            }

			if (t_success)
				t_success = OXTListAppend(*t_context_list, *t_context);
		}
	}
	
	if (t_success)
		t_success = OXTListCopyAsString(*t_context_list, r_value);

	if (!t_success)
		r_value = OXTValueRetain(kOXTEmptyString);

}

void OXTDebuggingGetWatchedVariables(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (OXTDebugger::CopyWatchedVariables(r_value))
		return;

	r_value = OXTValueRetain(kOXTEmptyString);
}

void OXTDebuggingSetWatchedVariables(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTDebugger::SetWatchedVariables(ctxt, p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingGetLogMessage(OXTExecContext& ctxt, OXTStringRef& r_value)
{
    r_value = OXTValueRetain(OXTNameGetString(*s_log_message));
}

void OXTDebuggingSetLogMessage(OXTExecContext& ctxt, OXTStringRef p_value)
{
    OXTNewAutoNameRef t_logmessage;
    if (!OXTNameCreate(p_value, &t_logmessage))
    {
        ctxt.Throw();
        return;
    }
    
    s_log_message.Reset(*t_logmessage);
}

OXTNameRef OXTDebuggingGetLogMessageName(void)
{
	return *s_log_message;
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingExecAssert(OXTExecContext& ctxt, int type, bool p_eval_success, bool p_result)
{
    switch(type)
	{
		case ASSERT_TYPE_NONE:
		case ASSERT_TYPE_TRUE:
			// If the expression threw an error, then just throw.
			if (!p_eval_success)
            {
                ctxt . Throw();
                return;
            }
			
			// If the expression is true, we are done.
			if (p_result)
				return;
            break;
            
		case ASSERT_TYPE_FALSE:
			// If the expression threw an error, then just throw.
			if (!p_eval_success)
            {
                ctxt . Throw();
                return;
            }
			
			// If the expression is not true, we are done. (this uses the same logic as if).
			if (!p_result)
				return;
            break;
            
		case ASSERT_TYPE_SUCCESS:
			if (p_eval_success)
				return;
			break;
            
		case ASSERT_TYPE_FAILURE:
			if (!p_eval_success)
				return;
			break;
			
		default:
			assert(false);
			break;
	}
	
	// Clear the execution error.
	OXTeerror -> clear();
	
	// Dispatch 'assertError <handler>, <line>, <pos>, <object>'
	OXTParameter t_handler, t_line, t_pos, t_object;
	if (ctxt . GetHandler() != NULL) {
		t_handler.setvalueref_argument(ctxt . GetHandler() -> getname());
	}
	t_handler.setnext(&t_line);
	t_line.setn_argument((real8)ctxt . GetLine());
	t_line.setnext(&t_pos);
	t_pos.setn_argument((real8)ctxt . GetPos());
	t_pos.setnext(&t_object);
    OXTAutoValueRef t_long_id;
	ctxt . GetObject() -> getvariantprop(ctxt, 0, P_LONG_ID, False, &t_long_id);
	t_object.setvalueref_argument(*t_long_id);
	
	ctxt . GetObject() -> message(OXTM_assert_error, &t_handler);
}

////////////////////////////////////////////////////////////////////////////////

void OXTDebuggingExecPutIntoMessage(OXTExecContext& ctxt, OXTStringRef p_value, int p_where)
{
	if (!OXTS_put(ctxt, p_where == PT_INTO ? kOXTSPutIntoMessage : (p_where == PT_BEFORE ? kOXTSPutBeforeMessage : kOXTSPutAfterMessage), p_value))
		ctxt . LegacyThrow(EE_PUT_CANTSETINTO);
}
