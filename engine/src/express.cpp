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

#include "scriptpt.h"

#include "param.h"
#include "callstack.h"

////////////////////////////////////////////////////////////////////////////////

OXTExpression::OXTExpression()
{
	rank = FR_VALUE;
	line = pos = 0;
	root = NULL;
	left = NULL;
	right = NULL;
}

OXTExpression::~OXTExpression()
{
	// OXT-Beyond: The parts are deleted one after the other, not each by the one that it
	//   is in: a script can make an expression with more of them in each other than there
	//   is room for on the stack. (Those still to be deleted are linked by their root, which
	//   says where they are while the expression is parsed.)
	OXTExpression *t_parts = nil;
	OXTExpression *t_part = this;
	while (t_part != nil)
	{
		if (t_part -> left != nil)
		{
			t_part -> left -> root = t_parts;
			t_parts = t_part -> left;
			t_part -> left = nil;
		}
		if (t_part -> right != nil)
		{
			t_part -> right -> root = t_parts;
			t_parts = t_part -> right;
			t_part -> right = nil;
		}
		if (t_part != this)
			delete t_part;

		t_part = t_parts;
		if (t_part != nil)
			t_parts = t_part -> root;
	}
}

OXTVarref *OXTExpression::getrootvarref(void)
{
	return NULL;
}

OXTExpression **OXTExpression::getfirst(void)
{
	return left != nil ? &left : &right;
}

OXTExpression *OXTExpression::findnonstatic(void)
{
	return this;
}

OXTExpression *OXTExpression::findnonstaticoperands(void)
{
	// OXT-Beyond: no room for as many as there are in each other
	OXTExpression *t_part = nil;
	if (OXTCallStackIsNearlyFull(&t_part))
		return this;

	if (left != nil)
		t_part = left -> findnonstatic();
	if (t_part == nil && right != nil)
		t_part = right -> findnonstatic();
	return t_part;
}

bool OXTExpression::evalcontainer(OXTExecContext& ctxt, OXTContainer& r_container)
{
    return false;
}

Parse_stat OXTExpression::getexps(OXTScriptPoint &sp, OXTExpression *earray[],
                                 uint2 &ecount)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NOLPAREN);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
	{
		while (True)
		{
			OXTExpression *newexp = NULL;
			if (sp.parseexp(False, False, &newexp) != PS_NORMAL)
			{
				delete newexp;
				sp.adderror(PE_FACTOR_BADPARAM);
				return PS_ERROR;
			}
			earray[ecount++] = newexp;
			if (sp.skip_token(SP_FACTOR, TT_RPAREN) == PS_NORMAL)
				break;
			Symbol_type type;
			if (ecount >= MAX_EXP || sp.next(type) != PS_NORMAL)
			{
				sp.adderror(PE_FACTOR_NORPAREN);
				return PS_ERROR;
			}
			if (type != ST_SEP)
			{
				sp.adderror(PE_FACTOR_NOTSEP);
				return PS_ERROR;
			}
		}
	}
	return PS_NORMAL;
}

void OXTExpression::freeexps(OXTExpression *earray[], uint2 ecount)
{
	while (ecount--)
		delete earray[ecount];
}

Parse_stat OXTExpression::get0params(OXTScriptPoint &sp)
{
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	if (getexps(sp, earray, ecount) != PS_NORMAL || ecount != 0)
	{
		freeexps(earray, ecount);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

Parse_stat OXTExpression::gettheparam(OXTScriptPoint& sp, Boolean single, OXTExpression** exp)
{
    initpoint(sp);
    if (sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
	{
		if (!single)
			return PS_NORMAL;
		else
		{
			sp.adderror(PE_FACTOR_NOOF);
			return PS_ERROR;
		}
	}
    if (sp.parseexp(single, False, exp) != PS_NORMAL)
    {
        sp.adderror(PE_FACTOR_BADPARAM);
        return PS_ERROR;
    }
	return PS_NORMAL;
}

Parse_stat OXTExpression::get0or1param(OXTScriptPoint &sp, OXTExpression **exp,
                                      Boolean the)
{
	if (the)
	{
        return gettheparam(sp, False, exp);
	}

    OXTExpression *earray[MAX_EXP];
    uint2 ecount = 0;
    if (getexps(sp, earray, ecount) != PS_NORMAL || ecount > 1)
    {
        freeexps(earray, ecount);
        return PS_ERROR;
    }
    
    if (ecount == 1)
    {
        *exp = earray[0];
	}
    
	return PS_NORMAL;
}

Parse_stat OXTExpression::get1param(OXTScriptPoint &sp, OXTExpression **exp,
                                   Boolean the)
{
	if (the)
	{
        return gettheparam(sp, True, exp);
	}
    
    OXTExpression *earray[MAX_EXP];
    uint2 ecount = 0;
    if (getexps(sp, earray, ecount) != PS_NORMAL || ecount != 1)
    {
        freeexps(earray, ecount);
        return PS_ERROR;
    }
    
    *exp = earray[0];
	
    return PS_NORMAL;
}

Parse_stat OXTExpression::get0or1or2params(OXTScriptPoint &sp, OXTExpression **exp1,
                                            OXTExpression **exp2, Boolean the)
{
	if (the)
	{
        return gettheparam(sp, False, exp1);
	}
    
    OXTExpression *earray[MAX_EXP];
    uint2 ecount = 0;
    if (getexps(sp, earray, ecount) != PS_NORMAL || ecount > 2)
    {
        freeexps(earray, ecount);
        return PS_ERROR;
    }
    
    if (ecount > 0)
    {
        *exp1 = earray[0];
        if (ecount > 1)
        {
            *exp2 = earray[1];
        }
    }
    
	return PS_NORMAL;
}

Parse_stat OXTExpression::get1or2params(OXTScriptPoint &sp, OXTExpression **exp1,
                                       OXTExpression **exp2, Boolean the)
{
	if (the)
	{
        return gettheparam(sp, True, exp1);
	}
    
    OXTExpression *earray[MAX_EXP];
    uint2 ecount = 0;
    if (getexps(sp, earray, ecount) != PS_NORMAL || ecount < 1 || ecount > 2)
    {
        freeexps(earray, ecount);
        return PS_ERROR;
    }
    
    *exp1 = earray[0];
    
    if (ecount == 2)
    {
        *exp2 = earray[1];
    }
    
	return PS_NORMAL;
}

Parse_stat OXTExpression::get2params(OXTScriptPoint &sp, OXTExpression **exp1,
                                    OXTExpression **exp2)
{
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	if (getexps(sp, earray, ecount) != PS_NORMAL || ecount != 2)
	{
		freeexps(earray, ecount);
		return PS_ERROR;
	}
	*exp1 = earray[0];
	*exp2 = earray[1];
	return PS_NORMAL;
}

Parse_stat OXTExpression::get2or3params(OXTScriptPoint &sp, OXTExpression **exp1,
                                       OXTExpression **exp2, OXTExpression **exp3)
{
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	if (getexps(sp, earray, ecount) != PS_NORMAL || ecount < 2 || ecount > 3)
	{
		freeexps(earray, ecount);
		return PS_ERROR;
	}
	*exp1 = earray[0];
	*exp2 = earray[1];
	if (ecount == 3)
		*exp3 = earray[2];
	return PS_NORMAL;
}

Parse_stat OXTExpression::get3params(OXTScriptPoint &sp, OXTExpression **exp1,
                                    OXTExpression **exp2, OXTExpression **exp3)
{
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	if (getexps(sp, earray, ecount) != PS_NORMAL || ecount != 3)
	{
		freeexps(earray, ecount);
		return PS_ERROR;
	}
	*exp1 = earray[0];
	*exp2 = earray[1];
	*exp3 = earray[2];
	return PS_NORMAL;
}

Parse_stat OXTExpression::get4or5params(OXTScriptPoint &sp, OXTExpression **exp1,
                                       OXTExpression **exp2, OXTExpression **exp3,
                                       OXTExpression **exp4, OXTExpression **exp5)
{
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	if (getexps(sp, earray, ecount) != PS_NORMAL || ecount < 4 || ecount > 5)
	{
		freeexps(earray, ecount);
		return PS_ERROR;
	}
	*exp1 = earray[0];
	*exp2 = earray[1];
	*exp3 = earray[2];
	*exp4 = earray[3];
	if (ecount == 5)
		*exp5 = earray[4];
	return PS_NORMAL;
}

Parse_stat OXTExpression::get6params(OXTScriptPoint &sp, OXTExpression **exp1,
                                    OXTExpression **exp2, OXTExpression **exp3,
                                    OXTExpression **exp4, OXTExpression **exp5,
                                    OXTExpression **exp6)
{
	OXTExpression *earray[MAX_EXP];
	uint2 ecount = 0;
	if (getexps(sp, earray, ecount) != PS_NORMAL || ecount != 6)
	{
		freeexps(earray, ecount);
		return PS_ERROR;
	}
	*exp1 = earray[0];
	*exp2 = earray[1];
	*exp3 = earray[2];
	*exp4 = earray[3];
	*exp5 = earray[4];
	*exp6 = earray[5];
	return PS_NORMAL;
}

Parse_stat OXTExpression::getparams(OXTScriptPoint &sp, OXTParameter **params)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_LPAREN) != PS_NORMAL)
	{
		sp.adderror(PE_FACTOR_NOLPAREN);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_RPAREN) == PS_NORMAL)
		return PS_NORMAL;
	OXTParameter *pptr = NULL;
	while (True)
	{
		if (pptr == NULL)
			*params = pptr = new (nothrow) OXTParameter;
		else
		{
			pptr->setnext(new OXTParameter);
			pptr = pptr->getnext();
		}
		if (pptr->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_FACTOR_BADPARAM);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_FACTOR, TT_RPAREN) == PS_NORMAL)
			break;
		Symbol_type type;
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_FACTOR_NORPAREN);
			return PS_ERROR;
		}
		if (type != ST_SEP)
		{
			sp.adderror(PE_FACTOR_NOTSEP);
			return PS_ERROR;
		}
		if (sp.skip_token(SP_FACTOR, TT_RPAREN) == PS_NORMAL)
		{
			pptr->setnext(new OXTParameter);
			break;
		}
	}
	return PS_NORMAL;
}

Parse_stat OXTExpression::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);
	return PS_NORMAL;
}

void OXTExpression::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    fprintf(stderr, "ERROR: eval method for expression not implemented properly\n");
    abort();
}

void OXTExpression::eval_typed(OXTExecContext& ctxt, OXTExecValueType p_type, void *r_value)
{
	OXTExecValue t_value;
	// OXT-Beyond: f(f(f(... and all others that work out a value for another one
	if (OXTExecIsTooDeepForAValue(ctxt, &t_value))
		return;
	eval_ctxt(ctxt, t_value);
	if (!ctxt . HasError())
		OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value , p_type, r_value);
}


void OXTExpression::initpoint(OXTScriptPoint &sp)
{
	line = sp.getline();
	pos = sp.getpos();
}

////////////////////////////////////////////////////////////////////////////////
