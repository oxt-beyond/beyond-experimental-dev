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
#include "param.h"
#include "oxterror.h"
#include "scriptcontexts.h"
#include "scriptdebugger.h"
#include "exec-keywords.h"
#include "keywords.h"
#include "nomemory.h"
#include "scriptcalls.h"
#include "scriptflow.h"
#include "scriptobject.h"
#include "exec-strings.h"
#include "util.h"
#include "actions.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTExitToTop::s_asked;
int OXTOpenTry::s_count;

////////////////////////////////////////////////////////////////////////////////

// What a call names is run by the rest of the engine (scriptcalls.h)
static const OXTScriptCallHost *s_call_host = nil;

void OXTScriptCallSetHost(const OXTScriptCallHost *p_host)
{
	s_call_host = p_host;
}

void OXTKeywordsExecResolveCommandOrFunction(OXTExecContext& ctxt, OXTNameRef p_name, bool is_function, OXTHandler*& r_handler)
{
	if (s_call_host == nil)
	{
		r_handler = nil;
		return;
	}
	s_call_host -> resolve(ctxt, p_name, is_function, r_handler);
}

void OXTKeywordsExecCommandOrFunction(OXTExecContext& ctxt, OXTHandler *handler, OXTParameter *params, OXTNameRef name, uint2 line, uint2 pos, bool global_handler, bool is_function)
{
	if (s_call_host == nil)
	{
		ctxt . LegacyThrow(is_function ? EE_FUNCTION_BADFUNCTION : EE_STATEMENT_BADCOMMAND, name);
		return;
	}
	s_call_host -> call(ctxt, handler, params, name, line, pos, global_handler, is_function);
}

////////////////////////////////////////////////////////////////////////////////

static Exec_stat OXTKeywordsExecuteStatements(OXTExecContext& ctxt, OXTStatement *p_statements, Exec_errors p_error)
{
    Exec_stat stat = ES_NORMAL;
    OXTStatement *tspr = p_statements;
    while (tspr != NULL)
    {
        if (OXTScriptDebugger::IsFollowing())
        {
            OXTB_trace(ctxt, tspr->getline(), tspr->getpos());
            if (OXTExitToTop::IsAsked())
                break;
        }
        ctxt . SetLineAndPos(tspr->getline(), tspr->getpos());
        
       // stat = tspr->exec(ctxt . GetEP());
        tspr->exec_ctxt(ctxt);
        stat = OXTNoMemoryAfterStatement(ctxt, ctxt . GetExecStat());
        ctxt . IgnoreLastError();
        
        OXTActionsRunAfterStatement();
        
        if (stat == ES_ERROR)
            stat = OXTB_retrystatement(ctxt, tspr, p_error);
        
        switch(stat)
        {
            case ES_NORMAL:
                if (OXTExitToTop::IsAsked())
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
                if (OXTExitToTop::IsAsked())
                    return ES_NORMAL;
                
                ctxt . LegacyThrow(p_error);
                return stat;
            default:
                return stat;
        }
    }
    return stat;
}

bool OXTKeywordsExecSetupCommandOrFunction(OXTExecContext& ctxt, OXTParameter *params, OXTContainer *containers, uint2 line, uint2 pos, bool is_function)
{
    OXTParameter *tptr = params;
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
            OXTExecValue t_value;
            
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

void OXTKeywordsExecTeardownCommandOrFunction(OXTParameter *params)
{
    // AL-2014-09-17: [[ Bug 13465 ]] Clear parameters after executing dispatch
    OXTParameter *tptr = params;
    while (tptr != NULL)
    {
        tptr -> clear_argument();
        tptr = tptr->getnext();
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTKeywordsExecSwitch(OXTExecContext& ctxt, OXTExpression *condition, const OXTSwitchCase *cases, uindex_t case_count, index_t default_case, OXTStatement *statements, uint2 line, uint2 pos)
{
    OXTAutoValueRef t_value;
    OXTAutoStringRef t_cond;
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
        t_cond = OXTValueRetain(kOXTTrueString);
    
	index_t match = default_case;
	for (uindex_t i = 0 ; i < case_count ; i++)
	{
        OXTAutoValueRef t_case;
        OXTAutoStringRef t_case_string;
        
        if (!ctxt . TryToEvaluateExpression(cases[i].value, line, pos, EE_SWITCH_BADCASE, &t_case))
            return;
        
        if (!ctxt . ConvertToString(*t_case, &t_case_string))
        {
            ctxt . LegacyThrow(EE_SWITCH_BADCASE);
            return;
        }
        
		if (OXTStringIsEqualTo(*t_cond, *t_case_string, ctxt . GetStringComparisonType()))
        {
            match = index_t(cases[i].offset);
            break;
        }
	}
    
	if (match >= 0)
	{
		OXTStatement *tspr = statements;
		while (match--)
			tspr = tspr->getnext();
        
        // SN-2014-08-06: [[ Bug 13122 ]] If we get an EXIT_SWITCH, it's all right
        Exec_stat t_stat;
        t_stat = OXTKeywordsExecuteStatements(ctxt, tspr, EE_SWITCH_BADSTATEMENT);
        if (t_stat == ES_EXIT_SWITCH)
            t_stat = ES_NORMAL;
        
        ctxt . SetExecStat(t_stat);
    }
}

void OXTKeywordsExecIf(OXTExecContext& ctxt, OXTExpression *condition, OXTStatement *thenstatements, OXTStatement *elsestatements, uint2 line, uint2 pos)
{
    bool then;
    if (!ctxt . TryToEvaluateExpressionAsNonStrictBool(condition, line, pos, EE_IF_BADCOND, then))
        return;
    
	OXTStatement *tspr;
	if (then)
		tspr = thenstatements;
	else
		tspr = elsestatements;
    
    ctxt . SetExecStat(OXTKeywordsExecuteStatements(ctxt, tspr, EE_IF_BADSTATEMENT));
}

// A loop without a statement in it: a signal that tells the engine to end is
// answered after a statement (OXTS_answerendsignalafterstatement), and it has none
static OXT_NOT_DURING_CALLS Exec_stat OXTKeywordsExecuteNoStatements(void)
{
    OXTActionsRunSome(kOXTActionsAnswerEndSignal);
    return ES_NORMAL;
}

void OXTKeywordsExecuteRepeatStatements(OXTExecContext& ctxt, OXTStatement *statements, uint2 line, uint2 pos, bool& r_done)
{
    Exec_stat stat = statements != nullptr ?
        OXTKeywordsExecuteStatements(ctxt, statements, EE_REPEAT_BADSTATEMENT) :
        OXTKeywordsExecuteNoStatements();

    r_done = false;
    if ((stat == ES_NORMAL && OXTExitToTop::IsAsked()) || (stat != ES_NEXT_REPEAT && stat != ES_NORMAL))
    {
        r_done = true;
        if (stat != ES_EXIT_REPEAT)
            ctxt . SetExecStat(stat);
        return;
    }
    if (OXTScriptsAreStoppedByUser())
    {
        r_done = true;
        ctxt . LegacyThrow(EE_REPEAT_ABORT);
        return;
    }
    if (OXTScriptDebugger::IsFollowing())
    {
        OXTB_trace(ctxt, line, pos);
        if (OXTExitToTop::IsAsked())
            r_done = true;
    }
}

void OXTKeywordsExecRepeatCount(OXTExecContext& ctxt, OXTStatement *statements, OXTExpression *endcond, uint2 line, uint2 pos)
{
    OXTAutoValueRef t_condition;
    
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
        if (OXTB_wantserror())
            OXTB_error(ctxt, line, pos, EE_REPEAT_BADFORCOND);
        return;
    }
    
    while(t_count > 0)
    {
        bool t_done;
        OXTKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, t_done);
        if (t_done)
            break;
        
        t_count -= 1;
    }
}

// OXT-Beyond: the keys and values of a numerical array in the order of their
// keys, and where the loop is in them (OXTKeywordsExecRepeatFor)
struct OXTKeywordsRepeatSequence
{
    OXTAutoArray<OXTNameRef> keys;
    OXTAutoArray<OXTValueRef> values;
    uindex_t position = 0;
};

void OXTKeywordsExecRepeatFor(OXTExecContext& ctxt, OXTStatement *statements, OXTExpression *endcond, OXTVarref *loopvar, File_unit each, uint2 line, uint2 pos)
{
    OXTAutoArrayRef t_array;
    OXTAutoStringRef t_string;
    OXTAutoDataRef t_data;
    OXTRange t_chunk_range;
    t_chunk_range = OXTRangeMake(0,0);
    uindex_t t_length = 0;
    OXTAutoValueRef t_condition;
	OXTNameRef t_key;
	OXTValueRef t_value;
	uintptr_t t_iterator;
    // SN2015-06-15: [[ Bug 15457 ]] The index can be a negative index.
    index_t t_sequenced_iterator;
    const byte_t *t_data_ptr;
    
    OXTAutoPointer<OXTTextChunkIterator> tci;
    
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
    OXTAutoPointer<OXTKeywordsRepeatSequence> t_sequence;

    if (each == FU_ELEMENT || each == FU_KEY)
    {
        if (!ctxt . ConvertToArray(*t_condition, &t_array))
            return;
        
        // SN-2015-06-15: [[ Bug 15457 ]] If this is a numerical array, do
        //  it in order - even if it does not start at 1
        // The keys of a numerical array go in order too, as its elements do
        //  (anomaly 16449).
        if (OXTArrayIsNumericSequence(*t_array, t_sequenced_iterator))
        {
            t_sequence_array = true;
            uindex_t t_count = OXTArrayGetCount(*t_array);
            if (t_count > 0)
                t_sequence = new (nothrow) OXTKeywordsRepeatSequence;
            if (t_sequence &&
                t_sequence -> keys . New(t_count) &&
                t_sequence -> values . New(t_count) &&
                OXTArrayListNumericSequence(*t_array, t_sequenced_iterator, t_sequence -> keys . Ptr(), t_sequence -> values . Ptr()))
            {
                t_key = t_sequence -> keys[0];
                t_value = t_sequence -> values[0];
            }
            else
            {
                t_sequence . Reset();
                if (!OXTArrayFetchValueAtIndex(*t_array, t_sequenced_iterator, t_value))
                    return;
                t_key = OXTNameLookupIndex(t_sequenced_iterator);
            }
        }
        else
        {
            t_iterator = 0;
            if (!OXTArrayIterate(*t_array, t_iterator, t_key, t_value))
                return;
        }
    }
    else if (each == FU_BYTE)
    {
        if (!ctxt . ConvertToData(*t_condition, &t_data))
            return;
        
        t_length = OXTDataGetLength(*t_data);
        t_data_ptr = OXTDataGetBytePtr(*t_data);
    }
    else
    {
        if (!ctxt . ConvertToString(*t_condition, &t_string))
            return;
        
        switch (each)
        {
            case FU_LINE:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_LINE);
                break;
            case FU_PARAGRAPH:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_PARAGRAPH);
                break;
            case FU_SENTENCE:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_SENTENCE);
                break;
            case FU_ITEM:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_ITEM);
                break;
            case FU_WORD:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_WORD);
                break;
            case FU_TRUEWORD:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_TRUEWORD);
                break;
            case FU_TOKEN:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_TOKEN);
                break;
            case FU_CODEPOINT:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_CODEPOINT);
                break;
            case FU_CODEUNIT:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_CODEUNIT);
                break;
            case FU_CHARACTER:
            default:
                tci = OXTStringsTextChunkIteratorCreate(ctxt, *t_string, CT_CHARACTER);
                break;
        } 
        
        if (!tci)
            return;
    }
    
    bool done;
    done = false;
    
    bool endnext;
    endnext = false;
    
    bool t_found;
    t_found = false;
    
    while (!done)
    {
        OXTAutoStringRef t_unit;
        OXTAutoDataRef t_byte;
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
                    if (OXTArrayFetchValueAtIndex(*t_array, ++t_sequenced_iterator, t_value))
                        t_key = OXTNameLookupIndex(t_sequenced_iterator);
                    else
                        endnext = true;
                }
                else
                {
                    if (!OXTArrayIterate(*t_array, t_iterator, t_key, t_value))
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
                    if (!OXTArrayFetchValueAtIndex(*t_array, ++t_sequenced_iterator, t_value))
                        endnext = true;
                }
                else
                {
                    if (!OXTArrayIterate(*t_array, t_iterator, t_key, t_value))
                        endnext = true;
                }
            }
            break;
            
            case FU_BYTE:
            {
                // SN-2014-04-14 [[ Bug 12184 ]] If we have no data at all, we don't want to start the loop
                if (t_length)
                {
                    OXTMust(OXTDataCreateWithBytes(t_data_ptr++, 1, &t_byte));
                    
                    endnext = (--t_length) == 0;
                }
                else
                    done = true;
            }
            break;
                
            default:
            {
                t_found = OXTStringsTextChunkIteratorNext(ctxt, *tci);
                endnext = tci -> IsExhausted();
                
                if (!t_found)
                {
                    t_unit = kOXTEmptyString;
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
            OXTKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
        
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

void OXTKeywordsExecRepeatWith(OXTExecContext& ctxt, OXTStatement *statements, OXTExpression *step, OXTExpression *startcond, OXTExpression *endcond, OXTVarref *loopvar, real8 stepval, uint2 line, uint2 pos, bool p_fast_counter)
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
    
    OXTExecValue t_loop_var;
    t_loop_var . type = kOXTExecValueTypeDouble;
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
        // whole local of the handler (p_fast_counter; variable.h,
        // OXTfastpaths). While it holds a number it is read directly, which is
        // what TryToEvaluateExpressionAsDouble gets from it, through the same
        // variable, with no conversion and nothing that can fail. Its next
        // value is then given to it directly, as TryToSetVariable gives it,
        // while no variable is watched: synchronize then has nothing to do,
        // so nothing can fail. The variable is fetched again on every pass,
        // because the body may call this handler again, which swaps the
        // variables of its calls in and out (OXTHandler::exec), or add a
        // local with do, which moves them. t_counter is left set only when
        // it was read as a number on this pass.
        OXTVariable *t_counter = nullptr;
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
            if (t_counter != nullptr && !OXTScriptDebugger::IsWatching() && t_counter -> isplain())
                t_counter -> replacedouble(ctxt, t_loop_var . double_value);
            else if (!ctxt . TryToSetVariable(loopvar, line, pos, EE_REPEAT_BADWITHVAR, t_loop_var))
                return;
            
            OXTKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
        }
        
        if (done)
            break;
    }
    
}

void OXTKeywordsExecRepeatForever(OXTExecContext& ctxt, OXTStatement *statements, uint2 line, uint2 pos)
{
    bool done;
    done = false;
    while (!done)
        OXTKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
}

void OXTKeywordsExecRepeatUntil(OXTExecContext& ctxt, OXTStatement *statements, OXTExpression *endcond, uint2 line, uint2 pos)
{
    bool done;
    done = false;
    
    while (!done)
    {
        if (!ctxt . TryToEvaluateExpressionAsNonStrictBool(endcond, line, pos, EE_REPEAT_BADUNTILCOND, done))
            return;
        if (!done)
            OXTKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
    }
}

void OXTKeywordsExecRepeatWhile(OXTExecContext& ctxt, OXTStatement *statements, OXTExpression *endcond, uint2 line, uint2 pos)
{
    bool done;
    done = false;
    
    while (!done)
    {
        OXTAutoValueRef t_value;
        bool not_done;
        if (!ctxt . TryToEvaluateExpressionAsNonStrictBool(endcond, line, pos, EE_REPEAT_BADUNTILCOND, not_done))
            return;
        
        done = !not_done;
        
        if (not_done)
            OXTKeywordsExecuteRepeatStatements(ctxt, statements, line, pos, done);
    }
}

// An error from the catch part (or a pass there) waits here while the
// finally part runs: a try in the finally part, or in a handler it calls,
// would otherwise clear it or take it for its own. Restore puts it back,
// with the place where it happened.
struct OXTKeywordsTryPendingError
{
	OXTAutoStringRef m_error;
	Boolean m_thrown = False;
	uint2 m_line = 0;
	uint2 m_pos = 0;
	OXTObjectHandle m_owner;
	OXTObjectHandle m_object;

	OXT_NOT_DURING_CALLS void Hold(void)
	{
		m_error.Reset();
		OXTMust(OXTeerror -> copyasstringref(&m_error));
		m_thrown = OXTeerror -> isthrown();
		OXTeerror -> geterrorloc(m_line, m_pos);
		m_owner = OXTScriptObjectGetHandle(OXTeerror -> geterrorowner());
		m_object = OXTScriptObjectGetHandle(OXTErrorsGetObject());
		OXTeerror -> clear();
	}

	void Restore(void)
	{
		if (*m_error == nil)
			return;
		OXTeerror -> copystringref(*m_error, m_thrown);
		OXTeerror -> seterrorloc(m_line, m_pos);
		if (m_owner.IsValid())
			OXTeerror -> adderrorowner(m_owner);
		OXTErrorsSetObject(m_object);
	}
};

void OXTKeywordsExecTry(OXTExecContext& ctxt, OXTStatement *trystatements, OXTStatement *catchstatements, OXTStatement *finallystatements, OXTVarref *errorvar, uint2 line, uint2 pos)
{
	Try_state state = TS_TRY;
	OXTStatement *tspr = trystatements;
	Exec_stat stat;
	Exec_stat retcode = ES_NORMAL;
	OXTKeywordsTryPendingError t_pending_error;
	// QC 24321: inside a sort's key, what the capture holds when this try
	// starts (a failure a catch or finally around it has not handled yet)
	// (made only then: an ordinary try allocates nothing more than before)
	OXTAutoPointer<OXTError> t_capture_mark;
	t_capture_mark = OXTErrorKeyCapture::Mark();
	// Nothing has gone wrong here yet: what there is comes of a message that the
	// engine sent, whose error was written to the terminal (OXTObject::message)
	if (!OXTeerror->isclear())
		OXTeerror->clear();
	OXTOpenTry t_open;

	// A try part with no statements (all commented out, say) still runs the
	// finally part (Bug 19811).
	if (tspr == NULL)
	{
		tspr = finallystatements;
		state = TS_FINALLY;
	}
	while (tspr != NULL)
	{
		if (OXTScriptDebugger::IsFollowing())
		{
			OXTB_trace(ctxt, tspr->getline(), tspr->getpos());
			if (OXTExitToTop::IsAsked())
			{
				retcode = ES_NORMAL;
				break;
			}
		}
		ctxt . SetLineAndPos(tspr->getline(), tspr->getpos());
        
		//stat = tspr->exec(ctxt . GetEP());
        tspr->exec_ctxt(ctxt);
        stat = OXTNoMemoryAfterStatement(ctxt, ctxt . GetExecStat());
        ctxt . IgnoreLastError();
        
        OXTActionsRunAfterStatement();
        
        // The debugger stops on an error in the catch or finally part only when
        // no enclosing try will catch it, as for errors elsewhere.
        if (stat == ES_ERROR && state != TS_TRY)
            stat = OXTB_retrystatement(ctxt, tspr, EE_TRY_BADSTATEMENT, 1);
        
		switch(stat)
		{
            case ES_NORMAL:
                tspr = tspr->getnext();
                if (OXTExitToTop::IsAsked())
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
                    OXTeerror->clear();
                    
                    tspr = finallystatements;
                    state = TS_FINALLY;
                }
                break;
            case ES_ERROR:
                if (OXTExitToTop::IsAsked())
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
                        ctxt . SetExecStat(ES_ERROR);
                        return;
                    }
                    else
                    {
                        if (errorvar != NULL)
                        {
                            OXTAutoStringRef t_error;
                            OXTeerror -> copyasstringref(&t_error);
                            errorvar->set(ctxt, *t_error);
                        }
                        
                        // MW-2007-09-04: At this point we need to clear the execution error
                        //   stack so that errors inside the catch statements are reported
                        //   correctly.
                        OXTeerror->clear();
                        OXTperror->clear();
                        // QC 24321: an error caught here, inside a sort's
                        // key, is handled; the sort must not report it,
                        // but keeps what it held before this try began
                        if (t_capture_mark)
                            OXTErrorKeyCapture::Caught(*t_capture_mark);
                        
                        
                        tspr = catchstatements;
                        state = TS_CATCH;
                        
                        // MW-2007-07-03: [[ Bug 3029 ]] - If there is no catch clause
                        //   we end up skipping the finally as the loop terminates
                        //   before a state transition is made, thus we force it here.
                        if (catchstatements == NULL)
                        {
                            OXTeerror -> clear();
                            tspr = finallystatements;
                            state = TS_FINALLY;
                        }
                    }
                break;
            case ES_PASS:
                if (state == TS_CATCH)
                {
                    // (A catch has a variable, or the script doesn't compile)
                    OXTAssert(errorvar != NULL);
                    OXTAutoValueRef t_value;
                    OXTAutoStringRef t_string;
                    if ((errorvar->eval(ctxt, &t_value), !ctxt.HasError()) &&
                        ctxt . ConvertToString(*t_value, &t_string))
                    {
                        OXTeerror->copystringref(*t_string, False);
                    }
                    
                    OXTeerror->add(EE_TRY_BADSTATEMENT, line, pos);
                    t_pending_error . Hold();
                    stat = ES_ERROR;
                }
                [[fallthrough]];
            default:
                if (state == TS_FINALLY)
                {
                    // An exit, pass, return, exit repeat or next repeat in the
                    // finally part takes effect, in place of any the try or
                    // catch part made (Bug 11773).
                    OXTeerror->clear();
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
		OXTeerror->clear();
	// The error from the catch part is thrown now, unless the finally part
	// ended the handler or the loop another way.
	if (retcode == ES_ERROR)
		t_pending_error . Restore();
	ctxt . SetExecStat(retcode);
}

void OXTKeywordsExecExit(OXTExecContext& ctxt, Exec_stat stat)
{
    if (stat == ES_EXIT_ALL)
	{
		OXTExitToTop::SetAsked(true);
		ctxt . SetExecStat(ES_NORMAL);
        // SN-2014-09-17: [[ Bug 13430 ]] Missing return.
        return;
	}
	ctxt . SetExecStat(stat);
}

void OXTKeywordsExecBreak(OXTExecContext& ctxt)
{
    ctxt . SetExecStat(ES_EXIT_SWITCH);
}

void OXTKeywordsExecNext(OXTExecContext& ctxt)
{
    ctxt . SetExecStat(ES_NEXT_REPEAT);
}

void OXTKeywordsExecPassAll(OXTExecContext& ctxt)
{
	ctxt . SetExecStat(ES_PASS_ALL);
}

void OXTKeywordsExecPass(OXTExecContext& ctxt)
{
	ctxt . SetExecStat(ES_PASS);
}

void OXTKeywordsExecThrow(OXTExecContext& ctxt, OXTStringRef p_error)
{
	ctxt . UserThrow(p_error);
}

////////////////////////////////////////////////////////////////////////////////
