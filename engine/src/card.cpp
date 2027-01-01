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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"


#include "util.h"
#include "stack.h"
#include "card.h"
#include "card-host.h"
#include "control-host.h"
#include "cdata.h"
#include "objptr.h"
#include "sellst.h"
#include "undolst.h"
#include "group.h"
#include "button.h"
#include "graphic.h"
#include "scrolbar.h"
#include "player.h"
#include "image.h"
#include "field.h"
#include "vclip.h"
#include "hndlrlst.h"
#include "handler.h"
#include "oxterror.h"
#include "field.h"
#include "scrolbar.h"
#include "graphic.h"
#include "player.h"
#include "eps.h"
#include "magnify.h"
#include "aclip.h"
#include "cpalette.h"
#include "vclip.h"
#include "redraw.h"
#include "scrollmessages.h"
#include "widget.h"
#include "graphics_util.h"
#include "controldrag.h"

#include "scriptflow.h"
#include "globals.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "inputstate.h"
#include "templateobjects.h"
#include "dragdrop.h"
#include "interface-settings.h"
#include "oxttheme.h"
#include "context.h"

#include "exec.h"
#include "uncaughterror.h"


OXTRectangle OXTCard::selrect;
int2 OXTCard::startx;
int2 OXTCard::starty;
OXTObjptr *OXTCard::removedcontrol;

////////////////////////////////////////////////////////////////////////////////

// The rest of the engine, as cards and what is on them know it (card-host.h)
static OXTCardHost *s_card_host = nil;

void OXTCardSetHost(OXTCardHost *p_host)
{
	s_card_host = p_host;
}

OXTCardHost *OXTCardGetHost(void)
{
	return s_card_host;
}

////////////////////////////////////////////////////////////////////////////////

OXTCard::OXTCard()
{
	objptrs = NULL;
	flags &= ~F_SHOW_BORDER;
	savedata = NULL;
	mfocused = kfocused = oldkfocused = NULL;
	defbutton = odefbutton = NULL;
	m_places_deleted = 0;

	// MW-2011-09-23: [[ TileCache ]] Make sure the card layer ids are zero.
	m_bg_layer_id = 0;
	m_fg_layer_id = 0;

	// MM-2012-11-05: [[ Object selection started/ended message ]]
	m_selecting_objects = false;
	m_is_losing_focus = false;
}

OXTCard::OXTCard(const OXTCard &cref) : OXTObject(cref)
{
	objptrs = NULL;
	if (cref.objptrs != NULL)
	{
		OXTObjptr *tptr = cref.objptrs;
		do
		{
			OXTObjptr *newoptr = new (nothrow) OXTObjptr;
			newoptr->setparent(this);
			newoptr->setid(tptr->getid());
			newoptr->appendto(objptrs);
			tptr = (OXTObjptr *)tptr->next();
		}
		while (tptr != cref.objptrs);
	}
	savedata = NULL;
	mfocused = kfocused = oldkfocused = NULL;
	defbutton = odefbutton = NULL;
	m_places_deleted = 0;

	// MW-2011-09-23: [[ TileCache ]] Make sure the card layer ids are zero.
	m_bg_layer_id = 0;
	m_fg_layer_id = 0;
	
	// MM-2012-11-05: [[ Object selection started/ended message ]]
	m_selecting_objects = false;
	m_is_losing_focus = false;
}

OXTCard::~OXTCard()
{
	while (opened)
		close();
	while (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs->remove(objptrs);
		delete optr;
	}
	while (savedata != NULL)
	{
		OXTDLlist *optr = savedata->remove(savedata);
		delete optr;
	}
}

Chunk_term OXTCard::gettype() const
{
	return CT_CARD;
}

const char *OXTCard::gettypestring()
{
	return OXTcardstring;
}

bool OXTCard::visit(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
	// If the card doesn't match the part number, we do nothing.
	if (p_part != 0 && getid() != p_part)
		return true;

	return OXTObject::visit(p_options, p_part, p_visitor);
}

bool OXTCard::visit_self(OXTObjectVisitor *p_visitor)
{
	return p_visitor -> OnCard(this);
}

bool OXTCard::visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor *p_visitor)
{
	bool t_continue;
	t_continue = true;

	if (t_continue && objptrs != NULL)
	{
		OXTObjptr *t_objptr;
		t_objptr = objptrs;
		do
		{
			t_continue = t_objptr -> visit(p_options, p_part, p_visitor);
			t_objptr = t_objptr -> next();
		}
		while(t_continue && t_objptr != objptrs);
	}

	return t_continue;
}

void OXTCard::open()
{
	OXTScrollMessagesWait t_wait;

	clean();
	OXTObject::open();
	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
			OXTControl *control = tptr->getref();
			control->setparent(this);
			control->open();
			
			// MW-2013-03-21: [[ Bug ]] If we are opening a shared group for
			//   the second time it means we are switching between cards sharing
			//   it. Therefore, we make sure we recompute fonts and recompute it
			//   (This ensures correct inherited fonts and such are used).
			if (control -> gettype() == CT_GROUP &&
				static_cast<OXTGroup *>(control) -> isshared() &&
				control -> getopened() > 1)
				if (control -> recomputefonts(m_font))
					control -> recompute();
			
			tptr = tptr->next();
		}
		while (tptr != objptrs);
	}
	odefbutton = defbutton;
	mgrabbed = False;
	mfocused = kfocused = oldkfocused = NULL;
}

void OXTCard::close()
{
	if (!opened)
		return;
	if (!m_is_losing_focus && getstack()->getmode() <= WM_SHEET)
	{
		// A handler of what this sends may go to another card, or delete the card or
		// the stack, all of which close the card. That sends no more of these
		OXTObjectKeeper t_keeper(this);
		m_is_losing_focus = true;
		kunfocus();
		m_is_losing_focus = false;
		if (!opened)
			return;
	}
	OXTSelectedObjectsClosing t_closing;
	OXTObject::close();
	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
			tptr->getref()->close();
			tptr = tptr->next();
		}
		while (tptr != objptrs);
		clear();
	}
	defbutton = odefbutton = NULL;
	OXTCardGetHost()->ForgetCard(this);
}

void OXTCard::kfocus()
{
	// (A handler of what this sends may delete the card)
	OXTObjectKeeper t_keeper(this);
	if (oldkfocused != NULL && kfocused == NULL)
	{
		kfocused = oldkfocused;
        // MW-2014-08-12: [[ Bug 13167 ]] Sync the view focus before the engine state
        //   (otherwise the engine state can change due to script).
        OXTscreen -> controlgainedfocus(getstack(), kfocused -> getid());
		// Mark card as focused
		setstate(true, CS_KFOCUSED);
		kfocused->getref()->kfocus();
	}
	if (kfocused == NULL)
		kfocusnext(True);
}

bool OXTCard::losefocus(void)
{
	oldkfocused = kfocused;
	kfocused = NULL;
	if (oldkfocused == NULL)
		return true;

	OXTField *t_active = OXTField::getactive();
	if (t_active != nil && oldkfocused->getref() == t_active
	        && !t_active->getflag(F_LIST_BEHAVIOR))
		t_active->unselect(False, True);
	// MW-2014-08-12: [[ Bug 13167 ]] Sync the view focus before the engine state
	//   (otherwise the engine state can change due to script).
	OXTscreen -> controllostfocus(getstack(), oldkfocused -> getid());
	// Mark card as unfocused
	setstate(false, CS_KFOCUSED);
	oldkfocused->getref()->kunfocus();
	return oldkfocused != NULL;
}

bool OXTCard::findfocus(OXTObjptr *p_place, bool p_forward, Boolean p_from_end, Boolean& r_done)
{
	uindex_t t_places = 0;
	OXTObjptr *t_counted = objptrs;
	do
	{
		t_places++;
		t_counted = t_counted->next();
	}
	while (t_counted != objptrs);

	OXTObjptr *t_place = p_place;
	while (t_places-- > 0)
	{
		// (Only a group that has the keyboard sends something for this question)
		OXTControlHandle t_control(t_place->getref());
		OXTControlHandle t_after((p_forward ? t_place->next() : t_place->prev())->getref());
		uint32_t t_places_deleted = m_places_deleted;
		bool t_takes = p_forward ? t_control->kfocusnext(p_from_end) : t_control->kfocusprev(p_from_end);
		if (isdeleted())
			return false;
		if (m_places_deleted != t_places_deleted)
			t_place = t_control.IsValid() ? getobjptrforcontrol(t_control) : NULL;

		if (t_takes && t_place != NULL)
		{
			OXTControlHandle t_target(OXTGroup::getfocustarget(t_control));
			if (kfocused != t_place)
			{
				if (!losefocus())
					return false;

				// A handler of what this sends may have deleted the next control or the
				// card, or have moved the control to another layer
				t_place = t_control.IsValid() ? getobjptrforcontrol(t_control) : NULL;
				if (kfocused == NULL)
					kfocused = t_place;
			}
			if (kfocused != NULL)
			{
				// MW-2014-07-29: [[ Bug 13001 ]] Sync the view focus before the engine state
				//   (otherwise the engine state can change due to script).
				OXTscreen -> controlgainedfocus(getstack(), kfocused -> getid());
				// Mark card as focused
				setstate(true, CS_KFOCUSED);
				kfocused->getref()->kfocus();
				r_done = True;
				return true;
			}

			// (Or have ungrouped it)
			if (t_target.IsValid() && followfocus(t_target))
			{
				r_done = True;
				return true;
			}
		}
		else if (t_takes && t_control.IsValid())
		{
			// (The group had given it already, before a handler ungrouped it)
			r_done = True;
			return true;
		}

		if (t_place != NULL)
			t_place = p_forward ? t_place->next() : t_place->prev();
		else
		{
			// (The next one has its turn when it is gone)
			t_place = t_after.IsValid() ? getobjptrforcontrol(t_after) : NULL;
			if (t_place == NULL)
				return false;
		}
	}
	return true;
}

bool OXTCard::followfocus(OXTControl *p_control)
{
	if (opened && kfocused == NULL)
		kfocusset(p_control);
	return kfocused != NULL;
}

Boolean OXTCard::kfocusnext(Boolean top)
{
	if (!opened)
		return False;
	if (objptrs == NULL)
	{
		kfocused = oldkfocused = NULL;
		return False;
	}
	OXTObjptr *startptr;
	if (kfocused == NULL || top)
		startptr = objptrs;
	else
		startptr = kfocused;
	Boolean done = False;
	defbutton = NULL;
	// (A handler of what these send may delete the card)
	OXTObjectKeeper t_keeper(this);
	if (!findfocus(startptr, true, top, done))
		return False;
	if (!done && kfocused != NULL)
		done = kfocused->getref()->kfocusnext(True);
	if (done && odefbutton != NULL && defbutton != odefbutton)
		odefbutton->setdefault(defbutton == NULL);
	if (!done)
		message(OXTM_focus_in);
	return True;
}

Boolean OXTCard::kfocusprev(Boolean bottom)
{
	if (!opened)
		return False;
	if (objptrs == NULL)
	{
		kfocused = oldkfocused = NULL;
		return False;
	}
	OXTObjptr *startptr;
	if (kfocused == NULL || bottom)
		startptr = objptrs->prev();
	else
		startptr = kfocused;
	Boolean done = False;
	defbutton = NULL;
	// (A handler of what these send may delete the card)
	OXTObjectKeeper t_keeper(this);
	if (!findfocus(startptr, false, bottom, done))
		return False;
	if (!done && kfocused != NULL)
		done = kfocused->getref()->kfocusprev(True);
	if (done && odefbutton != NULL && defbutton != odefbutton)
		odefbutton->setdefault(defbutton == NULL);
	return True;
}

void OXTCard::kunfocus()
{
	if (kfocused != NULL)
	{
		oldkfocused = kfocused;
		kfocused = NULL;
        // MW-2014-08-12: [[ Bug 13167 ]] Sync the view focus before the engine state
        //   (otherwise the engine state can change due to script).
        OXTscreen -> controllostfocus(getstack(), oldkfocused -> getid());
		// Mark card as unfocused
		setstate(false, CS_KFOCUSED);
		oldkfocused->getref()->kunfocus();
	}
	else
	{
		message(OXTM_focus_out);
		oldkfocused = NULL;
	}
}

Boolean OXTCard::kdown(OXTStringRef p_string, KeySym key)
{
	OXTCardGetHost()->CloseToolTip();
	if (kfocused != NULL && getstack()->gettool(this) == T_BROWSE)
		return OXTKeptControl(kfocused->getref())->kdown(p_string, key);
	if (OXTObject::kdown(p_string, key))
		return True;
	return False;
}

Boolean OXTCard::kup(OXTStringRef p_string, KeySym key)
{
	if (kfocused != NULL && getstack()->gettool(this) == T_BROWSE)
		return OXTKeptControl(kfocused->getref())->kup(p_string, key);
	return OXTObject::kup(p_string, key);
}

void OXTCard::mdrag(void)
{
	if (!mgrabbed)
		return;

	if (getstack() -> gettool(this) != T_BROWSE)
		return;

	if (mfocused != NULL)
	{
		OXTKeptControl(mfocused -> getref()) -> mdrag();
	}
	else
	{
		message(OXTM_drag_start);
		OXTDragDropSetCandidate(this);
	}
}

// Tells the controls where the pointer is, from the top one down, until one of them has it.
// (The caller keeps the card.) A handler of what this sends can change all of it: it may delete
// the control, move it, put it into a group, leave the card or delete it. So after each control
// its place is looked for again when a place has gone.
bool OXTCard::mfocus_control(int2 x, int2 y, bool p_check_selected)
{
    if (objptrs == nil)
        return false;
    
    OXTObjptr *tptr = objptrs->prev();
    
    // One that had the pointer was gone when it had been told
    bool t_is_gone = false;
    
    bool t_from_top;
    do
    {
        OXTControlHandle t_control = tptr -> getref() -> GetHandle();
        uint32_t t_places_deleted = m_places_deleted;
        
        t_from_top = false;
        
        // Check if any group's child is selected and focused
        if (p_check_selected && tptr -> getrefasgroup() != nil)
        {
            if (tptr -> getrefasgroup() -> mfocus_control(x, y, true))
            {
                if (!isdeleted())
                    mfocused = t_control . IsValid() ? getobjptrforcontrol(t_control) : nil;
                return true;
            }
        }
        
        bool t_focused;
        if (p_check_selected)
        {
            // On the first pass (checking selected objects), just check
            // if the object is selected and the mouse is inside a resize handle.
            t_focused = t_control -> getstate(CS_SELECTED)
                        && t_control -> sizehandles(x, y) != 0;
            
            // Make sure we still call mfocus as it updates the control's stored
            // mouse coordinates
            if (t_focused)
                OXTKeptControl(t_control) -> mfocus(x, y);
        }
        else
        {
            t_focused = OXTKeptControl(t_control) -> mfocus(x, y);
        }
        
        if (isdeleted())
            return true;
        
        if (m_places_deleted != t_places_deleted)
            tptr = t_control . IsValid() ? getobjptrforcontrol(t_control) : nil;
        
        if (t_focused)
        {
            // (It is on no place when it is gone, or in a group now. The pointer is over none
            // then, until it moves)
            Boolean newfocused = tptr != mfocused;
            if (newfocused && mfocused != NULL)
            {
                OXTControl *oldfocused = mfocused->getref();
                mfocused = tptr;
                OXTKeptControl(oldfocused)->munfocus();
                
                // (A handler of mouseLeave may delete the card)
                if (isdeleted())
                    return true;
            }
            else
                mfocused = tptr;
            
            // The widget event manager handles enter/leave itself
            if (newfocused && mfocused != NULL &&
                mfocused -> getref() -> gettype() != CT_GROUP &&
                (OXTDragDropIsTarget() ||
                 mfocused -> getref() -> gettype() != CT_WIDGET))
            {
                OXTKeptControl(mfocused->getref())->enter();
                
                // MW-2007-10-31: mouseMove sent before mouseEnter - make sure we send an mouseMove
                //   It is possible for mfocused to become NULL if its deleted in mouseEnter so
                //   we check first.
                if (mfocused != NULL && !isdeleted())
                    OXTKeptControl(mfocused->getref())->mfocus(x, y);
            }
            
            return true;
        }
        
        // Unset previously focused object
        if (!p_check_selected && tptr != nil && tptr == mfocused)
        {
            // MW-2012-02-22: [[ Bug 10018 ]] Previously, if a group was hidden and it had
            //   mouse focus, then it wouldn't unmfocus as there was an explicit check to
            //   stop this (for groups) here.
            // MW-2012-03-13: [[ Bug 10074 ]] Invoke the control's munfocus() method for groups
            //   if the group has an mfocused control.
            if (mfocused -> getref() -> gettype() != CT_GROUP
                || mfocused -> getrefasgroup() -> getmfocused() != nil)
            {
                OXTControl *oldfocused = mfocused->getref();
                mfocused = NULL;
                OXTKeptControl(oldfocused)->munfocus();
            }
            else
            {
                mfocused -> getrefasgroup() -> clearmfocus();
                mfocused = nil;
            }
            
            // If munfocus calls relayer, then the objptrs can get changed
            // so we need to loop back to the start of the objptrs again
            t_from_top = true;
        }
        else if (tptr == nil)
        {
            // It has left the card, as a group can when its control has lost the pointer. The
            // others are told once more, but only once: a handler may make a new one each time.
            if (t_is_gone)
                return true;
            t_is_gone = true;
            t_from_top = true;
        }
        
        // A handler of mouseLeave may delete the card, or the last control
        if (isdeleted())
            return true;
        if (objptrs == nil)
            return false;
        
        tptr = t_from_top ? objptrs -> prev() : tptr -> prev();
    }
    while (t_from_top || tptr != objptrs->prev());
    
    return false;
}

Boolean OXTCard::mfocus(int2 x, int2 y)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mfocus(x, y);

	// (A handler of what this sends may delete the card)
	OXTObjectKeeper t_keeper(this);

	OXTControlDragSetPointer(this, x, y);
	if (!mgrabbed)
		OXTCardGetHost()->PointerMoved(this, x, y);
	if (mgrabbed || OXTU_point_in_rect(rect, x, y))
		state |= CS_INSIDE;
	else
		state &= ~CS_INSIDE;

	if (objptrs == NULL)
	{
		// MW-2007-10-29: [[ Bug 3726 ]] dragMove is not sent to a card during
		//   a drag-drop operation.
		if (OXTDragDropIsTarget())
			message_with_args(OXTM_drag_move, x, y);
		else
			message_with_args(OXTM_mouse_move, x, y);
		mfocused = NULL; 
		return False;
	}
	if (mfocused == NULL || !(mgrabbed && OXTKeptControl(mfocused->getref())->mfocus(x, y)))
	{
		if (isdeleted())
			return True;
		if (mfocused == NULL && mgrabbed)
		{
			if (state & CS_SIZE)
			{
				OXTRedrawLockScreen();
				
				OXTRectangle oldrect = selrect;
				selrect = OXTU_compute_rect(startx, starty, x, y);
				std::vector<OXTControlHandle> t_controls;
				OXTObjptr *optr = objptrs;
				do
				{
					if (optr->getref() != nil)
						t_controls.push_back(optr->getref()->GetHandle());
					optr = optr->next();
				}
				while (optr != objptrs);
				updateselection(t_controls, oldrect, selrect);

				OXTRedrawUnlockScreen();
				if (isdeleted())
					return true;

                /* The set of selected controls has changed so dirty the old
                 * rect, and the new. */
				dirtyselection(oldrect);
                dirtyselection(selrect);
			}
			message_with_args(OXTM_mouse_move, x, y);
			return true;
		}
		if (mgrabbed)
			OXTKeptControl(mfocused->getref())->mfocus(x, y);
		mgrabbed = False;
		if (isdeleted())
			return true;
        
        if (mfocus_control(x, y, true))
            return true;
        
        if (mfocus_control(x, y, false))
            return true;
        
		OXTCardGetHost()->ClearToolTip();
		// MW-2007-07-09: [[ Bug 3726 ]] dragMove is not sent to a card during
		//   a drag-drop operation.
		if (OXTDragDropIsTarget())
			message_with_args(OXTM_drag_move, x, y);
		else
			message_with_args(OXTM_mouse_move, x, y);
		return False;
	}
	else
		return True;
}

void OXTCard::mfocustake(OXTControl *target)
{
	// (A handler of mouseLeave may delete the control, or the card, or wait until the button is up)
	OXTObjectKeeper t_keeper(this);
	OXTControlHandle t_target = target->GetHandle();

	OXTObjptr *newmfocused = getobjptrforcontrol(target);
	if (newmfocused == nil || newmfocused != mfocused)
	{
		munfocus();
		if (isdeleted() || !t_target.IsValid() || !OXTControlDragIsOn())
			return;
	}
	holdmfocus(target);
	OXTKeptControl(target)->mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
}

void OXTCard::holdmfocus(OXTControl *p_control)
{
	OXTControl *t_control = p_control;
	OXTObjptr *t_place;
	while ((t_place = getobjptrforcontrol(t_control)) == nil)
	{
		OXTObject *t_parent = t_control->getparent();
		if (t_parent == nil || t_parent->gettype() != CT_GROUP)
			return;
		OXTGroup *t_group = static_cast<OXTGroup *>(t_parent);
		t_group->holdmfocus(t_control);
		t_control = t_group;
	}
	if (t_place != mfocused)
	{
		if (mfocused != NULL && mfocused->getrefasgroup() != nil)
			mfocused->getrefasgroup()->dropmfocus();
		mfocused = t_place;
	}
	mgrabbed = True;
}

void OXTCard::munfocus()
{
	OXTCardGetHost()->ClearToolTip();
	state &= ~CS_INSIDE;
	if (mfocused != NULL && !mgrabbed)
	{
		OXTControl *oldfocused = mfocused->getref();
		mfocused = NULL;
		OXTKeptControl(oldfocused)->munfocus();
	}
	else
	{
		if (OXTDragDropIsTarget())
			message(OXTM_drag_leave);
		else
			message(OXTM_mouse_leave);
	}
}

Boolean OXTCard::mdown(uint2 which)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);
	OXTCardGetHost()->CloseToolTip();
	OXTControl *cptr = NULL;

	// (A handler of what this sends may delete the card)
	OXTObjectKeeper t_keeper(this);

	OXTField::forgetclicked();
	mgrabbed = True;
	if (mfocused != NULL)
	{
		OXTControlHandle oldfocused = mfocused->getref()->GetHandle();
        
        // AL-2013-01-14: [[ Bug 11343 ]] Add timer if the object handles mouseStillDown in the behavior chain.
        // MW-2014-07-29: [[ Bug 13010 ]] Make sure we use the deepest mfocused child.
        OXTControl *t_child_oldfocused = getmfocused();
        if (t_child_oldfocused != NULL &&
            t_child_oldfocused -> handlesmessage(OXTM_mouse_still_down))
            OXTscreen->addtimer(t_child_oldfocused, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);

		if (!OXTKeptControl(mfocused->getref())->mdown(which)
		        && getstack()->gettool(this) == T_BROWSE)
		{
            message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
		}
		if (!(OXTInputGetButtons() & (0x1L << (which - 1))))
		{
			OXTMessagesLocked t_locked;
			if (!mup(which, false) && oldfocused.IsValid())
				OXTKeptControl(oldfocused)->mup(which, false);
		}
		return True;
	}
	else
	{
        // AL-2013-01-14: [[ Bug 11343 ]] Add timer to the card if it handles mouseStillDown in the behavior chain.
        if (handlesmessage(OXTM_mouse_still_down))
            OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
        
		switch (which)
		{
		case Button1:
			switch (getstack()->gettool(this))
			{
			case T_BROWSE:
				// The following we do to ensure that a click on the card unfocuses any browsers
				// on OS X - what should really happen here is that the *card* should be focused
				// but things aren't currently engineered this way
				kunfocus();
#ifdef _MOBILE
				// Make sure the IME has gone away on mobile if due to an explicit card
				// click.
				OXTscreen -> closeIME();
#endif
				message_with_valueref_args(OXTM_mouse_down, OXTSTR("1"));
				if (!(OXTInputGetButtons() & (0x1L << (which - 1))))
				{
					OXTMessagesLocked t_locked;
					mup(which, false);
				}
				break;
			case T_POINTER:
				// MW-2010-10-15: [[ Bug 9055 ]] Make sure the card script gets a chance to cancel selection handling
				if (message_with_valueref_args(OXTM_mouse_down, OXTSTR("1")) == ES_NORMAL && !OXTExitToTop::IsAsked())
					return True;

				// MW-2010-11-24: [[ Bug 9194 ]] Make sure we reset exitall, otherwise the selectedObjectChanged message
				//   won't be sent.
				OXTExitToTop::SetAsked(false);

				if (!(OXTInputGetModifiers() & MS_SHIFT))
					OXTSelectedObjectsClear(true);
				state |= CS_SIZE;
				startx = OXTInputGetMouseX();
				starty = OXTInputGetMouseY();
				OXTU_set_rect(selrect, startx, starty, 1, 1);
				break;
			case T_HELP:
				break;
			case T_BUTTON:
				cptr = new (nothrow) OXTButton(*OXTTemplatesGetButton());
				break;
			case T_SCROLLBAR:
				cptr = new (nothrow) OXTScrollbar(*OXTTemplatesGetScrollbar());
				break;
			case T_PLAYER:
				cptr = new (nothrow) OXTPlayer(*OXTTemplatesGetPlayer());
				break;
			case T_GRAPHIC:
				cptr = new (nothrow) OXTGraphic(*OXTTemplatesGetGraphic());
				break;
			case T_FIELD:
				cptr = new (nothrow) OXTField(*OXTTemplatesGetField());
				break;
			case T_IMAGE:
				cptr = new (nothrow) OXTImage(*OXTTemplatesGetImage());
				break;
			case T_DROPPER:
				// IM-2013-09-23: [[ FullscreenMode ]] Get mouse loc in view coordinates
				OXTStack *t_mousestack;
				OXTPoint t_mouseloc;
				OXTscreen->getmouseloc(t_mousestack, t_mouseloc);
				OXTscreen->dropper(getw(), t_mouseloc.x, t_mouseloc.y, NULL);
				message(OXTM_color_changed);
				break;
			case T_BRUSH:
			case T_BUCKET:
			case T_CURVE:
			case T_LINE:
			case T_OVAL:
			case T_PENCIL:
			case T_POLYGON:
			case T_RECTANGLE:
			case T_REGULAR_POLYGON:
			case T_ROUND_RECT:
			case T_SPRAY:
			case T_TEXT:
				{
					if (objptrs != NULL)
					{
						OXTObjptr *optr = objptrs;
						do
						{
							if (optr->getref()->gettype() == CT_IMAGE)
								return False;
							optr = optr->next();
						}
						while (optr != objptrs);
					}
					OXTImage *iptr = createimage();
					iptr->mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
					iptr->mdown(which);
				}
				break;
			default:
				return False;
			}
			break;
		case Button2:
		case Button3:
			message_with_args(OXTM_mouse_down, which);
			return False;
		}
	}
	if (cptr != NULL)
    {
        // When a control is created with its constructor, it will copy
        // the id of the given control. In the case of template objects
        // (as above) the id will be zero. Therefore, we must make sure
        // the object has a valid id here, otherwise it gets attached to
        // the card via an objptr with id 0 - which is not good.
        cptr -> setid(getstack() -> newid());
        
		getstack()->appendcontrol(cptr);
		mfocused = newcontrol(cptr, False);
		cptr->create(OXTInputGetMouseX(), OXTInputGetMouseY());
	}
	return True;
}

Boolean OXTCard::mup(uint2 which, bool p_release)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);

	OXTControlHandle t_dragged;
	if (which == Button1)
		t_dragged = OXTControlDragEnd();
	Boolean t_handled = mup_control(which, p_release);
	OXTControlDragFinish(t_dragged, !t_handled, p_release);
	return t_handled;
}

Boolean OXTCard::mup_control(uint2 which, bool p_release)
{
	if (mfocused != NULL)
	{
		mgrabbed = False;
		return OXTKeptControl(mfocused->getref())->mup(which, p_release);
	}
	else
	{
		if (state & (CS_INSIDE | CS_SIZE))
		{
			// (A handler of what this sends may delete the card)
			OXTObjectKeeper t_keeper(this);
			switch (which)
			{
			case Button1:
				if (state & CS_SIZE)
				{
					state &= ~CS_SIZE;
                    
                    /* The selection marquee has finished, so update the selection
                     * layer. */
                    dirtyselection(selrect);
					
					// MM-2012-11-05: [[ Object selection started/ended message ]]
					if (m_selecting_objects)
					{
						m_selecting_objects = false;
						message(OXTM_object_selection_ended);
					}
				}
				switch (getstack()->gettool(this))
				{
				case T_POINTER:
				case T_BROWSE:
					// MW-2010-10-15: [[ Bug 9055 ]] Mouse message consistency improvement
                    if (p_release)
                        message_with_valueref_args(OXTM_mouse_release, OXTSTR("1"));
                    else
                        message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
					break;
				case T_HELP:
					help();
					break;
				default:
					break;
				}
				break;
			case Button2:
			case Button3:
                // MW-2014-07-24: [[ Bug 12882 ]] Make sure we pass through correct button number.
                if (p_release)
                    message_with_valueref_args(OXTM_mouse_release, which == Button2 ? OXTSTR("2") : OXTSTR("3"));
                else
                    message_with_valueref_args(OXTM_mouse_up, which == Button2 ? OXTSTR("2") : OXTSTR("3"));
				break;
			}
			mgrabbed = False;
			return True;
		}
		mgrabbed = False;
	}
	return False;
}

Boolean OXTCard::doubledown(uint2 which)
{
	if (mfocused != NULL)
	{
		// (A handler of what this sends may delete the card)
		OXTObjectKeeper t_keeper(this);
		mgrabbed = True;
		OXTControlHandle oldfocused = mfocused->getref()->GetHandle();
		if (!OXTKeptControl(mfocused->getref())->doubledown(which)
		        && getstack()->gettool(this) == T_BROWSE)
			message_with_valueref_args(OXTM_mouse_double_down, OXTSTR("1"));
		if (!(OXTInputGetButtons() & (0x1L << (which - 1))))
		{
			OXTMessagesLocked t_locked;
			if (!doubleup(which) && oldfocused.IsValid())
				OXTKeptControl(oldfocused)->doubleup(which);
		}
	}
	else
	{
		// MW-2010-10-15: [[ Bug 9055 ]] Don't send messages to the card, if they were sent to the control
		switch (which)
		{
		case Button1:
			switch (getstack()->gettool(this))
			{
			case T_BROWSE:
			case T_POINTER:
				message_with_valueref_args(OXTM_mouse_double_down, OXTSTR("1"));
				break;
			default:
				break;
			}
			break;
		case Button2:
		case Button3:
			message_with_args(OXTM_mouse_double_down, which);
			break;
		}
	}
	return True;
}

Boolean OXTCard::doubleup(uint2 which)
{
	if (mfocused != NULL)
	{
		mgrabbed = False;
		return OXTKeptControl(mfocused->getref())->doubleup(which);
	}
	else
	{
		// MW-2010-10-15: [[ Bug 9055 ]] Don't send messages to the card, if they were sent to the control
		switch (which)
		{
		case Button1:
			switch (getstack()->gettool(this))
			{
			case T_BROWSE:
				message_with_valueref_args(OXTM_mouse_double_up, OXTSTR("1"));
				break;
			case T_POINTER:
				OXTControlGetHost()->SetKeyFocus(getstack(), NULL);
				if (OXTInputGetModifiers() & MS_MOD1)
					editscript();
				else
				{
					OXTSelectedObjectsReplace(this);
					message_with_valueref_args(OXTM_mouse_double_up, OXTSTR("1"));
				}
				break;
			default:
				break;
			}
			break;
		case Button2:
		case Button3:
			message_with_args(OXTM_mouse_double_up, which);
			break;
		}
	}
	return True;
}

void OXTCard::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (OXTNameIsEqualToCaseless(mptr, OXTM_idle))
	{
		if (opened)
		{
			Boolean again = False;
			Tool tool =  getstack()->gettool(this);
			if (mfocused == NULL && OXTInputGetButtons())
			{
				if (tool == T_BROWSE)
				{
					if (message(OXTM_mouse_still_down) == ES_ERROR)
						OXTUncaughtErrorOfRepeatedMessage(this);
					else
						again = True;
				}
			}
			if (hasownhandler(HH_IDLE))
			{
				if (tool == T_BROWSE)
				{
					if (message(OXTM_idle) == ES_ERROR)
						OXTUncaughtErrorOfRepeatedMessage(this);
					else
						again = True;
				}
			}
			if (again)
				OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
		}
	}
	else
		OXTObject::timer(mptr, params);
}

bool OXTCard::isdeletable(bool p_check_flag)
{
    if (!parent || getscriptdepth() != 0 ||
       (p_check_flag && getflag(F_C_CANT_DELETE)) ||
       getstack() -> isediting())
    {
        OXTAutoValueRef t_long_name;
        getnameproperty(P_LONG_NAME, 0, &t_long_name);
        OXTeerror->add(EE_OBJECT_CANTREMOVE, 0, 0, *t_long_name);
        return false;
    }

    if (objptrs != NULL)
    {
        OXTObjptr *t_object_ptr = objptrs;
        do
        {
            OXTControl *t_control = t_object_ptr->getref();
            OXTGroup * t_group = t_object_ptr->getrefasgroup();
            
            if (t_group != nil && t_group->isshared())
            {
                // if it's a shared group then don't check deletability because the object won't be deleted
            }
            else if (t_control != nil && !t_control->isdeletable(true))
                return false;
            
            t_object_ptr = t_object_ptr->next();
        }
        while (t_object_ptr != objptrs);
    }
    
    return true;
}

Boolean OXTCard::del(bool p_check_flag)
{
	if (!isdeletable(p_check_flag))
	    return False;
	
    clean();
    
	OXTSelectedObjectsRemove(this);
	
	// A handler of these messages may delete the card, or one of those that the
	// next card gets from removecard
	OXTObjectKeeper t_keeper(this);
	OXTObjectDeletion t_deletion(this);

	// MW-2008-10-31: [[ ParentScripts ]] Make sure we close the controls
	if (OXTObjectDeletion::sends(this, OXTM_close_control))
		closecontrols();
	t_deletion.message(OXTM_close_card);
	t_deletion.message(OXTM_delete_card);
	if (isdeleted())
		return False;
	
	OXTUndoForget();
	state |= CS_NO_MESSAGES;
	getstack()->removecard(this);
	// (It is still open when setcard() is just leaving it, and this happens in
	// the last messages about its focus)
	close();
	state &= ~CS_NO_MESSAGES;
	if (isdeleted())
		return False;
	getstack()->stopeditof(this);
	if (isdeleted())
		return False;

	// (They may have deleted some of its controls, too)
	clean();
	if (objptrs != NULL)
	{
		// (What closes on other cards sends selectedObjectChanged when all of this is done)
		OXTSelectedObjectsClosing t_closing;
		OXTObjptr *optr = objptrs;
		do
		{
			// MW-2011-08-09: [[ Groups ]] Shared groups just get reparented, rather
			//   than removed from the stack since they cannot be 'owned' by the card.
			if (optr->getref()->gettype() == CT_GROUP && static_cast<OXTGroup *>(optr->getref())->isshared())
			{
				// OK-2010-02-18: [[Bug 8268]] - If the group's parent is the card being deleted, reset 
				// its parent to the stack to prevent dangling reference and crash.
				// (The card that is open may show it, too)
				OXTControl *cptr = optr->getref();
				OXTCard *t_card = getstack()->getcurcard();
				if (cptr->getopened() && cptr->getparent() == this && t_card->checkid(cptr->getid()))
					cptr->setparent(t_card);
				else if (!cptr->getopened() || cptr->getparent() == this)
					cptr->setparent(getstack());
			}
			else
			{
                OXTControl *cptr = optr->getref();
                
				// (A shared group that is in this one can be on this card as well)
				if (cptr->gettype() == CT_GROUP)
					getstack()->removecontentsfromcards(static_cast<OXTGroup *>(cptr), this);
                cptr->removereferences();
				getstack()->removecontrol(cptr);
                cptr->scheduledelete();
			}
			optr = optr->next();
		}
		while (optr != objptrs);
	}
	if (isdeleted())
		return False;
    
    removereferences();
    
    // OXTObject now does things on del(), so we must make sure we finish by
    // calling its implementation.
    return OXTObject::del(p_check_flag);
}

void OXTCard::paste(void)
{
	OXTStackHandle t_stack = OXTDefaultStackGet() -> GetHandle();
	if (t_stack -> islocked())
		return;

	// It comes after the card that the stack is at. While a group is edited, the current card is
	// one that is there for the editing only. (A handler may delete the stack)
	t_stack -> leaveedit();
	if (!t_stack . IsValid())
		return;

	obj_id = t_stack -> newid();

	// Now we have a new id, make sure we update the ids of all attached non-shared
	// data.
	OXTCdataSetCardOfCopy(this, obj_id);

	setparent(t_stack);
	if (objptrs != NULL)
	{
		OXTObjptr *t_objptr;
		t_objptr = objptrs;
		do
		{
			OXTControl *t_control;
			t_control = t_objptr -> getref();
			t_control -> setid(t_stack -> newid());
			// (Without a parent it could not be deleted, nor could the card and the stack,
			// until the card opened)
			t_control -> setparent(this);
			t_stack -> appendcontrol(t_control);
			t_objptr -> setref(t_control);
			t_objptr = t_objptr -> next();
		}
		while(t_objptr != objptrs);
	}
	t_stack -> appendcard(this);
}

Exec_stat OXTCard::handle(Handler_type htype, OXTNameRef mess, OXTParameter *params, OXTObject *pass_from)
{
	if (!opened)
		clean();

	Exec_stat stat;
	stat = handleself(htype, mess, params);

	// MW-2011-02-27: [[ Bug 9412 ]] Do not pass the message onto the background the message
    //   passed through before it reached the card.
	if (pass_from != nil)
	{
		if (objptrs != NULL && (stat == ES_NOT_HANDLED || stat == ES_PASS))
		{
			bool t_has_passed;
			t_has_passed = false;
			
			OXTObjptr *tptr = objptrs->prev();
			do
			{
				// MW-2011-08-08: [[ Groups ]] Use 'getrefasgroup()' to test for groupness.
				OXTGroup *optr = tptr->getrefasgroup();
				// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
				if (optr != pass_from && optr != nil && optr -> isbackground())
				{
					stat = optr->handle(htype, mess, params, nil);
					if (stat == ES_PASS)
						t_has_passed = true;
				}
				tptr = tptr->prev();
			}
			while (tptr != objptrs->prev() && (stat == ES_PASS || stat == ES_NOT_HANDLED));

			if (!opened)
				clear();
				
			if (t_has_passed)
				stat = ES_PASS;
		}

		if (parent && (stat == ES_PASS || stat == ES_NOT_HANDLED))
		{
			Exec_stat oldstat = stat;
			stat = parent->handle(htype, mess, params, this);
			if (oldstat == ES_PASS && stat == ES_NOT_HANDLED)
				stat = ES_PASS;
		}
	}

	if (stat == ES_ERROR)
		OXTUncaughtErrorLeaves(this);

	return stat;
}

Exec_stat OXTCard::handledynamic(Handler_type htype, OXTNameRef mess, OXTParameter *params, OXTCard *p_static_card)
{
	if (!opened)
		clean();

	// In HyperCard the dynamic path was the card a handler had gone to, its
	//   background and its stack, after the static path's stack, and no
	//   object got the message twice: this card if the message did not come
	//   up from it, and then, as OXTCard::handle passes it, each background
	//   of this card that the card it came up from does not have.
	Exec_stat stat;
	stat = ES_NOT_HANDLED;
	if (p_static_card != this)
		stat = handleself(htype, mess, params);

	bool t_card_passed;
	t_card_passed = stat == ES_PASS;
	if (objptrs != NULL && (stat == ES_NOT_HANDLED || stat == ES_PASS))
	{
		bool t_has_passed;
		t_has_passed = false;

		OXTObjptr *tptr = objptrs->prev();
		do
		{
			OXTGroup *optr = tptr->getrefasgroup();
			if (optr != nil && optr -> isbackground() &&
				(p_static_card == nil || p_static_card -> getobjptrforcontrol(optr) == nil))
			{
				stat = optr->handle(htype, mess, params, nil);
				if (stat == ES_PASS)
					t_has_passed = true;
			}
			tptr = tptr->prev();
		}
		while (tptr != objptrs->prev() && (stat == ES_PASS || stat == ES_NOT_HANDLED));

		if (!opened)
			clear();

		if (t_has_passed)
			stat = ES_PASS;
	}

	if (t_card_passed && stat == ES_NOT_HANDLED)
		stat = ES_PASS;

	if (stat == ES_ERROR)
		OXTUncaughtErrorLeaves(this);

	return stat;
}

void OXTCard::recompute()
{
	OXTScrollMessagesWait t_wait;

	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			optr->getref()->recompute();
			optr = optr->next();
		}
		while (optr != objptrs);
	}
}

void OXTCard::toolchanged(Tool p_new_tool)
{
    if (objptrs != NULL)
    {
        OXTObjptr *optr = objptrs;
        do
        {
            optr->getref()->toolchanged(p_new_tool);
            optr = optr->next();
        }
        while (optr != objptrs);
    }
}

void OXTCard::OnViewTransformChanged()
{
	if (objptrs != nil)
	{
		OXTObjptr *t_ptr = objptrs;
		do
		{
			OXTObject *t_obj = t_ptr->getref();
			if (t_obj != nil)
				t_obj->OnViewTransformChanged();
			t_ptr = t_ptr->next();
		}
		while (t_ptr != objptrs);
	}
}

void OXTCard::OnAttach()
{
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			OXTObject *t_obj = optr->getref();
			if (t_obj != nil)
				t_obj->OnAttach();
			optr = optr->next();
		}
		while (optr != objptrs);
	}
}

void OXTCard::OnDetach()
{
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			OXTObject *t_obj = optr->getref();
			if (t_obj != nil)
				t_obj->OnDetach();
			optr = optr->next();
		}
		while (optr != objptrs);
	}
}

void OXTCard::kfocusset(OXTControl *target)
{
	if (objptrs != NULL)
	{
		OXTObjectKeeper t_keeper(this);
		OXTObjptr *tkfocused = kfocused;
		if (tkfocused != NULL && tkfocused->getref() != target)
		{
			kfocused = NULL;
            // MW-2014-08-12: [[ Bug 13167 ]] Sync the view focus before the engine state
            //   (otherwise the engine state can change due to script).
            OXTscreen -> controllostfocus(getstack(), tkfocused -> getid());
			// Mark card as unfocused
			setstate(false, CS_KFOCUSED);
			tkfocused->getref()->kunfocus();
		}
		// (A handler of what this sends may delete the card, or its last control)
		if (kfocused != NULL || isdeleted() || objptrs == NULL)
			return;
		kfocused = objptrs;
		defbutton = NULL;
		do
		{
			if (kfocused->getref()->kfocusset(target))
			{
                // MW-2014-08-12: [[ Bug 13167 ]] Sync the view focus before the engine state
                //   (otherwise the engine state can change due to script).
                OXTscreen -> controlgainedfocus(getstack(), kfocused -> getid());
				// Mark card as focused
				setstate(true, CS_KFOCUSED);
				kfocused->getref()->kfocus();

				// (A handler of what this sends may delete the card)
				if (isdeleted())
					return;

				// OK-2009-04-29: [[Bug 8013]] - Its possible that kfocus() can set kfocused to NULL if the 
				// user handles the message and does something to unfocus the object (e.g. select empty)
				// In this case we skip the kfocused->getref() check as it will crash.
				if (odefbutton != NULL && (kfocused == NULL || (kfocused->getref() != odefbutton)))
					odefbutton->setdefault(defbutton == NULL);
				return;
			}
			// (A group takes the keyboard from its controls for this, and a handler of
			// what they send may delete it, or the card)
			if (kfocused == NULL || isdeleted())
				return;
			kfocused = kfocused->next();
		}
		while (kfocused != objptrs);
		kfocused = NULL;
	}
}

OXTCard *OXTCard::clone(Boolean attach, Boolean controls, OXTStack *p_parent)
{
	clean();
	// A handler of the messages about the new card may delete it, this one or
	// their stack
	OXTObjectKeeper t_keeper(this);
	OXTCard *newcptr = new (nothrow) OXTCard(*this);
    if (p_parent == nullptr)
    {
        p_parent = OXTDefaultStackGet();
    }
	newcptr->parent = p_parent;
	Boolean diffstack = getstack() != OXTDefaultStackGet();
	if (controls)
	{
		if (objptrs != NULL)
		{
			newcptr->clonedata(this);
			OXTObjptr *newoptr = newcptr->objptrs;
			OXTObjptr *optr = objptrs;
			do
			{
				OXTAssert(newoptr != NULL);

				// MW-2011-08-09: [[ Groups ]] If a group is shared then it needs
				//   special handling.
				if (optr->getref()->gettype() == CT_GROUP && static_cast<OXTGroup *>(optr -> getref()) -> isshared())
				{
					if (diffstack)
					{
						OXTControl *newcontrol = optr->getref()->clone(False, OP_NONE, false);
						newcontrol->setid(newcptr->getstack()->newid());
						newcontrol->setparent(newcptr);
						newcptr->getstack()->appendcontrol(newcontrol);
						newoptr->setid(newcontrol->getid());
						newoptr->setref(newcontrol);
					}
				}
				else
				{
					OXTControl *oldcontrol = optr->getref();
					OXTControl *newcontrol = oldcontrol->clone(False, OP_NONE, false);
					if (diffstack)
						newcontrol->setparent(newcptr);
					if (attach)
					{
                        newcontrol->setid(newcptr->getstack()->newid());
						newoptr->setid(newcontrol->getid());
						newcptr->getstack()->appendcontrol(newcontrol);
					}
					newoptr->setref(newcontrol);
				}
				newoptr = newoptr->next();
				optr = optr->next();
			}
			while (optr != objptrs);
		}
		if (attach)
		{
            newcptr->obj_id = newcptr->getstack()->newid();
			newcptr->getstack()->appendcard(newcptr);
			if (!newcptr->isdeleted())
			{
				if (diffstack)
					newcptr->replacedata(getstack());
				else
					newcptr->replacedata(NULL);
			}
		}
	}
	else if (attach)
	{
		// This is invoked when creating a new card. In this instance, we ensure
		// all backgrounds on 'this card' are auto-placed.
		OXTCard *sourceptr = newcptr->getstack()->getchild(CT_THIS, kOXTEmptyString, CT_CARD);
		if (sourceptr != NULL && sourceptr->objptrs != NULL)
		{
			OXTObjptr *optr = sourceptr->objptrs;
			do
			{
				// MW-2011-08-09: [[ Groups ]] If a group is a background then auto
				//   place it on the new card.
				if (optr->getref()->gettype() == CT_GROUP && static_cast<OXTGroup *>(optr -> getref()) -> isbackground())
				{
					OXTObjptr *newoptr = new (nothrow) OXTObjptr;
					newoptr->setparent(newcptr);
					newoptr->setid(optr->getid());
					newoptr->appendto(newcptr->objptrs);
				}
				optr = optr->next();
			}
			while (optr != sourceptr->objptrs);
		}
		newcptr->obj_id = newcptr->getstack()->newid();
		newcptr->getstack()->appendcard(newcptr);
	}
	if (objptrs != NULL && !opened && !isdeleted())
		clear();
	return newcptr;
}

size_t OXTCard::getsizeofcopy(size_t& x_largest)
{
	size_t t_size = OXTObject::getsizeofcopy(x_largest);
	if (objptrs != NULL)
	{
		// (A shared group is on the copy too, if that is in the same stack)
		bool t_is_for_another_stack = getstack() != OXTDefaultStackGet();
		OXTObjptr *t_place = objptrs;
		do
		{
			OXTControl *t_control = t_place->getref();
			if (t_control == NULL)
				t_size += sizeof(OXTObjptr) + 16;
			else if (t_control->gettype() == CT_GROUP && static_cast<OXTGroup *>(t_control)->isshared() && !t_is_for_another_stack)
				t_size += sizeof(OXTObjptr) + 16 + t_control->getsizeofcarddata(obj_id, x_largest);
			else
				t_size += t_control->getsizeofcopy(x_largest);
			t_place = t_place->next();
		}
		while (t_place != objptrs);
	}
	return t_size;
}

size_t OXTCard::getsizeofdata(size_t& r_places, size_t& x_largest)
{
	size_t t_size = 0;
	r_places = 0;
	if (objptrs != NULL)
	{
		OXTObjptr *t_place = objptrs;
		do
		{
			OXTControl *t_control = t_place->getref();
			if (t_control != NULL)
				t_size += t_control->getsizeofcarddata(obj_id, x_largest);
			r_places += 1;
			t_place = t_place->next();
		}
		while (t_place != objptrs);
	}
	return t_size;
}

void OXTCard::clonedata(OXTCard *source)
{
	if (source->savedata != NULL)
	{
		OXTCdata *cptr = source->savedata;
		do
		{
			OXTCdata *dptr = new (nothrow) OXTCdata(*cptr);
			dptr->appendto(savedata);
			cptr = cptr->next();
		}
		while (cptr != source->savedata);
	}
	else
	{
		if (source->objptrs != NULL)
		{
			OXTObjptr *optr = source->objptrs;
			do
			{
				OXTCdata *dptr = optr->getref()->getdata(source->obj_id, True);
				if (dptr != NULL)
					dptr->appendto(savedata);
				optr = optr->next();
			}
			while (optr != source->objptrs);
		}
	}
}

void OXTCard::replacedata(OXTStack *source)
{
	OXTScrollMessagesWait t_wait;

	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			optr->getref()->replacedata(savedata, obj_id);
			if (source != NULL)
				optr->getref()->resetfontindex(source);
			optr = optr->next();
		}
		while (optr != objptrs);
	}
}

void OXTCard::relayercontrol(OXTControl *p_source, OXTControl *p_target)
{
	// If source == target then there is nothing to do.
	if (p_source == p_target)
		return;

	// Get the objptrs.
	OXTObjptr *t_source_ptr, *t_target_ptr;
	t_source_ptr = getobjptrforcontrol(p_source);
	if (p_target != nil)
		t_target_ptr = getobjptrforcontrol(p_target);
	else
		t_target_ptr = nil;

	// If the source control already precedes the target then we are done.
	OXTObjptr *t_next_ptr;
	t_next_ptr = t_source_ptr -> next();
	if (t_next_ptr == objptrs)
		t_next_ptr = nil;
	if (t_next_ptr == t_target_ptr)
		return;

	// Otherwise, remove the layer.
	t_source_ptr -> remove(objptrs);
	layer_removed(p_source);

	// Now, replace the layer.
	if (t_target_ptr != nil)
	{
		if (t_target_ptr != objptrs)
			t_source_ptr -> append(t_target_ptr);
		else
			t_source_ptr -> insertto(objptrs);
	}
	else
		t_source_ptr -> appendto(objptrs);
	layer_added(p_source);

	p_source->layerchanged();
}

void OXTCard::relayercontrol_remove(OXTControl *p_control)
{
	OXTObjptr *t_control_ptr;
	t_control_ptr = getobjptrforcontrol(p_control);
	
	// Remove the control from the card's objptr list.
	deleteplace(t_control_ptr);

	// Remove the control from the stack's list.
	getstack() -> removecontrol(p_control);

	// Mark the layer as being removed.
	layer_removed(p_control);
}

void OXTCard::relayercontrol_insert(OXTControl *p_control, OXTControl *p_target)
{	
	removeshared(p_control);

	// Add the control to the card's objptr list.
	OXTObjptr *t_control_ptr;
	t_control_ptr = new (nothrow) OXTObjptr;
	t_control_ptr -> setparent(this);
	t_control_ptr -> setref(p_control);
	p_control -> setparent(this);

	// Add the control to the stack's object list.
	getstack() -> appendcontrol(p_control);

	// Compute the objptr for the target
	OXTObjptr *t_target_ptr;
	if (p_target != nil)
		t_target_ptr = getobjptrforcontrol(p_target);
	else
		t_target_ptr = nil;

	// Insert the objptr.
	if (t_target_ptr != nil)
	{
		if (t_target_ptr != objptrs)
			t_control_ptr -> append(t_target_ptr);
		else
			t_control_ptr -> insertto(objptrs);
	}
	else
		t_control_ptr -> appendto(objptrs);
	layer_added(p_control);

	p_control->layerchanged();
}

Exec_stat OXTCard::relayer(OXTControl *optr, uint2 newlayer)
{
	if (!opened || (!OXTInterfaceControlSettings() . relayer_grouped_controls && optr->getparent()->gettype() == CT_GROUP) || (optr -> getparent() -> gettype() == CT_CARD && optr -> getparent() != this))
		return ES_ERROR;
	// (A group that a handler ungrouped meanwhile belongs to its stack, and is on no card)
	if (optr->getparent()->gettype() == CT_STACK)
		return ES_ERROR;
	// (While a group is edited, this is the card with what is in it. Neither the group
	// itself can go there nor one that it is in)
	if (getstack()->getediting() != nil && getstack()->isingroup(getstack()->getediting(), optr))
		return ES_ERROR;
	uint2 oldlayer = 0;
	if (!OXTInterfaceControlSettings() . relayer_grouped_controls)
		count(CT_LAYER, CT_UNDEFINED, optr, oldlayer, True);
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	OXTRedrawLockScreen();
	optr->open(); // removing closes object
	OXTObject *oldparent = optr->getparent();
	if (oldparent == this)
	{
		removecontrol((OXTControl *)optr, False, False);
		getstack()->removecontrol(optr);
	}
	else
	{
		OXTGroup *gptr = (OXTGroup *)optr->getparent();
		gptr->removecontrol((OXTControl *)optr, False);
	}
	removeshared(optr);
	OXTRedrawUnlockScreen();

	OXTObjptr *tptr = objptrs;
	OXTControl *foundobj = NULL;
	if (newlayer > 1 && objptrs != NULL)
	{
		uint2 layer = newlayer - 2;
		do
		{
			if ((foundobj = tptr->getref()->findnum(CT_LAYER, layer)) != NULL)
				break;
			tptr = tptr->next();
		}
		while (tptr != objptrs);
	}

	// (A shared group can be on the card and in this one as well: not into that)
	if (OXTInterfaceControlSettings() . relayer_grouped_controls && foundobj != NULL
	        && (foundobj->gettype() == CT_GROUP
	            || foundobj->getparent()->gettype() == CT_GROUP)
	        && !getstack()->isingroup(foundobj, optr))
	{
		OXTGroup *gptr;
		if (foundobj->gettype() == CT_GROUP)
		{
			gptr = (OXTGroup *)foundobj;
			OXTControl *cptr = gptr->getcontrols();
			optr->insertto(cptr);
			gptr->setcontrols(optr);
		}
		else
		{
			gptr = (OXTGroup *)foundobj->getparent();
			foundobj->append(optr);
		}
		optr->setparent(gptr);
		gptr->computeminrect(False);

		// OXT-Beyond: it is a layer no more, and seen in that of the group
		optr->layer_resetattrs();
		optr->layer_redrawall();
	}
	else
	{
        /* Find place in the object pointer list at which the
         * relayered object should be placed.  If t_before, the object
         * should be placed immediately before the iterator. */
        OXTObjptr *t_insert_iter = objptrs;
        bool t_before = false;
        if (foundobj == nullptr)
        {
            t_before = (newlayer <= 1);
        }
        else
        {
            /* If there's a target object for relayering, and group
             * relayering is banned, then we need to find the outer
             * group of the target object. */
            bool t_found_in_group = false;
            if (!OXTInterfaceControlSettings() . relayer_grouped_controls &&
                foundobj != tptr->getref())
            {
                foundobj = tptr->getref();
                t_found_in_group = true;
            }

            do
            {
				if (foundobj == t_insert_iter->getref())
				{
					if (t_found_in_group)
					{
						uint2 t_minimum_layer = 0;
						count(CT_LAYER, CT_UNDEFINED, t_insert_iter->next()->getref(),
							  t_minimum_layer, True);
						if (t_insert_iter->next() == objptrs ||
							newlayer < t_minimum_layer)
						{
							t_before = true;
							if (t_insert_iter == objptrs)
								foundobj = nullptr;
						}
					}
					break;
				}
				t_insert_iter = t_insert_iter->next();            }
            while (t_insert_iter != objptrs);
        }

        /* Create and insert an object pointer */
        OXTObjptr *newptr = new (nothrow) OXTObjptr();
        if (newptr == nullptr)
            return ES_ERROR;
        newptr->setparent(this);
        newptr->setref(optr);
        optr->setparent(this);
        getstack()->appendcontrol(optr);

        if (foundobj == nullptr)
        {
            if (t_before)
                newptr->insertto(objptrs);
            else
                newptr->appendto(objptrs);
        }
        else
        {
            if (t_before)
                t_insert_iter->prev()->append(newptr);
            else
                t_insert_iter->append(newptr);
        }

		layer_added(optr);
	}

	if (oldparent == this)
	{
		OXTObjptr *newoptr = NULL;
		tptr = objptrs;
		do
		{
			if (tptr->getref() == optr)
			{
				newoptr = tptr;
				break;
			}
			tptr = tptr->next();
		}
		while (tptr != objptrs);
		clearfocus(removedcontrol, newoptr);
	}
	else if (optr->getparent() != oldparent)
	{
		OXTGroup *gptr = (OXTGroup *)oldparent;
		gptr->clearfocus(optr);
	}

    optr->layerchanged();
    
	if (getstack() == OXTInputGetMouseStack()
	        && OXTU_point_in_rect(optr->getrect(), OXTInputGetMouseX(), OXTInputGetMouseY()))
		mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());

	return ES_NORMAL;
}

// The group with that id, when it is the control or in it
static OXTGroup *findgroup(OXTControl *p_control, uint4 p_id)
{
	if (p_control->gettype() != CT_GROUP)
		return nullptr;
	OXTGroup *t_group = static_cast<OXTGroup *>(p_control);
	if (t_group->getid() == p_id)
		return t_group;

	OXTControl *t_controls = t_group->getcontrols();
	if (t_controls == nullptr)
		return nullptr;
	OXTControl *t_control = t_controls;
	do
	{
		OXTGroup *t_found = findgroup(t_control, p_id);
		if (t_found != nullptr)
			return t_found;
		t_control = t_control->next();
	}
	while (t_control != t_controls);
	return nullptr;
}

void OXTCard::restorecontrol(OXTControl *p_control, uint2 p_layer, uint4 p_group)
{
	OXTAssert(p_control != nullptr);

	// The one that was before it, and what that is in
	OXTControl *t_previous = nullptr;
	OXTObjptr *t_previous_ptr = nullptr;
	if (p_layer > 1)
	{
		uint2 t_layer = p_layer - 2;
		OXTObjptr *t_ptr = objptrs;
		do
		{
			if (t_ptr->getref() != p_control)
				t_previous = t_ptr->getref()->findnum(CT_LAYER, t_layer);
			if (t_previous != nullptr)
				t_previous_ptr = t_ptr;
			t_ptr = t_ptr->next();
		}
		while (t_previous == nullptr && t_ptr != objptrs);
	}

	// The group, if it is still on the card. (That is not said by the one before: it can
	// be the last of a group that the control came after)
	OXTGroup *t_group = nullptr;
	if (p_group != 0)
	{
		OXTObjptr *t_ptr = objptrs;
		do
		{
			if (t_ptr->getref() != p_control)
				t_group = findgroup(t_ptr->getref(), p_group);
			t_ptr = t_ptr->next();
		}
		while (t_group == nullptr && t_ptr != objptrs);
	}

	// The one that comes after it, or none
	OXTControl *t_next = nullptr;
	if (t_group != nullptr)
	{
		OXTControl *t_controls = t_group->getcontrols();
		if (t_previous == t_group)
			t_next = t_controls;
		else if (t_previous != nullptr && t_controls != nullptr)
		{
			OXTControl *t_control = t_controls;
			do
			{
				if (getstack()->isingroup(t_previous, t_control))
				{
					if (t_control->next() != t_controls)
						t_next = t_control->next();
					break;
				}
				t_control = t_control->next();
			}
			while (t_control != t_controls);
		}
	}
	else if (t_previous_ptr != nullptr)
		t_next = t_previous_ptr->next()->getref();
	else if (p_layer <= 1)
		t_next = objptrs->getref();

	if (t_group != nullptr || (t_next != nullptr && t_next != p_control))
	{
		relayercontrol_remove(p_control);
		if (t_group == nullptr)
			relayercontrol_insert(p_control, t_next);
		else
		{
			t_group->relayercontrol_insert(p_control, t_next);
			// (A group that is on several cards can be open when this one is not)
			uint2 t_opened;
			for (t_opened = opened; t_opened < t_group->getopened(); t_opened++)
				p_control->open();
			for (; t_opened > t_group->getopened(); t_opened--)
				p_control->close();
		}
	}

	if (opened && getstack() == OXTInputGetMouseStack()
	        && OXTU_point_in_rect(p_control->getrect(), OXTInputGetMouseX(), OXTInputGetMouseY()))
		mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
}

////////////////////////////////////////////////////////////////////////////////

struct ViewportChangedVisitor: public OXTObjectVisitor
{
	OXTRectangle m_viewport_rect;

	ViewportChangedVisitor(const OXTRectangle &p_viewport_rect)
		: m_viewport_rect(p_viewport_rect)
	{
	}

	bool OnObject(OXTObject *p_object)
	{
		p_object->viewportgeometrychanged(m_viewport_rect);
		return true;
	}
};

void OXTCard::geometrychanged(const OXTRectangle &p_rect)
{
	OXTObject::geometrychanged(p_rect);

	// notify children of viewport change
	ViewportChangedVisitor t_visitor(p_rect);
	visit_children(kOXTObjectVisitorHeirarchical, 0, &t_visitor);
}

////////////////////////////////////////////////////////////////////////////////

void OXTCard::installaccels(OXTStack *stack)
{
	clean();
	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
			tptr->getref()->installaccels(stack);
			tptr = tptr->next();
		}
		while (tptr != objptrs);
		if (!opened)
			clear();
	}
}

void OXTCard::removeaccels(OXTStack *stack)
{
	clean();
	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
			tptr->getref()->removeaccels(stack);
			tptr = tptr->next();
		}
		while (tptr != objptrs);
		if (!opened)
			clear();
	}
}

void OXTCard::resize(uint2 width, uint2 height)
{
	rect.x = rect.y = 0;
	rect.width = width;
	rect.height = height;

	geometrychanged(rect);
}

OXTImage *OXTCard::createimage()
{
	OXTTemplatesGetImage()->setrect(rect);
	OXTImage *iptr = new (nothrow) OXTImage(*OXTTemplatesGetImage());
	// Assign a proper ID so the OXTObjptr can resolve this image after
	// card close/reopen (clearref() nulls the pointer; getref() re-binds
	// by ID — without an ID the image is permanently lost on navigation).
	iptr->setid(getstack()->newid());
	getstack()->appendcontrol(iptr);
	mfocused = newcontrol(iptr, False);
	return iptr;
}

Boolean OXTCard::removecontrol(OXTControl *cptr, Boolean needredraw, Boolean cf)
{
	removedcontrol = NULL;
	if (objptrs == NULL || cptr == NULL)
		return False;

	OXTStack *t_stack;
	t_stack = getstack();

	OXTObjptr *optr = objptrs;
	do
	{
		if (optr->getref() == cptr)
		{
			// (Without cf, clearfocus() is called when the control has its new place. Nothing
			// is sent before that)
			if (cf)
				clearfocus(optr, NULL);
			else
				removedcontrol = optr;

			// Remove the control from the card and close it.
			optr->remove(objptrs);
			delete optr;
			m_places_deleted++;
            
            // MW-2011-08-19: [[ Layers ]] Notify the stack that a layer has been removed.
            layer_removed(cptr);
            
			if (opened)
			{
				// (A handler of selectedObjectChanged may delete the stack)
				OXTObjectKeeper t_keeper(t_stack);
				cptr->close();
				cptr->setparent(t_stack);
			}

			return True;
		}
		optr = optr->next();
	}
	while (optr != objptrs);

	return False;
}

void OXTCard::takecontrol(OXTControl *p_control)
{
	OXTCard *t_card = p_control->getcard(obj_id);
	p_control->getstack()->appendcontrol(p_control);
	t_card->newcontrol(p_control, True);
}

bool OXTCard::dropcontrol(OXTControl *p_control)
{
	if (!removecontrol(p_control, False, True))
		return false;
	// (A handler of selectedObjectChanged may have deleted it)
	if (p_control->isdeleted())
		return false;
	p_control->removereferences();
	p_control->getstack()->removecontrol(p_control);
	return true;
}

// The texts that fields have for each card, and the hilites that buttons have for it, are kept
// by the card's id.
void OXTCard::idchanges(uint4 p_new_id)
{
	OXTCdataSetCard(getstack(), obj_id, p_new_id);
}

void OXTCard::erasefocus(OXTObject *p_object)
{
	OXTObjptr *optr = objptrs;
	do
	{
		if (optr->getref() == p_object)
		{
			clearfocus(optr, NULL);
			break;
		}

		optr = optr->next();
	}
	while (optr != objptrs);
}

void OXTCard::removeshared(OXTControl *p_control)
{
	if (p_control->gettype() != CT_GROUP || !static_cast<OXTGroup *>(p_control)->isshared() || !checkid(p_control->getid()))
		return;
	if (!opened || !removecontrol(p_control, False, True))
		removeid(p_control->getid());
}

OXTObjptr *OXTCard::newcontrol(OXTControl *cptr, Boolean needredraw)
{
	removeshared(cptr);
	cptr->setparent(this);

	OXTObjptr *newptr = new (nothrow) OXTObjptr;
	newptr->setparent(this);
	newptr->setref(cptr);
	newptr->appendto(objptrs);

	// OXT-Beyond: 'makegroup' puts a group back to the layer that it has here
	if (cptr->gettype() == CT_GROUP)
		static_cast<OXTGroup *>(cptr)->savenumber();

	// MW-2011-08-19: [[ Layers ]] Notify the stack that a layer may have ben inserted.
	layer_added(cptr);

	if (opened)
		cptr->open();
	
	return newptr;
}

void OXTCard::removeid(uint4 controlid)
{
	if (objptrs == NULL)
		return;
	OXTObjptr *optr = objptrs;
	do
	{
		if (optr->getid() == controlid)
		{
			deleteplace(optr);
			return;
		}
		optr = optr->next();
	}
	while (optr != objptrs);
}

Boolean OXTCard::find(OXTExecContext &ctxt, Find_mode mode, OXTStringRef tofind,
                     Boolean firstcard, Boolean firstword)
{
	if (flags & F_C_DONT_SEARCH)
		return False;
	
	clean();
	
	if (objptrs == NULL)
		return False;
	
	uint2 nfields;
	count(CT_FIELD, CT_UNDEFINED, NULL, nfields, False);
	uint2 i;
	for (i = 0 ; i < nfields ; i++)
	{
		OXTObjptr *optr = objptrs;
		uint2 num = i;
		do
		{
			OXTControl *cptr = optr->getref();
			OXTField *fptr = (OXTField *)cptr->findnum(CT_FIELD, num);
			if (fptr != NULL && (!firstcard || fptr == OXTField::getfound()))
			{
				OXTObject *gptr = fptr->getparent();
				while (gptr->gettype() == CT_GROUP)
				{
					if (gptr->getflag(F_G_DONT_SEARCH))
					{
						fptr = NULL;
						break;
					}
					gptr = gptr->getparent();
				}
				firstcard = False;
				if (fptr != NULL && fptr->find(ctxt, obj_id, mode, tofind, firstword))
					return True;
				else
					break;
			}
			optr = optr->next();
		}
		while (optr != objptrs);
	}
	if (!opened)
		clear();
	return False;
}

void OXTCard::setmark(Boolean newstate)
{
	if (newstate)
		flags |= F_MARKED;
	else
		flags &= ~F_MARKED;
}

bool OXTCard::selectedbutton(integer_t p_family, bool p_background, OXTStringRef& r_string)
{
	Chunk_term ptype = p_background ? CT_BACKGROUND : CT_CARD;
	integer_t i = 1;
	OXTButton *bptr;
	while (nil != (bptr = (OXTButton *)getnumberedchild(i, CT_BUTTON, ptype)))
	{
		if (bptr->getfamily() == p_family && !(bptr->gethilite(obj_id).isFalse()))
		{
			uint2 bnum = 0;
			getcard()->count(CT_BUTTON, ptype, bptr, bnum, True);
			return OXTStringFormat(r_string, p_background ? "bkgnd button %d" : "card button %d", bnum);
		}
		i++;
	}
	r_string = OXTValueRetain(kOXTEmptyString);
	return true;
}

void OXTCard::freedefbutton(OXTButton *btn)
{
	if (defbutton == btn)
		defbutton = NULL;
		
  // MW-2005-09-27: If we don't unset the odefbutton we end up with a crash periodically.
	if (odefbutton == btn)
		odefbutton = NULL;
}

OXTRectangle OXTCard::computecrect()
{
	OXTRectangle minrect;
	OXTU_set_rect(minrect, rect.width >> 1,  rect.height >> 1, 0, 0);
	if (objptrs != NULL)
	{
		OXTObjptr *optr = objptrs;
		do
		{
			if (optr->getref()->isvisible())
			{
				if (minrect.width == 0)
					minrect = optr->getref()->getrect();
				else
					minrect = OXTU_union_rect(optr->getref()->getrect(), minrect);
			}
			optr = optr->next();
		}
		while (optr != objptrs);
	}
	return minrect;
}

// The frame that is dragged with the pointer tool had one rect and has another now: these controls
// of the card, or of a group on it, are selected if they have come into it, and are not any more if
// they are out of it. A handler of the messages about that can delete them, and when it leaves the
// card, that is all.
void OXTCard::updateselection(const std::vector<OXTControlHandle>& p_controls,
                             const OXTRectangle &oldrect, const OXTRectangle &p_selrect)
{
	for (size_t i = 0; i < p_controls.size() && opened; i++)
		if (p_controls[i].IsValid())
			updateselection(p_controls[i], oldrect, p_selrect);
}

void OXTCard::updateselection(OXTControl *cptr, const OXTRectangle &oldrect,
                             const OXTRectangle &p_selrect)
{
	// MW-2008-01-30: [[ Bug 5749 ]] Make sure we check to see if the object is
	//   selectable - this will recurse up the object tree as necessary.
	if (!cptr -> isselectable()
	        && (!OXTInterfaceControlSettings() . select_grouped_controls || cptr->gettype() != CT_GROUP))
		return;
	
	// MW-2008-12-04: [[ Bug ]] Make sure we honour group-local selectGrouped for
	//   select-tool drags
	if (OXTInterfaceControlSettings() . select_grouped_controls && cptr->gettype() == CT_GROUP)
	{
        OXTGroup *gptr = OXTObjectCast<OXTGroup>(cptr);

		if (gptr->getcontrols() != NULL && gptr->getflag(F_VISIBLE) && !gptr->getflag(F_SELECT_GROUP))
		{
			OXTRectangle t_group_rect;
			t_group_rect = gptr -> getrect();
			
			OXTRectangle t_group_oldrect;
			t_group_oldrect = OXTU_intersect_rect(oldrect, t_group_rect);
			
			OXTRectangle t_group_selrect;
			t_group_selrect = OXTU_intersect_rect(p_selrect, t_group_rect);
			
			std::vector<OXTControlHandle> t_controls;
			cptr = gptr->getcontrols();
			do
			{
			    OXTRectangle t_rect;
			    t_rect = cptr -> getrect();
			    if (OXTU_line_intersect_rect(t_group_rect, t_rect))
					t_controls.push_back(cptr->GetHandle());
			    
			    cptr = cptr->next();
			}
			while (cptr != gptr->getcontrols());
			updateselection(t_controls, t_group_oldrect, t_group_selrect);
		}
	}
	else
	{
		Boolean was, is;
		if (OXTInterfaceControlSettings() . select_intersecting)
		{
            was = cptr->maskrect(oldrect);
            is = cptr->maskrect(p_selrect);

            // AL-2015-10-07:: [[ External Handles ]] If either dimension is 0,
            //  recheck the selection intersect
            OXTRectangle t_rect;
            t_rect = cptr -> getrect();

            if (t_rect . width == 0 || t_rect . height == 0)
            {
                if (!was)
                    was = OXTU_line_intersect_rect(oldrect, t_rect);
                
                if (!is)
                    is = OXTU_line_intersect_rect(p_selrect, t_rect);
            }
		}
		else
		{
			was = OXTU_rect_in_rect(cptr->getrect(), oldrect);
			is = OXTU_rect_in_rect(cptr->getrect(), p_selrect);
		}
		if (is != was)
		{
			if (is)
				OXTSelectedObjectsAdd(cptr);
			else
				OXTSelectedObjectsRemove(cptr);
			
			// MM-2012-11-05: [[ Object selection started/ended message ]]
			if (!m_selecting_objects && !isdeleted())
			{
				m_selecting_objects = true;
				message(OXTM_object_selection_started);
			}
		}
	}
}

void OXTCard::drawcardborder(OXTDC *dc, const OXTRectangle &dirty)
{
	int2 bwidth;
	if (IsMacLF()
	        && getstack()->getmode() >= WM_PULLDOWN
	        && getstack()->getmode() <= WM_CASCADE)
		bwidth = 3;
	else
		bwidth = borderwidth;

	if (flags & F_SHOW_BORDER && dc -> gettype() != CONTEXT_TYPE_PRINTER
	        && (dirty.x < bwidth || dirty.y < bwidth
	            || dirty.x + dirty.width >= rect.width - bwidth
	            || dirty.y + dirty.height >= rect.height - bwidth))
	{
		dc->save();
		dc->cliprect(dirty);
		
		if (flags & F_3D)
			draw3d(dc, rect, ETCH_RAISED, borderwidth);
		else if (bwidth == 3)
		{
			rect.width--;
			rect.height--;
			drawborder(dc, rect, borderwidth);
			rect.width++;
			rect.height++;
			OXTPoint p[3];
			p[0].x = p[1].x = 1;
			p[2].x = rect.width - 3;
			p[0].y = rect.height - 3;
			p[1].y = p[2].y = 1;
			dc->setforeground(dc->getwhite());
			dc->drawlines(p, 3);
			p[0].x = 2;
			p[1].x = p[2].x = rect.width - 3;
			p[0].y = p[1].y = rect.height - 3;
			p[2].y = 2;
			dc->setforeground(dc->getgray());
			dc->drawlines(p, 3);
			p[0].x = 2;
			p[1].x = p[2].x = rect.width - 1;
			p[0].y = p[1].y = rect.height - 1;
			p[2].y = 2;
			dc->setforeground(maccolors[MAC_SHADOW]);
			dc->drawlines(p, 3);
		}
		else
			drawborder(dc, rect, borderwidth);
		
		dc->restore();
	}
}


//-----------------------------------------------------------------------------
//  Redraw Management

// IM-2013-09-13: [[ RefactorGraphics ]] Factor out card background drawing to separate method
void OXTCard::drawbackground(OXTContext *p_context, const OXTRectangle &p_dirty)
{
	if (OXTThemeGetCurrent() != nil && getstack() -> ismetal() && OXTThemeGetCurrent() -> drawmetalbackground(p_context, p_dirty, rect, parent))
		return;
	
	// IM-2013-09-13: [[ RefactorGraphics ]] [[ Bug 11175 ]] Rework card background drawing to handle transparent background patterns
	// transparent backgrounds will now draw on top of the stack background, which in turn draws on top of solid black if transparent
	OXTColor color;
	OXTPatternRef t_pattern = nil;
	int2 x, y;
	
	OXTPatternRef t_stack_pattern = nil;
	int16_t t_stack_x, t_stack_y;
	
	Window_mode wm = getstack()->getmode();
	
	Boolean t_hilite;
	t_hilite = OXTThemeGetLook() == LF_WIN95 && (wm == WM_COMBO || wm == WM_OPTION);
	
	bool t_opaque;
	t_opaque = getforecolor(DI_BACK, False, t_hilite, color, t_pattern, x, y, p_context -> gettype(), this) || OXTPatternIsOpaque(t_pattern);
	
	// OXT-Beyond: a pattern whose image is missing isn't drawn, and no color comes with it. So
	// the background is the stack's then, and that of a stack is the color that it has without
	// its pattern. (The color was one that nothing had set, and could be another one each time.)
	bool t_missing;
	t_missing = !t_opaque && t_pattern == nil;
	
	// If the card background is a pattern with transparency, then draw the stack background first
	if (!t_opaque)
	{
		t_opaque = parent->getforecolor(DI_BACK, False, t_hilite, color, t_stack_pattern, t_stack_x, t_stack_y, p_context -> gettype(), parent) || OXTPatternIsOpaque(t_stack_pattern);
		if (!t_opaque && t_stack_pattern == nil)
			t_opaque = parent->getforecolor(DI_BACK, False, t_hilite, color, t_stack_pattern, t_stack_x, t_stack_y, p_context -> gettype(), parent, false, true) || OXTPatternIsOpaque(t_stack_pattern);
		
		// And if the stack background is a pattern with transparency, then fill with black first
		if (!t_opaque)
		{
			p_context->setforeground(p_context->getblack());
			p_context->setfillstyle(FillSolid, nil, 0, 0);
			p_context->fillrect(p_dirty);
		}
		
		if (t_stack_pattern != nil)
			p_context->setfillstyle(FillTiled, t_stack_pattern, t_stack_x, t_stack_y);
		else
		{
			p_context->setforeground(color);
			p_context->setfillstyle(FillSolid, nil, 0, 0);
		}
		
		p_context->fillrect(p_dirty);
	}
	
	if (t_missing)
		return;
	
	if (t_pattern != nil)
		p_context->setfillstyle(FillTiled, t_pattern, x, y);
	else
	{
		p_context->setforeground(color);
		p_context->setfillstyle(FillSolid, nil, 0, 0);
	}
	
	p_context->fillrect(p_dirty);
}

/* The card's drawselection method first renders the selections of all children
 * and then renders the marquee. */
void OXTCard::drawselection(OXTContext *p_context, const OXTRectangle& p_dirty)
{
    OXTObjptr *tptr = objptrs;
    if (tptr == nil)
        return;

    do
    {
        OXTControl *t_control = tptr->getref();
        if (t_control != nullptr &&
            t_control->getopened() != 0 &&
            (t_control->getflag(F_VISIBLE) || showinvisible()))
        {
            t_control->drawselection(p_context, p_dirty);
        }
            
        tptr = tptr->next();
    }
    while (tptr != objptrs);
    
    if (getstate(CS_SIZE))
    {
        drawmarquee(p_context, selrect);
    }
}

void OXTCard::draw(OXTDC *dc, const OXTRectangle& dirty, bool p_isolated)
{
	bool t_draw_cardborder;
	t_draw_cardborder = true;

	// MW-2011-09-23: If we are a menuwindow, then draw a themed menu background
	//   otherwise fill a metal background, otherwise fill with background color.
	if (OXTThemeGetCurrent() != nil && getstack() -> menuwindow &&
		OXTThemeGetCurrent() -> drawmenubackground(dc, dirty, getrect(), true))
		t_draw_cardborder = false;
	else
		drawbackground(dc, dirty);

	if (objptrs != NULL)
	{
		OXTObjptr *tptr = objptrs;
		do
		{
            OXTControl *t_control = tptr->getref();
            if (t_control != nullptr)
                t_control->redraw(dc, dirty);
			tptr = tptr->next();
		}
		while (tptr != objptrs);
	}

	dc -> setopacity(255);
	dc -> setfunction(GXcopy);

	if (t_draw_cardborder)
		drawcardborder(dc, dirty);
	
    drawselection(dc, dirty);
}

void OXTCard::drawsnapshot(OXTDC *dc, const OXTRectangle& p_rect)
{
	draw(dc, p_rect, true);
}

OXTObject *OXTCard::hittest(int32_t x, int32_t y)
{
	if (objptrs != nil)
	{
		OXTObjptr *tptr = objptrs->prev();
		do
		{
			OXTObject *t_object;
			t_object = tptr -> getref() -> hittest(x, y);
			if (t_object != nil)
				return t_object;
			
			tptr = tptr -> prev();
		}
		while(tptr != objptrs -> prev());
	}

	return this;
}

// MW-2011-09-20: [[ Collision ]] The card's shape is its rect.
bool OXTCard::lockshape(OXTObjectShape& r_shape)
{
	r_shape . type = kOXTObjectShapeRectangle;
	
	// Object shapes are in card-relative co-ords.
	r_shape . bounds = getrect();
	r_shape . rectangle = r_shape . bounds;
	
	return true;
}

void OXTCard::unlockshape(OXTObjectShape& p_shape)
{
}

// MW-2012-02-14: [[ FontRefs ]] Update the card's font and then (if necessary) recurse
//   through all controls to do the same.
bool OXTCard::recomputefonts(OXTFontRef p_parent_font, bool p_force)
{
	// First update the font referenced by the card object. If this doesn't change
	// then none of the card's children will have either.
	if (!OXTObject::recomputefonts(p_parent_font, p_force))
		return false;

	// Now iterate through all objects on the card, keeping track of whether any
	// children's fonts changed.
	bool t_changed;
	t_changed = false;

	if (objptrs != NULL)
	{
		OXTObjptr *t_objptr;
		t_objptr = objptrs;
		do
		{
			if (t_objptr -> getref() -> recomputefonts(m_font, p_force))
				t_changed = true;
			t_objptr = t_objptr -> next();
		}
		while (t_objptr != objptrs);
	}

	// Return whether anything changed (the card's font has no effect other than
	// to be provided to children).
	return t_changed;
}

void OXTCard::scheduledelete(bool p_is_child)
{
    OXTObject::scheduledelete(p_is_child);
    
    /* No need to recurse through children, as they are scheduled for
     * deletion in ::del */
}

OXTPlatformControlType OXTCard::getcontroltype()
{
    OXTPlatformControlType t_type;
    t_type = OXTObject::getcontroltype();
    
    if (t_type != kOXTPlatformControlTypeGeneric)
        return t_type;
    else
        return kOXTPlatformControlTypeWindow;
}

OXTPlatformControlPart OXTCard::getcontrolsubpart()
{
    return kOXTPlatformControlPartNone;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: All that these two do about the tilecache is to make sure that the control is
// a new layer in the next frame, and no layer until then. What was cached for the place where
// it is now, or was before, goes when that frame is put together.

void OXTCard::layer_added(OXTControl *p_control)
{
	layer_dirtyrect(p_control -> geteffectiverect());

	p_control -> layer_resetattrs();

	// Without a tilecache, all layers are static.
	if (getstack() -> view_gettilecache() != nil)
		p_control -> layer_computeattrs(true);
}

void OXTCard::layer_removed(OXTControl *p_control)
{
	layer_dirtyrect(p_control -> geteffectiverect());

	p_control -> layer_resetattrs();
}

void OXTCard::layer_setviewport(int32_t p_x, int32_t p_y, int32_t p_width, int32_t p_height)
{
	// Get the current rect, before updating it.
	OXTRectangle t_old_rect;
	t_old_rect = rect;
	
	// Update the rect.
	resize(p_width, p_height);
	
	// Add the rects to the update region.

	// MW-2012-05-01: [[ Bug 10157 ]] If the card has a border then add the whole card
	//   rect to the update region; otherwise just add the exposed rects.
	if (!getflag(F_SHOW_BORDER))
	{
	if (p_width > t_old_rect.width)
		layer_dirtyrect(OXTU_make_rect(t_old_rect.width, 0, p_width - t_old_rect.width, p_height));
	if (p_height > t_old_rect.height)
		layer_dirtyrect(OXTU_make_rect(0, t_old_rect.height, p_width, p_height - t_old_rect.height));
}
	else
		layer_dirtyrect(rect);
}
