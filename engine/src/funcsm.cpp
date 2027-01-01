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

#include "valuefuncs.h"

#include "param.h"
#include "scriptpt.h"

bool OXTParamFunction::params_to_doubles(OXTExecContext& ctxt, real64_t *&r_doubles, uindex_t &r_count)
{
	OXTAutoArray<real64_t> t_list;
	real64_t t_number;

    if (params != NULL && params->getnext() == NULL)
	{
        OXTAutoValueRef t_paramvalue;
        if (!params->eval(ctxt, &t_paramvalue))
		{
            ctxt . LegacyThrow(EE_FUNCTION_BADSOURCE);
            return false;
		}

        if (OXTValueIsArray(*t_paramvalue))
		{
            OXTArrayRef t_array = (OXTArrayRef)*t_paramvalue;
			OXTNameRef t_key;
			OXTValueRef t_value;
			uintptr_t t_index = 0;

            while (OXTArrayIterate(t_array, t_index, t_key, t_value))
			{
                if (!ctxt . ConvertToReal(t_value, t_number))
				{
                    ctxt . LegacyThrow(EE_FUNCTION_BADSOURCE);
                    return false;
				}

				if (!t_list.Push(t_number))
                    return false;
			}
		}
        else
		{
            OXTAutoStringRef t_string;
            OXTAutoArrayRef t_array;

            if (!ctxt . ConvertToString(*t_paramvalue, &t_string)
                    || !OXTStringSplit(*t_string, OXTSTR(","), nil, kOXTStringOptionCompareExact, &t_array))
            {
                ctxt . LegacyThrow(EE_FUNCTION_BADSOURCE);
                return false;
            }

            for (uinteger_t i = 1 ; i <= OXTArrayGetCount(*t_array) ; ++i)
            {
                OXTValueRef t_value;
                (void)OXTArrayFetchValueAtIndex(*t_array, i, t_value);

                if (OXTValueIsEmpty(t_value))
                    t_number = 0.0;
                else
                {
                    if (!ctxt . ConvertToReal(t_value, t_number))
                    {
                        ctxt . LegacyThrow(EE_FUNCTION_BADSOURCE);
                        return false;
                    }
                }

                if (!t_list.Push(t_number))
                    return false;
			}
		}
	}
	else
	{
        OXTParameter *t_param = params;
        bool t_success;
		while (t_param != NULL)
		{
            OXTExecValue t_value;
            real64_t t_double;
            
            t_success = t_param->eval_ctxt(ctxt, t_value);
            
            if (t_success)
            {
                OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeDouble, &t_double);
                t_success = !ctxt . HasError();
            }            
            
            if (!t_success)
			{
                ctxt . LegacyThrow(EE_FUNCTION_BADSOURCE);
                return false;
			}
            
            if (!t_list.Push(t_double))
                return false;
            
			t_param = t_param->getnext();
		}
	}
    
	t_list.Take(r_doubles, r_count);
    return true;
}

OXTAnnuity::~OXTAnnuity()
{
	delete rate;
	delete periods;
}

Parse_stat OXTAnnuity::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);

	if (get2params(sp, &rate, &periods) != PS_NORMAL)
	{
		sp.adderror(PE_ANNUITY_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTAnnuity::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    real64_t t_rate;
    if (!ctxt . EvalExprAsDouble(rate, EE_ANNUITY_BADRATE, t_rate))
        return;
        
	real64_t t_periods;
    if (!ctxt . EvalExprAsDouble(periods, EE_ANNUITY_BADPERIODS, t_periods))
        return;
	

	OXTMathEvalAnnuity(ctxt, t_rate, t_periods, r_value . double_value);
    r_value .type = kOXTExecValueTypeDouble;
}

OXTAtan2::~OXTAtan2()
{
	delete s1;
	delete s2;
}

Parse_stat OXTAtan2::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);

	if (get2params(sp, &s1, &s2) != PS_NORMAL)
	{
		sp.adderror(PE_ATAN2_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTAtan2::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    real64_t t_y;
    if (!ctxt . EvalExprAsDouble(s1, EE_ATAN2_BADS1, t_y))
        return;
	

    real64_t t_x;
    if (!ctxt . EvalExprAsDouble(s2, EE_ATAN2_BADS2, t_x))
        return;
	
	OXTMathEvalAtan2(ctxt, t_y, t_x, r_value . double_value);
    r_value . type = kOXTExecValueTypeDouble;
}

OXTCompound::~OXTCompound()
{
	delete rate;
	delete periods;
}

Parse_stat OXTCompound::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);

	if (get2params(sp, &rate, &periods) != PS_NORMAL)
	{
		sp.adderror(PE_COMPOUND_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTCompound::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    real64_t t_rate;
    if (!ctxt . EvalExprAsDouble(rate, EE_COMPOUND_BADRATE, t_rate))
        return;
	
    real64_t t_periods;
    if (!ctxt . EvalExprAsDouble(periods, EE_COMPOUND_BADRATE, t_periods))
        return;
	

	OXTMathEvalCompound(ctxt, t_rate, t_periods, r_value . double_value);
    r_value . type = kOXTExecValueTypeDouble;
}

OXTMatrixMultiply::~OXTMatrixMultiply()
{
	delete source;
	delete dest;
}

Parse_stat OXTMatrixMultiply::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);
	if (get2params(sp, &dest, &source) != PS_NORMAL)
	{
		sp.adderror(PE_MATRIXMULT_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTMatrixMultiply::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
	
    OXTAutoArrayRef t_src_array;
    if (!ctxt . EvalExprAsArrayRef(dest, EE_MATRIXMULT_BADSOURCE, &t_src_array))
        return;
	
    OXTAutoArrayRef t_dst_array;
    if (!ctxt . EvalExprAsArrayRef(source, EE_MATRIXMULT_BADSOURCE, &t_dst_array))
        return;

    OXTArraysEvalMatrixMultiply(ctxt, *t_src_array, *t_dst_array, r_value . arrayref_value);
    r_value . type = kOXTExecValueTypeArrayRef;
}

// MW-2007-07-03: [[ Bug 4506 ]] - Large integers result in negative numbers
//   being generated.

OXTRound::~OXTRound()
{
	delete source;
	delete digit;
}

Parse_stat OXTRound::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);

	if (get1or2params(sp, &source, &digit, the) != PS_NORMAL)
	{
		sp.adderror(PE_ROUND_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTRound::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    real64_t t_source;
    if (!ctxt . EvalExprAsDouble(source, EE_ROUND_BADSOURCE, t_source))
        return;

    real64_t t_digit;
    if (!ctxt . EvalOptionalExprAsDouble(digit, 0, EE_ROUND_BADSOURCE, t_digit))
        return;

	if (digit != nil)
		OXTMathEvalRoundToPrecision(ctxt, t_source, t_digit, r_value . double_value);
	else
		OXTMathEvalRound(ctxt, t_source, r_value . double_value);
    r_value . type = kOXTExecValueTypeDouble;
}

OXTStatRound::~OXTStatRound()
{
	delete source;
	delete digit;
}

Parse_stat OXTStatRound::parse(OXTScriptPoint &sp, Boolean the)
{
	initpoint(sp);

	if (get1or2params(sp, &source, &digit, the) != PS_NORMAL)
	{
		sp.adderror(PE_ROUND_BADPARAM, line, pos);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTStatRound::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    real64_t t_source;
    if (!ctxt . EvalExprAsDouble(source, EE_ROUND_BADSOURCE, t_source))
        return;
	

    real64_t t_digit;
    if (!ctxt . EvalOptionalExprAsDouble(digit, 0, EE_ROUND_BADSOURCE, t_digit))
        return;
    
    if (digit != nil)
		OXTMathEvalStatRoundToPrecision(ctxt, t_source, t_digit, r_value . double_value);
	else
		OXTMathEvalStatRound(ctxt, t_source, r_value . double_value);
    r_value . type = kOXTExecValueTypeDouble;
}

OXTVectorDotProduct::~OXTVectorDotProduct()
{
    delete first;
    delete second;
}

Parse_stat OXTVectorDotProduct::parse(OXTScriptPoint &sp, Boolean the)
{
    initpoint(sp);
    if (get2params(sp, &first, &second) != PS_NORMAL)
    {
        sp.adderror(PE_VECTORDOT_BADPARAM);
        return PS_ERROR;
    }
    return PS_NORMAL;
}

void OXTVectorDotProduct::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoArrayRef t_src_array;
    if (!ctxt . EvalExprAsArrayRef(first, EE_VECTORDOT_BADLEFT, &t_src_array))
        return;
    
    OXTAutoArrayRef t_dst_array;
    if (!ctxt . EvalExprAsArrayRef(second, EE_VECTORDOT_BADRIGHT, &t_dst_array))
        return;
    
    OXTArraysEvalVectorDotProduct(ctxt, *t_src_array, *t_dst_array, r_value . double_value);
    r_value . type = kOXTExecValueTypeDouble;
}
