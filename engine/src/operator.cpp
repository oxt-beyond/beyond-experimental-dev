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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "scriptpt.h"

#include "operator.h"

#include "clipboard-keys.h"
#include "exec-array.h"
#include "exec-datetime.h"
#include "exec-logic.h"
#include "exec-math.h"
#include "exec-strings.h"

// OXT-Beyond: for the compiled tier (operator.h)
#include "handler.h"
#include "variable.h"
#include "literal.h"

#include <cmath>

///////////////////////////////////////////////////////////////////////////////
//
//  Logical operators
//

void OXTAnd::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: the compiled tier (operator.h)
    if (OXTCompiledExpressionMayRun(m_compiled) &&
        OXTCompiledExpressionEval(ctxt, this, true, m_compiled, r_value))
        return;
    
    bool t_result;
    bool t_left, t_right;

    if (!ctxt . EvalExprAsNonStrictBool(left, EE_AND_BADLEFT, t_left))
        return;

    /* CONDITIONAL EVALUATION */
    if(t_left)
    {
        if (!ctxt . EvalExprAsNonStrictBool(right, EE_AND_BADRIGHT, t_right))
            return;

        OXTLogicEvalAnd(ctxt, t_left, t_right, t_result);
    }
    else
        t_result = false;

    if (!ctxt . HasError())
        OXTExecValueTraits<bool>::set(r_value, t_result);
}


void OXTOr::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: the compiled tier (operator.h)
    if (OXTCompiledExpressionMayRun(m_compiled) &&
        OXTCompiledExpressionEval(ctxt, this, true, m_compiled, r_value))
        return;
    
    bool t_result;
    bool t_left, t_right;

    if (!ctxt . EvalExprAsNonStrictBool(left, EE_OR_BADLEFT, t_left))
        return;

    if (!t_left)
    {
        if (!ctxt . EvalExprAsNonStrictBool(right, EE_OR_BADRIGHT, t_right))
            return;

        OXTLogicEvalOr(ctxt, t_left, t_right, t_result);
    }
    else
        t_result = true;

    if (!ctxt.HasError())
        OXTExecValueTraits<bool>::set(r_value, t_result);
}

void OXTNot::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: the compiled tier (operator.h)
    if (OXTCompiledExpressionMayRun(m_compiled) &&
        OXTCompiledExpressionEval(ctxt, this, true, m_compiled, r_value))
        return;
    
    bool t_right;
    bool t_result;

    if (!ctxt . EvalExprAsNonStrictBool(right, EE_NOT_BADRIGHT, t_right))
        return;

    OXTLogicEvalNot(ctxt, t_right, t_result);

    if (!ctxt . HasError())
        OXTExecValueTraits<bool>::set(r_value, t_result);
}

///////////////////////////////////////////////////////////////////////////////
//
//  Bitwise operators
///////////////////////////////////////////////////////////////////////////////
//
//  String operators
//

void OXTConcat::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    
    OXTAutoValueRef t_left, t_right;
    if (!ctxt . EvalExprAsValueRef(left, EE_CONCAT_BADLEFT, &t_left))
        return;
    
    if (!ctxt . EvalExprAsValueRef(right, EE_CONCAT_BADRIGHT, &t_right))
        return;
    
    // AL-2014-09-11: [[ Bug 12195 ]] Data ought to be concatenated without conversion to text
    if (OXTValueGetTypeCode(*t_left) == kOXTValueTypeCodeData &&
        OXTValueGetTypeCode(*t_right) == kOXTValueTypeCodeData)
    {
        OXTAutoDataRef t_result;
        OXTStringsEvalConcatenate(ctxt, (OXTDataRef)*t_left, (OXTDataRef)*t_right, &t_result);
        
        if (!ctxt . HasError())
            OXTExecValueTraits<OXTDataRef>::set(r_value, OXTValueRetain(*t_result));
        return;
    }
    
    OXTAutoStringRef t_left_string, t_right_string;
    if (!ctxt . ConvertToString(*t_left, &t_left_string))
        return;
    
    if (!ctxt . ConvertToString(*t_right, &t_right_string))
        return;
    
    OXTAutoStringRef t_result;
    OXTStringsEvalConcatenate(ctxt, *t_left_string, *t_right_string, &t_result);
    
    if (!ctxt . HasError())
        OXTExecValueTraits<OXTStringRef>::set(r_value, OXTValueRetain(*t_result));
}

Parse_stat OXTBeginsEndsWith::parse(OXTScriptPoint& sp, Boolean the)
{
    initpoint(sp);

    if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) != PS_NORMAL)
    {
        sp.adderror(PE_BEGINSENDS_NOWITH);
        return PS_ERROR;
    }

    return PS_NORMAL;
}

void OXTBeginsWith::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_left, t_right;
    bool t_result;

    if (!ctxt . EvalExprAsStringRef(left, EE_BEGINSENDS_BADLEFT, &t_left)
            || !ctxt . EvalExprAsStringRef(right, EE_BEGINSENDS_BADRIGHT, &t_right))
        return;

    OXTStringsEvalBeginsWith(ctxt, *t_left, *t_right, t_result);

    OXTExecValueTraits<bool>::set(r_value, t_result);
}

void OXTEndsWith::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_left, t_right;
    bool t_result;

    if (!ctxt . EvalExprAsStringRef(left, EE_BEGINSENDS_BADLEFT, &t_left)
            || !ctxt . EvalExprAsStringRef(right, EE_BEGINSENDS_BADRIGHT, &t_right))
        return;

    OXTStringsEvalEndsWith(ctxt, *t_left, *t_right, t_result);

    OXTExecValueTraits<bool>::set(r_value, t_result);
}

bool OXTMatches::isahead(OXTScriptPoint& sp)
{
    if (!sp . token_is_cstring("matches"))
        return false;

    // (A copy, so that sp is as it was whatever comes next)
    OXTScriptPoint t_sp(sp);
    return t_sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_WILDCARD) == PS_NORMAL
        || t_sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_REGEX) == PS_NORMAL;
}

Parse_stat OXTMatches::parse(OXTScriptPoint& sp, Boolean the)
{
    initpoint(sp);

    if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_WILDCARD) == PS_NORMAL)
        m_mode = MA_WILDCARD;
    else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_REGEX) == PS_NORMAL)
        m_mode = MA_REGEX;
    else
    {
        // (OXTScriptPoint::parseexp has seen one: OXTMatches::isahead)
        sp.adderror(PE_EXPRESSION_NOTFACT);
        return PS_ERROR;
    }

    // "pattern" may follow, as after "filter ... with regex"
    sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_PATTERN);

    return PS_NORMAL;
}

void OXTMatches::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoStringRef t_left, t_right;
    bool t_result;

    if (!ctxt . EvalExprAsStringRef(left, EE_MATCHES_BADLEFT, &t_left)
            || !ctxt . EvalExprAsStringRef(right, EE_MATCHES_BADRIGHT, &t_right))
        return;

    if (m_mode == MA_REGEX)
    {
        // A bad pattern throws, as in matchText
        OXTStringsEvalMatchText(ctxt, *t_left, *t_right, nil, 0, t_result);
        if (ctxt . HasError())
            return;
    }
    else
        t_result = OXTStringWildcardMatch(*t_left, OXTRangeMake(0, OXTStringGetLength(*t_left)),
                                         *t_right, ctxt . GetStringComparisonType());

    OXTExecValueTraits<bool>::set(r_value, t_result);
}

// OXT-Beyond: "as a <kind>" (OXTAsType). Reads "a" or "an" and a kind from
// sp; whether they were there
static bool OXTAsTypeReadKind(OXTScriptPoint &sp, OXTAsType::Kind &r_kind)
{
    Symbol_type t_type;
    if (sp . next(t_type) != PS_NORMAL || t_type != ST_ID ||
            !(sp . token_is_cstring("a") || sp . token_is_cstring("an")))
        return false;

    if (sp . next(t_type) != PS_NORMAL || t_type != ST_ID)
        return false;

    if (sp . token_is_cstring("array"))
        r_kind = OXTAsType::kKindArray;
    else if (sp . token_is_cstring("sequence"))
        r_kind = OXTAsType::kKindSequence;
    else if (sp . token_is_cstring("dictionary"))
        r_kind = OXTAsType::kKindDictionary;
    else if (sp . token_is_cstring("name"))
        r_kind = OXTAsType::kKindName;
    else if (sp . token_is_cstring("string"))
        r_kind = OXTAsType::kKindString;
    else if (sp . token_is_cstring("number"))
        r_kind = OXTAsType::kKindNumber;
    else if (sp . token_is_cstring("integer"))
        r_kind = OXTAsType::kKindInteger;
    else if (sp . token_is_cstring("boolean"))
        r_kind = OXTAsType::kKindBoolean;
    else if (sp . token_is_cstring("binary"))
    {
        if (sp . next(t_type) != PS_NORMAL || t_type != ST_ID ||
                !sp . token_is_cstring("string"))
            return false;
        r_kind = OXTAsType::kKindBinaryString;
    }
    else
        return false;

    return true;
}

bool OXTAsType::isahead(OXTScriptPoint& sp)
{
    if (!sp . token_is_cstring("as"))
        return false;

    // (A copy, so that sp is as it was whatever comes next)
    OXTScriptPoint t_sp(sp);
    Kind t_kind;
    return OXTAsTypeReadKind(t_sp, t_kind);
}

Parse_stat OXTAsType::parse(OXTScriptPoint& sp, Boolean the)
{
    initpoint(sp);

    if (!OXTAsTypeReadKind(sp, m_kind))
    {
        // (OXTScriptPoint::parseexp has seen one: OXTAsType::isahead)
        sp.adderror(PE_EXPRESSION_NOTFACT);
        return PS_ERROR;
    }

    return PS_BREAK;
}

// An array with the given mark: a copy of an array, or, of an empty value,
// an empty array; false (and nothing thrown) where the value is neither
static bool OXTAsTypeMarkArray(OXTValueRef p_value, OXTArrayKindMark p_mark, OXTArrayRef &r_array, bool &r_is_array)
{
    OXTArrayRef t_array;
    if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray)
        t_array = static_cast<OXTArrayRef>(p_value);
    else if (OXTValueIsEmpty(p_value))
        t_array = kOXTEmptyArray;
    else
    {
        r_is_array = false;
        return true;
    }

    r_is_array = true;
    return OXTArrayCopyWithKindMark(t_array, p_mark, r_array);
}

void OXTAsType::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    OXTAutoValueRef t_value;
    if (!ctxt . EvalExprAsValueRef(right, EE_AS_BADVALUE, &t_value))
        return;

    // Text from an array with elements would be empty, its elements lost
    bool t_text = m_kind == kKindName || m_kind == kKindString || m_kind == kKindBinaryString;
    if (t_text && OXTValueGetTypeCode(*t_value) == kOXTValueTypeCodeArray &&
            !OXTArrayIsEmpty(static_cast<OXTArrayRef>(*t_value)))
    {
        ctxt . LegacyThrow(EE_AS_NOTTEXT);
        return;
    }

    OXTAutoValueRef t_result;
    bool t_success = true;
    switch (m_kind)
    {
        case kKindArray:
        case kKindDictionary:
        case kKindSequence:
        {
            // A sequence's keys are 1 to N; an empty array is any kind
            if (m_kind == kKindSequence &&
                    OXTValueGetTypeCode(*t_value) == kOXTValueTypeCodeArray &&
                    !OXTArrayIsEmpty(static_cast<OXTArrayRef>(*t_value)) &&
                    !OXTArrayIsSequence(static_cast<OXTArrayRef>(*t_value)))
            {
                ctxt . LegacyThrow(EE_AS_NOTSEQUENCE);
                return;
            }

            OXTArrayKindMark t_mark = kOXTArrayKindMarkNone;
            if (m_kind == kKindSequence)
                t_mark = kOXTArrayKindMarkSequence;
            else if (m_kind == kKindDictionary)
                t_mark = kOXTArrayKindMarkDictionary;

            OXTArrayRef t_array = nil;
            bool t_is_array = false;
            t_success = OXTAsTypeMarkArray(*t_value, t_mark, t_array, t_is_array);
            if (t_success && !t_is_array)
            {
                ctxt . LegacyThrow(m_kind == kKindSequence ? EE_AS_NOTSEQUENCE : EE_AS_NOTARRAY);
                return;
            }
            if (t_success)
                t_result . Give(t_array);
        }
        break;

        case kKindName:
        {
            OXTNameRef t_name;
            t_success = ctxt . ConvertToName(*t_value, t_name);
            if (t_success)
                t_result . Give(t_name);
        }
        break;

        case kKindString:
        {
            OXTStringRef t_string;
            t_success = ctxt . ConvertToString(*t_value, t_string);
            if (t_success)
                t_result . Give(t_string);
        }
        break;

        case kKindBinaryString:
        {
            OXTDataRef t_data;
            t_success = ctxt . ConvertToData(*t_value, t_data);
            if (t_success)
                t_result . Give(t_data);
        }
        break;

        case kKindNumber:
        case kKindInteger:
        {
            OXTNumberRef t_number;
            if (!ctxt . ConvertToNumber(*t_value, t_number))
            {
                ctxt . LegacyThrow(m_kind == kKindNumber ? EE_AS_NOTNUMBER : EE_AS_NOTINTEGER);
                return;
            }
            if (m_kind == kKindNumber)
            {
                t_result . Give(t_number);
                break;
            }

            // A whole number that fits an integer, as "is an integer" asks
            real64_t t_real = OXTNumberFetchAsReal(t_number);
            OXTValueRelease(t_number);
            if (!(t_real == floor(t_real)) ||
                    t_real < INTEGER_MIN || t_real > INTEGER_MAX)
            {
                ctxt . LegacyThrow(EE_AS_NOTINTEGER);
                return;
            }
            t_success = OXTNumberCreateWithInteger(static_cast<integer_t>(t_real), t_number);
            if (t_success)
                t_result . Give(t_number);
        }
        break;

        case kKindBoolean:
        {
            OXTBooleanRef t_boolean;
            if (!ctxt . ConvertToBoolean(*t_value, t_boolean))
            {
                ctxt . LegacyThrow(EE_AS_NOTBOOLEAN);
                return;
            }
            t_result . Give(t_boolean);
        }
        break;
    }

    if (!t_success)
    {
        ctxt . Throw();
        return;
    }

    OXTExecValueTraits<OXTValueRef>::set(r_value, t_result . Take());
}

///////////////////////////////////////////////////////////////////////////////
//
//  Numeric operators
//

// MW-2007-07-03: [[ Bug 5123 ]] - Strict array checking modification
// MW-2007-07-03: [[ Bug 5123 ]] - Strict array checking modification
//   Here the left or right can be an array or number so we use 'tona'.
void OXTMinus::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: the compiled tier (operator.h)
    if (OXTCompiledExpressionMayRun(m_compiled) &&
        OXTCompiledExpressionEval(ctxt, this, false, m_compiled, r_value))
        return;
    
    OXTExecValue t_left, t_right;

    if (left == nil)
    {
        OXTExecValueTraits<double>::set(t_left, 0.0);
    }
    else if (left -> eval_ctxt(ctxt, t_left), ctxt . HasError()
             || !ctxt . ConvertToNumberOrArray(t_left))
    {
        ctxt . LegacyThrow(EE_MINUS_BADLEFT);
        return;
    }

    if (right -> eval_ctxt(ctxt, t_right), ctxt . HasError()
            || !ctxt . ConvertToNumberOrArray(t_right))
    {
        ctxt . LegacyThrow(EE_MINUS_BADRIGHT);
        OXTExecTypeRelease(t_left);
        return;
    }

    r_value . valueref_value = nil;
    if (t_left. type == kOXTExecValueTypeArrayRef)
    {
        if (t_right . type == kOXTExecValueTypeArrayRef)
            OXTMathEvalSubtractArrayFromArray(ctxt, t_left . arrayref_value, t_right . arrayref_value, r_value . arrayref_value);
        else
            OXTMathEvalSubtractNumberFromArray(ctxt, t_left . arrayref_value, t_right . double_value, r_value . arrayref_value);
    }
    else
    {
        if (t_right . type == kOXTExecValueTypeArrayRef)
            ctxt . LegacyThrow(EE_MINUS_MISMATCH);
        else
            OXTMathEvalSubtract(ctxt, t_left . double_value, t_right . double_value, r_value . double_value);
    }

    if (!ctxt . HasError())
        r_value . type = t_left . type;
    
    OXTExecTypeRelease(t_left);
    OXTExecTypeRelease(t_right);
}

void OXTPow::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: 2^2^2^... is 2^(2^(2^...
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    OXTBinaryOperatorCtxt::eval_ctxt(ctxt, r_value);
}

///////////////////////////////////////////////////////////////////////////////
//
//  Miscellaneous operators
//

void OXTGrouping::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    // OXT-Beyond: 1+(1+(1+...
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    if (right != NULL)
    {
        if (!ctxt . EvaluateExpression(right, EE_GROUPING_BADRIGHT, r_value))
            return;
    }
    else
        ctxt . LegacyThrow(EE_GROUPING_BADRIGHT);
}

// OXT-Beyond: LiveCode 11's kinds of array, after "is [not] [strictly] a":
// "sequence" and "dictionary", and "numeric sequence" (not strictly). None
// is a word of the validation table, so that "x is sequence" with a
// variable of that name means what it did; each was an error here, and is
// read only where what holds it did not compile without it (OXTNewSyntax).
// Whether sp's next words are one; if so, sp is past them
static bool OXTIsReadArrayKind(OXTScriptPoint &sp, bool p_strictly, Is_validation &r_valid)
{
	// (A copy, so that sp is as it was if they are not)
	OXTScriptPoint t_sp(sp);
	Symbol_type t_type;
	if (t_sp.next(t_type) != PS_NORMAL || t_type != ST_ID)
		return false;

	Is_validation t_valid;
	uint32_t t_words = 1;
	if (t_sp.token_is_cstring("sequence"))
		t_valid = IV_SEQUENCE;
	else if (t_sp.token_is_cstring("dictionary"))
		t_valid = IV_DICTIONARY;
	else if (!p_strictly && t_sp.token_is_cstring("numeric") &&
			 t_sp.next(t_type) == PS_NORMAL && t_type == ST_ID &&
			 t_sp.token_is_cstring("sequence"))
	{
		t_valid = IV_NUMERIC_SEQUENCE;
		t_words = 2;
	}
	else
		return false;

	if (!OXTNewSyntax::Read())
		return false;

	while (t_words-- > 0)
		sp.next(t_type);
	r_valid = t_valid;
	return true;
}

Parse_stat OXTIs::parse(OXTScriptPoint &sp, Boolean the)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_UNOP, O_NOT) == PS_NORMAL)
		form = IT_NOT;
    if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_STRICTLY) == PS_NORMAL)
    {
        if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_NOTHING) == PS_NORMAL)
            valid = IV_UNDEFINED;
        else
        {
            if (sp.skip_token(SP_VALIDATION, TT_UNDEFINED, TT_UNDEFINED) != PS_NORMAL)
            {
	            sp.adderror(PE_ISSTRICTLY_NOAN);
                return PS_ERROR;
            }
            
            Is_validation t_kind;
            if (OXTIsReadArrayKind(sp, true, t_kind))
                valid = t_kind;
            else if (sp.skip_token(SP_SORT, TT_UNDEFINED, ST_BINARY) == PS_NORMAL)
            {
                if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_STRING) != PS_NORMAL)
                {
                    sp.adderror(PE_ISSTRICTLY_NOSTRING);
                    return PS_ERROR;
                }
                
                valid = IV_BINARY_STRING;
            }
            else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_NOTHING) == PS_NORMAL)
                valid = IV_UNDEFINED;
            else if (sp . skip_token(SP_VALIDATION, TT_UNDEFINED, IV_LOGICAL) == PS_NORMAL)
                valid = IV_LOGICAL;
            else if (sp . skip_token(SP_VALIDATION, TT_UNDEFINED, IV_ARRAY) == PS_NORMAL)
                valid = IV_ARRAY;
            else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_STRING) == PS_NORMAL)
                valid = IV_STRING;
            else if (sp . skip_token(SP_VALIDATION, TT_UNDEFINED, IV_INTEGER) == PS_NORMAL)
                valid = IV_INTEGER;
            else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_REAL) == PS_NORMAL)
                valid = IV_REAL;
            else
            {
                sp.adderror(PE_ISSTRICTLY_NOTYPE);
                return PS_ERROR;
            }
        }
            
        if (form != IT_NOT)
            form = IT_STRICTLY;
        else
            form = IT_NOT_STRICTLY;
        
        return PS_BREAK;
    }
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_IS_NORIGHT);
		return PS_ERROR;
	}
	if (type != ST_ID || sp.lookup(SP_FACTOR, te) != PS_NORMAL)
	{
		if (type != ST_ID || sp.lookup(SP_VALIDATION, te) != PS_NORMAL)
		{
			sp.backup();
			return PS_NORMAL;
		}
		if (te->which == IV_UNDEFINED)
		{
			Is_validation t_kind;
			if (OXTIsReadArrayKind(sp, false, t_kind))
			{
				valid = t_kind;
				return PS_BREAK;
			}

			if (sp.next(type) != PS_NORMAL)
			{
				sp.adderror(PE_IS_NOVALIDTYPE);
				return PS_ERROR;
			}
			if (type != ST_ID || sp.lookup(SP_VALIDATION, te) != PS_NORMAL)
			{
				sp.adderror(PE_IS_BADVALIDTYPE);
				return PS_ERROR;
			}
            
            valid = (Is_validation)te->which;
			
			// MERG-2013-06-24: [[ IsAnAsciiString ]] Parse 'is an ascii string'.
            if (te->which == IV_ASCII)
            {
				if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_STRING) != PS_NORMAL)
                {
                	sp.adderror(PE_IS_BADVALIDTYPE);
                    return PS_ERROR;
                }
            }
			
			return PS_BREAK;
		}
		else
			if (te->which == IV_AMONG)
			{
				sp.skip_token(SP_FACTOR, TT_THE);
				if (sp.next(type) != PS_NORMAL)
				{
					sp.adderror(PE_IS_NOVALIDTYPE);
					return PS_ERROR;
				}
				if (sp.lookup(SP_FACTOR, te) != PS_NORMAL
                    || te -> which == CT_ELEMENT
                    || (te->type != TT_CLASS
                        && (te->type != TT_FUNCTION || te->which != F_KEYS)))
				{
					sp.adderror(PE_IS_BADAMONGTYPE);
					return PS_ERROR;
				}
				
				if (te -> type == TT_FUNCTION && te -> which == F_KEYS)
					delimiter = CT_KEY;
				else if (te -> type == TT_CLASS)
					delimiter = (Chunk_term)te -> which;
				else
                    OXTUnreachableReturn(PS_ERROR);

				if (delimiter == CT_CHARACTER)
					if (form == IT_NOT)
						form = IT_NOT_IN;
					else
						form = IT_IN;
				else
					if (form == IT_NOT)
						form = IT_NOT_AMONG;
					else
						form = IT_AMONG;

				sp.skip_token(SP_FACTOR, TT_OF);

				// Support for 'is among the keys of the dragData'
				if (delimiter == CT_KEY)
				{
					if (sp . skip_token(SP_FACTOR, TT_THE) == PS_NORMAL)
					{
						Symbol_type t_type;
						const LT *t_te;
						if (sp . next(t_type) == PS_NORMAL)
						{
							if ((sp.lookup(SP_FACTOR, t_te) == PS_NORMAL
									&& (Properties(t_te->which) == P_DRAG_DATA
                                        || Properties(t_te->which) == P_CLIPBOARD_DATA
                                        || Properties(t_te->which) == P_RAW_CLIPBOARD_DATA
                                        || Properties(t_te->which) == P_RAW_DRAGBOARD_DATA
                                        || Properties(t_te->which) == P_FULL_CLIPBOARD_DATA
                                        || Properties(t_te->which) == P_FULL_DRAGBOARD_DATA)))
							{
								if (Properties(t_te -> which) == P_CLIPBOARD_DATA)
								{
									if (form == IT_NOT_AMONG)
										form = IT_NOT_AMONG_THE_CLIPBOARD_DATA;
									else
										form = IT_AMONG_THE_CLIPBOARD_DATA;
								}
                                else if (Properties(t_te -> which) == P_RAW_CLIPBOARD_DATA)
                                {
                                    if (form == IT_NOT_AMONG)
                                        form = IT_NOT_AMONG_THE_RAW_CLIPBOARD_DATA;
                                    else
                                        form = IT_AMONG_THE_RAW_CLIPBOARD_DATA;
                                }
                                else if (Properties(t_te -> which) == P_RAW_DRAGBOARD_DATA)
                                {
                                   if (form == IT_NOT_AMONG)
                                       form = IT_NOT_AMONG_THE_RAW_DRAGBOARD_DATA;
                                    else
                                        form = IT_AMONG_THE_RAW_DRAGBOARD_DATA;
                                }
                                else if (Properties(t_te -> which) == P_FULL_CLIPBOARD_DATA)
                                {
                                    if (form == IT_NOT_AMONG)
                                        form = IT_NOT_AMONG_THE_FULL_CLIPBOARD_DATA;
                                    else
                                        form = IT_AMONG_THE_FULL_CLIPBOARD_DATA;
                                }
                                else if (Properties(t_te -> which) == P_FULL_DRAGBOARD_DATA)
                                {
                                    if (form == IT_NOT_AMONG)
                                        form = IT_NOT_AMONG_THE_FULL_DRAGBOARD_DATA;
                                    else
                                        form = IT_AMONG_THE_FULL_DRAGBOARD_DATA;
                                }
								else /* if (Properties(te -> which) == P_DRAG_DATA) */
								{
									if (form == IT_NOT_AMONG)
										form = IT_NOT_AMONG_THE_DRAG_DATA;
									else
										form = IT_AMONG_THE_DRAG_DATA;
								}
								left = NULL;
								return PS_BREAK;
							}
							sp . backup();
						}
						sp . backup();
					}
				}
			}
			else
			{
				sp.adderror(PE_IS_NOVALIDTYPE);
				return PS_ERROR;
			}
		return PS_NORMAL;
	}
   	if (te->type == TT_IN)
	{
		rank = FR_COMPARISON;
		if (form == IT_NOT)
			form = IT_NOT_IN;
		else
			form = IT_IN;
	}
	else
		if (te->type == TT_FUNCTION && te->which == F_WITHIN)
		{
			if (form == IT_NOT)
				form = IT_NOT_WITHIN;
			else
				form = IT_WITHIN;
		}
		else
			sp.backup();
	return PS_NORMAL;
}

void OXTIs::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_value)
{
    bool t_result = false;
    
    // Implementation of 'is [ not ] strictly'
    if (form == IT_STRICTLY || form == IT_NOT_STRICTLY)
    {
        OXTAutoValueRef t_value;
        
        if (!ctxt . EvalExprAsValueRef(right, EE_IS_BADLEFT, &t_value))
            return;
        
        switch(valid)
        {
            case IV_UNDEFINED:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyNothing(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyNothing(ctxt, *t_value, t_result);
                break;
            case IV_LOGICAL:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyABoolean(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyABoolean(ctxt, *t_value, t_result);
                break;
            case IV_INTEGER:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyAnInteger(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyAnInteger(ctxt, *t_value, t_result);
                break;
            case IV_REAL:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyAReal(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyAReal(ctxt, *t_value, t_result);
                break;
            case IV_STRING:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyAString(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyAString(ctxt, *t_value, t_result);
                break;
            case IV_BINARY_STRING:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyABinaryString(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyABinaryString(ctxt, *t_value, t_result);
                break;
            case IV_ARRAY:
                if (form == IT_STRICTLY)
                    OXTEngineEvalIsStrictlyAnArray(ctxt, *t_value, t_result);
                else
                    OXTEngineEvalIsNotStrictlyAnArray(ctxt, *t_value, t_result);
                break;
            // OXT-Beyond: LiveCode 11's kinds of array (OXTIsReadArrayKind)
            case IV_SEQUENCE:
                OXTArraysEvalIsStrictlyASequence(ctxt, *t_value, t_result);
                if (form == IT_NOT_STRICTLY)
                    t_result = !t_result;
                break;
            case IV_DICTIONARY:
                OXTArraysEvalIsStrictlyADictionary(ctxt, *t_value, t_result);
                if (form == IT_NOT_STRICTLY)
                    t_result = !t_result;
                break;
			default:
				OXTUnreachable();
		}
        
        if (!ctxt . HasError())
            OXTExecValueTraits<bool>::set(r_value, t_result);
        
		return;
    }

    // OXT-Beyond: a script may say "is a a" or "is not an among", which names
    //   no type. It compiles, and has nothing to compare with: the first read a
    //   left operand that is not there, which ended the engine.
    if (valid == IV_AMONG ||
        (valid == IV_UNDEFINED && left == nullptr && (form == IT_NORMAL || form == IT_NOT)))
    {
        ctxt . LegacyThrow(EE_IS_BADRIGHT);
        return;
    }

    // Implementation of 'is a <type>'
    if (valid != IV_UNDEFINED)
    {
        OXTAutoValueRef t_value;

        if (!ctxt . EvalExprAsValueRef(right, EE_IS_BADLEFT, &t_value))
            return;

        switch (valid)
        {
        case IV_ARRAY:
            if (form == IT_NORMAL)
                OXTArraysEvalIsAnArray(ctxt, *t_value, t_result);
            else
                OXTArraysEvalIsNotAnArray(ctxt, *t_value, t_result);
            break;
        case IV_COLOR:
            if (form == IT_NORMAL)
                OXTGraphicsEvalIsAColor(ctxt, *t_value, t_result);
            else
                OXTGraphicsEvalIsNotAColor(ctxt, *t_value, t_result);
            break;
        case IV_DATE:
            if (form == IT_NORMAL)
                OXTDateTimeEvalIsADate(ctxt, *t_value, t_result);
            else
                OXTDateTimeEvalIsNotADate(ctxt, *t_value, t_result);
            break;
        case IV_INTEGER:
            if (form == IT_NORMAL)
                OXTMathEvalIsAnInteger(ctxt, *t_value, t_result);
            else
                OXTMathEvalIsNotAnInteger(ctxt, *t_value, t_result);
            break;
        case IV_NUMBER:
            if (form == IT_NORMAL)
                OXTMathEvalIsANumber(ctxt, *t_value, t_result);
            else
                OXTMathEvalIsNotANumber(ctxt, *t_value, t_result);
            break;
        case IV_LOGICAL:
            if (form == IT_NORMAL)
                OXTLogicEvalIsABoolean(ctxt, *t_value, t_result);
            else
                OXTLogicEvalIsNotABoolean(ctxt, *t_value, t_result);
            break;
        case IV_POINT:
            if (form == IT_NORMAL)
                OXTGraphicsEvalIsAPoint(ctxt, *t_value, t_result);
            else
                OXTGraphicsEvalIsNotAPoint(ctxt, *t_value, t_result);
            break;
        case IV_RECT:
            if (form == IT_NORMAL)
                OXTGraphicsEvalIsARectangle(ctxt, *t_value, t_result);
            else
                OXTGraphicsEvalIsNotARectangle(ctxt, *t_value, t_result);
            break;
        // MERG-2013-06-24: [[ IsAnAsciiString ]] Implementation for ascii string
        //   check.
        case IV_ASCII:
            if (form == IT_NORMAL)
                OXTStringsEvalIsAscii(ctxt, *t_value, t_result);
            else
                OXTStringsEvalIsNotAscii(ctxt, *t_value, t_result);
            break;
        // OXT-Beyond: LiveCode 11's kinds of array (OXTIsReadArrayKind)
        case IV_SEQUENCE:
            OXTArraysEvalIsASequence(ctxt, *t_value, t_result);
            if (form != IT_NORMAL)
                t_result = !t_result;
            break;
        case IV_DICTIONARY:
            OXTArraysEvalIsADictionary(ctxt, *t_value, t_result);
            if (form != IT_NORMAL)
                t_result = !t_result;
            break;
        case IV_NUMERIC_SEQUENCE:
            OXTArraysEvalIsANumericSequence(ctxt, *t_value, t_result);
            if (form != IT_NORMAL)
                t_result = !t_result;
            break;

		default:
			OXTUnreachable();
			break;
        }

        if (!ctxt . HasError())
            OXTExecValueTraits<bool>::set(r_value, t_result);

        return;
    }

    // Implementation of 'is'
    if (form == IT_NORMAL || form == IT_NOT)
    {
        OXTAutoValueRef t_left, t_right;

        if (!ctxt . EvalExprAsValueRef(left, EE_FACTOR_BADLEFT, &t_left)
                || !ctxt . EvalExprAsValueRef(right, EE_FACTOR_BADRIGHT, &t_right))
            return;

        if (form == IT_NORMAL)
            OXTLogicEvalIsEqualTo(ctxt, *t_left, *t_right, t_result);
        else
            OXTLogicEvalIsNotEqualTo(ctxt, *t_left, *t_right, t_result);
    }


    // The rest
    switch (form)
    {
    case IT_AMONG:
    case IT_NOT_AMONG:
        if (delimiter == CT_KEY)
        {
            OXTAutoArrayRef t_array;
            OXTNewAutoNameRef t_name;

            if (!ctxt . EvalExprAsNameRef(left, EE_IS_BADLEFT, &t_name))
                return;

            ctxt . TryToEvalExprAsArrayRef(right, EE_IS_BADRIGHT, &t_array);

            if (form == IT_AMONG)
                OXTArraysEvalIsAmongTheKeysOf(ctxt, *t_name, *t_array, t_result);
            else
                OXTArraysEvalIsNotAmongTheKeysOf(ctxt, *t_name, *t_array, t_result);
        }
        else if (delimiter == CT_BYTE)
        {
            OXTAutoDataRef t_left, t_right;
            
            if (!ctxt . EvalExprAsDataRef(left, EE_IS_BADLEFT, &t_left))
                return;

            if (!ctxt . EvalExprAsDataRef(right, EE_IS_BADRIGHT, &t_right))
                return;
            
            if (form == IT_AMONG)
                OXTStringsEvalIsAmongTheBytesOf(ctxt, *t_left, *t_right, t_result);
            else
                OXTStringsEvalIsNotAmongTheBytesOf(ctxt, *t_left, *t_right, t_result);
            break;
        }
        else
        {
            OXTAutoStringRef t_left, t_right;

            if (!ctxt . EvalExprAsStringRef(left, EE_IS_BADLEFT, &t_left))
                return;

            if (!ctxt . EvalExprAsStringRef(right, EE_IS_BADRIGHT, &t_right))
                return;

            switch (delimiter)
            {
            case CT_TOKEN:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheTokensOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheTokensOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_WORD:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheWordsOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheWordsOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_LINE:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheLinesOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheLinesOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_ITEM:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheItemsOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheItemsOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_PARAGRAPH:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheParagraphsOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheParagraphsOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_SENTENCE:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheSentencesOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheSentencesOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_TRUEWORD:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheTrueWordsOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheTrueWordsOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_CODEPOINT:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheCodepointsOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheCodepointsOf(ctxt, *t_left, *t_right, t_result);
                break;
            case CT_CODEUNIT:
                if (form == IT_AMONG)
                    OXTStringsEvalIsAmongTheCodeunitsOf(ctxt, *t_left, *t_right, t_result);
                else
                    OXTStringsEvalIsNotAmongTheCodeunitsOf(ctxt, *t_left, *t_right, t_result);
                break;

			default:
				OXTUnreachable();
				break;
            }
        }
        break;
    case IT_AMONG_THE_CLIPBOARD_DATA:
    case IT_NOT_AMONG_THE_CLIPBOARD_DATA:
    case IT_AMONG_THE_DRAG_DATA:
    case IT_NOT_AMONG_THE_DRAG_DATA:
    case IT_AMONG_THE_RAW_CLIPBOARD_DATA:
    case IT_NOT_AMONG_THE_RAW_CLIPBOARD_DATA:
    case IT_AMONG_THE_RAW_DRAGBOARD_DATA:
    case IT_NOT_AMONG_THE_RAW_DRAGBOARD_DATA:
    case IT_AMONG_THE_FULL_CLIPBOARD_DATA:
    case IT_NOT_AMONG_THE_FULL_CLIPBOARD_DATA:
    case IT_AMONG_THE_FULL_DRAGBOARD_DATA:
    case IT_NOT_AMONG_THE_FULL_DRAGBOARD_DATA:
        {
            OXTNewAutoNameRef t_right;

            if (!ctxt . EvalExprAsNameRef(right, EE_IS_BADLEFT, &t_right))
                return;

            if (form == IT_AMONG_THE_CLIPBOARD_DATA)
                OXTPasteboardEvalIsAmongTheKeysOfTheClipboardData(ctxt, *t_right, t_result);
            else if (form == IT_NOT_AMONG_THE_CLIPBOARD_DATA)
                OXTPasteboardEvalIsNotAmongTheKeysOfTheClipboardData(ctxt, *t_right, t_result);
            else if (form == IT_AMONG_THE_DRAG_DATA)
                OXTPasteboardEvalIsAmongTheKeysOfTheDragData(ctxt, *t_right, t_result);
            else if (form == IT_NOT_AMONG_THE_DRAG_DATA)
                OXTPasteboardEvalIsNotAmongTheKeysOfTheDragData(ctxt, *t_right, t_result);
            else if (form == IT_AMONG_THE_RAW_CLIPBOARD_DATA)
                OXTPasteboardEvalIsAmongTheKeysOfTheRawClipboardData(ctxt, *t_right, t_result);
            else if (form == IT_NOT_AMONG_THE_RAW_CLIPBOARD_DATA)
                OXTPasteboardEvalIsNotAmongTheKeysOfTheRawClipboardData(ctxt, *t_right, t_result);
            else if (form == IT_AMONG_THE_RAW_DRAGBOARD_DATA)
                OXTPasteboardEvalIsAmongTheKeysOfTheRawDragData(ctxt, *t_right, t_result);
            else if (form == IT_NOT_AMONG_THE_RAW_DRAGBOARD_DATA)
                OXTPasteboardEvalIsNotAmongTheKeysOfTheRawDragData(ctxt, *t_right, t_result);
            else if (form == IT_AMONG_THE_FULL_CLIPBOARD_DATA)
                OXTPasteboardEvalIsAmongTheKeysOfTheFullClipboardData(ctxt, *t_right, t_result);
            else if (form == IT_NOT_AMONG_THE_FULL_CLIPBOARD_DATA)
                OXTPasteboardEvalIsNotAmongTheKeysOfTheFullClipboardData(ctxt, *t_right, t_result);
            else if (form == IT_AMONG_THE_FULL_DRAGBOARD_DATA)
                OXTPasteboardEvalIsAmongTheKeysOfTheFullDragData(ctxt, *t_right, t_result);
            else if (form == IT_NOT_AMONG_THE_FULL_DRAGBOARD_DATA)
                OXTPasteboardEvalIsNotAmongTheKeysOfTheFullDragData(ctxt, *t_right, t_result);
            else
                OXTUnreachable();
        }
        break;
    case IT_IN:
    case IT_NOT_IN:
        {
            OXTAutoStringRef t_left, t_right;

            if (!ctxt . EvalExprAsStringRef(left, EE_IS_BADLEFT, &t_left))
                return;

            if (!ctxt . EvalExprAsStringRef(right, EE_IS_BADRIGHT, &t_right))
                return;

            if (form == IT_IN)
                OXTStringsEvalContains(ctxt, *t_right, *t_left, t_result);
            else
                OXTStringsEvalDoesNotContain(ctxt, *t_right, *t_left,t_result);
        }
        break;
    case IT_WITHIN:
    case IT_NOT_WITHIN:
        {
            OXTPoint t_point;
            OXTRectangle t_rectangle;

            if (!ctxt . EvalExprAsPoint(left, EE_IS_BADLEFT, t_point))
                return;

            if (!ctxt . EvalExprAsRectangle(right, EE_IS_BADRIGHT, t_rectangle))
                return;

            if (form == IT_WITHIN)
                OXTGraphicsEvalIsWithin(ctxt, t_point, t_rectangle, t_result);
            else
                OXTGraphicsEvalIsNotWithin(ctxt, t_point, t_rectangle, t_result);
        }
        break;
    default:
        break;
    }

    if (!ctxt . HasError())
        OXTExecValueTraits<bool>::set(r_value, t_result);
}

///////////////////////////////////////////////////////////////////////////////
//
//  OXT-Beyond: the compiled tier (operator.h)
//

// Each class's instructions, as its eval_ctxt works the value out

// A whole local variable or parameter of a handler, which eval_ctxt reads
// from handler -> getvar or handler -> getcontainer (fetchvar,
// fetchcontainer); never a global, a script local (which a parent script
// can hold), a deferred variable or an array's element
bool OXTVarref::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    if (handler == nullptr || ref != nullptr || dimensions != 0 || isscriptlocal)
        return false;
    
    return p_compiler . variable(handler, index, isparam, p_truth);
}

bool OXTLiteral::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    return p_compiler . literal(value, p_truth);
}

// The expression it holds, as it is (EvaluateExpression)
bool OXTGrouping::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    return right != nil && right -> compile(p_compiler, p_truth);
}

// A number: the left-hand side's less the right-hand side's, a missing
// left-hand side being 0 (a unary "-"), by OXTMathEvalSubtract's arithmetic
bool OXTMinus::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    return !p_truth && right != nil &&
            (left != nil ? left -> compile(p_compiler, false) : p_compiler . number(0.0)) &&
            right -> compile(p_compiler, false) &&
            p_compiler . compute(OXTMathEvalSubtract);
}

// True or false: the left-hand side's, and only if it is true the
// right-hand side's, as true or false (EvalExprAsNonStrictBool)
bool OXTAnd::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    uindex_t t_branch;
    if (!p_truth || left == nil || right == nil ||
        !left -> compile(p_compiler, true) ||
        !p_compiler . branch(false, t_branch) ||
        !right -> compile(p_compiler, true))
        return false;
    
    p_compiler . land(t_branch);
    return true;
}

// The same, but for the left-hand side's being false
bool OXTOr::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    uindex_t t_branch;
    if (!p_truth || left == nil || right == nil ||
        !left -> compile(p_compiler, true) ||
        !p_compiler . branch(true, t_branch) ||
        !right -> compile(p_compiler, true))
        return false;
    
    p_compiler . land(t_branch);
    return true;
}

// The opposite of the right-hand side's true or false
bool OXTNot::compile(OXTExpressionCompiler& p_compiler, bool p_truth)
{
    return p_truth && right != nil &&
            right -> compile(p_compiler, true) &&
            p_compiler . negate();
}

//////////

struct OXTCompiledExpression
{
    // Whether the program gives true or false, rather than a number
    bool truth;
    // The runs given up one after the other (OXTCompiledExpressionEval)
    uint8_t misses;
    // How many instructions there are
    uint16_t count;
    // The instructions, count of them
    OXTCompiledInstruction code[1];
};

OXTExpressionCompiler::OXTExpressionCompiler(void)
    : m_count(0),
      m_depth(0)
{
}

bool OXTExpressionCompiler::add(OXTCompiledOperation p_operation, uindex_t p_needs, int p_change, OXTCompiledInstruction*& r_instruction)
{
    // (p_needs is at least as many as p_change takes away)
    if (m_count == kMaxInstructions ||
        m_depth < p_needs ||
        (p_change > 0 && m_depth + uindex_t(p_change) > uindex_t(kMaxDepth)))
        return false;
    
    OXTCompiledInstruction& t_instruction = m_code[m_count++];
    OXTMemoryClear(&t_instruction, sizeof(t_instruction));
    t_instruction . operation = p_operation;
    if (p_change > 0)
        m_depth += uindex_t(p_change);
    else
        m_depth -= uindex_t(-p_change);
    
    r_instruction = &t_instruction;
    return true;
}

bool OXTExpressionCompiler::variable(OXTHandler *p_handler, uindex_t p_index, bool p_parameter, bool p_truth)
{
    OXTCompiledOperation t_operation;
    if (p_parameter)
        t_operation = p_truth ? kOXTCompiledParameterTruth : kOXTCompiledParameter;
    else
        t_operation = p_truth ? kOXTCompiledLocalTruth : kOXTCompiledLocal;
    
    OXTCompiledInstruction *t_instruction;
    if (!add(t_operation, 0, 1, t_instruction))
        return false;
    
    t_instruction -> handler = p_handler;
    t_instruction -> index = p_index;
    return true;
}

bool OXTExpressionCompiler::literal(OXTValueRef p_value, bool p_truth)
{
    OXTCompiledInstruction *t_instruction;
    
    // Where true or false is wanted, only the literals true and false
    // (OXTScriptPoint::lookupconstant), each its own answer
    if (p_truth)
    {
        if (p_value != kOXTTrue && p_value != kOXTFalse)
            return false;
        
        if (!add(kOXTCompiledTruth, 0, 1, t_instruction))
            return false;
        
        t_instruction -> number = p_value == kOXTTrue ? 1.0 : 0.0;
        return true;
    }
    
    // A number (pi, infinity), whose number is known now and for good; or
    // text (a number written in the script, a constant's value, a string),
    // whose known number a run reads, as OXTExecTypeFetchKnownNumber does,
    // as a text's known number can be learnt, and set again, after this
    // (OXTStringSetNumericValue)
    OXTCompiledOperation t_operation;
    switch (OXTValueGetTypeCode(p_value))
    {
        case kOXTValueTypeCodeNumber:
            t_operation = kOXTCompiledLiteralNumber;
            break;
        case kOXTValueTypeCodeName:
        case kOXTValueTypeCodeString:
            t_operation = kOXTCompiledLiteralText;
            break;
        default:
            return false;
    }
    
    // A literal's text never changes, and empty text is no known number
    // (OXTExecTypeFetchKnownNumber), so empty text is never compiled and a
    // run need not ask its length
    OXTStringRef t_text = nil;
    if (t_operation == kOXTCompiledLiteralText)
    {
        if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeName)
            t_text = OXTNameGetString(static_cast<OXTNameRef>(p_value));
        else
            t_text = static_cast<OXTStringRef>(p_value);
        if (OXTStringGetLength(t_text) == 0)
            return false;
    }
    
    if (!add(t_operation, 0, 1, t_instruction))
        return false;
    
    t_instruction -> literal = p_value;
    if (t_operation == kOXTCompiledLiteralNumber)
        t_instruction -> number = OXTNumberFetchAsReal(static_cast<OXTNumberRef>(p_value));
    else
        t_instruction -> text = t_text;
    return true;
}

bool OXTExpressionCompiler::number(real64_t p_number)
{
    OXTCompiledInstruction *t_instruction;
    if (!add(kOXTCompiledNumber, 0, 1, t_instruction))
        return false;
    
    t_instruction -> number = p_number;
    return true;
}

bool OXTExpressionCompiler::compute(void (*p_eval)(OXTExecContext&, real64_t, real64_t, real64_t&))
{
    OXTMathComputeFunction t_compute;
    t_compute = OXTMathComputeFunctionFor(p_eval);
    if (t_compute == nil)
        return false;
    
    OXTCompiledInstruction *t_instruction;
    if (!add(kOXTCompiledCompute, 2, -1, t_instruction))
        return false;
    
    t_instruction -> compute = t_compute;
    return true;
}

bool OXTExpressionCompiler::compare(bool (*p_compare)(real64_t, real64_t))
{
    OXTCompiledInstruction *t_instruction;
    if (!add(kOXTCompiledCompare, 2, -1, t_instruction))
        return false;
    
    t_instruction -> compare = p_compare;
    return true;
}

bool OXTExpressionCompiler::negate(void)
{
    OXTCompiledInstruction *t_instruction;
    return add(kOXTCompiledNot, 1, 0, t_instruction);
}

// The left-hand side's truth is the answer if the branch is taken, so it
// stays; if not, it goes, and the right-hand side's takes its place
bool OXTExpressionCompiler::branch(bool p_or, uindex_t& r_branch)
{
    OXTCompiledInstruction *t_instruction;
    if (!add(p_or ? kOXTCompiledOr : kOXTCompiledAnd, 1, -1, t_instruction))
        return false;
    
    r_branch = m_count - 1;
    return true;
}

void OXTExpressionCompiler::land(uindex_t p_branch)
{
    m_code[p_branch] . index = m_count;
}

OXTCompiledExpression *OXTExpressionCompiler::finish(bool p_truth)
{
    if (m_count == 0 || m_depth != 1)
        return nil;
    
    OXTCompiledExpression *t_program;
    if (!OXTMemoryAllocate(sizeof(OXTCompiledExpression) + (m_count - 1) * sizeof(OXTCompiledInstruction), t_program))
        return nil;
    
    t_program -> truth = p_truth;
    t_program -> misses = 0;
    t_program -> count = m_count;
    OXTMemoryCopy(t_program -> code, m_code, m_count * sizeof(OXTCompiledInstruction));
    return t_program;
}

//////////

// The number in p_value, a variable's or a literal's, if the tree would
// read it as that same number: what OXTExecTypeFetchKnownNumber knows a
// number to be, ConvertToNumberOrArray makes that number of (ConvertToReal
// reads a number, and text's known number, as it is), and a comparison
// takes it as a number. r_ref is the value it is in, if the value is a
// valueref, for the comparisons (which leave one value on both sides to
// EvalMethod).
static inline bool OXTCompiledTakeNumber(const OXTExecValue& p_value, real64_t& r_number, const void*& r_ref)
{
    if (p_value . type == kOXTExecValueTypeDouble)
    {
        r_number = p_value . double_value;
        r_ref = nil;
        return true;
    }
    
    if (!OXTExecTypeFetchKnownNumber(p_value, r_number))
        return false;
    
    r_ref = OXTExecTypeIsValueRef(p_value . type) ? p_value . valueref_value : nil;
    return true;
}

// Whether p_value is true or false itself, which is its own answer where
// true or false is wanted (EvalExprAsNonStrictBool); r_truth 1 or 0
static inline bool OXTCompiledTakeTruth(const OXTExecValue& p_value, real64_t& r_truth)
{
    if (p_value . type == kOXTExecValueTypeBool)
    {
        r_truth = p_value . bool_value ? 1.0 : 0.0;
        return true;
    }
    
    if (OXTExecTypeIsValueRef(p_value . type) &&
        (p_value . valueref_value == kOXTTrue || p_value . valueref_value == kOXTFalse))
    {
        r_truth = p_value . valueref_value == kOXTTrue ? 1.0 : 0.0;
        return true;
    }
    
    return false;
}

// The variable a parameter is, if eval_ctxt would read the whole of it
// (OXTContainer::eval_ctxt) and reading it is all there is to it: not an
// array's element passed by reference, and not a variable that is
// computed or kept in step with something else (the message box, the
// environment), as one passed by reference can be
static inline OXTVariable *OXTCompiledParameterVariable(const OXTCompiledInstruction& p_instruction)
{
    OXTContainer *t_container;
    t_container = p_instruction . handler -> getcontainer(p_instruction . index, True);
    if (t_container == nil || !t_container -> iswhole())
        return nil;
    
    OXTVariable *t_variable;
    t_variable = t_container -> getvar();
    if (t_variable == nil || !t_variable -> isplain() || t_variable -> isdeferred())
        return nil;
    
    return t_variable;
}

// Run p_program, giving its value in r_value, or give the run up, leaving
// r_value as it was
static inline bool OXTCompiledExpressionRun(OXTExecContext& ctxt, const OXTCompiledExpression *p_program, OXTExecValue& r_value)
{
    real64_t t_values[OXTExpressionCompiler::kMaxDepth];
    const void *t_refs[OXTExpressionCompiler::kMaxDepth];
    uindex_t t_depth = 0;
    
    const OXTCompiledInstruction *t_code = p_program -> code;
    uindex_t t_count = p_program -> count;
    uindex_t t_at = 0;
    while (t_at < t_count)
    {
        const OXTCompiledInstruction& t_instruction = t_code[t_at++];
        switch (t_instruction . operation)
        {
            case kOXTCompiledLocal:
                if (!OXTCompiledTakeNumber(t_instruction . handler -> getvar(t_instruction . index, False) -> peekexecvalue(),
                                          t_values[t_depth], t_refs[t_depth]))
                    return false;
                t_depth++;
                break;
                
            case kOXTCompiledParameter:
            {
                OXTVariable *t_variable;
                t_variable = OXTCompiledParameterVariable(t_instruction);
                if (t_variable == nil ||
                    !OXTCompiledTakeNumber(t_variable -> peekexecvalue(), t_values[t_depth], t_refs[t_depth]))
                    return false;
                t_depth++;
            }
            break;
                
            case kOXTCompiledLocalTruth:
                if (!OXTCompiledTakeTruth(t_instruction . handler -> getvar(t_instruction . index, False) -> peekexecvalue(),
                                         t_values[t_depth]))
                    return false;
                t_refs[t_depth++] = nil;
                break;
                
            case kOXTCompiledParameterTruth:
            {
                OXTVariable *t_variable;
                t_variable = OXTCompiledParameterVariable(t_instruction);
                if (t_variable == nil ||
                    !OXTCompiledTakeTruth(t_variable -> peekexecvalue(), t_values[t_depth]))
                    return false;
                t_refs[t_depth++] = nil;
            }
            break;
                
            case kOXTCompiledLiteralNumber:
                // As OXTLiteral::eval_ctxt gives it, a valueref
                t_values[t_depth] = t_instruction . number;
                t_refs[t_depth++] = t_instruction . literal;
                break;
                
            case kOXTCompiledLiteralText:
                // What OXTExecTypeFetchKnownNumber reads of a name or a string
                // (never empty: OXTExpressionCompiler::literal)
                if (!OXTStringGetNumericValue(t_instruction . text, t_values[t_depth]))
                    return false;
                t_refs[t_depth++] = t_instruction . literal;
                break;
                
            case kOXTCompiledNumber:
            case kOXTCompiledTruth:
                t_values[t_depth] = t_instruction . number;
                t_refs[t_depth++] = nil;
                break;
                
            case kOXTCompiledCompute:
            {
                // The result is a number the tree makes (OXTExecValueTraits<double>)
                OXTAssert(t_depth >= 2);
                t_depth--;
                real64_t& t_left = t_values[t_depth - 1];
                if (!t_instruction . compute(ctxt, t_left, t_values[t_depth], t_left))
                    return false;
                t_refs[t_depth - 1] = nil;
            }
            break;
                
            case kOXTCompiledCompare:
            {
                // OXTComparisonOperatorCtxt::eval_ctxt compares two numbers
                // with EvalNumbersMethod but for one value on both sides
                // and a NAN on either, which it leaves to EvalMethod
                OXTAssert(t_depth >= 2);
                t_depth--;
                real64_t t_left = t_values[t_depth - 1];
                real64_t t_right = t_values[t_depth];
                if ((t_refs[t_depth - 1] != nil && t_refs[t_depth - 1] == t_refs[t_depth]) ||
                    std::isnan(t_left) || std::isnan(t_right))
                    return false;
                t_values[t_depth - 1] = t_instruction . compare(t_left, t_right) ? 1.0 : 0.0;
                t_refs[t_depth - 1] = nil;
            }
            break;
                
            case kOXTCompiledNot:
                OXTAssert(t_depth >= 1);
                t_values[t_depth - 1] = t_values[t_depth - 1] != 0.0 ? 0.0 : 1.0;
                break;
                
            case kOXTCompiledAnd:
                OXTAssert(t_depth >= 1);
                if (t_values[t_depth - 1] == 0.0)
                    t_at = t_instruction . index;
                else
                    t_depth--;
                break;
                
            case kOXTCompiledOr:
                OXTAssert(t_depth >= 1);
                if (t_values[t_depth - 1] != 0.0)
                    t_at = t_instruction . index;
                else
                    t_depth--;
                break;
        }
    }
    
    // A program leaves one value, its own (OXTExpressionCompiler takes no other)
    OXTAssert(t_depth == 1);
    if (p_program -> truth)
        OXTExecValueTraits<bool>::set(r_value, t_values[0] != 0.0);
    else
        OXTExecValueTraits<double>::set(r_value, t_values[0]);
    return true;
}

//////////

bool OXTcompiledexpressions = false;

// The environment is read once, as the engine starts, so that every script of
// a run is compiled alike, as the fast paths are (variable.cpp)
void OXTCompiledExpressionsInitialize(void)
{
    const char *t_compile = getenv("OXT_COMPILE");
    OXTcompiledexpressions = OXTfastpaths && t_compile != nullptr &&
            *t_compile != '\0' && strcmp(t_compile, "0") != 0;
}

// Marks an operator the tier does not compile, or no longer runs
// (OXTCompiledExpressionMayRun, operator.h)
OXTCompiledExpression OXTcompiledexpressionnever;

// The runs a program gives up one after the other before the tier gives it
// up: a run given up costs a few reads, and the tree runs anyway
enum { kOXTCompiledGiveUp = 255 };

bool OXTCompiledExpressionEval(OXTExecContext& ctxt, OXTExpression *p_root, bool p_truth, OXTCompiledExpression*& x_program, OXTExecValue& r_value)
{
    OXTCompiledExpression *t_program;
    t_program = x_program;
    if (t_program == nil)
    {
        OXTExpressionCompiler t_compiler;
        if (p_root -> compile(t_compiler, p_truth))
            t_program = t_compiler . finish(p_truth);
        if (t_program == nil)
            t_program = &OXTcompiledexpressionnever;
        x_program = t_program;
    }
    
    if (t_program == &OXTcompiledexpressionnever)
        return false;
    
    if (OXTCompiledExpressionRun(ctxt, t_program, r_value))
    {
        if (t_program -> misses != 0)
            t_program -> misses = 0;
        return true;
    }
    
    if (++t_program -> misses == kOXTCompiledGiveUp)
    {
        OXTMemoryDeallocate(t_program);
        x_program = &OXTcompiledexpressionnever;
    }
    return false;
}

void OXTCompiledExpressionRelease(OXTCompiledExpression *p_program)
{
    if (p_program != nil && p_program != &OXTcompiledexpressionnever)
        OXTMemoryDeallocate(p_program);
}
