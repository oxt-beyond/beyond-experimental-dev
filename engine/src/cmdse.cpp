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
   Seth Morrow (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "dispatch.h"
#include "object.h"
#include "stack.h"
#include "card.h"
#include "aclip.h"
#include "vclip.h"
#include "player.h"
#include "group.h"
#include "scriptpt.h"

#include "handler.h"
#include "cmds.h"
#include "oxterror.h"
#include "chunk.h"
#include "param.h"
#include "util.h"
#include "date.h"
#include "printer.h"
#include "variable.h"
#include "securemode.h"
#include "osspec.h"
#include "image.h"
#include "font.h"
#include "hndlrlst.h"

#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"

#include "license.h"
#include "socket.h"

#include "exec.h"

OXTAccept::~OXTAccept()
{
	delete port;
	delete message;
}

Parse_stat OXTAccept::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_SECURE) == PS_NORMAL)
		secure = True;
	else if (sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_DATAGRAM) == PS_NORMAL)
		datagram = True;
	
	Parse_stat t_stat = PS_NORMAL;
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_CONNECTIONS);
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_ON);
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.skip_token(SP_ACCEPT, TT_UNDEFINED, AC_PORT);
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.parseexp(False, True, &port);
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED);
	
	if (PS_NORMAL == t_stat)
		t_stat = sp.parseexp(False, True, &message);
		
	if (PS_NORMAL != t_stat)
	{
		sp.adderror(PE_ACCEPT_BADEXP);
		return PS_ERROR;
	}
	
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL
	        && sp.skip_token(SP_SSL, TT_STATEMENT, SSL_VERIFICATION) != PS_NORMAL)
	{
		//make error
		sp.adderror(PE_OPEN_BADMESSAGE);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL
	        && sp.skip_token(SP_SSL, TT_STATEMENT, SSL_VERIFICATION) == PS_NORMAL)
		secureverify = False;
	return PS_NORMAL;
}

void OXTAccept::exec_ctxt(OXTExecContext &ctxt)
{
    
    uinteger_t t_port;
    if (!ctxt . EvalExprAsUInt(port, EE_ACCEPT_BADEXP, t_port))
        return;
	
	if (t_port > UINT16_MAX)
	{
		ctxt . LegacyThrow(EE_ACCEPT_BADEXP);
		return;
	}
	
    OXTNewAutoNameRef t_message;
    if (!ctxt . EvalExprAsNameRef(message, EE_ACCEPT_BADEXP, &t_message))
        return;
    
    if (datagram)
		OXTNetworkExecAcceptDatagramConnectionsOnPort(ctxt, uint16_t(t_port), *t_message);
	else if (secure)
		OXTNetworkExecAcceptSecureConnectionsOnPort(ctxt, uint16_t(t_port), *t_message, secureverify == True);
	else
		OXTNetworkExecAcceptConnectionsOnPort(ctxt, uint16_t(t_port), *t_message);
}

OXTBeep::~OXTBeep()
{
	delete times;
}

Parse_stat OXTBeep::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	OXTScriptPoint oldsp(sp);
	OXTErrorsLocked t_locked;
	if (sp.parseexp(False, True, &times) != PS_NORMAL)
	{
		sp = oldsp;
		delete times;
		times = NULL;
	}
	return PS_NORMAL;
}

void OXTBeep::exec_ctxt(OXTExecContext& ctxt)
{
	uinteger_t t_count;
	if (!ctxt . EvalOptionalExprAsUInt(times, 1, EE_BEEP_BADEXP, t_count))
		return;
	
	OXTInterfaceExecBeep(ctxt, t_count);
}

void OXTBreakPoint::exec_ctxt(OXTExecContext& ctxt)
{
    OXTDebuggingExecBreakpoint(ctxt, line, pos);
}

OXTCancel::~OXTCancel()
{
	delete m_id;
}

Parse_stat OXTCancel::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp . skip_token(SP_RESET, TT_UNDEFINED, RT_PRINTING) == PS_NORMAL)
	{
		m_id = NULL;
	}
	else if (sp.parseexp(False, True, &m_id) != PS_NORMAL)
	{
		sp.adderror(PE_CANCEL_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTCancel::exec_ctxt(OXTExecContext& ctxt)
{
    if (m_id == NULL)
		OXTPrintingExecCancelPrinting(ctxt);
	
	else
	{
        integer_t t_id;
        if (!ctxt . EvalExprAsInt(m_id, EE_CANCEL_IDNAN, t_id))
            return;
        OXTEngineExecCancelMessage(ctxt, t_id);
    }
}

OXTClickCmd::~OXTClickCmd()
{
	delete button;
	delete location;
}

Parse_stat OXTClickCmd::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);
	if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_BUTTON) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &button) != PS_NORMAL)
		{
			sp.adderror(PE_CLICK_BADBUTTONEXP);
			return PS_ERROR;
		}
	}
if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) != PS_NORMAL)
	{
		sp.adderror(PE_CLICK_NOAT);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &location) != PS_NORMAL)
	{
		sp.adderror(PE_CLICK_BADLOCATIONEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		return getmods(sp, mstate);
	return PS_NORMAL;
}

void OXTClickCmd::exec_ctxt(OXTExecContext& ctxt)
{
    uinteger_t t_which;
    if (!ctxt . EvalOptionalExprAsUInt(button, which, EE_CLICK_BADBUTTON, t_which))
        return;
    which = t_which;
    
    OXTPoint t_location;
    if (!ctxt . EvalExprAsPoint(location, EE_CLICK_BADLOCATION, t_location))
        return;
    
    OXTInterfaceExecClickCmd(ctxt, which, t_location, mstate);
}

OXTDrag::~OXTDrag()
{
	delete button;
	delete startloc;
	delete endloc;
}

Parse_stat OXTDrag::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);
	if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_BUTTON) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &button) != PS_NORMAL)
		{
			sp.adderror(PE_DRAG_BADBUTTONEXP);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_FROM, PT_FROM) != PS_NORMAL)
	{
		sp.adderror(PE_DRAG_NOFROM);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &startloc) != PS_NORMAL)
	{
		sp.adderror(PE_DRAG_BADSTARTLOCEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
	{
		sp.adderror(PE_DRAG_NOTO);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &endloc) != PS_NORMAL)
	{
		sp.adderror(PE_DRAG_BADENDLOCEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		return getmods(sp, mstate);
	return PS_NORMAL;
}

void OXTDrag::exec_ctxt(OXTExecContext& ctxt)
{
    uinteger_t t_which;
    if (!ctxt . EvalOptionalExprAsUInt(button, which, EE_DRAG_BADBUTTON, t_which))
        return;
    which = t_which;
    
    OXTPoint t_start;
    if (!ctxt . EvalExprAsPoint(startloc, EE_DRAG_BADSTARTLOC, t_start))
        return;
    
    OXTPoint t_end;
    if (!ctxt . EvalExprAsPoint(endloc, EE_DRAG_BADENDLOC, t_end))
        return;
    
    OXTInterfaceExecDrag(ctxt, which, t_start, t_end, mstate);
}

OXTFocus::~OXTFocus()
{
	delete object;
}

Parse_stat OXTFocus::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	sp.skip_token(SP_FACTOR, TT_OF, PT_ON);

	// MW-2008-01-30: [[ Bug 5676 ]] Add "focus on nothing" to allow unfocusing
	//   all objects on a card.
	if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_NOTHING) == PS_NORMAL)
		object = NULL;
	else
	{
		object = new (nothrow) OXTChunk(False);
		if (object->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_FOCUS_BADOBJECT);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTFocus::exec_ctxt(OXTExecContext &ctxt)
{
	if (object == NULL)
		OXTInterfaceExecFocusOnNothing(ctxt);
	else
	{
		OXTObject *optr;
		uint4 parid;
        if (!object->getobj(ctxt, optr, parid, True) ||
            !OXTChunkTermIsControl(optr -> gettype()))
		{
            ctxt . LegacyThrow(EE_FOCUS_BADOBJECT);
            return;
		}
		OXTInterfaceExecFocusOn(ctxt, optr);
    }
}

OXTInsert::~OXTInsert()
{
	delete target;
}

Parse_stat OXTInsert::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_SCRIPT) != PS_NORMAL
	        || sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
	{
		sp.adderror(PE_INSERT_NOSCRIPT);
		return PS_ERROR;
	}
	target = new (nothrow) OXTChunk(False);
	if (target->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_INSERT_BADOBJECT);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_INTO) != PS_NORMAL)
	{
		sp.adderror(PE_INSERT_NOINTO);
		return PS_ERROR;
	}
	if (sp.next(type) != PS_NORMAL
	        || sp.lookup(SP_INSERT, te) != PS_NORMAL)
	{
		sp.adderror(PE_INSERT_NOPLACE);
		return PS_ERROR;
	}
	where = (Insert_point)te->which;
	return PS_NORMAL;
}

void OXTInsert::exec_ctxt(OXTExecContext &ctxt)
{
	OXTObject *optr;
	uint4 parid;
    if (!target->getobj(ctxt, optr, parid, True))
	{
        ctxt . LegacyThrow(EE_INSERT_BADTARGET);
        return;
    }

    OXTEngineExecInsertScriptOfObjectInto(ctxt, optr, where == IP_FRONT);
}

// MW-2008-11-05: [[ Dispatch Command ]] Implementation for the dispatch command.
OXTDispatchCmd::~OXTDispatchCmd(void)
{
	while(params != NULL)
	{
		OXTParameter *t_param;
		t_param = params;
		params = params -> getnext();
		delete t_param;
	}
	
	delete target;
	delete message;
}

// Syntax is:
//   dispatch [ command | function ] <message: Expression> [ with <parameters: ParamList> ]
//   dispatch [ command | function ] <message: Expression> [ to <target: Chunk> ] [ with <parameters: ParamList> ]
Parse_stat OXTDispatchCmd::parse(OXTScriptPoint& sp)
{
	initpoint(sp);

	// MW-2009-09-11: Added support for command/function specification
	if (sp . skip_token(SP_HANDLER, TT_HANDLER, HT_FUNCTION) == PS_NORMAL)
		is_function = true;
	else
		sp . skip_token(SP_HANDLER, TT_HANDLER, HT_MESSAGE);

	if (sp . parseexp(False, True, &message) != PS_NORMAL)
	{
		sp.adderror(PE_DISPATCH_BADMESSAGE);
		return PS_ERROR;
	}
	
	// MW-2008-12-04: Added 'to <target>' form to the syntax
	if (sp.skip_token(SP_FACTOR, TT_TO) == PS_NORMAL)
	{
		target = new (nothrow) OXTChunk(False);
		if (target -> parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_DISPATCH_BADTARGET);
			return PS_ERROR;
		}
	}
	
	if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		if (sp.is_eol() || getparams(sp, &params) != PS_NORMAL)
		{
			sp.adderror(PE_DISPATCH_BADPARAMS);
			return PS_ERROR;
		}
	}
    
    /* If there are any parameters then compute the number of containers needed
     * to execute the command. */
    if (params != nullptr)
    {
        container_count = params->count_containers();
    }
    
	return PS_NORMAL;
}

// This method follows along the same lines as OXTComref::exec
void OXTDispatchCmd::exec_ctxt(OXTExecContext &ctxt)
{
    OXTNewAutoNameRef t_message;
    if (!ctxt . EvalExprAsNameRef(message, EE_DISPATCH_BADMESSAGEEXP, &t_message))
        return;
	
	// Evaluate the target object (if we parsed a 'target' chunk).
	OXTObjectPtr t_target;
	OXTObjectPtr *t_target_ptr;
	if (target != nil)
	{
        if (!target->getobj(ctxt, t_target, True))
		{
            ctxt . LegacyThrow(EE_DISPATCH_BADTARGET);
            return;
		}
		t_target_ptr = &t_target;
	}
	else
		t_target_ptr = nil;
    
    /* Attempt to allocate the number of containers needed for the call. */
    OXTContainer *t_containers = OXTContainer::createarray(container_count);
    if (t_containers == nullptr)
    {
        ctxt.LegacyThrow(EE_NO_MEMORY);
        return;
    }
    
	/* If the argument list is successfully evaluated, then do the dispatch,
	 * unless a function in the list has deleted the target. */
	OXTObjectHandle t_there(t_target . object);
	if (OXTKeywordsExecSetupCommandOrFunction(ctxt,
                                             params,
                                             t_containers,
                                             line,
                                             pos,
                                             is_function))
    {
        if (!ctxt.HasError() && ctxt . EnsureObjectIsThere(t_there, EE_DISPATCH_BADTARGET))
        {
            ctxt.SetLineAndPos(line, pos);
            OXTEngineExecDispatch(ctxt,
                                 is_function ? HT_FUNCTION : HT_MESSAGE,
                                 *t_message,
                                 t_target_ptr,
                                 params);
        }
    }
    
    /* Clean up the evaluated argument list */
    OXTKeywordsExecTeardownCommandOrFunction(params);
    
    /* The arguments no longer refer to the containers, so release them. */
    OXTContainer::destroyarray(t_containers, container_count);
}

OXTLogCmd::~OXTLogCmd(void)
{
    while(params != NULL)
    {
        OXTParameter *t_param;
        t_param = params;
        params = params -> getnext();
        delete t_param;
    }
}

Parse_stat OXTLogCmd::parse(OXTScriptPoint& sp)
{
    initpoint(sp);
    
    if (getparams(sp, &params) != PS_NORMAL)
    {
        sp.adderror(PE_STATEMENT_BADPARAMS);
        return PS_ERROR;
    }
    
    /* If there are any parameters then compute the number of containers needed
     * to execute the command. */
    if (params != nullptr)
    {
        container_count = params->count_containers();
    }
    
    return PS_NORMAL;
}

// This method follows along the same lines as OXTComref::exec
void OXTLogCmd::exec_ctxt(OXTExecContext &ctxt)
{
    // no-op if logMessage is empty
    if (OXTNameIsEmpty(OXTDebuggingGetLogMessageName()))
    {
        return;
    }
    
    /* Attempt to allocate the number of containers needed for the call. */
    OXTContainer *t_containers = OXTContainer::createarray(container_count);
    if (t_containers == nullptr)
    {
        ctxt.LegacyThrow(EE_NO_MEMORY);
        return;
    }
    
    /* If the argument list is successfully evaluated, then do the dispatch. */
    if (OXTKeywordsExecSetupCommandOrFunction(ctxt,
                                             params,
                                             t_containers,
                                             line,
                                             pos,
                                             false))
    {
        if (!ctxt.HasError())
        {
            ctxt.SetLineAndPos(line, pos);
            OXTHandler * t_handler = nullptr;
            // (What it calls may set another one)
            OXTNewAutoNameRef t_message(OXTDebuggingGetLogMessageName());
            OXTKeywordsExecResolveCommandOrFunction(ctxt, *t_message, false, t_handler);
            OXTKeywordsExecCommandOrFunction(ctxt, t_handler, params, *t_message, line, pos, false, false);
        }
    }
    
    /* Clean up the evaluated argument list */
    OXTKeywordsExecTeardownCommandOrFunction(params);
    
    /* The arguments no longer refer to the containers, so release them. */
    OXTContainer::destroyarray(t_containers, container_count);
    
    OXTScriptResultFinishCommand(ctxt);
}


Parse_stat OXTMessage::parse(OXTScriptPoint &sp)
{
	initpoint(sp);

    OXTScriptPoint oldsp(sp);
    if (send && sp.skip_token(SP_FACTOR, TT_PROPERTY, P_SCRIPT) == PS_NORMAL)
    {
        OXTErrorsLocked t_locked;
        if (sp.parseexp(False, True, &(&message)) != PS_NORMAL)
        {
            sp = oldsp;
        }
        else
        {
            script = True;
        }
    }

    if (!script && sp.parseexp(False, True, &(&message)) != PS_NORMAL)
    {
        sp.adderror(PE_SEND_BADEXP);
        return PS_ERROR;
    }
    
	if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL
	        && sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
		return PS_NORMAL;
	if (sp.skip_token(SP_ASK, TT_UNDEFINED, AT_PROGRAM) == PS_NORMAL)
	{
		program = True;
		if (sp.parseexp(False, True, &(&in)) != PS_NORMAL)
		{
			sp.adderror(PE_SEND_BADTARGET);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL
		        && sp.skip_token(SP_COMMAND, TT_STATEMENT, S_REPLY) != PS_NORMAL)
			if (sp.parseexp(False, True, &(&eventtype)) != PS_NORMAL)
			{
				sp.adderror(PE_SEND_BADEVENTTYPE);
				return PS_ERROR;
			}
		if (sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
		{
			sp.skip_token(SP_COMMAND, TT_STATEMENT, S_REPLY);
			sp.skip_token(SP_MOVE, TT_UNDEFINED, MM_WAITING);
			reply = False;
		}
	}
	else
	{
		target = new (nothrow) OXTChunk(False);
		if (target->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_SEND_BADTARGET);
			return PS_ERROR;
		}

        // OXT-Beyond: (what "do" runs, and what is sent, has no end of the line behind its last
        // statement, often. That was an error here, as if something had come after the target)
        if (script)
            sp.skip_eol();
        
        return gettime(sp, &(&in), units);
	}
	return PS_NORMAL;
}

// OXT-Beyond: when a message is to be sent. (A function that says it can delete
//   the target.)
static OXT_NOT_DURING_CALLS bool OXTMessageEvalDelay(OXTExecContext& ctxt, OXTExpression *p_in, const OXTObjectPtr& p_target, double& r_delay)
{
    OXTObjectHandle t_there(p_target . object);
    return ctxt . EvalExprAsDouble(p_in, EE_SEND_BADINEXP, r_delay) &&
        ctxt . EnsureObjectIsThere(t_there, EE_SEND_BADTARGET);
}

void OXTMessage::exec_ctxt(OXTExecContext &ctxt)
{
		
	if (program)
	{
        OXTAutoStringRef t_message;
        if (!ctxt . EvalExprAsStringRef(*message, EE_SEND_BADEXP, &t_message))
            return;

        OXTAutoStringRef t_program;
        if (!ctxt . EvalExprAsStringRef(*in, EE_SEND_BADPROGRAMEXP, &t_program))
            return;

        OXTAutoStringRef t_event_type;
        if (!ctxt . EvalOptionalExprAsNullableStringRef(*eventtype, EE_SEND_BADEXP, &t_event_type))
            return;

		OXTScriptingExecSendToProgram(ctxt, *t_message, *t_program, *t_event_type, reply == True);
	}
	else
	{
        OXTAutoStringRef t_message;
        if (!ctxt . EvalExprAsStringRef(*message, EE_SEND_BADEXP, &t_message))
            return;
		
		OXTObjectPtr t_target;
		OXTObjectPtr *t_target_ptr;
		if (*target != nil)
		{
            if (!target -> getobj(ctxt, t_target, True))
			{
                ctxt . LegacyThrow(EE_SEND_BADTARGET);
                return;
			}
			t_target_ptr = &t_target;
		}
		else
			t_target_ptr = nil;

		if (*in != nil)
		{
            double t_delay;
            if (!OXTMessageEvalDelay(ctxt, *in, t_target, t_delay))
                return;

            OXTEngineExecSendInTime(ctxt, *t_message, t_target, t_delay, units);
		}
        else
        {
            ctxt . SetLineAndPos(line, pos);
            if (!script)
            {
                if (!send)
                    OXTEngineExecCall(ctxt, *t_message, t_target_ptr);
                else
                    OXTEngineExecSend(ctxt, *t_message, t_target_ptr);
            }
            else
            {
                OXTEngineExecSendScript(ctxt, *t_message, t_target_ptr);
            }
        }
    }
}

OXTMove::~OXTMove()
{
	delete object;
	delete startloc;
	delete endloc;
	delete durationexp;
	delete trash_path;
}

// OXT-Beyond: whether the statement at sp is "move file <path> to trash",
// or "folder" (or "directory") for "file". If so, trash_path is the path
// and sp is after "trash"; if not, sp is where it was and the statement is
// read as before. "move file <path> to ..." failed to compile before
// (PE_MOVE_NOTO, whatever the place), so no script that compiled reads
// differently; "move file to trash", with no path, still compiles as it
// did (and still stops when it runs, as "file" is no object). From
// HyperXTalk (Emily-Elizabeth Howard, commit 72be0fee, #538), without
// making "trash" a word of the language
static bool OXTMoveParseToTrash(OXTScriptPoint &sp, OXTExpression *&r_path)
{
	OXTScriptPoint t_start(sp);
	if (sp.skip_token(SP_THERE, TT_UNDEFINED, TM_FILE) != PS_NORMAL &&
		sp.skip_token(SP_THERE, TT_UNDEFINED, TM_DIRECTORY) != PS_NORMAL)
		return false;

	OXTExpression *t_path = nullptr;
	Symbol_type t_type;
	bool t_is_trash;
	{
		OXTErrorsLocked t_locked;
		t_is_trash = sp.parseexp(False, True, &t_path) == PS_NORMAL &&
			sp.skip_token(SP_FACTOR, TT_TO, PT_TO) == PS_NORMAL &&
			sp.next(t_type) == PS_NORMAL && t_type == ST_ID &&
			sp.token_is_cstring("trash");
	}

	if (!t_is_trash)
	{
		delete t_path;
		sp.restore(t_start);
		return false;
	}

	r_path = t_path;
	return true;
}

Parse_stat OXTMove::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (OXTMoveParseToTrash(sp, trash_path))
		return PS_NORMAL;
	object = new (nothrow) OXTChunk(False);
	if (object->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_MOVE_BADOBJECT);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_FROM, PT_FROM) == PS_NORMAL)
		if (sp.parseexp(False, True, &startloc) != PS_NORMAL)
		{
			sp.adderror(PE_MOVE_BADSTARTLOCEXP);
			return PS_ERROR;
		}
	if (sp.skip_token(SP_FACTOR, TT_TO, PT_TO) != PS_NORMAL)
	{
		if (sp.skip_token(SP_FACTOR, TT_TO, PT_RELATIVE) != PS_NORMAL)
		{
			sp.adderror(PE_MOVE_NOTO);
			return PS_ERROR;
		}
		relative = True;
	}
	if (sp.parseexp(False, True, &endloc) != PS_NORMAL)
	{
		sp.adderror(PE_MOVE_BADENDLOCEXP);
		return PS_ERROR;
	}
	if (gettime(sp, &durationexp, units) != PS_NORMAL)
		return PS_ERROR;
	if (sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT) == PS_NORMAL)
	{
		if (sp.skip_token(SP_MOVE, TT_UNDEFINED, MM_MESSAGES) == PS_NORMAL)
			messages = False;
		else
			if (sp.skip_token(SP_MOVE, TT_UNDEFINED, MM_WAITING) == PS_NORMAL)
				waiting = False;
			else
			{
				sp.adderror(PE_MOVE_BADWITHOUT);
				return PS_ERROR;
			}
	}
	return PS_NORMAL;
}

void OXTMove::exec_ctxt(OXTExecContext &ctxt)
{
	if (trash_path != NULL)
	{
		OXTAutoStringRef t_path;
		if (!ctxt . EvalExprAsStringRef(trash_path, EE_DELETE_BADFILEEXP, &t_path))
			return;
		OXTFilesExecMoveToTrash(ctxt, *t_path);
		return;
	}

	OXTObject *optr;
	uint4 parid;

    if (!object->getobj(ctxt, optr, parid, True))
	{
        ctxt . LegacyThrow(EE_MOVE_BADOBJECT);
        return;
	}

    OXTObjectHandle t_there(optr);
    real8 duration;
    if (!ctxt . EvalOptionalExprAsDouble(durationexp, 0.0, EE_MOVE_BADDURATION, duration))
        return;

	if (startloc != NULL)
    {
        OXTPoint t_to, t_from;

        if (!ctxt . EvalExprAsPoint(endloc, EE_MOVE_BADENDLOC, t_to))
            return;

        if (!ctxt . EvalExprAsPoint(startloc, EE_MOVE_BADSTARTLOC, t_from) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_MOVE_BADOBJECT))
            return;

		OXTInterfaceExecMoveObjectBetween(ctxt, optr, t_from, t_to, duration, units, waiting == True, messages == True);
	}
	else
	{	
		OXTAutoArray<OXTPoint> t_points;
		OXTAutoStringRef t_motion;
        if (!ctxt . EvalExprAsStringRef(endloc, EE_MOVE_BADENDLOC, &t_motion) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_MOVE_BADOBJECT))
            return;

		if (!OXTU_parsepoints(t_points.PtrRef(), t_points.SizeRef(), *t_motion))
		{
            ctxt . LegacyThrow(EE_MOVE_ENDNAP);
            return;
		}

		OXTInterfaceExecMoveObjectAlong(ctxt, optr, t_points.Ptr(), t_points.Size(), relative == True, duration, units, waiting == True, messages == True);		
   }
}

OXTMM::~OXTMM()
{
	delete clip;
	delete hcclip;
	delete stack;
	delete tempo;
	delete loc;
	delete options;
}

Parse_stat OXTMM::parse(OXTScriptPoint &sp)
{
	initpoint(sp);

	if (prepare && sp.skip_token(SP_FACTOR, TT_CHUNK, CT_IMAGE) == PS_NORMAL)
	{
		if (sp . skip_token(SP_THERE, TT_UNDEFINED, TM_FILE) == PS_NORMAL)
		{
			if (sp.parseexp(False, True, &clip) != PS_NORMAL)
			{
				sp.adderror(PE_PLAY_BADCLIP);
				return PS_ERROR;
			}
			image_file = True;
			return PS_NORMAL;
		}
		
		sp.backup();
		stack = new (nothrow) OXTChunk(False);
		if (stack->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_PLAY_BADSTACK);
			return PS_ERROR;
		}
	
		image = True;
		return PS_NORMAL;
	}
	
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_VIDEO) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &clip) != PS_NORMAL)
		{
			sp.adderror(PE_PLAY_BADCLIP);
			return PS_ERROR;
		}
		video = True;
		return PS_NORMAL;
	}
	
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_STEP) == PS_NORMAL)
	{
		if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_FORWARD) == PS_NORMAL)
			stepforward = True;
		if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_BACK) == PS_NORMAL)
			stepback = True;
		video = True;
	}
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_PAUSE) == PS_NORMAL)
		pause = True;
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_RESUME) == PS_NORMAL)
		resume = True;
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_STOP) == PS_NORMAL)
		stop = True;
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_AUDIO_CLIP) == PS_NORMAL)
		audio = True;
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_VIDEO_CLIP) == PS_NORMAL)
		video = True;
	// OXT-Beyond: HyperCard played the sound its first argument named, so
	//   "play card field "x" of card "y"" played the one that field of
	//   card "y" names. This engine takes a "card" or "background" after
	//   play for its own, a player's ("play card player "Movie""), and
	//   looks the field up without it: in a stack from HyperCard
	//   (HCAddressing), one of the background, so no such object where the
	//   field is the card's. Where a field or a button follows the word,
	//   the clip is read again from it, as that object (hcclip), which a
	//   HyperCard stack plays (exec_ctxt). The importer's rule T49 puts
	//   the card's own fields and buttons in parentheses in a script; this
	//   reaches the ones of another card it leaves as they are, and text
	//   run by "do" (Christmas Carols plays each carol with do fld "song")
	OXTScriptPoint t_object_sp(sp);
	t_object_sp . restore(sp);
	bool t_object = false;
	if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_BACKGROUND) == PS_NORMAL)
	{
		ptype = CT_BACKGROUND;
		t_object = true;
	}
	if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_CARD) == PS_NORMAL)
	{
		ptype = CT_CARD;
		t_object = true;
	}
	if (t_object)
	{
		if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_FIELD) == PS_NORMAL
		        || sp.skip_token(SP_FACTOR, TT_CHUNK, CT_BUTTON) == PS_NORMAL)
			sp.backup();
		else
			t_object = false;
	}
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_PLAYER) == PS_NORMAL)
		player = True;
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_ID) == PS_NORMAL)
		etype = CT_ID;
	if (stop && !video && !player)
	{
		audio = True;
		return PS_NORMAL;
	}
	if (!audio && !video && !player)
		audio = True;
	sp.skip_token(SP_FACTOR, TT_CHUNK, CT_URL);
	bool t_has_clip;
	{
		OXTErrorsLocked t_locked;
		t_has_clip = sp.parseexp(False, True, &clip) == PS_NORMAL;
	}
	if (!t_has_clip)
	{
		if (stepback || stepforward || stop)
			return PS_NORMAL;
		sp.adderror(PE_PLAY_BADCLIP);
		return PS_ERROR;
	}
	// OXT-Beyond: the clip as the object (above), kept only where it reads
	//   to where the clip does, so that the rest of the statement is read
	//   as it was; a sound's only, as HyperCard's play had no other
	if (t_object && !video && !player)
	{
		OXTScriptPoint t_clip_end(sp);
		t_clip_end . restore(sp);
		sp . restore(t_object_sp);
		{
			OXTErrorsLocked t_locked;
			if (sp.parseexp(False, True, &hcclip) != PS_NORMAL
			        || sp . getcurptr() != t_clip_end . getcurptr())
			{
				delete hcclip;
				hcclip = NULL;
			}
		}
		sp . restore(t_clip_end);
	}
	if (sp.skip_token(SP_FACTOR, TT_OF) == PS_NORMAL)
	{
		stack = new (nothrow) OXTChunk(False);
		if (stack->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_PLAY_BADSTACK);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_LOOPING) == PS_NORMAL)
		looping = True;
	if (video)
	{
		if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
		{
			if (sp.parseexp(False, True, &loc) != PS_NORMAL)
			{
				sp.adderror(PE_PLAY_BADLOC);
				return PS_ERROR;
			}
		}
		if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_OPTIONS) == PS_NORMAL)
		{
			if (sp.parseexp(False, True, &options) != PS_NORMAL)
			{
				sp.adderror(PE_PLAY_BADOPTIONS);
				return PS_ERROR;
			}
		}
	}
	else
	{
		if (sp.skip_token(SP_PLAY, TT_UNDEFINED, PP_TEMPO) == PS_NORMAL)
		{
			if (sp.parseexp(False, True, &tempo) != PS_NORMAL)
			{
				sp.adderror(PE_PLAY_BADTEMPO);
				return PS_ERROR;
			}
		}
		OXTScriptPoint notessp(sp);
		OXTErrorsLocked t_locked;
		if (sp.parseexp(False, True, &loc) != PS_NORMAL)
		{
			sp = notessp;
			delete loc;
			loc = NULL;
		}
	}
	return PS_NORMAL;
}

// Whether p_object has the custom property set "uHyperCard", which the
// HyperCard importer gives a stack built with a resource fork
// (OXTHcstak::storeinventory) and the instruments it synthesises
static bool OXTMMHasHyperCardSet(OXTObject *p_object)
{
	if (p_object == nil)
		return false;
	OXTExecContext ctxt(p_object, nil, nil);
	uindex_t t_count = 0;
	OXTStringRef *t_sets = nil;
	p_object -> GetCustomPropertySets(ctxt, t_count, t_sets);
	bool t_found = false;
	for (uindex_t i = 0; i < t_count; i++)
	{
		if (OXTStringIsEqualToCString(t_sets[i], "uHyperCard", kOXTCompareCaseless))
			t_found = true;
		OXTValueRelease(t_sets[i]);
	}
	OXTMemoryDeleteArray(t_sets);
	return t_found;
}

// A sound HyperCard's notes are played with: one in a stack imported
// with its resource fork, or an instrument the importer synthesised
static bool OXTMMIsHyperCardSound(OXTStack *p_stack, Chunk_term p_chunk_type, OXTStringRef p_clip)
{
	if (p_stack == nil)
		return false;
	if (OXTMMHasHyperCardSet(p_stack))
		return true;
	OXTObject *t_clip = p_stack -> getAV(p_chunk_type, p_clip, CT_AUDIO_CLIP);
	if (t_clip == nil)
	{
		OXTNewAutoNameRef t_name;
		if (OXTNameCreate(p_clip, &t_name))
			t_clip = p_stack -> getobjname(CT_AUDIO_CLIP, *t_name);
	}
	return t_clip != nil && OXTMMHasHyperCardSet(t_clip);
}

void OXTMM::exec_ctxt(OXTExecContext &ctxt)
{
	ctxt . SetTheResultToEmpty();
	
	if (prepare && image)
	{
		uint4 parid;
		OXTObject *t_object;
        if (!stack -> getobj(ctxt, t_object, parid, True) ||
			t_object -> gettype() != CT_IMAGE)
		{
            ctxt . LegacyThrow(EE_PLAY_BADCLIP);
            return;
		}
		
		OXTGraphicsExecPrepareImage(ctxt, static_cast<OXTImage *>(t_object));
	}
	else if (prepare && image_file)
    {
		OXTAutoStringRef t_filename;
        if (!ctxt . EvalExprAsStringRef(clip, EE_PLAY_BADCLIP, &t_filename))
            return;
		
		OXTGraphicsExecPrepareImageFile(ctxt, *t_filename);
	}
	else if (clip == NULL)
	{
		if (video)
		{
			if (stepforward)
				OXTMultimediaExecPlayLastVideoOperation(ctxt, PP_FORWARD);
			else if (stepback)
				OXTMultimediaExecPlayLastVideoOperation(ctxt, PP_BACK);
			else if (pause)
				OXTMultimediaExecPlayLastVideoOperation(ctxt, PP_PAUSE);
			else if (stop)
				OXTMultimediaExecPlayLastVideoOperation(ctxt, PP_STOP);
			else if (resume)
				OXTMultimediaExecPlayLastVideoOperation(ctxt, PP_RESUME);
			else
				OXTMultimediaExecPlayLastVideoOperation(ctxt, PP_UNDEFINED);
		}
		// AL-2014-09-12: [[ Bug 13428 ]] The only valid audio action without a clip is stop
		else if (audio)
		{
			OXTMultimediaExecStopPlaying(ctxt);
		}
		
		// PM-2015-09-23: [[ Bug 15994 ]] Calling 'play stop' on mobile should stop the currently played video
		if (stop)
		{
#ifdef _MOBILE
			OXTMultimediaExecPlayVideoOperation(ctxt, nil, etype, kOXTEmptyString, PP_STOP);
#endif
		}
	}
	else
	{
		OXTObject *optr = nil;
		if (stack != NULL)
		{
			uint4 parid;
            if (!stack->getobj(ctxt, optr, parid, True) ||
				optr -> gettype() != CT_STACK)
			{
                ctxt . LegacyThrow(EE_PLAY_BADCLIP);
                return;
			}
		}
		// OXT-Beyond: in a HyperCard stack, the sound the field or button
		//   names, with the "card" or "background" before it (OXTMM::parse)
		OXTExpression *t_clip = clip;
		if (hcclip != NULL && ctxt . IsHyperTalkCompatible())
			t_clip = hcclip;
		OXTAutoStringRef t_clip_name;
		OXTObjectHandle t_there(optr);
        if (!ctxt . EvalExprAsStringRef(t_clip, EE_PLAY_BADCLIP, &t_clip_name) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_PLAY_BADCLIP))
            return;

		if (player)
		{
			if (pause)
				OXTMultimediaExecPlayPlayerOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, ptype, PP_PAUSE);
			else if (stepforward)
				OXTMultimediaExecPlayPlayerOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, ptype, PP_FORWARD);	
			else if (stepback)
				OXTMultimediaExecPlayPlayerOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, ptype, PP_BACK);			
			else if (stop)
				OXTMultimediaExecPlayPlayerOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, ptype, PP_STOP);
			else if (resume)
				OXTMultimediaExecPlayPlayerOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, ptype, PP_RESUME);
			else
				OXTMultimediaExecPlayPlayerOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, ptype, PP_UNDEFINED);			
		}
		else if (video)
		{
			if (pause)
				OXTMultimediaExecPlayVideoOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, PP_PAUSE);
			else if (stepforward)
				OXTMultimediaExecPlayVideoOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, PP_FORWARD);	
			else if (stepback)
				OXTMultimediaExecPlayVideoOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, PP_BACK);			
			else if (stop)
				OXTMultimediaExecPlayVideoOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, PP_STOP);
			else if (resume)
				OXTMultimediaExecPlayVideoOperation(ctxt, (OXTStack *)optr, etype, *t_clip_name, PP_RESUME);
			else
			{
                OXTPoint t_loc;
                OXTPoint *t_loc_ptr = &t_loc;

                if (!ctxt . EvalOptionalExprAsPoint(loc, nil, EE_PLAY_BADLOC, t_loc_ptr))
                    return;

				OXTAutoStringRef t_options;
                if (!ctxt . EvalOptionalExprAsNullableStringRef(options, EE_PLAY_BADOPTIONS, &t_options) ||
                    !ctxt . EnsureObjectIsThere(t_there, EE_PLAY_BADCLIP))
                    return;

				if (!prepare)
					OXTMultimediaExecPlayVideoClip(ctxt, (OXTStack *)optr, etype, *t_clip_name, looping == True, t_loc_ptr, *t_options);
				else
					OXTMultimediaExecPrepareVideoClip(ctxt, (OXTStack *)optr, etype, *t_clip_name, looping == True, t_loc_ptr, *t_options);
			}
		}
		else
		{
			// OXT-Beyond: HyperCard's `play "sound" tempo t "notes"` plays
			// the notes with a sound from a HyperCard import. Elsewhere the
			// tempo and the notes are not evaluated, as before.
			OXTAutoStringRef t_notes;
			double t_tempo = 0.0;
			if (loc != NULL && OXTMMIsHyperCardSound(optr != nil ? (OXTStack *)optr : OXTDefaultStackGet(), etype, *t_clip_name))
			{
				if (!ctxt . EvalExprAsStringRef(loc, EE_PLAY_BADLOC, &t_notes))
					return;
				if (!ctxt . EvalOptionalExprAsDouble(tempo, 0.0, EE_PLAY_BADLOC, t_tempo) ||
					!ctxt . EnsureObjectIsThere(t_there, EE_PLAY_BADCLIP))
					return;
			}
			OXTMultimediaExecPlayAudioClip(ctxt, (OXTStack *)optr, etype, *t_clip_name, looping == True, *t_notes, t_tempo);
		}
    }
}

OXTReply::~OXTReply()
{
	delete message;
	delete keyword;
}

Parse_stat OXTReply::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_LOCK, TT_UNDEFINED, LC_ERRORS) == PS_NORMAL)
		error = True;
	if (sp.parseexp(False, True, &message) != PS_NORMAL)
	{
		sp.adderror(PE_REPLY_BADEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED);
		if (sp.parseexp(True, False, &keyword) != PS_NORMAL)
		{
			sp.adderror(PE_REPLY_BADKEYWORD);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTReply::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_message;
    if (!ctxt . EvalExprAsStringRef(message, EE_REPLY_BADMESSAGEEXP, &t_message))
        return;
    
    OXTAutoStringRef t_keyword;
    if (!error)
    {
        if (!ctxt . EvalOptionalExprAsNullableStringRef(keyword, EE_REPLY_BADKEYWORDEXP, &t_keyword))
            return;
	}
    
    if (!error)
		OXTScriptingExecReply(ctxt, *t_message, *t_keyword);
	else
		OXTScriptingExecReplyError(ctxt, *t_message);
}

OXTRequest::~OXTRequest()
{
	delete message;
	delete program;
}

Parse_stat OXTRequest::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_AE, TT_UNDEFINED, AE_AE) == PS_NORMAL)
	{
		Symbol_type type;
		const LT *te;
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_REQUEST_NOTYPE);
			return PS_ERROR;
		}
		if (sp.lookup(SP_AE, te) != PS_NORMAL)
		{
			sp.adderror(PE_REQUEST_NOTTYPE);
			return PS_ERROR;
		}
		ae = (Apple_event)te->which;
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		{
			sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED);
			if (sp.parseexp(False, True, &program) != PS_NORMAL)
			{
				sp.adderror(PE_REQUEST_BADEXP);
				return PS_ERROR;
			}
		}
	}
	else
	{
		if (sp.parseexp(False, True, &message) != PS_NORMAL)
		{
			sp.adderror(PE_REQUEST_BADEXP);
			return PS_ERROR;
		}
		sp.skip_token(SP_FACTOR, TT_FROM, PT_FROM);
		sp.skip_token(SP_FACTOR, TT_OF, PT_OF);
		sp.skip_token(SP_ASK, TT_UNDEFINED, AT_PROGRAM);
		if (sp.parseexp(False, True, &program) != PS_NORMAL)
		{
			sp.adderror(PE_REQUEST_BADPROGRAM);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTRequest::exec_ctxt(OXTExecContext& ctxt)
{
    if (ae != AE_UNDEFINED)
	{
		OXTAutoStringRef t_program;
        if (!ctxt . EvalOptionalExprAsNullableStringRef(program, EE_REQUEST_BADKEYWORDEXP, &t_program))
            return;
		OXTScriptingExecRequestAppleEvent(ctxt, ae, *t_program);
	}
    
    else
	{
		OXTAutoStringRef t_message;
        if (!ctxt . EvalExprAsStringRef(message, EE_REQUEST_BADMESSAGEEXP, &t_message))
            return;
        
		OXTAutoStringRef t_program;
        if (!ctxt . EvalExprAsStringRef(program, EE_REQUEST_BADPROGRAMEXP, &t_program))
            return;
        OXTScriptingExecRequestFromProgram(ctxt, *t_message, *t_program);
	}
}

OXTStart::~OXTStart()
{
	delete target;
	delete stack;
    delete font;
}

Parse_stat OXTStart::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (mode == SC_UNDEFINED)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_START_NOTYPE);
			return PS_ERROR;
		}
		if (sp.lookup(SP_START, te) != PS_NORMAL)
		{
			sp.adderror(PE_START_NOTTYPE);
			return PS_ERROR;
		}
		mode = (Start_constants)te->which;
	}
	if (mode == SC_USING)
	{        
		if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK) == PS_NORMAL
		        || sp.skip_token(SP_FACTOR, TT_CHUNK, CT_THIS) == PS_NORMAL)
		{
			sp.backup();
			target = new (nothrow) OXTChunk(False);
			if (target->parse(sp, False) != PS_NORMAL)
			{
				sp.adderror(PE_START_BADCHUNK);
				return PS_ERROR;
			}
		}
        // TD-2013-06-12: [[ DynamicFonts ]] Look for font
        else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_FONT) == PS_NORMAL)
        {
            if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_FILE) != PS_NORMAL)
            {
                sp.adderror(PE_START_BADCHUNK);
                return PS_ERROR;
            }
            
            if (sp . parseexp(False, True, &font) != PS_NORMAL)
            {
                sp.adderror(PE_START_BADCHUNK);
                return PS_ERROR;
            }
        
            is_globally = (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_GLOBALLY) == PS_NORMAL);
        }
		else
        {
			if (sp.parseexp(False, True, &stack) != PS_NORMAL)
			{
				sp.adderror(PE_START_BADCHUNK);
				return PS_ERROR;
			}
        }
	}
	else if (mode == SC_SESSION)
	{
		return PS_NORMAL;
	}
	else
	{
		if (mode == SC_PLAYER)
			sp.backup();
		target = new (nothrow) OXTChunk(False);
		if (target->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_START_BADCHUNK);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

bool OXTServerStartSession();
void OXTStart::exec_ctxt(OXTExecContext &ctxt)
{
	if (mode == SC_USING)
	{
        // TD-2013-06-12: [[ DynamicFonts ]] Look for font.
        if (font != NULL)
        {
            if (!OXTSecureModeCanAccessDisk())
            {
                ctxt . LegacyThrow(EE_DISK_NOPERM);
                return;
            }
            
            OXTAutoStringRef t_font;
            if (!ctxt . EvalExprAsStringRef(font, EE_FONT_BADFILEEXP, &t_font))
                return;

            OXTTextExecStartUsingFont(ctxt, *t_font, is_globally);
        }
		else if (target != NULL)
		{
			OXTObject *optr;
			uint4 parid;
            if (!target->getobj(ctxt, optr, parid, True)
			        || optr->gettype() != CT_STACK)
			{
                ctxt . LegacyThrow(EE_START_BADTARGET);
                return;
			}
			OXTEngineExecStartUsingStack(ctxt, (OXTStack *)optr);
		}
		else
        {
			OXTAutoStringRef t_name;
            if (!ctxt . EvalExprAsStringRef(stack, EE_START_BADTARGET, &t_name))
                return;

			OXTEngineExecStartUsingStackByName(ctxt, *t_name);
		}
	}
	else if (mode == SC_SESSION)
	{
#ifdef _SERVER
		OXTServerExecStartSession(ctxt);
#else
        ctxt . LegacyThrow(EE_SESSION_BADCONTEXT);
        return;
#endif
	}
	else
	{
		OXTObject *optr;
		uint4 parid;
        if (!target->getobj(ctxt, optr, parid, True))
		{
            ctxt . LegacyThrow(EE_START_BADTARGET);
            return;
		}
		if (optr->gettype() == CT_PLAYER)
		{
			OXTMultimediaExecStartPlayer(ctxt, (OXTPlayer *)optr);
		}
		else
		{
			if (optr->gettype() != CT_GROUP)
			{
                ctxt . LegacyThrow(EE_START_NOTABACKGROUND);
                return;
			}
			OXTInterfaceExecStartEditingGroup(ctxt, (OXTGroup *)optr);
		}
    }
}

OXTStop::~OXTStop()
{
	delete target;
	delete stack;
    delete font;
}

Parse_stat OXTStop::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_STOP_NOTYPE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_START, te) != PS_NORMAL)
	{
		sp.adderror(PE_STOP_NOTTYPE);
		return PS_ERROR;
	}
	mode = (Start_constants)te->which;
	if (mode == SC_RECORDING)
		return PS_NORMAL;
	if (mode == SC_SESSION)
		return PS_NORMAL;
	if (mode == SC_USING)
	{
		if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK) == PS_NORMAL
		        || sp.skip_token(SP_FACTOR, TT_CHUNK, CT_THIS) == PS_NORMAL)
		{
			sp.backup();
			target = new (nothrow) OXTChunk(False);
			if (target->parse(sp, False) != PS_NORMAL)
			{
				sp.adderror(PE_START_BADCHUNK);
				return PS_ERROR;
			}
		}
        // TD-2013-06-20: [[ DynamicFonts ]] Look for font
        else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_FONT) == PS_NORMAL)
        {
            if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_FILE) != PS_NORMAL)
            {
                sp.adderror(PE_START_BADCHUNK);
                return PS_ERROR;
            }
            
            if (sp . parseexp(False, True, &font) != PS_NORMAL)
            {
                sp.adderror(PE_START_BADCHUNK);
                return PS_ERROR;
            }
        }
		else
			if (sp.parseexp(False, True, &stack) != PS_NORMAL)
			{
				sp.adderror(PE_START_BADCHUNK);
				return PS_ERROR;
			}
	}
	else
	{
		if (mode == SC_PLAYER)
			sp.backup();
		target = new (nothrow) OXTChunk(False);
		OXTScriptPoint oldsp(sp);
		bool t_is_chunk;
		{
			OXTErrorsLocked t_locked;
			t_is_chunk = target->parse(sp, False) == PS_NORMAL;
		}
		if (!t_is_chunk)
		{
			if (mode == SC_EDITING)
			{
				delete target;
				target = NULL;
				sp = oldsp;
				return PS_NORMAL;
			}
			else
			{
				sp.adderror(PE_STOP_BADCHUNK);
				return PS_ERROR;
			}
		}
	}
	return PS_NORMAL;
}

bool OXTServerStopSession();

void OXTStop::exec_ctxt(OXTExecContext &ctxt)
{
	OXTObject *optr = NULL;
	uint4 parid;

	if (target != NULL)
        if (!target->getobj(ctxt, optr, parid, True)
            || (optr == NULL && mode != SC_EDITING))
		{
            ctxt . LegacyThrow(EE_STOP_BADTARGET);
            return;
		}

	switch (mode)
	{
	case SC_EDITING:
		if (optr != NULL)
		{
			if (optr->gettype() != CT_GROUP)
			{
                ctxt . LegacyThrow(EE_STOP_NOTABACKGROUND);
                return;
			}
			OXTInterfaceExecStopEditingGroup(ctxt, (OXTGroup *)optr);
		}
		else
			OXTInterfaceExecStopEditingDefaultStack(ctxt);
		break;
	case SC_MOVING:
		OXTInterfaceExecStopMovingObject(ctxt, optr);
		break;
	case SC_PLAYER:
	case SC_PLAYING:
		if (optr == NULL)
			OXTMultimediaExecStopPlaying(ctxt);
		else
			OXTMultimediaExecStopPlayingObject(ctxt, optr);
		break;
	case SC_RECORDING:
		OXTMultimediaExecStopRecording(ctxt);
		break;
    case SC_USING:
		{
            // TD-2013-06-12: [[ DynamicFonts ]] Look for font.
            if (font != NULL)
            {
                OXTAutoStringRef t_font;
                if (!ctxt . EvalExprAsStringRef(font, EE_FONT_BADFILEEXP, &t_font))
                    return;

                OXTTextExecStopUsingFont(ctxt, *t_font);
            }
            else if (target != NULL)
			{
				if (optr->gettype() != CT_STACK)
				{
                    ctxt . LegacyThrow(EE_STOP_BADTARGET);
                    return;
				}
				OXTEngineExecStopUsingStack(ctxt, (OXTStack *)optr);
			}
			else
            {
                OXTAutoStringRef t_name;
                if (!ctxt . EvalExprAsStringRef(stack, EE_STOP_BADTARGET, &t_name))
                    return;

				OXTEngineExecStopUsingStackByName(ctxt, *t_name);
			}
		}
		break;
	case SC_SESSION:
		{
#ifdef _SERVER
			OXTServerExecStopSession(ctxt);
#else
            ctxt . LegacyThrow(EE_SESSION_BADCONTEXT);
            return;
#endif
		}
	default:
		break;
    }
}

OXTType::~OXTType()
{
	delete message;
}

Parse_stat OXTType::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &message) != PS_NORMAL)
	{
		sp.adderror(PE_TYPE_BADEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		return getmods(sp, mstate);
	return PS_NORMAL;
}

void OXTType::exec_ctxt(OXTExecContext &ctxt)
{
    OXTAutoStringRef t_typing;
    if (!ctxt . EvalExprAsStringRef(message, EE_TYPE_BADSTRINGEXP, &t_typing))
        return;

    OXTInterfaceExecType(ctxt, *t_typing, mstate);
}
