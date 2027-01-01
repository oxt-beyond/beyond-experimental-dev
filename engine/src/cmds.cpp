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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "globals.h"
#include "currentstacks.h"

#include "handler.h"
#include "scriptpt.h"
#include "newobj.h"
#include "chunk.h"
#include "param.h"
#include "oxterror.h"
#include "property.h"
#include "object.h"
#include "button.h"
#include "field.h"
#include "image.h"
#include "card.h"
#include "eps.h"
#include "graphic.h"
#include "group.h"
#include "scrolbar.h"
#include "player.h"
#include "aclip.h"
#include "vclip.h"
#include "stack.h"
#include "uidc.h"
#include "dispatch.h"
#include "stacklst.h"
#include "sellst.h"
#include "undolst.h"
#include "util.h"
#include "date.h"
#include "printer.h"
#include "cmds.h"
#include "mode.h"
#include "osspec.h"
#include "hndlrlst.h"

#include "securemode.h"
#include "stacksecurity.h"

#include "license.h"

#ifdef _SERVER
#include "srvscript.h"
#endif

#include "exec.h"

OXTChoose::~OXTChoose()
{
	delete etool;
}

Parse_stat OXTChoose::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_CHOOSE_NOTOKEN);
		return PS_ERROR;
	}
	if (sp.lookup(SP_TOOL, te) != PS_NORMAL)
	{
		sp.backup();
		if (sp.parseexp(False, True, &etool) != PS_NORMAL)
		{
			sp.adderror(PE_CHOOSE_BADEXP);
			return PS_ERROR;
		}
		sp.skip_token(SP_TOOL, TT_END);
		return PS_NORMAL;
	}
	else
	{
		littool = (Tool)te->which;
		while (sp.skip_token(SP_TOOL, TT_TOOL) == PS_NORMAL)
			;
		sp.skip_token(SP_TOOL, TT_END);
	}
	return PS_NORMAL;
}

void OXTChoose::exec_ctxt(OXTExecContext &ctxt)
{
    OXTAutoStringRef t_string;
    if (!ctxt . EvalOptionalExprAsStringRef(etool, kOXTEmptyString, EE_CHOOSE_BADEXP, &t_string))
        return;
    
    OXTInterfaceExecChooseTool(ctxt, *t_string, littool);
}

OXTConvert::~OXTConvert()
{
	delete container;
	delete source;
}

Parse_stat OXTConvert::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	container = new (nothrow) OXTChunk(True);
	OXTScriptPoint tsp(sp);
	bool t_is_container;
	{
		OXTErrorsLocked t_locked;
		t_is_container = container->parse(sp, False) == PS_NORMAL;
	}
	if (!t_is_container)
	{
		sp = tsp;
		delete container;
		container = NULL;
		if (sp.parseexp(False, True, &source) != PS_NORMAL)
		{
			sp.adderror(PE_CONVERT_NOCONTAINER);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_FROM) == PS_NORMAL)
	{
		if (parsedtformat(sp, fform, fsform) != PS_NORMAL)
			return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL)
	{
		sp.adderror(PE_CONVERT_NOTO);
		return PS_ERROR;
	}
	if (parsedtformat(sp, pform, sform) != PS_NORMAL)
		return PS_ERROR;
	return PS_NORMAL;
}

Parse_stat OXTConvert::parsedtformat(OXTScriptPoint &sp, Convert_form &firstform,
                                    Convert_form &secondform)
{
	const LT *te;
	Symbol_type type;
	Boolean needformat = True;
	Convert_form localeform = CF_UNDEFINED;
	while (True)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			if (needformat)
			{
				sp.adderror(PE_CONVERT_NOFORMAT);
				return PS_ERROR;
			}
			else
				return PS_NORMAL;
		}
		if (sp.lookup(SP_CONVERT, te) != PS_NORMAL)
		{
			if (needformat)
			{
				sp.adderror(PE_CONVERT_NOTFORMAT);
				return PS_ERROR;
			}
			else
			{
				sp.backup();
				break;
			}
		}
		switch (te->which)
		{
		case CF_ABBREVIATED:
		case CF_SHORT:
		case CF_LONG:
		case CF_INTERNET:
			if (firstform == CF_UNDEFINED)
				firstform = (Convert_form)te->which;
			else
				secondform = (Convert_form)te->which;
			break;
		case CF_SYSTEM:
		case CF_ENGLISH:
			localeform = (Convert_form)te->which;
			break;
		// OXT-Beyond: HyperXTalk's "sql" or "sql date", a whole format of
		// its own (a short, long, english or system before it changes
		// nothing, as in HyperXTalk)
		case CF_SQL_DATE:
			firstform = CF_SQL_DATE;
			secondform = CF_UNDEFINED;
			sp.skip_token(SP_CONVERT, TT_CHUNK, CF_DATE);
			return PS_NORMAL;
		case CF_DATE:
		case CF_TIME:
			if (firstform == CF_UNDEFINED)
				firstform = (Convert_form)(te->which + 1 + localeform);
			else
				if (firstform > CF_INTERNET)
				{
					if (secondform == CF_UNDEFINED)
						secondform = (Convert_form)(te->which + 1 + localeform);
					else
					{
						uint2 dummy = secondform;
						dummy += te->which + localeform;
						secondform = (Convert_form)dummy;
					}
				}
				else
				{
					uint2 dummy = firstform;
					dummy += te->which + localeform;
					firstform = (Convert_form)dummy;
				}
			needformat = False;
			break;
		default:
			firstform = (Convert_form)te->which;
			return PS_NORMAL;
		}
		if (sp.skip_token(SP_FACTOR, TT_BINOP, O_AND) == PS_NORMAL)
		{
			if (needformat)
			{
				sp.adderror(PE_CONVERT_BADAND);
				return PS_ERROR;
			}
			else
				needformat = True;
		}
		else
			if (!needformat)
				break;
	}
	return PS_NORMAL;
}

void OXTConvert::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_input;
	OXTAutoStringRef t_output;
	OXTSamePlace t_same;
	if (container != NULL)
    {
        if (!t_same . Begin(ctxt, container) ||
            !ctxt . EvalExprAsStringRef(container, EE_CONVERT_CANTGET, &t_input))
            return;
    }
	else
	{
        if (!ctxt . EvalExprAsStringRef(source, EE_CONVERT_CANTGET, &t_input))
            return;
    }

	if (container == NULL)
        OXTDateTimeExecConvertIntoIt(ctxt, *t_input, fform, fsform, pform, sform);
	else
	{
		OXTDateTimeExecConvert(ctxt, *t_input, fform, fsform, pform, sform, &t_output);
        container -> set(ctxt, PT_INTO, *t_output);

        if (ctxt . HasError())
            ctxt . LegacyThrow(EE_CONVERT_CANTSET, *t_output);
	}
}

OXTDo::~OXTDo()
{
	delete source;
	delete alternatelang;
	delete widget;
}

Parse_stat OXTDo::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_DO_BADEXP);
		return PS_ERROR;
	}
	
	if (sp.skip_token(SP_FACTOR, TT_IN, PT_IN) == PS_NORMAL)
	{
		if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_BROWSER) == PS_NORMAL)
			browser = True;
		else if (sp.skip_token(SP_SUGAR, TT_UNDEFINED, SG_CALLER) == PS_NORMAL)
			caller = true;
		else
		{
			widget = new (nothrow) OXTChunk(False);
			if (widget->parse(sp, False) != PS_NORMAL)
			{
				sp.adderror(PE_DO_BADENV);
				return PS_ERROR;
			}
		}
		
		return PS_NORMAL;
	}
	
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AS) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &alternatelang) != PS_NORMAL)
		{
			sp.adderror(PE_DO_BADLANG);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTDo::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_script;
    if (!ctxt . EvalExprAsStringRef(source, EE_DO_BADEXP, &t_script))
        return;
    
	if (widget)
	{
		OXTObject *t_object;
		uint32_t t_parid;
		if (!widget->getobj(ctxt, t_object, t_parid, True) || t_object->gettype() != CT_WIDGET)
		{
			ctxt.LegacyThrow(EE_DO_BADWIDGETEXP);
			return;
		}
		
		OXTInterfaceExecDoInWidget(ctxt, *t_script, (OXTWidget*)t_object);
		return;
	}
	
    if (browser)
    {
        OXTLegacyExecDoInBrowser(ctxt, *t_script);
        return;        
    }
    
    if (alternatelang != NULL)
	{
        OXTAutoStringRef t_language;
        if (!ctxt . EvalExprAsStringRef(alternatelang, EE_DO_BADLANG, &t_language))
            return;
        
        OXTScriptingExecDoAsAlternateLanguage(ctxt, *t_script, *t_language);
        return;
	}
    
    if (debug)
	{
		OXTDebuggingExecDebugDo(ctxt, *t_script, line, pos);
        return;
	}
    
    // AL-2014-11-17: [[ Bug 14044 ]] Do in caller not implemented
    if (caller)
    {
        OXTEngineExecDoInCaller(ctxt, *t_script, line, pos);
        return;
    }

	OXTEngineExecDo(ctxt, *t_script, line, pos);
}

OXTDoMenu::~OXTDoMenu()
{
	delete source;
}

Parse_stat OXTDoMenu::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_DOMENU_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTDoMenu::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_option;
    if (!ctxt . EvalExprAsStringRef(source, EE_DOMENU_BADEXP, &t_option))
        return;
    
    OXTLegacyExecDoMenu(ctxt, *t_option);
}

OXTEdit::~OXTEdit()
{
	delete target;
    delete m_at;
}

Parse_stat OXTEdit::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY) != PS_NORMAL)
	{
		sp.adderror(PE_EDIT_NOSCRIPT);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_OF) != PS_NORMAL)
	{
		sp.adderror(PE_EDIT_NOOF);
		return PS_ERROR;
	}
	target = new (nothrow) OXTChunk(False);
	if (target->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_EDIT_NOTARGET);
		return PS_ERROR;
	}
    // MERG 2013-9-13: [[ EditScriptChunk ]] Added line and column
    if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &m_at) != PS_NORMAL)
        {
            sp.adderror(PE_EDIT_NOAT);
            return PS_ERROR;
        }
	}
	return PS_NORMAL;
}

void OXTEdit::exec_ctxt(OXTExecContext& ctxt)
{
	OXTObject *optr;
    uint4 parid;
    if (!target->getobj(ctxt, optr, parid, True))
    {
        ctxt . LegacyThrow(EE_EDIT_BADTARGET);
        return;
    }

    // MERG 2013-9-13: [[ EditScriptChunk ]] Added at expression that's passed through as a second parameter to editScript
    OXTAutoStringRef t_at;
    OXTObjectHandle t_there(optr);
    if (!ctxt . EvalOptionalExprAsNullableStringRef(m_at, EE_EDIT_BADAT, &t_at) ||
        !ctxt . EnsureObjectIsThere(t_there, EE_EDIT_BADTARGET))
        return;

    OXTIdeExecEditScriptOfObject(ctxt, optr, *t_at);
}

OXTFind::~OXTFind()
{
	delete tofind;
	delete field;
}

Parse_stat OXTFind::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_FIND_NOSTRING);
		return PS_ERROR;
	}
	if (sp.lookup(SP_FIND, te) == PS_NORMAL)
		mode = (Find_mode)te->which;
	else
		sp.backup();
	if (sp.parseexp(False, True, &tofind) != PS_NORMAL)
	{
		sp.adderror(PE_FIND_BADSTRING);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL)
	{
		field = new (nothrow) OXTChunk(False);
		if (field->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_FIND_BADFIELD);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTFind::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoStringRef t_needle;
    if (!ctxt . EvalExprAsStringRef(tofind, EE_FIND_BADSTRING, &t_needle))
        return;

    OXTInterfaceExecFind(ctxt, mode, *t_needle, field);
    
    // SN-2014-03-21: [[ Bug 11949 ]] 'find' shouldn't throw an error on a failure
    // but OXTInterfaceExecFind would cause the context to be set on error if finding fails
    ctxt . IgnoreLastError();
}

OXTMarking::~OXTMarking()
{
	delete where;
	delete tofind;
	delete field;
	delete card;
}

Parse_stat OXTMarking::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_MARK_NOCARDS);
		return PS_ERROR;
	}
	if (sp.lookup(SP_MARK, te) != PS_NORMAL)
	{
		sp.backup();
		card = new (nothrow) OXTChunk(False);
		if (card->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_MARK_NOTCARDS);
			return PS_ERROR;
		}
		return PS_NORMAL;
	}
	if (te->which == OXT_ALL)
	{
		if (sp.skip_token(SP_MARK, TT_UNDEFINED, OXT_CARDS) != PS_NORMAL)
		{
			sp.adderror(PE_MARK_NOCARDS);
			return PS_ERROR;
		}
		return PS_NORMAL;
	}
	if (te->which != OXT_CARDS)
	{
		sp.adderror(PE_MARK_NOCARDS);
		return PS_ERROR;
	}
if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_MARK_NOBYORWHERE);
		return PS_ERROR;
	}
	if (sp.lookup(SP_MARK,te) != PS_NORMAL
	    || (te->which != OXT_BY && te->which != OXT_WHERE))
	{
		sp.adderror(PE_MARK_NOTBYORWHERE);
		return PS_ERROR;
	}
	if (te->which == OXT_WHERE)
	{
		if (sp.parseexp(False, True, &where) != PS_NORMAL)
		{
			sp.adderror(PE_MARK_BADWHEREEXP);
			return PS_ERROR;
		}
		return PS_NORMAL;
	}
	if (sp.skip_token(SP_MARK, TT_UNDEFINED, OXT_FINDING) != PS_NORMAL)
	{
		sp.adderror(PE_MARK_NOFINDING);
		return PS_ERROR;
	}
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_MARK_NOSTRING);
		return PS_ERROR;
	}
	if (sp.lookup(SP_FIND, te) == PS_NORMAL)
		mode = (Find_mode)te->which;
	else
		sp.backup();
	if (sp.parseexp(False, True, &tofind) != PS_NORMAL)
	{
		sp.adderror(PE_MARK_BADSTRING);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL)
	{
		field = new (nothrow) OXTChunk(False);
		if (field->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_MARK_BADFIELD);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTMarking::exec_ctxt(OXTExecContext &ctxt)
{
    if (card != NULL)
	{
        OXTObjectPtr t_object;
        if (!card->getobj(ctxt, t_object, True)
            || t_object . object -> gettype() != CT_CARD)
		{
            ctxt . LegacyThrow(EE_MARK_BADCARD);
            return;
        }

        if (mark)
            OXTInterfaceExecMarkCard(ctxt, t_object);
        else
            OXTInterfaceExecUnmarkCard(ctxt, t_object);
	}
    // SN-2014-03-21 [[ Bug 11950 ]]: 'mark' shouldn't throw an error when failing to mark when card is nil
    // Any error set is discarded in the end of this block - unless is was triggered by a bad string.
    else
    {
        if (tofind == nil)
        {
            if (mark)
            {
                if (where != nil)
                    OXTInterfaceExecMarkCardsConditional(ctxt, where);
                else
                    OXTInterfaceExecMarkAllCards(ctxt);
            }
            else
            {
                if (where != nil)
                    OXTInterfaceExecUnmarkCardsConditional(ctxt, where);
                else
                    OXTInterfaceExecUnmarkAllCards(ctxt);
            }
        }
        else
        {
            OXTAutoStringRef t_needle;
            
            if (!ctxt . EvalExprAsStringRef(tofind, EE_MARK_BADSTRING, &t_needle))
                return;
            
            if (mark)
                OXTInterfaceExecMarkFind(ctxt, mode, *t_needle, field);
            else
                OXTInterfaceExecUnmarkFind(ctxt, mode, *t_needle, field);
        }
        
        ctxt . IgnoreLastError();
    }
}

OXTPut::~OXTPut()
{
	delete source;
	delete dest;
	
	// cookie
	delete name;
	delete domain;
	delete path;
	delete expires;
}
		
// put [ unicode | binary ] <expr>
// put [ unicode ] ( content | markup ) <expr>
// put [ new ] header <expr>
// put [ secure ] [ httponly ] cookie <name> [ for <path> ] [ on <domain> ] to <value> [ until <expiry> ]
// put <expr> ( into | after | before ) message [ box ]
// put <expr> ( into | after | before ) <chunk>
//
Parse_stat OXTPut::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	
	// IM-2011-08-22: [[ SERVER ]] Add support for new put variant.
	// Parse: put [ secure ] [ httponly ] cookie <name> [ for path ] [ on domain ] with <value> [ until expires ]
	if (sp . skip_token(SP_SERVER, TT_SERVER, SK_SECURE) == PS_NORMAL)
		is_secure = true;
	
	if (sp . skip_token(SP_SERVER, TT_SERVER, SK_HTTPONLY) == PS_NORMAL)
		is_httponly = true;
	
	if (sp . skip_token(SP_SERVER, TT_PREP, PT_COOKIE) == PS_NORMAL)
	{
		prep = PT_COOKIE;
		if (sp . parseexp(True, False, &name) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}
		if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) == PS_NORMAL)
		{
			if (sp . parseexp(True, False, &path) != PS_NORMAL)
			{
				sp.adderror(PE_PUT_BADEXP);
				return PS_ERROR;
			}
		}
		if (sp . skip_token(SP_FACTOR, TT_OF, PT_ON) == PS_NORMAL)
		{
			if (sp . parseexp(True, False, &domain) != PS_NORMAL)
			{
				sp.adderror(PE_PUT_BADEXP);
				return PS_ERROR;
			}
		}
		sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH);
		if (sp . parseexp(True, False, &source) != PS_NORMAL)
		{
			sp.adderror(PE_PUT_BADEXP);
			return PS_ERROR;
		}
		if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_UNTIL) == PS_NORMAL)
		{
			if (sp . parseexp(True, False, &expires) != PS_NORMAL)
			{
				sp.adderror(PE_PUT_BADEXP);
				return PS_ERROR;
			}
		}
		
		return PS_NORMAL;
	}
	
	if (is_secure || is_httponly)
	{
		sp.adderror(PE_PUT_BADPREP);
		return PS_ERROR;
	}
	
	// MW-2011-06-22: [[ SERVER ]] Add support for new put variant.
	// Parse: put new header <expr>
	if (sp.skip_token(SP_SERVER, TT_SERVER, SK_NEW) == PS_NORMAL)
	{
		if (sp.skip_token(SP_SERVER, TT_PREP, PT_HEADER) == PS_NORMAL)
		{
			prep = PT_NEW_HEADER;
			if (sp . parseexp(False, True, &source) != PS_NORMAL)
			{
				sp.adderror(PE_PUT_BADEXP);
				return PS_ERROR;
			}
			
			return PS_NORMAL;
		}
		else
			sp.backup();			
	}

	// MW-2012-02-23: [[ UnicodePut ]] Store whether 'unicode' was present
	//   in the ast.
	if (sp . skip_token(SP_SERVER, TT_SERVER, SK_UNICODE) == PS_NORMAL)
		is_unicode = true;

	// MW-2011-06-22: [[ SERVER ]] Add support for new put variant.
	// Parse: put [ unicode ] ( header | content | markup ) <expr>	
	if (sp.next(type) == PS_NORMAL)
	{
		if (type == ST_ID && sp.lookup(SP_SERVER, te) == PS_NORMAL && te -> type == TT_PREP)
		{
			prep = (Preposition_type)te -> which;
			if (is_unicode && (prep == PT_HEADER || prep == PT_BINARY))
			{
				sp.adderror(PE_PUT_BADPREP);
				return PS_ERROR;
			}
			
			if (sp . parseexp(False, True, &source) != PS_NORMAL)
			{
				sp.adderror(PE_PUT_BADEXP);
				return PS_ERROR;
			}
			
			return PS_NORMAL;
		}
		else
			sp.backup();
	}

	if (sp.parseexp(False, True, &source) != PS_NORMAL)
	{
		sp.adderror(PE_PUT_BADEXP);
		return PS_ERROR;
	}
	
	if (sp.next(type) != PS_NORMAL)
		return PS_NORMAL;
		
	if (sp.lookup(SP_FACTOR, te) != PS_NORMAL || te->type != TT_PREP)
	{
        sp.adderror(PE_PUT_BADPREP);
        return PS_ERROR;
	}
	prep = (Preposition_type)te->which;
	if (prep != PT_BEFORE && prep != PT_INTO && prep != PT_AFTER)
	{
		sp.adderror(PE_PUT_BADPREP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_MESSAGE) == PS_NORMAL)
	{
		sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_MESSAGE); // "box"
		return PS_NORMAL;
	}
	dest = new (nothrow) OXTChunk(True);
	if (dest->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_PUT_BADCHUNK);
		return PS_ERROR;
	}

	return PS_NORMAL;
}

void OXTPut::exec_ctxt(OXTExecContext& ctxt)
{
    
    OXTExecValue t_value;
    if (!ctxt . EvaluateExpression(source, EE_PUT_BADEXP, t_value))
        return;
	
    if (dest != nil)
    {
//        OXTAutoValueRef t_valueref;
//        OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeValueRef, &(&t_valueref));
//        dest -> set(ctxt, prep, *t_valueref, is_unicode);
        dest -> set(ctxt, prep, t_value, is_unicode);
	}
    else
	{        
        if (ctxt . HasError())
            return;
        
		OXTAutoValueRef t_val;
		if (prep == PT_BINARY ||
			(is_unicode && (prep == PT_UNDEFINED || prep == PT_CONTENT || prep == PT_MARKUP)))
        {
            OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeDataRef, &(&t_val));
			if (ctxt . HasError())
			{
                ctxt . LegacyThrow(EE_CHUNK_CANTSETDEST);
				return;
			}
        }
		else
        {
            OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeStringRef, &(&t_val));
            if (ctxt . HasError())
			{
                ctxt . LegacyThrow(EE_CHUNK_CANTSETDEST);
				return;
			}
        }
		
		// Defined for convenience
		OXTStringRef t_string = (OXTStringRef)*t_val;
		OXTDataRef t_data = (OXTDataRef)*t_val;
		
		if (prep == PT_COOKIE)
		{
            OXTAutoStringRef t_name;
            if (!ctxt . EvalOptionalExprAsStringRef(name, kOXTEmptyString, EE_PUT_CANTSETINTO, &t_name))
                return;
						
			uinteger_t t_expires;
            if (!ctxt . EvalOptionalExprAsUInt(expires, 0, EE_PUT_CANTSETINTO, t_expires))
                return;
						
			OXTAutoStringRef t_path;            
			if (!ctxt . EvalOptionalExprAsStringRef(path, kOXTEmptyString, EE_PUT_CANTSETINTO, &t_path))
                return;			
			
			OXTAutoStringRef t_domain;
			if (!ctxt . EvalOptionalExprAsStringRef(domain, kOXTEmptyString, EE_PUT_CANTSETINTO, &t_domain))
                return;
			
			OXTServerExecPutCookie(ctxt, *t_name, t_string, t_expires, *t_path, *t_domain, is_secure, is_httponly);
		}
		else if (prep == PT_UNDEFINED)
		{
			if (is_unicode)
				OXTEngineExecPutOutputUnicode(ctxt, t_data);
			else
				OXTEngineExecPutOutput(ctxt, t_string);
		}
		else if (prep == PT_INTO || prep == PT_AFTER || prep == PT_BEFORE)
			OXTDebuggingExecPutIntoMessage(ctxt, t_string, prep);
		else if (prep == PT_HEADER || prep == PT_NEW_HEADER)
			OXTServerExecPutHeader(ctxt, t_string, prep == PT_NEW_HEADER);
		else if (prep == PT_CONTENT)
		{
			if (is_unicode)
				OXTServerExecPutContentUnicode(ctxt, t_data);
			else
				OXTServerExecPutContent(ctxt, t_string);
		}
		else if (prep == PT_MARKUP)
		{
			if (is_unicode)
				OXTServerExecPutMarkupUnicode(ctxt, t_data);
			else
				OXTServerExecPutMarkup(ctxt, t_string);
		}
		else if (prep == PT_BINARY)
            OXTServerExecPutBinaryOutput(ctxt, t_data);
	}
}

OXTQuit::~OXTQuit()
{
	delete retcode;
}

Parse_stat OXTQuit::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	OXTErrorsLocked t_locked;
	sp.parseexp(False, True, &retcode);
	return PS_NORMAL;
}

void OXTQuit::exec_ctxt(OXTExecContext& ctxt)
{
    integer_t t_retcode;
    if (!ctxt . EvalOptionalExprAsInt(retcode, 0, EE_UNDEFINED, t_retcode))
        return;
    
    OXTEngineExecQuit(ctxt, t_retcode);
}

Parse_stat OXTReset::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_CHOOSE_NOTOKEN);
		return PS_ERROR;
	}
	if (sp.lookup(SP_RESET, te) != PS_NORMAL)
	{
		sp.adderror(PE_RESET_NOTYPE);
		return PS_ERROR;
	}
	which = (Reset_type)te->which;
	return PS_NORMAL;
}

void OXTReset::exec_ctxt(OXTExecContext& ctxt)
{
    switch (which)
	{
		case RT_CURSORS:
			OXTInterfaceExecResetCursors(ctxt);
			break;
		case RT_PAINT:
			OXTGraphicsExecResetPaint(ctxt);
			break;
		case RT_PRINTING:
			OXTPrintingExecResetPrinting(ctxt);
			break;
		default:
			OXTInterfaceExecResetTemplate(ctxt, which);
		break;
	}

	return;
}

Parse_stat OXTScriptError::parse(OXTScriptPoint &sp)
{
	return PS_ERROR; // catch on/function/getprop/setprop
}

OXTSet::~OXTSet()
{
	delete target;
	delete value;
}

Parse_stat OXTSet::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_THE) == PS_ERROR)
	{
		sp.adderror(PE_SET_NOTHE);
		return PS_ERROR;
	}
	target = new (nothrow) OXTProperty;
	if (target->parse(sp, True) != PS_NORMAL)
	{
		sp.adderror(PE_SET_NOPROP);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_FACTOR, TT_TO) != PS_NORMAL)
	{
		sp.adderror(PE_SET_NOTO);
		return PS_ERROR;
	}
	if (sp.parseexp(False, True, &value) != PS_NORMAL)
	{
		sp.adderror(PE_SET_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTSet::exec_ctxt(OXTExecContext& ctxt)
{
    OXTAutoValueRef t_value;
    if (!ctxt . EvalExprAsValueRef(value, EE_SET_BADEXP, &t_value))
        return;
    
    ctxt . SetTheResultToEmpty();
    OXTEngineExecSet(ctxt, target, *t_value);
}

OXTSort::~OXTSort()
{
	delete of;
	delete by;
}

Parse_stat OXTSort::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	while (True)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			if (of == NULL && chunktype == CT_FIELD)
			{
				sp.adderror(PE_SORT_NOTARGET);
				return PS_ERROR;
			}
			else
				break;
		}
		if (sp.lookup(SP_SORT, te) == PS_NORMAL)
		{
			switch (te->which)
			{
			case ST_OF:
				of = new (nothrow) OXTChunk(True);
				if (of->parse(sp, False) != PS_NORMAL)
				{
					sp.adderror(PE_SORT_BADTARGET);
					return PS_ERROR;
				}
				break;
			case ST_BY:
				if (chunktype == CT_FIELD && of == NULL)
					chunktype = CT_CARD;
				if (sp.parseexp(False, True, &by) != PS_NORMAL)
				{
					sp.adderror(PE_SORT_BADEXPRESSION);
					return PS_ERROR;
				}
				if (of == NULL && chunktype == CT_FIELD)
				{
					sp.adderror(PE_SORT_NOTARGET);
					return PS_ERROR;
				}
				return PS_NORMAL;
			case ST_LINES:
				chunktype = CT_LINE;
				break;
			case ST_ITEMS:
				chunktype = CT_ITEM;
				break;
			case ST_MARKED:
				chunktype = CT_MARKED;
				break;
			case ST_CARDS:
				if (chunktype != CT_MARKED)
					chunktype = CT_CARD;
				break;
			case ST_TEXT:
            case ST_BINARY:
			case ST_NUMERIC:
			case ST_INTERNATIONAL:
			case ST_DATETIME:
				format = (Sort_type)te->which;
				break;
			case ST_ASCENDING:
			case ST_DESCENDING:
				direction = (Sort_type)te->which;
				break;
			}
		}
		else
		{
			sp.backup();
			if (of == NULL)
			{
				of = new (nothrow) OXTChunk(True);
				if (of->parse(sp, False) != PS_NORMAL)
				{
					sp.adderror(PE_SORT_BADTARGET);
					return PS_ERROR;
				}
			}
			else
				break;
		}
	}
	return PS_NORMAL;
}

void OXTSort::exec_ctxt(OXTExecContext& ctxt)
{
    
    OXTObjectPtr t_object;
    OXTAutoStringRef t_target;
    
    // SN-2014-03-21: [[ Bug 11953 ]] sort card does not work
    t_object . object = nil;
    t_object . part_id = 0;
    
	OXTSamePlace t_same;
	if (of != NULL)
	{
		if (!t_same . Begin(ctxt, of))
			return;
		{
			OXTErrorsLocked t_locked;
			of->getoptionalobj(ctxt, t_object, False);
		}
		if (t_object . object == nil || t_object . object->gettype() == CT_BUTTON)
		{
            if (!ctxt . EvalExprAsStringRef(of, EE_SORT_BADTARGET, &t_target))
                return;
		}
		if (t_object . object != nil && t_object . object->gettype() > CT_GROUP && chunktype <= CT_GROUP)
			chunktype = CT_LINE;
    }
    // SN-2015-04-01: [[ Bug 14885 ]] Make sure that the default stack is used
    //  if none is specified.
    else
        t_object . object = OXTDefaultStackGet();
    
	if (chunktype == CT_CARD || chunktype == CT_MARKED)
    {
        if (t_object . object == nil ||
            t_object . object -> gettype() != CT_STACK)
		{
            ctxt . LegacyThrow(EE_SORT_CANTSORT);
			return;
		}
        
        OXTInterfaceExecSortCardsOfStack(ctxt, (OXTStack *)t_object . object, direction == ST_ASCENDING, format, by, chunktype == CT_MARKED);
    }
	else if (of == NULL)
	{
		// (Without a container it is the stack, which has cards and no text)
		ctxt . LegacyThrow(EE_SORT_CANTSORT);
	}
	else if (t_object . object == nil || t_object . object->gettype() == CT_BUTTON)
	{
        OXTStringRef t_sorted_target;

        if (*t_target == nil)
            t_sorted_target = OXTValueRetain(kOXTEmptyString);
        else
            t_sorted_target = OXTValueRetain(*t_target);

        OXTStringsExecSortContainer(ctxt, t_sorted_target, chunktype, direction == ST_ASCENDING, format, by);
        if (!ctxt . HasError())
            of -> set(ctxt, PT_INTO, t_sorted_target);

        OXTValueRelease(t_sorted_target);
	}
	else
	{
		if (t_object . object->gettype() != CT_FIELD || !of->notextchunks())
		{
            ctxt . LegacyThrow(EE_SORT_CANTSORT);
			return;
		}
		OXTInterfaceExecSortField(ctxt, t_object, chunktype, direction == ST_ASCENDING, format, by);
	}
}

OXTWait::~OXTWait()
{
	delete duration;
}

Parse_stat OXTWait::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);

	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_WAIT_NODURATION);
		return PS_ERROR;
	}
	if (sp.lookup(SP_REPEAT, te) == PS_NORMAL)
		condition = (Repeat_form)te->which;
	else
	{
		condition = RF_FOR;
		sp.backup();
	}

	if (sp.skip_token(SP_MOVE, TT_UNDEFINED, MM_MESSAGES) == PS_NORMAL)
		messages = True;
	else
	{
		if (sp.parseexp(False, True, &duration) != PS_NORMAL)
		{
			sp.adderror(PE_WAIT_BADCOND);
			return PS_ERROR;
		}
		if (condition == RF_FOR)
		{
			if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_MILLISECS) == PS_NORMAL)
				units = F_MILLISECS;
			else if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_SECONDS) == PS_NORMAL
			         || sp.skip_token(SP_FACTOR, TT_CHUNK, CT_SECOND) == PS_NORMAL)
				units = F_SECONDS;
			else if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_TICKS) == PS_NORMAL)
				units = F_TICKS;
			else
				units = F_TICKS;
		}
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
		{
			sp.skip_token(SP_MOVE, TT_UNDEFINED, MM_MESSAGES);
			messages = True;
		}
	}
	return PS_NORMAL;
}

void OXTWait::exec_ctxt(OXTExecContext& ctxt)
{
    if (duration == NULL)
		OXTEngineExecWaitFor(ctxt, kOXTMaxWait, F_UNDEFINED, messages == True);

    else
	{
		switch (condition)
		{
            case RF_FOR:
            {
                double t_delay;
                if (!ctxt . EvalExprAsDouble(duration, EE_WAIT_BADEXP, t_delay))
                    return;
                
                OXTEngineExecWaitFor(ctxt, t_delay, units, messages == True);
                break;
            }
            case RF_UNTIL:
                OXTEngineExecWaitUntil(ctxt, duration, messages == True);
                break;
            case RF_WHILE:
                OXTEngineExecWaitWhile(ctxt, duration, messages == True);
                break;
            default:
                return;
		}
	}
}

OXTInclude::~OXTInclude(void)
{
	delete filename;
}

Parse_stat OXTInclude::parse(OXTScriptPoint& sp)
{
	initpoint(sp);
	
	if (sp . parseexp(False, True, &filename) != PS_NORMAL)
	{
		sp.adderror(PE_INCLUDE_BADFILENAME);
		return PS_ERROR;
	}
	
	return PS_NORMAL;
}

void OXTInclude::exec_ctxt(OXTExecContext& ctxt)
{	
    OXTAutoStringRef t_filename;
    if (!ctxt . EvalExprAsStringRef(filename, EE_INCLUDE_BADFILENAME, &t_filename))
        return;
    
    OXTServerExecInclude(ctxt, *t_filename, is_require);
}

OXTEcho::~OXTEcho(void)
{
	if (data != nil)
		OXTValueRelease(data);
}

Parse_stat OXTEcho::parse(OXTScriptPoint& sp)
{
	initpoint(sp);
	data = OXTValueRetain(sp . gettoken_stringref());
	return PS_NORMAL;
}

void OXTEcho::exec_ctxt(OXTExecContext& ctxt)
{
	OXTServerExecEcho(ctxt, data);
	return;
}

OXTResolveImage::~OXTResolveImage(void)
{
    delete m_relative_object;
    delete m_id_or_name;
}

Parse_stat OXTResolveImage::parse(OXTScriptPoint &p_sp)
{
    Parse_stat t_stat;
    t_stat = PS_NORMAL;
    
    if (t_stat == PS_NORMAL)
        t_stat =  p_sp.skip_token(SP_FACTOR, TT_CHUNK, CT_IMAGE);
	
	// Parse the optional 'id' token
    m_is_id = (PS_NORMAL == p_sp . skip_token(SP_FACTOR, TT_PROPERTY, P_ID));
    
    // Parse the id_or_name expression
    if (t_stat == PS_NORMAL)
        t_stat = p_sp . parseexp(False, True, &m_id_or_name);
    
    if (t_stat != PS_NORMAL)
    {
        p_sp.adderror(PE_RESOLVE_BADIMAGE);
        return PS_ERROR;
    }
    
    // Parse the 'relative to' tokens
    if (t_stat == PS_NORMAL)
        t_stat = p_sp . skip_token(SP_FACTOR, TT_TO, PT_RELATIVE);
    
    if (t_stat == PS_NORMAL)
        t_stat = p_sp . skip_token(SP_FACTOR, TT_TO, PT_TO);
    
    // Parse the target object clause
    if (t_stat == PS_NORMAL)
    {
        m_relative_object = new (nothrow) OXTChunk(false);
        t_stat = m_relative_object -> parse(p_sp, False);
    }
    else
    {
        p_sp.adderror(PE_RESOLVE_BADOBJECT);
        return PS_ERROR;
    }
    return t_stat;
}

void OXTResolveImage::exec_ctxt(OXTExecContext &ctxt)
{
    
    uint4 t_part_id;
    OXTObject *t_relative_object;


    if (!m_relative_object -> getobj(ctxt, t_relative_object, t_part_id, True))
    {
            ctxt . Throw();
            return;
    }

    OXTObjectHandle t_there(t_relative_object);
    if (m_is_id)
    {
        uinteger_t t_id;
        if (!ctxt . EvalExprAsUInt(m_id_or_name, EE_RESOLVE_IMG_BADEXP, t_id) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_CHUNK_CANTFINDOBJECT))
        return;

        OXTInterfaceExecResolveImageById(ctxt, t_relative_object, t_id);
    }
    else
    {
        OXTAutoStringRef t_name;

        if (!ctxt . EvalExprAsStringRef(m_id_or_name, EE_RESOLVE_IMG_BADEXP, &t_name) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_CHUNK_CANTFINDOBJECT))
        return;

        OXTInterfaceExecResolveImageByName(ctxt, t_relative_object, *t_name);
    }
}

////////////////////////////////////////////////////////////////////////////////
//
//  MW-2013-11-14: [[ AssertCmd ]] Implementation of 'assert' command.
//

OXTAssertCmd::~OXTAssertCmd(void)
{
	delete m_expr;
}

// assert <expr>
// assert true <expr>
// assert false <expr>
// assert success <expr>
// assert failure <expr>
Parse_stat OXTAssertCmd::parse(OXTScriptPoint& sp)
{
	initpoint(sp);
	
	// See if there is a type token
	OXTScriptPoint temp_sp(sp);
	if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_TRUE) == PS_NORMAL)
		m_type = ASSERT_TYPE_TRUE;
	else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_FALSE) == PS_NORMAL)
		m_type = ASSERT_TYPE_FALSE;
	else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_SUCCESS) == PS_NORMAL)
		m_type = ASSERT_TYPE_SUCCESS;
	else if (sp . skip_token(SP_SUGAR, TT_UNDEFINED, SG_FAILURE) == PS_NORMAL)
		m_type = ASSERT_TYPE_FAILURE;
	else
		m_type = ASSERT_TYPE_NONE;
	
	// Now try to parse an expression
	if (sp.parseexp(False, True, &m_expr) == PS_NORMAL)
		return PS_NORMAL;

	// Now if we are not of NONE type, then backup and try for just an
	// expression (ASSERT_TYPE_NONE).
	if (m_type != ASSERT_TYPE_NONE)
	{
		OXTperror -> clear();
		sp = temp_sp;
	}
	
	// Parse the expression again (if not NONE, otherwise we already have
	// a badexpr error to report).
	if (m_type == ASSERT_TYPE_NONE ||
		sp.parseexp(False, True, &m_expr) != PS_NORMAL)
	{
		sp.adderror(PE_ASSERT_BADEXPR);
		return PS_ERROR;
	}
	
	// We must be of type none.
	m_type = ASSERT_TYPE_NONE;
	
	return PS_NORMAL;
}

void OXTAssertCmd::exec_ctxt(OXTExecContext& ctxt)
{
    
	bool t_success, t_result;
    t_success = ctxt . EvalExprAsNonStrictBool(m_expr, EE_UNDEFINED, t_result);
    
    if (!t_success)
        ctxt . IgnoreLastError();
    
    OXTDebuggingExecAssert(ctxt, m_type, t_success, t_result);
}
