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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "cdata.h"
#include "scrolbar.h"
#include "field.h"
#include "OXTBlock.h"
#include "paragraf.h"
#include "oxterror.h"
#include "util.h"
#include "undolst.h"
#include "oxttheme.h"
#include "control-host.h"
#include "field-host.h"
#include "globals.h"
#include "inputstate.h"
#include "clipboard.h"
#include "dragdrop.h"
#include "interface-settings.h"
#include "context.h"
#include "redraw.h"
#include "scrollmessages.h"

#include "exec.h"
#include "exec-interface.h"
#include "nomemory.h"


int2 OXTField::clickx;
int2 OXTField::clicky;
int4 OXTField::goalx;

OXTRectangle OXTField::cursorrectp;
OXTRectangle OXTField::cursorrects;
Boolean OXTField::cursoron = False;
OXTField *OXTField::cursorfield = NULL;

Boolean OXTField::extend;
Boolean OXTField::extendwords;
Boolean OXTField::extendlines;
Boolean OXTField::contiguous = True;
int2 OXTField::widemargin = 14;
int2 OXTField::narrowmargin = 8;
OXTFieldHandle OXTField::linkfield;
bool OXTField::linkmarked;
OXTRectangle OXTField::linkrect;
OXTBlock *OXTField::linkstart;
OXTBlock *OXTField::linkend;
findex_t OXTField::linksi;
findex_t OXTField::linkei;
findex_t OXTField::composeoffset = 0;
findex_t OXTField::composelength = 0;
findex_t OXTField::composeconvertingsi = 0;
findex_t OXTField::composeconvertingei = 0;
Boolean OXTField::composing = False;
findex_t OXTField::composecursorindex = 0;

////////////////////////////////////////////////////////////////////////////////

// The rest of the engine, as fields know it (field-host.h)
static OXTFieldHost *s_field_host = nil;

void OXTFieldSetHost(OXTFieldHost *p_host)
{
	s_field_host = p_host;
}

OXTFieldHost *OXTFieldGetHost(void)
{
	return s_field_host;
}

////////////////////////////////////////////////////////////////////////////////

void OXTField::initializeinuse(void)
{
	activefield = nil;
	clickedfield = nil;
	foundfield = nil;
	linkfield = nil;
	linkmarked = false;
	linkstart = linkend = nil;
}

void OXTField::forgetclicked(void)
{
	clickedfield = nil;
}

void OXTField::forgetfound(void)
{
	if (foundfield . IsValid())
		foundfield -> clearfound();
}

OXTFieldHandle OXTField::takefound(void)
{
	OXTFieldHandle t_field = foundfield;
	foundfield = nil;
	return t_field;
}

void OXTField::givebackfound(OXTField *p_field)
{
	// (A handler may have found something else in the meantime)
	if (foundfield != p_field)
		forgetfound();
	foundfield = p_field;
}

////////////////////////////////////////////////////////////////////////////////

OXTField::OXTField()
{
	flags |= F_FIXED_HEIGHT | F_TRAVERSAL_ON;
	fdata = scrolls = NULL;
	paragraphs = NULL;
	curparagraph = focusedparagraph = NULL;
	textx = texty = 0;
	textheight = textwidth = 0;
	fixeda = fixedd = fixedheight = 0;
	m_text_ascent = m_text_descent = m_label_overhang = 0;
	m_widest_gone = false;
	leftmargin = rightmargin = topmargin = bottommargin = narrowmargin;
	indent = 0;
	cury = focusedy = firsty = topmargin;
	firstparagraph = lastparagraph = NULL;
	foundlength = 0;
	vscrollbar = hscrollbar = NULL;
	scrollbarwidth = OXTscrollbarwidth;
	tabs = NULL;
	ntabs = 0;
    alignments = NULL;
    nalignments = 0;
    cursor_movement = kOXTFieldCursorMovementDefault;
    text_direction = kOXTTextDirectionAuto;
	label = OXTValueRetain(kOXTEmptyString);
    
    // MM-2014-08-11: [[ Bug 13149 ]] Used to flag if a recompute is required during the next draw.
    m_recompute = false;
    m_words_back = nil;
    
    keyboard_type = kOXTInterfaceKeyboardTypeNone;
    return_key_type = kOXTInterfaceReturnKeyTypeNone;
}

OXTField::OXTField(const OXTField &fref) : OXTControl(fref)
{
	fdata = scrolls = NULL;
	paragraphs = NULL;
	curparagraph = focusedparagraph = NULL;
	textx = texty = 0;
	textheight = textwidth = 0;
	fixeda = fixedd = fixedheight = 0;
	m_text_ascent = m_text_descent = m_label_overhang = 0;
	m_widest_gone = false;
	indent = fref.indent;
	cury = focusedy = firsty = topmargin;
	firstparagraph = lastparagraph = NULL;
	foundlength = 0;
    cursor_movement = fref.cursor_movement;
    text_direction= fref.text_direction;
    keyboard_type = fref.keyboard_type;
    return_key_type = fref.return_key_type;
    
	if (fref.vscrollbar != NULL)
	{
		vscrollbar = new (nothrow) OXTScrollbar(*fref.vscrollbar);
		vscrollbar->setparent(this);
		vscrollbar->allowmessages(False);
		vscrollbar->setflag(flags & F_3D, F_3D);
		vscrollbar->setflag(flags & F_OPAQUE, F_OPAQUE);
		vscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
		vscrollbar->setembedded();
	}
	else
		vscrollbar = NULL;
	if (fref.hscrollbar != NULL)
	{
		hscrollbar = new (nothrow) OXTScrollbar(*fref.hscrollbar);
		hscrollbar->setparent(this);
		hscrollbar->allowmessages(False);
		hscrollbar->setflag(flags & F_3D, F_3D);
		hscrollbar->setflag(flags & F_OPAQUE, F_OPAQUE);
		hscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
		hscrollbar->setembedded();
	}
	else
		hscrollbar = NULL;
	scrollbarwidth = fref.scrollbarwidth;
	// OXT-Beyond: the tab stops and the tab alignments are C heap memory,
	//   as the tabStops and tabAlignments properties make them (OXTAutoArray,
	//   OXTMemoryAllocateCopy), so the copy makes them the same way and every
	//   free of them is OXTMemoryDeleteArray or OXTMemoryDeallocate. (The copy
	//   made them with new[], which the destructor then freed with free.)
	tabs = NULL;
	ntabs = 0;
	if (fref.ntabs != 0 &&
	    OXTMemoryAllocateCopy(fref.tabs, sizeof(uint2) * fref.ntabs, tabs))
		ntabs = fref.ntabs;
	alignments = NULL;
	nalignments = 0;
	if (fref.nalignments != 0 &&
	    OXTMemoryAllocateCopy(fref.alignments, sizeof(intenum_t) * fref.nalignments, alignments))
		nalignments = fref.nalignments;
	
	if (fref.fdata != NULL)
	{
		OXTCdata *fptr = fref.fdata;
		do
		{
			OXTCdata *newfdata = new (nothrow) OXTCdata(*fptr, this);
			newfdata->appendto(fdata);
			fptr = fptr->next();
		}
		while (fptr != fref.fdata);
	}
	OXTValueRetain(fref.label);
	label = fref.label;
	state &= ~CS_KFOCUSED;
    
    // MM-2014-08-11: [[ Bug 13149 ]] Used to flag if a recompute is required during the next draw.
    m_recompute = false;
    m_words_back = nil;
}

OXTField::~OXTField()
{
	// OK-2009-04-30: [[Bug 7517]] - Ensure the field is actually closed before deletion, otherwise dangling references may still exist,
	// particuarly if the field had image source characters.
	while (opened)
		close();
	
	if (opened && paragraphs != NULL)
	{
		closeparagraphs(paragraphs);
		fdata->setparagraphs(paragraphs);
	}
	while (fdata != NULL)
	{
		OXTCdata *fptr = fdata->remove
		                (fdata);
		delete fptr;
	}
	while (scrolls != NULL)
	{
		OXTCdata *fptr = scrolls->remove
		                (scrolls);
		fptr->setdata(0);
		delete fptr;
	}

	if (getstate(CS_FOREIGN_HSCROLLBAR))
		hscrollbar -> link(NULL);
	else
		delete hscrollbar;

	if (getstate(CS_FOREIGN_VSCROLLBAR))
		vscrollbar -> link(NULL);
	else
		delete vscrollbar;

	OXTMemoryDeleteArray(tabs); /* C heap memory: see the copy constructor */
    
    OXTMemoryDeallocate(alignments);

	OXTValueRelease(label);
}

Chunk_term OXTField::gettype() const
{
	return CT_FIELD;
}

const char *OXTField::gettypestring()
{
	return OXTfieldstring;
}

bool OXTField::visit_self(OXTObjectVisitor *p_visitor)
{
	return p_visitor -> OnField(this);
}

bool OXTField::visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
	bool t_continue;
	t_continue = true;

	if (t_continue && fdata != NULL)
	{
		// Loop through all the field data attached to this field.
		OXTCdata *t_fdata;
		t_fdata = fdata;

		do
		{
			// We include this field data in the following cases:
			//   1) it is shared and its id is 0
			//   2) the requested part is non-zero and the fdata's id matches it
			//   3) the requested part is zero.
			// OXT-Beyond: (it was asked of the first one of them each time. So the
			//   text of a card that wasn't shown, or one that was made shared later,
			//   was copied or saved without its fonts, sizes and styles)
			bool t_include;
			if (getflag(F_SHARED_TEXT))
				t_include = t_fdata -> getid() == 0;
			else if (p_part != 0)
				t_include = t_fdata -> getid() == p_part;
			else
				t_include = true;

			// If we are including this field data, then loop through its
			// paragraphs.
			if (t_include)
			{
				// MW-2012-11-22: [[ Bug 10558 ]] Make sure we visit the correct fdata!
				OXTParagraph *pgptr = t_fdata -> getparagraphs();

				OXTParagraph *tpgptr = pgptr;
				do
				{
					t_continue = tpgptr -> visit(p_options, p_part, p_visitor);
					tpgptr = tpgptr->next();
				}
				while(t_continue && tpgptr != pgptr);
			}

			t_fdata = t_fdata -> next();
		}
		while(t_continue && t_fdata != fdata);
	}

	return t_continue;
}

void OXTField::open()
{
	OXTScrollMessagesWait t_wait;

	// MW-2008-03-14: [[ Bug 5750 ]] Fix to focus border problem in fields used as menu lists in
	//   (for example) option menus. Make sure the CS_MENUFIELD state persists.
	bool t_is_menu_field;
	t_is_menu_field = getstate(CS_MENUFIELD) == True;
	OXTControl::open();
	if (t_is_menu_field)
		setstate(True, CS_MENUFIELD);

	if (hscrollbar != NULL && !getstate(CS_FOREIGN_HSCROLLBAR))
		hscrollbar->open();
	if (vscrollbar != NULL && !getstate(CS_FOREIGN_VSCROLLBAR))
		vscrollbar->open();
	// The text of the card that the stack leaves, which stays open until that closes
	OXTParagraph *t_left_text = NULL;
	uint4 t_left_card = 0;
	if (opened > 1)
	{
		t_left_text = paragraphs;
		t_left_card = fdata->getid();
		if (paragraphs != NULL)
			fdata->setparagraphs(paragraphs);
		if (vscrollbar != NULL)
		{
			OXTCdata *scrollptr = getcarddata(scrolls, fdata->getid(), False);
			if (scrollptr != NULL)
				scrollptr->setdata(texty);
			else
				if (texty != 0)
					getcarddata(scrolls, fdata->getid(), True)->setdata(texty);
		}
		if (this == foundfield)
		{
			foundoffset = 0;
			foundlength = 0;
			foundfield = nil;
		}
	}
	else
		setsbrects();
	paragraphs = NULL;

	uint4 parentid;
	if (flags & F_SHARED_TEXT)
		parentid = 0;
	else
		parentid = getcard()->getid();
	OXTCdata *foundptr = getcarddata(fdata, parentid, True);
	paragraphs = foundptr->getparagraphs();
	foundptr->totop(fdata);
	m_has_left_text = t_left_text != NULL && t_left_text != paragraphs;
	if (m_has_left_text)
		m_other_texts.push_back(t_left_card);
	if (paragraphs != t_left_text)
	{
		openparagraphs();
		do_recompute(false);
		if (vscrollbar != NULL)
		{
			OXTCdata *scrollptr = getcarddata(scrolls, parentid, False);
			if (scrollptr != NULL)
			{
				texty = scrollptr->getdata();
				cury = focusedy = topmargin - texty;
				resetscrollbars(True);
			}
		}
	}
}

void OXTField::close()
{
	OXTControl::close();
	if (m_has_left_text)
		OXTUndoForgetObject(this);
	if (opened)
		closeothertext();
	else
	{
		// MW-2007-12-18: [[ Bug 5497 ]] If a field is not truly closed, then we
		//   shouldn't reset all the dependent pointers. Only when it is closed
		//   once and for all do we reset click and active field pointers.
		
		// MW-2005-12-01: [[Bug]] I-Beam cursor does not reset on field close
		
		if ((state & CS_IBEAM) != 0)
			OXTFieldGetHost() -> SetIBeam(getstack(), false);
		if (linkfield == this)
			forgetlink();
		if (clickedfield == this)
			clickedfield = nil;
		if (activefield == this)
			activefield = nil;
		if (foundfield == this)
		{
			foundoffset = 0;
			foundlength = 0;
			foundfield = nil;
		}
		// OXT-Beyond: and the insertion point (removecursor does nothing in a field
		//   that is closed already, as one that is deleted is). The next field made
		//   could be at the address of a deleted one, and then it was drawn with the
		//   insertion point where the old one had it.
		if (cursorfield == this)
		{
			cursoron = False;
			cursorfield = NULL;
		}
		if (paragraphs != NULL)
		{
			closeparagraphs(paragraphs);
			fdata->setparagraphs(paragraphs);
			if (vscrollbar != NULL)
			{
				OXTCdata *scrollptr = getcarddata(scrolls, fdata->getid(), False);
				if (scrollptr != NULL)
					scrollptr->setdata(texty);
				else
					if (texty != 0)
						getcarddata(scrolls, fdata->getid(), True)->setdata(texty);
			}
		}
		curparagraph = focusedparagraph = NULL;
	}
	if (vscrollbar != NULL && vscrollbar->getopened() > opened)
		vscrollbar->close();
	if (hscrollbar != NULL && hscrollbar->getopened() > opened)
		hscrollbar->close();
}

void OXTField::kfocus()
{
	OXTScrollMessagesWait t_wait;

	if (opened && !(state & CS_KFOCUSED) && flags & F_TRAVERSAL_ON)
	{
		uint2 t_old_trans;
		t_old_trans = gettransient();
		state |= CS_KFOCUSED;
        
        if (activefield && activefield != this)
            activefield->unselect(True, True);
        activefield = this;
        clearfound();
        
		if (flags & F_LIST_BEHAVIOR)
		{
			if (!(flags & F_TOGGLE_HILITE))
				if ((!focusedparagraph->isselection()
				     && !focusedparagraph->IsEmpty())
				        || focusedparagraph->next() != focusedparagraph)
				{
					focusedparagraph->sethilite(True);
					updateparagraph(False, False);
				}
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
			//   possible change in transient.
			layer_transientchangedandredrawall(t_old_trans);
			replacecursor(False, False);
			message(OXTM_focus_in);
			if (isdeleted())
				return;
		}
		else
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
			//   possible change in transient.
			layer_transientchangedandredrawall(t_old_trans);
			
			OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . blink_rate);
			if (!(state & CS_MFOCUSED) && flags & F_AUTO_TAB)
				seltext(0, getpgsize(paragraphs), True);
			if (flags & F_TRAVERSAL_ON && !(flags & F_LOCK_TEXT))
				message(OXTM_open_field);
			else
				message(OXTM_focus_in);
			if (isdeleted())
				return;
                
            // PM-2015-03-05: [[ Bug 14664 ]] Avoid flickering and draw cursor in the correct position after focussing the field
            replacecursor(False, False);
		}
		if (!(flags & F_LOCK_TEXT))
			OXTFieldGetHost() -> SetInputMethod(getstack(), true);
	}
}

void OXTField::kunfocus()
{
	OXTScrollMessagesWait t_wait;

	if (state & CS_KFOCUSED)
	{
		getstack() -> resetcursor(True);
	
		stopcomposition(False, True);
		OXTFieldGetHost() -> SetInputMethod(getstack(), false);

		uint2 t_old_trans;
		t_old_trans = gettransient();

		state &= ~CS_KFOCUSED;

		if (flags & F_LIST_BEHAVIOR)
		{
			if (activefield == this)
				unselect(True, True);
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
			//   possible change in transient.
			layer_transientchangedandredrawall(t_old_trans);
			removecursor();
			message(OXTM_focus_out);
		}
		else
		{
			OXTscreen->cancelmessageobject(this, OXTM_internal);
			removecursor();
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
			//   possible change in transient.
			layer_transientchangedandredrawall(t_old_trans);
			if (flags & F_LOCK_TEXT)
				message(OXTM_focus_out);
			else
				if (state & CS_CHANGED)
				{
					message(OXTM_close_field);
					if (!(state & CS_KFOCUSED))
						state &= ~CS_CHANGED;
				}
				else
					message(OXTM_exit_field);
			if (!(state & CS_KFOCUSED) && activefield == this
			        && !focusedparagraph->isselection()
			        && firstparagraph == lastparagraph)
				activefield = nil;
		}
	}
    
    // MM-2014-08-11: [[ Bug 13149 ]] Flag that a recompute is potentially required at the next draw.
    if (state & CS_SELECTED)
        m_recompute = false;
}

Boolean OXTField::kdown(OXTStringRef p_string, KeySym key)
{
	OXTScrollMessagesWait t_wait;

	if (state & CS_NO_FILE)
		return False;
	if (key == XK_Return || key == XK_KP_Enter || key == XK_Tab)
	{
		OXTAutoStringRef t_string;
		OXTMust(OXTStringFormat(&t_string, "%d", key));
		if (message_with_valueref_args(OXTM_raw_key_down, *t_string) == ES_NORMAL)
			return True;
	}
	Exec_stat stat;
	switch (key)
	{
	case XK_Return:
		stat = message(OXTM_return_in_field);
		if (stat == ES_NORMAL || stat == ES_ERROR)
			return True;
		break;
	case XK_KP_Enter:
		stat = message(OXTM_enter_in_field);
		if (stat == ES_NORMAL || stat == ES_ERROR)
			return True;
		break;
	case XK_Tab:
		break;
	case XK_Up:
	case XK_Down:
	case XK_Left:
	case XK_Right:
		if (!OXTInterfaceControlSettings() . text_arrows)
			return OXTObject::kdown(p_string, key);
		// Fall through...
	default:
		if (OXTObject::kdown(p_string, key))
			return True;
		break;
	}

	// MW-2008-01-11: [[ Bug 4360 ]] Hilite remains after removing focus in arrowKey handler.
	//   We must not only check that the focused paragraph is NULL, but also whether the
	//   activefield is us....
	// MW-2008-02-13: ... unless we are doing a mousewheely thing - in which case the currently
	//   non-active field can scroll
	// MW-2008-03-14: [[ Bug 5750 ]] ... or we are a menufield
	// MW-2008-03-18: [[ Bug 6156 ]] ... or a field with list behaviour set
	if (key != XK_WheelDown && key != XK_WheelUp && key != XK_WheelLeft && key != XK_WheelRight && (focusedparagraph == NULL || activefield != this) && !getstate(CS_MENUFIELD) && !getflag(F_LIST_BEHAVIOR))
		return False;

	//windows likes to echo keydowns

	Field_translations function;
	if (!getkeyfunction(key, p_string, function))
		return False;

	// MW-2008-02-26: [[ Bug 5939 ]] 'Escape' key inserts characters into fields
	if (key == XK_Escape)
		return False;
	
	switch (function)
	{
	case FT_UNDEFINED:
		if (!getflag(F_LOCK_TEXT))
		{
			if (OXTStringIsEmpty(p_string))
				return False;
            
            // MW-2014-04-25: [[ Bug 5545 ]] This method will do the appropriate behavior
            //   based on platform.
            OXTscreen -> hidecursoruntilmousemoves();

			finsertnew(function, p_string, key);
		}
		break;
	case FT_SELECTALL:
		seltext(0, getpgsize(nil), True);
		break;
	case FT_DELBCHAR:
    case FT_DELBSUBCHAR:
	case FT_DELBWORD:
	case FT_DELFCHAR:
	case FT_DELFWORD:
	case FT_DELBOL: // Not implemented yet
	case FT_DELEOL: // Not implemented yet
	case FT_DELBOP: // Not implemented yet
	case FT_DELEOP:
		if (!getflag(F_LOCK_TEXT))
			fdel(function, p_string, key);
		break;
	case FT_HELP:
		fhelp(function, p_string, key);
		break;
	case FT_UNDO:
		if (!getflag(F_LOCK_TEXT))
		fundo(function, p_string, key);
		break;
	case FT_CUT:
		if (!getflag(F_LOCK_TEXT))
			fcut(function, p_string, key);
		break;
	case FT_CUTLINE:
		if (!getflag(F_LOCK_TEXT))
			fcutline(function, p_string, key);
		break;
	case FT_COPY:
		if (!getflag(F_LOCK_TEXT))
			fcopy(function, p_string, key);
		break;
	case FT_PASTE:
		if (!getflag(F_LOCK_TEXT))
			fpaste(function, p_string, key);
		break;
	case FT_TAB:
		ftab(function, p_string, key);
		break;
	case FT_FOCUSFIRST:
	case FT_FOCUSLAST:
	case FT_FOCUSNEXT:
	case FT_FOCUSPREV:
		ffocus(function, p_string, key);
		break;
	case FT_PARAGRAPHAFTER:
		if (!getflag(F_LOCK_TEXT))
		{
			freturn(function, p_string, key);
			fmove(FT_LEFTCHAR, p_string, key);
		}
		break;
	case FT_PARAGRAPH:
		if (!getflag(F_LOCK_TEXT))
			freturn(function, p_string, key);
		break;
	case FT_CENTER:
		fcenter(function, p_string, key);
		break;
	case FT_SCROLLUP:
	case FT_SCROLLDOWN:
	case FT_SCROLLLEFT:
	case FT_SCROLLRIGHT:
	case FT_SCROLLPAGEUP:
	case FT_SCROLLPAGEDOWN:
	case FT_SCROLLTOP:
	case FT_SCROLLBOTTOM:
		fscroll(function, p_string, key);
		break;
	default:
		fmove(function, p_string, key);
		break;
	}
	return True;
}

Boolean OXTField::mfocus(int2 x, int2 y)
{
	OXTScrollMessagesWait t_wait;

	Tool tool = getstack()->gettool(this);
	if (!(flags & F_VISIBLE || showinvisible())
	    || (flags & F_DISABLED && tool == T_BROWSE) || state & CS_NO_FILE)
		return False;
	if (sbfocus(x, y, hscrollbar, vscrollbar))
	{
		if (state & CS_IBEAM)
		{
			state &= ~CS_IBEAM;
			OXTFieldGetHost() -> SetIBeam(getstack(), false);
		}
		return True;
	}
	if (flags & F_F_AUTO_ARM && flags & F_LOCK_TEXT && flags & F_LIST_BEHAVIOR)
	{
		if (x != mx || y != my)
			hiliteline(x, y);
		return OXTControl::mfocus(x, y);
	}
	if (state & CS_SELECTING)
	{
		if (x != mx || y != my)
		{
			// MW-2012-01-25: [[ FieldMetrics ]] Co-ordinates are now card-based.
			extendselection(x, y);
			mx = x;
			my = y;
		}
		if (flags & F_LOCK_TEXT)
			return OXTControl::mfocus(x, y);
		return True;
	}
	Boolean oldstate = True;
	if (linkfield.IsBoundTo(this))
		oldstate = OXTU_point_in_rect(linkrect, mx, my);
	Boolean getfocus = OXTControl::mfocus(x, y);
	if (getfocus && tool == T_BROWSE && hscrollbar != NULL && vscrollbar != NULL
	        && x > rect.x + rect.width - scrollbarwidth
	        && y > rect.y + rect.height - scrollbarwidth)
		getfocus = False;
	if (!(flags & F_LOCK_TEXT))
	{
		// Some control paths here do not explicitly set the cursor, so we take
		// note of this and reset the stack's cursor if nothing else does. This
		// is needed to ensure that a hidden cursor doesn't stick in some difficult
		// to locate circumstances...
		bool t_cursor_set;
		t_cursor_set = false;
		
		// MW-2008-03-18: [[ Bug 6106 ]] Cursor changes to i-beam in focus border and
		//   border of fields - fixed by making sure we ignore focus messages that
		//   land in the boder of the field.
		bool t_show_ibeam;
		if (OXTU_point_in_rect(getfrect(), x, y))
			t_show_ibeam = true;
		else
			t_show_ibeam = false;
		
		if (getfocus && t_show_ibeam && !(state & CS_IBEAM) && tool == T_BROWSE)
		{
			state |= CS_IBEAM;
			OXTFieldGetHost() -> SetIBeam(getstack(), true);
			t_cursor_set = true;
		}
		else if (!getfocus && !t_show_ibeam && state & CS_IBEAM)
		{
			state &= ~CS_IBEAM;
			OXTFieldGetHost() -> SetIBeam(getstack(), false);
			t_cursor_set = true;
		}
		
		if (state & CS_DRAG_TEXT)
			dragtext();
		else if (getfocus && activefield == this && (focusedparagraph->isselection() || firstparagraph != lastparagraph))
		{
			computedrag();
			t_cursor_set = true;
		}

		if (!t_cursor_set)
			getstack() -> resetcursor(False);
	}
	else
		if (linkfield.IsBoundTo(this))
		{
			Boolean newstate = OXTU_point_in_rect(linkrect, mx, my);
			if (newstate != oldstate)
				marklink(newstate == True);
		}
	return getfocus;
}

void OXTField::munfocus()
{
	if (state & CS_IBEAM)
		OXTFieldGetHost() -> SetIBeam(getstack(), false);
	state &= ~(CS_HSCROLL | CS_VSCROLL | CS_SELECTING | CS_IBEAM);
	extend = extendwords = False;
	forgetlink();

	OXTControl::munfocus();
}

void OXTField::mdrag(void)
{
	// Don't act as a field drag if the cursor is within a scrollbar
	if (getstate(CS_HSCROLL) || getstate(CS_VSCROLL))
		return;

	// We can do an automatic (engine-based) drag from a field if the following
    // conditions are true:
    //  - the drag start message was not handled (or failed, or passed)
    //  - the field contains draggable text
    //
	bool t_auto_start;
	if (getflag(F_LOCK_TEXT) || getstate(CS_SOURCE_TEXT))
		t_auto_start = message(OXTM_drag_start) != ES_NORMAL;
	else
		t_auto_start = false;

    // This field is the object being dragged
	OXTDragDropSetCandidate(this);

    // If we're not using engine-based dragging, there isn't anything more to
    // do for the moment.
	if (!t_auto_start || isdeleted())
		return;

    // If there is nothing to drag, there are no contents to put on the drag
    // board.
	if (!getstate(CS_SOURCE_TEXT))
		return;

    // Serialise the current selection and place it on the drag board.
	OXTAutoDataRef t_data;
	if (pickleselection(&t_data))
	{
		OXTDragDropSetAllowedActions(DRAG_ACTION_MOVE | DRAG_ACTION_COPY);
		if (!OXTClipboard::GetSystemDragboard()->AddLiveCodeStyledText(*t_data))
        {
            // If we failed to put the data on the drag board, prohibit the drag
            OXTDragDropSetAllowedActions(0);
        }
	}
}

Boolean OXTField::mdown(uint2 which)
{
	OXTScrollMessagesWait t_wait;

	if (state & CS_MFOCUSED)
		return False;
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	state |= CS_MFOCUSED;
	state &= ~CS_SOURCE_TEXT;
	Tool tool = getstack()->gettool(this);
	if (tool == T_BROWSE
	        && sbdown(which, hscrollbar, vscrollbar))
		return True;
	switch (which)
	{
	case Button1:
		switch (tool)
		{
		case T_BROWSE:
		{
			// MW-2011-02-26: [[ Bug 9417 ]] When clicking on a link in a list we
			//   still do any autoHilite behavior.
			bool t_is_link_in_list;
			t_is_link_in_list = false;
			
			clickedfield = this;
			clickx = mx;
			clicky = my;
			forgetlink();
			// MW-2011-02-26: [[ Bug 9417 ]] We now get a single char click loc
			//   which then gets extended to the full link in 'getlinkdata()'.
			if ((flags & F_LOCK_TEXT || OXTInputGetModifiers() & MS_CONTROL)
			        && locmark(False, False, False, True, True, linksi, linkei))
			{
				getlinkdata(linkrect, linkstart, linkend);
				if (linkstart != NULL)
				{
					linkfield = this;
					marklink(true);
					if (!getflag(F_LIST_BEHAVIOR))
					{
						message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
						return True;
					}
					
					t_is_link_in_list = true;
				}
			}
			if (flags & F_TRAVERSAL_ON ||
			    ((flags & F_LOCK_TEXT || OXTInputGetModifiers() & MS_CONTROL) && flags & F_LIST_BEHAVIOR))
			{
				if (flags & F_TRAVERSAL_ON && !(state & CS_KFOCUSED)
				        && !(flags & F_NO_AUTO_HILITE))
				{
					// MW-2010-10-04: [[ Bug 9027 ]] Keep track of whether the field is still being
					//   'mouseDowned'. If there is no longer a mouse down in effect after the openField
					//    we don't do any of the selection stuff.
					state |= CS_MOUSEDOWN;
					OXTControlGetHost() -> SetKeyFocus(getstack(), this);
					// (A handler of openField may delete it too, or take its group
					// from the card, which closes it)
					if (isdeleted() || !(state & CS_KFOCUSED) || !stillopen())
					{
						state &= ~CS_MFOCUSED;
						return False;
					}
					if (!(state & CS_MOUSEDOWN))
						return True;
				}
				if ((paragraphs != paragraphs->next() || !paragraphs->IsEmpty())
				        && !(flags & F_LIST_BEHAVIOR
				             && (my - rect.y > (int4)(textheight + topmargin - texty))))
				{
					// MW-2012-01-25: [[ FieldMetrics ]] Co-ordinates are now card-based.
					startselection(mx, my, False);
					if (flags & F_LOCK_TEXT || flags & F_LIST_BEHAVIOR)
						message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
					if (t_is_link_in_list)
						endselection();
				}
				else
				{
					// OXT-Beyond: a press in a list that takes no focus (its
					// traversalOn is false) ends the selection of the field
					// that has it, which is not the active field any more and
					// takes no keys, though it keeps the focus and its caret.
					// A press in its text makes it the active field again
					// (startselection). An empty field has no text to press
					// on, and took no keys until it had lost the focus and
					// got it back
					if (state & CS_KFOCUSED && activefield != this
					        && !(flags & (F_LOCK_TEXT | F_LIST_BEHAVIOR | F_NO_AUTO_HILITE)))
					{
						if (activefield)
							activefield->unselect(True, True);
						activefield = this;
						replacecursor(True, True);
					}
					if (flags & F_LOCK_TEXT || OXTInputGetModifiers() & MS_CONTROL)
						message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
				}
			}
			else
				message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
		}
		break;
		case T_FIELD:
		case T_POINTER:
			if (activefield == this)
				unselect(True, True);
			else
				if (flags & F_LIST_BEHAVIOR)
					sethilitedlines(NULL, 0);
			start(True);
			break;
		case T_HELP:
			break;
		default:
			return False;
		}
		break;
	case Button2:
		if (flags & F_LOCK_TEXT || getstack()->gettool(this) != T_BROWSE)
		{
			clickedfield = this;
			clickx = mx;
			clicky = my;
			message_with_valueref_args(OXTM_mouse_down, OXTSTR("2"));
		}
		break;
	case Button3:
		clickedfield = this;
		clickx = mx;
		clicky = my;
		message_with_valueref_args(OXTM_mouse_down, OXTSTR("3"));
		break;
	}
	return True;
}

Boolean OXTField::mup(uint2 which, bool p_release)
{
	OXTScrollMessagesWait t_wait;

	if (!(state & (CS_MFOCUSED | CS_DRAG_TEXT)))
		return False;
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);
	state &= ~(CS_MFOCUSED | CS_MOUSEDOWN);
	if (state & CS_GRAB)
	{
		ungrab(which);
		return True;
	}
	Tool tool = getstack()->gettool(this);
	if (tool == T_BROWSE
	        && sbup(which, hscrollbar, vscrollbar))
	{
		if (flags & F_F_AUTO_ARM && flags & F_LOCK_TEXT
		        && flags & F_LIST_BEHAVIOR)
		{
			findex_t index = ytooffset(texty);
			findex_t ei = index;
			focusedparagraph = indextoparagraph(paragraphs, index, ei)->next();
			focusedy = paragraphtoy(focusedparagraph);
		}
		return True;
	}
	switch (which)
	{
	case Button1:
		switch (tool)
		{
		case T_BROWSE:
			if (state & CS_SOURCE_TEXT)
			{
				state &= ~CS_SOURCE_TEXT;

				// MW-2007-11-23: [[ Bug 5546 ]] Make sure we don't reset the activefield when unselecting
				//   (i.e. pass 'False' as the clear parameter to unselect)
				unselect(False, True);

				state |= CS_SELECTING;

				// MW-2012-01-25: [[ FieldMetrics ]] Co-ordinates are now card-based.
				setfocus(clickx, clicky);
			}
			if (state & CS_SELECTING)
			{
				endselection();
				OXTUndoForget();
				signallisteners(P_HILITED_LINES);
				message(OXTM_selection_changed);
			}
			if (!(state & CS_DRAG_TEXT))
				if ((flags & F_LOCK_TEXT || OXTInputGetModifiers() & MS_CONTROL))
                {
					if (!p_release && OXTU_point_in_rect(rect, mx, my))
                    {
                        if (flags & F_LIST_BEHAVIOR
                                && (my - rect.y > (int4)(textheight + topmargin - texty)
                                    || (paragraphs == paragraphs->next()
                                        && paragraphs->IsEmpty())))
                            message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
						else
						{
							OXTAutoStringRef t_string;
							if (clicklink(&t_string)
							        && message_with_valueref_args(OXTM_link_clicked, *t_string) == ES_NORMAL)
								return True;

                            message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
						}
                    }
					else
						message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
                }
			break;
		case T_FIELD:
		case T_POINTER:
			end(true, p_release);
			break;
		case T_HELP:
			help();
			break;
		default:
			return False;
		}
		break;
	case Button2:
		if (flags & F_LOCK_TEXT || getstack()->gettool(this) != T_BROWSE)
		{
			if (!p_release && OXTU_point_in_rect(rect, mx, my))
				message_with_valueref_args(OXTM_mouse_up, OXTSTR("2"));
			else
				message_with_valueref_args(OXTM_mouse_release, OXTSTR("2"));
		}
		else if (OXTscreen -> hasfeature(PLATFORM_FEATURE_TRANSIENT_SELECTION))
		{
            // Lock the selection
            OXTClipboard::GetSystemSelectionClipboard()->Lock();
            
            // Pasting styled text with middle-click isn't currently supported.
            // On the only platform where we support selection pasting (Linux),
            // a large number of apps use HTML to supply styled text but our
            // HTML parsing code doesn't really understand HTML so trying to
            // paste styled text here just causes a mess.
            //
            // Strangely, this doesn't seem to affect normal pasting as the
            // affected apps also supply RTF there, which we can parse fairly
            // well.
            if (OXTClipboard::GetSystemSelectionClipboard()->HasText())
            {
                OXTAutoStringRef t_text;
                if (OXTClipboard::GetSystemSelectionClipboard()->CopyAsText(&t_text))
                {
                    // Set the focus position based on the current mouse
                    // position and enter the text as if it came from the
                    // keyboard.
                    extend = extendwords = False;
                    setfocus(mx, my);
                    typetext(*t_text);
                }
            }
            
            // Unlock the selection
            OXTClipboard::GetSystemSelectionClipboard()->Unlock();
		}
		break;
	case Button3:
		if (!p_release && OXTU_point_in_rect(rect, mx, my))
			message_with_valueref_args(OXTM_mouse_up, OXTSTR("3"));
		else
			message_with_valueref_args(OXTM_mouse_release, OXTSTR("3"));
		break;
	}
	return True;
}

// MW-2011-01-31: [[ Bug 9284 ]] Given you can click-drag-select and triple-click-select
//   in locked fields, you should probably be able to double-click select also!
// MW-2011-02-04: [[ Bug 9377 ]] Reverting 9284 - needs further investigation before
//   fixing.
Boolean OXTField::doubledown(uint2 which)
{
	OXTScrollMessagesWait t_wait;

	if (which == Button1 && getstack()->gettool(this) == T_BROWSE)
	{
		if (sbdoubledown(which, hscrollbar, vscrollbar))
			return True;
		clickedfield = this;
		// MW-2012-10-02: [[ Bug 10290 ]] Only start a selection in a traversalOn field
		//   if it is the active field. This stops oddness when double-click gets interleaved
		//   with tab.
		if (flags & F_LIST_BEHAVIOR && (flags & F_TOGGLE_HILITE))
			mdown(which);
		else if (!(flags & F_LOCK_TEXT || OXTInputGetModifiers() & MS_CONTROL) &&
				 (!getflag(F_TRAVERSAL_ON) || activefield == this))
		{
			state |= CS_MFOCUSED;
			// MW-2012-01-25: [[ FieldMetrics ]] Co-ordinates are now card-based.
			startselection(mx, my, True);
			return True;
		}
	}
	return OXTControl::doubledown(which);
}

Boolean OXTField::doubleup(uint2 which)
{
	OXTScrollMessagesWait t_wait;

	if (which == Button1 && getstack()->gettool(this) == T_BROWSE)
	{
		if (state & CS_SELECTING)
		{
			state &= ~CS_MFOCUSED;
			endselection();
			OXTUndoForget();
			signallisteners(P_HILITED_LINES);
			message(OXTM_selection_changed);
			return True;
		}
		if (state & CS_DRAG_TEXT)
		{
			removecursor();
			state &= ~(CS_DRAG_TEXT | CS_MFOCUSED);
			getstack()->resetcursor(True);
		}
		if (sbdoubleup(which, hscrollbar, vscrollbar))
			return True;
		if (flags & F_LIST_BEHAVIOR && (flags & F_TOGGLE_HILITE))
			mup(which, false);
	}
	return OXTControl::doubleup(which);
}

void OXTField::timer(OXTNameRef mptr, OXTParameter *params)
{
	OXTScrollMessagesWait t_wait;

	if (OXTNameIsEqualToCaseless(mptr, OXTM_internal))
	{
		if (opened && (state & CS_KFOCUSED)
		        && !(state & CS_DRAG_TEXT))
		{
			if (cursoron)
				removecursor();
			else
				replacecursor(False, False);
			OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . blink_rate);
		}
	}
	else if (OXTNameIsEqualToCaseless(mptr, OXTM_internal2))
		{
			if (opened)
			{
				if (state & CS_SELECTING)
				{
					// MW-2012-01-25: [[ FieldMetrics ]] Co-ordinates are now card-based.
					if (!OXTU_point_in_rect(getfrect(), mx, my))
						extendselection(mx, my);
					OXTscreen->addtimer(this, OXTM_internal2, OXTInterfaceRateSettings() . sync_rate);
				}
				else
				{
					if (state & CS_DRAG_TEXT)
					{
						if (!OXTU_point_in_rect(getfrect(), mx, my))
							dragtext();
						OXTscreen->addtimer(this, OXTM_internal2, OXTInterfaceRateSettings() . sync_rate);
					}
				}
			}
		}
		else
			OXTControl::timer(mptr, params);
}

void OXTField::select()
{
	if (activefield == this)
		unselect(True, True);
	OXTControl::select();
}

uint2 OXTField::gettransient() const
{
	if (state & CS_KFOCUSED && OXTThemeGetLook() != LF_WIN95
	        && borderwidth != 0 && !(extraflags & EF_NO_FOCUS_BORDER))
		return OXTfocuswidth;
	return 0;
}

void OXTField::applyrect(const OXTRectangle &nrect)
{
	OXTScrollMessagesWait t_wait;

	// The contents only need to be laid out if the size changes. In particular,
    // it is the width that is important; the height does not affect layout.
    bool t_resized = false;
    if (nrect.width != rect.width)
        t_resized = true;
    
    rect = nrect;
	setsbrects();

	// MW-2007-07-05: [[ Bug 2435 ]] - 'Caret' doesn't move with the field when its rect changes
	if (cursoron)
		replacecursor(False, False);
    
    if (t_resized)
        do_recompute(true);
    
    // MM-2014-08-11: [[ Bug 13149 ]] Flag that a recompute is potentially required at the next draw.
    if (state & CS_SIZE)
        m_recompute = true;
}

// MW-2012-01-25: [[ ParaStyles ]] Parse the given string as a list of tab-stops.
// MW-2012-02-11: [[ TabWidths ]] The 'which' parameter determines what style of tabStops to
//   parse - widths or stops.
bool OXTField::parsetabstops(Properties which, OXTStringRef data, uint16_t*& r_tabs, uint16_t& r_tab_count)
{
	uint2 *newtabs;
	uint2 newntabs;
	newtabs = nil;
	newntabs = 0;
	uindex_t t_tab_capacity = 0;

	uint4 l = OXTStringGetLength(data);
    OXTAutoMallocPointer<char> t_data;
    if (!OXTStringConvertToCString(data, &t_data))
        return false;
	const char *sptr = *t_data;
	while (l)
	{
		int32_t i1;
		Boolean done;
		i1 = OXTU_strtol(sptr, l, ',', done);
		// MW-2012-02-10: [[ HiddenTabs ]] Allow a zero-width tab, now used to indicate
		//   invisibility of the column in vGrid mode.
		if (!done || i1 < 0)
		{
			OXTeerror->add(EE_FIELD_TABSNAN, 0, 0, data);
			OXTMemoryDeleteArray(newtabs);
			return false;
		}
		// OXT-Beyond: every caller frees the tab stops with OXTMemoryDeallocate
		//   or OXTMemoryDeleteArray, so they are made by OXTMemoryResizeArray,
		//   not by OXTU_realloc (new[]).
		if (!OXTMemoryResizeArray(newntabs + 1, newtabs, t_tab_capacity))
		{
			OXTMemoryDeleteArray(newtabs);
			return false;
		}
		// MW-2012-02-11: [[ TabWidths ]] Assume all entries are relative if in tabWidths
		//   mode.
		// MW-2013-01-15: [[ Bug 10614 ]] If the previous tab is the same as the current one
		//   then make sure we record a zero width.
		if (newntabs > 0 && (which == P_TAB_WIDTHS || i1 < (int2)newtabs[newntabs - 1]))
			i1 += (int2)newtabs[newntabs - 1];
		newtabs[newntabs++] = i1;
	}

	r_tabs = newtabs;
	r_tab_count = newntabs;

	return true;
}

// MW-2012-02-11: [[ TabWidths ]] This method formats the tabStops in either stops or
//   widths style depending on the value of which.
bool OXTField::formattabstops(Properties which, uint16_t *tabs, uint16_t tab_count, OXTStringRef &r_result)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;

	int32_t t_previous_tab = 0;
	for(uint32_t i = 0; i < tab_count; i++)
	{
		if (!OXTListAppendInteger(*t_list, tabs[i] - t_previous_tab))
			return false;
		if (which != P_TAB_STOPS)
			t_previous_tab = tabs[i];
	}

	return OXTListCopyAsString(*t_list, r_result);
}

bool OXTField::parsetabalignments(OXTStringRef p_data, intenum_t *&r_alignments, uindex_t &r_alignment_count)
{
    OXTAutoProperListRef t_list;
    if (!OXTStringSplitByDelimiter(p_data, OXTSTR(","), kOXTStringOptionCompareExact, &t_list))
		return false;

    uindex_t t_count;
	t_count = OXTProperListGetLength(*t_list);
    
    OXTAutoArray<intenum_t> t_alignments;
	if (!t_alignments.Extend(t_count))
		return false;
    
    for (uindex_t i = 0; i < t_count; i++)
    {
        OXTValueRef t_item;
		t_item = OXTProperListFetchElementAtIndex(*t_list, i);

        if (OXTStringIsEqualToCString((OXTStringRef)t_item, "left", kOXTStringOptionCompareCaseless))
        {
            t_alignments[i] = kOXTParagraphTextAlignLeft;
        }
        else if (OXTStringIsEqualToCString((OXTStringRef)t_item, "right", kOXTStringOptionCompareCaseless))
        {
            t_alignments[i] = kOXTParagraphTextAlignRight;
        }
        else if (OXTStringIsEqualToCString((OXTStringRef)t_item, "center", kOXTStringOptionCompareCaseless))
        {
            t_alignments[i] = kOXTParagraphTextAlignCenter;
        }
        else
        {
            return false;
        }
    }
    
    t_alignments . Take(r_alignments, r_alignment_count);
	return true;
}

bool OXTField::formattabalignments(const intenum_t *p_alignments, uindex_t p_alignment_count, OXTStringRef &r_result)
{
    if (p_alignment_count == 0)
    {
        r_result = OXTValueRetain(kOXTEmptyString);
        return true;
    }
    
    OXTAutoListRef t_list;
    if (!OXTListCreateMutable(',', &t_list))
		return false;
    
    for (uindex_t i = 0; i < p_alignment_count; i++)
    {
        switch (p_alignments[i])
        {
            case kOXTParagraphTextAlignLeft:
                if (!OXTListAppendCString(*t_list, "left"))
					return false;
                break;
                
            case kOXTParagraphTextAlignRight:
                if (!OXTListAppendCString(*t_list, "right"))
					return false;
                break;
                
            case kOXTParagraphTextAlignCenter:
                if (!OXTListAppendCString(*t_list, "center"))
					return false;
                break;
                
            case kOXTParagraphTextAlignJustify:
                if (!OXTListAppendCString(*t_list, "justify"))
					return false;
                break;
                
            default:
				OXTUnreachableReturn(false);
        }
    }
    
    return OXTListCopyAsString(*t_list, r_result);
}

void OXTField::setcaret(findex_t p_index)
{
	unselect(False, False);
	firstparagraph = lastparagraph = NULL;

	findex_t si = p_index, ei = p_index;
	focusedparagraph = indextoparagraph(paragraphs, si, ei);
	focusedparagraph->setselectionindex(si, si, False, False);
	focusedy = paragraphtoy(focusedparagraph);
}

// The text that is there now is taken out and the text that was there before is put back,
// and the record is turned round: the next time that is done again. Whatever is selected
// has to be left alone, for what comes in would take its place.
void OXTField::undotext(Ustruct *us)
{
	OXTScrollMessagesWait t_wait;

	DTstruct& t_text = us->ud.text;
	// (A handler of textChanged may have made the text shorter since)
	findex_t t_size = getpgsize(paragraphs) - 1;
	findex_t si = OXTMin((findex_t)t_text.index, t_size);
	findex_t ei = OXTMin(si + (findex_t)t_text.newchars, t_size);
	t_text.index = si;
	findex_t t_length = 0;
	OXTParagraph *t_taken = NULL;
	// (Without the memory for what comes in, nothing goes out)
	switch (us->type)
	{
	case UT_TYPE_TEXT:
		// MW-UNDO-FIX: Use the start and end indices that were used when the
		//   record was created.
		seltext(si, ei, False);
		if (!OXTOrTellScript(cloneselection(t_taken)) ||
			(t_text.data != NULL && !hasroomforcopyof(t_text.data)))
		{
			OXTFieldFreeParagraphs(t_taken);
			break;
		}
		settextindex(0, si, ei, kOXTEmptyString, True);

		// (There is some when it was typed over a selection)
		if (t_text.data != NULL)
		{
			t_length = getpgsize(t_text.data) - 1;
			setcaret(si);
			insertparagraph(t_text.data);
			OXTFieldFreeParagraphs(t_text.data);
			seltext(si, si + t_length, False);
		}
		t_text.data = t_taken;
		t_text.newchars = t_length;
		break;

	case UT_MOVE_TEXT:
	{
		// index is valid
		// old_index is valid after [index..index + newchars) has been deleted
		findex_t t_old_index = OXTMin((findex_t)t_text.old_index, t_size - (ei - si));
		seltext(si, ei, False);
		if (!OXTOrTellScript(cloneselection(t_taken)) ||
			(t_text.data != NULL && !hasroomforcopyof(t_text.data)))
		{
			OXTFieldFreeParagraphs(t_taken);
			break;
		}
		settextindex(0, si, ei, kOXTEmptyString, True);

		if (t_text.data != NULL)
		{
			t_length = getpgsize(t_text.data) - 1;
			seltext(t_old_index, t_old_index, True);
			insertparagraph(t_text.data);
			OXTFieldFreeParagraphs(t_text.data);
			seltext(t_old_index, t_old_index + t_length, False);
		}
		t_text.data = t_taken;
		t_text.newchars = t_length;
		t_text.old_index = si;
		t_text.index = t_old_index;
		break;
	}

	case UT_DELETE_TEXT:
		if (t_text.data != NULL && !hasroomforcopyof(t_text.data))
			break;
		us->type = UT_REPLACE_TEXT;
		setcaret(si);
		if (t_text.data != NULL)
		{
			insertparagraph(t_text.data);
			seltext(si, si + getpgsize(t_text.data) - 1, True);
		}
		else if (t_text.newline)
		{
			uint4 t_visible = flags & F_VISIBLE;
			OXTParagraph *pgptr = focusedparagraph;
			pgptr->split();
			pgptr->setselectionindex(PARAGRAPH_MAX_LEN, PARAGRAPH_MAX_LEN, False, False);
			pgptr = pgptr->next();
			pgptr->setselectionindex(0, 0, False, False);
			flags &= ~F_VISIBLE;
			do_recompute(true);
			focusedparagraph = pgptr;
			updateparagraph(True, False);
			flags |= t_visible;
			seltext(si, si + 1, True);
			state |= CS_CHANGED;
		}
		break;

	case UT_REPLACE_TEXT:
		us->type = UT_DELETE_TEXT;
		t_length = 1;
		if (t_text.data != NULL)
			t_length = getpgsize(t_text.data) - 1;
		settextindex(0, si, OXTMin(si + t_length, t_size), kOXTEmptyString, True);
		break;

	default:
		break;
	}

	// (A handler of scrollbarDrag may have closed it)
	if (stillopen())
		updateparagraph(True, True);
}

void OXTField::undo(Ustruct *us)
{
	// The field itself comes back, or goes again
	if (us->type == UT_DELETE || us->type == UT_REPLACE)
	{
		OXTControl::undo(us);
		return;
	}

	// MW-2005-02-20: Fix Bug 2537 by assuming if the field is closed then
	//   the undo record is no longer valid. In the future, we need to
	//   ensure the undo is ignored if the contents of the field has changed
	//   through some other means (not by user interaction).
	if (!opened)
		return;

	// (A handler of the messages may delete the field)
	OXTObjectKeeper t_keeper(this);
	
	// MW-2012-02-27: [[ Bug ]] Lock the screen before the undo operation so
	//   we can issue textchanged.
	OXTRedrawLockScreen();
	
	switch (us->type)
	{
	case UT_TYPE_TEXT:
	case UT_MOVE_TEXT:
	case UT_DELETE_TEXT:
	case UT_REPLACE_TEXT:
		if (!(state & CS_KFOCUSED))
			OXTControlGetHost() -> SetKeyFocus(getstack(), this);
		// (Or a handler of openField close it)
		if (stillopen())
			undotext(us);
		break;
	default:
		OXTControl::undo(us);
		break;
	}
	
	// MW-2012-02-27: [[ Bug ]]  Unlock the screen before issuing the textChanged message. 
	OXTRedrawUnlockScreen();
	
	// MW-2012-02-27: [[ Bug ]] Make sure we invoke textChanged.
	textchanged();
}

OXTControl *OXTField::clone(Boolean attach, Object_pos p, bool invisible)
{
	if (opened && fdata != NULL)
		fdata->setparagraphs(paragraphs);
	OXTField *newfield = new (nothrow) OXTField(*this);
	if (attach)
		newfield->attach(p, invisible);
	return newfield;
}

void OXTField::getwidgetthemeinfo(OXTWidgetInfo &widgetinfo)
{
	uint4 wstate = 0;
	OXTControl::getwidgetthemeinfo(widgetinfo);
	if (state & CS_HILITED)
		wstate |= WTHEME_STATE_HILITED;
	if (!(state & CS_SELECTED) && OXTU_point_in_rect(rect, mx, my))
		wstate |= WTHEME_STATE_HOVER;
	// MW-2012-10-02: [[ Bug 10287 ]] Only show the focus border if focused and
	//   showFocusBorder is true.
	if (state & CS_KFOCUSED && !(extraflags & EF_NO_FOCUS_BORDER)) //has keyboard focus
		wstate |= WTHEME_STATE_HASFOCUS;
	if (flags & F_LOCK_TEXT)
		wstate |= WTHEME_STATE_READONLY;
	widgetinfo.state |= wstate;
}

OXTParagraph *OXTField::resolveparagraphs(uint4 parid)
{
	OXTParagraph *pgptr = NULL;

	if (flags & F_SHARED_TEXT)
		parid = 0;
		
	if (opened && parid == 0)
		pgptr = paragraphs;
	else
	{
		if (parid == 0 && !(flags & F_SHARED_TEXT))
			parid = getcard()->getid();
		pgptr = getcarddata(fdata, parid, True)->getparagraphs();
	}
	
	return pgptr;
}

OXTCdata *OXTField::getdata(uint4 cardid, Boolean clone)
{
	if (fdata != NULL)
	{
		if (flags & F_SHARED_TEXT)
			cardid = 0;
		OXTCdata *fptr = fdata;
		do
		{
			if (fptr->getid() == cardid)
			{
				if (clone)
					return new OXTCdata(*fptr);
				if (cardid == 0)
					break;
				if (opened && fptr == fdata)
					paragraphs = curparagraph = NULL;
				return fptr->remove
				       (fdata);
			}
			fptr = fptr->next();
		}
		while (fptr != fdata);
	}
	OXTCdata *newptr = new (nothrow) OXTCdata(cardid);
	return newptr;
}

void OXTField::replacedata(OXTCdata *&data, uint4 newid)
{
	OXTScrollMessagesWait t_wait;

	if (data == NULL)
		return;
	if (flags & F_SHARED_TEXT)
	{
		if (data->getid() == 0)
		{
			OXTCdata *fptr = data->remove
			                (data);
			delete fptr;
			return;
		}
		newid = 0;
	}
	closetextof(newid);
	// (A handler of the card's may have gone to another one, whose text it shows then)
	OXTCdata *t_shown = fdata;
	bool t_is_shown = opened && (fdata == NULL || fdata->getid() == newid);
	if (t_is_shown)
	{
		closeparagraphs(paragraphs);
		curparagraph = focusedparagraph = NULL;
	}
	OXTCdata *foundptr = getcarddata(fdata, newid, True);
	foundptr->remove
	(fdata);
	delete foundptr;
	OXTCdata *fptr = data->remove
	                (data);
	fptr->setid(newid);
	fptr->insertto(fdata);
	if (opened && !t_is_shown)
		t_shown->totop(fdata);
	if (t_is_shown)
	{
		paragraphs = fdata->getparagraphs();
		openparagraphs();
		do_recompute(true);

		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
}

void OXTField::compactdata()
{
	if (fdata != NULL)
	{
		OXTStack *sptr = getstack();
		OXTCdata *fptr = fdata;
		Boolean check;
		OXTObject *tparent = this;
		while (tparent->getparent()->gettype() == CT_GROUP)
			tparent = tparent->getparent();
		uint4 tid = tparent->getid();
		do
		{
			check = False;
			OXTCdata *nfptr = fptr->next();
			uint4 cid = fptr->getid();
			if (cid != 0 && (flags & F_SHARED_TEXT || !sptr->checkid(cid, tid)))
			{
				fptr->remove(fdata);
				delete fptr;
				if (fdata == NULL)
					break;
				check = True;
			}
			fptr = nfptr;
		}
		while (check || fptr != fdata);
	}
}

void OXTField::resetfontindex(OXTStack *oldstack)
{
	OXTScrollMessagesWait t_wait;

	if (fdata != NULL)
	{
		// OXT-Beyond: (the first one is for the card that was shown last. When the
		//   text was made shared later, and the field not shown since, that is not
		//   the shared one, and the copy was empty)
		if (flags & F_SHARED_TEXT)
		{
			OXTCdata *t_shared = getcarddata(fdata, 0, False);
			if (t_shared != NULL)
				t_shared->totop(fdata);
		}

		OXTCdata *fptr = fdata;
		OXTCdata *tptr = fptr->remove(fptr);
		
		OXTParagraph *pgptr = tptr->getparagraphs();
		OXTParagraph *tpgptr = pgptr;
		do
		{
			tpgptr->setparent(this);
			tpgptr = tpgptr->next();
		}
		while (tpgptr != pgptr);
		
		if (!(flags & F_SHARED_TEXT))
			tptr->setid(getcard()->getid());

		fdata = tptr;
		while (fptr != NULL)
		{
			tptr = fptr->remove(fptr);
			delete tptr;
		}
	}
	OXTControl::resetfontindex(oldstack);
	if (opened)
	{
		resetparagraphs();
		do_recompute(true);
	}
}

Exec_stat OXTField::hscroll(int4 offset, Boolean doredraw)
{
	int4 oldx = textx;
	textx = OXTU_wrapped_sum(textx, offset);
	OXTRectangle drect = getfrect();
	if (!borderwidth)
	{
		drect.width--;
		drect.height--;
	}
	else
		if (borderwidth > 1 && !(flags & F_SHOW_BORDER))
		{
			drect.x -= DEFAULT_BORDER;
			drect.width +=  flags & F_VSCROLLBAR ? DEFAULT_BORDER
			                : DEFAULT_BORDER * 2;
			drect.y -= DEFAULT_BORDER;
			drect.height += flags & F_HSCROLLBAR ? DEFAULT_BORDER
			                : DEFAULT_BORDER * 2;
		}
	// OXT-Beyond: what the scroll redraws, as in vscroll: all of drect but
	//   for a field with no border the point drect takes off its bottom and
	//   right, which the field draws its text in too.
	OXTRectangle t_redraw = drect;
	if (!borderwidth)
	{
		t_redraw.width++;
		t_redraw.height++;
	}
	uint4 twidth = gettextwidth() + leftmargin + rightmargin - DEFAULT_BORDER * 2;
	if (textx < 0 || twidth < (uint4)drect.width)
		textx = 0;
	else
		if ((uint4)textx > twidth - drect.width)
			textx = twidth - drect.width;
	offset = textx - oldx;
	if (offset == 0)
		return ES_NORMAL;

	// MW-2006-03-21: Bug 3344/3377 - Fix the focus border lingering
	if (cursorfield == this)
		replacecursor(False, False);

	if (opened && doredraw)
	{
		// MW-2011-08-18: [[ Layers ]] Redraw the content area.
		// OXT-Beyond: a hidden border and the scrollbars can leave a strip
		// outside getfrect() stale (macOS overlay scrollbars, and one row on
		// Windows), particularly in the Script Editor. Redraw the whole rect.
		layer_redrawrect(rect);
	}

	signallisteners(P_HSCROLL);
	
	return OXTScrollMessagesScrolled(this, textx);
}

Exec_stat OXTField::vscroll(int4 offset, Boolean doredraw)
{
	int4 oldy = texty;
	texty = OXTU_wrapped_sum(texty, offset);
	OXTRectangle drect = getfrect();
	if (!borderwidth)
	{
		drect.width--;
		drect.height--;
	}
	else
		if (borderwidth > 1 && !(flags & F_SHOW_BORDER))
		{
			drect.x -= DEFAULT_BORDER;
			drect.width += flags & F_VSCROLLBAR ? DEFAULT_BORDER : DEFAULT_BORDER * 2;
			drect.y -= DEFAULT_BORDER;
			drect.height += flags & F_HSCROLLBAR ? DEFAULT_BORDER : DEFAULT_BORDER * 2;
			if (state & CS_KFOCUSED && !(extraflags & EF_NO_FOCUS_BORDER)
			    && IsMacEmulatedLF())
				drect = OXTU_reduce_rect(drect, 1);
		}
	//to-do change for drawing xp text fields
	if (IsMacLFAM() && borderwidth == DEFAULT_BORDER)
	{
		drect.y++;
		drect.height--;
	}
	// OXT-Beyond: what the scroll redraws. drect, which sets how far the
	//   field can scroll, leaves out a row of points the field draws its
	//   text in: the bottom one (and the right column) of a field with no
	//   border, and the top one in the Mac's own look. A scroll did not
	//   redraw that row, so it went on showing the piece of a line it was
	//   last drawn with: pieces of the lines scrolled past along the bottom
	//   of a field with no border, and on macOS along the top of a field
	//   (rc.6.5). The whole of the text's rect is redrawn; drect
	//   still sets how far the field scrolls.
	OXTRectangle t_redraw = drect;
	if (!borderwidth)
	{
		t_redraw.width++;
		t_redraw.height++;
	}
	if (IsMacLFAM() && borderwidth == DEFAULT_BORDER)
	{
		t_redraw.y--;
		t_redraw.height++;
	}
	uint4 theight = textheight + topmargin + bottommargin - TEXT_Y_OFFSET * 2;
	if (texty < 0 || theight < (uint4)drect.height)
		texty = 0;
	else
		if ((uint4)texty > theight - drect.height)
			texty = theight - drect.height;
	offset = texty - oldy;
	if (offset == 0)
		return ES_NORMAL;
	focusedy -= offset;
	cury -= offset;
	firsty -= offset;
	
	// MW-2006-03-21: Bug 3344/3377 - Fix the focus border lingering
	if (cursorfield == this)
		replacecursor(False, False);

	if (opened && doredraw)
	{
		// MW-2011-08-18: [[ Layers ]] Redraw the content area.
		// OXT-Beyond: a hidden border and the scrollbars can leave a strip
		// outside getfrect() stale (macOS overlay scrollbars, and one row on
		// Windows), particularly in the Script Editor. Redraw the whole rect.
		layer_redrawrect(rect);
	}
	
	signallisteners(P_VSCROLL);
	
	return OXTScrollMessagesScrolled(this, texty);
}

void OXTField::readscrollbars()
{
	// OXT-Beyond: a handler of scrollbarDrag can delete the field
	OXTObjectKeeper t_keeper(this);

	OXTScrollMessagesWait t_wait;

	real8 pos;
	removecursor();
	if (flags & F_HSCROLLBAR || getstate(CS_FOREIGN_HSCROLLBAR))
	{
		hscrollbar->getthumb(pos);
		hscroll(OXTU_wrapped_difference(OXTRealToInteger<int4>(pos), textx), True);
	}
	if (flags & F_VSCROLLBAR || getstate(CS_FOREIGN_VSCROLLBAR))
	{
		vscrollbar->getthumb(pos);
		vscroll(OXTU_wrapped_difference(OXTRealToInteger<int4>(pos), texty), True);
	}
	replacecursor(False, True);
}

void OXTField::resetscrollbars(Boolean move)
{
	OXTScrollMessagesWait t_wait;

	if (!(flags & F_SCROLLBAR) && !getstate(CS_FOREIGN_SCROLLBAR))
		return;
	real8 pos, size;
	real8 linc = 0.0;
	OXTRectangle textrect = getfrect();

	uint2 fheight;
	fheight = gettextheight();

	if (flags & F_HSCROLLBAR || getstate(CS_FOREIGN_HSCROLLBAR))
	{
		hscroll(0, True);
		
		// MW-2008-06-12: This can result in a negative thumbsize - this is
		// probably not good, so we clamp.
		real8 tw = OXTU_fmax(0.0, gettextwidth() + leftmargin + rightmargin - DEFAULT_BORDER * 4);
		if (tw < textrect.width)
		{
			pos = 0.0;
			size = tw;
		}
		else
		{
			pos = textx;
			size = textrect.width;
			linc = fheight;
		}
		if (move)
			hscrollbar->movethumb(pos);
		else
			hscrollbar->setthumb(pos, size, linc, tw);

		if (getstate(CS_FOREIGN_HSCROLLBAR))
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole scrollbar.
			hscrollbar -> layer_redrawall();
		}
	}
	if (flags & F_VSCROLLBAR || getstate(CS_FOREIGN_VSCROLLBAR))
	{
		vscroll(0, True);
		
		// MW-2008-06-12: This can result in a negative thumbsize - this is
		// probably not good, so we clamp.
		real8 th = OXTU_fmax(0.0, textheight + topmargin + bottommargin - TEXT_Y_OFFSET * 2);
		if (th <= textrect.height)
		{
			pos = 0.0;
			size = th;
		}
		else
		{
			pos = texty;
			size = textrect.height;
			linc = fheight;
		}
		if (move)
			vscrollbar->movethumb(pos);
		else
			vscrollbar->setthumb(pos, size, linc, th);

		if (getstate(CS_FOREIGN_VSCROLLBAR))
		{
			// MW-2011-08-18: [[ Layers ]] Invalidate the whole scrollbar.
			vscrollbar -> layer_redrawall();
		}
	}
}

// MW-2011-02-28: [[ Bug 9395 ]] Make sure scrollbars don't get large widths instead of 0.
void OXTField::setsbrects()
{
	uint2 t_old_scrollbarwidth;
	t_old_scrollbarwidth = scrollbarwidth;

	OXTScrollMessagesWait t_wait;

	OXTAssert((flags & F_HSCROLLBAR) == 0 || hscrollbar != NULL);
	OXTAssert((flags & F_VSCROLLBAR) == 0 || vscrollbar != NULL);

	// OXT-Beyond: with GTK's own look both scrollbars have GTK's width, and it is
	//   found before one of them gets its place. A field that got its second one
	//   kept the first at the width that other looks have, until it was resized.
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK
	        && (scrollbarwidth == DEFAULT_SB_WIDTH || scrollbarwidth == MAC_SB_WIDTH))
	{
		uint2 t_height, t_width;
		t_height = flags & F_HSCROLLBAR ? hscrollbar->getrect().height : 0;
		t_width = flags & F_VSCROLLBAR ? vscrollbar->getrect().width : 0;
		if (t_height == DEFAULT_SB_WIDTH || t_height == MAC_SB_WIDTH
		        || t_width == DEFAULT_SB_WIDTH || t_width == MAC_SB_WIDTH)
			scrollbarwidth = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TRACKSIZE);
	}

	if (flags & F_HSCROLLBAR)
	{
		hscrollbar->setborderwidth(OXTThemeGetLook() == LF_WIN95 ? 0 : DEFAULT_BORDER);
		if ((scrollbarwidth == DEFAULT_SB_WIDTH || scrollbarwidth == MAC_SB_WIDTH)
		        && (hscrollbar->getrect().height == DEFAULT_SB_WIDTH
		            || hscrollbar->getrect().height == MAC_SB_WIDTH))
		{
			if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK)
				scrollbarwidth = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TRACKSIZE);
			else
				scrollbarwidth = hscrollbar->getrect().height;
		}
		OXTRectangle trect = OXTU_reduce_rect(rect, borderwidth ? borderwidth - 1 : 0);
		trect.y += trect.height - scrollbarwidth;
		trect.height = scrollbarwidth;
		if (flags & F_SHADOW)
		{
			if (shadowoffset > 0)
				trect.y -= shadowoffset;
			else
				trect.x += shadowoffset;
			trect.width = OXTU_max(trect . width - shadowoffset, 0);
		}
		if (flags & F_VSCROLLBAR)
			trect.width = OXTU_max(trect . width - (scrollbarwidth - 1), 0);
		hscrollbar->setrect(trect);
	}
	if (flags & F_VSCROLLBAR)
	{
		vscrollbar->setborderwidth(OXTThemeGetLook() == LF_WIN95 ? 0 : DEFAULT_BORDER);
		if ((scrollbarwidth == DEFAULT_SB_WIDTH || scrollbarwidth == MAC_SB_WIDTH)
		        && (vscrollbar->getrect().width == DEFAULT_SB_WIDTH
		            || vscrollbar->getrect().width == MAC_SB_WIDTH))
		{
			if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK)
				scrollbarwidth = OXTThemeGetCurrent()->getmetric(WTHEME_METRIC_TRACKSIZE);
			else
				scrollbarwidth = vscrollbar->getrect().width;
		}
		OXTRectangle trect = OXTU_reduce_rect(rect, borderwidth ? borderwidth - 1 : 0);
		trect.x += trect.width - scrollbarwidth;
		trect.width = scrollbarwidth;
		if (flags & F_SHADOW)
		{
			if (shadowoffset > 0)
				trect.x -= shadowoffset;
			else
				trect.y += shadowoffset;
			trect.height = OXTU_max(trect . height - shadowoffset, 0);
		}
		if (flags & F_HSCROLLBAR)
			trect.height = OXTU_max(trect . height - (scrollbarwidth - 1), 0);
		vscrollbar->setrect(trect);
	}
	resetscrollbars(False);

	// OXT-Beyond: a field that is only moved is not drawn again in a stack with
	//   acceleratedRendering, but here its scrollbars can get another width then.
	if (opened && scrollbarwidth != t_old_scrollbarwidth)
		layer_redrawall();
}

// MW-2012-02-14: [[ FontRefs ]] Update the field's fontref and all its blocks
//   based on having the given parent fontref.
bool OXTField::recomputefonts(OXTFontRef p_parent_font, bool p_force)
{
	// First update our font ref (if opened etc.), doing nothing further if it
	// hasn't changed.
	if (!OXTObject::recomputefonts(p_parent_font, p_force))
		return false;

	// Now loop through all paragraphs, keeping track if anything changed so
	// we know whether to call recompute or not (the field's font has no effect
	// if all paragraphs have their own).
	bool t_changed;
	t_changed = false;
	if (paragraphs != nil)
	{
		OXTParagraph *t_paragraph;
		t_paragraph = paragraphs;
		do
		{
			if (t_paragraph -> recomputefonts(m_font))
				t_changed = true;
			t_paragraph = t_paragraph -> next();
		}
		while(t_paragraph != paragraphs);
	}

	return t_changed;
}


// The chars that some code units of a paragraph are, and the code units that some
// chars are. Without the memory to find out each unit counts as one.
static OXTRange chars_of_units(OXTParagraph *p_paragraph, OXTRange p_units)
{
	OXTRange t_chars;
	if (OXTStringUnmapIndices(p_paragraph->GetInternalStringRef(), kOXTCharChunkTypeGrapheme, p_units, t_chars))
		return t_chars;
	OXTNoMemoryTellScript();
	return p_units;
}

static OXTRange units_of_chars(OXTParagraph *p_paragraph, OXTRange p_chars)
{
	OXTRange t_units;
	if (OXTStringMapIndices(p_paragraph->GetInternalStringRef(), kOXTCharChunkTypeGrapheme, p_chars, t_units))
		return t_units;
	OXTNoMemoryTellScript();
	return p_chars;
}

// MW-2012-02-23: [[ FieldChars ]] Count the number of characters between si and
//   ei in the paragraphs corresponding to part_id.
findex_t OXTField::countchars(uint32_t p_part_id, findex_t si, findex_t ei)
{
	// Get the first paragraph for this instance of the field
    OXTParagraph *t_pg, *t_first_pg;
    bool t_stop;
    t_first_pg = t_pg = resolveparagraphs(p_part_id);
    t_stop = false;

    
    // Loop through the paragraphs until we've gone si code units in
    while (t_pg->gettextlength() < si && !t_stop)
    {
        // Move on to the next paragraph
        si -= t_pg->gettextlengthcr();
        ei -= t_pg->gettextlengthcr();
        t_pg = t_pg->next();
        t_stop = t_pg == t_first_pg;
    }

    // Loop until we reach the end index, counting chars as we go
    findex_t t_count;
    t_count = 0;
    while (t_pg->gettextlength() < ei && !t_stop)
    {
        // Count the number of chars in this paragraph. The only paragraph
        // with a non-zero si valus is the first paragraph.
        OXTRange t_cu_range, t_char_range;
        t_cu_range = OXTRangeMakeMinMax(si, t_pg->gettextlength());
        // SN-2014-09-11: [[ Bug 13361 ]] We need to remove the codeunits we skipped in the paragraph before counting.
        ei -= si;
        si = 0;
        t_char_range = chars_of_units(t_pg, t_cu_range);
        ++t_cu_range.length; // implicit paragraph break
        // SN-2014-05-20 [[ Bug 12432 ]] Add the paragraph break to the number of chars
        ++t_char_range.length; // implicit paragraph break

        t_count += t_char_range.length;
        
        // Move on to the next paragraph
        ei -= t_cu_range.length;
        t_pg = t_pg->next();
        t_stop = t_pg == t_first_pg;
    }
    
    // Count the number of chars in the final paragraph
    if (!t_stop)
    {
        OXTRange t_char_range, t_cu_range;
        t_cu_range = OXTRangeMakeMinMax(si, ei);
        t_char_range = chars_of_units(t_pg, t_cu_range);
        t_count += t_char_range.length;
    }
    
    // Return the number of chars that we encountered
    return t_count;
}

// MW-2012-02-23: [[ FieldChars ]] Adjust field indices (si, ei) to cover the start chars
//   in, ending count chars later.
// SN-2014-04-04: [[ CombiningChars ]] x_si and x_ei are codepoint indices, p_start and p_count are char indices
// We need to take this in consideration in the whole process
void OXTField::resolvechars(uint32_t p_part_id, findex_t& x_si, findex_t& x_ei, findex_t p_start, findex_t p_count)
{
    // Get the first paragraph for this instance of the field
    OXTParagraph *t_pg, *t_top_para;
    t_top_para = t_pg = resolveparagraphs(p_part_id);
    
    // Loop through the paragraphs until we've gone x_si code units in
    findex_t t_index = 0;
    while ((t_index + t_pg->gettextlengthcr()) < x_si)
    {
        t_index += t_pg->gettextlengthcr();
        t_pg = t_pg->next();
    }
    
    // We now need to calculate how many chars into the paragraph we are
    OXTRange t_char_range, t_cu_range;
    t_cu_range = OXTRangeMake(0, x_si - t_index);
    t_char_range = units_of_chars(t_pg, t_cu_range);

    // Because we measure chars from the beginning of the paragraph,
    // increase the number of chars we want to skip to account for this.
    p_start += t_char_range.length;
    
    // Loop until we get to the starting paragraph (or reach the end of the field)
    findex_t t_pg_char_length = t_pg -> gettextlengthcr(true);
    while (t_pg_char_length <= p_start)
    {
        // Move to the next paragraph
        p_start -= t_pg_char_length;
        x_si += t_pg -> gettextlengthcr();
        t_pg = t_pg->next();

        // Count the number of chars in the next paragraph
        t_pg_char_length = t_pg -> gettextlengthcr(true);
        
        // If we've reached end of the last paragraph, end the loop
        if (t_pg == t_top_para)
        {
            if (p_start > t_pg_char_length)
            {
                // The start index is at or beyond the end of the field. Clamp it
                p_start = t_pg_char_length;
                break;
            }
        }
    }
    
    // We know the char offset into the paragraph and need to convert
    // this back into a code unit offset.
    t_char_range = OXTRangeMake(0, p_start);
    t_cu_range = units_of_chars(t_pg, t_char_range);
    x_si  += t_cu_range . length;
    x_ei = x_si - t_cu_range.length;
    

    // Now we need to do it again but measuring ahead p_count chars. Again,
    // start at the beginning of the current paragraph.
    p_count += p_start;


    // Loop until we get to the final paragraph
    // Note that t_pg_length already contains the measurement for the current pg
    while (t_pg_char_length <= p_count)
    {
        // Move to the next paragraph
        p_count -= t_pg_char_length;
        x_ei += t_pg -> gettextlengthcr();
        t_pg = t_pg->next();
        
        // Have we reached the first paragraph of the field again?
        if (t_pg == t_top_para)
        {
            // End index was too large. Clamp it and stop looping.
            p_count = 0;
            break;
        }
        
        // Count the number of chars in the next paragraph
        t_pg_char_length = t_pg -> gettextlengthcr(true);
    }
    
    // We know the char offset into the paragraph and need to convert this
    // back into a code unit offset.
    t_char_range = OXTRangeMake(0, p_count);
    t_cu_range = units_of_chars(t_pg, t_char_range);
    x_ei += t_cu_range.length;
}

// MW-2012-02-23: [[ FieldChars ]] Convert field indices (si, ei) back to char indices.
void OXTField::unresolvechars(uint32_t p_part_id, findex_t& x_si, findex_t& x_ei)
{
	// Count the number of chars from the beginning of the field to the
    // starting index, giving us x_si
    uindex_t t_si = countchars(p_part_id, 0, x_si);
    
    // Count the number of chars from x_si to x_ei
    uindex_t t_count = countchars(p_part_id, x_si, x_ei);
    
    x_si = t_si;
    x_ei = t_count + t_si;
}

///////////////////////////////////////////////////////////////////////////////

void OXTField::unlink(OXTControl *p_control)
{
	if (hscrollbar == (OXTScrollbar *)p_control)
	{
		setstate(False, CS_FOREIGN_HSCROLLBAR);
		hscrollbar = NULL;
	}

	if (vscrollbar == (OXTScrollbar *)p_control)
	{
		setstate(False, CS_FOREIGN_VSCROLLBAR);
		vscrollbar = NULL;
	}
}

///////////////////////////////////////////////////////////////////////////////

bool OXTField::imagechanged(OXTImage *p_image, bool p_deleting)
{
	OXTScrollMessagesWait t_wait;

	bool t_used = false;
	OXTParagraph *t_para = paragraphs;

	if (t_para != NULL)
	{
		do
		{
			t_used = t_para->imagechanged(p_image, p_deleting) || t_used;
			t_para = t_para->next();
		}
		while (t_para != paragraphs);
		
		if (t_used)
		{
			do_recompute(true);
			layer_redrawall();
		}
	}

	return t_used;
}

///////////////////////////////////////////////////////////////////////////////

bool OXTField::IsCursorMovementVisual()
{
    if (cursor_movement == kOXTFieldCursorMovementLogical)
        return false;
    else if (cursor_movement == kOXTFieldCursorMovementVisual)
        return true;
    else
    {
#ifdef _WIN32
        return false;
#else
        return true;
#endif
    }
}

////////////////////////////////////////////////////////////////////////////////

OXTPlatformControlType OXTField::getcontroltype()
{
    OXTPlatformControlType t_type;
    t_type = OXTObject::getcontroltype();
    
    if (t_type != kOXTPlatformControlTypeGeneric)
        return t_type;
    else
        t_type = kOXTPlatformControlTypeInputField;
    
    if (flags & F_LIST_BEHAVIOR)
        t_type = kOXTPlatformControlTypeList;
    else if ((flags & F_LOCK_TEXT) && !(flags & F_OPAQUE))
        t_type = kOXTPlatformControlTypeLabel;
    
    return t_type;
}

OXTPlatformControlPart OXTField::getcontrolsubpart()
{
    return kOXTPlatformControlPartNone;
}

OXTPlatformControlState OXTField::getcontrolstate()
{
    int t_state;
    t_state = OXTControl::getcontrolstate();
    
    return OXTPlatformControlState(t_state);
}

// Only unadorned fields are opaque
bool OXTField::layer_computeopaque(void)
{
	return getflag(F_OPAQUE) && OXTField::layer_computeunadorned();
}

// A field is unadorned if it has no shadow, no scrollbars, no border and no focus border.
bool OXTField::layer_computeunadorned(void)
{
	return !getflag(F_HSCROLLBAR | F_VSCROLLBAR | F_SHOW_BORDER | F_SHADOW) && (extraflags & EF_NO_FOCUS_BORDER) != 0;
}
