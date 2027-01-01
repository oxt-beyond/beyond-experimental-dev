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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "scriptpt.h"

#include "exec-keywords.h"
#include "hndlrlst.h"
#include "handler.h"
#include "keywords.h"
#include "oxterror.h"
#include "oxtstring.h"
#include "util.h"
#include "newobj.h"
#include "variable.h"
#include "param.h"

#include "scriptresult.h"
#include "engine-settings.h"
#include "urlresult.h"

Parse_stat OXTGlobal::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	while (True)
	{
		Symbol_type type;
		Parse_stat stat = sp.next(type);
		if (stat == PS_EOL)
			return PS_NORMAL;
		const LT *te;
		OXTExpression *newfact = NULL;
		if (stat != PS_NORMAL || type != ST_ID
		        || sp.lookup(SP_FACTOR, te) != PS_NO_MATCH
		        || sp.lookupconstant(&newfact) == PS_NORMAL)
		{
			delete newfact;
			sp.adderror(PE_GLOBAL_BADNAME);
			return PS_ERROR;
		}

        // SN-2015-11-19: [[ Bug 16452 ]] We need to check whether a local
        // variable already exists at a script/handler level, to avoid shadowing
        bool t_shadowing;
        t_shadowing = false;

        OXTVarref* t_var;
        t_var = NULL;
		if (sp.gethandler() == NULL)
        {
            sp.gethlist() -> findvar(sp.gettoken_nameref(), false, &t_var);
            if (t_var == NULL || !OXTEngineScriptSettings() . explicit_variables)
                sp.gethlist()->newglobal(sp.gettoken_nameref());
            else
                t_shadowing = true;
        }
		else
        {
            sp.gethandler()->findvar(sp.gettoken_nameref(), &t_var);
            if (t_var == NULL || !OXTEngineScriptSettings() . explicit_variables)
                sp.gethandler()->newglobal(sp.gettoken_nameref());
            else
                t_shadowing = true;
        }

        // Clearup fetched var
        delete t_var;

        // In case we are shadowing a local variable, then we raise an error
        if (t_shadowing)
        {
            sp.adderror(PE_GLOBAL_SHADOW);
            return PS_ERROR;
        }

		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (type != ST_SEP)
			{
				sp.adderror(PE_STATEMENT_NOTSEP);
				return PS_ERROR;
			}
			break;
		case PS_EOL:
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_STATEMENT_NOTSEP);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

// OXT-Beyond: constant expressions. Whether the value of a constant, which
// sp is just before, is read as every engine before read it: one token, or
// a sign and a number, then the end of the line or a comma. Only where it
// is not, and more than one token follows the "=", is the value read as an
// expression (OXTLocaltoken::parse): every such declaration was an error
// ("not a separator", or "error in value string" after a sign), so every
// constant that compiled before has the value it had.
static bool OXTConstantIsOneValueRead(OXTScriptPoint &p_sp, bool &r_more);
static bool OXTConstantIsOneValue(OXTScriptPoint p_sp, bool &r_more)
{
	// Only a look ahead: an error the script point meets on the way (a
	// quote the line ends inside) is met again where the value is read
	OXTError t_errors;
	t_errors . copyfrom(*OXTperror);
	bool t_one = OXTConstantIsOneValueRead(p_sp, r_more);
	OXTperror -> copyfrom(t_errors);
	return t_one;
}

static bool OXTConstantIsOneValueRead(OXTScriptPoint &p_sp, bool &r_more)
{
	Symbol_type t_type;
	r_more = false;
	if (p_sp . next(t_type) != PS_NORMAL)
		return true;
	bool t_sign = t_type == ST_MIN || (t_type == ST_OP && p_sp . token_is_cstring("+"));
	Parse_stat t_stat = p_sp . next(t_type);
	if (t_stat == PS_EOL || t_stat == PS_EOF)
		return true;
	r_more = true;
	if (t_sign)
	{
		if (t_stat != PS_NORMAL || t_type != ST_NUM)
			return false;
		t_stat = p_sp . next(t_type);
		if (t_stat == PS_EOL || t_stat == PS_EOF)
			return true;
	}
	return t_stat == PS_NORMAL && t_type == ST_SEP;
}

// OXT-Beyond: script-level constants are found by name while a constant's
// expression is read (OXTScriptPoint::lookupconstant), so that "constant kB
// = kA & tab" may follow "constant kA = ..." outside a handler too. Only
// then: elsewhere at the script's top level a constant's name is free, as
// it always was ("local kA" after "constant kA = 1" compiles)
class OXTConstantExpressionScope
{
public:
	OXTConstantExpressionScope(OXTScriptPoint &sp)
		: m_sp(sp), m_was(sp . getconstantexpression())
	{
		m_sp . setconstantexpression(true);
	}
	~OXTConstantExpressionScope(void)
	{
		m_sp . setconstantexpression(m_was);
	}
private:
	OXTScriptPoint &m_sp;
	bool m_was;
};

static Parse_stat OXTConstantParseExpression(OXTScriptPoint &sp, OXTExpression *&r_exp)
{
	OXTConstantExpressionScope t_scope(sp);
	r_exp = nil;
	return sp . parseexp(False, False, &r_exp);
}

// OXT-Beyond: reads the expression of a constant ("constant kMsg = "a" &
// return & "b""), which sp is just before, and works it out, once, as the
// script is compiled: the value is r_value. The expression may use only
// what gives the same value wherever and whenever that is
// (OXTExpression::findnonstatic); a variable, a property, a handler, "the
// date" and the like are refused (PE_CONSTANT_NOTSTATIC), and so is a
// value that cannot be worked out (PE_CONSTANT_BADEXP: a division by zero,
// a function given what it does not take). What does not read as an
// expression at all is left to the old reading, which fails as it did,
// with the same error at the same place (PS_NO_MATCH, with sp and the
// errors as they were). The local properties are at
// their defaults (the itemDelimiter is comma, the numberFormat 0.######,
// caseSensitive false, ...), whatever the script that declares it sets, so
// that a constant has one value
// Whether the parse errors are not the p_before they were
static bool OXTConstantErrorsGrew(OXTError &p_before)
{
	OXTAutoStringRef t_before, t_now;
	if (!p_before . copyasstringref(&t_before) || !OXTperror -> copyasstringref(&t_now))
		return true;
	return !OXTStringIsEqualTo(*t_before, *t_now, kOXTStringOptionCompareExact);
}

static Parse_stat OXTConstantReadExpression(OXTScriptPoint &sp, OXTValueRef &r_value)
{
	OXTScriptPoint t_start(sp);
	OXTExpression *t_exp = nil;
	OXTError t_parse_errors;
	t_parse_errors . copyfrom(*OXTperror);

	// The syntax new in OXT-Beyond (a literal array, "matches", "as a") may
	// be read in it at the script's top level too, where no handler's
	// reading is tried again with it: this is no declaration that compiled
	// before (OXTNewSyntaxRetry)
	OXTNewSyntaxRetry t_retry(sp);
	Parse_stat t_stat = OXTConstantParseExpression(sp, t_exp);
	if (t_retry . Failed(t_stat) && t_retry . Again())
	{
		delete t_exp;
		t_stat = OXTConstantParseExpression(sp, t_exp);
		if (t_retry . Failed(t_stat))
		{
			delete t_exp;
			t_retry . Undo();
			t_stat = OXTConstantParseExpression(sp, t_exp);
		}
	}
	// (An expression parses up to an error the script point meets, a
	// quote the line ends inside for example, and so seems to have parsed,
	// with that error noted: that is no expression either)
	if (t_stat != PS_NORMAL || t_exp == nil || OXTConstantErrorsGrew(t_parse_errors))
	{
		delete t_exp;
		OXTperror -> copyfrom(t_parse_errors);
		sp . restore(t_start);
		return PS_NO_MATCH;
	}

	OXTExpression *t_part = t_exp -> findnonstatic();
	if (t_part != nil)
	{
		uint2 t_line, t_pos;
		t_part -> getpoint(t_line, t_pos);
		if (t_line == 0)
			t_start.adderror(PE_CONSTANT_NOTSTATIC);
		else
			sp.adderror(PE_CONSTANT_NOTSTATIC, t_line, t_pos);
		delete t_exp;
		return PS_ERROR;
	}

	// Worked out with the local properties at their defaults. An error
	// working it out is a compile error, and leaves no execution error
	// behind
	OXTError t_errors;
	t_errors . copyfrom(*OXTeerror);
	OXTExecContext t_ctxt(sp . getobj(), sp . gethlist(), sp . gethandler());
	OXTAutoValueRef t_value;
	bool t_worked = t_ctxt . EvalExprAsValueRef(t_exp, EE_CONSTANT_BADEXP, &t_value) &&
		!t_ctxt . HasError();
	OXTeerror -> copyfrom(t_errors);
	delete t_exp;

	// A value that holds no other: a constant is shared by everything that
	// uses it, as a literal is
	OXTAutoValueRef t_immutable;
	if (!t_worked || !OXTValueCopy(*t_value, &t_immutable))
	{
		t_start.adderror(PE_CONSTANT_BADEXP);
		return PS_ERROR;
	}

	r_value = t_immutable . Take();
	return PS_NORMAL;
}

Parse_stat OXTLocaltoken::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	while (True)
	{
		Symbol_type type;
		Parse_stat stat = sp.next(type);
		if (stat == PS_EOL)
			return PS_NORMAL;
		const LT *te;
		OXTExpression *newfact = NULL;
		if (stat != PS_NORMAL || type != ST_ID
		        || sp.lookup(SP_FACTOR, te) != PS_NO_MATCH
		        || sp.lookupconstant(&newfact) == PS_NORMAL)
		{
			delete newfact;
			sp.adderror(PE_LOCAL_BADNAME);
			return PS_ERROR;
		}

		OXTNewAutoNameRef t_token_name = sp . gettoken_nameref();

		// MW-2013-11-08: [[ RefactorIt ]] The 'it' variable is always present now,
		//   so there's no need to 'local it'. However, scripts do contain this so
		//   don't do a check for an existing var in this case.
		if (!OXTNameIsEqualToCaseless(*t_token_name, OXTN_it))
		{
			OXTExpression *e = NULL;
			OXTVarref *v = NULL;
			if (sp.gethandler() == NULL)
				if (constant)
					sp.gethlist()->findconstant(*t_token_name, &e);
				else
					sp.gethlist()->findvar(*t_token_name, false, &v);
			else
				if (constant)
					sp.gethandler()->findconstant(*t_token_name, &e);
				else
					sp.gethandler()->findvar(*t_token_name, &v);
			if (e != NULL || v != NULL)
			{
				sp.adderror(PE_LOCAL_SHADOW);
				delete v;
				delete e;
				return PS_ERROR;
			}
		}

		OXTVarref *tvar = NULL;
		OXTAutoValueRef init;
		bool initialised = false;
		bool t_has_init = sp.skip_token(SP_FACTOR, TT_BINOP, O_EQ) == PS_NORMAL;
		bool t_more = false;
		Parse_stat t_expression = PS_NO_MATCH;
		if (t_has_init && constant && !OXTConstantIsOneValue(sp, t_more) && t_more)
		{
			// OXT-Beyond: a constant whose value is an expression
			t_expression = OXTConstantReadExpression(sp, &init);
			if (t_expression == PS_ERROR)
				return PS_ERROR;
			if (t_expression == PS_NORMAL)
				initialised = true;
		}
		if (t_expression == PS_NORMAL)
		{
			// (init holds the expression's value)
		}
		else if (t_has_init)
		{
            // MW-2014-11-06: [[ Bug 3680 ]] If there is nothing after '=' it's an error.
			if (sp.next(type) != PS_NORMAL)
			{
				if (constant)
					sp.adderror(PE_CONSTANT_BADINIT);
				else
					sp.adderror(PE_LOCAL_BADINIT);
				return PS_ERROR;
			}
            
            // MW-2014-11-06: [[ Bug 3680 ]] We allow either - or + next, but only if the
            //   next token is a number.
			if (type == ST_MIN || (type == ST_OP && sp.token_is_cstring("+")))
			{
                bool t_is_minus = type == ST_MIN;
                // negative or positive initializer
				if (sp.next(type) != PS_NORMAL || type != ST_NUM)
				{
					if (constant)
						sp.adderror(PE_CONSTANT_BADINIT);
					else
						sp.adderror(PE_LOCAL_BADINIT);
					return PS_ERROR;
				}
                // PM-2015-01-30: [[ Bug 14439 ]] Make sure minus sign is not ignored when assigning value to var at declaration
                if (t_is_minus)
                {
                    if (!OXTStringFormat((OXTStringRef&)&init, "-%@", sp.gettoken_stringref()))
                    {
                        OXTperror->add(PE_OUTOFMEMORY, sp);
                        return PS_ERROR;
                    }
                }
                else
                {
                    /* Use the name form of the token to ensure initializers are
                     * always unique. */
                    init = sp.gettoken_nameref();
                }
			}
			else
            {
                // MW-2014-11-06: [[ Bug 3680 ]] If we are in explicit var mode, and the token
                //   is not a string literal or a number, then it must be a constant in the constant
                //   table that is the same as its token.
                if (OXTEngineScriptSettings() . explicit_variables && type == ST_ID)
                {
                    // If the unquoted literal is a recognised constant and the constant's value
                    // is identical (case-sensitively) to the value, it is fine to make it a literal.
                    if (sp . constantnameconvertstoconstantvalue())
                        type = ST_LIT;
                }
                
                // MW-2014-11-06: [[ Bug 3680 ]] If now, explicitvariables is on and we don't have a literal or
                //   a number, its an error.
                if (OXTEngineScriptSettings() . explicit_variables && type != ST_LIT && type != ST_NUM)
                {
					if (constant)
						sp.adderror(PE_CONSTANT_BADINIT);
					else
						sp.adderror(PE_LOCAL_BADINIT);
					return PS_ERROR;
                }
                
                /* Use the name form of the token to ensure initializers are
                 * always unique. */
                init = sp.gettoken_nameref();
            }

			initialised = true;
		}
		else if (constant)
			{
				sp.adderror(PE_CONSTANT_NOINIT);
				return PS_ERROR;
			}

		OXTAutoValueRef t_init_value;
		if (initialised)
			t_init_value = *init;
		else
			t_init_value = kOXTNull;

		if (sp.gethandler() == NULL)
		{
			if (constant)
				sp.gethlist()->newconstant(*t_token_name, *t_init_value);
			else if (sp.gethlist()->newvar(*t_token_name, *t_init_value, &tvar, initialised) != PS_NORMAL)
				{
					sp.adderror(PE_LOCAL_BADNAME);
					return PS_ERROR;
				}

		}
		else if (constant)
			sp.gethandler()->newconstant(*t_token_name, *t_init_value);
		else if (sp.gethandler()->newvar(*t_token_name, *t_init_value, &tvar) != PS_NORMAL)
				{
					sp.adderror(PE_LOCAL_BADNAME);
					return PS_ERROR;
				}

		delete tvar;

		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (type != ST_SEP)
			{
				sp.adderror(PE_STATEMENT_NOTSEP);
				return PS_ERROR;
			}
			break;
		case PS_EOL:
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_STATEMENT_NOTSEP);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

OXTIf::~OXTIf()
{
	delete cond;
	deletestatements(thenstatements);
	deletestatements(elsestatements);
}

Parse_stat OXTIf::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &cond) != PS_NORMAL)
	{
		sp.adderror(PE_IF_BADCONDITION);
		return PS_ERROR;
	}

	Symbol_type type;
	const LT *te;
	OXTStatement *curstatement = NULL;
	OXTStatement *newstatement = NULL;
	If_state state = IS_UNDEFINED;
	If_format format = IF_UNDEFINED;
	Boolean needstatement = False;

	while (True)
	{
		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (type == ST_DATA || sp.lookup(SP_COMMAND, te) != PS_NORMAL)
			{
				if (needstatement)
				{
					if (type == ST_ID)
						newstatement = new (nothrow) OXTComref(sp.gettoken_nameref());
					else if (type == ST_DATA)
						newstatement = OXTN_new_statement(S_ECHO);
					else
					{
						sp.adderror(PE_IF_NOTCOMMAND);
						return PS_ERROR;
					}
				}
				else
				{
					if (state == IS_UNDEFINED)
					{
						sp.adderror(PE_IF_NOTHEN);
						return PS_ERROR;
					}
					sp.backup();
					return PS_NORMAL;
				}
			}
			else
			{
				switch (te->type)
				{
				case TT_STATEMENT:
					if (needstatement)
					{
						newstatement = OXTN_new_statement(te->which);
						if (te->which == S_IF)
							m_has_if = true;
					}
					else
					{
						if (state == IS_UNDEFINED)
						{
							sp.adderror(PE_IF_NOTHEN);
							return PS_ERROR;
						}
						sp.backup();
						return PS_NORMAL;
					}
					break;
				case TT_THEN:
					state = IS_THEN;
					needstatement = True;
					continue;
				case TT_ELSE:
					state = IS_ELSE;
					needstatement = True;
					continue;
				case TT_END:
					if (needstatement)
					{
						if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_IF) != PS_NORMAL)
						{
							sp.adderror(PE_IF_WANTEDENDIF);
							return PS_ERROR;
						}
					}
					else
						sp.backup();
					return PS_NORMAL;
				default: /* token type */
					if (needstatement)
					{
						sp.adderror(PE_IF_WANTEDENDIF);
						return PS_ERROR;
					}
					sp.backup();
					return PS_NORMAL;
				}
			}
			break;
		case PS_EOL:
			switch (format)
			{
			case IF_UNDEFINED:
				if (state == IS_THEN)
					format = IF_MULTIPLE;
				else
					format = IF_SINGLE;
				break;
			case IF_ONELINE:
				if (state == IS_ELSE)
					return PS_NORMAL;
				format = IF_SINGLE;
				needstatement = False;
				break;
			case IF_SINGLE:
				if (state == IS_ELSE)
					format = IF_ELSEMULTIPLE;
				else
					format = IF_MULTIPLE;
				break;
			case IF_MULTIPLE:
				if (state == IS_ELSE)
					format = IF_ELSEMULTIPLE;
				break;
			case IF_ELSEMULTIPLE:
				break;
			}
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_IF_BADEOL);
				return PS_ERROR;
			}
			continue;
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_IF_BADTYPE);
			return PS_ERROR;
		}
		if (newstatement->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_IF_BADSTATEMENT);
			delete newstatement;
			return PS_ERROR;
		}
		switch (state)
		{
		case IS_THEN:
			if (thenstatements == NULL)
				thenstatements = curstatement = newstatement;
			else
			{
				OXTAssert(curstatement != NULL);
				curstatement->setnext(newstatement);
				curstatement = newstatement;
			}
			switch (format)
			{
			case IF_UNDEFINED:
				format = IF_ONELINE;
				needstatement = False;
				break;
			case IF_SINGLE:
				needstatement = False;
				break;
			case IF_MULTIPLE:
				break;
			default: // may be unreachable
				return PS_ERROR;
			}
			break;
		case IS_ELSE:
			if (elsestatements == NULL)
				elsestatements = curstatement = newstatement;
			else
			{
				OXTAssert(curstatement != NULL);
				curstatement->setnext(newstatement);
				curstatement = newstatement;
			}
			if (format != IF_ELSEMULTIPLE)
				return PS_NORMAL;
			break;
		case IS_UNDEFINED:
			sp.adderror(PE_IF_NOTHEN);
			delete newstatement;
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTIf::exec_ctxt(OXTExecContext &ctxt)
{
    // OXT-Beyond: (Only where there is an "if" in it: to ask takes a tenth of the time of a
    //   short one.)
    if (m_has_if && OXTExecIsTooDeep(ctxt))
        return;
    
    OXTKeywordsExecIf(ctxt, cond, thenstatements, elsestatements, line, pos);
}

uint4 OXTIf::linecount()
{
	return countlines(thenstatements) + countlines(elsestatements);
}

OXTRepeat::OXTRepeat()
{
	form = RF_FOREVER;
	startcond = NULL;
	endcond = NULL;
	loopvar = NULL;
	step = NULL;
	statements = NULL;
	m_fast_counter = false;
}

OXTRepeat::~OXTRepeat()
{
	delete startcond;
	delete endcond;
	delete loopvar;
	delete step;
	deletestatements(statements);
}

Parse_stat OXTRepeat::parse(OXTScriptPoint &sp)
{
	Parse_stat stat;
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.istoodeep())
		return PS_ERROR;
	if ((stat = sp.next(type)) != PS_NORMAL)
	{
		if (stat == PS_EOL)
		{
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_REPEAT_BADCONDEOL);
				return PS_ERROR;
			}
		}
		else
		{
			sp.adderror(PE_REPEAT_BADCONDTYPE);
			return PS_ERROR;
		}
	}
	else
		switch (stat)
		{
		case PS_NORMAL:
			if (sp.lookup(SP_REPEAT, te) != PS_NORMAL)
			{
				sp.backup();
				form = RF_FOR;
				if (sp.parseexp(False, True, &endcond) != PS_NORMAL)
				{
					sp.adderror(PE_REPEAT_BADCOND);
					return PS_ERROR;
				}
			}
			else
			{
				OXTExpression *newfact = NULL;
				switch (form = (Repeat_form)te->which)
				{
				case RF_FOREVER:
					break;
				case RF_FOR:
                {
                    // SN-2015-06-18: [[ Bug 15509 ]] repeat for <n> times
                    //  should get the whole line parsed, not only the <n> expr
                    //  Otherwise,
                    //      repeat for 4 garbage words that are not parsed
                    //          put "a"
                    //      end repeat
                    //  is parsed with no issue
                    bool t_is_for_each;
                    t_is_for_each = false;
					if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_EACH) == PS_NORMAL)
					{
						if (sp.next(type) != PS_NORMAL
						        || sp.lookup(SP_UNIT, te) != PS_NORMAL
						        || sp.next(type) != PS_NORMAL)
						{
							sp.adderror(PE_REPEAT_BADCOND);
							return PS_ERROR;
						}
						each = (File_unit)te->which;
						if (sp.lookupconstant(&newfact) == PS_NORMAL
						        || sp . findnewvar(sp.gettoken_nameref(), kOXTEmptyName, &loopvar) != PS_NORMAL)
						{
							delete newfact;
							sp.adderror(PE_REPEAT_BADWITHVAR);
							return PS_ERROR;
						}
						if (sp.skip_token(SP_FACTOR, TT_IN) != PS_NORMAL)
						{
							sp.adderror(PE_REPEAT_NOOF);
							return PS_ERROR;
                        }
                        
                        t_is_for_each = true;
					}
                    
                    // SN-2015-06-18: [[ Bug 15509 ]] Both 'repeat for each' and
                    //  'repeat for <expr> times' need an expression
                    if (sp.parseexp(False, True, &endcond) != PS_NORMAL)
                    {
                        sp.adderror(PE_REPEAT_BADCOND);
                        return PS_ERROR;
                    }
                    
                    //  SN-2015-06-18: [[ Bug 15509 ]] In case we have not
                    //  reached the end of the line after parsing the expression
                    //  we have two possibilies:
                    //    - in a 'repeat for each' loop, error
                    //    - in a 'repeat for x times', error only if the line
                    //      does not finish with 'times'
                    if (sp.next(type) != PS_EOL
                            && !(!t_is_for_each
                                 && sp.lookup(SP_REPEAT, te) == PS_NORMAL
                                 && te -> which == RF_TIMES
                                 && sp.next(type) == PS_EOL))
                    {
                        sp.adderror(PE_REPEAT_BADCOND);
                        return PS_ERROR;
                    }
                }
                    break;
				case RF_UNTIL:
                case RF_WHILE:
                    // SN-2015-06-17: [[ Bug 15509 ]] We should reach the end
                    //  of the line after having parsed the expression.
                    //  That mimics the behaviour of OXTIf::parse, where a <then>
                    //  is compulsary after the expression parsed (here, an EOL)
                    if (sp.parseexp(False, True, &endcond) != PS_NORMAL
                            || sp.next(type) != PS_EOL)
                    {
                        sp.adderror(PE_REPEAT_BADCOND);
                        return PS_ERROR;
                    }
					break;
				case RF_WITH:
					if (sp.next(type) != PS_NORMAL)
					{
						sp.adderror(PE_REPEAT_NOWITHVAR);
						return PS_ERROR;
					}
					if (sp.lookupconstant(&newfact) == PS_NORMAL
					        || sp.findnewvar(sp.gettoken_nameref(), kOXTEmptyName, &loopvar) != PS_NORMAL)
					{
						delete newfact;
						sp.adderror(PE_REPEAT_BADWITHVAR);
						return PS_ERROR;
					}
					// OXT-Beyond: the compile step (variable.h, OXTfastpaths): a
					// counter that is a whole local of the handler is read and
					// written directly while the loop runs
					// (OXTKeywordsExecRepeatWith).
					m_fast_counter = OXTfastpaths && loopvar -> islocal();
					if (sp.next(type) != PS_NORMAL)
					{
						sp.adderror(PE_REPEAT_NOEQUALS);
						return PS_ERROR;
					}
					if (sp.lookup(SP_FACTOR, te) != PS_NORMAL
					        || te->type != TT_BINOP || te->which != O_EQ)
					{
						sp.adderror(PE_REPEAT_NOTEQUALS);
						return PS_ERROR;
					}
					if (sp.parseexp(False, True, &startcond) != PS_NORMAL)
					{
						sp.adderror(PE_REPEAT_BADWITHSTARTEXP);
						return PS_ERROR;
					}
					if (sp.next(type) != PS_NORMAL)
					{
						sp.adderror(PE_REPEAT_NOWITHTO);
						return PS_ERROR;
					}
					if (sp.lookup(SP_FACTOR, te) != PS_NORMAL)
					{
						if (!sp.token_is_cstring("down"))
						{
							sp.adderror(PE_REPEAT_NOWITHTO);
							return PS_ERROR;
						}
						stepval = -1.0;
						if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL)
						{
							sp.adderror(PE_REPEAT_NODOWNTO);
							return PS_ERROR;
						}
					}
					else
						if (te->type != TT_TO)
						{
							sp.adderror(PE_REPEAT_NOTWITHTO);
							return PS_ERROR;
						}
						else
							stepval = 1.0;
					if (sp.parseexp(False, True, &endcond) != PS_NORMAL)
					{
						sp.adderror(PE_REPEAT_BADWITHENDEXP);
						return PS_ERROR;
					}
					if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_STEP) == PS_NORMAL)
                    {
                        if (sp.parseexp(False, True, &step) != PS_NORMAL)
                        {
                            sp.adderror(PE_REPEAT_BADWITHSTARTEXP);
                            return PS_ERROR;
                        }
                    }
                    else if (sp.next(type) != PS_EOL)
                    {
                        sp.adderror(PE_REPEAT_BADCOND);
                        return PS_ERROR;
                    }
					break;
				default: /* repeat form */
					fprintf(stderr, "Repeat: ERROR bad control form\n");
					return PS_ERROR;
				}
			}
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_REPEAT_BADFORMEOL);
				return PS_ERROR;
			}
			break;
		case PS_EOL:
			break;
		default: /* token type */
			sp.adderror(PE_REPEAT_BADFORMTYPE);
			return PS_ERROR;
		}

	OXTStatement *curstatement = NULL;
	OXTStatement *newstatement = NULL;
	while (True)
	{
		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (type == ST_DATA)
				newstatement = OXTN_new_statement(S_ECHO);
			else if (sp.lookup(SP_COMMAND, te) != PS_NORMAL)
			{
				if (type == ST_ID)
					newstatement = new (nothrow) OXTComref(sp.gettoken_nameref());
				else
				{
					sp.adderror(PE_REPEAT_NOTCOMMAND);
					return PS_ERROR;
				}
			}
			else
			{
				switch (te->type)
				{
				case TT_STATEMENT:
					newstatement = OXTN_new_statement(te->which);
					break;
				case TT_END:
					if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_REPEAT) != PS_NORMAL)
					{
						sp.adderror(PE_REPEAT_WANTEDENDREPEAT);
						return PS_ERROR;
					}
					return PS_NORMAL;
				default:
					sp.adderror(PE_REPEAT_BADSTATEMENT);
					return PS_ERROR;
				}
			}
			break;
		case PS_EOL:
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_REPEAT_WANTEDENDREPEAT);
				return PS_ERROR;
			}
			continue;
		default:
			sp.adderror(PE_REPEAT_BADTOKEN);
			return PS_ERROR;
		}
		if (newstatement->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_REPEAT_BADCOMMAND);
			delete newstatement;
			return PS_ERROR;
		}
		if (statements == NULL)
			statements = curstatement = newstatement;
		else
		{
			OXTAssert(curstatement != NULL);
			curstatement->setnext(newstatement);
			curstatement = newstatement;
		}
	}
	return PS_NORMAL;
}

void OXTRepeat::exec_ctxt(OXTExecContext& ctxt)
{
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    switch (form)
	{
        case RF_FOR:
            if (loopvar != nil)
                OXTKeywordsExecRepeatFor(ctxt, statements, endcond, loopvar, each, line, pos);
            else
                OXTKeywordsExecRepeatCount(ctxt, statements, endcond, line, pos);
            break;
        case RF_WITH:
            OXTKeywordsExecRepeatWith(ctxt, statements, step, startcond, endcond, loopvar, stepval, line, pos, m_fast_counter);
            break;
        case RF_FOREVER:
            OXTKeywordsExecRepeatForever(ctxt, statements, line, pos);
            break;
        case RF_UNTIL:
            OXTKeywordsExecRepeatUntil(ctxt, statements, endcond, line, pos);
            break;
        case RF_WHILE:
            OXTKeywordsExecRepeatWhile(ctxt, statements, endcond, line, pos);
            break;
        default:
            break;
    }
}

uint4 OXTRepeat::linecount()
{
	return countlines(statements);
}

Parse_stat OXTExit::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.next(type) != PS_NORMAL
	        || sp.lookup(SP_EXIT, te) != PS_NORMAL)
	{
        // PM-2014-04-14: [[Bug 12107]] Do this check to avoid a crash in LC server
		if (sp.gethandler() == nil || !sp.gethandler()->hasname(sp.gettoken_nameref()))
		{
			sp.adderror(PE_EXIT_BADDEST);
			return PS_ERROR;
		}
		exit = ES_EXIT_HANDLER;
	}
	else
		switch (te->which)
		{
		case ET_ALL:
			exit = ES_EXIT_ALL;
			break;
		case ET_REPEAT:
			exit = ES_EXIT_REPEAT;
			break;
		case ET_SWITCH:
			exit = ES_EXIT_SWITCH;
			break;
		case ET_TO:
			if (sp.next(type) != PS_NORMAL)
			{
				sp.adderror(PE_EXIT_NODEST);
				return PS_ERROR;
			}
			if (sp.lookup(SP_EXIT, te) != PS_NORMAL || te->which != ET_ALL)
			{
				sp.adderror(PE_EXIT_BADDEST);
				return PS_ERROR;
			}
			exit = ES_EXIT_ALL;
			break;
		}
	return PS_NORMAL;
}

void OXTExit::exec_ctxt(OXTExecContext& ctxt)
{
    OXTKeywordsExecExit(ctxt, exit);
}

uint4 OXTExit::linecount()
{
	return 0;
}

Parse_stat OXTNext::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_NEXT_NOREPEAT);
		return PS_ERROR;
	}
	if (sp.lookup(SP_EXIT, te) != PS_NORMAL || te->which != ET_REPEAT)
	{
		sp.adderror(PE_NEXT_NOTREPEAT);
		return PS_ERROR;
	}
	return PS_NORMAL;
}


void OXTNext::exec_ctxt(OXTExecContext& ctxt)
{
    OXTKeywordsExecNext(ctxt);
}

uint4 OXTNext::linecount()
{
	return 0;
}

Parse_stat OXTPass::parse(OXTScriptPoint &sp)
{
	Symbol_type type;

	initpoint(sp);
	// OXT-Beyond: in a server page's own text there is no handler, so nothing to pass. It
	// ended the engine.
	if (sp.next(type) != PS_NORMAL || sp.gethandler() == nil ||
		!sp.gethandler()->hasname(sp.gettoken_nameref()))
	{
		sp.adderror(PE_PASS_NOMESSAGE);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO) == PS_NORMAL)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			sp.adderror(PE_PASS_NOMESSAGE);
			return PS_ERROR;
		}
		all = True;
	}
	if (sp.gethandler() -> isprivate())
	{
		sp.adderror(PE_PRIVATE_BADPASS);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

uint4 OXTPass::linecount()
{
	return 0;
}

void OXTPass::exec_ctxt(OXTExecContext& ctxt)
{
	if (all)
		OXTKeywordsExecPassAll(ctxt);
	else
		OXTKeywordsExecPass(ctxt);
}

void OXTBreak::exec_ctxt(OXTExecContext& ctxt)
{
    OXTKeywordsExecBreak(ctxt);
}

uint4 OXTBreak::linecount()
{
	return 0;
}

OXTSwitch::~OXTSwitch()
{
	delete cond;
	while (ncases--)
		delete cases[ncases].value;
	OXTMemoryDeleteArray(cases);
	deletestatements(statements);
}

Parse_stat OXTSwitch::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.next(type) == PS_NORMAL)
	{
		sp.backup();
		if (sp.parseexp(False, True, &cond) != PS_NORMAL)
		{
			sp.adderror(PE_SWITCH_BADCONDITION);
			return PS_ERROR;
		}
	}
	else
		if (sp.skip_eol() != PS_NORMAL)
		{
			sp.adderror(PE_SWITCH_WANTEDENDSWITCH);
			return PS_ERROR;
		}
	index_t snum = 0;
	OXTStatement *curstatement = NULL;
	OXTStatement *newstatement = NULL;
	while (True)
	{
		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (type == ST_DATA)
				newstatement = OXTN_new_statement(S_ECHO);
			else if (sp.lookup(SP_COMMAND, te) != PS_NORMAL)
			{
				if (type == ST_ID)
					newstatement = new (nothrow) OXTComref(sp.gettoken_nameref());
				else
				{
					sp.adderror(PE_SWITCH_NOTCOMMAND);
					return PS_ERROR;
				}
			}
			else
			{
				switch (te->type)
				{
				case TT_STATEMENT:
					newstatement = OXTN_new_statement(te->which);
					break;
				case TT_CASE:
					// OXT-Beyond: (a switch can have more than 65,535 of them)
					if (!OXTMemoryExtendArray(ncases + 1, cases, ncases, m_case_room))
					{
						sp.adderror(PE_OUTOFMEMORY);
						return PS_ERROR;
					}
					cases[ncases - 1].offset = uindex_t(snum);
                    // SN-2015-06-16: [[ Bug 15509 ]] We should reach the end
                    //  of the line after having parsed the <case> expression.
                    //  That mimics the behaviour of OXTIf::parse, where a <then>
                    //  is compulsary after the expression parsed (here, an EOL)
                    if (sp.parseexp(False, True, &cases[ncases - 1].value) != PS_NORMAL
                            || sp.next(type) != PS_EOL)
					{
						sp.adderror(PE_SWITCH_BADCASECONDITION);
						return PS_ERROR;
					}
					continue;
				case TT_DEFAULT:
					defaultcase = snum;
					continue;
				case TT_END:
					if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_SWITCH) != PS_NORMAL)
					{
						sp.adderror(PE_SWITCH_WANTEDENDSWITCH);
						return PS_ERROR;
					}
					return PS_NORMAL;
				default: /* token type */
					sp.adderror(PE_SWITCH_BADCASECONDITION);
					return PS_ERROR;
				}
			}
			break;
		case PS_EOL:
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_SWITCH_WANTEDENDSWITCH);
				return PS_ERROR;
			}
			continue;
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_SWITCH_BADTYPE);
			return PS_ERROR;
		}
		if (newstatement->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_SWITCH_BADSTATEMENT);
			delete newstatement;
			return PS_ERROR;
		}
		if (statements == NULL)
			statements = curstatement = newstatement;
		else
		{
			OXTAssert(curstatement != NULL);
			curstatement->setnext(newstatement);
			curstatement = newstatement;
		}
		snum++;
	}
	return PS_NORMAL;
}

void OXTSwitch::exec_ctxt(OXTExecContext& ctxt)
{
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    OXTKeywordsExecSwitch(ctxt, cond, cases, ncases, defaultcase, statements, getline(), getpos());
}

uint4 OXTSwitch::linecount()
{
	return countlines(statements);
}

OXTThrowKeyword::~OXTThrowKeyword()
{
	delete error;
}

Parse_stat OXTThrowKeyword::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &error) != PS_NORMAL)
	{
		sp.adderror(PE_THROW_BADERROR);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTThrowKeyword::exec_ctxt(OXTExecContext& ctxt)
{
	OXTAutoStringRef t_error;
	if (!ctxt . EvalExprAsStringRef(error, EE_THROW_BADERROR, &t_error))
		return;
	
	OXTKeywordsExecThrow(ctxt, *t_error);
}

uint4 OXTThrowKeyword::linecount()
{
	return 0;
}

OXTTry::~OXTTry()
{
	deletestatements(trystatements);
	deletestatements(catchstatements);
	deletestatements(finallystatements);
	delete errorvar;
}

Parse_stat OXTTry::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.istoodeep())
		return PS_ERROR;
	Try_state state = TS_TRY;
	if (sp.skip_eol() != PS_NORMAL)
	{
		sp.adderror(PE_TRY_WANTEDENDTRY);
		return PS_ERROR;
	}
	OXTStatement *curstatement = NULL;
	OXTStatement *newstatement = NULL;
	while (True)
	{
		Symbol_type type;
		const LT *te;
		switch (sp.next(type))
		{
		case PS_NORMAL:
			if (type == ST_DATA)
				newstatement = OXTN_new_statement(S_ECHO);
			else if (sp.lookup(SP_COMMAND, te) != PS_NORMAL)
			{
				if (type == ST_ID)
					newstatement = new (nothrow) OXTComref(sp.gettoken_nameref());
				else
				{
					sp.adderror(PE_TRY_NOTCOMMAND);
					return PS_ERROR;
				}
			}
			else
			{
				Parse_stat stat;
				OXTExpression *newfact = NULL;
				switch (te->type)
				{
				case TT_STATEMENT:
					newstatement = OXTN_new_statement(te->which);
					break;
				case TT_CATCH:
					state = TS_CATCH;
					curstatement = NULL;
					stat = sp.next(type);
					if (errorvar != NULL || stat != PS_NORMAL || type != ST_ID
					        || sp.lookup(SP_FACTOR, te) != PS_NO_MATCH
					        || sp.lookupconstant(&newfact) == PS_NORMAL
					        || sp . findnewvar(sp.gettoken_nameref(), kOXTEmptyName, &errorvar) != PS_NORMAL)
					{
						delete newfact;
						sp.adderror(PE_LOCAL_BADNAME);
						return PS_ERROR;
					}
					continue;
				case TT_FINALLY:
					state = TS_FINALLY;
					curstatement = NULL;
					continue;
				case TT_END:
					if (sp.skip_token(SP_COMMAND, TT_STATEMENT, S_TRY) != PS_NORMAL)
					{
						sp.adderror(PE_TRY_WANTEDENDTRY);
						return PS_ERROR;
					}
					return PS_NORMAL;
				default: /* token type */
					sp.adderror(PE_TRY_BADSTATEMENT);
					return PS_ERROR;
				}
			}
			break;
		case PS_EOL:
			if (sp.skip_eol() != PS_NORMAL)
			{
				sp.adderror(PE_TRY_WANTEDENDTRY);
				return PS_ERROR;
			}
			continue;
		case PS_EOF:
			return PS_NORMAL;
		default:
			sp.adderror(PE_TRY_BADTYPE);
			return PS_ERROR;
		}
		if (newstatement->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_TRY_BADSTATEMENT);
			delete newstatement;
			return PS_ERROR;
		}
		if (curstatement != NULL)
		{
			curstatement->setnext(newstatement);
			curstatement = newstatement;
		}
		else
			switch (state)
			{
			case TS_TRY:
				trystatements = curstatement = newstatement;
				break;
			case TS_CATCH:
				catchstatements = curstatement = newstatement;
				break;
			case TS_FINALLY:
				finallystatements = curstatement = newstatement;
				break;
			}
	}
	return PS_NORMAL;
}

void OXTTry::exec_ctxt(OXTExecContext& ctxt)
{
    if (OXTExecIsTooDeep(ctxt))
        return;
    
    OXTKeywordsExecTry(ctxt, trystatements, catchstatements, finallystatements, errorvar, line, pos);
}

uint4 OXTTry::linecount()
{
	return countlines(trystatements) + countlines(catchstatements)
	       + countlines(finallystatements);
}

////////////////////////////////////////////////////////////////////////////////

OXTGet::~OXTGet()
{
	delete value;
}

Parse_stat OXTGet::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &value) != PS_NORMAL)
	{
		sp.adderror(PE_GET_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTGet::exec_ctxt(OXTExecContext& ctxt)
{
    OXTExecValue t_value;
    if (!ctxt . EvaluateExpression(value, EE_GET_BADEXP, t_value))
        return;

    ctxt . GiveValueToIt(t_value);
}

OXTReturn::~OXTReturn()
{
	delete source;
	delete extra_source;
}

Parse_stat OXTReturn::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
    
    if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_RETURN_BADEXP);
		return PS_ERROR;
	}
    
    if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) == PS_NORMAL)
    {
        if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_VALUE) == PS_NORMAL)
        {
            kind = kReturnValue;
        }
        else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_ERROR) == PS_NORMAL)
        {
            kind = kReturnError;
        }
        else
        {
            sp.adderror(PE_RETURN_BADFOR);
            return PS_ERROR;
        }
        
        // OXT-Beyond: (a server page's own text is in no handler)
        OXTHandler *t_handler;
        t_handler = sp.gethandler();
        if (t_handler == nil ||
            (t_handler->gettype() != HT_MESSAGE &&
             t_handler->gettype() != HT_FUNCTION))
        {
            sp.adderror(PE_RETURN_BADFORMINCONTEXT);
            return PS_ERROR;
        }
    }
    else if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
    {
        kind = kReturnWithUrlResult;
		if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_URL_RESULT) != PS_NORMAL ||
			sp.parseexp(False, True, &extra_source) != PS_NORMAL)
        {
            sp.adderror(PE_RETURN_BADEXP);
            return PS_ERROR;
        }
	}
        
	return PS_NORMAL;
}

// MW-2007-07-03: [[ Bug 4570 ]] - Using the return command now causes a
//   RETURN_HANDLER status rather than EXIT_HANDLER. This is used to not
//   clear the result in this case. (see OXTHandler::exec).
void OXTReturn::exec_ctxt(OXTExecContext &ctxt)
{
    // OXT-Beyond: the compile step's call protocol (OXT_FAST_PATHS). A plain
    //   "return" of a number keeps the number as it is, where it was made
    //   into a number value (OXTNumberCreateWithReal) to be put into the
    //   result. The result is a variable, and a variable that holds a number
    //   makes the same number value of it, with the same function, whenever
    //   a value is asked of it (OXTVariable::getvalueref), so whoever reads
    //   the result, as text or as a number, gets what it got. Anything else,
    //   and every other form of return, goes the way it went.
    if (OXTfastpaths && kind == kReturn)
    {
        OXTExecValue t_value;
        if (!ctxt . EvaluateExpression(source, EE_RETURN_BADEXP, t_value))
            return;

        if (t_value . type == kOXTExecValueTypeDouble)
            ctxt . SetTheResultToNumber(t_value . double_value);
        else
        {
            // As EvalExprAsValueRef converts what the expression gave
            OXTAutoValueRef t_value_ref;
            OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeValueRef, &(&t_value_ref));
            if (ctxt . HasError())
            {
                ctxt . LegacyThrow(EE_RETURN_BADEXP);
                return;
            }
            ctxt . SetTheResultToValue(*t_value_ref);
        }

        if (!ctxt . HasError())
            ctxt . SetIsReturnHandler();
        return;
    }

	OXTAutoValueRef t_result;

    if (!ctxt . EvalExprAsValueRef(source, EE_RETURN_BADEXP, &t_result))
        return;
	
    if (kind == kReturn)
    {
        ctxt . SetTheResultToValue(*t_result);
    }
    else if (kind == kReturnValue)
    {
        ctxt . SetTheReturnValue(*t_result);
    }
    else if (kind == kReturnError)
    {
        ctxt . SetTheReturnError(*t_result);
    }
    else if (kind == kReturnWithUrlResult)
    {
        OXTAutoValueRef t_extra_result;
        if (!ctxt . EvalExprAsValueRef(extra_source, EE_RETURN_BADEXP, &t_extra_result))
            return;
        
        ctxt . SetTheResultToValue(*t_result);
        if (!OXTUrlResultSet(*t_extra_result))
            ctxt . Throw();
    }

	if (!ctxt . HasError())
        ctxt . SetIsReturnHandler();
}

uint4 OXTReturn::linecount()
{
	return 0;
}

OXTHandref::OXTHandref(OXTNameRef inname)
    : name(inname)
{
    handler = nil;
    params = NULL;
    resolved = false;
    global_handler = false;
    container_count = 0;
}

OXTHandref::~OXTHandref()
{
    while (params != NULL)
    {
        OXTParameter *tmp = params;
        params = params->getnext();
        delete tmp;
    }
}

void OXTHandref::parse(void)
{
    if (params != nullptr)
    {
        container_count = params->count_containers();
    }
    
    if (OXTIsGlobalHandler(*name))
    {
        global_handler = true;
        resolved = true;
    }
}

void OXTHandref::exec(OXTExecContext& ctxt, uint2 line, uint2 pos, bool is_function)
{
    if (!resolved)
    {
        OXTKeywordsExecResolveCommandOrFunction(ctxt,
                                               *name,
                                               is_function,
                                               handler);
        resolved = true;
    }
    
    /* Attempt to allocate the number of containers needed for the call. */
    OXTContainer *t_containers = OXTContainer::createarray(container_count);
    if (t_containers == nullptr)
    {
        ctxt.LegacyThrow(EE_NO_MEMORY);
        return;
    }
    
    /* If the argument list is successfully evaluated, then do the function
     * execution. */
    if (OXTKeywordsExecSetupCommandOrFunction(ctxt,
                                             params,
                                             t_containers,
                                             line,
                                             pos,
                                             is_function))
    {
        OXTKeywordsExecCommandOrFunction(ctxt,
                                        handler,
                                        params,
                                        *name,
                                        line,
                                        pos,
                                        global_handler,
                                        is_function);
    }
    
    /* Clean up the evaluated argument list */
    OXTKeywordsExecTeardownCommandOrFunction(params);
    
    /* The arguments no longer refer to the containers, so release them. */
    OXTContainer::destroyarray(t_containers, container_count);
}

OXTComref::OXTComref(OXTNameRef n)
    : command(n)
{
}

OXTComref::~OXTComref(void)
{
}

Parse_stat OXTComref::parse(OXTScriptPoint &sp)
{
    initpoint(sp);
    if (getparams(sp, command.getparams()) != PS_NORMAL)
    {
        sp.adderror(PE_STATEMENT_BADPARAMS);
        return PS_ERROR;
    }
    
    command.parse();
    
    return PS_NORMAL;
}

void OXTComref::exec_ctxt(OXTExecContext& ctxt)
{
    /* Execute the command */
    
    // OXT-Beyond: a part of this function, as one takes less of the stack than two
    OXT_PART_OF_CALLS
    command.exec(ctxt, line, pos, false);
    
    /* If an error occurred, then we are done */
    
    if (ctxt.HasError())
    {
        return;
    }
    
    OXTScriptResultFinishCommand(ctxt);
}

OXTFuncref::OXTFuncref(OXTNameRef n)
    : function(n)
{
}

OXTFuncref::~OXTFuncref(void)
{
}

Parse_stat OXTFuncref::parse(OXTScriptPoint &sp, Boolean the)
{
    initpoint(sp);
    if (getparams(sp, function.getparams()) != PS_NORMAL)
    {
        sp.adderror(PE_FUNCTION_BADPARAMS);
        return PS_ERROR;
    }
    
    function.parse();
    
    return PS_NORMAL;
}

void OXTFuncref::eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
{
    // OXT-Beyond: f(f(f(...
    if (OXTExecIsTooDeepInAPage(ctxt))
        return;
    
    /* Execute the function */
    
    // OXT-Beyond: a part of this function (OXTComref::exec_ctxt)
    OXT_PART_OF_CALLS
    function.exec(ctxt, line, pos, true);
    
    /* If an error occurred, then we are done */

    if (ctxt.HasError())
    {
        return;
    }
    
    OXTScriptResultFinishFunction(ctxt, r_value);
}

////////////////////////////////////////////////////////////////////////////////
