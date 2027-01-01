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


#include "handler.h"
#include "hndlrlst.h"
#include "sellst.h"
#include "stack.h"
#include "group.h"
#include "card.h"
#include "card-host.h"
#include "cdata.h"
#include "button.h"
#include "scrolbar.h"
#include "graphic.h"
#include "eps.h"
#include "image.h"
#include "field.h"
#include "magnify.h"
#include "cpalette.h"
#include "player.h"
#include "oxterror.h"
#include "util.h"
#include "font.h"
#include "redraw.h"
#include "widget.h"

#include "oxttheme.h"
#include "globals.h"
#include "inputstate.h"
#include "menustate.h"
#include "dragdrop.h"
#include "templateobjects.h"
#include "interface-settings.h"
#include "scrollmessages.h"

#include "context.h"
#include "exec.h"
#include "nomemory.h"


uint2 OXTGroup::labeloffset = 6;

////////////////////////////////////////////////////////////////////////////////

OXTGroup::OXTGroup() :
  OXTControl(),
  controls(NULL),
  kfocused(NULL),
  oldkfocused(NULL),
  newkfocused(NULL),
  vscrollbar(NULL),
  hscrollbar(NULL),
  scrollx(0),
  scrolly(0),
  scrollbarwidth(OXTscrollbarwidth),
  label(OXTValueRetain(kOXTEmptyString)),
  minrect(OXTU_make_rect(0, 0, 0, 0)),
  number(MAXUINT2),
  mgrabbed(False),
  m_updates_locked(false),
  m_clips_to_rect(false)
{
	flags |= F_TRAVERSAL_ON | F_RADIO_BEHAVIOR | F_GROUP_ONLY;
	flags &= ~(F_SHOW_BORDER | F_OPAQUE);
    leftmargin = rightmargin = topmargin = bottommargin = defaultmargin;
}

OXTGroup::OXTGroup(const OXTGroup &gref, bool p_copy_ids) :
  OXTControl(gref),
  controls(NULL),
  kfocused(NULL),
  oldkfocused(NULL),
  newkfocused(NULL),
  vscrollbar(NULL),
  hscrollbar(NULL),
  scrollx(gref.scrollx),
  scrolly(gref.scrolly),
  scrollbarwidth(gref.scrollbarwidth),
  label(OXTValueRetain(gref.label)),
  minrect(gref.minrect),
  number(MAXUINT2),
  mgrabbed(False),
  m_updates_locked(false),
  m_clips_to_rect(gref.m_clips_to_rect)
{
    // Copy the controls
	if (gref.controls != NULL)
	{
		OXTControl *optr = gref.controls;
		do
		{
			// MW-2011-08-08: If we need to copy ids, then we must use 'doclone'
			//   and set id appropriately.
			OXTControl *newcontrol;
			if (optr -> gettype() == CT_GROUP && p_copy_ids)
			{
				OXTGroup *t_group;
				t_group = (OXTGroup *)optr;
				newcontrol = t_group -> doclone(False, OP_NONE, true, false);
			}
			else
				newcontrol = optr -> clone(False, OP_NONE, false);

			if (p_copy_ids)
				newcontrol -> setid(optr -> getid());

			newcontrol->appendto(controls);
			newcontrol->setparent(this);
			optr = optr->next();
		}
		while (optr != gref.controls);
	}

    // Copy the vertical scrollbar
	if (gref.vscrollbar != NULL)
	{
		vscrollbar = new (nothrow) OXTScrollbar(*gref.vscrollbar);
		vscrollbar->setparent(this);
		vscrollbar->allowmessages(False);
		vscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
		vscrollbar->setembedded();
	}

    // Copy the horizontal scrollbar
	if (gref.hscrollbar != NULL)
	{
		hscrollbar = new (nothrow) OXTScrollbar(*gref.hscrollbar);
		hscrollbar->setparent(this);
		hscrollbar->allowmessages(False);
		hscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
		hscrollbar->setembedded();
	}
}

OXTGroup::~OXTGroup()
{
	OXTValueRelease(label);
	while (controls != NULL)
	{
		OXTControl *cptr = controls->remove
		                  (controls);
		delete cptr;
	}
	delete vscrollbar;
	delete hscrollbar;
}

Chunk_term OXTGroup::gettype() const
{
	return CT_GROUP;
}

const char *OXTGroup::gettypestring()
{
	return OXTgroupstring;
}

bool OXTGroup::visit_self(OXTObjectVisitor* p_visitor)
{
	return p_visitor -> OnGroup(this);
}

bool OXTGroup::visit_children(OXTObjectVisitorOptions p_options, uint32_t p_part, OXTObjectVisitor* p_visitor)
{
	bool t_continue;
	t_continue = true;

	if (t_continue && controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			t_continue = cptr -> visit(p_options, p_part, p_visitor);
			cptr = cptr->next();
		}
		while(t_continue && cptr != controls);
	}

	return t_continue;
}

void OXTGroup::toolchanged(Tool p_new_tool)
{
	OXTControl::toolchanged(p_new_tool);
	if (controls != nil)
	{
		OXTControl *t_ctrl;
		t_ctrl = controls;
		do
		{
			t_ctrl->toolchanged(p_new_tool);
			t_ctrl = t_ctrl->next();
		}
		while (t_ctrl != controls);
	}
}

void OXTGroup::OnViewTransformChanged()
{
	OXTControl::OnViewTransformChanged();
	if (controls != nil)
	{
		OXTControl *t_ctrl;
		t_ctrl = controls;
		do
		{
			t_ctrl->OnViewTransformChanged();
			t_ctrl = t_ctrl->next();
		}
		while (t_ctrl != controls);
	}
}

void OXTGroup::OnAttach()
{
	OXTControl::OnAttach();
	if (controls != nil)
	{
		OXTControl *t_ctrl;
		t_ctrl = controls;
		do
		{
			t_ctrl->OnAttach();
			t_ctrl = t_ctrl->next();
		}
		while (t_ctrl != controls);
	}
}

void OXTGroup::OnDetach()
{
	if (controls != nil)
	{
		OXTControl *t_ctrl;
		t_ctrl = controls;
		do
		{
			t_ctrl->OnDetach();
			t_ctrl = t_ctrl->next();
		}
		while (t_ctrl != controls);
	}
	OXTControl::OnDetach();
}

OXTRectangle OXTGroup::getviewportgeometry()
{
	OXTRectangle t_viewport;
	t_viewport = getrect();

	OXTObject *t_parent;
	t_parent = getparent();
	if (t_parent != nil && t_parent->gettype() == CT_GROUP)
		t_viewport = OXTU_intersect_rect(t_viewport, ((OXTGroup*)t_parent)->getviewportgeometry());

	return t_viewport;
}

void OXTGroup::geometrychanged(const OXTRectangle &p_rect)
{
	OXTControl::geometrychanged(p_rect);
	viewportgeometrychanged(getviewportgeometry());
}

void OXTGroup::viewportgeometrychanged(const OXTRectangle &p_rect)
{
    OXTControl::viewportgeometrychanged(p_rect);

	OXTRectangle t_viewport;
	t_viewport = OXTU_intersect_rect(p_rect, getrect());

	if (controls != nil)
	{
		OXTControl *t_control = controls;
		do
		{
			t_control->viewportgeometrychanged(t_viewport);
			t_control = t_control->next();
		}
		while (t_control != controls);
	}
}

void OXTGroup::open()
{
	OXTScrollMessagesWait t_wait;

	OXTControl::open();
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			// (A shared group that relayer has put in here may have been on another card)
			if (cptr->gettype() == CT_GROUP)
				cptr->setparent(this);
			cptr->open();
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	if (hscrollbar != NULL)
	{
		hscrollbar->open();
		scrollbarwidth = hscrollbar->getrect().height;
	}
	if (vscrollbar != NULL)
	{
		vscrollbar->open();
		scrollbarwidth = vscrollbar->getrect().width;
	}
	if (opened == 1)
	{
		mgrabbed = False;
		newkfocused = oldkfocused = kfocused = NULL;
		computeminrect(False);
		setsbrects();
	}
}

void OXTGroup::close()
{
	if (!opened)
		return;
	OXTSelectedObjectsClosing t_closing;
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->close();
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	if (vscrollbar != NULL)
		vscrollbar->close();
	if (hscrollbar != NULL)
		hscrollbar->close();
	OXTControl::close();
}

void OXTGroup::kfocus()
{
	if (!(state & CS_KFOCUSED))
	{
		if (oldkfocused != NULL)
		{
			kfocused = oldkfocused;
			state |= CS_KFOCUSED;
			kfocused->kfocus();
		}
		else
		{
			// (A handler of what this sends may delete the group)
			OXTObjectKeeper t_keeper(this);
			if (!kfocusnext(True) && !isdeleted())
				getcard()->kfocusnext(False);
		}
	}
}

Boolean OXTGroup::kfocusnext(Boolean top)
{
	if ((state & CS_KFOCUSED && flags & F_TAB_GROUP_BEHAVIOR)
	        || !(flags & F_TRAVERSAL_ON) || !(flags & F_VISIBLE || showinvisible()))
		return False;
	if (newkfocused != NULL)
	{
		kfocused = newkfocused;
		return True;
	}
	OXTControl *startptr;
	if (top || kfocused == NULL)
		startptr = controls;
	else
		startptr = kfocused;
	return movefocus(startptr, true, top);
}

Boolean OXTGroup::kfocusprev(Boolean bottom)
{
	if ((state & CS_KFOCUSED && flags & F_TAB_GROUP_BEHAVIOR)
	        || !(flags & F_TRAVERSAL_ON) || !(flags & F_VISIBLE || showinvisible()))
		return False;
	OXTControl *startptr = NULL;
	// MW-2005-07-18: [[Bug 2923]] Crash when tabbing backwards
	//   This is caused by calling 'prev' on a potentially NULL pointer.
	if (bottom || kfocused == NULL)
		startptr = (controls == NULL ? NULL : controls->prev());
	else
		startptr = kfocused;
	return movefocus(startptr, false, bottom);
}

bool OXTGroup::holds(const OXTControlHandle& p_control) const
{
	return p_control.IsValid() && p_control->getparent() == this;
}

bool OXTGroup::losefocus(void)
{
	OXTControl *t_control = kfocused;
	kfocused = NULL;
	t_control->kunfocus();
	return kfocused == NULL;
}

OXTControl *OXTGroup::getfocustarget(OXTControl *p_control)
{
	while (p_control->gettype() == CT_GROUP)
	{
		OXTGroup *t_group = static_cast<OXTGroup *>(p_control);
		OXTControl *t_next = t_group->kfocused != NULL ? t_group->kfocused : t_group->oldkfocused;
		if (t_next == NULL)
			break;
		p_control = t_next;
	}
	return p_control;
}

Boolean OXTGroup::givefocus(const OXTControlHandle& p_control, bool p_forward)
{
	// (A handler may ungroup the group. The control is on the card itself then)
	OXTControlHandle t_target(getfocustarget(p_control));
	if (holds(p_control))
	{
		if (kfocused == NULL)
		{
			oldkfocused = p_control;
			return True;
		}
		if (p_control.IsBoundTo(kfocused) || !losefocus())
			return True;
		// (The parent of a shared group is the stack when it is not on the card any more)
		if (holds(p_control) && parent->gettype() != CT_STACK)
		{
			kfocused = p_control;
			kfocused->kfocus();

			// MW-2007-07-05: [[ Bug 2065 ]] - Make sure the group is marked as focused if we have focused a control.
			if (p_forward)
				state |= CS_KFOCUSED;
			return True;
		}
		state &= ~CS_KFOCUSED;
		return isungrouped() && t_target.IsValid() && t_target->getcard()->followfocus(t_target);
	}

	// (That was in the messages of a group in this one, which has given it already)
	if (isungrouped() && t_target.IsValid())
		t_target->getcard()->followfocus(t_target);
	return True;
}

Boolean OXTGroup::movefocus(OXTControl *p_start, bool p_forward, Boolean p_from_end)
{
	OXTObjectKeeper t_keeper(this);
	OXTControlHandle t_control(p_start);
	while (holds(t_control))
	{
		// (Only a group that has the keyboard sends something for this question, and it
		// may be gone then)
		OXTControlHandle t_after(p_forward ? t_control->next() : t_control->prev());
		bool t_was_last = t_control.IsBoundTo(p_forward ? controls->prev() : controls);
		bool t_takes = p_forward ? t_control->kfocusnext(p_from_end) : t_control->kfocusprev(p_from_end);
		if (t_takes && t_control.IsValid())
			return givefocus(t_control, p_forward);
		if (holds(t_control))
		{
			if (t_control.IsBoundTo(p_forward ? controls->prev() : controls))
				break;
			t_control = p_forward ? t_control->next() : t_control->prev();
		}
		else
		{
			if (t_was_last)
				break;
			t_control = t_after;
		}
	}
	if (state & CS_KFOCUSED && kfocused != NULL)
	{
		OXTControlHandle t_left(kfocused);
		if (!losefocus())
			return True;
		kfocused = holds(t_left) ? t_left.Get() : NULL;
	}
	return False;
}

void OXTGroup::kunfocus()
{
	if (kfocused != NULL)
	{
		// (A handler of what this sends may delete the control, or the group)
		OXTObjectKeeper t_keeper(this);
		OXTControlHandle t_left(kfocused);
		if (!losefocus())
			return;
		oldkfocused = holds(t_left) ? t_left.Get() : NULL;
	}
	else
		oldkfocused = NULL;
	state &= ~CS_KFOCUSED;
}

Boolean OXTGroup::kdown(OXTStringRef p_string, KeySym key)
{
	if (kfocused == NULL)
		kfocused = oldkfocused;
	if (kfocused == NULL)
		return False;
	// (A handler of what these send may delete the control, or the group)
	OXTObjectKeeper t_keeper(this);
	if (flags & F_TAB_GROUP_BEHAVIOR)
		switch (key)
		{
		case XK_Tab:
			if (OXTInputGetModifiers() & MS_SHIFT)
				getcard()->kfocusprev(False);
			else
				getcard()->kfocusnext(False);
			return True;
		case XK_Right:
		case XK_Down:
			state &= ~CS_KFOCUSED;
			if (!kfocusnext(False))
				kfocusnext(True);
			state |= CS_KFOCUSED;
			return True;
		case XK_Left:
		case XK_Up:
			state &= ~CS_KFOCUSED;
			if (!kfocusprev(False))
				kfocusprev(True);
			state |= CS_KFOCUSED;
			return True;
		default:
			newkfocused = kfocused;
			OXTControlHandle oldfocused(kfocused);
			if (OXTKeptControl(kfocused)->kdown(p_string, key))
			{
				if (holds(oldfocused))
					radio(0, oldfocused);
				newkfocused = NULL;
				return True;
			}
			newkfocused = NULL;
			return False;
		}
	return OXTKeptControl(kfocused)->kdown(p_string, key);
}

Boolean OXTGroup::kup(OXTStringRef p_string, KeySym key)
{
	if (kfocused == NULL)
		return False;
	return OXTKeptControl(kfocused)->kup(p_string, key);
}

void OXTGroup::mdrag(void)
{
	if (!mgrabbed)
		return;

	// MW-2008-02-27: [[ Bug 5968 ]] dragStart sent if click started in scrollbar
	if (getstate(CS_HSCROLL) || getstate(CS_VSCROLL))
		return;

	if (getstack() -> gettool(this) != T_BROWSE)
		return;

	if (mfocused.IsValid())
	{
		OXTKeptControl(mfocused) -> mdrag();
	}
	else
	{
		message(OXTM_drag_start);
		OXTDragDropSetCandidate(this);
	}
}

// Tells the controls of the group where the pointer is, as OXTCard::mfocus_control() does with
// those of the card. A handler of what this sends may delete the control or the group, or take
// the control out of the group.
bool OXTGroup::mfocus_control(int2 x, int2 y, bool p_check_selected)
{
    if (controls == nil)
        return false;
    
    OXTObjectKeeper t_keeper(this);
    OXTControlHandle tptr(controls->prev());
    
    // One was gone when it had been told
    bool t_is_gone = false;
    
    bool t_from_top;
    do
    {
        t_from_top = false;
        
        // Check if any group's child is selected and focused
        if (p_check_selected && tptr -> gettype() == CT_GROUP)
        {
            if (tptr.GetAs<OXTGroup>() -> mfocus_control(x, y, true))
            {
                if (!tptr.IsValid())
                    tptr = nil;
                mfocused = tptr;
                return true;
            }
        }
        
        bool t_focused;
        if (p_check_selected)
        {
            // On the first pass (checking selected objects), just check
            // if the object is selected and the mouse is inside a resize handle.
            t_focused = tptr -> getstate(CS_SELECTED)
                        && tptr -> sizehandles(x, y) != 0;
            
            // Make sure we still call mfocus as it updates the control's stored
            // mouse coordinates
            if (t_focused)
                OXTKeptControl(tptr) -> mfocus(x, y);
        }
        else
        {
            t_focused = OXTKeptControl(tptr) -> mfocus(x, y);
        }
        
        // (When the group is gone, its card looks for another one, if none had the pointer)
        if (isdeleted())
            return t_focused;
        
        if (t_focused)
        {
            // (The pointer is over none when it is gone, until it moves)
            if (!tptr.IsValid())
                tptr = nil;
            Boolean newfocused = tptr != mfocused;
            
            if (newfocused && mfocused.IsValid())
            {
                OXTControl *oldfocused = mfocused;
                mfocused = tptr;
                OXTKeptControl(oldfocused)->munfocus();
                
                // (A handler of mouseLeave may delete the group)
                if (isdeleted())
                    return true;
            }
            else
                mfocused = tptr;
            
            // The widget event manager handles enter/leave itself
            if (newfocused && mfocused.IsValid() &&
                mfocused -> gettype() != CT_GROUP &&
                (OXTDragDropIsTarget() ||
                 mfocused -> gettype() != CT_WIDGET))
            {
                OXTKeptControl(mfocused)->enter();
                
                // MW-2007-10-31: mouseMove sent before mouseEnter - make sure we send an mouseMove
                //   ... and now lets make sure it doesn't crash!
                //   Here mfocused can be NULL if a control was deleted in mfocused -> enter()
                if (!isdeleted() && mfocused.IsValid())
                    OXTKeptControl(mfocused)->mfocus(x, y);
            }
            return true;
        }
        
        // Unset previously focused object.
        if (!p_check_selected && tptr.IsValid() && tptr == mfocused)
        {
            // Use the group's munfocus method if the group has an mfocused control.
            if (mfocused -> gettype() != CT_GROUP
                || mfocused.GetAs<OXTGroup>() -> getmfocused() != nil)
            {
                OXTControl *oldfocused = mfocused;
                mfocused = nullptr;
                OXTKeptControl(oldfocused)->munfocus();
            }
            else
            {
                mfocused.GetAs<OXTGroup>() -> clearmfocus();
                mfocused = nil;
            }
        }
        
        if (isdeleted() || controls == nil)
            return false;
        
        // The others are told once more when it has left the group, but only once: a handler may
        // make a new one each time
        if (!tptr.IsValid() || tptr -> getparent() != this)
        {
            if (t_is_gone)
                return true;
            t_is_gone = true;
            t_from_top = true;
        }
        
        tptr = t_from_top ? controls -> prev() : tptr -> prev();
    }
    while (t_from_top || tptr != controls->prev());
    
    return false;
}

Boolean OXTGroup::mfocus(int2 x, int2 y)
{
	if (!(flags & F_VISIBLE || showinvisible())
	    || (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return False;
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mfocus(x, y);
	if (!(flags & F_VISIBLE || showinvisible()))
	{
		mfocused = nullptr;
		mgrabbed = False;
		return False;
	}
	if (state & CS_MOVE)
		return OXTControl::mfocus(x, y);
	else
		if (getstate(CS_GRAB))
			return OXTControl::mfocus(x, y);
	mx = x;
	my = y;

	// (A handler of what this sends may delete the group)
	OXTObjectKeeper t_keeper(this);

	Tool tool = getstack()->gettool(this);
	if (tool == T_BROWSE || tool == T_POINTER || tool == T_HELP)
	{
		if (mgrabbed && mfocused.IsValid() && OXTKeptControl(mfocused)->mfocus(x, y))
			return True;
		mgrabbed = False;
		if (isdeleted())
			return False;
		if (sbfocus(x, y, hscrollbar, vscrollbar))
		{
			if (mfocused.IsValid())
			{
				OXTKeptControl(mfocused)->munfocus();
				mfocused = nullptr;
			}
			return True;
		}
		bool t_is_over = OXTControl::mfocus(x, y);
		if (isdeleted())
			return False;
		if (t_is_over)
		{
			// MW-2008-01-30: [[ Bug 5832 ]] Previously we would have been immediately
			//   unfocusing the group if there were no controls, this resulted in much
			//   sadness as empty groups wouldn't be resizable :o(
            if (mfocus_control(x, y, false))
                return true;
            
			if (state & CS_SELECTED)
				return True;
		}
		else
			if (mfocused.IsValid())
			{
				OXTControl *oldfocused = mfocused;
				mfocused = nullptr;
				OXTKeptControl(oldfocused)->munfocus();
			}
	}
	else
		return OXTControl::mfocus(x, y);
	return False;
}

void OXTGroup::munfocus()
{
	// (A handler of mouseLeave may delete the group)
	OXTObjectKeeper t_keeper(this);
	mgrabbed = False;
	if (mfocused.IsValid())
	{
		OXTControl *oldfocused = mfocused;
		mfocused = nullptr;
		// IM-2013-08-07: [[ Bug 10671 ]] Release grabbed controls when removing focus
		state &= ~CS_GRAB;
		OXTKeptControl(oldfocused)->munfocus();
	}
	else
	{
		mfocused = nullptr;
		message(OXTM_mouse_leave);
	}
	state &= ~(CS_MFOCUSED | CS_HSCROLL | CS_VSCROLL);
}

// MW-2012-03-01: [[ Bug 10045 ]] Clear the mfocus setting of the group without dispatching
//   'mouse_leave'. This is called by OXTCard::mfocus() to stop mouseLeave being sent twice.
void OXTGroup::clearmfocus(void)
{
	mgrabbed = False;
	mfocused = nil;
	state &= ~(CS_MFOCUSED | CS_HSCROLL | CS_VSCROLL);
}

void OXTGroup::dropmfocus(void)
{
	if (mfocused.IsValid() && mfocused->gettype() == CT_GROUP)
		mfocused.GetAs<OXTGroup>()->dropmfocus();
	clearmfocus();
}

void OXTGroup::holdmfocus(OXTControl *p_control)
{
	if (!mfocused.IsBoundTo(p_control))
	{
		if (mfocused.IsValid() && mfocused->gettype() == CT_GROUP)
			mfocused.GetAs<OXTGroup>()->dropmfocus();
		mfocused = p_control;
	}
	mgrabbed = True;
}

Boolean OXTGroup::mdown(uint2 which)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mdown(which);

	Tool tool = getstack()->gettool(this);
	
    // MW-2014-04-25: [[ Bug 8041 ]] Only handle the group scrollbars in browse mode.
    //   This is consistent with field behavior.
    if (tool == T_BROWSE && sbdown(which, hscrollbar, vscrollbar))
        return True;
    
    if (tool == T_POINTER && (!mfocused.IsValid() || !OXTInterfaceControlSettings() . select_grouped_controls || getflag(F_SELECT_GROUP)))
	{
		if (which == Button1)
		{
			if (state & CS_MFOCUSED)
				return False;
			state |= CS_MFOCUSED;
			start(True);
		}
		else
			message_with_args(OXTM_mouse_down, which);
		return True;
	}
    
	if (!mfocused.IsValid())
		return False;

	// (A handler of what this sends may delete the group)
	OXTObjectKeeper t_keeper(this);
	mgrabbed = True;
	
	// MW-2012-03-15: [[ Bug 10074 ]] If a control's mdown() handler hides the group
	//   then grabbed gets reset causing this method to return false and the parent
	//   to send a message. To solve this we separately store whether the mdown() was
	//   handled or not.
	bool t_handled;
	t_handled = false;
	
	state |= CS_MFOCUSED;
	if (!mfocused.IsValid() || !OXTKeptControl(mfocused)->mdown(which))
	{
		mgrabbed = False;
		state &= ~CS_MFOCUSED;
	}
	else
		t_handled = true;
	
	return t_handled;
}

Boolean OXTGroup::mup(uint2 which, bool p_release)
{
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mup(which, p_release);
	if (state & CS_GRAB)
	{
		state &= ~(CS_GRAB | CS_MFOCUSED);
		mgrabbed = False;
		// OXT-Beyond: a group grabbed from the mouseDown of a menu button in
		// it ("grab me" in the group's script, the press on a popup, option
		// or pulldown menu) has no control under the mouse by the time the
		// button comes up: the menu took the mouse and the card cleared the
		// group's (clearmfocus). The engine crashed here on the nil control,
		// in LiveCode Community 9.6.3 too (openxtalk.org p=9443, p=9448).
		// The grab ends and there is no control to hand the release to.
		// (Nor is there when a handler of mouseMove deletes it)
		if (mfocused.IsValid())
			OXTKeptControl(mfocused)->mfocus(mx, my);
		if (!mfocused.IsValid())
			return True;
		return OXTKeptControl(mfocused)->mup(which, p_release);
	}
	if (sbup(which, hscrollbar, vscrollbar))
		return True;
	Tool tool = getstack()->gettool(this);
	if (tool == T_POINTER && (!mfocused.IsValid() || !OXTInterfaceControlSettings() . select_grouped_controls || getflag(F_SELECT_GROUP)))
	{
		if (which == Button1)
		{
			if (!(state & CS_MFOCUSED))
				return False;
			state &= ~CS_MFOCUSED;
			end(true, p_release);
		}
		else
            if (p_release)
                message_with_args(OXTM_mouse_release, which);
            else
                message_with_args(OXTM_mouse_up, which);
		return True;
	}
	// (A handler of what this sends may delete the group, or the control)
	OXTObjectKeeper t_keeper(this);
	state &= ~CS_MFOCUSED;
	newkfocused = mfocused;
	OXTControlHandle oldfocused = mfocused;
	// MH-2007-03-20: [[ Bug 705 ]] Selecting a radio button using pointer tool unhilites other radio buttons in the group with radiobehavior set.
    // PM-2018-09-21: [[ Bug 9711 ]] Ensure right-clicking on a grouped radio button does not change the hilite of the group
	if (tool != T_POINTER && which == Button1)
		radio(0, oldfocused);
	mgrabbed = False;
	if (!mfocused.IsValid() || OXTKeptControl(mfocused)->mup(which, p_release))
	{
		newkfocused = NULL;
		// MH-2007-03-20: [[ Bug 705 ]] Selecting a radio button using pointer tool unhilites other radio buttons in the group with radiobehavior set.
		if (tool != T_POINTER && oldfocused.IsValid())
			radio(0, oldfocused);
		return True;
	}
	newkfocused = NULL;
	return False;
}


// MW-2010-10-15: [[ Bug 9055 ]] Restructured to mimic mdown behavior in pointer tool mode.
Boolean OXTGroup::doubledown(uint2 which)
{
	if (sbdoubledown(which, hscrollbar, vscrollbar))
		return True;

	Tool tool = getstack() -> gettool(this);
	if (tool == T_POINTER && (!mfocused.IsValid() || !OXTInterfaceControlSettings() . select_grouped_controls || getflag(F_SELECT_GROUP)))
	{
		message_with_args(OXTM_mouse_double_down, which);
		return True;
	}

	if (!mfocused.IsValid())
		return False;

	// (A handler of what this sends may delete the group)
	OXTObjectKeeper t_keeper(this);
	mgrabbed = True;
	// (As in mdown: a handler that hides or deletes what was clicked resets 'mgrabbed', and the
	// card must not get the message once more then)
	bool t_handled = false;
	state |= CS_MFOCUSED;
	if (!mfocused.IsValid() || !OXTKeptControl(mfocused)->doubledown(which))
	{
		mgrabbed = False;
		state &= ~CS_MFOCUSED;
	}
	else
		t_handled = true;

	return t_handled;
}

// MW-2010-10-15: [[ Bug 9055 ]] Restructured to mimic mup behavior in pointer tool mode.
Boolean OXTGroup::doubleup(uint2 which)
{
	if (sbdoubleup(which, hscrollbar, vscrollbar))
		return True;
	
	Tool tool = getstack() -> gettool(this);
	if (tool == T_POINTER && (!mfocused.IsValid() || !OXTInterfaceControlSettings() . select_grouped_controls || getflag(F_SELECT_GROUP)))
	{
		message_with_args(OXTM_mouse_double_up, which);
		return True;
	}

	mgrabbed = False;
	state &= ~CS_MFOCUSED;
	if (!mfocused.IsValid() || OXTKeptControl(mfocused) -> doubleup(which))
		return True;

	return False;
}

uint2 OXTGroup::gettransient(void) const
{
	// OVERRIDE - groups do not have a transient focus border
	return 0;
}

void OXTGroup::applyrect(const OXTRectangle &nrect)
{
	OXTScrollMessagesWait t_wait;

	bool t_size_changed;
	t_size_changed = nrect . width != rect . width || nrect . height != rect . height;

	if (controls != NULL)
		if (state & CS_SIZE ||
		    (rect.x + rect.width == nrect.x + nrect.width &&
		     rect.y + rect.height == nrect.y + nrect.height))
		{
			if (flags & F_HSCROLLBAR || flags & F_VSCROLLBAR)
			{
				scrollx = OXTU_wrapped_sum(scrollx, rect.x - nrect.x);
				scrolly = OXTU_wrapped_sum(scrolly, rect.y - nrect.y);
			}
			rect = nrect;
			setsbrects();
			boundcontrols();
		}
		else
		{
			uint1 oldopen = opened;
			opened = 0;  // suppress all updates and messages
			int4 oldx = scrollx;
			int4 oldy = scrolly;
			hscroll(OXTU_wrapped_difference(0, scrollx), False);
			vscroll(OXTU_wrapped_difference(0, scrolly), False);
			int2 dx = rect.x - nrect.x;
			int2 dy = rect.y - nrect.y;
			
			/* Make sure we update the group rect before the child controls. This
			 * is to ensure any native layers can fetch the correct rect to compute
			 * their relative location. */
			rect = nrect;
			
			OXTControl *cptr = controls;
			do
			{
				OXTRectangle trect = cptr->getrect();
				trect.x -= dx;
				trect.y -= dy;
				cptr->setrect(trect);
				// MM-2012-09-05: [[ Property Listener ]] Resizing a group potentially alters the location of its children.
				cptr -> signallisteners(P_LOCATION);
				cptr = cptr->next();
			}
			while (cptr != controls);
			minrect.x -= dx;
			minrect.y -= dy;
			setsbrects();
			hscroll(oldx, False);
			vscroll(oldy, False);
			resetscrollbars(False);
			opened = oldopen;

			// OXT-Beyond: The scroll is kept within its limits there. Where that changes it,
			// the content has moved in the group too, and what is kept of it does not fit.
			if (scrollx != oldx || scrolly != oldy)
				layer_redrawall();
		}
	else
	{
		rect = nrect;
		setsbrects();
	}
	
	if (!getstate(CS_SENDING_RESIZE) && t_size_changed)
	{
		/* We intentionally don't check the result of sending the
		 * "resizeControl" message, because there's nothing that can
		 * sanely be done with it.  Attempting to handle an error (for
		 * example) causes an engine hang. */
		setstate(True, CS_SENDING_RESIZE);
		conditionalmessage(HH_RESIZE_CONTROL, OXTM_resize_control);
		setstate(False, CS_SENDING_RESIZE);
	}
}

void OXTGroup::removereferences()
{
    if (OXTMenusGetMenubar() == this)
    {
        OXTMenusSetMenubar(nil);
        OXTscreen->updatemenubar(True);
    }
    if (OXTMenusGetDefaultMenubar() == this)
    {
        OXTMenusSetDefaultMenubar(nil);
        OXTscreen->updatemenubar(True);
    }
    if (controls != NULL)
    {
        OXTControl *t_control;
        t_control = controls;
        do
        {   t_control -> removereferences();
            t_control = t_control -> next();
        }
        while(t_control != controls);
    }
    
    OXTObject::removereferences();
}

bool OXTGroup::isdeletable(bool p_check_flag)
{
    if (!parent || getscriptdepth() != 0 ||
        (p_check_flag && getflag(F_G_CANT_DELETE)))
    {
        OXTAutoValueRef t_long_name;
        getnameproperty(P_LONG_NAME, 0, &t_long_name);
        OXTeerror->add(EE_OBJECT_CANTREMOVE, 0, 0, *t_long_name);
        return false;
    }
    
    if (controls != NULL)
    {
        OXTControl *t_control = controls;
        do
        {
            if (!t_control->isdeletable(p_check_flag))
                return false;
            
            t_control = t_control->next();
        }
        while (t_control != controls);
    }
    
    return true;
}

Boolean OXTGroup::del(bool p_check_flag)
{
	if (!isdeletable(p_check_flag))
	    return False;
	
	// (A handler of what this sends may delete the group itself)
	OXTObjectKeeper t_keeper(this);
	endediting();
	if (isdeleted())
		return False;
	
	return OXTControl::del(p_check_flag);
}

void OXTGroup::endediting(void)
{
	getstack()->stopeditof(this);
}

// A shared group is on more cards than its parent, and that need not be the
// one that is open (when it was just placed onto another). But this is the one
// to close it, and none of them may keep it.
void OXTGroup::leavecards(void)
{
	// (What closes with them sends selectedObjectChanged when all of this is done)
	OXTSelectedObjectsClosing t_closing;
	OXTStack *t_stack = getstack();
	if (isshared())
	{
		if (opened != 0 && t_stack->getcurcard()->checkid(obj_id))
			setparent(t_stack->getcurcard());
		t_stack->removefromcards(this, parent->gettype() == CT_CARD ? parent.GetAs<OXTCard>() : nullptr);
	}
	// (The same goes for those that are in it)
	t_stack->removecontentsfromcards(this);
}

void OXTGroup::recompute()
{
	OXTScrollMessagesWait t_wait;

	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->recompute();
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

Boolean OXTGroup::kfocusset(OXTControl *target)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if (cptr->kfocusset(target))
			{
				oldkfocused = cptr;
				return True;
			}
			cptr = cptr->next();
		}
		while (cptr != controls);
		kunfocus();
	}
	return False;
}


OXTControl *OXTGroup::clone(Boolean attach, Object_pos p, bool invisible)
{
	return doclone(attach, p, false, invisible);
}

size_t OXTGroup::getsizeofcopy(size_t& x_largest)
{
	size_t t_size = OXTControl::getsizeofcopy(x_largest);
	if (controls != NULL)
	{
		OXTControl *t_control = controls;
		do
		{
			t_size += t_control -> getsizeofcopy(x_largest);
			t_control = t_control -> next();
		}
		while (t_control != controls);
	}
	return t_size;
}

size_t OXTGroup::getsizeofcarddata(uint4 p_card_id, size_t& x_largest)
{
	size_t t_size = OXTControl::getsizeofcarddata(p_card_id, x_largest);
	if (controls != NULL)
	{
		OXTControl *t_control = controls;
		do
		{
			t_size += t_control -> getsizeofcarddata(p_card_id, x_largest);
			t_control = t_control -> next();
		}
		while (t_control != controls);
	}
	return t_size;
}

OXTControl *OXTGroup::doclone(Boolean attach, Object_pos p, bool p_copy_ids, bool invisible)
{
	OXTGroup *newgroup;
	newgroup = new (nothrow) OXTGroup(*this, p_copy_ids);

	if (attach)
		newgroup->attachnew(p, invisible);
	
	return newgroup;
}

void OXTGroup::attachnew(Object_pos p, bool invisible)
{
	OXTObjectKeeper t_keeper(this);
	OXTStackHandle t_stack = getstack();
	attach(p, invisible);
	if (t_stack.IsValid())
		t_stack->getcard()->message(OXTM_new_background);
}

// MW-2011-08-09: This is called by OXTControl::attach to ensure that all the
//   children of the group have non-zero ids.
void OXTGroup::ensureids(void)
{
	if (controls == NULL)
		return;

	OXTStack *t_stack;
	t_stack = getstack();

	OXTControl *t_control;
	t_control = controls;
	do
	{
		if (t_control -> getid() == 0)
			t_control -> setid(t_stack -> newid());

		if (t_control -> gettype() == CT_GROUP)
			static_cast<OXTGroup *>(t_control) -> ensureids();

		t_control = t_control -> next();
	}
	while(t_control != controls);
}

uint4 OXTGroup::highestid()
{
	uint4 t_highest = 0;
	if (controls == NULL)
		return t_highest;
	OXTControl *t_control = controls;
	do
	{
		t_highest = OXTMax(t_highest, OXTMax(t_control->getid(), t_control->highestid()));
		t_control = t_control->next();
	}
	while (t_control != controls);
	return t_highest;
}

OXTControl *OXTGroup::findnum(Chunk_term type, uint2 &num)
{
	if (type == CT_GROUP || type == CT_LAYER)
		if (num-- == 0)
			return this;
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			OXTControl *foundobj;
			if ((foundobj = cptr->findnum(type, num)) != NULL)
				return foundobj;
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	return NULL;
}

OXTControl *OXTGroup::findname(Chunk_term type, OXTNameRef p_name)
{
	if (type == CT_GROUP || type == CT_LAYER)
		if (OXTU_matchname(p_name, CT_GROUP, getname()))
			return this;
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			OXTControl *foundobj;
			if ((foundobj = cptr->findname(type, p_name)) != NULL)
				return foundobj;
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	return NULL;
}


OXTControl *OXTGroup::findid(Chunk_term type, uint4 inid, Boolean alt)
{
	if ((type == CT_GROUP || type == CT_LAYER)
	    && (inid == obj_id || (alt && inid == altid)))
		return this;

	if (controls != NULL && (alt || type == CT_IMAGE))
	{
		OXTControl *cptr = controls;
		do
		{
			OXTControl *foundobj;
			if ((foundobj = cptr->findid(type, inid, alt)) != NULL)
				return foundobj;
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	return NULL;
}

Boolean OXTGroup::count(Chunk_term type, OXTObject *stop, uint2 &num)
{
	if (type == CT_CARD)
	{
		getstack()->setbackground(getid());
		getstack()->count(CT_CARD, CT_UNDEFINED, stop, num);
		getstack()->clearbackground();
		return True;
	}
	if (type == CT_GROUP || type == CT_LAYER)
		num++;
	if (stop == this)
		return True;
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if (cptr->count(type, stop, num))
				return True;
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	return False;
}

Boolean OXTGroup::maskrect(const OXTRectangle &srect)
{
	if (!(flags & F_VISIBLE || showinvisible()))
		return False;
	if (OXTControl::maskrect(srect))
	{
		if (flags & F_VSCROLLBAR)
		{
			OXTRectangle vrect = OXTU_intersect_rect(vscrollbar->getrect(), srect);
			if (vrect.width != 0 && vrect.height != 0)
				return True;
		}
		if (flags & F_HSCROLLBAR)
		{
			OXTRectangle hrect = OXTU_intersect_rect(hscrollbar->getrect(), srect);
			if (hrect.width != 0 && hrect.height != 0)
				return True;
		}
		if (controls != NULL)
		{
			OXTControl *cptr = controls;
			do
			{
				if (cptr->maskrect(srect))
					return True;
				cptr = cptr->next();
			}
			while (cptr != controls);
		}
		else
			// In browse mode, empty groups should not hit-test - this stops the problem
			// of a lack of *move messages being sent to the card when the pointer is over
			// the group.
			return getstack() -> gettool(this) == T_BROWSE ? False : True;
	}
	return False;
}

void OXTGroup::installaccels(OXTStack *stack)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->installaccels(stack);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

void OXTGroup::removeaccels(OXTStack *stack)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->removeaccels(stack);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

OXTCdata *OXTGroup::getdata(uint4 cardid, Boolean clone)
{
	OXTCdata *data = NULL;
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			OXTCdata *dptr = cptr->getdata(cardid, clone);
			if (dptr != NULL)
				dptr->appendto(data);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	return data;
}

void OXTGroup::replacedata(OXTCdata *&data, uint4 cardid)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->replacedata(data, cardid);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

void OXTGroup::compactdata()
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->compactdata();
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

void OXTGroup::resetfontindex(OXTStack *oldstack)
{
	OXTScrollMessagesWait t_wait;

	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			cptr->resetfontindex(oldstack);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	OXTControl::resetfontindex(oldstack);
}

Exec_stat OXTGroup::hscroll(int4 offset, Boolean doredraw)
{
	int4 oldx = scrollx;
	scrollx = OXTU_wrapped_sum(scrollx, offset);
	
	// MW-2010-12-10: [[ Out-of-bound Scroll ]] Only bound the scroll values if the
	//   relevant scrollbar is showing or unboundedHScroll is false.
	if ((getflag(F_HSCROLLBAR) || !getflag(F_UNBOUNDED_HSCROLL)))
	{
		OXTRectangle grect = getgrect();
		if (scrollx < 0 || minrect.width < grect.width)
			scrollx = 0;
		else if (scrollx > minrect.width - grect.width)
			scrollx = minrect.width - grect.width;
	}
	offset = OXTU_wrapped_difference(scrollx, oldx);
	if (offset == 0 || controls == NULL)
		return ES_NORMAL;
	OXTControl *cptr = controls;
	do
	{
		OXTRectangle crect = cptr->getrect();
		crect.x = OXTU_wrapped_difference(crect.x, offset);
		if (opened)
			cptr->dirtyhandles();
		cptr->setrect(crect);
		if (opened)
			cptr->dirtyhandles();
		cptr = cptr->next();
	}
	while (cptr != controls);
	minrect.x = OXTU_wrapped_difference(minrect.x, offset);
	if (opened && doredraw)
	{
		// MW-2011-09-07: [[ Layers ]] Notify that the layer has scrolled.
		layer_scrolled();
	}
	if (opened)
		return OXTScrollMessagesScrolled(this, scrollx);
	return ES_NORMAL;
}

Exec_stat OXTGroup::vscroll(int4 offset, Boolean doredraw)
{
	int4 oldy = scrolly;
	scrolly = OXTU_wrapped_sum(scrolly, offset);
	
	// MW-2010-12-10: [[ Out-of-bound Scroll ]] Only bound the scroll values if the
	//   relevant scrollbar is showing or unboundedVScroll is false.
	if (getflag(F_VSCROLLBAR) || !getflag(F_UNBOUNDED_VSCROLL))
	{
		OXTRectangle grect = getgrect();
		if (scrolly < 0 || minrect.height < grect.height)
			scrolly = 0;
		else if (scrolly > minrect.height - grect.height)
			scrolly = minrect.height - grect.height;
	}
	offset = OXTU_wrapped_difference(scrolly, oldy);
	if (offset == 0 || controls == NULL)
		return ES_NORMAL;
	OXTControl *cptr = controls;
	do
	{
		OXTRectangle crect = cptr->getrect();
		crect.y = OXTU_wrapped_difference(crect.y, offset);
		if (opened)
			cptr->dirtyhandles();
		cptr->setrect(crect);
		if (opened)
			cptr->dirtyhandles();
		cptr = cptr->next();
	}
	while (cptr != controls);
	minrect.y = OXTU_wrapped_difference(minrect.y, offset);
	if (opened && doredraw)
	{
		// MW-2011-09-07: [[ Layers ]] Notify that the layer has scrolled.
		layer_scrolled();
	}
	if (opened)
		return OXTScrollMessagesScrolled(this, scrolly);
	return ES_NORMAL;
}

void OXTGroup::readscrollbars()
{
	// OXT-Beyond: a handler of scrollbarDrag can delete the group
	OXTObjectKeeper t_keeper(this);

	OXTScrollMessagesWait t_wait;

	real8 pos;
	if (flags & F_HSCROLLBAR)
	{
		hscrollbar->getthumb(pos);
		hscroll(OXTU_wrapped_difference(OXTRealToInteger<int4>(pos), scrollx), True);
	}
	if (flags & F_VSCROLLBAR)
	{
		vscrollbar->getthumb(pos);
		vscroll(OXTU_wrapped_difference(OXTRealToInteger<int4>(pos), scrolly), True);
	}
}

void OXTGroup::resetscrollbars(Boolean move)
{
	if (!(flags & F_SCROLLBAR) && minrect.width == 0)
		return;
	OXTRectangle grect = getgrect();
	if (flags & F_SHOW_BORDER)
		grect = OXTU_reduce_rect(grect, -borderwidth);
	uint2 fheight = fontheight == 0 ? 8 : fontheight;

	if (flags & F_HSCROLLBAR)
	{
		scrollx = OXTU_max(0, grect.x - minrect.x);
		if (move)
			hscrollbar->movethumb(scrollx);
		else
			hscrollbar->setthumb(scrollx, grect.width, fheight, scrollx
			                     + OXTU_max(grect.width,
			                               minrect.x + minrect.width - grect.x));
	}
	if (flags & F_VSCROLLBAR)
	{
		scrolly = OXTU_max(0, grect.y - minrect.y);
		if (move)
			vscrollbar->movethumb(scrolly);
		else
			vscrollbar->setthumb(scrolly, grect.height, fheight, scrolly
			                     + OXTU_max(grect.height,
			                               minrect.y + minrect.height - grect.y));
	}
}

void OXTGroup::setsbrects()
{
	OXTRectangle grect = rect;
	if (flags & F_SHOW_BORDER)
		grect = OXTU_reduce_rect(grect, borderwidth);
	if (flags & F_SHOW_NAME)
	{
		// MW-2012-03-16: [[ Bug ]] Make sure we have a font to use to
		//   calculate the label height.
		// MW-2013-08-22: [[ MeasureText ]] Update to use new object method.
		OXTRectangle t_font_metrics;
		t_font_metrics = measuretext(kOXTEmptyString, false);
		
		int32_t fheight;
		fheight = t_font_metrics . height;
		grect.y += fheight >> 1;
		grect.height -= fheight >> 1;
	}
	if (flags & F_HSCROLLBAR)
	{
		OXTRectangle trect = grect;
		trect.y += trect.height - scrollbarwidth;
		trect.height = scrollbarwidth;
		if (flags & F_VSCROLLBAR)
			trect.width -= scrollbarwidth - 1;
		hscrollbar->setrect(trect);
	}
	if (flags & F_VSCROLLBAR)
	{
		OXTRectangle trect = grect;
		trect.x += trect.width - scrollbarwidth;
		trect.width = scrollbarwidth;
		if (flags & F_HSCROLLBAR)
			trect.height -= scrollbarwidth - 1;
		vscrollbar->setrect(trect);
	}
	resetscrollbars(False);
}

OXTControl *OXTGroup::getchild(Chunk_term etype, OXTStringRef p_expression, Chunk_term otype, Chunk_term ptype)
{
	if (otype < CT_GROUP || controls == NULL)
		return NULL;

	OXTControl *cptr = controls;
	uint2 num = 0;

	switch (etype)
	{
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
		num = etype - CT_FIRST;
		break;
	case CT_LAST:
	case CT_MIDDLE:
	case CT_ANY:
		count(otype, NULL, num);
		// MW-2007-08-30: [[ Bug 4152 ]] If we're counting groups, we get one too many as it
		//   includes the owner - thus we adjust (this means you can do 'the last group of group ...')
		if (otype == CT_GROUP)
			num--;
		switch (etype)
		{
		case CT_LAST:
			num--;
			break;
		case CT_MIDDLE:
			num >>= 1;
			break;
		case CT_ANY:
			num = OXTU_any(num);
			break;
		default:
			break;
		}
		break;
	case CT_ID:
		uint4 tofindid;
		if (OXTU_stoui4(p_expression, tofindid))
			do
			{
				OXTControl *foundobj;
				if ((foundobj = cptr->findid(otype, tofindid, True)) != NULL)
					return foundobj;
				cptr = cptr->next();
			}
			while (cptr != controls);
		return NULL;
	case CT_EXPRESSION:
		if (OXTU_stoui2(p_expression, num))
		{
			if (num < 1)
				return NULL;
			num--;
		}
		else
		{
			OXTNewAutoNameRef t_name;
			if (!OXTOrTellScript(OXTNameCreate(p_expression, &t_name)))
				return NULL;
			do
			{
				OXTControl *foundobj;
				if ((foundobj = cptr->findname(otype, *t_name)) != NULL)
					return foundobj;
				cptr = cptr->next();
			}
			while (cptr != controls);
			return NULL;
		}
		break;
	default:
		//    fprintf(stderr, "OXTGroup: didn't have child type %d\n", etype);
		return NULL;
	}
	do
	{
		OXTControl *foundobj;
		if ((foundobj = cptr->findnum(otype, num)) != NULL)
			return foundobj;
		cptr = cptr->next();
	}
	while (cptr != controls);
	return NULL;
}

OXTControl *OXTGroup::getchildbyordinal(Chunk_term p_ordinal_type, Chunk_term p_object_type)
{
    OXTControl *cptr = controls;
    if (cptr == nil)
        return nil;
    
	uint2 num = 0;
    
	switch (p_ordinal_type)
	{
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
            num = p_ordinal_type - CT_FIRST;
            break;
        case CT_LAST:
        case CT_MIDDLE:
        case CT_ANY:
            count(p_object_type, NULL, num);
            // MW-2007-08-30: [[ Bug 4152 ]] If we're counting groups, we get one too many as it
            //   includes the owner - thus we adjust (this means you can do 'the last group of group ...')
            if (p_object_type == CT_GROUP)
                num--;
            switch (p_ordinal_type)
		{
            case CT_LAST:
                num--;
                break;
            case CT_MIDDLE:
                num >>= 1;
                break;
            case CT_ANY:
                num = OXTU_any(num);
                break;
            default:
                break;
		}
            break;
        default:
            return nil;
    }
	do
	{
		OXTControl *foundobj;
		if ((foundobj = cptr->findnum(p_object_type, num)) != NULL)
			return foundobj;
		cptr = cptr->next();
	}
	while (cptr != controls);
	return nil;
}

OXTControl *OXTGroup::getchildbyid(uinteger_t p_id, Chunk_term p_object_type)
{
    OXTControl *cptr = controls;
    if (cptr == nil)
        return nil;
    do
    {
        OXTControl *foundobj;
        if ((foundobj = cptr->findid(p_object_type, p_id, True)) != nil)
            return foundobj;
        cptr = cptr->next();
    }
    while (cptr != controls);
    return nil;
}

OXTControl *OXTGroup::getchildbyname(OXTNameRef p_name, Chunk_term p_object_type)
{
    OXTControl *cptr = controls;
    if (cptr == nil)
        return nil;
    
    uint2 t_num = 0;
    if (OXTU_stoui2(OXTNameGetString(p_name), t_num))
    {
        if (t_num < 1)
            return nil;
        t_num--;
        
        do
        {
            OXTControl *foundobj;
            if ((foundobj = cptr->findnum(p_object_type, t_num)) != nil)
                return foundobj;
            cptr = cptr->next();
        }
        while (cptr != controls);
        return nil;
    }
    
    do
    {
        OXTControl *foundobj;
        if ((foundobj = cptr->findname(p_object_type, p_name)) != NULL)
            return foundobj;
        cptr = cptr->next();
    }
    while (cptr != controls);
    return nil;
}

void OXTGroup::makegroup(OXTControl *newcontrols, OXTObject *newparent)
{
	// (The stack that the group was ungrouped in may be gone)
	OXTStack *t_stack = newparent->getstack();
	OXTStack *t_old_stack = parent ? parent->getstack() : nullptr;
	if (t_old_stack != t_stack)
	{
		if (t_old_stack != nullptr)
		{
			t_old_stack->removefromcards(this);
			t_old_stack->uncacheobjectbyid(this);
		}
		obj_id = t_stack->newid();
	}
	else if (!isshared() && t_stack->isoncards(this))
		// (It was made the group of one card since, and that is not the one it comes to)
		setflag(True, F_GROUP_SHARED);
	parent = newparent;
	setcontrols(newcontrols);
	// (Another card that it was on may show it)
	if (opened && controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			while (cptr->getopened() < opened)
				cptr->open();
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	computeminrect(False);
	attach(OP_NONE, false);
	if (!isdeleted() && parent->gettype() == CT_CARD)
		getcard()->relayer(this, number);
}

OXTGroup *OXTGroup::s_ungrouped = NULL;

void OXTGroup::initializeungrouped(void)
{
	s_ungrouped = NULL;
}

void OXTGroup::deleteungrouped(void)
{
	while (s_ungrouped != NULL)
	{
		OXTControl *gptr = s_ungrouped->remove(s_ungrouped);
		gptr->removereferences();
		delete gptr;
	}
}

OXTGroup *OXTGroup::takeungroupedornew(void)
{
	if (s_ungrouped == NULL)
		return (OXTGroup *)OXTTemplatesGetGroup()->clone(False, OP_NONE, false);
	return (OXTGroup *)s_ungrouped->remove(s_ungrouped);
}

OXTControl *OXTGroup::takefirstcontrol(void)
{
	if (controls == NULL)
		return NULL;

	OXTControl *t_control = controls->remove(controls);
	if (t_control == mfocused)
	{
		mfocused = nullptr;
		mgrabbed = False;
	}
	if (t_control == newkfocused)
		newkfocused = NULL;
	if (t_control == oldkfocused)
		oldkfocused = NULL;
	if (t_control == kfocused)
	{
		kfocused = NULL;
		state &= ~CS_KFOCUSED;
	}
	return t_control;
}

void OXTGroup::keepasungrouped(void)
{
	insertto(s_ungrouped);
}

bool OXTGroup::isungrouped(void)
{
	OXTGroup *t_group = s_ungrouped;
	if (t_group != NULL)
		do
		{
			if (t_group == this)
				return true;
			t_group = t_group->next();
		}
		while (t_group != s_ungrouped);
	return false;
}

bool OXTGroup::takefromungrouped(void)
{
	if (!isungrouped())
		return false;
	remove(s_ungrouped);
	return true;
}

void OXTGroup::rejoinstack(void)
{
	if (takefromungrouped())
		getstack()->appendcontrol(this);
}

void OXTGroup::setcontrols(OXTControl *newcontrols)
{
	controls = newcontrols;
	if (controls != NULL)
	{
		rejoinstack();
		OXTControl *cptr = controls;
		do
		{
			cptr->setparent(this);
			
			// MW-2011-09-21: [[ Layers ]] Make sure the controls all have their
			//   attrs reset.
			cptr -> layer_resetattrs();

			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

// MW-2007-07-09: [[ Bug 3547 ]] When going between cards an old card and a new
//   card can be simultaneously open. This results in any shared groups and their
//   controls having opened > 1. Thus, when we append a new control we need to
//   make sure it, also, is opened the appropriate number of times.
void OXTGroup::appendcontrol(OXTControl *newcontrol)
{
	rejoinstack();
	newcontrol->appendto(controls);
	computeminrect(False);
	if (opened)
	{
		while(newcontrol -> getopened() < opened)
			newcontrol->open();

		// MW-2011-09-21: [[ Layers ]] Make sure the control has its attrs
		//   reset.
		newcontrol -> layer_resetattrs();

		// MW-2011-08-18: [[ Layers ]] Invalidate the new object.
		newcontrol -> layer_redrawall();
	}
}

void OXTGroup::removecontrol(OXTControl *cptr, Boolean cf)
{
	cptr = cptr->remove(controls);
	// (A handler of selectedObjectChanged may delete the group)
	OXTObjectKeeper t_keeper(this);
	if (opened)
	{
		cptr->close();
		if (cf)
			clearfocus(cptr);
	}
	cptr->setparent(getstack());

	// OXT-Beyond: in a container, it was a layer of its own
	cptr->layer_resetattrs();

	// MW-2011-08-18: [[ Layers ]] Make sure the area where the control used to be is invalidated.
	if (!computeminrect(False))
		layer_redrawrect(cptr -> geteffectiverect());
}

void OXTGroup::takecontrol(OXTControl *p_control)
{
	appendcontrol(p_control);
}

bool OXTGroup::dropcontrol(OXTControl *p_control)
{
	removecontrol(p_control, True);
	if (p_control->isdeleted())
		return false;
	p_control->removereferences();
	return true;
}

void OXTGroup::clearfocus(OXTControl *cptr)
{
	if (cptr == mfocused)
	{
		mfocused = nullptr;
		mgrabbed = False;
	}
	if (cptr == oldkfocused)
		oldkfocused = NULL;
	if (cptr == newkfocused)
		newkfocused = NULL;

	// This solves the problem of a grouped control being deleted, but leaving the card 'thinking'
	// the group still contains the focused object.
	//
	// MW-2007-07-05: [[ Bug 5198 ]] Deleting a control in a group causes focus
	//   to be removed from the group but not from the currently focused control
	//   (if it is not the one deleted).
	//
	if (cptr == kfocused)
	{
		kfocused = NULL;
        state &= ~CS_KFOCUSED;
		if (parent -> gettype() == CT_CARD)
			parent.GetAs<OXTCard>()->erasefocus(this);
		else
			parent.GetAs<OXTGroup>()->clearfocus(this);
	}
}

void OXTGroup::radio(uint4 parid, OXTControl *focused)
{
	if (flags & F_RADIO_BEHAVIOR && focused != NULL && controls != NULL)
	{
		if (focused->gettype() == CT_BUTTON)
		{
			OXTButton *bptr = (OXTButton *)focused;
			if (bptr->getstyle() == F_RADIO
                && (!bptr->gethilite(parid).isFalse()
			            || (bptr->getstate(CS_MFOCUSED)
			                && OXTU_point_in_rect(bptr->getrect(), mx, my))))
			{
				OXTControl *cptr = controls;
				do
				{
					if (cptr != focused && cptr->gettype() == CT_BUTTON)
					{
						bptr = (OXTButton *)cptr;
						// MH-2007-03-20: [[ Bug 3664 ]] Hiliting a radio button unhilites all other buttons in the group if radioBehavior is set to true.
						if (bptr -> getstyle() == F_RADIO)
							bptr->resethilite(parid, False);
					}
					cptr = cptr->next();
				}
				while (cptr != controls);
			}
		}
	}
}

OXTButton *OXTGroup::gethilitedbutton(uint4 parid)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if (cptr->gettype() == CT_BUTTON)
			{
				OXTButton *bptr = (OXTButton *)cptr;
				if (!(mgrabbed == True && cptr == mfocused)
                    && !bptr->gethilite(parid).isFalse())
					return bptr;
			}
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
	return NULL;
}

void OXTGroup::drawselection(OXTDC *p_context, const OXTRectangle& p_dirty)
{
    OXTAssert(getopened() != 0 && (getflag(F_VISIBLE) || showinvisible()));
    
    OXTControl *t_control = controls;
    if (t_control == nil)
        return;
    
    do
    {
        if (t_control->getopened() != 0 &&
             (t_control->getflag(F_VISIBLE) || showinvisible()))
        {
            t_control->drawselection(p_context, p_dirty);
        }
        
        t_control = t_control -> next();
    }
    while (t_control != controls);
    
    if (getselected())
    {
        OXTControl::drawselection(p_context, p_dirty);
    }
}

void OXTGroup::dirtyhandles(void)
{
	// An object in the group can have handles of its own.
	OXTControl *t_control;
	t_control = controls;
	if (t_control != nil)
		do
		{
			t_control -> dirtyhandles();
			t_control = t_control -> next();
		}
		while(t_control != controls);

	OXTControl::dirtyhandles();
}

//-----------------------------------------------------------------------------
//  Redraw Management

// if (flags & F_OPAQUE)
//   if theme && borderwidth == DEFAULT_BORDER && no back colour && no back pixmap && show border && borderwidth && is 3d && theme has group frame
//     drawthemegroup(False)
//   else if mac && no back colour && no back pix && stack picture && screen is target then
//     copy stack background
//   else 
//     fill with background

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTGroup::draw(OXTDC *dc, const OXTRectangle& p_dirty, bool p_isolated, bool p_sprite)
{
	OXTRectangle dirty;
	dirty = p_dirty;

	if (!p_isolated)
	{
		// MW-2011-09-06: [[ Redraw ]] If rendering as a sprite, don't change opacity or ink.
		if (!p_sprite)
		{
			dc -> setopacity(blendlevel * 255 / 100);
			dc -> setfunction(ink);
		}

		// MW-2011-09-06: [[ Redraw ]] If rendering as a sprite, then we don't need a new layer.
		if (m_bitmap_effects == NULL)
			dc -> begin(p_sprite || ink == GXcopy ? false : true);
		else
		{
			if (!dc -> begin_with_effects(m_bitmap_effects, rect))
				return;
			dirty = dc -> getclip();
		}
	}

	// OXT-Beyond: Only a scrolling layer is rendered beyond the rect of the group. (All
	// sprites were: what is outside the group was to be seen where its effects are.)
	bool t_is_content;
	t_is_content = p_sprite && layer_isscrolling();

	// MW-2009-06-14: This flag will be set to true if when the group
	//   renders an opaque background.
	bool t_is_opaque;
	t_is_opaque = false;

	if (OXTThemeGetCurrent() != NULL &&
		getstack() -> hasmenubar() && hasname(getstack() -> getmenubar()) &&
		OXTThemeGetCurrent() -> drawmenubarbackground(dc, dirty, getrect(), OXTMenusGetMenubar() == this))
	{
		// MW-2009-06-14: Vista menu backgrounds are assumed opaque
		t_is_opaque = true;
	}
	else if (flags & F_OPAQUE)
	{
		uint2 i;
		if (OXTThemeGetCurrent() && borderwidth == DEFAULT_BORDER &&
		        !getcindex(DI_BACK, i) && !getpindex(DI_BACK, i) &&
		        flags & F_SHOW_BORDER && borderwidth && flags & F_3D &&
		        OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_GROUP_FRAME) )
		{
			// MW-2009-06-14: It appears that themed group borders are never opaque
			//   but this needs to be verified on the different platforms.
			drawthemegroup(dc,dirty,False);
		}
		else
		{
			if (OXTThemeGetCurrent() == NULL || !getstack() -> ismetal() ||
				!OXTThemeGetCurrent() -> drawmetalbackground(dc, dirty, rect, this))
			{
				setforeground(dc, DI_BACK, False);
				// IM-2014-04-16: [[ Bug 12044 ]] The sprite background should fill the whole redraw area. 
				if (!t_is_content)
					dc->fillrect(rect);
				else
					dc->fillrect(p_dirty);
			}

			// MW-2009-06-14: Non-themed, opaque backgrounds are (unsurprisingly!) opaque.
			t_is_opaque = true;
		}
	}

	// MW-2009-06-14: Change opaqueness if it is so
	bool t_was_opaque;
	if (t_is_opaque)
		t_was_opaque = dc -> changeopaque(t_is_opaque);

	// MW-2011-10-03: If we are rendering a scrolling layer, we don't clip further. (Previously
	//   we would clip to the 'minrect' in this case, but sometimes that isn't in sync with
	//   what we want to draw).
	OXTRectangle drect;
	if (!t_is_content)
		drect = OXTU_intersect_rect(dirty, getgrect());
	else
		drect = dirty;
	if (drect.width != 0 && drect.height != 0 && controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			// IM-2014-06-11: [[ Bug 12557 ]] Use common control redraw method
			cptr->redraw(dc, drect);

			cptr = cptr->next();
		}
		while (cptr != controls);
	}

	if (t_is_opaque)
		dc -> changeopaque(t_was_opaque);

	drect = OXTU_intersect_rect(dirty, rect);
	
	dc->save();
	dc->cliprect(drect);

	if (flags & F_HSCROLLBAR)
	{
		OXTRectangle hrect = OXTU_intersect_rect(hscrollbar->getrect(), drect);
		if (hrect.width != 0 && hrect.height != 0)
			hscrollbar->draw(dc, hrect, false, false);
	}

	if (flags & F_VSCROLLBAR)
	{
		OXTRectangle vrect = OXTU_intersect_rect(vscrollbar->getrect(), drect);
		if (vrect.width != 0 && vrect.height != 0)
			vscrollbar->draw(dc, vrect, false, false);
	}

	dc->restore();
	
	dc -> setopacity(255);
	dc -> setfunction(GXcopy);
	drawbord(dc, dirty);

	if (!p_isolated)
	{
		dc -> end();
	}
}

void OXTGroup::drawthemegroup(OXTDC *dc, const OXTRectangle &dirty, Boolean drawframe)
{
	OXTRectangle trect = rect;
	if (OXTThemeGetCurrent() && borderwidth == DEFAULT_BORDER &&
	        flags & F_SHOW_BORDER && borderwidth && flags & F_3D &&
	        OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_GROUP_FRAME))
	{
		Boolean showtextlabel = flags & F_SHOW_NAME && (!isunnamed() || !OXTStringIsEmpty(label));
		OXTRectangle textrect;
		OXTStringRef t_label;
		OXTWidgetInfo winfo;
		int32_t fascent;
		winfo.type = WTHEME_TYPE_GROUP_FRAME;
		getwidgetthemeinfo(winfo);
		if (showtextlabel)
		{
			fascent = OXTRealToInteger<int32_t>(OXTFontGetAscent(m_font));
			textrect.x = rect.x + labeloffset + borderwidth;
			textrect.y = rect.y + (borderwidth >> 1) - 2;
			textrect.height = OXTRealToInteger<uint2>(fascent + OXTFontGetDescent(m_font));
			if (!OXTStringIsEmpty(label))
				t_label = label;
			else
				t_label = OXTNameGetString(getname());
            // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            textrect.width = OXTFontMeasureText(m_font, t_label, getstack() -> getdevicetransform()) + 4;
			//exclude text area from widget drawing region for those themes that draw text on top of frame.
			winfo.datatype = WTHEME_DATA_RECT;
			winfo.data = &textrect;
			trect.y += fascent >> 1;
			trect.height -= (fascent >> 1) + (borderwidth >> 1);
		}
		if (flags & F_OPAQUE && !drawframe)
			winfo.type = parent->gettype() == CT_GROUP && parent->getflag(F_SHOW_BORDER) ?  WTHEME_TYPE_SECONDARYGROUP_FILL: WTHEME_TYPE_GROUP_FILL;
		else
			winfo.type = parent->gettype() == CT_GROUP && parent->getflag(F_SHOW_BORDER) ?  WTHEME_TYPE_SECONDARYGROUP_FRAME: WTHEME_TYPE_GROUP_FRAME;
		if (!(flags & F_OPAQUE && drawframe))
			OXTThemeGetCurrent()->drawwidget(dc, winfo, trect);
		if (showtextlabel && drawframe)
		{
			setforeground(dc, DI_FORE, False);
            dc -> drawtext(textrect.x + 2, textrect.y + fascent, t_label, m_font, false, kOXTDrawTextNoBreak);
		}
	}
}

void OXTGroup::drawbord(OXTDC *dc, const OXTRectangle &dirty)
{
	if (OXTThemeGetCurrent() && borderwidth == DEFAULT_BORDER &&
	        flags & F_SHOW_BORDER && borderwidth && flags & F_3D &&
	        OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_GROUP_FRAME))
	{
		drawthemegroup(dc, rect,True);
	}
	else
	{
		OXTRectangle trect = rect;
		if (flags & F_SHOW_NAME && (!isunnamed() || label != NULL))
		{
			int32_t fascent, fdescent;
			fascent = OXTRealToInteger<int32_t>(OXTFontGetAscent(m_font));
			fdescent = OXTRealToInteger<int32_t>(OXTFontGetDescent(m_font));

			trect.y += fascent >> 1;
			trect.height -= fascent >> 1;
			OXTRectangle textrect;
			textrect.x = rect.x + labeloffset + borderwidth;
			textrect.y = rect.y + (borderwidth >> 1) - 2;
			textrect.height = fascent + fdescent;

			OXTStringRef t_label;
			if (!OXTStringIsEmpty(label))
				t_label = label;
			else
				t_label = OXTNameGetString(getname());
            // MM-2014-04-16: [[ Bug 11964 ]] Pass through the transform of the stack to make sure the measurment is correct for scaled text.
            textrect.width = OXTFontMeasureText(m_font, t_label, getstack() -> getdevicetransform()) + 4;

			if (flags & F_SHOW_BORDER)
			{
				uint2 halfwidth = borderwidth >> 1;
				OXTPoint p[6];
				p[0].x = textrect.x;
				p[1].x = p[2].x = trect.x;
				p[3].x = p[4].x = trect.x + trect.width - halfwidth - 1;
				p[5].x = textrect.x + textrect.width;
				p[0].y = p[1].y = p[4].y = p[5].y = trect.y;
				p[2].y = p[3].y = trect.y + trect.height - halfwidth - 1;
				
				// MW-2008-03-05: [[ Bug 6004 ]] If halfwidth is 0, we just render a sunken
				//   border of width 1.
				if (halfwidth == 0)
				{
					if (getflag(F_3D))
					{
						setforeground(dc, DI_BOTTOM, False);
						dc -> drawlines(p, 3);
						dc -> drawlines(p + 4, 2);
						setforeground(dc, DI_TOP, False);
						dc -> drawlines(p + 2, 3);
					}
					else
					{
						setforeground(dc, DI_BORDER, False);
						dc -> drawlines(p, 6);
					}
				}
				else
				{
					if (flags & F_3D)
						setforeground(dc, DI_TOP, True);
					else
						setforeground(dc, DI_BORDER, False);
					uint2 i;
					for (i = 0 ; i < halfwidth ; i++)
					{
						dc->drawlines(p, 6);
						p[0].y++;
						p[5].y++;
						p[1].x++;
						p[1].y++;
						p[2].x++;
						p[2].y--;
						p[3].x--;
						p[3].y--;
						p[4].x--;
						p[4].y++;
					}
					if (flags & F_3D)
						setforeground(dc, DI_BOTTOM, True);
					OXTLineSegment s[5];
					s[0].x1 = textrect.x;
					s[0].x2 = s[1].x1 = s[1].x2 = trect.x + halfwidth;
					s[0].y1 = s[0].y2 = s[1].y1 = s[4].y1 = s[4].y2= trect.y + halfwidth;
					s[1].y1 = trect.y + borderwidth;
					s[1].y2 = trect.y + trect.height - borderwidth - 1;
					s[2].x1 = trect.x;
					s[2].x2 = s[3].x1 = s[3].x2 = trect.x + trect.width - 1;
					s[2].y1 = s[2].y2 = s[3].y1 = trect.y + trect.height - 1;
					s[3].y1 = trect.y + trect.height - halfwidth - 1;
					s[3].y2 = trect.y;
					s[4].x2 = textrect.x + textrect.width;
					s[4].x1 = trect.x + trect.width - borderwidth - 1;
					for (i = 0 ; i < halfwidth ; i++)
					{
						dc->drawsegments(s, 5);
						s[0].y1++;
						s[0].y2++;
						s[1].x1++;
						s[1].x2++;
						s[2].y1--;
						s[2].y2--;
						s[3].x1--;
						s[3].x2--;
						s[4].y1++;
						s[4].y2++;
					}
				}
			}
			setforeground(dc, DI_FORE, False);
            dc -> drawtext(textrect.x + 2, textrect.y + fascent, t_label, m_font, false, kOXTDrawTextNoBreak);
		}
		else
		{
			if (flags & F_SHOW_BORDER)
			{
				if (flags & F_3D)
					draw3d(dc, trect, ETCH_SUNKEN, borderwidth);
				else
					drawborder(dc, trect, borderwidth);
			}
		}
	}
}

//  Redraw Management
//-----------------------------------------------------------------------------

OXTObject *OXTGroup::hittest(int32_t x, int32_t y)
{
	if (!(flags & F_VISIBLE || showinvisible())
	    || (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return nil;
	
	// If not inside the groups bounds, do nothing.
	OXTRectangle srect;
	OXTU_set_rect(srect, x, y, 1, 1);
	if (!OXTControl::maskrect(srect))
		return nil;
	
	// If inside a controls bounds, return that.
	if (controls != nil)
	{
		OXTControl *t_control;
		t_control = controls -> prev();
		do
		{
			// MW-2011-09-28: [[ Bug 9620 ]] We should return the result of the hittest
			//   rather than the control we are hittesting, since if it is a group it
			//   might be a descendent that is hit.
			OXTObject *t_hit_control;
			t_hit_control = t_control -> hittest(x, y);
			if (t_hit_control != nil)
				return t_hit_control;
			
			t_control = t_control -> prev();
		}
		while(t_control != controls -> prev());
	}
	
	// Otherwise, if we are opaque, return ourselves.
	if (getflag(F_OPAQUE))
		return this;
	
	return nil;
}

// MW-2012-02-14: [[ Fonts ]] Recompute the font inheritence hierarchy.
bool OXTGroup::recomputefonts(OXTFontRef p_parent_font, bool p_force)
{
	// First update the font referenced by the group object.
	if (!OXTObject::recomputefonts(p_parent_font, p_force))
		return false;

	// The group's font only has an effect in isolation if the group is
	// showing a label.
	bool t_changed;
	t_changed = (flags & F_SHOW_NAME && (!isunnamed() || !OXTStringIsEmpty(label)));

	// Now loop through all controls owned by the group and update
	// those.

	if (controls != NULL)
	{
		OXTControl *t_control;
		t_control = controls;
		do
		{
			if (t_control -> recomputefonts(m_font, p_force))
				t_changed = true;
			t_control = t_control -> next();
		}
		while(t_control != controls);
	}

	// Return whether anything changed.
	return t_changed;
}

void OXTGroup::relayercontrol(OXTControl *p_source, OXTControl *p_target)
{
	if (p_source == p_target)
		return;

	if ((p_source -> next() != controls && p_source -> next() == p_target) ||
	    (p_target == nil && p_source -> next() == controls))
		return;

	p_source -> remove(controls);
	if (p_target == nil)
		p_source -> appendto(controls);
	else if (p_target == controls)
		p_source -> insertto(controls);
	else
		p_source -> append(p_target);

	if (!computeminrect(False))
		p_source -> layer_redrawall();

	p_source->layerchanged();
}

void OXTGroup::relayercontrol_remove(OXTControl *p_control)
{
	p_control -> remove(controls);

	// make sure this group no longer points to the removed control
	clearfocus(p_control);

	if (!computeminrect(False))
		layer_redrawrect(p_control -> geteffectiverect());
		
}

void OXTGroup::relayercontrol_insert(OXTControl *p_control, OXTControl *p_target)
{
	rejoinstack();
	p_control -> setparent(this);
	p_control -> layer_resetattrs();

	if (p_target == nil)
		p_control -> appendto(controls);
	else if (p_target == controls)
		p_control -> insertto(controls);
	else
		p_control -> append(p_target);

	if (!computeminrect(False))
		p_control -> layer_redrawall();

	p_control->layerchanged();
}

bool OXTGroup::getNativeContainerLayer(OXTNativeLayer *&r_layer)
{
	if (getNativeLayer() == nil && !OXTCardGetHost() -> CreateNativeContainer(this))
		return false;

	r_layer = getNativeLayer();
	
	return true;
}

void OXTGroup::scheduledelete(bool p_is_child)
{
    OXTControl::scheduledelete(p_is_child);
    
	if (controls != NULL)
	{
		OXTControl *t_control;
		t_control = controls;
		do
		{   t_control -> scheduledelete(true);
			t_control = t_control -> next();
		}
		while(t_control != controls);
	}
}

// Only unadorned groups are opaque
bool OXTGroup::layer_computeopaque(void)
{
	return getflag(F_OPAQUE) && !getflag(F_HSCROLLBAR | F_VSCROLLBAR | F_SHOW_NAME | F_SHOW_BORDER);
}

bool OXTGroup::layer_computeunadorned(void)
{
	// A group is unadorned if it has no scrollbars, no border and doesn't show a name.
	if (getflag(F_HSCROLLBAR | F_VSCROLLBAR | F_SHOW_NAME | F_SHOW_BORDER))
		return false;

	// IM-2014-05-02: [[ Bugfix 12044 ]] An opaque group is unadorned if its background is a color and it disallows overscroll
	uint2 t_index;
	return !getflag(F_OPAQUE) || (getcindex(DI_BACK, t_index) && !getflag(F_UNBOUNDED_HSCROLL | F_UNBOUNDED_VSCROLL));
}
