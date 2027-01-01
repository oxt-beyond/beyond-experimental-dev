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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "scriptpt.h"

#include "cmds.h"
#include "handler.h"
#include "chunk.h"
#include "oxterror.h"
#include "osspec.h"
#include "exec.h"
#include "variable.h"

#include <float.h>

////////////////////////////////////////////////////////////////////////

OXTAdd::~OXTAdd()
{
	delete source;
	delete dest;
	// MW-2013-08-01: [[ Bug 10925 ]] Only delete the destvar varref if dest is NULL,
	//   otherwise its owned by dest.
	if (dest == NULL)
		delete destvar;
}

Parse_stat OXTAdd::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_ADD_BADEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO) == PS_ERROR)
	{
		sp.adderror(PE_ADD_NOTO);
		return PS_ERROR;
	}
	Symbol_type type;
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	if (sp.next(type) != PS_NORMAL || type != ST_ID || sp.findvar(sp.gettoken_nameref(), &destvar) != PS_NORMAL)
	{
		sp.backup();
		dest = new (nothrow) OXTChunk(True);
		if (dest->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_ADD_BADDEST);
			return PS_ERROR;
		}
	}
	else
		destvar->parsearray(sp);
	
	// MW-2013-08-01: [[ Bug 10925 ]] If the dest chunk is just a var, extract the varref.
	if (dest != NULL && dest -> isvarchunk())
		destvar = dest -> getrootvarref();

	// OXT-Beyond: the compile step (variable.h, OXTfastpaths): a destination
	// that is a whole local of the handler is read and given its result
	// directly while it holds a number (exec_ctxt).
	m_fast_dest = OXTfastpaths && destvar != NULL && destvar -> islocal();
	m_plain_dest = OXTfastpaths && dest != NULL && destvar == NULL && dest -> isplainplace();

	return PS_NORMAL;
}

// MW-2007-07-03: [[ Bug 5123 ]] - Strict array checking modification
//   Here the source can be an array or number so we use 'tona'.
void OXTAdd::exec_ctxt(OXTExecContext &ctxt)
{
    OXTExecValue t_src;
	
    if (!ctxt . EvaluateExpression(source, EE_ADD_BADSOURCE, t_src)
            || !ctxt . ConvertToNumberOrArray(t_src))
	{
		ctxt.LegacyThrow(EE_ADD_BADSOURCE);
        return;
    }
    // OXT-Beyond: the compile step's fast path (m_fast_dest; variable.h,
    // OXTfastpaths). A number added to a whole local of the handler that holds
    // a number: the same function as below works out the sum, and the
    // same variable is given it and synchronized, as below, without the
    // container, the copy, the conversion and the releases, which change
    // nothing when both are numbers already. An error (a number too large)
    // leaves the variable as it was, as below.
    if (m_fast_dest && t_src . type == kOXTExecValueTypeDouble)
    {
        OXTVariable *t_var = destvar -> gethandler() -> getvar(destvar -> getindex(), False);
        double t_dst_number;
        if (t_var -> fetchdouble(t_dst_number))
        {
            double t_result;
            OXTMathExecAddNumberToNumber(ctxt, t_src . double_value, t_dst_number, t_result);
            if (!ctxt . HasError())
                t_var -> replacedouble(ctxt, t_result);
            return;
        }
    }
	
	OXTExecValue t_dst;
    OXTContainer t_dst_container;
    OXTSamePlace t_same;
	if (destvar != nil)
	{
        if (!destvar->evalcontainer(ctxt, t_dst_container) ||
            !t_dst_container.eval_ctxt(ctxt, t_dst))
        {
            ctxt . LegacyThrow(EE_ADD_BADDEST);
            OXTExecTypeRelease(t_src);
            return;
        }
            
	}
	else
    {
        if ((!m_plain_dest && !t_same . Begin(ctxt, dest)) ||
            !ctxt . EvaluateExpression(dest, EE_ADD_BADDEST, t_dst))
        {
            OXTExecTypeRelease(t_src);
            return;
        }
    }

    if (!ctxt . ConvertToNumberOrArray(t_dst))
    {
        OXTExecTypeRelease(t_src);
        OXTExecTypeRelease(t_dst);
		ctxt.LegacyThrow(EE_ADD_BADDEST);
		return;
    }

	OXTExecValue t_result;
    t_result . type = t_dst . type;
    if (t_src . type == kOXTExecValueTypeArrayRef)
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecAddArrayToArray(ctxt, t_src . arrayref_value, t_dst . arrayref_value, t_result . arrayref_value);
		else
		{
            ctxt . LegacyThrow(EE_ADD_MISMATCH);
            return;
		}
	}
	else
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecAddNumberToArray(ctxt, t_src . double_value, t_dst . arrayref_value, t_result . arrayref_value);
		else
            OXTMathExecAddNumberToNumber(ctxt, t_src . double_value, t_dst . double_value, t_result . double_value);
	}
    
    OXTExecTypeRelease(t_src);
    OXTExecTypeRelease(t_dst);
	
	if (!ctxt . HasError())
	{
		if (destvar != nil)
		{
            if (!t_dst_container.give_value(ctxt, t_result))
                ctxt . Throw();
		}
		else
		{
			if (dest->set(ctxt, PT_INTO, t_result))
				return;
			ctxt . LegacyThrow(EE_ADD_CANTSET);
		}
	}
}

OXTDivide::~OXTDivide()
{
	delete source;
	delete dest;
	// MW-2013-08-01: [[ Bug 10925 ]] Only delete the destvar varref if dest is NULL,
	//   otherwise its owned by dest.
	if (dest == NULL)
		delete destvar;
}

Parse_stat OXTDivide::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	Symbol_type type;
	if (sp.next(type) != PS_NORMAL
	        || type != ST_ID || sp . findvar(sp.gettoken_nameref(), &destvar) != PS_NORMAL)
	{
		sp.backup();
		dest = new (nothrow) OXTChunk(True);
		if (dest->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_DIVIDE_BADDEST);
			return PS_ERROR;
		}
	}
	else
		destvar->parsearray(sp);
	if (sp.skip_token(SP_FACTOR, TT_PREP) == PS_ERROR)
	{
		sp.adderror(PE_DIVIDE_NOBY);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_DIVIDE_BADEXP);
		return PS_ERROR;
	}
	
	// MW-2013-08-01: [[ Bug 10925 ]] If the dest chunk is just a var, extract the varref.
	if (dest != NULL && dest -> isvarchunk())
		destvar = dest -> getrootvarref();

	// OXT-Beyond: the compile step (variable.h, OXTfastpaths): a destination
	// that is a whole local of the handler is read and given its result
	// directly while it holds a number (exec_ctxt).
	m_fast_dest = OXTfastpaths && destvar != NULL && destvar -> islocal();
	m_plain_dest = OXTfastpaths && dest != NULL && destvar == NULL && dest -> isplainplace();

	return PS_NORMAL;
}

// MW-2007-07-03: [[ Bug 5123 ]] - Strict array checking modification
//   Here the source can be an array or number so we use 'tona'.
void OXTDivide::exec_ctxt(OXTExecContext &ctxt)
{
	OXTExecValue t_src;
    
    if (!ctxt . EvaluateExpression(source, EE_DIVIDE_BADSOURCE, t_src)
            || !ctxt . ConvertToNumberOrArray(t_src))
	{
		ctxt.LegacyThrow(EE_DIVIDE_BADSOURCE);
        return;
    }
    // OXT-Beyond: the compile step's fast path, as in OXTAdd::exec_ctxt.
    if (m_fast_dest && t_src . type == kOXTExecValueTypeDouble)
    {
        OXTVariable *t_var = destvar -> gethandler() -> getvar(destvar -> getindex(), False);
        double t_dst_number;
        if (t_var -> fetchdouble(t_dst_number))
        {
            double t_result;
            OXTMathExecDivideNumberByNumber(ctxt, t_dst_number, t_src . double_value, t_result);
            if (!ctxt . HasError())
                t_var -> replacedouble(ctxt, t_result);
            return;
        }
    }
    
    OXTExecValue t_dst;
    OXTContainer t_dst_container;
    OXTSamePlace t_same;
    if (destvar != nil)
    {
        if (!destvar->evalcontainer(ctxt, t_dst_container) ||
            !t_dst_container.eval_ctxt(ctxt, t_dst))
        {
            ctxt . LegacyThrow(EE_DIVIDE_BADDEST);
            OXTExecTypeRelease(t_src);
            return;
        }
	}
	else
	{
        if ((!m_plain_dest && !t_same . Begin(ctxt, dest)) ||
            !ctxt . EvaluateExpression(dest, EE_DIVIDE_BADDEST, t_dst))
        {
            OXTExecTypeRelease(t_src);
            return;
        }
	}

    if (!ctxt . ConvertToNumberOrArray(t_dst))
    {
        OXTExecTypeRelease(t_src);
		OXTExecTypeRelease(t_dst);
		ctxt.LegacyThrow(EE_DIVIDE_BADDEST);
        return;
    }
	
	OXTExecValue t_result;
    t_result . type = t_dst . type;
    if (t_src . type == kOXTExecValueTypeArrayRef)
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecDivideArrayByArray(ctxt, t_dst .arrayref_value, t_src . arrayref_value, t_result . arrayref_value);
		else
		{
            ctxt . LegacyThrow(EE_DIVIDE_MISMATCH);
            return;
		}
	}
	else
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecDivideArrayByNumber(ctxt, t_dst . arrayref_value, t_src . double_value, t_result . arrayref_value);
		else
            OXTMathExecDivideNumberByNumber(ctxt, t_dst . double_value, t_src . double_value, t_result . double_value);
	}
    
    OXTExecTypeRelease(t_src);
    OXTExecTypeRelease(t_dst);
	
	if (!ctxt . HasError())
    {
        if (destvar != nil)
        {
            if (!t_dst_container.give_value(ctxt, t_result))
                ctxt . Throw();
        }
		else
		{
            if (dest->set(ctxt, PT_INTO, t_result))
                return;

			ctxt . LegacyThrow(EE_DIVIDE_CANTSET);
		}
    }
}

OXTMultiply::~OXTMultiply()
{
	delete source;
	delete dest;
	// MW-2013-08-01: [[ Bug 10925 ]] Only delete the destvar varref if dest is NULL,
	//   otherwise its owned by dest.
	if (dest == NULL)
		delete destvar;
}

Parse_stat OXTMultiply::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	Symbol_type type;
	if (sp.next(type) != PS_NORMAL
	        || type != ST_ID || sp . findvar(sp.gettoken_nameref(), &destvar) != PS_NORMAL)
	{
		sp.backup();
		dest = new (nothrow) OXTChunk(True);
		if (dest->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_MULTIPLY_BADDEST);
			return PS_ERROR;
		}
	}
	else
		destvar->parsearray(sp);
	if (sp.skip_token(SP_FACTOR, TT_PREP) == PS_ERROR)
	{
		sp.adderror(PE_MULTIPLY_NOBY);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_MULTIPLY_BADEXP);
		return PS_ERROR;
	}
	
	// MW-2013-08-01: [[ Bug 10925 ]] If the dest chunk is just a var, extract the varref.
	if (dest != NULL && dest -> isvarchunk())
		destvar = dest -> getrootvarref();

	// OXT-Beyond: the compile step (variable.h, OXTfastpaths): a destination
	// that is a whole local of the handler is read and given its result
	// directly while it holds a number (exec_ctxt).
	m_fast_dest = OXTfastpaths && destvar != NULL && destvar -> islocal();
	m_plain_dest = OXTfastpaths && dest != NULL && destvar == NULL && dest -> isplainplace();

	return PS_NORMAL;
}

// MW-2007-07-03: [[ Bug 5123 ]] - Strict array checking modification
//   Here the source can be an array or number so we use 'tona'.
void OXTMultiply::exec_ctxt(OXTExecContext &ctxt)
{
    OXTExecValue t_src;

    if(!ctxt . EvaluateExpression(source, EE_MULTIPLY_BADSOURCE, t_src)
            || !ctxt . ConvertToNumberOrArray(t_src))
	{
		ctxt.LegacyThrow(EE_MULTIPLY_BADSOURCE);
        return;
    }
    // OXT-Beyond: the compile step's fast path, as in OXTAdd::exec_ctxt.
    if (m_fast_dest && t_src . type == kOXTExecValueTypeDouble)
    {
        OXTVariable *t_var = destvar -> gethandler() -> getvar(destvar -> getindex(), False);
        double t_dst_number;
        if (t_var -> fetchdouble(t_dst_number))
        {
            double t_result;
            OXTMathExecMultiplyNumberByNumber(ctxt, t_dst_number, t_src . double_value, t_result);
            if (!ctxt . HasError())
                t_var -> replacedouble(ctxt, t_result);
            return;
        }
    }
    
    OXTExecValue t_dst;
    OXTContainer t_dst_container;
    OXTSamePlace t_same;
    if (destvar != nil)
    {
        if (!destvar->evalcontainer(ctxt, t_dst_container) ||
            !t_dst_container.eval_ctxt(ctxt, t_dst))
        {
            ctxt . LegacyThrow(EE_MULTIPLY_BADDEST);
            OXTExecTypeRelease(t_src);
            return;
        }
	}
	else
	{
        if ((!m_plain_dest && !t_same . Begin(ctxt, dest)) ||
            !ctxt . EvaluateExpression(dest, EE_MULTIPLY_BADDEST, t_dst))
        {
            OXTExecTypeRelease(t_src);
            return;
        }
	}

    if (!ctxt . ConvertToNumberOrArray(t_dst))
    {
        OXTExecTypeRelease(t_src);
		OXTExecTypeRelease(t_dst);
		ctxt.LegacyThrow(EE_MULTIPLY_BADDEST);
        return;
    }
	
	OXTExecValue t_result;
    t_result . type = t_dst . type;
    if (t_src . type == kOXTExecValueTypeArrayRef)
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecMultiplyArrayByArray(ctxt, t_dst . arrayref_value, t_src . arrayref_value, t_result . arrayref_value);
		else
		{
            ctxt . LegacyThrow(EE_MULTIPLY_MISMATCH);
            return;
		}
	}
	else
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecMultiplyArrayByNumber(ctxt, t_dst . arrayref_value, t_src . double_value, t_result . arrayref_value);
		else
            OXTMathExecMultiplyNumberByNumber(ctxt, t_dst . double_value, t_src . double_value, t_result . double_value);
	}
    
    OXTExecTypeRelease(t_src);
    OXTExecTypeRelease(t_dst);
	
	if (!ctxt . HasError())
    {
        if (destvar != nil)
        {
            if (!t_dst_container.give_value(ctxt, t_result))
                ctxt . Throw();
        }
		else
		{            
			if (dest->set(ctxt, PT_INTO, t_result))
                return;

			ctxt . LegacyThrow(EE_MULTIPLY_CANTSET);
		}
    }
}

OXTSubtract::~OXTSubtract()
{
	delete source;
	delete dest;
	// MW-2013-08-01: [[ Bug 10925 ]] Only delete the destvar varref if dest is NULL,
	//   otherwise its owned by dest.
	if (dest == NULL)
		delete destvar;
}

Parse_stat OXTSubtract::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_SUBTRACT_BADEXP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_FROM) == PS_ERROR)
	{
		sp.adderror(PE_SUBTRACT_NOFROM);
		return PS_ERROR;
	}
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	Symbol_type type;
	if (sp.next(type) != PS_NORMAL
	        || type != ST_ID || sp . findvar(sp.gettoken_nameref(), &destvar) != PS_NORMAL)
	{
		sp.backup();
		dest = new (nothrow) OXTChunk(True);
		if (dest->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_SUBTRACT_BADDEST);
			return PS_ERROR;
		}
	}
	else
		destvar->parsearray(sp);
	
	// MW-2013-08-01: [[ Bug 10925 ]] If the dest chunk is just a var, extract the varref.
	if (dest != NULL && dest -> isvarchunk())
		destvar = dest -> getrootvarref();

	// OXT-Beyond: the compile step (variable.h, OXTfastpaths): a destination
	// that is a whole local of the handler is read and given its result
	// directly while it holds a number (exec_ctxt).
	m_fast_dest = OXTfastpaths && destvar != NULL && destvar -> islocal();
	m_plain_dest = OXTfastpaths && dest != NULL && destvar == NULL && dest -> isplainplace();

	return PS_NORMAL;
}

// MW-2007-07-03: [[ Bug 5123 ]] - Strict array checking modification
//   Here the source can be an array or number so we use 'tona'.
void OXTSubtract::exec_ctxt(OXTExecContext &ctxt)
{
	OXTExecValue t_src;

    if (!ctxt . EvaluateExpression(source, EE_SUBTRACT_BADSOURCE, t_src)
            || !ctxt . ConvertToNumberOrArray(t_src))
	{
		ctxt.LegacyThrow(EE_SUBTRACT_BADSOURCE);
        return;
    }
    // OXT-Beyond: the compile step's fast path, as in OXTAdd::exec_ctxt.
    if (m_fast_dest && t_src . type == kOXTExecValueTypeDouble)
    {
        OXTVariable *t_var = destvar -> gethandler() -> getvar(destvar -> getindex(), False);
        double t_dst_number;
        if (t_var -> fetchdouble(t_dst_number))
        {
            double t_result;
            OXTMathExecSubtractNumberFromNumber(ctxt, t_src . double_value, t_dst_number, t_result);
            if (!ctxt . HasError())
                t_var -> replacedouble(ctxt, t_result);
            return;
        }
    }
    
    OXTExecValue t_dst;
    OXTContainer t_dst_container;
    OXTSamePlace t_same;
    if (destvar != nil)
    {
        if (!destvar->evalcontainer(ctxt, t_dst_container) ||
            !t_dst_container.eval_ctxt(ctxt, t_dst))
        {
            ctxt . LegacyThrow(EE_SUBTRACT_BADDEST);
            OXTExecTypeRelease(t_src);
            return;
        }
	}
	else
	{
        if ((!m_plain_dest && !t_same . Begin(ctxt, dest)) ||
            !ctxt . EvaluateExpression(dest, EE_SUBTRACT_BADDEST, t_dst))
        {
            OXTExecTypeRelease(t_src);
            return;
        }
	}

    if (!ctxt . ConvertToNumberOrArray(t_dst))
    {
        OXTExecTypeRelease(t_src);
		OXTExecTypeRelease(t_dst);
		ctxt.LegacyThrow(EE_SUBTRACT_BADDEST);
        return;
    }
	
	OXTExecValue t_result;
    t_result . type = t_dst . type;
    if (t_src . type == kOXTExecValueTypeArrayRef)
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecSubtractArrayFromArray(ctxt, t_src . arrayref_value, t_dst . arrayref_value, t_result . arrayref_value);
		else
		{
            ctxt . LegacyThrow(EE_SUBTRACT_MISMATCH);
            return;
		}
	}
	else
	{
        if (t_dst . type == kOXTExecValueTypeArrayRef)
            OXTMathExecSubtractNumberFromArray(ctxt, t_src . double_value, t_dst . arrayref_value, t_result . arrayref_value);
		else
            OXTMathExecSubtractNumberFromNumber(ctxt, t_src . double_value, t_dst . double_value, t_result . double_value);
	}
    
    OXTExecTypeRelease(t_src);
    OXTExecTypeRelease(t_dst);
	
	if (!ctxt . HasError())
    {
        if (destvar != nil)
        {
            if (!t_dst_container.give_value(ctxt, t_result))
                ctxt . Throw();
        }
		else
		{
			if (dest->set(ctxt, PT_INTO, t_result))
                return;

			ctxt . LegacyThrow(EE_SUBTRACT_CANTSET);
		}
    }
}

OXTArrayOp::~OXTArrayOp()
{
	delete destvar;
	delete element;
	delete key;
}


Parse_stat OXTArrayOp::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	Symbol_type type;

	// MW-2008-08-20: [[ Bug 6954 ]] Split/Combine don't work on array keys
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	if (sp.next(type) != PS_NORMAL || type != ST_ID
	        || sp.findvar(sp.gettoken_nameref(), &destvar) != PS_NORMAL
			|| destvar -> parsearray(sp) != PS_NORMAL)
	{
		sp.adderror(PE_ARRAYOP_BADARRAY);
		return PS_ERROR;
	}
	
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) != PS_NORMAL
	        && sp.skip_token(SP_FACTOR, TT_PREP, PT_BY) != PS_NORMAL
	        && sp.skip_token(SP_START, TT_UNDEFINED, SC_USING) != PS_NORMAL)
	{
		sp.adderror(PE_ARRAYOP_NOWITH);
		return PS_ERROR;
	}
	
	if (sp . next(type) == PS_NORMAL && type == ST_ID && 
		  (sp . token_is_cstring("column") ||
		   sp . token_is_cstring("row")))
	{
		if (sp . token_is_cstring("column"))
			mode = TYPE_COLUMN;
		else
			mode = TYPE_ROW;
	}
	else
	{
		sp.backup();

		if (sp.parseexp(True, False, &element) != PS_NORMAL)
		{
			sp.adderror(PE_ARRAYOP_BADEXP);
			return PS_ERROR;
		}

		if (sp.skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL)
			if (sp.parseexp(True, False, &key) != PS_NORMAL)
			{
				sp.adderror(PE_ARRAYOP_BADEXP);
				return PS_ERROR;
			}
	}

	if (sp . skip_token(SP_FACTOR, TT_PREP, PT_AS) == PS_NORMAL)
	{
		if (sp . skip_token(SP_COMMAND, TT_STATEMENT, S_SET) != PS_NORMAL ||
			key != nil)
		{
			sp.adderror(PE_ARRAYOP_BADFORM);
			return PS_ERROR;
		}
		
		form = FORM_SET;
	}

	return PS_NORMAL;
}

void OXTArrayOp::exec_ctxt(OXTExecContext &ctxt)
{
	OXTAutoStringRef t_element_del;
	OXTAutoStringRef t_key_del;
	uint4 chunk;
	chunk = mode;
	switch(chunk)
	{
		case TYPE_USER:
			if (element != NULL)
			{
                if (!ctxt . EvalExprAsStringRef(element, EE_ARRAYOP_BADEXP, &t_element_del))
                    return;

                if (!ctxt . EvalOptionalExprAsNullableStringRef(key, EE_ARRAYOP_BADEXP, &t_key_del))
                    return;
			}
		break;
        case TYPE_ROW:
            t_element_del = ctxt.GetRowDelimiter();
            break;
        case TYPE_COLUMN:
            t_element_del = ctxt.GetColumnDelimiter();
            break;
        case TYPE_LINE:
            t_element_del = ctxt.GetLineDelimiter();
            break;
        case TYPE_ITEM:
            t_element_del = ctxt.GetItemDelimiter();
            break;
        case TYPE_WORD:
        case TYPE_TOKEN:
        case TYPE_CHARACTER:
		default:
            ctxt . Throw();
            return;
	}

	OXTContainer t_container;
    OXTAutoValueRef t_container_value;
    if (!destvar -> evalcontainer(ctxt, t_container))
	{
        ctxt . LegacyThrow(EE_ARRAYOP_BADEXP);
        return;
    }

    if (!t_container.eval(ctxt, &t_container_value))
    {
        ctxt . Throw();
        return;
    }

	if (is_combine)
	{
        OXTAutoArrayRef t_array;
        if (!ctxt . ConvertToArray(*t_container_value, &t_array))
            return;

		OXTAutoStringRef t_string;
		if (form == FORM_NONE)
		{
            // SN-2014-09-01: [[ Bug 13297 ]] Combining by column deserves its own function as it is too
            // different from combining by row
            if (chunk == TYPE_ROW)
                OXTArraysExecCombineByRow(ctxt, *t_array, &t_string);
            else if (chunk == TYPE_COLUMN)
                OXTArraysExecCombineByColumn(ctxt, *t_array, &t_string);
            else
				OXTArraysExecCombine(ctxt, *t_array, *t_element_del, *t_key_del, &t_string);
		}
		else if (form == FORM_SET)
			OXTArraysExecCombineAsSet(ctxt, *t_array, *t_element_del, &t_string);

        if (!ctxt . HasError())
            t_container.set(ctxt, *t_string);
	}
	else
	{
		OXTAutoStringRef t_string;
        if (!ctxt . ConvertToString(*t_container_value, &t_string))
            return;

		OXTAutoArrayRef t_array;
		if (form == FORM_NONE)
		{
			if (chunk == TYPE_COLUMN)
				OXTArraysExecSplitByColumn(ctxt, *t_string, &t_array);
			else
				OXTArraysExecSplit(ctxt, *t_string, *t_element_del, *t_key_del, &t_array);
		}
		else if (form == FORM_SET)
			OXTArraysExecSplitAsSet(ctxt, *t_string, *t_element_del, &t_array);

		if (!ctxt . HasError())
            t_container.set(ctxt, *t_array);
    }
}


Parse_stat OXTSetOp::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
    
    if (op == kOpSymmetricDifference)
    {
        if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_DIFFERENCE) == PS_ERROR)
        {
            sp.adderror(PE_ARRAYOP_NODIFFERENCE);
            return PS_ERROR;
        }
    }
    
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	Symbol_type type;
	OXTScriptPoint tsp(sp);
	bool t_is_variable;
	{
		OXTErrorsLocked t_locked;
		t_is_variable = sp.next(type) == PS_NORMAL && type == ST_ID
		        && sp.findvar(sp.gettoken_nameref(), &(&destvar)) == PS_NORMAL
				&& destvar -> parsearray(sp) == PS_NORMAL;
	}
	if (!t_is_variable)
	{
        sp = tsp;
        destvar.Reset();
        if (sp.parseexp(False, True, &(&destexpr)) != PS_NORMAL)
        {
            sp.adderror(PE_ARRAYOP_BADARRAY);
            return PS_ERROR;
        }
    }

	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_ERROR
	        && sp.skip_token(SP_FACTOR, TT_PREP, PT_BY) == PS_ERROR)
	{
		sp.adderror(PE_ARRAYOP_NOWITH);
		return PS_ERROR;
	}

	if (sp.parseexp(True, False, &(&source)) != PS_NORMAL)
	{
		sp.adderror(PE_ARRAYOP_BADEXP);
		return PS_ERROR;
	}
    
    // MERG-2013-08-26: [[ RecursiveArrayOp ]] Support nested arrays in union and intersect
    if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_RECURSIVELY) == PS_NORMAL)
    {
        if (op == kOpIntersect)
            op = kOpIntersectRecursively;
        else if (op == kOpUnion)
            op = kOpUnionRecursively;
        else
        {
            sp.adderror(PE_ARRAYOP_BADRECURSIVE);
            return PS_ERROR;
        }
    }
    
    if (sp.skip_token(SP_FACTOR, TT_PREP, PT_INTO) == PS_NORMAL)
    {
        if (!destexpr)
        {
            destexpr.Reset(destvar.Release());
        }
        
        Symbol_type ttype;
        if (sp.next(ttype) != PS_NORMAL || ttype != ST_ID
                || sp.findvar(sp.gettoken_nameref(), &(&destvar)) != PS_NORMAL
                || destvar -> parsearray(sp) != PS_NORMAL)
        {
            sp.adderror(PE_ARRAYOP_BADARRAY);
            return PS_ERROR;
        }

        is_into = true;
    }
    
    if (!destvar && is_into)
    {
        sp.adderror(PE_ARRAYOP_DSTNOTCONTAINER);
        return PS_ERROR;
    }

	return PS_NORMAL;
}

void OXTSetOp::exec_ctxt(OXTExecContext &ctxt)
{
	// ARRAYEVAL
    OXTAutoValueRef t_src;
    if (!ctxt . EvalExprAsValueRef(*source, EE_ARRAYOP_BADEXP, &t_src))
        return;
    
    OXTAutoValueRef t_dst;
	OXTContainer t_container;
    if (!is_into)
    {
        // OXT-Beyond: a destination that is not a variable (a name that is
        // not declared, read as a literal, as in "union a with b" in the
        // message box or a do with no variable a) is parsed as an
        // expression, and there is no variable to change. This dereferenced
        // the missing variable and crashed the engine (QC 23415); it is now
        // the error any other destination that is not a container gives.
        if (!destvar)
        {
            ctxt . LegacyThrow(EE_ARRAYOP_BADEXP);
            return;
        }

        if (!destvar -> evalcontainer(ctxt, t_container))
        {
            ctxt . LegacyThrow(EE_ARRAYOP_BADEXP);
            return;
        }

        if (!t_container.eval(ctxt, &t_dst))
            return;
    }
    else
    {
        if (!ctxt.EvalExprAsValueRef(*destexpr, EE_ARRAYOP_BADEXP, &t_dst))
        {
            return;
        }
    }

    OXTAutoValueRef t_dst_value;
	switch(op)
    {
        case kOpIntersect:
            OXTArraysExecIntersect(ctxt, *t_dst, *t_src, &t_dst_value);
            break;
        case kOpIntersectRecursively:
            OXTArraysExecIntersectRecursively(ctxt, *t_dst, *t_src, &t_dst_value);
            break;
        case kOpUnion:
            OXTArraysExecUnion(ctxt, *t_dst, *t_src, &t_dst_value);
            break;
        case kOpUnionRecursively:
            OXTArraysExecUnionRecursively(ctxt, *t_dst, *t_src, &t_dst_value);
            break;
        case kOpDifference:
            OXTArraysExecDifference(ctxt, *t_dst, *t_src, &t_dst_value);
            break;
        case kOpSymmetricDifference:
            OXTArraysExecSymmetricDifference(ctxt, *t_dst, *t_src, &t_dst_value);
            break;
        case kOpNone:
            OXTUnreachable();
            break;
    }

	if (!ctxt . HasError())
    {
        if (!is_into)
            t_container.set(ctxt, *t_dst_value);
        else
            destvar->set(ctxt, *t_dst_value);
    }
}
