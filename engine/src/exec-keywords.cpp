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


#include "hndlrlst.h"
#include "handler.h"
#include "scriptpt.h"
#include "statemnt.h"
#include "object.h"
#include "chunk.h"
#include "param.h"
#include "mcerror.h"
#include "debug.h"
#include "util.h"
#include "parentscript.h"
#include "redraw.h"
#include "uidc.h"

#include "globals.h"

////////////////////////////////////////////////////////////////////////////////

static Exec_stat MCKeywordsExecuteStatements(MCExecContext& ctxt, MCStatement *p_statements, Exec_errors p_error)
{
    Exec_stat stat = ES_NORMAL;
    MCStatement *tspr = p_statements;
    while (tspr != NULL)
    {
        if (MCtrace || MCnbreakpoints)
        {
            MCB_trace(ctxt, tspr->getline(), tspr->getpos());
            if (MCexitall)
                break;
        }
        ctxt . SetLineAndPos(tspr->getline(), tspr->getpos());
        
       // stat = tspr->exec(ctxt . GetEP());
        tspr->exec_ctxt(ctxt);
        stat = ctxt . GetExecStat();
        ctxt . IgnoreLastError();
        
        MCActionsRunAfterStatement();
        
        switch(stat)
        {
            case ES_NORMAL:
                if (MCexitall)
                    return ES_NORMAL;
                tspr = tspr->getnext();
                break;
            case ES_NEXT_REPEAT:
                tspr = NULL;
                break;
            // SN-2014-08-06: [[ Bug 13122 ]] We want to know that we got an EXIT_SWITCH,
            //  since we might be inside an IF statement
            case ES_EXIT_REPEAT:
            case ES_EXIT_SWITCH:
                return stat;
            case ES_ERROR:
                if ((MCtrace || MCnbreakpoints) && !MCtrylock && !MClockerrors)
                    do
                    {
                        if (!MCB_error(ctxt, tspr->getline(), tspr->getpos(),
                                  p_error))
                            break;
                        ctxt . IgnoreLastError();
                        tspr->exec_ctxt(ctxt);
                    }
                while (MCtrace && (stat = ctxt . GetExecStat()) != ES_NORMAL);
                if (stat == ES_ERROR)
                {
                    if (MCexitall)  
                        return ES_NORMAL;
                    
                    ctxt . LegacyThrow(p_error);
                    return stat;
                }
                else
                    tspr = tspr->getnext();
                break;
            default:
                return stat;
        }
    }
    return stat;
}

void MCKeywordsExecResolveCommandOrFunction(MCExecContext& ctxt, MCNameRef p_name, bool is_function, MCHandler*& r_handler)
{
    // MW-2008-01-28: [[ Inherited parentScripts ]]
    // If we are in parentScript context, then the object we search for
    // private handlers in is the parentScript's object, rather than the
    // ep's.
    MCParentScriptUse *t_parentscript;
    t_parentscript = ctxt . GetParentScript();
    
    MCObject *t_object;
    if (t_parentscript == NULL)
        t_object = ctxt . GetObject();
    else
        t_object = t_parentscript -> GetParent() -> GetObject();
    
    // MW-2008-10-28: [[ ParentScripts ]] Private handlers are resolved
    //   relative to the object containing the handler we are executing.
    MCHandler *t_resolved_handler;
    t_resolved_handler = t_object -> findhandler(is_function ? HT_FUNCTION : HT_MESSAGE, p_name);
    if (t_resolved_handler == NULL ||
        !t_resolved_handler -> isprivate())
    {
        t_resolved_handler = nullptr;
    }
    r_handler = t_resolved_handler;
}

bool MCKeywordsExecSetupCommandOrFunction(MCExecContext& ctxt, MCParameter *params, MCContainer *containers, uint2 line, uint2 pos, bool is_function)
{
    MCParameter *tptr = params;
    uindex_t t_container_index = 0;
    while (tptr != NULL)
    {
        /* If the parameter evaluates as a container, then place the result
         * into the next available container slot and bump the index; otherwise
         * evaluate as an expression. */
        if (tptr -> evalcontainer(ctxt, containers[t_container_index]))
        {
            tptr -> set_argument_container(&containers[t_container_index]);
            t_container_index += 1;
        }
        else
        {
            MCExecValue t_value;
            
            if (!ctxt.TryToEvaluateParameter(tptr,
                                             line,
                                             pos, 
                                             is_function ? EE_FUNCTION_BADSOURCE : EE_STATEMENT_BADPARAM,
                                             t_value))
            {
                return false;
            }
            
            tptr -> clear_argument();
            tptr->give_exec_argument(t_value);
        }
        
        tptr = tptr->getnext();
    }
    
    return true;
}

void MCKeywordsExecTeardownCommandOrFunction(MCParameter *params)
{
    // AL-2014-09-17: [[ Bug 13465 ]] Clear parameters after executing dispatch
    MCParameter *tptr = params;
    while (tptr != NULL)
    {
        tptr -> clear_argument();
        tptr = tptr->getnext();
    }
}

// OXT-Beyond: the messages HyperCard sent that did nothing when they came
//   to the end of its message path, HyperCard itself: a script could call
//   one, or send it, whether or not a handler took it ("send mouseUp to bg
//   btn 3", "openCard" to run the card's openCard again, "send idle to me").
//   The messages whose end HyperCard acted on (tabKey, returnKey, arrowKey,
//   doMenu, help...) are not here
static bool MCKeywordsIsHyperCardMessage(MCNameRef p_name)
{
	static const char * const s_messages[] =
	{
		"closeBackground", "closeCard", "closeField", "closePalette",
		"closePicture", "closeStack", "deleteBackground", "deleteButton",
		"deleteCard", "deleteField", "deleteStack", "exitField", "idle",
		"mouseDown", "mouseEnter", "mouseLeave", "mouseStillDown", "mouseUp",
		"mouseWithin", "moveWindow", "newBackground", "newButton", "newCard",
		"newField", "newStack", "openBackground", "openCard", "openField",
		"openPalette", "openPicture", "openStack", "resume", "resumeStack",
		"sizeWindow", "startUp", "suspend", "suspendStack",
	};
	for (uindex_t i = 0; i < sizeof(s_messages) / sizeof(s_messages[0]); i++)
		if (MCStringIsEqualToCString(MCNameGetString(p_name), s_messages[i], kMCCompareCaseless))
			return true;
	return false;
}

void MCKeywordsExecCommandOrFunction(MCExecContext& ctxt, MCHandler *handler, MCParameter *params, MCNameRef name, uint2 line, uint2 pos, bool global_handler, bool is_function)
{
	if (MCscreen->abortkey())
	{
		ctxt . LegacyThrow(EE_HANDLER_ABORT);
		return;
	}
        
    if (is_function)
        MCexitall = False;

    Exec_stat stat;
    stat = ES_NOT_HANDLED;
    MCObject *p = ctxt . GetObject();
	MCExecContext *oldctxt = MCECptr;
	MCECptr = &ctxt;
	Boolean added = False;
	if (MCnexecutioncontexts < MAX_CONTEXTS)
	{
		ctxt . SetLineAndPos(line, pos);
		MCexecutioncontexts[MCnexecutioncontexts++] = &ctxt;
		added = True;
	}
    
    if (handler != nil)
	{
        // MW-2008-10-28: [[ ParentScripts ]] If we are in the context of a
        //   parent, then use a special method.
        if (ctxt . GetParentScript() == nil)
            stat = p -> exechandler(handler, params);
        else
            stat = p -> execparenthandler(handler, params, ctxt . GetParentScript());
        
        switch(stat)
        {
            case ES_ERROR:
            case ES_PASS:
                MCeerror->add(is_function ? EE_FUNCTION_BADFUNCTION : EE_STATEMENT_BADCOMMAND, line, pos, handler -> getname());
                if (!MCerrorptr)
                    MCerrorptr = p;
                stat = ES_ERROR;
                break;
                
            case ES_EXIT_HANDLER:
                stat = ES_NORMAL;
                break;
                
            default:
                break;
        }
	}
	else
	{
		stat = MCU_dofrontscripts(is_function ? HT_FUNCTION : HT_MESSAGE, name, params);
		Boolean olddynamic = MCdynamicpath;
		MCdynamicpath = MCdynamiccard.IsValid();
		if (stat == ES_PASS || stat == ES_NOT_HANDLED)
        {
            if (is_function)
            {
                // PASS STATE FIX
                Exec_stat oldstat = stat;
                stat = p->handle(HT_FUNCTION, name, params, p);
                if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
                    stat = ES_PASS;
                
                /* The following clause was pulled in from MCFuncref::eval_ctxt
                 * it is not quite clear why this code path is different from
                 * commands; however without the clause a test failure occurs
                 * in 'TestExtensionLibraryHandlerCallErrors'. */
                // MW-2007-08-09: [[ Bug 5705 ]] Throws inside private functions don't trigger an
                //   exception.
                if (!global_handler &&
                    stat != ES_NORMAL &&
                    stat != ES_PASS &&
                    stat != ES_EXIT_HANDLER)
                {
                    MCeerror->add(EE_FUNCTION_BADFUNCTION, line, pos, name);
                    stat = ES_ERROR;
                }
            }
            else
            {
                switch (stat = p->handle(HT_MESSAGE, name, params, p))
                {
                    case ES_ERROR:
                    case ES_NOT_FOUND:
                    case ES_NOT_HANDLED:
                    case ES_PASS:
                        // OXT-Beyond: in a stack whose hyperTalkCompatible
                        //   is true, one of HyperCard's own messages that no
                        //   handler takes, or that the last one passes, ends
                        //   there, as it did at the end of HyperCard's path,
                        //   where it stops the script otherwise. This is the
                        //   statement and, through domess, send. An error in
                        //   a handler that took it is still an error
                        if (stat != ES_ERROR && !global_handler &&
                                MCKeywordsIsHyperCardMessage(name) &&
                                ctxt . IsHyperTalkCompatible())
                        {
                            stat = ES_NORMAL;
                            break;
                        }
                        if (!global_handler)
                        {
                            MCeerror->add(EE_STATEMENT_BADCOMMAND, line, pos, name);
                            stat = ES_ERROR;
                        }
                        break;
                    case ES_EXIT_HANDLER:
                        stat = ES_NORMAL;
                        break;
                    default:
                        break;
                }
            }
            
            if (global_handler && (stat == ES_NOT_FOUND || stat == ES_NOT_HANDLED))
            {
                if (!MCRunGlobalHandler(name, params, stat))
                    stat = ES_NOT_HANDLED;
                
                // AL-2014-03-14: Currently no mobile handler's execution is halted when ES_ERROR
                //  is returned. Error info is returned via the result.
#ifdef _MOBILE
                if (stat != ES_NOT_HANDLED)
                    stat = ES_NORMAL;
#endif
            }
        }
		
		MCdynamicpath = olddynamic;
	}
	MCECptr = oldctxt;
	if (added)
		MCnexecutioncontexts--;
    
    if (stat != ES_NORMAL && stat != ES_PASS && stat != ES_EXIT_HANDLER)
        ctxt . SetExecStat(stat);
    else
        ctxt . SetExecStat(ES_NORMAL);
}

////////////////////////////////////////////////////////////////////////////////

void MCKeywordsExecSwitch(MCExecContext& ctxt, MCExpression *condition, MCExpression **cases, uindex_t case_count, int2 default_case, uint2 *case_offsets, MCStatement *statements, uint2 line, uint2 pos)
{
    MCAutoValueRef t_value;
    MCAutoStringRef t_cond;
	if (condition != NULL)
	{
        if (!ctxt . TryToEvaluateExpression(condition, line, pos, EE_SWITCH_BADCOND, &t_value))
            return;
        
        if (!ctxt . ConvertToString(*t_value, &t_cond))
        {
            ctxt . LegacyThrow(EE_SWITCH_BADCOND);
            return;
        }
	}
    else
        t_cond = MCValueRetain(kMCTrueString);
    
	int2 match = default_case;
	uint2 i;
	for (i = 0 ; i < case_count ; i++)
	{
        MCAutoValueRef t_case;
        MCAutoStringRef t_case_string;
        
        if (!ctxt . TryToEvaluateExpression(cases[i], line, pos, EE_SWITCH_BADCASE, &t_case))
            return;
        
        if (!ctxt . ConvertToString(*t_case, &t_case_string))
        {
            ctxt . LegacyThrow(EE_SWITCH_BADCASE);
            return;
        }
        
		if (MCStringIsEqualTo(*t_cond, *t_case_string, ctxt . GetStringComparisonType()))
        {
            match = case_offsets[i];
            break;
        }
	}
    
	if (match >= 0)
	{
		MCStatement *tspr = statements;
		while (match--)
			tspr = tspr->getnext();
        
        // SN-2014-08-06: [[ Bug 13122 ]] If we get an EXIT_SWITCH, it's all right
        Exec_stat t_stat;
        t_stat = MCKeywordsExecuteStatements(ctxt, tspr, EE_SWITCH_BADSTATEMENT);
        if (t_stat == ES_EXIT_SWITCH)
            t_stat = ES_NORMAL;
        
        ctxt . SetExecStat(t_stat);
    }
}

void MCKeywordsExecIf(MCExecContext& ctxt, MCExpression *condition, MCStatement *thenstatements, MCStatement *elsestatements, uint2 line, uint2 pos)
{
    bool then;
    if (!ctxt . TryToEvaluateExpressionAsNonStrictBool(condition, line, pos, EE_IF_BADCOND, then))
        return;
    
	MCStatement *tspr;
	if (then)
		tspr = thenstatements;
	else
		tspr = elsestatements;
    
    ctxt . SetExecStat(MCKeywordsExecuteStatements(ctxt, tspr, EE_IF_BADSTATEMENT));
}

void MCKeywordsExecuteRepeatStatements(MCExecContext& ctxt, MCStatement *statements, uint2 line, uint2 pos, bool& r_done)
{
    Exec_stat stat = MCKeywordsExecuteStatements(ctxt, statements, EE_REPEAT_BADSTATEMENT);

    r_done = false;
    if ((stat == ES_NORMAL && MCexitall) || (stat != ES_NEXT_REPEAT && stat != ES_NORMAL))
    {
        r_done = true;
        if (stat != ES_EXIT_REPEAT)
            ctxt . SetExecStat(stat);
        return;
    }
    if (MCscreen->abortkey())
    {
        r_done = true;
        ctxt . LegacyThrow(EE_REPEAT_ABORT);
        return;
    }
    if (MCtrace || MCnbreakpoints)
    {
        MCB_trace(ctxt, line, pos);
        if (MCexitall)
            r_done = true;
    }
}

void MCKeywordsExecRepeatCount(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, uint2 line, uint2 pos)
{
    MCAutoValueRef t_condition;
    
    if (!ctxt . TryToEvaluateExpression(endcond, line, pos, EE_REPEAT_BADFORCOND, &t_condition))
        return;
    
    // SN-2015-01-14: [[ Bug 14377 ]] Throw an error as it used to be done
    integer_t t_count;
    if (!ctxt . ConvertToInteger(*t_condition, t_count))
    {
        // OXT-Beyond: a count that is no number is no times at all. It was
        //   whatever was in memory there: no times too, or a loop without
        //   end, by what had run before and by the compiler that built the
        //   engine.
        if ((MCtrace || MCnbreakpoints) && !MCtrylock && !MClockerrors)
            MCB_error(ctxt, line, pos, EE_REPEAT_BADFORCOND);
        return;
    }
    
    while(t_count > 0)
    {
        bool t_done;
        MCKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, t_done);
        if (t_done)
            break;
        
        t_count -= 1;
    }
}

// OXT-Beyond: the keys and values of a numerical array in the order of their
// keys, and where the loop is in them (MCKeywordsExecRepeatFor)
struct MCKeywordsRepeatSequence
{
    MCAutoArray<MCNameRef> keys;
    MCAutoArray<MCValueRef> values;
    uindex_t position = 0;
};

void MCKeywordsExecRepeatFor(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, MCVarref *loopvar, File_unit each, uint2 line, uint2 pos)
{
    MCAutoArrayRef t_array;
    MCAutoStringRef t_string;
    MCAutoDataRef t_data;
    MCRange t_chunk_range;
    t_chunk_range = MCRangeMake(0,0);
    uindex_t t_length = 0;
    MCAutoValueRef t_condition;
	MCNameRef t_key;
	MCValueRef t_value;
	uintptr_t t_iterator;
    // SN2015-06-15: [[ Bug 15457 ]] The index can be a negative index.
    index_t t_sequenced_iterator;
    const byte_t *t_data_ptr;
    
    MCAutoPointer<MCTextChunkIterator> tci;
    
    if (!ctxt . TryToEvaluateExpression(endcond, line, pos, EE_REPEAT_BADFORCOND, &t_condition))
        return;
    
    bool t_sequence_array;
    t_sequence_array = false;
    
    // OXT-Beyond: the keys and values of a numerical array in the order of
    //  their keys, listed by one walk of the array, and where the loop is in
    //  them. Each one was looked up by its number, which made the number
    //  into a name twice and found the name in the array, and the loop took
    //  twice as long as one in the array's own order. The array is held
    //  until the loop ends (a script that changes the variable changes a
    //  copy), so what is listed stays as it is. Without the memory for the
    //  list, the loop looks each one up as before. The list is not in the
    //  loop's own variables: they are on the stack for as long as its
    //  statements run, and those can call a handler that loops again.
    MCAutoPointer<MCKeywordsRepeatSequence> t_sequence;

    if (each == FU_ELEMENT || each == FU_KEY)
    {
        if (!ctxt . ConvertToArray(*t_condition, &t_array))
            return;
        
        // SN-2015-06-15: [[ Bug 15457 ]] If this is a numerical array, do
        //  it in order - even if it does not start at 1
        // The keys of a numerical array go in order too, as its elements do
        //  (anomaly 16449).
        if (MCArrayIsNumericSequence(*t_array, t_sequenced_iterator))
        {
            t_sequence_array = true;
            uindex_t t_count = MCArrayGetCount(*t_array);
            if (t_count > 0)
                t_sequence = new (nothrow) MCKeywordsRepeatSequence;
            if (t_sequence &&
                t_sequence -> keys . New(t_count) &&
                t_sequence -> values . New(t_count) &&
                MCArrayListNumericSequence(*t_array, t_sequenced_iterator, t_sequence -> keys . Ptr(), t_sequence -> values . Ptr()))
            {
                t_key = t_sequence -> keys[0];
                t_value = t_sequence -> values[0];
            }
            else
            {
                t_sequence . Reset();
                if (!MCArrayFetchValueAtIndex(*t_array, t_sequenced_iterator, t_value))
                    return;
                t_key = MCNameLookupIndex(t_sequenced_iterator);
            }
        }
        else
        {
            t_iterator = 0;
            if (!MCArrayIterate(*t_array, t_iterator, t_key, t_value))
                return;
        }
    }
    else if (each == FU_BYTE)
    {
        if (!ctxt . ConvertToData(*t_condition, &t_data))
            return;
        
        t_length = MCDataGetLength(*t_data);
        t_data_ptr = MCDataGetBytePtr(*t_data);
    }
    else
    {
        if (!ctxt . ConvertToString(*t_condition, &t_string))
            return;
        
        switch (each)
        {
            case FU_LINE:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_LINE);
                break;
            case FU_PARAGRAPH:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_PARAGRAPH);
                break;
            case FU_SENTENCE:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_SENTENCE);
                break;
            case FU_ITEM:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_ITEM);
                break;
            case FU_WORD:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_WORD);
                break;
            case FU_TRUEWORD:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_TRUEWORD);
                break;
            case FU_TOKEN:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_TOKEN);
                break;
            case FU_CODEPOINT:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_CODEPOINT);
                break;
            case FU_CODEUNIT:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_CODEUNIT);
                break;
            case FU_CHARACTER:
            default:
                tci = MCStringsTextChunkIteratorCreate(ctxt, *t_string, CT_CHARACTER);
                break;
        } 
    }
    
    bool done;
    done = false;
    
    bool endnext;
    endnext = false;
    
    bool t_found;
    t_found = false;
    
    while (!done)
    {
        MCAutoStringRef t_unit;
        MCAutoDataRef t_byte;
        switch (each)
        {
            case FU_KEY:
            {
                loopvar -> set(ctxt, t_key);
                if (t_sequence)
                {
                    if (++t_sequence -> position < t_sequence -> keys . Size())
                    {
                        t_key = t_sequence -> keys[t_sequence -> position];
                        t_value = t_sequence -> values[t_sequence -> position];
                    }
                    else
                        endnext = true;
                }
                else if (t_sequence_array)
                {
                    if (MCArrayFetchValueAtIndex(*t_array, ++t_sequenced_iterator, t_value))
                        t_key = MCNameLookupIndex(t_sequenced_iterator);
                    else
                        endnext = true;
                }
                else
                {
                    if (!MCArrayIterate(*t_array, t_iterator, t_key, t_value))
                        endnext = true;
                }
            }
            break;
                
            case FU_ELEMENT:
            {
                loopvar -> set(ctxt, t_value);
                // SN-2015-06-15: [[ Bug 15457 ]] Sequenced, numeric arrays
                //  have their own iterator
                if (t_sequence)
                {
                    if (++t_sequence -> position < t_sequence -> values . Size())
                    {
                        t_key = t_sequence -> keys[t_sequence -> position];
                        t_value = t_sequence -> values[t_sequence -> position];
                    }
                    else
                        endnext = true;
                }
                else if (t_sequence_array)
                {
                    if (!MCArrayFetchValueAtIndex(*t_array, ++t_sequenced_iterator, t_value))
                        endnext = true;
                }
                else
                {
                    if (!MCArrayIterate(*t_array, t_iterator, t_key, t_value))
                        endnext = true;
                }
            }
            break;
            
            case FU_BYTE:
            {
                // SN-2014-04-14 [[ Bug 12184 ]] If we have no data at all, we don't want to start the loop
                if (t_length)
                {
                    MCDataCreateWithBytes(t_data_ptr++, 1, &t_byte);
                    
                    endnext = (--t_length) == 0;
                }
                else
                    done = true;
            }
            break;
                
            default:
            {
                t_found = MCStringsTextChunkIteratorNext(ctxt, *tci);
                endnext = tci -> IsExhausted();
                
                if (!t_found)
                {
                    t_unit = kMCEmptyString;
                    done = true;
                }
                else
                {
                    t_unit.Reset();
                    tci -> CopyString(&t_unit);
                }
            }
            break;
        }
        // MW-2010-12-15: [[ Bug 9218 ]] Added KEY to the type of repeat that already
        //   copies the value.
        // MW-2011-02-08: [[ Bug ]] Make sure we don't use 't_unit' if the repeat type is 'key' or
        //   'element'.
        // Set the loop variable to whatever the value was in the last iteration.
        if (each == FU_BYTE)
        {
            // SN-2014-04-14 [[ Bug 12184 ]] We don't need to set anything since we are not going in the loop
            if (!done)
                loopvar -> set(ctxt, *t_byte);
        }
        // When the text has no such chunk (it is empty, or it is the words of
        //  "   "), the loop variable is left as it was, as it is for keys,
        //  elements and bytes (anomaly 16454).
        else if (each != FU_ELEMENT && each != FU_KEY && t_found)
            loopvar -> set(ctxt, *t_unit);
        
        if (!done)
            MCKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
        
        if (endnext)
        {
            // Reset the loop variable to whatever the value was in the last iteration.
            if (loopvar != nil)
            {
                if (each == FU_BYTE)
                    loopvar -> set(ctxt, *t_byte);
                else if (each != FU_ELEMENT && each != FU_KEY && t_found)
                    loopvar -> set(ctxt, *t_unit);
            }
        }
        
        done = done || endnext;
    }
}

void MCKeywordsExecRepeatWith(MCExecContext& ctxt, MCStatement *statements, MCExpression *step, MCExpression *startcond, MCExpression *endcond, MCVarref *loopvar, real8 stepval, uint2 line, uint2 pos, bool p_fast_counter)
{
    real8 endn = 0.0;
    
    if (step != NULL)
    {
        if (!ctxt . TryToEvaluateExpressionAsDouble(step, line, pos, EE_REPEAT_BADWITHSTEP, stepval) || stepval == 0)
        {
            ctxt . LegacyThrow(EE_REPEAT_BADWITHSTEP);
            return;
        }
        
    }
    
    real8 t_loop;
    if (!ctxt . TryToEvaluateExpressionAsDouble(startcond, line, pos, EE_REPEAT_BADWITHSTART, t_loop))
    {
        ctxt . LegacyThrow(EE_REPEAT_BADWITHSTART);
        return;
    }
    
    t_loop -= stepval;
    
    MCExecValue t_loop_var;
    t_loop_var . type = kMCExecValueTypeDouble;
    t_loop_var . double_value = t_loop;
    if (!ctxt . TryToSetVariable(loopvar, line, pos, EE_REPEAT_BADWITHVAR, t_loop_var))
        return;
    
    if (!ctxt . TryToEvaluateExpressionAsDouble(endcond, line, pos, EE_REPEAT_BADWITHSTART, endn))
        return;
    
    bool done;
    done = false;
    
    while (!done)
    {
        // OXT-Beyond: the compile step's fast path for a counter that is a
        // whole local of the handler (p_fast_counter; globals.h,
        // MCfastpaths). While it holds a number it is read directly, which is
        // what TryToEvaluateExpressionAsDouble gets from it, through the same
        // variable, with no conversion and nothing that can fail. Its next
        // value is then given to it directly, as TryToSetVariable gives it,
        // while no variable is watched: synchronize then has nothing to do,
        // so nothing can fail. The variable is fetched again on every pass,
        // because the body may call this handler again, which swaps the
        // variables of its calls in and out (MCHandler::exec), or add a
        // local with do, which moves them. t_counter is left set only when
        // it was read as a number on this pass.
        MCVariable *t_counter = nullptr;
        real8 t_cur_value;
        if (p_fast_counter)
        {
            t_counter = loopvar -> gethandler() -> getvar(loopvar -> getindex(), False);
            if (!t_counter -> fetchdouble(t_cur_value))
                t_counter = nullptr;
        }
        
        if (t_counter == nullptr &&
                !ctxt . TryToEvaluateExpressionAsDouble(loopvar, line, pos, EE_REPEAT_BADWITHVAR, t_cur_value))
            return;
        
        if (stepval < 0)
        {
            if (t_cur_value <= endn)
                done = true;
        }
        else
            if (t_cur_value >= endn)
                done = true;
        
        if (!done)
        {
            t_loop_var . double_value = t_cur_value + stepval;
            if (t_counter != nullptr && MCnwatchedvars == 0 && t_counter -> isplain())
                t_counter -> replacedouble(ctxt, t_loop_var . double_value);
            else if (!ctxt . TryToSetVariable(loopvar, line, pos, EE_REPEAT_BADWITHVAR, t_loop_var))
                return;
            
            MCKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
        }
        
        if (done)
            break;
    }
    
}

void MCKeywordsExecRepeatForever(MCExecContext& ctxt, MCStatement *statements, uint2 line, uint2 pos)
{
    bool done;
    done = false;
    while (!done)
        MCKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
}

void MCKeywordsExecRepeatUntil(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, uint2 line, uint2 pos)
{
    bool done;
    done = false;
    
    while (!done)
    {
        if (!ctxt . TryToEvaluateExpressionAsNonStrictBool(endcond, line, pos, EE_REPEAT_BADUNTILCOND, done))
            return;
        if (!done)
            MCKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
    }
}

void MCKeywordsExecRepeatWhile(MCExecContext& ctxt, MCStatement *statements, MCExpression *endcond, uint2 line, uint2 pos)
{
    bool done;
    done = false;
    
    while (!done)
    {
        MCAutoValueRef t_value;
        bool not_done;
        if (!ctxt . TryToEvaluateExpressionAsNonStrictBool(endcond, line, pos, EE_REPEAT_BADUNTILCOND, not_done))
            return;
        
        done = !not_done;
        
        if (not_done)
            MCKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
    }
}

// An error from the catch part (or a pass there) waits here while the
// finally part runs: a try in the finally part, or in a handler it calls,
// would otherwise clear it or take it for its own. Restore puts it back,
// with the place where it happened.
struct MCKeywordsTryPendingError
{
	MCAutoStringRef m_error;
	Boolean m_thrown = False;
	uint2 m_line = 0;
	uint2 m_pos = 0;
	MCObjectHandle m_object;

	void Hold(void)
	{
		m_error.Reset();
		/* UNCHECKED */ MCeerror -> copyasstringref(&m_error);
		m_thrown = MCeerror -> isthrown();
		MCeerror -> geterrorloc(m_line, m_pos);
		m_object = MCerrorptr;
		MCeerror -> clear();
	}

	void Restore(void)
	{
		if (*m_error == nil)
			return;
		MCeerror -> copystringref(*m_error, m_thrown);
		MCeerror -> seterrorloc(m_line, m_pos);
		MCerrorptr = m_object;
	}
};

void MCKeywordsExecTry(MCExecContext& ctxt, MCStatement *trystatements, MCStatement *catchstatements, MCStatement *finallystatements, MCVarref *errorvar, uint2 line, uint2 pos)
{
	Try_state state = TS_TRY;
	MCStatement *tspr = trystatements;
	Exec_stat stat;
	Exec_stat retcode = ES_NORMAL;
	MCKeywordsTryPendingError t_pending_error;
	// QC 24321: inside a sort's key, what the capture holds when this try
	// starts (a failure a catch or finally around it has not handled yet)
	// (made only then: an ordinary try allocates nothing more than before)
	MCAutoPointer<MCError> t_capture_mark;
	t_capture_mark = MCErrorKeyCapture::Mark();
	MCtrylock++;

	// A try part with no statements (all commented out, say) still runs the
	// finally part (Bug 19811).
	if (tspr == NULL)
	{
		tspr = finallystatements;
		state = TS_FINALLY;
	}
	while (tspr != NULL)
	{
		if (MCtrace || MCnbreakpoints)
		{
			MCB_trace(ctxt, tspr->getline(), tspr->getpos());
			if (MCexitall)
			{
				retcode = ES_NORMAL;
				break;
			}
		}
		ctxt . SetLineAndPos(tspr->getline(), tspr->getpos());
        
		//stat = tspr->exec(ctxt . GetEP());
        tspr->exec_ctxt(ctxt);
        stat = ctxt . GetExecStat();
        ctxt . IgnoreLastError();
        
        MCActionsRunAfterStatement();
        
		switch(stat)
		{
            case ES_NORMAL:
                tspr = tspr->getnext();
                if (MCexitall)
                {
                    retcode = ES_NORMAL;
                    tspr = NULL;
                }
                
                if (tspr == NULL && state != TS_FINALLY)
                {
                    // Everything has executed normally but there may have been an
                    // error added on another event. The trylock needs refactoring to
                    // ensure a trylock on one event can't cause issues in another
                    // event.
                    MCeerror->clear();
                    
                    tspr = finallystatements;
                    state = TS_FINALLY;
                }
                break;
            case ES_ERROR:
                // The debugger stops on an error in the catch or finally
                // part only when no enclosing try will catch it, as for
                // errors elsewhere.
                if ((MCtrace || MCnbreakpoints) && state != TS_TRY &&
                    int(MCtrylock) == 1 && !MClockerrors)
                    do
                    {
                        if (MCB_error(ctxt, tspr->getline(), tspr->getpos(), EE_TRY_BADSTATEMENT))
                            break;
                        ctxt.IgnoreLastError();
                        tspr->exec_ctxt(ctxt);
                    }
				while(MCtrace && (stat = ctxt . GetExecStat()) != ES_NORMAL);
                
                if (stat == ES_ERROR)
                {
                    if (MCexitall)
                    {
                        retcode = ES_NORMAL;
                        tspr = NULL;
                    }
                    else
                        if (state == TS_CATCH && finallystatements != NULL)
                        {
                            // An error in the catch part still runs the
                            // finally part, and is then thrown (Bug 19812).
                            // This is what pass in the catch part does.
                            t_pending_error . Hold();
                            retcode = ES_ERROR;
                            tspr = finallystatements;
                            state = TS_FINALLY;
                        }
                        else if (state != TS_TRY)
                        {
                            // An error in the catch or finally part is
                            // thrown, not dropped (Bug 19812).
                            MCtrylock--;
                            ctxt . SetExecStat(ES_ERROR);
                            return;
                        }
                        else
                        {
                            if (errorvar != NULL)
                            {
                                MCAutoStringRef t_error;
                                MCeerror -> copyasstringref(&t_error);
                                errorvar->set(ctxt, *t_error);
                            }
                            
                            // MW-2007-09-04: At this point we need to clear the execution error
                            //   stack so that errors inside the catch statements are reported
                            //   correctly.
                            MCeerror->clear();
                            MCperror->clear();
                            // QC 24321: an error caught here, inside a sort's
                            // key, is handled; the sort must not report it,
                            // but keeps what it held before this try began
                            if (t_capture_mark)
                                MCErrorKeyCapture::Caught(*t_capture_mark);
                            
                            
                            tspr = catchstatements;
                            state = TS_CATCH;
                            
                            // MW-2007-07-03: [[ Bug 3029 ]] - If there is no catch clause
                            //   we end up skipping the finally as the loop terminates
                            //   before a state transition is made, thus we force it here.
                            if (catchstatements == NULL)
                            {
                                MCeerror -> clear();
                                tspr = finallystatements;
                                state = TS_FINALLY;
                            }
                        }
                }
                else
                    tspr = tspr->getnext();
                break;
            case ES_PASS:
                if (state == TS_CATCH)
                {
                    MCAutoValueRef t_value;
                    MCAutoStringRef t_string;
                    if ((errorvar->eval(ctxt, &t_value), !ctxt.HasError()) &&
                        ctxt . ConvertToString(*t_value, &t_string))
                    {
                        MCeerror->copystringref(*t_string, False);
                    }
                    
                    MCeerror->add(EE_TRY_BADSTATEMENT, line, pos);
                    t_pending_error . Hold();
                    stat = ES_ERROR;
                }
            default:
                if (state == TS_FINALLY)
                {
                    // An exit, pass, return, exit repeat or next repeat in the
                    // finally part takes effect, in place of any the try or
                    // catch part made (Bug 11773).
                    MCeerror->clear();
                    retcode = stat;
                    tspr = NULL;
                }
                else
                {
                    retcode = stat;
                    tspr = finallystatements;
                    state = TS_FINALLY;
                }
		}
	}
	if (state == TS_CATCH)
		MCeerror->clear();
	// The error from the catch part is thrown now, unless the finally part
	// ended the handler or the loop another way.
	if (retcode == ES_ERROR)
		t_pending_error . Restore();
	MCtrylock--;
	ctxt . SetExecStat(retcode);
}

void MCKeywordsExecExit(MCExecContext& ctxt, Exec_stat stat)
{
    if (stat == ES_EXIT_ALL)
	{
		MCexitall = True;
		ctxt . SetExecStat(ES_NORMAL);
        // SN-2014-09-17: [[ Bug 13430 ]] Missing return.
        return;
	}
	ctxt . SetExecStat(stat);
}

void MCKeywordsExecBreak(MCExecContext& ctxt)
{
    ctxt . SetExecStat(ES_EXIT_SWITCH);
}

void MCKeywordsExecNext(MCExecContext& ctxt)
{
    ctxt . SetExecStat(ES_NEXT_REPEAT);
}

void MCKeywordsExecPassAll(MCExecContext& ctxt)
{
	ctxt . SetExecStat(ES_PASS_ALL);
}

void MCKeywordsExecPass(MCExecContext& ctxt)
{
	ctxt . SetExecStat(ES_PASS);
}

void MCKeywordsExecThrow(MCExecContext& ctxt, MCStringRef p_error)
{
	ctxt . UserThrow(p_error);
}

////////////////////////////////////////////////////////////////////////////////
