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

#include "scriptpt.h"

#include "handler.h"
#include "object.h"
#include "dispatch.h"
#include "stack.h"
#include "aclip.h"
#include "vclip.h"
#include "card.h"
#include "group.h"
#include "button.h"
#include "field.h"
#include "image.h"
#include "graphic.h"
#include "eps.h"
#include "scrolbar.h"
#include "player.h"
#include "sellst.h"
#include "stacklst.h"
#include "cardlst.h"
#include "chunk.h"
#include "oxterror.h"
#include "util.h"
#include "variable.h"

#include "globals.h"
#include "currentstacks.h"
#include "engine-settings.h"

#include "exec.h"

////////////////////////////////////////////////////////////////////////////////

static bool OXTChunkTermIsNestable(Chunk_term p_chunk_term)
{
	switch (p_chunk_term)
	{
		case CT_STACK:
		case CT_GROUP:
		case CT_LAYER:
		case CT_ELEMENT:
			return true;
		default:
			return false;
	}
}

static bool OXTChunkTermHasRange(Chunk_term p_chunk_term)
{
	return p_chunk_term >= CT_LINE && p_chunk_term < CT_ELEMENT;
}

////////////////////////////////////////////////////////////////////////////////

OXTCRef::OXTCRef()
{
	etype = otype = ptype = CT_UNDEFINED;
	startpos = endpos = NULL;
	next = NULL;
}

OXTCRef::~OXTCRef()
{
	delete startpos;
	delete endpos;
}

// The variable of a chunk with the keys of an element, which are worked out once
class OXTChunkElement: public OXTExpression
{
public:
	// (nil where the chunk is not of a variable, and then it is not asked)
	explicit OXTChunkElement(OXTVarref *p_variable)
		: m_variable(p_variable)
	{
	}

	~OXTChunkElement(void)
	{
		delete m_element;
	}

	// The element, or nil and an error
	OXTContainer *fetch(OXTExecContext& ctxt)
	{
		if (m_element != nil)
		{
			m_variable -> refetch(ctxt, *m_element);
			return m_element;
		}

		OXTContainer *t_element = new (nothrow) OXTContainer;
		if (t_element == nil)
			ctxt . LegacyThrow(EE_NO_MEMORY);
		else if (m_variable -> evalcontainer(ctxt, *t_element))
			m_element = t_element;
		else
			delete t_element;
		return m_element;
	}

	virtual void eval_ctxt(OXTExecContext& ctxt, OXTExecValue& r_value)
	{
		OXTContainer *t_element = fetch(ctxt);
		if (t_element == nil || !t_element -> eval_ctxt(ctxt, r_value))
			ctxt . Throw();
	}

private:
	OXTVarref *const m_variable;
	OXTContainer *m_element = nullptr;
};

// What a chunk has found so far, and goes on with (OXTSamePlace)
class OXTChunkPlace
{
public:
	OXTChunkPlace(OXTExecContext& ctxt, OXTVarref *p_variable, OXTChunkPlace *p_outer)
		: context(&ctxt), outer(p_outer), element(p_variable)
	{
	}

	// The run of the handler that it is for
	OXTExecContext *const context;

	// The one of the same statement in another run, which waits for a function that runs it again
	OXTChunkPlace *const outer;

	OXTChunkElement element;
	OXTAutoStringRef url;

	bool hasobject(void) const
	{
		return m_has_object;
	}

	// (nil if it has been deleted meanwhile, or the card that it is on)
	OXTObjectPtr getobject(void) const
	{
		OXTObjectPtr t_object = m_object . getObjectPtr();
		if (t_object . object != nil && m_has_card && t_object . object -> getcard(t_object . part_id) == nil)
			return OXTObjectPtr();
		return t_object;
	}

	void setobject(const OXTObjectPtr& p_object)
	{
		// (One that is gone already, while its own handler goes on, is found again each time: "me")
		if (p_object . object -> isdeleted())
			return;
		m_object = p_object;
		m_has_object = true;
		m_has_card = p_object . part_id != 0 && p_object . object -> getcard(p_object . part_id) != nil;
	}

	bool getnumber(Chunk_term p_chunk_type, bool p_last, int64_t& r_number) const
	{
		int t_index = indexof(p_chunk_type, p_last);
		if ((m_has_numbers & (1 << t_index)) == 0)
			return false;
		r_number = m_numbers[t_index];
		return true;
	}

	void setnumber(Chunk_term p_chunk_type, bool p_last, int64_t p_number)
	{
		int t_index = indexof(p_chunk_type, p_last);
		m_numbers[t_index] = p_number;
		m_has_numbers |= 1 << t_index;
	}

private:
	static int indexof(Chunk_term p_chunk_type, bool p_last)
	{
		return (p_chunk_type - CT_LINE) * 2 + (p_last ? 1 : 0);
	}

	OXTObjectPartHandle m_object;
	bool m_has_object = false;
	bool m_has_card = false;

	// The first and the last of each part, CT_LINE to CT_BYTE, and a bit for each that is there
	int64_t m_numbers[(CT_BYTE - CT_LINE + 1) * 2];
	uint32_t m_has_numbers = 0;
};

bool OXTSamePlace::Begin(OXTExecContext& ctxt, OXTChunk *p_chunks)
{
	m_chunks = p_chunks;
	for (OXTChunk *t_chunk = p_chunks; t_chunk != nil; t_chunk = t_chunk -> next)
	{
		void *t_storage = OXTFrameAllocate(sizeof(OXTChunkPlace));
		if (t_storage == nil)
		{
			End(t_chunk);
			ctxt . LegacyThrow(EE_NO_MEMORY);
			return false;
		}

		t_chunk -> m_place = ::new (t_storage) OXTChunkPlace(ctxt, t_chunk -> destvar, t_chunk -> m_place);
	}
	return true;
}

// Ends it for the chunks before p_end
void OXTSamePlace::End(OXTChunk *p_end)
{
	for (OXTChunk *t_chunk = m_chunks; t_chunk != p_end; t_chunk = t_chunk -> next)
	{
		OXTChunkPlace *t_place = t_chunk -> m_place;
		t_chunk -> m_place = t_place -> outer;
		t_place -> ~OXTChunkPlace();
		OXTFrameDeallocate(t_place, sizeof(OXTChunkPlace));
	}
	m_chunks = nil;
}

OXTChunk::OXTChunk(Boolean isforset)
{
	url = stack = background = card = group = object = NULL;
    element = NULL;
	cline = item = word = token = character = NULL;
    paragraph = sentence = trueword = NULL;
    codepoint = codeunit = byte = NULL;
	source = NULL;
	destvar = NULL;
	destobj = NULL;
	if (isforset)
		desttype = DT_ISDEST;
	else
		desttype = DT_UNDEFINED;
	function = F_UNDEFINED;
	marked = False;
	next = NULL;
    
    // MW-2014-05-28: [[ Bug 11928 ]] We assume (at first) we are not a transient text chunk (i.e. one that is evaluated from a var).
    m_own_parts = nil;
    m_place = nil;
}

OXTChunk::~OXTChunk()
{
	give_back_components();
	delete[] m_own_parts;
	delete url;
	while (stack != NULL)
	{
		OXTCRef *tptr = stack;
		stack = stack->next;
		delete tptr;
	}
	delete background;
	delete card;
	while(group != NULL)
	{
		OXTCRef *tptr = group;
		group = group->next;
		delete tptr;
	}
	while(object != NULL)
	{
		OXTCRef *tptr = object;
		object = object->next;
		delete tptr;
	}
    while (element != NULL)
    {
		OXTCRef *tptr = element;
		element = element->next;
		delete tptr;
    }
	delete cline;
	delete item;
	delete word;
	delete token;
	delete character;
    delete codepoint;
    delete codeunit;
    delete byte;
    delete paragraph;
    delete sentence;
    delete trueword;
	delete source;
	delete destvar;
}

// The expression that this is a part of, or that says which object it is, from the token on that
// has been read last, or from "the" before that one
Parse_stat OXTChunk::parse_source(OXTScriptPoint& sp, Boolean p_from_the, Boolean p_items)
{
	if (p_from_the)
		sp.backup();
	sp.backup();
	if (sp.parseexp(True, p_items, &source) != PS_NORMAL)
	{
		sp.adderror(PE_CHUNK_BADEXP);
		return PS_ERROR;
	}
	return PS_NORMAL;
}

// The same where there may be no object before it, and nothing that is changed
Parse_stat OXTChunk::parse_only_source(OXTScriptPoint& sp, Boolean p_from_the, Boolean p_items)
{
	if (!noobjectchunks())
	{
		sp.adderror(PE_CHUNK_NOCHUNK);
		return PS_ERROR;
	}
	if (desttype != DT_UNDEFINED)
	{
		sp.adderror(PE_CHUNK_BADDEST);
		return PS_ERROR;
	}
	return parse_source(sp, p_from_the, p_items);
}

// The variable, or a part of it, that is changed, whose name has been read
Parse_stat OXTChunk::parse_destvar(OXTScriptPoint& sp, Boolean doingthe)
{
	OXTExpression *newfact = NULL;
	// MW-2011-06-22: [[ SERVER ]] Update to use SP findvar method to take into account
	//   execution outwith a handler.
	if (doingthe
		|| (sp.findvar(sp.gettoken_nameref(), &destvar) != PS_NORMAL
			&& (OXTEngineScriptSettings() . explicit_variables
				|| sp.lookupconstant(&newfact) == PS_NORMAL
				|| sp.findnewvar(sp.gettoken_nameref(), kOXTEmptyName, &destvar) != PS_NORMAL)))
	{
		delete newfact;
		sp.adderror(PE_CHUNK_NOVARIABLE);
		return PS_ERROR;
	}
	destvar->parsearray(sp);
	desttype = DT_VARIABLE;
	return PS_NORMAL;
}

// Puts a part of the reference where getoptionalobj, and what gets a part of a text, look for it
void OXTChunk::add_part(OXTCRef *p_part)
{
	switch (p_part->otype)
	{
	case CT_URL:
	case CT_URL_HEADER:
		url = p_part;
		break;
	case CT_TOP_LEVEL:
	case CT_MODELESS:
	case CT_PALETTE:
	case CT_MODAL:
	case CT_PULLDOWN:
	case CT_POPUP:
	case CT_OPTION:
	case CT_STACK:
		p_part->next = stack;
		stack = p_part;
		break;
	case CT_BACKGROUND:
		background = p_part;
		break;
	case CT_CARD:
		card = p_part;
		break;
	case CT_GROUP:
		p_part->next = group;
		group = p_part;
		break;
	case CT_LAYER:
		// MW-2011-08-08: [[ Bug ]] Chain 'control' chunks allowing things like 'graphic ... of control ...'
		//   where the latter chunk refers to a group.
		p_part->next = object;
		object = p_part;
		break;
	case CT_AUDIO_CLIP:
	case CT_VIDEO_CLIP:
	case CT_MENU:
	case CT_BUTTON:
	case CT_SCROLLBAR:
	case CT_PLAYER:
	case CT_IMAGE:
	case CT_FIELD:
	case CT_GRAPHIC:
	case CT_EPS:
	case CT_COLOR_PALETTE:
	case CT_MAGNIFY:
	case CT_WIDGET:
		object = p_part;
		break;

	case CT_ELEMENT:
		// Allow a chain of element chunks
		p_part->next = element;
		element = p_part;
		break;

	case CT_LINE:
		cline = p_part;
		break;
	case CT_PARAGRAPH:
		paragraph = p_part;
		break;
	case CT_SENTENCE:
		sentence = p_part;
		break;
	case CT_ITEM:
		item = p_part;
		break;
	case CT_WORD:
		word = p_part;
		break;
	case CT_TRUEWORD:
		trueword = p_part;
		break;
	case CT_TOKEN:
		token = p_part;
		break;
	case CT_CHARACTER:
		character = p_part;
		break;
	case CT_CODEPOINT:
		codepoint = p_part;
		break;
	case CT_CODEUNIT:
		codeunit = p_part;
		break;
	case CT_BYTE:
		byte = p_part;
		break;
	default:
		fprintf(stderr, "OXTChunk: ERROR bad chunk type %d\n", p_part->otype);
		break;
	}
}

// A part of the reference whose kind has been read, as in "button id 3". x_ordinal is what came
// before it instead of a number, as in "last card", and it is used up. x_last is the kind of the
// part that came before, which has to be in one of this kind, and becomes this one
Parse_stat OXTChunk::parse_part(OXTScriptPoint& sp, Chunk_term p_term, Chunk_term& x_ordinal, Chunk_term& x_last, OXTCRef*& r_part)
{
	// MW-2011-08-08: [[ Bug ]] Allow control ... of control ...
	if ((x_last != CT_UNDEFINED && p_term > x_last)
		|| (p_term == x_last && !OXTChunkTermIsNestable(p_term)))
	{
		sp.adderror(PE_CHUNK_BADORDER);
		return PS_ERROR;
	}
	OXTCRef *t_part = new (nothrow) OXTCRef;
	t_part->otype = p_term;
	if (t_part->otype == CT_BACKGROUND || t_part->otype == CT_CARD)
	{
		Symbol_type type;
		const LT *te;
		if (sp.next(type) == PS_NORMAL)
		{
			if (sp.lookup(SP_FACTOR, te) == PS_NORMAL
				&& te->type == TT_CHUNK
				&& te->which >= CT_LAYER && te->which <= CT_LAST_CONTROL)
			{
				t_part->ptype = t_part->otype;
				t_part->otype = (Chunk_term)te->which;
			}
			else
				sp.backup();
		}
	}
	if (x_ordinal == CT_UNDEFINED)
	{
		if (sp.skip_token(SP_FACTOR, TT_PROPERTY) == PS_NORMAL)
			t_part->etype = CT_ID;
		else
			t_part->etype = CT_EXPRESSION;
		if (sp.parseexp(t_part->otype <= CT_LAST_CONTROL, False,
						&t_part->startpos) != PS_NORMAL)
		{
			sp.adderror(PE_CHUNK_NOSTARTEXP);
			delete t_part;
			return PS_ERROR;
		}
	}
	else
	{
		t_part->etype = x_ordinal;
		x_ordinal = CT_UNDEFINED;
	}
	add_part(t_part);
	x_last = t_part->otype;
	r_part = t_part;
	return PS_NORMAL;
}

// A function that says which object it is, as in "the target", or that has one: it has been read
// and is the end of the reference
Parse_stat OXTChunk::parse_function(OXTScriptPoint& sp, Functions p_function, Boolean doingthe, Boolean need_target)
{
	function = p_function;
	switch (function)
	{
	case F_CLICK_CHUNK:
	case F_CLICK_CHAR_CHUNK:
	case F_CLICK_FIELD:
	case F_CLICK_LINE:
	case F_CLICK_TEXT:
	case F_FOUND_CHUNK:
	case F_FOUND_FIELD:
	case F_FOUND_LINE:
	case F_FOUND_TEXT:
	case F_SELECTED_CHUNK:
	case F_SELECTED_FIELD:
	case F_SELECTED_IMAGE:
	case F_SELECTED_LINE:
	case F_SELECTED_TEXT:
	case F_MOUSE_CONTROL:
	case F_MOUSE_CHUNK:
	case F_MOUSE_CHAR_CHUNK:
	case F_MOUSE_LINE:
	case F_MOUSE_TEXT:
	case F_DRAG_SOURCE:
	case F_DRAG_DESTINATION:
	case F_DROP_CHUNK:
	case F_FOCUSED_OBJECT:
		// (it is the object itself only where something is changed, as in
		// "delete the selectedLine of field x", or where no text can be)
		if (desttype != DT_ISDEST && !notextchunks())
			return parse_source(sp, False, False);
		desttype = DT_FUNCTION;
		break;
	case F_ME:
		desttype = DT_ME;
		destobj = sp.getobj();
		break;
	case F_MENU_OBJECT:
		desttype = DT_MENU_OBJECT;
		break;
	case F_TARGET:
		desttype = DT_TARGET;
		break;
	// MW-2008-11-05: [[ Owner Reference ]] If we encounter 'the owner of ...' then
	//   parse the syntax as:
	//     'the' owner [ 'of' ] <chunk>
	//     owner 'of' <chunk>
	case F_OWNER:
		desttype = DT_OWNER;
		if (sp . skip_token(SP_FACTOR, TT_OF) != PS_NORMAL && !doingthe)
		{
			sp.adderror(PE_PROPERTY_NOTOF);
			return PS_ERROR;
		}
		// OXT-Beyond: (no room for one more)
		if (sp.istoodeep())
			return PS_ERROR;
		source = new (nothrow) OXTChunk(False);
		if (static_cast<OXTChunk *>(source) -> parse(sp, False) != PS_NORMAL)
		{
			sp.adderror(PE_PROPERTY_BADCHUNK);
			return PS_ERROR;
		}
		return PS_NORMAL;
	case F_TEMPLATE_STACK:
	case F_TEMPLATE_AUDIO_CLIP:
	case F_TEMPLATE_VIDEO_CLIP:
	case F_TEMPLATE_GROUP:
	case F_TEMPLATE_CARD:
	case F_TEMPLATE_BUTTON:
	case F_TEMPLATE_FIELD:
	case F_TEMPLATE_IMAGE:
	case F_TEMPLATE_SCROLLBAR:
	case F_TEMPLATE_PLAYER:
	case F_TEMPLATE_GRAPHIC:
	case F_TEMPLATE_EPS:
		desttype = (Dest_type)(function - F_TEMPLATE_BUTTON + DT_BUTTON);
		break;
	case F_SELECTED_OBJECT:
		desttype = DT_SELECTED;
		break;
	case F_TOP_STACK:
		desttype = DT_TOP_STACK;
		break;
	case F_CLICK_STACK:
		desttype = DT_CLICK_STACK;
		break;
	case F_MOUSE_STACK:
		desttype = DT_MOUSE_STACK;
		break;
	default:
		if (!need_target || desttype == DT_ISDEST)
		{
			sp.backup();
			return need_target ? PS_ERROR : PS_NORMAL;
		}
		if (parse_source(sp, doingthe, False) != PS_NORMAL)
			return PS_ERROR;
		// MW-2013-06-20: [[ Bug 10966 ]] Make sure we mark the chunk as being of
		//   'expression' type. This means 'source' will be evaluated and then parsed
		//   as a control reference in 'getobj()' context. This has wider implications
		//   that just 'controlAtLoc()' - it means any function used on the rhs of
		//   'of' for properties will now function correctly.
		desttype = DT_EXPRESSION;
		return PS_NORMAL;
	}
	if (sp.skip_token(SP_FACTOR, TT_LPAREN) == PS_NORMAL)
		if (sp.skip_token(SP_FACTOR, TT_RPAREN) != PS_NORMAL)
		{
			sp.adderror(PE_CHUNK_BADEXP);
			return PS_ERROR;
		}
	return PS_NORMAL;
}

Parse_stat OXTChunk::parse(OXTScriptPoint &sp, Boolean doingthe)
{
	Symbol_type type;
	// Whether the reference has to go on
	Boolean need_target = True;
	const LT *te;
	OXTCRef *curref = NULL;
	Chunk_term oterm = CT_UNDEFINED;
	Chunk_term lterm = CT_UNDEFINED;

	initpoint(sp);
	while (True)
	{
		if (sp.next(type) != PS_NORMAL)
		{
			if (!need_target)
				return PS_NORMAL;
			sp.adderror(PE_CHUNK_NOCHUNK);
			return PS_ERROR;
		}

		te = NULL;
		if (type != ST_ID || sp.lookup(SP_FACTOR, te) != PS_NORMAL || te->type == TT_PROPERTY)
		{
			if (!need_target)
			{
				sp.backup();
				return PS_NORMAL;
			}
			if (type != ST_ID)
			{
				if (parse_only_source(sp, False, True) != PS_NORMAL)
					return PS_ERROR;
			}
			else if (desttype == DT_ISDEST && noobjectchunks())
				return parse_destvar(sp, doingthe);
			else if (parse_source(sp, doingthe, False) != PS_NORMAL)
				return PS_ERROR;

			// MW-2007-07-03: [[ Bug 1925 ]] We have just parsed an expression so set
			//   the desttype appropriately. This means things such as the foo of (...)
			//   works correctly.
			desttype = DT_EXPRESSION;
			return PS_NORMAL;
		}

		switch (te->type)
		{
		case TT_THE:
			// MW-2013-01-17: [[ Bug 10644 ]] If we have a string chunk of a property
			//   then it should be evaluated as a string. However, if the string chunk
			//   is of a previously parsed object then we must pass as a dest so the
			//   object resolves correctly.
			if (desttype != DT_ISDEST && !notextchunks() && noobjectchunks())
				return parse_source(sp, False, False);
			doingthe = True;
			break;
		case TT_PREP:
			if (need_target)
			{
				sp.adderror(PE_CHUNK_BADPREP);
				return PS_ERROR;
			}
			sp.backup();
			return PS_NORMAL;
		case TT_TO:
			if (curref == NULL || !OXTChunkTermHasRange(lterm))
			{
				sp.backup();
				return PS_NORMAL;
			}
			if (curref->etype != CT_EXPRESSION)
			{
				sp.adderror(PE_CHUNK_BADRANGE);
				return PS_ERROR;
			}
			curref->etype = CT_RANGE;
			if (sp.parseexp(False, False, &curref->endpos) != PS_NORMAL)
			{
				sp.adderror(PE_CHUNK_NOENDEXP);
				return PS_ERROR;
			}
			break;
		case TT_IN:
			if (!need_target)
			{
				sp.backup();
				return PS_NORMAL;
			}
			break;
		case TT_OF:
			need_target = True;
			break;
		case TT_CLASS:
			if (te->which != CT_MARKED)
			{
				sp.adderror(PE_CHUNK_NOCHUNK);
				return PS_ERROR;
			}
			marked = True;
			break;
		case TT_CHUNK:
			// MW-2013-08-05: [[ ThisMe ]] If 'this' is followed by 'me' we become 'this me'.
			if (te->which == CT_THIS &&
				sp . skip_token(SP_FACTOR, TT_FUNCTION, F_ME) == PS_NORMAL)
			{
				// Destination type is 'this me' handled in OXTChunk::getobj()
				desttype = DT_THIS_ME;
				// Destination object is the script being compiled
				destobj = sp.getobj();
				// Nothing can come after 'this me' so return success.
				return PS_NORMAL;
			}

			switch (ct_class((Chunk_term)te->which))
			{
			case CT_ORDINAL:
				oterm = (Chunk_term)te->which;
				break;
			case CT_TYPES:
				if (parse_part(sp, (Chunk_term)te->which, oterm, lterm, curref) != PS_NORMAL)
					return PS_ERROR;
				// All text chunks and the element chunk need a target
				if (lterm < CT_LINE)
					need_target = False;
				break;
			default: /* chunk class */
				sp.adderror(PE_CHUNK_BADCHUNK);
				return PS_ERROR;
			}
			doingthe = False;
			break;
		case TT_FUNCTION:
			return parse_function(sp, (Functions)te->which, doingthe, need_target);
		default: /* factor */
			if (need_target)
				return parse_only_source(sp, doingthe, False);
			sp.backup();
			return PS_NORMAL;
		}
	}
}

// OXT-Beyond: OXTChunk::findnonstatic, for one of its text chunks
static OXTExpression *OXTChunkFindNonStaticRef(OXTExpression *p_chunk, OXTCRef *p_ref)
{
	for (OXTCRef *t_ref = p_ref; t_ref != nil; t_ref = t_ref -> next)
	{
		// "any item of": a different item each time
		if (t_ref -> etype == CT_ANY)
			return p_chunk;
		OXTExpression *t_part = nil;
		if (t_ref -> startpos != nil)
			t_part = t_ref -> startpos -> findnonstatic();
		if (t_part == nil && t_ref -> endpos != nil)
			t_part = t_ref -> endpos -> findnonstatic();
		if (t_part != nil)
			return t_part;
	}
	return nil;
}

OXTExpression *OXTChunk::findnonstatic(void)
{
	if (desttype != DT_EXPRESSION || source == nil || destvar != nil ||
		destobj != nil || url != nil || element != nil || !noobjectchunks() ||
		function != F_UNDEFINED || marked)
		return this;

	OXTCRef *t_refs[] = { cline, token, item, word, character, codepoint,
		codeunit, byte, paragraph, sentence, trueword };
	for (size_t i = 0; i < sizeof(t_refs) / sizeof(t_refs[0]); i++)
	{
		OXTExpression *t_part = OXTChunkFindNonStaticRef(this, t_refs[i]);
		if (t_part != nil)
			return t_part;
	}
	return source -> findnonstatic();
}

OXTVarref *OXTChunk::getrootvarref(void)
{
	if (destvar != NULL)
		return destvar;

	if (source != NULL)
		return source -> getrootvarref();

	return NULL;
}

OXTCRef *OXTChunk::* const OXTChunk::kTextParts[OXTChunk::kTextPartCount] =
{
    &OXTChunk::cline, &OXTChunk::paragraph, &OXTChunk::sentence, &OXTChunk::item,
    &OXTChunk::word, &OXTChunk::trueword, &OXTChunk::token, &OXTChunk::character,
    &OXTChunk::codepoint, &OXTChunk::codeunit, &OXTChunk::byte,
};

// The parts that the chunk of a text names ("word 2 of field 1") are used as if the
// statement had them. Those of its own come back before the next text's are taken.
bool OXTChunk::take_components(OXTChunk *tchunk)
{
    if (m_own_parts == nil)
    {
        m_own_parts = new (nothrow) OXTCRef *[kTextPartCount];
        if (m_own_parts == nil)
            return false;
        for (int i = 0; i < kTextPartCount; i++)
            m_own_parts[i] = this ->* kTextParts[i];
    }
    else
        give_back_components();

    for (OXTCRef *OXTChunk::* t_part : kTextParts)
    {
        if (tchunk ->* t_part != nil)
        {
            this ->* t_part = tchunk ->* t_part;
            tchunk ->* t_part = nil;
        }
    }

    return true;
}

void OXTChunk::give_back_components(void)
{
    if (m_own_parts == nil)
        return;

    for (int i = 0; i < kTextPartCount; i++)
    {
        OXTCRef *&x_part = this ->* kTextParts[i];
        if (x_part != m_own_parts[i])
        {
            delete x_part;
            x_part = m_own_parts[i];
        }
    }
}

// The numbers of parts are worked out by functions, which can run the same statement
// with another text. So parts that were taken are in a chunk of their own meanwhile.
OXT_NOT_DURING_CALLS void OXTChunk::marktakencomponents(OXTExecContext& ctxt, bool p_for_eval, bool p_force, bool p_whole_chunk, OXTMarkedText& x_mark)
{
    OXTChunk *t_taken = new (nothrow) OXTChunk(False);
    if (t_taken == nil)
    {
        ctxt . LegacyThrow(EE_NO_MEMORY);
        return;
    }

    for (int i = 0; i < kTextPartCount; i++)
    {
        t_taken ->* kTextParts[i] = this ->* kTextParts[i];
        this ->* kTextParts[i] = m_own_parts[i];
    }

    // (Their numbers are worked out once too, where those of this chunk are)
    t_taken -> m_place = m_place;

    if (p_for_eval)
        t_taken -> mark_for_eval(ctxt, x_mark);
    else
        t_taken -> mark(ctxt, p_force, p_whole_chunk, x_mark);

    give_back_components();
    for (OXTCRef *OXTChunk::* t_part : kTextParts)
    {
        this ->* t_part = t_taken ->* t_part;
        t_taken ->* t_part = nil;
    }
    delete t_taken;
}

bool OXTChunk::getobj(OXTExecContext& ctxt, OXTObjectPtr& r_object, Boolean p_recurse)
{
    r_object . object = nil;
    
    getoptionalobj(ctxt, r_object, p_recurse);

    if (r_object . object == nil)
    {
        ctxt . Throw();
        return false;
    }

    return true;
}

void OXTChunk::getoptionalobj(OXTExecContext& ctxt, OXTObject *&r_object, uint4& r_parid, Boolean p_recurse)
{
    OXTObjectPtr t_obj_ptr;

    getoptionalobj(ctxt, t_obj_ptr, p_recurse);
    
    // ensure that the context does not contain an error until we decide how strict chunk parsing is.
    ctxt . IgnoreLastError();
    
    r_object = t_obj_ptr . object;
    r_parid = t_obj_ptr . part_id;
}

// OXT-Beyond: getoptionalobj looks for an object from the outside in: what the reference starts
//   at, and then, as far as it has them, a stack, a background, a card, the groups and the
//   controls, each in what the last one found. A function below does one of these: x_object is
//   where it looks, and becomes what it finds. It is false if there is no more to look for, with
//   an error or without one.

// The id, or the name or number, that says which one a part of the reference is. What gives it can
//   be a function, and that can delete p_place, the object that the part is looked for in ("button
//   nextName() of card 2"): then there is no such object
static bool OXTChunkEvalId(OXTExecContext& ctxt, const OXTObjectPtr& p_place, OXTCRef *p_part, Exec_errors p_error, uint4& r_id)
{
    OXTObjectHandle t_place;
    t_place = p_place . object;
    return ctxt . EvalExprAsStrictUInt(p_part -> startpos, p_error, r_id) &&
        ctxt . EnsureObjectIsThere(t_place, EE_CHUNK_NOTARGET);
}

static bool OXTChunkEvalName(OXTExecContext& ctxt, const OXTObjectPtr& p_place, OXTCRef *p_part, Exec_errors p_error, OXTNameRef& r_name)
{
    OXTObjectHandle t_place;
    t_place = p_place . object;
    return ctxt . EvalExprAsNameRef(p_part -> startpos, p_error, r_name) &&
        ctxt . EnsureObjectIsThere(t_place, EE_CHUNK_NOTARGET);
}

// The object that an expression or a variable names
bool OXTChunk::getobj_in_text(OXTExecContext& ctxt, OXTObjectPtr& r_object, Boolean p_recurse)
{
    // SN-2013-11-7: If no recurse, there is no error to trigger
    // Otherwise, the caller gets a 'marred' context with an error
    if (!p_recurse)
        return false;

    OXTAutoStringRef t_value;
    if (desttype == DT_EXPRESSION)
        ctxt . EvalExprAsStringRef(source, EE_CHUNK_BADOBJECTEXP, &t_value);
    else
        ctxt . EvalExprAsStringRef(getvariable(ctxt), EE_CHUNK_BADOBJECTEXP, &t_value);

    if (ctxt . HasError())
        return false;

    // SN-2014-04-08 [[ Bug 12147 ]] create button in group command fails 
    OXTScriptPoint sp(ctxt, *t_value);
    OXTChunk *tchunk = new (nothrow) OXTChunk(False);
    bool t_error = true;
    {
        OXTErrorsLocked t_locked;
        Symbol_type type;
        if (tchunk->parse(sp, False) == PS_NORMAL
                && sp.next(type) == PS_EOF)
            t_error = false;
    }

    if (!t_error)
    {
        if (!tchunk->getobj(ctxt, r_object, False) ||
            !take_components(tchunk))
            t_error = true;
    }

    delete tchunk;

    if (t_error)
    {
        ctxt . LegacyThrow(EE_CHUNK_BADOBJECTEXP, *t_value);
        return false;
    }
    return true;
}

// The object of a function that has one, as in "the clickField" (nil if there is none now)
void OXTChunk::getobj_of_function(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    switch (function)
    {
        case F_CLICK_CHUNK:
        case F_CLICK_CHAR_CHUNK:
        case F_CLICK_FIELD:
        case F_CLICK_LINE:
        case F_CLICK_TEXT:
            OXTInterfaceEvalClickFieldAsObject(ctxt, r_object);
            break;
        case F_SELECTED_CHUNK:
        case F_SELECTED_FIELD:
        case F_SELECTED_LINE:
        case F_SELECTED_TEXT:
            OXTInterfaceEvalSelectedFieldAsObject(ctxt, r_object);
            break;
        case F_SELECTED_IMAGE:
            OXTInterfaceEvalSelectedImageAsObject(ctxt, r_object);
            break;
        case F_FOUND_CHUNK:
        case F_FOUND_FIELD:
        case F_FOUND_LINE:
        case F_FOUND_TEXT:
            OXTInterfaceEvalFoundFieldAsObject(ctxt, r_object);
            break;
        case F_MOUSE_CONTROL:
        case F_MOUSE_CHUNK:
        case F_MOUSE_CHAR_CHUNK:
        case F_MOUSE_LINE:
        case F_MOUSE_TEXT:
            OXTInterfaceEvalMouseControlAsObject(ctxt, r_object);
            break;
        case F_FOCUSED_OBJECT:
            OXTInterfaceEvalFocusedObjectAsObject(ctxt, r_object);
            break;
        case F_DRAG_SOURCE:
            OXTPasteboardEvalDragSourceAsObject(ctxt, r_object);
            break;
        case F_DRAG_DESTINATION:
            OXTPasteboardEvalDragDestinationAsObject(ctxt, r_object);
            break;
        case F_DROP_CHUNK:
            OXTPasteboardEvalDropChunkAsObject(ctxt, r_object);
            break;
        default:
            break;
    }
}

// What the reference starts at when it is not a stack: an object that has a word of its own, or
// that an expression names
bool OXTChunk::getobj_at_start(OXTExecContext& ctxt, OXTObjectPtr& x_object, Boolean p_recurse)
{
    if (desttype >= DT_FIRST_OBJECT && desttype < DT_LAST_OBJECT)
        OXTEngineEvalTemplateAsObject(ctxt, desttype, x_object);
    else switch(desttype)
    {
        case DT_EXPRESSION:
        case DT_VARIABLE:
            if (!getobj_in_text(ctxt, x_object, p_recurse))
                return false;
            break;
        case DT_OWNER:
            // MW-2008-11-05: [[ Owner Reference ]] If the desttype is DT_OWNER it means that <source>
            //   must point to an OXTChunk object (as that's how its parsed).
            //   In this case attempt to evaluate it and then step up one in the ownership chain. Note
            //   that we can't step higher than a mainstack, so we set objptr to NULL in this case.
            // OXT-Beyond: (and there can be no room for as many of them as are in each other)
            if (OXTExecIsTooDeep(ctxt) ||
                !static_cast<OXTChunk *>(source) -> getobj(ctxt, x_object, True))
            {
                ctxt . LegacyThrow(EE_CHUNK_BADOBJECTEXP);
                return false;
            }

            OXTEngineEvalOwnerAsObject(ctxt, x_object, x_object);
            break;
        case DT_THIS_ME:
            x_object . object = destobj;
            x_object . part_id = 0;
            break;
        case DT_ME:
            //OXTEngineEvalMeAsObject(ctxt, x_object);
            if (ctxt . GetParentScript() == NULL)
            {
                x_object . object = destobj;
                x_object . part_id = 0;
            }
            else
                x_object = ctxt . GetObjectPtr();
            break;
        case DT_MENU_OBJECT:
            OXTEngineEvalMenuObjectAsObject(ctxt, x_object);
            break;
        case DT_TARGET:
            OXTEngineEvalTargetAsObject(ctxt, x_object);
            break;
        case DT_ERROR:
            OXTEngineEvalErrorObjectAsObject(ctxt, x_object);
            break;
        case DT_SELECTED:
            OXTInterfaceEvalSelectedObjectAsObject(ctxt, x_object);
            break;
        case DT_TOP_STACK:
            OXTInterfaceEvalTopStackAsObject(ctxt, x_object);
            break;
        case DT_CLICK_STACK:
            OXTInterfaceEvalClickStackAsObject(ctxt, x_object);
            break;
        case DT_MOUSE_STACK:
            OXTInterfaceEvalMouseStackAsObject(ctxt, x_object);
            break;
        case DT_FUNCTION:
            getobj_of_function(ctxt, x_object);
            break;
        default:
            break;
    }

    if (x_object . object == nil)
    {
        ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
        return false;
    }
    return true;
}

// The stack, and a second one that is looked for among the substacks of the first
bool OXTChunk::getobj_stack(OXTExecContext& ctxt, OXTObjectPtr& x_object)
{
    OXTInterfaceEvalStackOfObject(ctxt, x_object, x_object);

    // OXT-Beyond: a function that gives the name or the id can delete the
    //   stack that this one is looked for from
    OXTObjectHandle t_place;
    switch (stack->etype)
    {
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            t_place = x_object . object;
            if (!ctxt . EvalExprAsNameRef(stack -> startpos, EE_CHUNK_BADSTACKEXP, &t_expression))
                return false;

            if (!t_place . IsValid())
                OXTInterfaceEvalDefaultStackAsObject(ctxt, x_object);

            OXTInterfaceEvalStackOfStackByName(ctxt, x_object, *t_expression, x_object);
        }
            break;
        case CT_ID:
        {
            uint4 t_id;
            t_place = x_object . object;
            if (!ctxt . EvalExprAsStrictUInt(stack -> startpos, EE_CHUNK_BADSTACKEXP, t_id))
                return false;

            if (!t_place . IsValid())
                OXTInterfaceEvalDefaultStackAsObject(ctxt, x_object);

            OXTInterfaceEvalStackOfStackById(ctxt, x_object, t_id, x_object);
        }
            break;
        case CT_THIS:
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADSTACKEXP);
            return false;
    }

    if (stack->next == NULL)
        return true;

    switch (stack->next->etype)
    {
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            if (!OXTChunkEvalName(ctxt, x_object, stack -> next, EE_CHUNK_BADSTACKEXP, &t_expression))
                return false;

            OXTInterfaceEvalSubstackOfStackByName(ctxt, x_object, *t_expression, x_object);
        }
            break;
        case CT_ID:
        {
            uint4 t_id;
            if (!OXTChunkEvalId(ctxt, x_object, stack -> next, EE_CHUNK_BADSTACKEXP, t_id))
                return false;

            OXTInterfaceEvalSubstackOfStackById(ctxt, x_object, t_id, x_object);
        }
            break;
        case CT_THIS:
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADSTACKEXP);
            return false;
    }
    return true;
}

// An audio or a video clip, which is the stack's
bool OXTChunk::getobj_clip(OXTExecContext& ctxt, OXTObjectPtr& x_object)
{
    bool t_is_audio = object -> otype == CT_AUDIO_CLIP;
    OXTInterfaceEvalStackOfObject(ctxt, x_object, x_object);
    switch (ct_class(object -> etype))
    {
        case CT_ORDINAL:
            if (t_is_audio)
                OXTInterfaceEvalAudioClipOfStackByOrdinal(ctxt, x_object, object -> etype, x_object);
            else
                OXTInterfaceEvalVideoClipOfStackByOrdinal(ctxt, x_object, object -> etype, x_object);
            break;
        case CT_ID:
        {
            uint4 t_id;
            if (!OXTChunkEvalId(ctxt, x_object, object, EE_CHUNK_BADOBJECTEXP, t_id))
                return false;

            if (t_is_audio)
                OXTInterfaceEvalAudioClipOfStackById(ctxt, x_object, t_id, x_object);
            else
                OXTInterfaceEvalVideoClipOfStackById(ctxt, x_object, t_id, x_object);
        }
            break;
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            if (!OXTChunkEvalName(ctxt, x_object, object, EE_CHUNK_BADOBJECTEXP, &t_expression))
                return false;

            if (t_is_audio)
                OXTInterfaceEvalAudioClipOfStackByName(ctxt, x_object, *t_expression, x_object);
            else
                OXTInterfaceEvalVideoClipOfStackByName(ctxt, x_object, *t_expression, x_object);
        }
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADOBJECTEXP);
            break;
    }
    return !ctxt . HasError();
}

// The background, or if a card of it comes next, the stack with the background in its part_id
bool OXTChunk::getobj_background(OXTExecContext& ctxt, OXTObjectPtr& x_object)
{
    OXTInterfaceEvalStackOfObject(ctxt, x_object, x_object);
    switch (ct_class(background->etype))
    {
        case CT_ORDINAL:
            if (card == nil)
                OXTInterfaceEvalBackgroundOfStackByOrdinal(ctxt, x_object, background -> etype, x_object);
            else
                OXTInterfaceEvalStackWithBackgroundByOrdinal(ctxt, x_object, background -> etype, x_object);
            break;
        case CT_ID:
        {
            uint4 t_id;
            if (!OXTChunkEvalId(ctxt, x_object, background, EE_CHUNK_BADBACKGROUNDEXP, t_id))
                return false;

            if (card == nil)
                OXTInterfaceEvalBackgroundOfStackById(ctxt, x_object, t_id, x_object);
            else
                OXTInterfaceEvalStackWithBackgroundById(ctxt, x_object, t_id, x_object);
        }
            break;
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            if (!OXTChunkEvalName(ctxt, x_object, background, EE_CHUNK_BADBACKGROUNDEXP, &t_expression))
                return false;

            if (card == nil)
                OXTInterfaceEvalBackgroundOfStackByName(ctxt, x_object, *t_expression, x_object);
            else
                OXTInterfaceEvalStackWithBackgroundByName(ctxt, x_object, *t_expression, x_object);
        }
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADBACKGROUNDEXP);
            return false;
    }
    return true;
}

bool OXTChunk::getobj_card(OXTExecContext& ctxt, OXTObjectPtr& x_object)
{
    // OXT-Beyond: the stack, and in its part_id the background that the card is of
    if (background == nil)
        OXTInterfaceEvalStackWithOptionalBackground(ctxt, x_object, x_object);
    switch (ct_class(card->etype))
    {
        case CT_DIRECT:
            // recent
            break;
        case CT_ORDINAL:
            if (x_object . part_id != 0)
                OXTInterfaceEvalCardOfBackgroundByOrdinal(ctxt, x_object, marked, card -> etype, x_object);
            else
                OXTInterfaceEvalCardOfStackByOrdinal(ctxt, x_object, marked, card -> etype, x_object);
            break;
        case CT_ID:
        {
            uint4 t_id;
            if (!OXTChunkEvalId(ctxt, x_object, card, EE_CHUNK_BADCARDEXP, t_id))
                return false;

            if (x_object . part_id != 0)
                OXTInterfaceEvalCardOfBackgroundById(ctxt, x_object, marked, t_id, x_object);
            else
                OXTInterfaceEvalCardOfStackById(ctxt, x_object, marked, t_id, x_object);
        }
            break;
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            if (!OXTChunkEvalName(ctxt, x_object, card, EE_CHUNK_BADCARDEXP, &t_expression))
                return false;

            if (x_object . part_id != 0)
                OXTInterfaceEvalCardOfBackgroundByName(ctxt, x_object, marked, *t_expression, x_object);
            else
                OXTInterfaceEvalCardOfStackByName(ctxt, x_object, marked, *t_expression, x_object);
        }
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADCARDEXP);
            return false;
    }
    return true;
}

// One of the groups, in the card or in the group around it
bool OXTChunk::getobj_group(OXTExecContext& ctxt, OXTCRef *p_group, OXTObjectPtr& x_object)
{
    switch (ct_class(p_group -> etype))
    {
        case CT_ORDINAL:
            if (x_object . object -> gettype() == CT_CARD)
                OXTInterfaceEvalGroupOfCardByOrdinal(ctxt, x_object, p_group -> ptype, p_group -> etype, x_object);
            else
                OXTInterfaceEvalGroupOfGroupByOrdinal(ctxt, x_object, p_group -> etype, x_object);
            break;
        case CT_ID:
        {
            uint4 t_id;
            if (!OXTChunkEvalId(ctxt, x_object, p_group, EE_CHUNK_BADBACKGROUNDEXP, t_id))
                return false;

            // MW-2011-08-09: [[ Groups ]] If there was an explicit stack reference,
            //   but no explicit card, we search the stack directly for the CT_ID
            //   case.
            // (Assuming the group wasn't found on the card)
            // (if we have a group then it is irrelevant.)
            if (x_object . object -> gettype() != CT_CARD)
                OXTInterfaceEvalGroupOfGroupById(ctxt, x_object, t_id, x_object);
            else if (stack != nil && card == nil)
                OXTInterfaceEvalGroupOfCardOrStackById(ctxt, x_object, p_group -> ptype, t_id, x_object);
            else
                OXTInterfaceEvalGroupOfCardById(ctxt, x_object, p_group -> ptype, t_id, x_object);
        }
            break;
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            if (!OXTChunkEvalName(ctxt, x_object, p_group, EE_CHUNK_BADBACKGROUNDEXP, &t_expression))
                return false;

            if (x_object . object -> gettype() == CT_CARD)
                OXTInterfaceEvalGroupOfCardByName(ctxt, x_object, p_group -> ptype, *t_expression, x_object);
            else
                OXTInterfaceEvalGroupOfGroupByName(ctxt, x_object, *t_expression, x_object);
        }
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADBACKGROUNDEXP);
            return false;
    }
    return true;
}

// One of the controls, in the card or the group, or in the one around it, which can be a group too
bool OXTChunk::getobj_control(OXTExecContext& ctxt, OXTCRef *p_control, OXTObjectPtr& x_object)
{
    if (p_control -> otype == CT_MENU)
        OXTInterfaceEvalMenubarAsObject(ctxt, x_object);

    switch (ct_class(p_control -> etype))
    {
        case CT_ORDINAL:
            if (x_object . object -> gettype() == CT_CARD)
                OXTInterfaceEvalObjectOfCardByOrdinal(ctxt, x_object, p_control -> otype, p_control -> ptype, p_control -> etype, x_object);
            else if (x_object . object -> gettype() == CT_GROUP)
                OXTInterfaceEvalObjectOfGroupByOrdinal(ctxt, x_object, p_control -> otype, p_control -> etype, x_object);
            else
            {
                ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
                return false;
            }
            break;
        case CT_ID:
        {
            uint4 t_id;
            if (!OXTChunkEvalId(ctxt, x_object, p_control, EE_CHUNK_BADOBJECTEXP, t_id))
                return false;

            if (x_object . object -> gettype() == CT_CARD)
            {
                // Stack override handles the case of 'control id ...' where there is no card
                // reference. It enables access to top-level objects in the stack via id.
                // If we are in stack override mode, then search the stack *after*
                // searching the card as searching the stack will take longer.
                if (card == nil)
                    OXTInterfaceEvalObjectOfCardOrStackById(ctxt, x_object, p_control -> otype, p_control -> ptype, t_id, x_object);
                else
                    OXTInterfaceEvalObjectOfCardById(ctxt, x_object, p_control -> otype, p_control -> ptype, t_id, x_object);
            }
            else if (x_object . object -> gettype() == CT_GROUP)
            {
                // if we have a group then stack override is irrelevant.
                OXTInterfaceEvalObjectOfGroupById(ctxt, x_object, p_control -> otype, t_id, x_object);
            }
            else
            {
                ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
                return false;
            }
        }
            break;
        case CT_EXPRESSION:
        {
            OXTNewAutoNameRef t_expression;
            if (!OXTChunkEvalName(ctxt, x_object, p_control, EE_CHUNK_BADOBJECTEXP, &t_expression))
                return false;

            if (x_object . object -> gettype() == CT_CARD)
                OXTInterfaceEvalObjectOfCardByName(ctxt, x_object, p_control -> otype, p_control -> ptype, *t_expression, x_object);
            else if (x_object . object -> gettype() == CT_GROUP)
                OXTInterfaceEvalObjectOfGroupByName(ctxt, x_object, p_control -> otype, *t_expression, x_object);
            else
            {
                ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
                return false;
            }
        }
            break;
        default:
            ctxt . LegacyThrow(EE_CHUNK_BADOBJECTEXP);
            return false;
    }
    return true;
}

// (This doesn't throw an error for an object that there is none of, but leaves
// r_object . object nil.)
void OXTChunk::getoptionalobj(OXTExecContext& ctxt, OXTObjectPtr &r_object, Boolean p_recurse)
{
    OXTChunkPlace *t_same = getplace(ctxt);
    if (t_same != nil && t_same -> hasobject())
    {
        r_object = t_same -> getobject();
        if (r_object . object == nil)
            ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
        return;
    }
    
    findoptionalobj(ctxt, r_object, p_recurse);
    if (t_same != nil && r_object . object != nil && !ctxt . HasError())
        t_same -> setobject(r_object);
}

void OXTChunk::findoptionalobj(OXTExecContext& ctxt, OXTObjectPtr &r_object, Boolean p_recurse)
{
    r_object . object = nil;
    r_object . part_id = 0;

    OXTObjectPtr t_object;
    t_object . object = nil;
    t_object . part_id = 0;

    if (desttype != DT_UNDEFINED && desttype != DT_ISDEST)
    {
        if (!getobj_at_start(ctxt, t_object, p_recurse))
            return;

        Chunk_term t_type = t_object . object -> gettype();
        if (OXTChunkTermIsControl(t_type) && t_type != CT_GROUP)
        {
            // Nothing is in a control, which has the id of its card
            OXTCard *t_card;
            t_card = t_object . object -> getcard(t_object . part_id);
            if (t_card != nil)
            {
                r_object . object = t_object . object;
                r_object . part_id = t_card -> getid();
            }
            return;
        }
    }
    else if (noobjectchunks())
        return;
    else if (url != nil)
    {
        // The data of a stack file, in which a stack is found by its name
        if (stack != nil && stack -> etype == CT_EXPRESSION)
        {
            OXTAutoStringRef t_data;
            if (url -> startpos == nil || !ctxt . EvalExprAsStringRef(url -> startpos, EE_CHUNK_BADSTACKEXP, &t_data))
                return;

            OXTInterfaceEvalBinaryStackAsObject(ctxt, *t_data, t_object);
        }
        else
            ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
    }
    else
        OXTInterfaceEvalDefaultStackAsObject(ctxt, t_object);

    // OXT-Beyond: (without a stack the error is there by now, and nothing is looked for.
    // "card 1 of url x" ended the engine)
    if (t_object . object == nil)
        return;

    if (stack != nil && !getobj_stack(ctxt, t_object))
        return;

    if (object != nil && (object->otype == CT_AUDIO_CLIP || object->otype == CT_VIDEO_CLIP))
    {
        if (getobj_clip(ctxt, t_object))
            r_object = t_object;
        return;
    }

    if (background != nil && !getobj_background(ctxt, t_object))
        return;

    // An audio or video clip holds no cards and no controls
    if ((card != nil || group != nil || object != nil) &&
        (t_object . object -> gettype() == CT_AUDIO_CLIP || t_object . object -> gettype() == CT_VIDEO_CLIP))
    {
        ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
        return;
    }

    if (card != nil)
    {
        if (!getobj_card(ctxt, t_object))
            return;
    }
    else if (group != nil || object != nil)
    {
        OXTInterfaceEvalThisCardOfStack(ctxt, t_object, t_object);
        if (t_object.object == nullptr)
        {
            ctxt.LegacyThrow(EE_CHUNK_BADCARDEXP);
            return;
        }
    }

    for (OXTCRef *t_group = group; t_group != nil; t_group = t_group -> next)
        if (!getobj_group(ctxt, t_group, t_object))
            return;

    // MW-2011-08-08: [[ Bug ]] Loop through chain of object chunks. This allows
    //   things like field ... of control ... of.
    for (OXTCRef *t_control = object; t_control != nil; t_control = t_control -> next)
        if (!getobj_control(ctxt, t_control, t_object))
            return;

    if (!ctxt . HasError())
        r_object = t_object;
}

bool OXTChunk::getobj(OXTExecContext &ctxt, OXTObject *&objptr, uint4 &parid, Boolean recurse)
{
    objptr = nil;
    parid = 0;

    OXTObjectPtr t_object;

    if (!getobj(ctxt, t_object, recurse))
        return false;

    objptr = t_object . object;
    parid = t_object . part_id;

    return true;
}

// A number of a part of a text ("item 2 to 4") for a statement that uses it more than once
// (OXTSamePlace): the one it has been, or a new one
static OXT_NOT_DURING_CALLS int64_t OXTChunkEvalNumberOnce(OXTExecContext& ctxt, OXTChunkPlace *p_place, Chunk_term p_chunk_type, bool p_last, OXTExpression *p_number)
{
    int64_t t_number;
    if (p_place -> getnumber(p_chunk_type, p_last, t_number))
        return t_number;
    
    t_number = ctxt . EvalExprAsPlace(p_number, p_last ? EE_CHUNK_BADRANGEEND : EE_CHUNK_BADRANGESTART);
    if (!ctxt . HasError())
        p_place -> setnumber(p_chunk_type, p_last, t_number);
    return t_number;
}

// The number for any statement, or an error, which HasError tells of
static inline int64_t OXTChunkEvalNumber(OXTExecContext& ctxt, OXTChunkPlace *p_place, Chunk_term p_chunk_type, bool p_last, OXTExpression *p_number)
{
    if (p_place != nil)
        return OXTChunkEvalNumberOnce(ctxt, p_place, p_chunk_type, p_last, p_number);
    return ctxt . EvalExprAsPlace(p_number, p_last ? EE_CHUNK_BADRANGEEND : EE_CHUNK_BADRANGESTART);
}

// The number of the part that "any" takes: the one it has been, or a new one. False if there is none
static bool OXTChunkChooseAny(OXTExecContext& ctxt, OXTChunkPlace *p_place, Chunk_term p_chunk_type, OXTMarkedText& x_mark, int64_t& r_number)
{
    if (p_place -> getnumber(p_chunk_type, false, r_number))
        return true;
    
    r_number = OXTStringsChooseAnyChunk(ctxt, p_chunk_type, x_mark);
    if (r_number == 0)
        return false;
    
    p_place -> setnumber(p_chunk_type, false, r_number);
    return true;
}

template
<
Chunk_term ChunkType,
void (*MarkRange)(OXTExecContext& ctxt, int64_t first, int64_t last, OXTMarkedText& x_mark)
>
static inline bool __OXTCRefMarkForEval(OXTExecContext& ctxt, OXTChunkPlace *p_place, OXTCRef *self, OXTMarkedText& x_mark)
{
    int64_t t_first, t_last;
    if (self -> etype == CT_RANGE || self -> etype == CT_EXPRESSION)
    {
        t_first = OXTChunkEvalNumber(ctxt, p_place, ChunkType, false, self -> startpos);
        if (ctxt . HasError())
            return false;
        
        if (self -> etype != CT_RANGE)
        {
            t_last = t_first;
        }
        else
        {
            t_last = OXTChunkEvalNumber(ctxt, p_place, ChunkType, true, self -> endpos);
            if (ctxt . HasError())
                return false;
        }
    }
    else
    {
        switch(self -> etype)
        {
            case CT_ANY:
                if (p_place != nil)
                {
                    if (ChunkType == CT_BYTE)
                        OXTStringsMarkTextOfChunkForBytes(ctxt, x_mark);
                    if (OXTChunkChooseAny(ctxt, p_place, ChunkType, x_mark, t_first))
                    {
                        t_last = t_first;
                        break;
                    }
                }
                [[fallthrough]];
            case CT_MIDDLE:
                if (ChunkType != CT_BYTE)
                    OXTStringsMarkTextChunkByOrdinal(ctxt,
                                                    ChunkType,
                                                    self -> etype,
                                                    false,
                                                    false,
                                                    false,
                                                    x_mark);
                else
                {
                    OXTStringsMarkTextOfChunkForBytes(ctxt, x_mark);
                    OXTStringsMarkBytesOfTextByOrdinal(ctxt,
                                                      self -> etype,
                                                      x_mark);
                }
                return true;
            case CT_LAST:
                t_first = -1;
                t_last = -1;
                break;
            case CT_FIRST:
            case CT_SECOND:
            case CT_THIRD:
            case CT_FOURTH:
            case CT_FIFTH:
            case CT_SIXTH:
            case CT_SEVENTH:
            case CT_EIGHTH:
            case CT_NINTH:
            case CT_TENTH:
                t_first = (self -> etype - CT_FIRST) + 1;
                t_last = t_first;
                break;
            default:
                ctxt . LegacyThrow(EE_CHUNK_BADEXTENTS);
                return false;
        }
    }
    
    MarkRange(ctxt, t_first, t_last, x_mark);
    
    return true;
}

template
<
Chunk_term ChunkType
>
inline void __OXTCRefMarkChunkRangeForEval(OXTExecContext& ctxt, int64_t p_first, int64_t p_last, OXTMarkedText& x_mark)
{
    if (ChunkType != CT_BYTE)
        OXTStringsMarkTextChunkByRange(ctxt, ChunkType, p_first, p_last, false, false, false, x_mark);
    else
    {
        OXTStringsMarkTextOfChunkForBytes(ctxt, x_mark);
        OXTStringsMarkBytesOfTextByRange(ctxt, p_first, p_last, x_mark);
    }
}

inline void __OXTCRefMarkDelimitedChunkRangeForEval(OXTExecContext& ctxt,
                                                          Chunk_term p_chunk_type,
                                                          OXTStringRef p_delimiter,
                                                          int64_t p_first,
                                                          int64_t p_last,
                                                          OXTMarkedText& x_mark)
{
    if (p_first < 0 || p_last < 0)
    {
        OXTStringsMarkTextChunkByRange(ctxt, p_chunk_type, p_first, p_last, false, false, false, x_mark);
        return;
    }
    
    if (p_first > p_last)
        p_last = p_first - 1;
    else if (p_first == 0)
        p_first = 1;
    
    // (It always finds a range, also of parts that no text has room for)
    OXTRange t_range;
    (void)OXTStringForwardDelimitedRegion((OXTStringRef)x_mark . text,
                                   OXTRangeMakeMinMax(x_mark . start, x_mark . finish),
                                   p_delimiter,
                                   OXTRangeMakeMinMax((uindex_t)OXTMin(p_first - 1, (int64_t)UINDEX_MAX),
                                                     (uindex_t)OXTMin(p_last, (int64_t)UINDEX_MAX)),
                                   ctxt . GetStringComparisonType(),
                                   t_range);
    
    x_mark . start = t_range . offset;
    x_mark . finish = t_range . offset + t_range . length;
}

inline void __OXTCRefMarkLineRangeForEval(OXTExecContext& ctxt, int64_t p_first, int64_t p_last, OXTMarkedText& x_mark)
{
    __OXTCRefMarkDelimitedChunkRangeForEval(ctxt,
                                           CT_LINE,
                                           ctxt . GetLineDelimiter(),
                                           p_first,
                                           p_last,
                                           x_mark);
}

inline void __OXTCRefMarkItemRangeForEval(OXTExecContext& ctxt, int64_t p_first, int64_t p_last, OXTMarkedText& x_mark)
{
    __OXTCRefMarkDelimitedChunkRangeForEval(ctxt,
                                           CT_ITEM,
                                           ctxt . GetItemDelimiter(),
                                           p_first,
                                           p_last,
                                           x_mark);
}

#define __OXTCRefMarkChunkForEval(chunk, ctxt, cref, x_mark) \
        __OXTCRefMarkForEval< chunk, __OXTCRefMarkChunkRangeForEval<chunk> >(ctxt, getplace(ctxt), cref, x_mark)

void OXTChunk::mark_for_eval(OXTExecContext& ctxt, OXTMarkedText& x_mark)
{
    if (m_own_parts != nil)
    {
        marktakencomponents(ctxt, true, false, false, x_mark);
        return;
    }
    
    if (cline != nil &&
        !__OXTCRefMarkForEval<CT_LINE, __OXTCRefMarkLineRangeForEval>(ctxt, getplace(ctxt), cline, x_mark))
        return;
    
    if (paragraph != nil &&
        !__OXTCRefMarkChunkForEval(CT_PARAGRAPH, ctxt, paragraph, x_mark))
        return;
    
    if (sentence != nil &&
        !__OXTCRefMarkChunkForEval(CT_SENTENCE, ctxt, sentence, x_mark))
        return;
        
    if (item != nil &&
        !__OXTCRefMarkForEval<CT_ITEM, __OXTCRefMarkItemRangeForEval>(ctxt, getplace(ctxt), item, x_mark))
        return;
        
    if (word != nil &&
        !__OXTCRefMarkChunkForEval(CT_WORD, ctxt, word, x_mark))
        return;
    
    if (trueword != nil &&
        !__OXTCRefMarkChunkForEval(CT_TRUEWORD, ctxt, trueword, x_mark))
        return;
        
    if (token != nil &&
        !__OXTCRefMarkChunkForEval(CT_TOKEN, ctxt, token, x_mark))
        return;
        
    if (character != nil &&
        !__OXTCRefMarkChunkForEval(CT_CHARACTER, ctxt, character, x_mark))
        return;
    
    if (codepoint != nil &&
        !__OXTCRefMarkChunkForEval(CT_CODEPOINT, ctxt, codepoint, x_mark))
        return;
    
    if (codeunit != nil &&
        !__OXTCRefMarkChunkForEval(CT_CODEUNIT, ctxt, codeunit, x_mark))
        return;
        
    if (byte != nil &&
        !__OXTCRefMarkChunkForEval(CT_BYTE, ctxt, byte, x_mark))
        return;
}

// Whether a smaller part is looked for in this one. (A token has never counted, and what can be in
// one goes by the part before it)
bool OXTChunk::hassmallerpart(int p_part) const
{
    const int kToken = CT_TOKEN - CT_LINE;
    int t_part = OXTMin(p_part, kToken - 1);
    while (t_part >= 0 && this ->* kTextParts[t_part] == nil)
        t_part--;
    if (t_part < 0)
        return false;
    
    for (int i = kTextPartCount - 1; i > t_part; i--)
        if (i != kToken && this ->* kTextParts[i] != nil)
            return true;
    return false;
}

// Marks a part that has a word ("last item"), and not a number
OXT_NOT_DURING_CALLS void OXTChunk::markbyordinal(OXTExecContext& ctxt, int p_part, int p_how, OXTMarkedText& x_mark)
{
    Chunk_term t_chunk_type = Chunk_term(CT_LINE + p_part);
    Chunk_term t_ordinal = (this ->* kTextParts[p_part]) -> etype;
    OXTChunkPlace *t_place = getplace(ctxt);
    int64_t t_number;
    if (t_ordinal == CT_ANY && t_place != nil && OXTChunkChooseAny(ctxt, t_place, t_chunk_type, x_mark, t_number))
        markbyrange(ctxt, p_part, p_how, t_number, t_number, x_mark);
    else if (t_chunk_type == CT_BYTE)
        OXTStringsMarkBytesOfTextByOrdinal(ctxt, t_ordinal, x_mark);
    else
        OXTStringsMarkTextChunkByOrdinal(ctxt, t_chunk_type, t_ordinal, (p_how & kMarkForce) != 0, (p_how & kMarkWholeChunk) != 0, hassmallerpart(p_part), x_mark);
}

// Marks a part that has numbers ("item 2 to 4"), once these are known
OXT_NOT_DURING_CALLS void OXTChunk::markbyrange(OXTExecContext& ctxt, int p_part, int p_how, int64_t p_first, int64_t p_last, OXTMarkedText& x_mark)
{
    Chunk_term t_chunk_type = Chunk_term(CT_LINE + p_part);
    if (t_chunk_type == CT_BYTE)
        OXTStringsMarkBytesOfTextByRange(ctxt, p_first, p_last, x_mark);
    else
        OXTStringsMarkTextChunkByRange(ctxt, t_chunk_type, p_first, p_last, (p_how & kMarkForce) != 0, (p_how & kMarkWholeChunk) != 0, hassmallerpart(p_part), x_mark);
}

void OXTChunk::mark(OXTExecContext &ctxt, bool force, bool wholechunk, OXTMarkedText& x_mark, bool includechars)
{
    // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
    x_mark . changed = 0;
    
    if (m_own_parts != nil)
    {
        marktakencomponents(ctxt, false, force, wholechunk, x_mark);
        return;
    }
    
    // From the largest part to the smallest: "char 3 of word 2 of line 1". (A function in a number
    // is run from here, so this keeps little while it runs: what can be had again after it is not
    // held, and two settings are in one number)
    int t_how = (force ? kMarkForce : 0) | (wholechunk ? kMarkWholeChunk : 0);
    for (int i = 0; i < kTextPartCount; i++)
    {
        OXTCRef *t_part = this ->* kTextParts[i];
        if (t_part == nil)
            continue;
        
        if (t_part -> etype != CT_RANGE && t_part -> etype != CT_EXPRESSION)
        {
            markbyordinal(ctxt, i, t_how, x_mark);
            continue;
        }
        
        int64_t t_first = OXTChunkEvalNumber(ctxt, getplace(ctxt), Chunk_term(CT_LINE + i), false, t_part -> startpos);
        if (ctxt . HasError())
            return;

        int64_t t_last = t_first;
        t_part = this ->* kTextParts[i];
        if (t_part -> etype == CT_RANGE)
        {
            t_last = OXTChunkEvalNumber(ctxt, getplace(ctxt), Chunk_term(CT_LINE + i), true, t_part -> endpos);
            if (ctxt . HasError())
                return;
        }

        markbyrange(ctxt, i, t_how, t_first, t_last, x_mark);
    }
}

void OXTChunk::eval_ctxt(OXTExecContext &ctxt, OXTExecValue &r_text)
{
    OXTExecValue t_text;
    OXTAutoValueRef t_valueref;
    bool t_exec_expr = false;

    if (iselementchunk())
    {
        ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
        return;
    }
    else if (source != NULL && url == NULL && noobjectchunks())
    {
        if (desttype != DT_OWNER)
        {
            if (!ctxt . EvaluateExpression(source, EE_CHUNK_CANTGETSOURCE, t_text))
                return;
            t_exec_expr = true;
        }
        else
        {
            // MW-2008-11-05: [[ Owner Reference ]] This case handles the syntax:
            //     <text chunk> of the owner of ...
            //   In this case we evaluate the owner property of the resolved object.
            OXTObjectPtr t_object;
            if (!static_cast<OXTChunk *>(source) -> getobj(ctxt, t_object, True))
            {
                ctxt . LegacyThrow(EE_CHUNK_BADOBJECTEXP);
                return;
            }

            // OXT-Beyond: (the reference first, here and below, as in
            // getsetcustomprop: this function is on the stack while a
            // function runs whose result it takes a part of)
            OXTStringRef& t_owner = (OXTStringRef&)&t_valueref;
            OXTEngineEvalOwner(ctxt, t_object, t_owner);
        }
    }
    else if (destvar != NULL)
    {
        if (!ctxt . EvaluateExpression(getvariable(ctxt), EE_CHUNK_CANTGETDEST, t_text))
            return;
        t_exec_expr = true;
    }
    else
    {
        OXTAutoValueRef t_url_output;
        if (url != NULL)
        {
            OXTAutoStringRef t_target;
            if (!evalurl(ctxt, EE_CHUNK_CANTGETDEST, &t_target))
                return;

            OXTU_geturl(ctxt, *t_target, &t_url_output);
        }

        OXTObjectPtr t_object;
        getoptionalobj(ctxt, t_object, True);

        if (t_object . object == nil)
        {
            if (url == NULL || !noobjectchunks())
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTFINDOBJECT);
                return;
            }
            t_valueref = *t_url_output;
        }
        else
        {
            switch (function)
            {
                case F_CLICK_CHUNK:
                    OXTInterfaceEvalClickChunk(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_CLICK_CHAR_CHUNK:
                    OXTInterfaceEvalClickCharChunk(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_CLICK_LINE:
                    OXTInterfaceEvalClickLine(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_CLICK_TEXT:
                    OXTInterfaceEvalClickText(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_SELECTED_CHUNK:
                    OXTInterfaceEvalSelectedChunk(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_SELECTED_LINE:
                    OXTInterfaceEvalSelectedLine(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_SELECTED_TEXT:
                    OXTInterfaceEvalSelectedText(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_FOUND_CHUNK:
                    OXTInterfaceEvalFoundChunk(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_FOUND_LINE:
                    OXTInterfaceEvalFoundLine(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_FOUND_TEXT:
                    OXTInterfaceEvalFoundText(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_MOUSE_CHUNK:
                    OXTInterfaceEvalMouseChunk(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_MOUSE_LINE:
                    OXTInterfaceEvalMouseLine(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_MOUSE_CHAR_CHUNK:
                    OXTInterfaceEvalMouseCharChunk(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                case F_MOUSE_TEXT:
                    OXTInterfaceEvalMouseText(ctxt, (OXTStringRef&)&t_valueref);
                    break;
                default:
                    OXTMarkedText t_mark;
                    OXTInterfaceMarkContainer(ctxt, t_object, false, t_mark);
                    OXTStringRef& t_contents = (OXTStringRef&)&t_valueref;
                    OXTStringsEvalTextChunk(ctxt, t_mark, t_contents);
                    OXTValueRelease(t_mark . text);
                    break;
            }
        }
    }

    if (*t_valueref != nil || t_exec_expr)
    {
        if (isstringchunk() || isdatachunk())
        {
            OXTMarkedText t_new_mark;
            t_new_mark . text = nil;
            t_new_mark . start = 0;
            
            bool t_success = true;
            
            // AL-2014-09-10: [[ Bug 13400 ]] Keep marked strings the correct type where possible
            if (isstringchunk())
            {
                // Need a string ref, at least initially
                OXTAutoStringRef t_text_str;
                if (t_exec_expr)
                {
                    OXTExecTypeConvertAndReleaseAlways(ctxt, t_text . type, &t_text, kOXTExecValueTypeStringRef, &(&t_text_str));
                    t_success = !ctxt . HasError();
                }
                else
                    t_success = ctxt . ConvertToString(*t_valueref, &t_text_str);
                
                if (!t_success)
                {
                    ctxt.Throw();
                    return;
                }
                t_new_mark . text = OXTValueRetain(*t_text_str);
                // AL-2015-04-23: [[ Bug 15267 ]] Set the correct finish for the mark.
                t_new_mark . finish = OXTStringGetLength(*t_text_str);
            }
            else
            {
                // Must be data
                OXTAutoDataRef t_data;
                if (t_exec_expr)
                {
                    OXTExecTypeConvertAndReleaseAlways(ctxt, t_text . type, &t_text, kOXTExecValueTypeDataRef, &(&t_data));
                    t_success = !ctxt . HasError();
                }
                else
                    t_success = ctxt . ConvertToData(*t_valueref, &t_data);
                
                if (!t_success)
                {
                    ctxt.Throw();
                    return;
                }
                t_new_mark . text = OXTValueRetain(*t_data);
                // AL-2015-04-23: [[ Bug 15267 ]] Set the correct finish for the mark. 
                t_new_mark . finish = OXTDataGetLength(*t_data);
            }
            
            mark_for_eval(ctxt, t_new_mark);
            
            // SN-2014-12-15: [[ Bug 14211 ]] mark() can throw errors
            if (ctxt . HasError())
                return;
            
            if (!isdatachunk())
            {
                OXTStringsEvalTextChunk(ctxt, t_new_mark, r_text . stringref_value);
                r_text . type = kOXTExecValueTypeStringRef;
            }
            else
            {
                OXTStringsEvalByteChunk(ctxt, t_new_mark, r_text . dataref_value);
                r_text . type = kOXTExecValueTypeDataRef;
            }

            OXTValueRelease(t_new_mark . text);
        }
        else
        {
            if (t_exec_expr)
                r_text = t_text;
            else
                OXTExecTypeSetValueRef(r_text, OXTValueRetain(*t_valueref));
        }
    }
    else
        OXTExecTypeSetValueRef(r_text, OXTValueRetain(kOXTEmptyString));
}

bool OXTChunk::set(OXTExecContext &ctxt, Preposition_type p_type, OXTValueRef p_value, bool p_unicode)
{
    if (iselementchunk())
    {
        ctxt . LegacyThrow(EE_CHUNK_SETNOTACONTAINER);
        return false;
    }
    else if (destvar != nil)
    {
        if (getlastchunktype() == CT_UNDEFINED)
        {
            // The destination is a variable as a whole rather than a chunk of
            // one, so there is no text to mark: store the value as
            // OXTEngineExecPutIntoVariable does for this case. (The check for
            // an existing error is the one evalvarchunk makes.)
            if (ctxt . HasError())
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
                return false;
            }
            
            destvar -> clearuql();
            
            OXTVariableSettingStyle t_style;
            t_style = p_type == PT_INTO ? kOXTVariableSetInto :
                      p_type == PT_AFTER ? kOXTVariableSetAfter :
                      kOXTVariableSetBefore;
            
            // (Without a place to go on with, the variable itself says where)
            OXTContainer *t_element = nil;
            if (m_place != nil && !getelement(ctxt, t_element))
                return false;
            if (t_element != nil)
                t_element -> set(ctxt, p_value, t_style);
            else
                destvar -> set(ctxt, p_value, t_style);
        }
        else
        {
            // OXT-Beyond: (the text is read from the element that gets the new one)
            OXTSamePlace t_same;
            if (destvar -> haskeys() && getplace(ctxt) == nil && !t_same . Begin(ctxt, this))
                return false;
            
            OXTVariableChunkPtr t_var_chunk;
            if (!evalvarchunk(ctxt, false, true, t_var_chunk))
                return false;

            OXTEngineExecPutIntoVariable(ctxt, p_value, p_type, t_var_chunk);
        }
    }
    else if (isurlchunk())
    {
        OXTUrlChunkPtr t_url_chunk;
        t_url_chunk . url = nil;
        if (!evalurlchunk(ctxt, false, true, p_type, t_url_chunk))
            return false;

        OXTNetworkExecPutIntoUrl(ctxt, p_value, p_type, t_url_chunk);

        OXTValueRelease(t_url_chunk . url);
        OXTValueRelease(t_url_chunk . mark . text);
    }
    else
    {
        OXTObjectChunkPtr t_obj_chunk;
        if (!evalobjectchunk(ctxt, false, true, t_obj_chunk))
            return false;

        if (p_unicode)
        {
            if (t_obj_chunk . object -> gettype() != CT_FIELD)
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTSETUNICODEDEST);
                OXTValueRelease(t_obj_chunk . mark . text);
                return false;
            }

            OXTAutoDataRef t_data;
            if (!ctxt . ConvertToData(p_value, &t_data))
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTSETUNICODEDEST);
                OXTValueRelease(t_obj_chunk . mark . text);
                return false;
            }
            // OXT-Beyond: (the data and the text first, here and below, as in
            // getsetcustomprop: a function in the chunk may run from here)
            OXTDataRef t_unicode;
            t_unicode = *t_data;
            OXTInterfaceExecPutUnicodeIntoField(ctxt, t_unicode, p_type, t_obj_chunk);
        }
        else
        {
            OXTAutoStringRef t_string;
            if (!ctxt . ConvertToString(p_value, &t_string))
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTSETDEST);
                OXTValueRelease(t_obj_chunk . mark . text);
                return false;
            }

            OXTStringRef t_text;
            t_text = *t_string;
            if (t_obj_chunk . object -> gettype() == CT_FIELD)
                OXTInterfaceExecPutIntoField(ctxt, t_text, p_type, t_obj_chunk);
            else
            {
                // AL-2014-08-04: [[ Bug 13081 ]] 'put into <chunk>' is valid for any container type
                switch (t_obj_chunk . object -> gettype())
                {
                    case CT_BUTTON:
                    case CT_IMAGE:
                    case CT_AUDIO_CLIP:
                    case CT_VIDEO_CLIP:
                        OXTInterfaceExecPutIntoObject(ctxt, t_text, p_type, t_obj_chunk);
                        break;
                    default:
                        ctxt . LegacyThrow(EE_CHUNK_SETNOTACONTAINER);
                        break;
                }
            }
        }
        OXTValueRelease(t_obj_chunk . mark . text);
    }

    if (!ctxt . HasError())
        return true;

    return false;
}

bool OXTChunk::set(OXTExecContext &ctxt, Preposition_type p_type, OXTExecValue p_value, bool p_unicode)
{    
    if (iselementchunk())
    {
        ctxt . LegacyThrow(EE_CHUNK_SETNOTACONTAINER);
        return false;
    }
    else if (destvar != nil)
    {
        if (getlastchunktype() == CT_UNDEFINED)
        {
            // The destination is a variable as a whole rather than a chunk of
            // one, so there is no text to mark: store the value as
            // OXTEngineExecPutIntoVariable does for this case. (The check for
            // an existing error is the one evalvarchunk makes.)
            if (ctxt . HasError())
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
                return false;
            }
            
            destvar -> clearuql();
            
            OXTVariableSettingStyle t_style;
            t_style = p_type == PT_INTO ? kOXTVariableSetInto :
                      p_type == PT_AFTER ? kOXTVariableSetAfter :
                      kOXTVariableSetBefore;
            
            // (Without a place to go on with, the variable itself says where)
            OXTContainer *t_element = nil;
            if (m_place != nil && !getelement(ctxt, t_element))
                return false;
            if (t_element != nil)
                t_element -> give_value(ctxt, p_value, t_style);
            else
                destvar -> give_value(ctxt, p_value, t_style);
        }
        else
        {
            // OXT-Beyond: (the text is read from the element that gets the new one)
            OXTSamePlace t_same;
            if (destvar -> haskeys() && getplace(ctxt) == nil && !t_same . Begin(ctxt, this))
                return false;
            
            OXTVariableChunkPtr t_var_chunk;
            if (!evalvarchunk(ctxt, false, true, t_var_chunk))
                return false;

            OXTEngineExecPutIntoVariable(ctxt, p_value, p_type, t_var_chunk);
        }
    }
    else if (isurlchunk())
    {
        OXTAutoValueRef t_valueref;
        OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeValueRef, &(&t_valueref));
        OXTUrlChunkPtr t_url_chunk;
        t_url_chunk . url = nil;
        if (!evalurlchunk(ctxt, false, true, p_type, t_url_chunk))
            return false;
        
        // OXT-Beyond: (the value first, as above)
        OXTValueRef t_value;
        t_value = *t_valueref;
        OXTNetworkExecPutIntoUrl(ctxt, t_value, p_type, t_url_chunk);
        
        OXTValueRelease(t_url_chunk . url);
        OXTValueRelease(t_url_chunk . mark . text);
    }
    else
    {
        OXTObjectChunkPtr t_obj_chunk;
        if (!evalobjectchunk(ctxt, false, true, t_obj_chunk))
            return false;
        
        if (p_unicode)
        {
            if (t_obj_chunk . object -> gettype() != CT_FIELD)
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTSETUNICODEDEST);
                OXTValueRelease(t_obj_chunk . mark . text);
                return false;
            }
            
            OXTAutoDataRef t_data;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeDataRef, &(&t_data));
            if (ctxt . HasError())
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTSETUNICODEDEST);
                OXTValueRelease(t_obj_chunk . mark . text);
                return false;
            }
            OXTDataRef t_unicode;
            t_unicode = *t_data;
            OXTInterfaceExecPutUnicodeIntoField(ctxt, t_unicode, p_type, t_obj_chunk);
        }
        else if (t_obj_chunk . object -> gettype() == CT_FIELD)
        {
            OXTAutoStringRef t_string;
            OXTExecTypeConvertAndReleaseAlways(ctxt, p_value . type, &p_value, kOXTExecValueTypeStringRef, &(&t_string));
            if (ctxt . HasError())
            {
                ctxt . LegacyThrow(EE_CHUNK_CANTSETDEST);
                OXTValueRelease(t_obj_chunk . mark . text);
                return false;
            }            
            
            OXTStringRef t_text;
            t_text = *t_string;
            OXTInterfaceExecPutIntoField(ctxt, t_text, p_type, t_obj_chunk);
        }
        else
        {
            // AL-2014-08-04: [[ Bug 13081 ]] 'put into <chunk>' is valid for any container type
            switch (t_obj_chunk . object -> gettype())
            {
                case CT_BUTTON:
                case CT_IMAGE:
                case CT_AUDIO_CLIP:
                case CT_VIDEO_CLIP:
                    OXTInterfaceExecPutIntoObject(ctxt, p_value, p_type, t_obj_chunk);
                    break;
                default:
                    ctxt . LegacyThrow(EE_CHUNK_SETNOTACONTAINER);
                    break;
            }
        }
        
        OXTValueRelease(t_obj_chunk . mark . text);
    }
    
    if (!ctxt . HasError())
        return true;
    
    return false;
}

void OXTChunk::count(OXTExecContext &ctxt, Chunk_term tocount, Chunk_term ptype, uinteger_t& r_count)
{
    // MW-2009-07-22: First non-control chunk is now CT_ELEMENT.
    if (tocount <= CT_LAST_CONTROL)
    {
        uint2 i = 0;
        OXTObject *optr;
        uint4 parid;
        getoptionalobj(ctxt, optr, parid, True);

        if (optr == nil)
        {
            if (stack != NULL)
            {
                // AL-2014-06-09: [[ Bug 12596 ]] Throw error when the chunk expression
                //  does not resolve to an object on the specified stack.
                ctxt . Throw();
                return;
            }
            optr = OXTDefaultStackGet();
        }
        if (tocount == CT_MARKED)
        {
            OXTStack *sptr = optr->getstack();
            sptr->setmark();
            if (optr->gettype() == CT_GROUP)
            {
                OXTGroup *gptr = (OXTGroup *)optr;
                gptr->count(CT_CARD, NULL, i);
            }
            else
                sptr->count(CT_CARD, CT_UNDEFINED, NULL, i);
            sptr->clearmark();
        }
        else
            switch (optr->gettype())
            {
            case CT_STACK:
                {
                    OXTStack *sptr = (OXTStack *)optr;
                    sptr->count(tocount, ptype, NULL, i);
                }
                break;
            case CT_CARD:
                {
                    OXTCard *cptr = (OXTCard *)optr;
                    cptr->count(tocount, ptype, NULL, i, True);
                }
                break;
            case CT_GROUP:
                {
                    OXTGroup *gptr = (OXTGroup *)optr;
                    gptr->count(tocount, NULL, i);
                    if (tocount == CT_LAYER || tocount == CT_GROUP)
                        i--;
                }
                break;
            default:
                break;
            }
        r_count = i;
    }
    else if (tocount < CT_BYTE)
    {
        OXTAutoStringRef t_string;
        if (!ctxt . EvalExprAsStringRef(this, EE_CHUNK_BADEXPRESSION, &t_string))
            return;
        
        OXTStringsCountChunks(ctxt, tocount, *t_string, r_count);
    }
    else if (tocount == CT_BYTE)
    {
        OXTAutoDataRef t_data;
        if (!ctxt . EvalExprAsDataRef(this, EE_CHUNK_BADEXPRESSION, &t_data))
            return;
        
       r_count = OXTDataGetLength(*t_data);
    }
    else
    {
        OXTAutoValueRef t_value;

        // MW-2009-07-22: If the value of the chunk is an array, then either
        //   the count will be zero (if a string chunk has been requested),
        //   otherwise it will be the count of the keys...
        // SN-2013-11-5: Apperently eval() is no longer able to return an array
        if (!ctxt . EvalExprAsValueRef(this, EE_CHUNK_BADEXPRESSION, &t_value))
            return;

        if (OXTValueGetTypeCode(*t_value) == kOXTValueTypeCodeArray)
            r_count = OXTArrayGetCount((OXTArrayRef)*t_value);
        else
            // AL-2014-07-10: [[ Bug 12795 ]] Don't call OXTStringsCountChunks with a non-string chunk expression.
            r_count = 0;
    }
}

bool OXTChunk::getobjforprop(OXTExecContext& ctxt, OXTObject*& r_object, uint4& r_parid)
{
	OXTObject *objptr;
	uint4 parid;
    
	if (!getobj(ctxt, objptr, parid, True))
	{
		OXTeerror->add(EE_CHUNK_CANTFINDOBJECT, line, pos);
		return false;
	}
	Boolean tfunction = False;
	if (desttype == DT_FUNCTION && function != F_CLICK_FIELD
        && function != F_SELECTED_FIELD && function != F_FOUND_FIELD
        && function != F_MOUSE_CONTROL && function != F_FOCUSED_OBJECT
        && function != F_SELECTED_IMAGE
        && function != F_DRAG_SOURCE && function != F_DRAG_DESTINATION)
		tfunction = True;
	if (!tfunction && notextchunks())
	{
		r_object = objptr;
		r_parid = parid;
		return true;
	}
    
	OXTeerror->add(EE_CHUNK_NOPROP, line, pos);
	return false;
}

// OXT-Beyond: the same lookup as an object's own properties, through the
// tables' indexes (objectprops.cpp)
static OXTPropertyInfo *lookup_object_property(const OXTObjectPropertyTable *p_table, Properties p_which, bool p_effective, bool p_array_prop, OXTPropertyInfoChunkType p_chunk_type)
{
	return OXTObjectLookupProperty(p_table, p_which, p_effective, p_array_prop, p_chunk_type);
}

// SN-2015-02-13: [[ Bug 14467 ]] [[ Bug 14053 ]] Refactored object properties
//  lookup, to ensure it is done the same way in OXTChunk::getprop / setprop
bool OXTChunk::getsetprop(OXTExecContext &ctxt, Properties which, OXTNameRef index, Boolean effective, bool p_is_get_operation, OXTExecValue &r_value)
{
    OXTObjectChunkPtr t_obj_chunk;
    // SN-2015-05-05: [[ Bug 13314 Reopen ]] We force the chunk delimiter
    //  existence when setting a string value.
    if (!evalobjectchunk(ctxt, false, !p_is_get_operation, t_obj_chunk))
        return false;
    
    OXTPropertyInfo *t_info;
    
    if (t_obj_chunk . chunk == CT_UNDEFINED)
    {
        // OXT-Beyond: in a HyperCard stack (hyperTalkCompatible), the id of
        //   a card is its abbreviated id, "card id 1234", as HyperCard gave
        //   it, so that a script that keeps it and goes back to it ("put
        //   the id of this card into tCard" ... "go tCard") or compares it
        //   ("if the id of this card is "card id 3058"") finds the card. The
        //   id of a background, button or field was a number in HyperCard,
        //   as it is here, and so is the short id of a card
        Properties t_which = which;
        if (p_is_get_operation && which == P_ID && !effective
            && (index == nil || OXTNameIsEmpty(index))
            && t_obj_chunk . object -> gettype() == CT_CARD
            && ctxt . IsHyperTalkCompatible())
            t_which = P_ABBREV_ID;

        bool t_success;
        if (p_is_get_operation)
            t_success = t_obj_chunk . object -> getprop(ctxt, t_obj_chunk . part_id, t_which, index, effective, r_value);
        else
            t_success = t_obj_chunk . object -> setprop(ctxt, t_obj_chunk . part_id, which, index, effective, r_value);
        
        // AL-2015-03-04: [[ Bug 14737 ]] Ensure property listener is signalled.
        if (!t_success)
            ctxt . Throw();
    }
    else
    {
        // AL-2014-07-09: [[ Bug 12733 ]] Buttons are also valid containers wrt text chunk properties.
        if (t_obj_chunk . object -> gettype() != CT_FIELD &&
            t_obj_chunk . object -> gettype() != CT_BUTTON)
        {
            OXTeerror->add(EE_CHUNK_BADCONTAINER, line, pos);
            OXTValueRelease(t_obj_chunk . mark . text);
            return false;
        }
        
        // MW-2011-11-23: [[ Array Chunk Props ]] If index is nil or empty, then its just a normal
        //   prop, else its an array prop.
        bool t_is_array_prop;
        t_is_array_prop = (index != nil && !OXTNameIsEmpty(index));
        
        t_info = lookup_object_property(t_obj_chunk . object -> getpropertytable(), which, effective == True, t_is_array_prop, islinechunk() ? kOXTPropertyInfoChunkTypeLine : kOXTPropertyInfoChunkTypeChar);
        
        // If we could not get the line property for this chunk, then we try to get the char prop.
        // If we could not get the char property for this chunk, then we try to get the line prop.
        if (t_info == nil)
            t_info = lookup_object_property(t_obj_chunk . object -> getpropertytable(), which, effective == True, t_is_array_prop, islinechunk() ? kOXTPropertyInfoChunkTypeChar : kOXTPropertyInfoChunkTypeLine);
        
        if (t_info == nil
                || (p_is_get_operation && t_info -> getter == nil)
                || (!p_is_get_operation && t_info -> setter == nil))
        {
            if (p_is_get_operation)
                OXTeerror -> add(EE_OBJECT_GETNOPROP, line, pos);
            else
                OXTeerror -> add(EE_OBJECT_SETNOPROP, line, pos);
            
            OXTValueRelease(t_obj_chunk . mark . text);
            return false;
        }
        
        if (t_is_array_prop)
        {
            OXTObjectChunkIndexPtr t_obj_chunk_index;
            t_obj_chunk_index . object = t_obj_chunk . object;
            t_obj_chunk_index . part_id = t_obj_chunk . part_id;
            t_obj_chunk_index . chunk = t_obj_chunk . chunk;
            t_obj_chunk_index . mark = t_obj_chunk . mark;
            t_obj_chunk_index . index = index;
            if (p_is_get_operation)
                OXTExecFetchProperty(ctxt, t_info, &t_obj_chunk_index, r_value);
            else
                OXTExecStoreProperty(ctxt, t_info, &t_obj_chunk_index, r_value);
        }
        else
        {
            if (p_is_get_operation)
                OXTExecFetchProperty(ctxt, t_info, &t_obj_chunk, r_value);
            else
                OXTExecStoreProperty(ctxt, t_info, &t_obj_chunk, r_value);
        }
    }
    
    OXTValueRelease(t_obj_chunk . mark . text);
    
    if (!p_is_get_operation && !ctxt . HasError())
    {
        // MM-2012-09-05: [[ Property Listener ]] Make sure any listeners are updated of the property change.
        //  Handled at this point rather than OXTProperty::set as here we know if it is a valid object set prop.
        t_obj_chunk . object -> signallisteners(which);
        return true;
    }
    
    return !ctxt . HasError();
}

// MW-2011-11-23: [[ Array Chunk Props ]] If index is not nil, then treat as an array chunk prop
bool OXTChunk::getprop(OXTExecContext& ctxt, Properties which, OXTNameRef index, Boolean effective, OXTExecValue& r_value)
{
    // SN-2015-02-13: [[ Bug 14467 ]] Object property getting / setting refactored
    return getsetprop(ctxt, which, index, effective, true, r_value);
}

// MW-2011-11-23: [[ Array Chunk Props ]] If index is not nil, then treat as an array chunk prop
bool OXTChunk::setprop(OXTExecContext& ctxt, Properties which, OXTNameRef index, Boolean effective, OXTExecValue p_value)
{
    // SN-2015-02-13: [[ Bug 14467 ]] Object property getting / setting refactored
    return getsetprop(ctxt, which, index, effective, false, p_value);
}

bool OXTChunk::getsetcustomprop(OXTExecContext &ctxt, OXTNameRef p_prop_name, OXTNameRef p_index_name, bool p_is_get_operation, OXTExecValue &r_value)
{
    // OXT-Beyond: "the markdownText of <field or chunk of a field>", with no
    //   index and no element chunk (getsetmarkdowntext, below)
    if (p_index_name == nil && !iselementchunk() &&
        OXTNameIsEqualToCaseless(p_prop_name, OXTNAME("markdownText")))
        return getsetmarkdowntext(ctxt, p_prop_name, p_is_get_operation, r_value);

    // OXT-Beyond: "the formattedBaseline of <field or chunk of a field>",
    //   read only (getformattedbaseline, below); a set is as it was
    if (p_is_get_operation && p_index_name == nil && !iselementchunk() &&
        OXTNameIsEqualToCaseless(p_prop_name, OXTNAME("formattedBaseline")))
        return getformattedbaseline(ctxt, p_prop_name, r_value);

    bool t_success;
    t_success = true;
    
    OXTObject *t_object;
    uint4 t_parid;
    if (t_success)
        t_success = getobjforprop(ctxt, t_object, t_parid);
    
    OXTAutoProperListRef t_path;
    if (t_success && iselementchunk())
        t_success = evalelementchunk(ctxt, t_object, &t_path);
    
    // OXT-Beyond: (a setProp handler can delete the object)
    OXTObjectHandle t_there(t_success ? t_object : nil);
    
    // MW-2011-09-02: Moved handling of customprop != nil case into resolveprop,
    //   so t_prop_name is always non-nil if t_prop == P_CUSTOM.
    // MW-2011-11-23: [[ Array Chunk Props ]] Moved handling of arrayprops into
    //   OXTChunk::setprop.
    if (t_success)
    {
        if (p_index_name == nil)
        {
            // OXT-Beyond: the name first. A call that is given a value and
            // works out another argument with a call of its own keeps a copy
            // of the value on the stack, and here that is there once for each
            // getProp or setProp handler that calls the next
            // (recursion-depth.livecodescript)
            OXTNameRef t_set_name;
            t_set_name = t_object -> getdefaultpropsetname();
            if (p_is_get_operation)
                t_success = t_object -> getcustomprop(ctxt, t_set_name, p_prop_name, *t_path, r_value);
            else
                t_success = t_object -> setcustomprop(ctxt, t_set_name, p_prop_name, *t_path, r_value);
        }
        else
        {
            if (p_is_get_operation)
                t_success = t_object -> getcustomprop(ctxt, p_prop_name, p_index_name, *t_path, r_value);
            else
                t_success = t_object -> setcustomprop(ctxt, p_prop_name, p_index_name, *t_path, r_value);
        }
    }
    
    if (t_success && !p_is_get_operation && t_there . IsValid())
    {
        // MM-2012-09-05: [[ Property Listener ]] Make sure setting a custom property sends propertyChanged message to listeners.
        t_object -> signallisteners(P_CUSTOM);
    }
    
    return t_success;
}

// OXT-Beyond: the markdownText of a field, from HyperXTalk (Emily-Elizabeth
//   Howard, commit 6d114085, #448; the importer and exporter are in
//   fieldmarkdown.cpp). In HyperXTalk it is a word of the language; here it
//   is not, so that a script that kept a custom property or a variable of
//   that name finds it as before. "the markdownText of <object>" is the
//   field's Markdown when the object is a field that holds no custom
//   property of that name and uses its default custom property set; for
//   anything else it is the custom property, as it always was (what
//   getsetcustomprop does with no index and no element chunk, written out
//   below because the object is found once, here).
//
//   For a whole field, a getProp or setProp markdownText handler is sent
//   first, as for a custom property, so a handler that kept the value
//   somewhere of its own still does; only when none handles it (or one
//   passes it) is the field's text given or set as Markdown. (Before, a
//   field with no such custom property gave empty, and setting it made
//   one.) A chunk of a field ("the markdownText of line 2 of field 1") had
//   no custom property and stopped; it now gives or sets that chunk, as the
//   htmlText of a chunk does, and sends no message. A field that holds a
//   custom property "markdownText" keeps it, and a chunk of it stops as
//   before.
//
//   What is done once no handler has taken the property, and what is done for
//   a chunk, are functions of their own: getsetmarkdowntext is on the stack
//   while a handler runs (OXT_NOT_DURING_CALLS).

static OXT_NOT_DURING_CALLS bool OXTChunkGetMarkdownTextOfField(OXTExecContext& ctxt, OXTField *p_field, uint32_t p_part_id, OXTExecValue& r_value)
{
    OXTAutoStringRef t_text;
    // (nil if the handler deleted it)
    if (p_field != nil)
    {
        p_field -> GetMarkdownText(ctxt, p_part_id, &t_text);
        if (ctxt . HasError())
            return false;
    }
    r_value . stringref_value = *t_text != nil ? t_text . Take() : OXTValueRetain(kOXTEmptyString);
    r_value . type = kOXTExecValueTypeStringRef;
    return true;
}

static OXT_NOT_DURING_CALLS bool OXTChunkSetMarkdownTextOfField(OXTExecContext& ctxt, OXTField *p_field, uint32_t p_part_id, OXTValueRef p_value)
{
    // As the field's htmlText takes its value
    OXTExecValue t_copy;
    t_copy . valueref_value = OXTValueRetain(p_value);
    t_copy . type = kOXTExecValueTypeValueRef;
    OXTAutoStringRef t_text;
    OXTExecTypeConvertAndReleaseAlways(ctxt, t_copy . type, &t_copy, kOXTExecValueTypeStringRef, &(&t_text));
    if (ctxt . HasError())
        return false;

    p_field -> SetMarkdownText(ctxt, p_part_id, *t_text);
    if (ctxt . HasError())
        return false;

    p_field -> signallisteners(P_TEXT);
    return true;
}

// A chunk of the field, as OXTChunk::getsetprop finds it for a text property (a
// set forces the chunk's delimiters, as it does there)
static OXT_NOT_DURING_CALLS bool OXTChunkGetSetMarkdownTextOfChunk(OXTExecContext& ctxt, OXTChunk *p_chunk, const OXTObjectPtr& p_target, bool p_is_get_operation, OXTExecValue& x_value)
{
    OXTField *t_field = static_cast<OXTField *>(p_target . object);

    OXTAutoStringRef t_text;
    if (!p_is_get_operation)
    {
        OXTExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, kOXTExecValueTypeStringRef, &(&t_text));
        if (ctxt . HasError())
            return false;
    }

    OXTObjectChunkPtr t_chunk;
    if (!p_chunk -> evalobjectchunkof(ctxt, p_target, false, !p_is_get_operation, t_chunk))
        return false;

    int32_t t_start, t_finish;
    t_start = 0;
    t_finish = INT32_MAX;
    OXTExecResolveCharsOfObject(ctxt, t_field, t_chunk . part_id, t_chunk . mark, t_start, t_finish);
    OXTValueRelease(t_chunk . mark . text);

    if (p_is_get_operation)
    {
        OXTAutoStringRef t_markdown;
        t_field -> GetMarkdownTextOfCharChunk(ctxt, t_chunk . part_id, t_start, t_finish, &t_markdown);
        if (ctxt . HasError())
            return false;
        x_value . stringref_value = *t_markdown != nil ? t_markdown . Take() : OXTValueRetain(kOXTEmptyString);
        x_value . type = kOXTExecValueTypeStringRef;
        return true;
    }

    t_field -> SetMarkdownTextOfCharChunk(ctxt, t_chunk . part_id, t_start, t_finish, *t_text);
    if (ctxt . HasError())
        return false;

    t_field -> signallisteners(P_TEXT);
    return true;
}

bool OXTChunk::getsetmarkdowntext(OXTExecContext& ctxt, OXTNameRef p_prop_name, bool p_is_get_operation, OXTExecValue& x_value)
{
    OXTObjectPtr t_target;
    if (!getobj(ctxt, t_target, True))
    {
        OXTeerror->add(EE_CHUNK_CANTFINDOBJECT, line, pos);
        if (!p_is_get_operation)
            OXTExecTypeRelease(x_value);
        return false;
    }

    bool t_function = false;
    if (desttype == DT_FUNCTION && function != F_CLICK_FIELD
        && function != F_SELECTED_FIELD && function != F_FOUND_FIELD
        && function != F_MOUSE_CONTROL && function != F_FOCUSED_OBJECT
        && function != F_SELECTED_IMAGE
        && function != F_DRAG_SOURCE && function != F_DRAG_DESTINATION)
        t_function = true;
    bool t_whole = !t_function && notextchunks();

    OXTObject *t_object = t_target . object;
    if (t_object -> gettype() != CT_FIELD ||
        !OXTNameIsEmpty(t_object -> getdefaultpropsetname()) ||
        t_object -> hascustomprop(p_prop_name))
    {
        // A custom property, as before: of an object (getobjforprop), never
        // of a chunk
        if (!t_whole)
        {
            OXTeerror->add(EE_CHUNK_NOPROP, line, pos);
            if (!p_is_get_operation)
                OXTExecTypeRelease(x_value);
            return false;
        }

        // (the name first, as in getsetcustomprop)
        OXTNameRef t_set_name;
        t_set_name = t_object -> getdefaultpropsetname();

        // (a setProp handler can delete the object)
        OXTObjectHandle t_there(t_object);
        bool t_success;
        if (p_is_get_operation)
            t_success = t_object -> getcustomprop(ctxt, t_set_name, p_prop_name, nil, x_value);
        else
            t_success = t_object -> setcustomprop(ctxt, t_set_name, p_prop_name, nil, x_value);

        if (t_success && !p_is_get_operation && t_there . IsValid())
            t_object -> signallisteners(P_CUSTOM);

        return t_success;
    }

    if (!t_whole)
        return OXTChunkGetSetMarkdownTextOfChunk(ctxt, this, t_target, p_is_get_operation, x_value);

    OXTField *t_field = static_cast<OXTField *>(t_object);

    // The handler may delete the field
    OXTObjectHandle t_handle(t_object);

    Exec_stat t_stat;
    if (p_is_get_operation)
    {
        t_stat = t_object -> sendgetprop(ctxt, kOXTEmptyName, p_prop_name, x_value . valueref_value);
        if (t_stat == ES_NORMAL)
        {
            x_value . type = kOXTExecValueTypeValueRef;
            return true;
        }
        if (t_stat != ES_NOT_HANDLED && t_stat != ES_PASS && t_stat != ES_NOT_FOUND)
            return false;

        return OXTChunkGetMarkdownTextOfField(ctxt, t_handle . IsValid() ? t_field : nil, t_target . part_id, x_value);
    }

    OXTAutoValueRef t_value;
    OXTExecTypeConvertAndReleaseAlways(ctxt, x_value . type, &x_value, kOXTExecValueTypeValueRef, &(&t_value));
    if (ctxt . HasError())
        return false;

    t_stat = t_object -> sendsetprop(ctxt, kOXTEmptyName, p_prop_name, *t_value);
    if (t_stat == ES_NORMAL)
    {
        if (t_handle . IsValid())
            t_object -> signallisteners(P_CUSTOM);
        return true;
    }
    if (t_stat == ES_NOT_FOUND)
        return true;
    if (t_stat != ES_NOT_HANDLED && t_stat != ES_PASS)
        return false;

    return OXTChunkSetMarkdownTextOfField(ctxt, t_field, t_target . part_id, *t_value);
}

// OXT-Beyond: the formattedBaseline of a field or of a chunk of one: the y,
//   in card coordinates, of the baseline its first line's text sits on
//   (OXTField::GetFormattedBaselineOfCharChunk). Asked for by neville
//   (openxtalk.org p=27108). Like the markdownText (getsetmarkdowntext,
//   above) it is no word of the language, so a script that kept a custom
//   property or a variable of that name finds it as before: for anything but
//   a field with no custom property of that name, in its default custom
//   property set, it is the custom property, as it always was, and a chunk
//   of anything else stops as it did. For a whole field a getProp handler is
//   sent first, as for a custom property; only when none handles it (or one
//   passes it) is the baseline given. It is read only: setting it is setting
//   the custom property, as before.
bool OXTChunk::getformattedbaseline(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTExecValue& r_value)
{
    OXTObjectPtr t_target;
    if (!getobj(ctxt, t_target, True))
    {
        OXTeerror->add(EE_CHUNK_CANTFINDOBJECT, line, pos);
        return false;
    }

    bool t_function = false;
    if (desttype == DT_FUNCTION && function != F_CLICK_FIELD
        && function != F_SELECTED_FIELD && function != F_FOUND_FIELD
        && function != F_MOUSE_CONTROL && function != F_FOCUSED_OBJECT
        && function != F_SELECTED_IMAGE
        && function != F_DRAG_SOURCE && function != F_DRAG_DESTINATION)
        t_function = true;
    bool t_whole = !t_function && notextchunks();

    OXTObject *t_object = t_target . object;
    if (t_object -> gettype() != CT_FIELD ||
        !OXTNameIsEmpty(t_object -> getdefaultpropsetname()) ||
        t_object -> hascustomprop(p_prop_name))
    {
        // A custom property, as before: of an object, never of a chunk
        if (!t_whole)
        {
            OXTeerror->add(EE_CHUNK_NOPROP, line, pos);
            return false;
        }
        return t_object -> getcustomprop(ctxt, t_object -> getdefaultpropsetname(), p_prop_name, nil, r_value);
    }

    OXTField *t_field = static_cast<OXTField *>(t_object);

    integer_t t_baseline = 0;
    if (t_whole)
    {
        // The handler may delete the field
        OXTObjectHandle t_handle(t_object);

        Exec_stat t_stat;
        t_stat = t_object -> sendgetprop(ctxt, kOXTEmptyName, p_prop_name, r_value . valueref_value);
        if (t_stat == ES_NORMAL)
        {
            r_value . type = kOXTExecValueTypeValueRef;
            return true;
        }
        if (t_stat != ES_NOT_HANDLED && t_stat != ES_PASS && t_stat != ES_NOT_FOUND)
            return false;

        if (t_handle . IsValid())
            t_field -> GetFormattedBaselineOfCharChunk(ctxt, t_target . part_id, 0, 0, t_baseline);
    }
    else
    {
        OXTObjectChunkPtr t_chunk;
        if (!evalobjectchunkof(ctxt, t_target, false, false, t_chunk))
            return false;

        int32_t t_start, t_finish;
        t_start = 0;
        t_finish = INT32_MAX;
        OXTExecResolveCharsOfObject(ctxt, t_field, t_chunk . part_id, t_chunk . mark, t_start, t_finish);
        OXTValueRelease(t_chunk . mark . text);

        t_field -> GetFormattedBaselineOfCharChunk(ctxt, t_chunk . part_id, t_start, t_finish, t_baseline);
    }

    if (ctxt . HasError())
        return false;

    r_value . int_value = t_baseline;
    r_value . type = kOXTExecValueTypeInt;
    return true;
}

bool OXTChunk::getcustomprop(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTNameRef p_index_name, OXTExecValue& r_value)
{
    return getsetcustomprop(ctxt, p_prop_name, p_index_name, true, r_value);
}

bool OXTChunk::setcustomprop(OXTExecContext& ctxt, OXTNameRef p_prop_name, OXTNameRef p_index_name, OXTExecValue p_value)
{
    return getsetcustomprop(ctxt, p_prop_name, p_index_name, false, p_value);
}

Chunk_term OXTChunk::getlastchunktype(void)
{
    if (byte != nil)
        return CT_BYTE;
    if (codeunit != nil)
        return CT_CODEUNIT;
    if (codepoint != nil)
        return CT_CODEPOINT;
	if (character != nil)
		return CT_CHARACTER;
	if (item != nil)
		return CT_ITEM;
    if (trueword != nil)
        return CT_TRUEWORD;
	if (word != nil)
		return CT_WORD;
	if (token != nil)
		return CT_TOKEN;
    if (sentence != nil)
        return CT_SENTENCE;
    if (paragraph != nil)
        return CT_PARAGRAPH;
	if (cline != nil)
		return CT_LINE;
	return CT_UNDEFINED;
}

// OXT-Beyond: works out the first number of a part of a variable that cannot
//   be read (evalvarchunk), which adds to the list of errors what it always has
OXT_NOT_DURING_CALLS void OXTChunk::evalfirstnumber(OXTExecContext& ctxt)
{
    OXTCRef *t_parts[] = {cline, paragraph, sentence, item, word, trueword,
                         token, character, codepoint, codeunit};
    for (OXTCRef *t_part : t_parts)
    {
        if (t_part != nil && (t_part -> etype == CT_RANGE || t_part -> etype == CT_EXPRESSION))
        {
            (void)ctxt . EvalExprAsPlace(t_part -> startpos, EE_CHUNK_BADRANGESTART);
            break;
        }
    }
}

// OXT-Beyond: makes marked bytes a native string of the same length, one
//   character to a byte, so that every offset stays what it is, for code that
//   reads the marked text as a string. Anything else is left as it is.
static bool MarkedBytesAreText(OXTExecContext& ctxt, OXTMarkedText& x_mark)
{
    if (x_mark . text == nil || OXTValueGetTypeCode(x_mark . text) != kOXTValueTypeCodeData)
        return true;

    OXTDataRef t_data = (OXTDataRef)x_mark . text;
    OXTStringRef t_native;
    if (OXTDataGetLength(t_data) == 0)
        t_native = OXTValueRetain(kOXTEmptyString);
    else if (!OXTStringCreateWithNativeChars((const char_t *)OXTDataGetBytePtr(t_data), OXTDataGetLength(t_data), t_native))
    {
        ctxt . Throw();
        return false;
    }

    OXTValueRelease(t_data);
    x_mark . text = t_native;
    return true;
}

// Whether a number is a constant or a variable, which nothing has to run for. (An element of an
// array is not: its key can be a function)
static bool OXTChunkNumberIsPlain(OXTExpression *p_number)
{
    if (p_number == nil || p_number -> findnonstatic() == nil)
        return true;
    
    OXTVarref *t_variable = p_number -> getrootvarref();
    return t_variable != nil && t_variable == p_number && !t_variable -> haskeys();
}

// Whether it is a part of a variable, as "item tI of line 2 of tList", that is the same one each
// time as long as no script runs meanwhile (OXTSamePlace)
bool OXTChunk::isplainplace(void) const
{
    if (!issubstringchunk() || destvar -> haskeys())
        return false;
    
    for (OXTCRef *OXTChunk::* t_member : kTextParts)
    {
        const OXTCRef *t_part = this ->* t_member;
        if (t_part != nil && (t_part -> etype == CT_ANY ||
                !OXTChunkNumberIsPlain(t_part -> startpos) || !OXTChunkNumberIsPlain(t_part -> endpos)))
            return false;
    }
    return true;
}

// What this run of the statement has found so far, if it is to go on with it (OXTSamePlace), or nil
OXTChunkPlace *OXTChunk::getplace(OXTExecContext& ctxt)
{
    return m_place != nil && m_place -> context == &ctxt ? m_place : nil;
}

// What reads the variable: an element by the keys it has been found with (OXTSamePlace)
OXTExpression *OXTChunk::getvariable(OXTExecContext& ctxt)
{
    if (destvar != nil && destvar -> haskeys() && getplace(ctxt) != nil)
        return &m_place -> element;
    return destvar;
}

// The element of an array that a chunk goes on with (OXTSamePlace), or nil where the variable
// itself says where. False after an error
bool OXTChunk::getelement(OXTExecContext& ctxt, OXTContainer*& r_element)
{
    r_element = nil;
    if (getvariable(ctxt) == destvar)
        return true;
    
    r_element = m_place -> element . fetch(ctxt);
    return r_element != nil;
}

// The name of the URL: the one it has been (OXTSamePlace), or a new one
bool OXTChunk::evalurl(OXTExecContext& ctxt, Exec_errors p_error, OXTStringRef& r_url)
{
    OXTChunkPlace *t_same = getplace(ctxt);
    if (t_same != nil && *t_same -> url != nil)
    {
        r_url = OXTValueRetain(*t_same -> url);
        return true;
    }
    
    if (!ctxt . EvalExprAsStringRef(url -> startpos, p_error, r_url))
        return false;
    
    if (t_same != nil)
        t_same -> url = r_url;
    return true;
}

// Marks the whole of a variable's value as data (see evalvarchunk). (This and the next one are not
// part of evalvarchunk, so that their variables take no memory while a function in the chunk runs)
static OXT_NOT_DURING_CALLS bool OXTChunkMarkValueAsData(OXTExecContext& ctxt, OXTValueRef p_value, OXTMarkedText& r_mark)
{
    OXTAutoDataRef t_data;
    if (!ctxt . ConvertToData(p_value, &t_data))
        return false;

    r_mark . text = OXTValueRetain(*t_data);
    r_mark . start = 0;
    r_mark . finish = OXTDataGetLength(*t_data);
    return true;
}

// OXT-Beyond: the marked bytes of a Unicode text are its chars (the
// native encoding has one byte to a char, and a char it does not have
// is one "?"), so they are the code units of those chars in the text
// itself, which put and delete then change in place: "put Q into byte
// 2 of" an emoji and "bc" used to replace the emoji's second half, the
// byte offsets taken as code unit offsets (neville, openxtalk.org
// p=27559). Text the native encoding holds (one code unit to a byte),
// binary data, and a mark that added delimiters are left as they were.
static OXT_NOT_DURING_CALLS void OXTChunkMarkCharsOfBytes(OXTValueRef p_source, OXTMarkedText& x_mark)
{
    if (x_mark . changed != 0 || x_mark . text == nil ||
        OXTValueGetTypeCode(x_mark . text) != kOXTValueTypeCodeData ||
        OXTValueGetTypeCode(p_source) != kOXTValueTypeCodeString ||
        OXTStringCanBeNative((OXTStringRef)p_source))
        return;

    OXTStringRef t_text = (OXTStringRef)p_source;
    OXTRange t_units;
    if (OXTStringMapGraphemeIndices(t_text,
                                   OXTRangeMakeMinMax(x_mark . start, OXTMax(x_mark . start, x_mark . finish)),
                                   t_units))
    {
        OXTValueRelease(x_mark . text);
        x_mark . text = OXTValueRetain(t_text);
        x_mark . start = t_units . offset;
        x_mark . finish = t_units . offset + t_units . length;
    }
}

bool OXTChunk::evalvarchunk(OXTExecContext& ctxt, bool p_whole_chunk, bool p_force, OXTVariableChunkPtr& r_chunk)
{
    // OXT-Beyond: a byte chunk marks the variable's value as data (its
    // native bytes, one to a char). The value itself is kept, read once
    // here, for a Unicode text below: reading the variable again would run
    // the expressions of its index again ("byte 2 of tArray[nextKey()]").
    OXTAutoValueRef t_source;
    if (isdatachunk())
    {
        if (destvar == nil ||
            !ctxt . EvalExprAsValueRef(getvariable(ctxt), EE_CHUNK_SETCANTGETDEST, &t_source) ||
            !OXTChunkMarkValueAsData(ctxt, *t_source, r_chunk . mark))
        {
            if (destvar == nil)
                ctxt . LegacyThrow(EE_CHUNK_BADCONTAINER);
            ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
            return false;
        }
    }
    else if (isstringchunk())
        OXTEngineMarkVariable(ctxt, getvariable(ctxt), false, r_chunk . mark);

    // OXT-Beyond: a variable that cannot be read, as with a mistake in the key
    //   ("last line of tArray[1 / 0]"), leaves no text here. The part was looked
    //   for all the same, in whatever the memory held, and the engine crashed.
    if (ctxt . HasError())
    {
        evalfirstnumber(ctxt);
        ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
        return false;
    }

    // OXT-Beyond: a byte of a chunk of text ("put x into byte 1 of word 2
    // of tVar") marks the variable as data, its bytes, and then finds the
    // line, item or word in them. Those steps read the text they are given
    // as a string, and data is not one: 32-bit engines crashed on it
    // (signal 11), and "last word" or "word -1" counted bytes, not words.
    // The bytes become a native string of the same length, one character
    // to a byte, so every offset is the same byte offset as before, and the
    // byte step makes it data again (OXTStringsMarkBytesOfTextByRange/
    // ByOrdinal). A byte of the variable alone is left as data.
    if (isdatachunk() && isstringchunk() && !MarkedBytesAreText(ctxt, r_chunk . mark))
        return false;

    mark(ctxt, p_force, p_whole_chunk, r_chunk . mark);

    if (ctxt . HasError())
    {
        ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
        return false;
	}

    if (*t_source != nil)
        OXTChunkMarkCharsOfBytes(*t_source, r_chunk . mark);

	r_chunk . variable = destvar;
    r_chunk . chunk = getlastchunktype();

    return getelement(ctxt, r_chunk . element);
}

bool OXTChunk::evalurlchunk(OXTExecContext &ctxt, bool p_whole_chunk, bool p_force, int p_type, OXTUrlChunkPtr &r_chunk)
{
    OXTAutoStringRef t_url;

    if (!evalurl(ctxt, EE_CHUNK_BADEXPRESSION, &t_url))
        return false;
    
    // AL-2014-09-10: Don't fetch the url if this is a simple 'put into url...'
    if (p_type != PT_INTO || getlastchunktype() != CT_UNDEFINED)
    {
        OXTNetworkMarkUrl(ctxt, *t_url, r_chunk . mark);
        mark(ctxt, p_force, p_whole_chunk, r_chunk . mark);

        // OXT-Beyond: (a byte of a URL as a byte of an object, below)
        if (!ctxt . HasError() && !MarkedBytesAreText(ctxt, r_chunk . mark))
        {
            OXTValueRelease(r_chunk . mark . text);
            return false;
        }
    }
    else
        r_chunk . mark . text = nil;

    if (ctxt . HasError())
    {
        ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
        return false;
    }

    r_chunk . url = OXTValueRetain(*t_url);
    r_chunk . chunk = getlastchunktype();

    return true;
}

bool OXTChunk::evalobjectchunk(OXTExecContext &ctxt, bool p_whole_chunk, bool p_force, OXTObjectChunkPtr &r_chunk)
{
    OXTObjectPtr t_object;
    if (!getobj(ctxt, t_object, True))
    {
        ctxt . LegacyThrow(EE_CHUNK_CANTFINDOBJECT);
        return false;
    }

    return evalobjectchunkof(ctxt, t_object, p_whole_chunk, p_force, r_chunk);
}

// OXT-Beyond: the rest of evalobjectchunk, as it was, for an object already
//   found (OXTChunk::getsetmarkdowntext finds the object first, to ask whether
//   it is a field, and must not evaluate its reference twice)
bool OXTChunk::evalobjectchunkof(OXTExecContext &ctxt, OXTObjectPtr t_object, bool p_whole_chunk, bool p_force, OXTObjectChunkPtr &r_chunk)
{
    bool t_function = false;
    if (desttype == DT_FUNCTION && function != F_CLICK_FIELD
        && function != F_SELECTED_FIELD && function != F_FOUND_FIELD
        && function != F_MOUSE_CONTROL && function != F_FOCUSED_OBJECT
        && function != F_SELECTED_IMAGE
        && function != F_DRAG_SOURCE && function != F_DRAG_DESTINATION)
        t_function = true;

    // AL-2014-03-27: [[ Bug 12042 ]] Object chunk evaluation should include
    //  paragraph, sentence, and trueword chunks.
    if (!t_function && !isstringchunk() && !isdatachunk())
    {
        OXTMarkedText t_mark;
        t_mark . finish = INDEX_MAX;
        t_mark . start = 0;
        // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
        t_mark . changed = 0;
        t_mark . text = nil;
        r_chunk . object = t_object.object;
        r_chunk . part_id = t_object.part_id;
        r_chunk . chunk = CT_UNDEFINED;
        r_chunk . mark = t_mark;
        return true;
    }

    if (t_function && t_object . object -> gettype() == CT_FIELD)
        OXTInterfaceMarkFunction(ctxt, t_object, function, p_whole_chunk, r_chunk . mark);
    else
        OXTInterfaceMarkContainer(ctxt, t_object, p_whole_chunk, r_chunk . mark);

    // OXT-Beyond: (a function that says which word, or how many, can delete the
    //   object that has the text)
    OXTObjectHandle t_there(t_object . object);
    mark(ctxt, p_force, p_whole_chunk, r_chunk . mark);

    if (ctxt . HasError() || !ctxt . EnsureObjectIsThere(t_there, EE_CHUNK_CANTFINDOBJECT))
    {
        OXTValueRelease(r_chunk . mark . text);
        ctxt . LegacyThrow(EE_CHUNK_CANTMARK);
        return false;
    }

    // OXT-Beyond: a byte of a button, an image or a clip marks its text as data,
    //   which what puts into it and deletes from it read as a string, past the
    //   end of its memory. (It worked only where the two begin alike.)
    if (!MarkedBytesAreText(ctxt, r_chunk . mark))
    {
        OXTValueRelease(r_chunk . mark . text);
        return false;
    }

    r_chunk . object = t_object . object;
    r_chunk . part_id = t_object . part_id;
    r_chunk . chunk = !t_function ? getlastchunktype() : CT_CHARACTER;

    return true;
}

OXT_NOT_DURING_CALLS bool OXTChunk::evalelementchunk(OXTExecContext& ctxt, OXTObject *p_object, OXTProperListRef& r_elements)
{
    // OXT-Beyond: (a function that says which element can delete the object)
    OXTObjectHandle t_there(p_object);

    OXTAutoProperListRef t_elements;
    if (!OXTProperListCreateMutable(&t_elements))
        return false;
    
    OXTCRef *t_chunk;

    for (t_chunk = element; t_chunk != nil; t_chunk = t_chunk -> next)
    {
        // OXT-Beyond: (the list has values of its own, so this one is let go)
        OXTAutoValueRef t_evaluated;
        if (!ctxt . EvalExprAsValueRef(t_chunk -> startpos, EE_CHUNK_BADEXPRESSION, &t_evaluated))
            return false;
    
        if (OXTValueIsArray(*t_evaluated))
        {
            if (!OXTExtensionConvertFromScriptType(ctxt, kOXTProperListTypeInfo, InOut(t_evaluated)))
                return false;
            
            if (!OXTProperListAppendList(*t_elements, (OXTProperListRef)*t_evaluated))
                return false;
        }
        else
        {
            if (!OXTExtensionConvertFromScriptType(ctxt, kOXTStringTypeInfo, InOut(t_evaluated)))
                return false;
            
            if (!OXTProperListPushElementOntoBack(*t_elements, *t_evaluated))
                return false;
        }
        
    }
        
    return ctxt . EnsureObjectIsThere(t_there, EE_CHUNK_CANTFINDOBJECT) &&
        OXTProperListCopy(*t_elements, r_elements);
}

// This method returns true if the chunk represents a text chunk. A text chunk
// is considered to be one which:
//   - has a non-object function as base
//   - contains 'word', 'line', 'item', 'token' or 'character'.
// Its primary use is by the copy/cut/paste commands when determining if a set
// of targets is valid.
//
bool OXTChunk::istextchunk(void) const
{
    bool t_function = false;
    if (desttype == DT_FUNCTION && function != F_CLICK_FIELD
        && function != F_SELECTED_FIELD && function != F_FOUND_FIELD
        && function != F_MOUSE_CONTROL && function != F_FOCUSED_OBJECT
        && function != F_SELECTED_IMAGE
        && function != F_DRAG_SOURCE && function != F_DRAG_DESTINATION)
        t_function = true;
    
    if (!t_function && !isstringchunk() && !isdatachunk())
        return false;
    
    return true;
}

// MW-2012-01-25: [[ ParaStyles ]] Returns true if this is an explicit 'line' chunk.
// MW-2012-02-13: [[ Bug ]] Some function chunks should also be treated as lines.
bool OXTChunk::islinechunk(void) const
{
	// If we have any of item, token, word, character, codepoint, codeunit or byte entries then we are not a line.
	if (paragraph != nil || sentence != nil || item != nil || token != nil || trueword != nil
        || word != nil || character != nil || codepoint != nil || codeunit != nil || byte != nil)
		return false;

	// If there is a line entry, then we must be a line.
	if (cline != nil)
		return true;

	// Otherwise, we are only a line if we are of function type and it is one of the
	// 'line' functions.
	if (desttype == DT_FUNCTION && (function == F_SELECTED_LINE || function == F_FOUND_LINE || function == F_CLICK_LINE || function == F_MOUSE_LINE))
		return true;

	// We are not a line.
	return false;
}

// MW-2013-08-01: [[ Bug 10925 ]] Returns true if the chunk is just a var or indexed var.
bool OXTChunk::isvarchunk(void) const
{
	if (source != nil)
		return false;
	
	if (isstringchunk() || isdatachunk())
		return false;
	
	if (destvar != nil)
		return true;
	
	return false;
}

bool OXTChunk::isurlchunk(void) const
{
	return url != nil;
}

bool OXTChunk::issubstringchunk(void) const
{
	if (destvar == nil)
		return false;

    if (m_own_parts != nil)
        return false;
    
	if (isstringchunk() || isdatachunk())
		return true;

	return false;
}

bool OXTChunk::isstringchunk(void) const
{
    if (cline != nil || paragraph != nil || sentence != nil || item != nil || token != nil || trueword != nil
        || word != nil || character != nil || codepoint != nil || codeunit != nil)
		return true;
    
    return false;
}
