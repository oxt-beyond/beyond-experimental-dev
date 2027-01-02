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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "scriptpt.h"

#include "handler.h"
#include "cmds.h"
#include "visual.h"
#include "chunk.h"
#include "oxterror.h"
#include "object.h"
#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "player.h"
#include "stacklst.h"
#include "cardlst.h"
#include "util.h"
#include "ans.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "securemode.h"
#include "redraw.h"
#include "exec.h"
#include "variable.h"
#include "stackfileformat.h"

OXTCompact::~OXTCompact()
{
delete target;
}

Parse_stat OXTCompact::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	target = new (nothrow) OXTChunk(False);
	if (target->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_COMPACT_BADPARAM);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTCompact::exec_ctxt(OXTExecContext &ctxt)
{
	OXTObject *optr;
	uint4 parid;

    if (!target->getobj(ctxt, optr, parid, True))
    {
        ctxt . LegacyThrow(EE_COMPACT_NOTARGET);
        return;
	}
	if (optr->gettype() != CT_STACK)
    {
        ctxt . LegacyThrow(EE_COMPACT_NOTASTACK);
        return;
	}
    OXTStack *sptr = (OXTStack *)optr;
    OXTLegacyExecCompactStack(ctxt, sptr);
}

OXTGo::~OXTGo()
{
	while (stack != NULL)
	{
		OXTCRef *tptr = stack;
		stack = stack->next;
		delete tptr;
	}
	delete stack;
	delete background;
	delete card;
	delete window;
	delete widget;
}

Parse_stat OXTGo::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	Boolean need_target = True;
	const LT *te;
	OXTCRef *curref = NULL;
	Chunk_term oterm = CT_UNDEFINED;
	Chunk_term nterm = CT_UNDEFINED;
	Chunk_term lterm = CT_UNDEFINED;

	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_INVISIBLE) == PS_NORMAL)
		visibility_type = kOXTInterfaceExecGoVisibilityExplicitInvisible;
	if (sp.skip_token(SP_FACTOR, TT_PROPERTY, P_VISIBLE) == PS_NORMAL)
		visibility_type = kOXTInterfaceExecGoVisibilityExplicitVisible;
	while (True)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			if (need_target)
			{
				if (ct_class(oterm) == CT_ORDINAL)
				{
					card = new (nothrow) OXTCRef;
					card->otype = CT_CARD;
					card->etype = oterm;
					return PS_NORMAL;
				}
				else
				{
					sp.adderror(PE_GO_NOID);
					return PS_ERROR;
				}
			}
			else
				break;
		}
		if (type == ST_ID && (sp.lookup(SP_FACTOR, te) == PS_NORMAL
		                      || sp.lookup(SP_GO, te) == PS_NORMAL))
		{
			switch (te->type)
			{
			case TT_PREP:
				if (need_target)
				{
					sp.adderror(PE_GO_BADPREP);
					return PS_ERROR;
				}
				if (te->which == PT_AS)
				{
					if (sp.next(type) != PS_NORMAL
					        || type != ST_ID
					        || sp.lookup(SP_COMMAND, te) != PS_NORMAL
					        || te->type != TT_STATEMENT)
					{
                        OXTAutoNumberRef t_mode;

                        if (!OXTNumberParse(sp.gettoken_stringref(), &t_mode)
						        || OXTNumberFetchAsInteger(*t_mode) < 1 || OXTNumberFetchAsInteger(*t_mode) >= WM_LAST)
						{
							sp.adderror(PE_GO_NOMODE);
							return PS_ERROR;
						}
                        mode = (Window_mode)OXTNumberFetchAsUnsignedInteger(*t_mode);
						return PS_NORMAL;
					}
					switch (te->which)
					{
					case S_TOP_LEVEL:
						mode = WM_TOP_LEVEL;
						break;
					case S_MODELESS:
						mode = WM_MODELESS;
						break;
					case S_PALETTE:
						mode = WM_PALETTE;
						break;

					case S_MODAL:
						mode = WM_MODAL;
						break;
					case S_SHEET:
						mode = WM_SHEET;
						break;
					case S_DRAWER:
						mode = WM_DRAWER;
						break;
					case S_PULLDOWN:
						mode = WM_PULLDOWN;
						break;
					case S_POPUP:
						mode = WM_POPUP;
						break;
					case S_OPTION:
						mode = WM_OPTION;
						break;
					default:
						sp.adderror(PE_GO_NOMODE);
						return PS_ERROR;
					}
				}
				else
				{
					sp.backup();
					sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT);
					sp.skip_token(SP_LOCK, TT_UNDEFINED, LC_ERRORS);
				}
				return PS_NORMAL;
			case TT_TO:
			case TT_THE:
				break;
			case TT_IN:
				sp.skip_token(SP_FACTOR, TT_THE);
				if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK) == PS_NORMAL)
				{
					sp.skip_token(SP_FACTOR, TT_OF);
					if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_THIS) == PS_NORMAL)
					{
						sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK);
						thisstack = True;
						return PS_NORMAL;
					}
					sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK);
					if (sp.parseexp(False, True, &window) != PS_NORMAL)
					{
						sp.adderror(PE_GO_BADWINDOW);
						return PS_ERROR;
					}
					return PS_NORMAL;
				}
				sp.skip_token(SP_VALIDATION, TT_UNDEFINED, IV_UNDEFINED); // a
				sp.skip_token(SP_SUGAR, TT_CHUNK, CT_UNDEFINED);          // new
				sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK);             // window
				sp.skip_token(SP_SUGAR, TT_PREP, PT_WITHOUT);             // without
				sp.skip_token(SP_LOCK, TT_UNDEFINED, LC_ERRORS);          // dialog
				return PS_NORMAL;
			case TT_OF:
				need_target = True;
				break;
			case TT_CLASS:
				if (te->which != CT_MARKED)
				{
					sp.adderror(PE_GO_NODEST);
					return PS_ERROR;
				}
				marked = True;
				break;
			case TT_CHUNK:
				nterm = (Chunk_term)te->which;
				switch (ct_class(nterm))
				{
				case CT_DIRECT:
					switch (nterm)
					{
					case CT_BACKWARD:
					case CT_FORWARD:
						{
							if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL)
							{
								widget = new (nothrow) OXTChunk(False);
								if (widget->parse(sp, False) != PS_NORMAL)
								{
									sp.adderror(PE_GO_BADWIDGETEXP);
									return PS_ERROR;
								}
								direction = nterm;
								
								break;
							}

							card = new (nothrow) OXTCRef;
							card->etype = nterm;
							OXTScriptPoint oldsp(sp);
							OXTErrorsLocked t_locked;
							if (sp.parseexp(False, True, &card->startpos) != PS_NORMAL)
							{
								sp = oldsp;
								delete card->startpos;
								card->startpos = NULL;
							}
						}
						break;
					case CT_START:
					case CT_FINISH:
						card = new (nothrow) OXTCRef;
						card->etype = nterm;
						sp.skip_token(SP_FACTOR, TT_CHUNK, CT_CARD);
						break;
					case CT_HOME:
					case CT_HELP:
						stack = new (nothrow) OXTCRef;
						stack->etype = nterm;
						break;
					default:
						sp.adderror(PE_GO_BADDIRECT);
						return PS_ERROR;
					}
					return PS_NORMAL;
				case CT_ORDINAL:
					oterm = nterm;
					break;
				case CT_TYPES:
					if (lterm != CT_UNDEFINED && nterm > lterm)
					{
						sp.adderror(PE_GO_BADCHUNKORDER);
						return PS_ERROR;
					}
					curref = new (nothrow) OXTCRef;
					if (oterm == CT_UNDEFINED)
					{
						if (nterm >= CT_FIRST_TEXT_CHUNK || nterm == CT_URL)
						{
							sp.backup();
							nterm = CT_CARD;
							curref->etype = CT_EXPRESSION;
						}
						else
							if (sp.skip_token(SP_FACTOR, TT_PROPERTY) == PS_NORMAL)
								curref->etype = CT_ID;
							else
								curref->etype = CT_EXPRESSION;
						if (sp.parseexp(False, True, &curref->startpos) != PS_NORMAL)
						{
							delete curref;
							sp.adderror(PE_GO_BADCHUNKEXP);
							return PS_ERROR;
						}
					}
					else
					{
						curref->etype = oterm;
						oterm = CT_UNDEFINED;
					}
					curref->otype = nterm;
					switch (nterm)
					{
					case CT_STACK:
						if (oterm > CT_STACK)
						{
							sp.adderror(PE_GO_DUPCHUNK);
							delete curref;
							return PS_ERROR;
						}
						curref->next = stack;
						stack = curref;
						break;
					case CT_BACKGROUND:
						background = curref;
						break;
					case CT_CARD:
						card = curref;
						break;
					default: /* chunk type */
						sp.adderror(PE_GO_BADCHUNKDEST);
						delete curref;
						return PS_ERROR;
					}
					lterm = nterm;
					need_target = False;
					break;
				default: /* chunk class */
					sp.adderror(PE_GO_BADCHUNKTYPE);
					return PS_ERROR;
				}
				break;
			default: /* factor */
				if (need_target)
				{
					if (stack != NULL || card != NULL || background != NULL)
					{
						sp.adderror(PE_GO_NODEST);
						return PS_ERROR;
					}
					sp.backup();
					card = new (nothrow) OXTCRef;
					card->otype = CT_CARD;
					card->etype = CT_EXPRESSION;
					if (sp.parseexp(False, True, &card->startpos) != PS_NORMAL)
					{
						sp.adderror(PE_GO_BADCHUNKEXP);
						return PS_ERROR;
					}
				}
				else
					sp.backup();
				return PS_NORMAL;
			}
		}
		else
		{ /* not id token type */
			if (need_target)
			{
				if (stack != NULL || card != NULL || background != NULL)
				{
					sp.adderror(PE_GO_NODEST);
					return PS_ERROR;
				}
				sp.backup();
				stack = new (nothrow) OXTCRef;
				stack->otype = CT_STACK;
				stack->etype = CT_EXPRESSION;
				if (sp.parseexp(False, True, &stack->startpos) != PS_NORMAL)
				{
					sp.adderror(PE_GO_BADCHUNKEXP);
					return PS_ERROR;
				}
				need_target = False;
			}
			else
			{
				sp.backup();
				break;
			}
		}
	}
	return PS_NORMAL;
}

OXTStack *OXTGo::findstack(OXTExecContext &ctxt, OXTStringRef p_value, Chunk_term etype, OXTCard *&cptr)
{
    OXTStack *sptr = nullptr;

    if (OXTInterfaceStringCouldBeStack(p_value))
    {
        sptr = OXTInterfaceTryToEvalStackFromString(p_value);
        if (sptr == nullptr)
        {
            if (OXTScriptResultIsClear())
                ctxt . SetTheResultToCString("can't build stack from string");
        }
        return sptr;
    }
    
    if (etype == CT_STACK)
        return nullptr;
    else
        sptr = OXTDefaultStackGet()->findstackname_string(p_value);

    if (sptr != nullptr)
        return sptr;

	OXTObject *objptr;
	OXTChunk *tchunk = new (nothrow) OXTChunk(False);
    // AL-2014-11-10: [[ Bug 13972 ]] Parsing the chunk without passing through the context results
    //  in a parse error for unquoted stack and card names, since there is then no handler in which to
    //  create a new unquoted literal variable.
    OXTScriptPoint sp(ctxt, p_value);
	Parse_stat stat;
	{
		OXTErrorsLocked t_locked;
		stat = tchunk->parse(sp, False);
		if (stat == PS_NORMAL)
		{
			uint4 parid;
			if (!tchunk->getobj(ctxt, objptr, parid, True))
				stat = PS_ERROR;
		}
	}
	delete tchunk;
	if (stat == PS_NORMAL)
	{
		switch (objptr->gettype())
		{
		case CT_STACK:
			sptr = (OXTStack *)objptr;
			break;
		case CT_CARD:
			cptr = (OXTCard *)objptr;
			sptr = cptr->getstack();
			break;
		default:
			break;
		}
	}
    else
		if (OXTScriptResultIsClear())
            ctxt . SetTheResultToCString("no such card");
	return sptr;
}

// OXT-Beyond: whether what a go has found so far is still there. A function that
// says the next part of the place to go to ("go to card nextOne() of stack 2")
// can delete it: then there is no such card, which a go says in the result.
static bool OXTGoEnsureIsThere(OXTExecContext& ctxt, const OXTObjectHandle& p_place)
{
	if (!p_place . IsBound() || p_place . IsValid())
		return true;

	ctxt . SetTheResultToCString("no such card");
	return false;
}

// Finds what to go to: the card, or how many of the recent cards back or
// forward, and the window to show it in. False when there is nothing (more) to
// do: it has gone in a widget, or found nothing, and has said so.
// (A function of its own, as the going runs the handlers of openCard and the
// like, and these may go to a card as well: OXT_NOT_DURING_CALLS)
OXT_NOT_DURING_CALLS bool OXTGo::finddestination(OXTExecContext &ctxt, OXTCard *&r_card, bool &r_is_home, bool &r_is_recent, real8 &r_count, OXTStringRef &r_window)
{
	OXTStack *sptr = OXTDefaultStackGet();
	// OXT-Beyond: the background whose cards are meant, or 0. The stack is told only
	// when it looks for the card, as a function in the card's name counts cards too
	uint4 t_background_id = 0;
	OXTCard *&cptr = r_card;
	cptr = NULL;

    ctxt . SetTheResultToEmpty();
    
	// go ( forward | backward ) in widget ...
	if (widget != nil)
	{
		OXTObject *t_object;
		uint32_t t_parid;

		if (!widget->getobj(ctxt, t_object, t_parid, True) || t_object->gettype() != CT_WIDGET)
		{
			ctxt.LegacyThrow(EE_GO_BADWIDGETEXP);
			return false;
		}
		
		if (direction == CT_BACKWARD)
			OXTInterfaceExecGoBackInWidget(ctxt, (OXTWidget*)t_object);
		else
			OXTInterfaceExecGoForwardInWidget(ctxt, (OXTWidget*)t_object);
		
		return false;
	}
	
	if (stack == NULL && background == NULL && card == NULL)
	{
        ctxt . LegacyThrow(EE_GO_NODEST);
        return false;
	}

	r_is_home = false;
	if (stack != NULL)
	{
		switch (stack->etype)
		{
		case CT_HELP:
			sptr = OXTDefaultStackGet()->findstackname(OXTNAME("help"));
			break;
		case CT_HOME:
			r_is_home = true;
			sptr = OXTdispatcher->gethome();
			break;
		case CT_THIS:
		case CT_EXPRESSION:
		case CT_ID:
			if (stack->etype == CT_THIS)
				sptr = OXTDefaultStackGet();
            else if (stack -> etype == CT_ID)
            {
                uinteger_t t_stack_id;
                if (!ctxt . EvalExprAsStrictUInt(stack -> startpos, EE_GO_BADSTACKEXP, t_stack_id))
                    return false;

                sptr = OXTDefaultStackGet()->findstackid(t_stack_id);
            }
            else
			{
                OXTAutoStringRef t_value;
                if (!ctxt . EvalExprAsStringRef(stack -> startpos, EE_GO_BADSTACKEXP, &t_value))
                    return false;

                sptr = findstack(ctxt, *t_value, stack->etype, cptr);
			}

			if (sptr != nullptr && stack->next != NULL)
			{
				OXTObjectHandle t_there(sptr);
				switch (stack->next->etype)
				{
				case CT_ID:
                {
                    uinteger_t t_stack_id;
                    if (!ctxt . EvalExprAsStrictUInt(stack -> next -> startpos, EE_CHUNK_BADSTACKEXP, t_stack_id) ||
                        !OXTGoEnsureIsThere(ctxt, t_there))
                        return false;

                    sptr = sptr -> findsubstackid(t_stack_id);
                }
                    break;
				case CT_EXPRESSION:
                {
                    OXTNewAutoNameRef t_name;
                    if (!ctxt . EvalExprAsNameRef(stack -> next -> startpos, EE_CHUNK_BADSTACKEXP, &t_name) ||
                        !OXTGoEnsureIsThere(ctxt, t_there))
                        return false;

                    sptr = sptr -> findsubstackname(*t_name);
                }
					break;
				default:
                    ctxt . LegacyThrow(EE_CHUNK_BADSTACKEXP);
                    return false;
				}
			}
			break;
		default:
            ctxt . Throw();
            return false;
		}
	}
    
    // SN-2014-05-13 [[ Bug 12423 ]]
    // Temporary fix: stopedit put back where it was before refactoring
    if (sptr != nil)
        sptr -> leaveedit();
	
	OXTObjectHandle t_there(sptr);
	if (background != NULL && sptr != nil)
	{
		OXTControl *bptr = NULL;
		switch (ct_class(background->etype))
		{
		case CT_ORDINAL:
			bptr = sptr->getbackground(background->etype, kOXTEmptyString, CT_GROUP);
			break;
		case CT_ID:
		case CT_EXPRESSION:
        {
            OXTAutoStringRef t_string;
            if (!ctxt . EvalExprAsStringRef(background -> startpos, EE_GO_BADBACKGROUNDEXP, &t_string) ||
                !OXTGoEnsureIsThere(ctxt, t_there))
                return false;

            bptr = sptr->getbackground(background->etype, *t_string, CT_GROUP);
        }
			break;
		default:
			break;
		}
		if (bptr != nil)
			t_background_id = bptr -> getid();
	}
    
	r_count = 0.0;
	r_is_recent = false;
	if (card != NULL && sptr != nil)
	{
		switch (ct_class(card->etype))
		{
		case CT_DIRECT:
			r_is_recent = true;
			switch (card->etype)
			{
            case CT_BACKWARD:
            case CT_FORWARD:
                if (!ctxt . EvalOptionalExprAsDouble(card -> startpos, 1.0, EE_GO_BADCARDEXP, r_count))
                    return false;

                break;
            case CT_START:
            case CT_FINISH:
                break;
            default:
                ctxt . Throw();
                return false;
			}
			break;
		case CT_ORDINAL:
				if (card->etype == CT_RECENT)
					r_is_recent = true;
                // AL-2014-09-10: [[ Bug 13394 ]] Go marked card missing in refactor
                else if (marked)
                    sptr -> setmark();
				sptr -> setbackground(t_background_id);
				cptr = sptr->getchild(card->etype, kOXTEmptyString, card->otype);
				sptr -> clearbackground();
				sptr -> clearmark();
			break;
		case CT_ID:
		case CT_EXPRESSION:
		{
            OXTAutoStringRef t_exp;
            bool t_has_exp = ctxt . EvalExprAsStringRef(card -> startpos, EE_GO_BADCARDEXP, &t_exp);
            if (!OXTGoEnsureIsThere(ctxt, t_there))
                return false;
            if (!t_has_exp)
                return false;

            // AL-2014-09-10: [[ Bug 13394 ]] Go marked card missing in refactor
            if (marked)
                sptr -> setmark();
            
			sptr -> setbackground(t_background_id);
			cptr = sptr->getchild(card->etype, *t_exp, card->otype);
			// (Left set, a "go to card 3 of bkgnd 1" that found no card left the
			// stack counting the cards of that background alone, and every "go"
			// to a card of it by number or name after that failed)
			sptr -> clearbackground();
			sptr -> clearmark();

            // SN-2014-06-03 [[ Bug 12552]] go to url "internet stack path" does not work
            // If getchild() failed, we try to find a stack from the expression
            if (cptr == NULL)
            {
				sptr = findstack(ctxt, *t_exp, CT_STACK, cptr);
				if (sptr == nullptr)
				{
					if (OXTScriptResultIsClear())
						OXTScriptResultSetValue(OXTSTR("No such a card"));

					return false;
				}
				cptr = (OXTCard *)sptr->getchild(CT_THIS, kOXTEmptyString, CT_CARD);
            }
		}
			break;
		default:
			fprintf(stderr, "Go: ERROR no card type %d\n", card->etype);
            ctxt . Throw();
            return false;
		}
	}
	else
        if (cptr == nil && sptr != nil)
        {
            // A background with no card ("go to bkgnd 2") chooses the card
            // and no more, as the background of "go to card 1 of bkgnd 2"
            // does: left set, the stack counted that background's cards
            // alone ("the number of cards") until a later go cleared it.
            sptr -> setbackground(t_background_id);
            cptr = (OXTCard *)sptr->getchild(CT_THIS, kOXTEmptyString, CT_CARD);
            sptr -> clearbackground();
        }

	if (thisstack)
		return true;

	// (What says the window can delete the card)
	OXTObjectHandle t_card_there(cptr);
	return ctxt . EvalOptionalExprAsNullableStringRef(window, EE_GO_BADWINDOWEXP, r_window) &&
		OXTGoEnsureIsThere(ctxt, t_card_there);
}

void OXTGo::exec_ctxt(OXTExecContext &ctxt)
{
	OXTCard *cptr;
	bool t_is_home, t_is_recent;
	real8 n;
	OXTAutoStringRef t_window;
	if (!finddestination(ctxt, cptr, t_is_home, t_is_recent, n, &t_window))
		return;

    ctxt . SetLineAndPos(line, pos);
	if (t_is_home)
		OXTInterfaceExecGoHome(ctxt, cptr);
	else if (t_is_recent)
	{
		switch (ct_class(card->etype))
		{
		case CT_DIRECT:
			switch (card->etype)
			{
			case CT_BACKWARD:
			case CT_FORWARD:
				OXTInterfaceExecGoCardRelative(ctxt, card->etype == CT_FORWARD, n);
				break;
			case CT_START:
			case CT_FINISH:
				OXTInterfaceExecGoCardEnd(ctxt, card->etype == CT_START);
				break;
			default:
				break;
			}
			break;
		case CT_ORDINAL:
			OXTInterfaceExecGoRecentCard(ctxt);
			break;
		default:
			break;
		}
	}
	else if (window != nil)
		OXTInterfaceExecGoCardInWindow(ctxt, cptr, *t_window, visibility_type, thisstack == True);
	else
        OXTInterfaceExecGoCardAsMode(ctxt, cptr, mode, visibility_type, thisstack == True);
}

OXTHide::~OXTHide()
{
	delete object;
	delete effect;
}

Parse_stat OXTHide::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.next(type) == PS_NORMAL)
		if (sp.lookup(SP_SHOW, te) == PS_NORMAL)
		{
			if (te->which == SO_CARD || te->which == SO_BACKGROUND)
			{
				OXTScriptPoint oldsp(sp);
				if (sp.skip_token(SP_FACTOR, TT_CLASS, CT_CARD) == PS_NORMAL)
				{
					card = (Show_object)te->which == SO_CARD;
					which = SO_PICTURE;
					return PS_NORMAL;
				}
				if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_WINDOW) == PS_NORMAL)
				{
					which = SO_PALETTE;
					return PS_NORMAL;
				}
				sp = oldsp;
				sp.backup();
			}
			else
			{
				which = (Show_object)te->which;
				if (which == SO_GROUPS)
					return PS_NORMAL;
				if (which == SO_WINDOW)
				{
					sp.backup();
					which = SO_OBJECT;
				}
				else
					if (which == SO_PICTURE)

						sp.skip_token(SP_FACTOR, TT_OF);
					else
					{
						while (sp.skip_token(SP_SHOW, TT_UNDEFINED) == PS_NORMAL)
							;
						return PS_NORMAL;
					}
			}
		}
		else
			sp.backup();
	else
	{
		sp.adderror(PE_HIDE_BADTARGET);
		return PS_ERROR;
	}
	object = new (nothrow) OXTChunk(False);
	if (object->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_HIDE_BADTARGET);
		return PS_ERROR;
	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED) == PS_NORMAL)
	{
		sp.skip_token(SP_COMMAND, TT_STATEMENT, S_VISUAL);
		effect = new (nothrow) OXTVisualEffect;
		if (effect->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_HIDE_BADEFFECT);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTHide::exec_ctxt(OXTExecContext &ctxt)
{
	switch (which)
	{
	case SO_GROUPS:
		OXTInterfaceExecHideGroups(ctxt);
		break;
	case SO_OBJECT:
    {
		OXTObjectPtr t_target;
        if (!object->getobj(ctxt, t_target, True))
		{
            ctxt . LegacyThrow(EE_HIDE_NOOBJ);
            return;
		}
		if (effect != NULL)
			OXTInterfaceExecHideObjectWithEffect(ctxt, t_target, effect);
		else
			OXTInterfaceExecHideObject(ctxt, t_target);
    }
		break;
	case SO_MENU:
		OXTInterfaceExecHideMenuBar(ctxt);
		break;
	case SO_TASKBAR:
		OXTInterfaceExecHideTaskBar(ctxt);
		break;
	case SO_MESSAGE:
		OXTIdeExecHideMessageBox(ctxt);
		break;
	default:
		break;
    }
}

OXTLock::~OXTLock(void)
{
	delete rect;
}

Parse_stat OXTLock::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
    sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_LOCK_NOTARGET);
		return PS_ERROR;
	}
	if (sp.lookup(SP_LOCK, te) != PS_NORMAL)
	{
		sp.adderror(PE_LOCK_NOTTARGET);
		return PS_ERROR;
	}
	which = (Lock_constants)te->which;
	if (which == LC_ERRORS)
		sp.skip_token(SP_LOCK, TT_UNDEFINED);
	else if (which == LC_SCREEN)
	{
		// MW-2011-09-13: [[ Effects ]] Add a 'lock screen for effect' clause.
		if (sp . skip_token(SP_REPEAT, TT_UNDEFINED, RF_FOR) == PS_NORMAL)
		{
			if (sp . skip_token(SP_COMMAND, TT_STATEMENT, S_VISUAL) == PS_NORMAL &&
				sp . skip_token(SP_VISUAL, TT_VISUAL, VE_EFFECT) == PS_NORMAL)
			{
				// MW-2011-09-24: [[ Effects ]] Add an optional 'in rect <rect>' clause.
				if (sp . skip_token(SP_FACTOR, TT_IN, PT_IN) == PS_NORMAL)
				{
					if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_RECTANGLE) != PS_NORMAL)
					{
						sp.adderror(PE_LOCK_NORECT);
						return PS_ERROR;
					}
					
					if (sp . parseexp(False, True, &rect) != PS_NORMAL)
					{
						sp.adderror(PE_LOCK_BADRECT);
						return PS_ERROR;
					}
				}
				
				which = LC_SCREEN_FOR_EFFECT;
			}
			else 
			{
				sp.adderror(PE_LOCK_NOTTARGET);
				return PS_ERROR;
			}
		}
	}
			
	return PS_NORMAL;
}

void OXTLock::exec_ctxt(OXTExecContext &ctxt)
{
	
	switch(which)
	{
	case LC_COLORMAP:
		OXTLegacyExecLockColormap(ctxt);
		break;
	case LC_CURSOR:
		OXTInterfaceExecLockCursor(ctxt);
		break;
	case LC_ERRORS:
		OXTEngineExecLockErrors(ctxt);
		break;
	case LC_MENUS:
		OXTInterfaceExecLockMenus(ctxt);
		break;
	case LC_MSGS:
		OXTEngineExecLockMessages(ctxt);
		break;
	case LC_MOVES:
		OXTInterfaceExecLockMoves(ctxt);
		break;
	case LC_RECENT:
		OXTInterfaceExecLockRecent(ctxt);
		break;
	case LC_SCREEN:
		OXTInterfaceExecLockScreen(ctxt);
		break;
	// MW-2011-09-13: [[ Effects ]] If the screen is not locked capture a snapshot
	//   of the default stack.
	case LC_SCREEN_FOR_EFFECT:
		{
			OXTRectangle t_region;
            OXTRectangle *t_region_ptr;
            t_region_ptr = &t_region;
            if (!ctxt . EvalOptionalExprAsRectangle(rect, nil, EE_LOCK_BADRECT, t_region_ptr))
                return;
			
			OXTInterfaceExecLockScreenForEffect(ctxt, t_region_ptr);
		}
		break;
    case LC_CLIPBOARD:
        OXTPasteboardExecLockClipboard(ctxt);
        break;
	default:
		break;
    }
}

OXTPop::~OXTPop()
{
	delete dest;
}

Parse_stat OXTPop::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_CHUNK) != PS_NORMAL)
	{
		sp.adderror(PE_POP_NOCARD);
		return PS_ERROR;
	}
	if (sp.next(type) != PS_NORMAL)
		return PS_NORMAL;
	if (sp.lookup(SP_FACTOR, te) != PS_NORMAL || te->type != TT_PREP)
	{
		sp.backup();
		return PS_NORMAL;
	}
	prep = (Preposition_type)te->which;

	if (prep != PT_BEFORE && prep != PT_INTO && prep != PT_AFTER)
	{
		sp.adderror(PE_POP_BADPREP);
		return PS_ERROR;
	}
	dest = new (nothrow) OXTChunk(True);
	if (dest->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_POP_BADCHUNK);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

void OXTPop::exec_ctxt(OXTExecContext &ctxt)
{
	if (dest == NULL) 
		OXTInterfaceExecPopToLast(ctxt);
	else
	{
		OXTAutoStringRef t_element;
		OXTInterfaceExecPop(ctxt, &t_element);

		if (dest->set(ctxt, prep, *t_element))
            return;
        ctxt . LegacyThrow(EE_POP_CANTSET);
    }

}

OXTPush::~OXTPush()
{
	delete card;
}

// Syntax:
//   push recent [ card ]
//   push card
//   push <chunk>
Parse_stat OXTPush::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_RECENT) == PS_NORMAL)
	{
		recent = True;
		sp.skip_token(SP_FACTOR, TT_CHUNK, CT_CARD);
	}
	else
	{
		// MW-2007-07-03: [[ Bug 5339 ]] First attempt to parse 'card' on its own, and
		//   if this fails, backup and attempt to parse a chunk.
		if (sp . skip_token(SP_FACTOR, TT_CHUNK, CT_CARD) == PS_NORMAL)
		{
			Symbol_type t_type;
			Parse_stat t_stat;
			t_stat = sp . next(t_type);
			if (t_stat == PS_EOL || t_stat == PS_EOF)
				return PS_NORMAL;

			sp . backup();
			sp . backup();
		}

		card = new (nothrow) OXTChunk(False);
		if (card -> parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_PUSH_BADEXP);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTPush::exec_ctxt(OXTExecContext &ctxt)
{
    if (card == NULL)
	{
		if (recent)
			OXTInterfaceExecPushRecentCard(ctxt);
		else
			OXTInterfaceExecPushCurrentCard(ctxt);
	}
	else
	{
		OXTObject *optr;
		uint4 parid;
        if (!card->getobj(ctxt, optr, parid, True))
		{
            ctxt . LegacyThrow(EE_PUSH_NOTARGET);
            return;
		}
		if (optr->gettype() != CT_CARD)
		{
            ctxt . LegacyThrow(EE_PUSH_NOTACARD);
            return;
		}
		OXTInterfaceExecPushCard(ctxt, (OXTCard *)optr);
    }
}

OXTSave::~OXTSave()
{
	delete target;
	delete filename;
    delete format;
}

Parse_stat OXTSave::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	target = new (nothrow) OXTChunk(False);
	if (target->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_SAVE_BADEXP);
		return PS_ERROR;
	}

	/* Parse optional "as _" clause */
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AS) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &filename) != PS_NORMAL)
		{
			sp.adderror(PE_SAVE_BADFILEEXP);
			return PS_ERROR;
		}
	}

	/* Parse optional "with format _" or "with newest format" clauses */
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		if (sp.skip_token(SP_FACTOR, TT_PREP, PT_NEWEST) == PS_NORMAL)
		{
			if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_FORMAT) != PS_NORMAL)
			{
				sp.adderror(PE_SAVE_BADFORMATEXP);
				return PS_ERROR;
			}
			newest_format = true;
		}
		else
		{
			if (sp.skip_token(SP_FACTOR, TT_FUNCTION, F_FORMAT) != PS_NORMAL)
			{
				sp.adderror(PE_SAVE_BADFORMATEXP);
				return PS_ERROR;
			}
			if (sp.parseexp(False, True, &format) != PS_NORMAL)
			{
				sp.adderror(PE_SAVE_BADFORMATEXP);
				return PS_ERROR;
			}
		}
	}

	return PS_NORMAL;
}

void OXTSave::exec_ctxt(OXTExecContext &ctxt)
{
    OXTObject *optr;
	uint4 parid;

    if (!target->getobj(ctxt, optr, parid, True))
	{
        ctxt . LegacyThrow(EE_SAVE_NOTARGET);
        return;
	}
	if (optr->gettype() != CT_STACK)
	{
        ctxt . LegacyThrow(EE_SAVE_NOTASTACK);
        return;
	}

	OXTStack *t_stack = static_cast<OXTStack *>(optr);
	OXTObjectHandle t_there(optr);

	OXTAutoStringRef t_filename;
	if (filename != NULL)
	{
        if (!ctxt . EvalExprAsStringRef(filename, EE_SAVE_BADNOFILEEXP, &t_filename))
            return;
	}

	OXTAutoStringRef t_format;
	if (format != NULL)
	{
		if (!ctxt.EvalExprAsStringRef(format, EE_SAVE_BADNOFORMATEXP, &t_format))
			return;
	}

	if (!ctxt . EnsureObjectIsThere(t_there, EE_SAVE_NOTARGET))
		return;

	if (NULL != filename)
	{
		if (NULL != format)
		{
			OXTInterfaceExecSaveStackAsWithVersion(ctxt, t_stack, *t_filename, *t_format);
		}
		else if (newest_format)
		{
			OXTInterfaceExecSaveStackAsWithNewestVersion(ctxt, t_stack, *t_filename);
		}
		else
		{
			OXTInterfaceExecSaveStackAs(ctxt, t_stack, *t_filename);
		}
	}
	else
	{
		if (NULL != format)
		{
			OXTInterfaceExecSaveStackWithVersion(ctxt, t_stack, *t_format);
		}
		else if (newest_format)
		{
			OXTInterfaceExecSaveStackWithNewestVersion(ctxt, t_stack);
		}
		else
		{
			OXTInterfaceExecSaveStack(ctxt, t_stack);
		}
	}
}

OXTShow::~OXTShow()
{
	delete ton;
	delete location;
	delete effect;
}

Parse_stat OXTShow::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
	if (sp.next(type) == PS_NORMAL)
		if (sp.lookup(SP_SHOW, te) == PS_NORMAL)
		{
			which = (Show_object)te->which;
			switch (which)
			{
			case SO_CARD:
			case SO_BACKGROUND:
				if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_PICTURE) == PS_NORMAL)
				{
					card = which == SO_CARD;
					which = SO_PICTURE;
					return PS_NORMAL;
				}
				if (sp.skip_token(SP_SHOW, TT_UNDEFINED, SO_WINDOW) == PS_NORMAL)
				{
					which = SO_PALETTE;
					return PS_NORMAL;
				}
				sp.backup();
				which = SO_OBJECT;
				break;
			case SO_ALL:
			case SO_MARKED:
				if (sp.skip_token(SP_FACTOR,
				                  TT_CLASS, CT_CARD) != PS_NORMAL)
				{
					sp.adderror(PE_SHOW_BADTARGET);
					return PS_ERROR;
				}
				return PS_NORMAL;
			case SO_GROUPS:
				return PS_NORMAL;
			case SO_PICTURE:
				sp.skip_token(SP_FACTOR, TT_OF);
				break;
			case SO_WINDOW:
				sp.backup();
				which = SO_OBJECT;
				break;
			default:
				while (sp.skip_token(SP_SHOW, TT_UNDEFINED) == PS_NORMAL)
					;
				if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
				{
					if (sp.parseexp(False, True, &location) != PS_NORMAL)
					{
						sp.adderror(PE_SHOW_BADLOCATION);
						return PS_ERROR;
					}
				}
				return PS_NORMAL;
			}
		}
		else
			sp.backup();
	else
	{
		sp.adderror(PE_SHOW_BADTARGET);
		return PS_ERROR;
	}
	ton = new (nothrow) OXTChunk(False);
	if (ton->parse(sp, False) != PS_NORMAL)
	{
		sp.adderror(PE_SHOW_BADTARGET);
		return PS_ERROR;
	}
	// OXT-Beyond: "show <path> in finder" (or "in explorer", the same on
	// every system) reveals a file or folder in the desktop's file manager.
	// From HyperXTalk (Emily-Elizabeth Howard, commit fa24a0db, #539),
	// without its words in the show table: "finder" and "explorer" are no
	// words of the language, so "show finder", a variable or a control of
	// that name, is read as before. Before, "show <path> in finder"
	// compiled as "show <path>" followed by a call of a handler "in", and
	// stopped when it ran, as no object has a path for its name. "show
	// button 1 in finder", which named an object, showed it before it
	// stopped, and still does: an object's reference is never read as a
	// path here
	if (ton->noobjectchunks())
	{
		OXTScriptPoint t_before_in(sp);
		Symbol_type t_type;
		if (sp.skip_token(SP_FACTOR, TT_IN, PT_IN) == PS_NORMAL &&
			sp.next(t_type) == PS_NORMAL && t_type == ST_ID &&
			(sp.token_is_cstring("finder") || sp.token_is_cstring("explorer")))
		{
			reveal = true;
			return PS_NORMAL;
		}
		sp.restore(t_before_in);
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &location) != PS_NORMAL)
		{
			sp.adderror(PE_SHOW_BADLOCATION);
			return PS_ERROR;
		}
	}
	else
		if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_CARD) == PS_NORMAL
		        || sp.skip_token(SP_FACTOR, TT_CLASS, CT_CARD) == PS_NORMAL)
			which = SO_CARD;
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED) == PS_NORMAL)
	{
		sp.skip_token(SP_COMMAND, TT_STATEMENT, S_VISUAL);
		effect = new (nothrow) OXTVisualEffect;
		if (effect->parse(sp) != PS_NORMAL)
		{
			sp.adderror(PE_SHOW_BADEFFECT);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}

void OXTShow::exec_ctxt(OXTExecContext &ctxt)
{
	if (reveal)
	{
		OXTAutoStringRef t_path;
		if (!ctxt . EvalExprAsStringRef(ton, EE_SHOW_NOOBJ, &t_path))
			return;
		OXTFilesExecRevealFile(ctxt, *t_path);
		return;
	}

	switch (which)
	{
	case SO_GROUPS:
		OXTInterfaceExecShowGroups(ctxt);
		break;
	case SO_ALL:
		OXTInterfaceExecShowAllCards(ctxt);
		break;
	case SO_MARKED:
		OXTInterfaceExecShowMarkedCards(ctxt);
		break;
	case SO_CARD:
	{
        uinteger_t t_count;

        if (ton == nil)
        {
            ctxt . LegacyThrow(EE_SHOW_BADNUMBER);
            return;
        }
        else if (!ctxt . EvalOptionalExprAsUInt(ton, 0, EE_SHOW_BADNUMBER, t_count))
            return;

		OXTInterfaceExecShowCards(ctxt, t_count);
	}
		break;
	case SO_PICTURE:
		break;
	case SO_OBJECT:
    {
		OXTObjectPtr t_target;
        if (!ton->getobj(ctxt, t_target, True))
		{
            ctxt . LegacyThrow(EE_SHOW_NOOBJ);
            return;
		}
		OXTPoint t_location;
        OXTPoint *t_location_ptr = &t_location;
        OXTObjectHandle t_there(t_target . object);
        if (!ctxt . EvalOptionalExprAsPoint(location, nil, EE_SHOW_NOLOCATION, t_location_ptr) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_SHOW_NOOBJ))
            return;

		if (effect != NULL)
			OXTInterfaceExecShowObjectWithEffect(ctxt, t_target, t_location_ptr, effect);
		else
			OXTInterfaceExecShowObject(ctxt, t_target, t_location_ptr);
    }
		break;
	case SO_MENU:
		OXTInterfaceExecShowMenuBar(ctxt);
		break;
	case SO_TASKBAR:
		OXTInterfaceExecShowTaskBar(ctxt);
		break;
	case SO_MESSAGE:
		OXTIdeExecShowMessageBox(ctxt);
		break;
	default:
		break;
    }
}

OXTSubwindow::~OXTSubwindow()
{
	delete target;
	delete at;
	delete parent;
	delete aligned;
	
	delete widget;
	delete properties;
}

Parse_stat OXTSubwindow::parse(OXTScriptPoint &sp)
{
	initpoint(sp);
	
	if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_WIDGET) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &widget) != PS_NORMAL)
		{
			sp.adderror(PE_SUBWINDOW_BADEXP);
			return PS_ERROR;
		}
	}
	else
	{
		target = new (nothrow) OXTChunk(False);
		if (target->parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_SUBWINDOW_BADEXP);
			return PS_ERROR;
		}
	}
	
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_AT) == PS_NORMAL)
	{
		if (sp.parseexp(False, True, &at) != PS_NORMAL)
		{
			sp.adderror(PE_SUBWINDOW_BADEXP);
			return PS_ERROR;
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_IN) == PS_NORMAL)
	{
		// (OXT-Beyond: nothing could follow "in this stack", so that "aligned to top" after it was an error)
		if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_THIS) == PS_NORMAL)
		{
			sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK);
			thisstack = True;
		}
		else if (sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK) == PS_NORMAL)
		{
			sp.skip_token(SP_FACTOR, TT_OF);
			sp.skip_token(SP_FACTOR, TT_CHUNK, CT_STACK);

			if (sp.parseexp(False, True, &parent) != PS_NORMAL)
			{
				sp.adderror(PE_SUBWINDOW_BADEXP);
				return PS_ERROR;
			}
		}
	}
	if (sp.skip_token(SP_FACTOR, TT_PREP, PT_ALIGNED) == PS_NORMAL)
	{
		sp.skip_token(SP_FACTOR, TT_TO, PT_TO);
		if (sp.parseexp(False, True, &aligned) != PS_NORMAL)
		{
			sp.adderror(PE_SUBWINDOW_BADEXP);
			return PS_ERROR;
		}

	}
	if (sp.skip_token(SP_REPEAT, TT_UNDEFINED, RF_WITH) == PS_NORMAL)
	{
		sp.skip_token(SP_FACTOR, TT_PROPERTY, P_PROPERTIES);
		if (sp.parseexp(False, True, &properties) != PS_NORMAL)
		{
			sp.adderror(PE_SUBWINDOW_BADEXP);
			return PS_ERROR;
		}
	}
	return PS_NORMAL;
}


void OXTSubwindow::exec_ctxt(OXTExecContext &ctxt)
{
	if (widget != nil)
	{
		OXTNewAutoNameRef t_kind;
		if (!ctxt.EvalExprAsNameRef(widget, EE_SUBWINDOW_BADEXP, &t_kind))
			return;
		
		OXTPoint t_at;
		OXTPoint *t_at_ptr = &t_at;
		if (!ctxt.EvalOptionalExprAsPoint(at, nil, EE_SUBWINDOW_BADEXP, t_at_ptr))
			return;
		
		OXTAutoArrayRef t_properties;
		if (!ctxt.EvalOptionalExprAsArrayRef(properties, kOXTEmptyArray, EE_SUBWINDOW_BADEXP, &t_properties))
			return;
		
		OXTInterfaceExecPopupWidget(ctxt, *t_kind, t_at_ptr, *t_properties);
		return;
	}
	
	
	OXTObject *optr;
	OXTNewAutoNameRef optr_name;
	uint4 parid;
	ctxt . SetTheResultToEmpty();

    // Need to have a second OXTExecContext as getobj may throw a non-fatal error
    OXTExecContext ctxt2(ctxt);
	bool t_is_object;
	{
		OXTErrorsLocked t_locked;
		t_is_object = target -> getobj(ctxt2, optr, parid, True);
	}
    if (!t_is_object
        || (optr->gettype() != CT_BUTTON && optr->gettype() != CT_STACK))
	{
		// OXT-Beyond: an object that is neither a button nor a stack
		// ("popup field 1", "popup card 1") is taken by its value, as a
		// stack's name, like any other expression. Before, the object
		// was kept and a field or a card was then used as if it were a
		// stack, which crashed the engine (HyperCard stacks call an
		// external "popUp" with a field's number)
		optr = nil;
        if (!ctxt . EvalExprAsNameRef(target, EE_SUBWINDOW_BADEXP, &optr_name))
            return;
    }

	// OXT-Beyond: (a function that says where, or in which stack, can delete the
	// button or the stack)
	OXTObjectHandle t_there(optr);

	if (optr != nil && optr -> gettype() == CT_BUTTON)
	{
		if (mode != WM_POPUP)
		{
            ctxt . LegacyThrow(EE_SUBWINDOW_NOSTACK, *optr_name);
            return;
		}

		OXTPoint t_location;
        OXTPoint *t_location_ptr = &t_location;
        if (!ctxt . EvalOptionalExprAsPoint(at, nil, EE_SUBWINDOW_BADEXP, t_location_ptr) ||
            !ctxt . EnsureObjectIsThere(t_there, EE_SUBWINDOW_BADEXP))
            return;

		OXTInterfaceExecPopupButton(ctxt, (OXTButton *)optr, t_location_ptr);
	}
	else
	{
		switch (mode)
		{
		case WM_TOP_LEVEL:
		case WM_MODELESS:
		case WM_PALETTE:
		case WM_MODAL:
			if (*optr_name != nil)
				OXTInterfaceExecOpenStackByName(ctxt, *optr_name, mode);
			else
				OXTInterfaceExecOpenStack(ctxt, (OXTStack *)optr, mode);
		break;
		case WM_SHEET:
		case WM_DRAWER:
			{
				OXTNewAutoNameRef t_parent_name;
                if (!ctxt . EvalOptionalExprAsNullableNameRef(parent, EE_SUBWINDOW_BADEXP, &t_parent_name) ||
                    !ctxt . EnsureObjectIsThere(t_there, EE_SUBWINDOW_BADEXP))
                    return;

				if (mode == WM_SHEET)
				{
					if (*optr_name != nil)
						OXTInterfaceExecSheetStackByName(ctxt, *optr_name, *t_parent_name, thisstack == True);
					else
						OXTInterfaceExecSheetStack(ctxt, (OXTStack *)optr, *t_parent_name, thisstack == True);
				}
				else
				{
					Window_position t_pos = WP_DEFAULT;
					Object_pos t_align = OP_CENTER;
					if (at != NULL)
					{
                        OXTAutoStringRef t_position_data;
                        if (!ctxt . EvalExprAsStringRef(at, EE_SUBWINDOW_BADEXP, &t_position_data))
                            return;

						OXTAutoStringRef t_position;
						OXTAutoStringRef t_alignment;
						uindex_t t_delimiter;

                        if (aligned != NULL)
                        {
                            if (!ctxt . EvalExprAsStringRef(aligned, EE_SUBWINDOW_BADEXP, &t_alignment))
                                return;

                            t_position = *t_position_data;
                        }
						else if (OXTStringFirstIndexOfChar(*t_position_data, ',', 0, kOXTCompareExact, t_delimiter))
						{
							if (!OXTStringCopySubstring(*t_position_data, OXTRangeMake(0, t_delimiter), &t_position) ||
								!OXTStringCopySubstring(*t_position_data, OXTRangeMakeMinMax(t_delimiter + 1, OXTStringGetLength(*t_position_data)), &t_alignment))
							{
								ctxt . Throw();
								return;
							}
						}
                        // AL-2014-04-07: [[ Bug 12138 ]] 'drawer ... at <position>' codepath resulted in t_position uninitialised
                        else
                            t_position = *t_position_data;
                        
						if (OXTStringIsEqualToCString(*t_position, "right", kOXTCompareCaseless))
							t_pos = WP_PARENTRIGHT;
						else if (OXTStringIsEqualToCString(*t_position, "left", kOXTCompareCaseless))
							t_pos = WP_PARENTLEFT;
						else if (OXTStringIsEqualToCString(*t_position, "top", kOXTCompareCaseless))
							t_pos = WP_PARENTTOP;
						else if (OXTStringIsEqualToCString(*t_position, "bottom", kOXTCompareCaseless))
							t_pos = WP_PARENTBOTTOM;
						if (*t_alignment != nil)
						{
							if (OXTStringIsEqualToCString(*t_alignment, "right", kOXTCompareCaseless))
								t_align = OP_RIGHT;
							else if (OXTStringIsEqualToCString(*t_alignment, "bottom", kOXTCompareCaseless))
								t_align = OP_BOTTOM;
							else if (OXTStringIsEqualToCString(*t_alignment, "top", kOXTCompareCaseless))
								t_align = OP_TOP;
							else if (OXTStringIsEqualToCString(*t_alignment, "left", kOXTCompareCaseless))
								t_align = OP_LEFT;
							else if (OXTStringIsEqualToCString(*t_alignment, "center", kOXTCompareCaseless))
								t_align = OP_CENTER;
						}
					}
					if (!ctxt . EnsureObjectIsThere(t_there, EE_SUBWINDOW_BADEXP))
						return;
					if (optr == nil)
						OXTInterfaceExecDrawerStackByName(ctxt, *optr_name, *t_parent_name, thisstack == True, t_pos, t_align);
					else
						OXTInterfaceExecDrawerStack(ctxt, (OXTStack *)optr, *t_parent_name, thisstack == True, t_pos, t_align);
				}
				break;
			}
		case WM_PULLDOWN:
		case WM_POPUP:
		case WM_OPTION:
		{
			OXTPoint t_location;
            OXTPoint *t_location_ptr = &t_location;
            if (!ctxt . EvalOptionalExprAsPoint(at, nil, EE_SUBWINDOW_BADEXP, t_location_ptr) ||
                !ctxt . EnsureObjectIsThere(t_there, EE_SUBWINDOW_BADEXP))
                return;

			if (optr == nil)
				OXTInterfaceExecPopupStackByName(ctxt, *optr_name, t_location_ptr, mode);
			else
				OXTInterfaceExecPopupStack(ctxt, (OXTStack *)optr, t_location_ptr, mode);
		}
		break;
		default:
			fprintf(stderr, "Subwindow: ERROR bad mode\n");
			break;
		}
    }
}

OXTUnlock::~OXTUnlock()
{
	delete effect;
}


Parse_stat OXTUnlock::parse(OXTScriptPoint &sp)
{
	Symbol_type type;
	const LT *te;

	initpoint(sp);
    sp.skip_token(SP_FACTOR, TT_THE);
	if (sp.next(type) != PS_NORMAL)
	{
		sp.adderror(PE_UNLOCK_NOTARGET);
		return PS_ERROR;
	}
	if (sp.lookup(SP_LOCK, te) != PS_NORMAL)
	{
		sp.adderror(PE_UNLOCK_NOTTARGET);
		return PS_ERROR;
	}
	which = (Lock_constants)te->which;
	if (which == LC_SCREEN)
	{
		if (sp.skip_token(SP_REPEAT, TT_UNDEFINED) == PS_NORMAL)
		{
			sp.skip_token(SP_COMMAND, TT_STATEMENT, S_VISUAL);
			effect = new (nothrow) OXTVisualEffect;
			if (effect->parse(sp) != PS_NORMAL)
			{
				sp.adderror(PE_UNLOCK_BADEFFECT);
				return PS_ERROR;
			}
		}
	}
	else
		if (which == LC_ERRORS)
			sp.skip_token(SP_LOCK, TT_UNDEFINED);
	return PS_NORMAL;
}

void OXTUnlock::exec_ctxt(OXTExecContext &ctxt)
{
	switch (which)
	{
		case LC_COLORMAP:
			OXTLegacyExecUnlockColormap(ctxt);
			break;
		case LC_CURSOR:
			OXTInterfaceExecUnlockCursor(ctxt);
			break;
		case LC_ERRORS:
			OXTEngineExecUnlockErrors(ctxt);
			break;
		case LC_MENUS:
			OXTInterfaceExecUnlockMenus(ctxt);
			break;
		case LC_MSGS:
			OXTEngineExecUnlockMessages(ctxt);
			break;
		case LC_MOVES:
			OXTInterfaceExecUnlockMoves(ctxt);
			break;
		case LC_RECENT:
			OXTInterfaceExecUnlockRecent(ctxt);
			break;
		case LC_SCREEN:
			if (effect != nil)
				OXTInterfaceExecUnlockScreenWithEffect(ctxt, effect);
			else
				OXTInterfaceExecUnlockScreen(ctxt);
			break;
        case LC_CLIPBOARD:
            OXTPasteboardExecUnlockClipboard(ctxt);
            break;
		default:
			break;
    }
}
