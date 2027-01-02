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


#include "util.h"
#include "sellst.h"
#include "stack.h"
#include "card.h"
#include "oxtcontrol.h"
#include "control-host.h"
#include "scrolbar.h"
#include "undolst.h"
#include "oxttheme.h"

#include "globals.h"
#include "currentstacks.h"
#include "inputstate.h"
#include "dragdrop.h"
#include "interface-settings.h"
#include "context.h"
#include "bitmapeffect.h"
#include "graphicscontext.h"
#include "graphics_util.h"

#include "exec.h"
#include "uncaughterror.h"

#include "uidc.h"

int2 OXTControl::defaultmargin = 4;
int2 OXTControl::xoffset;
int2 OXTControl::yoffset;
double OXTControl::aspect;

////////////////////////////////////////////////////////////////////////////////

// The rest of the engine, as all controls know it (control-host.h)
static OXTControlHost *s_control_host = nil;

void OXTControlSetHost(OXTControlHost *p_host)
{
	s_control_host = p_host;
}

OXTControlHost *OXTControlGetHost(void)
{
	return s_control_host;
}

////////////////////////////////////////////////////////////////////////////////

OXTControl::OXTControl()
{
	rect.x = rect.y = -1;
	rect.width = OXTminsize << 4;
	rect.height = OXTminsize << 2;
	leftmargin = rightmargin = topmargin = bottommargin = defaultmargin;

	// MW-2004-11-26: Initialise mx and my (VG)
	mx = my = 0;

	// MW-2009-06-09: [[ Bitmap Effects ]]
	OXTBitmapEffectsInitialize(m_bitmap_effects);

	// MW-2011-09-21: [[ Layers ]] Clear the layer attrs.
	layer_resetattrs();
	// MW-2011-09-21: [[ Layers ]] The layer starts off as static.
	m_layer_mode_hint = kOXTLayerModeHintStatic;
    m_layer_has_clip_rect = false;
    m_layer_clip_rect = kOXTEmptyRectangle;
}

OXTControl::OXTControl(const OXTControl &cref) : OXTObject(cref)
{
	leftmargin = cref.leftmargin;
	rightmargin = cref.rightmargin;
	topmargin = cref.topmargin;
	bottommargin = cref.bottommargin;
	state &= ~CS_KFOCUSED;

	// MW-2006-04-21: [[ Purify ]] Need to initialise mx and my here too
	mx = my = 0;

	OXTBitmapEffectsInitialize(m_bitmap_effects);
	OXTMust(OXTBitmapEffectsAssign(m_bitmap_effects, cref . m_bitmap_effects));

	// MW-2011-09-21: [[ Layers ]] Clear the layer attrs.
	layer_resetattrs();
	// MW-2011-09-21: [[ Layers ]] The layer takes its layer hint from the source.
	m_layer_mode_hint = cref . m_layer_mode_hint;
    m_layer_has_clip_rect = cref.m_layer_has_clip_rect;
    m_layer_clip_rect = cref.m_layer_clip_rect;
}

OXTControl::~OXTControl()
{
	if (focused.IsBoundTo(this))
		focused = nullptr;
    
	OXTscreen->stopmove(this, False);

	// MW-2009-06-11: [[ Bitmap Effects ]] Destroy the bitmap effects
	OXTBitmapEffectsFinalize(m_bitmap_effects);
}

void OXTControl::open()
{
	if (opened == 0)
	{
		// MW-2011-10-01: [[ Bug 9777 ]] Special case for when 'open' / 'close' used to
		//   reinitialize object (i.e. OXTImage::reopen) - don't update layer attrs if
		//   KEEP_LAYER is set.
		if (!getstate(CS_KEEP_LAYER))
			layer_resetattrs();
		
        // Make sure we keep state which should be preserved across open.
		state = (state & (CS_NO_MESSAGES | CS_NO_FILE | CS_SELECTED)) | (state & CS_KEEP_LAYER);
	}
	
	OXTObject::open();
}

void OXTControl::close()
{
	// MW-2008-01-09: [[ Bug 5739 ]] Changing group layer cancels mousedown
	if (opened == 1 && focused.IsBoundTo(this))
    {
        focused = nullptr;
    }
	OXTObject::close();
}

void OXTControl::kfocus()
{
	if (flags & F_TRAVERSAL_ON)
	{
		uint2 t_old_trans;
		t_old_trans = gettransient();

		state |= CS_KFOCUSED;

		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
		//   possible change in transient.
		layer_transientchangedandredrawall(t_old_trans);;

		message(OXTM_focus_in);
	}
}

void OXTControl::kunfocus()
{
	if (state & CS_KFOCUSED)
	{
		uint2 t_old_trans;
		t_old_trans = gettransient();

		state &= ~CS_KFOCUSED;
		
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
		//   possible change in transient.
		layer_transientchangedandredrawall(t_old_trans);

		message(OXTM_focus_out);
	}
}

Boolean OXTControl::kdown(OXTStringRef p_string, KeySym key)
{
	if (OXTObject::kdown(p_string, key))
		return True;
	switch (key)
	{
	case XK_space:
	case XK_Return:
	case XK_KP_Enter:
		message_with_valueref_args(OXTM_mouse_up, OXTSTR("1"));
		return True;
	default:
		break;
	}
	return False;
}

Boolean OXTControl::mfocus(int2 x, int2 y)
{
	// SMR 594 do menu stuff before visibility check
	if (state & CS_MENU_ATTACHED)
		return OXTObject::mfocus(x, y);
	if (!(flags & F_VISIBLE || showinvisible())
	    || (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return False;
	if (state & CS_GRAB)
	{
		OXTRectangle newrect = rect;
		newrect.x = x - xoffset;
		newrect.y = y - yoffset;
		mx = x;
		my = y;
		// MW-2011-08-18: [[ Layers ]] Set the rect.
		if (newrect.x != rect.x || newrect.y != rect.y)
			layer_setrect(newrect, false);
		message_with_args(OXTM_mouse_move, x, y);
		return True;
	}
	if (state & CS_MOVE)
	{
		mx = x;
		my = y;
		OXTSelectedObjectsContinueMove(x, y);
		// MM-2012-09-05: [[ Property Listener ]] Moving object using IDE. Make sure location property is flagged as changed.
		signallisteners(P_LOCATION);
		message_with_args(OXTM_mouse_move, x, y);
		return True;
	}
	if (state & CS_SIZE)
	{
		continuesize(x, y);
		// MM-2012-09-05: [[ Property Listener ]] Resizing object using IDE. Make sure rect property is flagged as changed.
		signallisteners(P_RECTANGLE);
		message_with_args(OXTM_mouse_move, x, y);
		return True;
	}
	OXTRectangle srect;
	OXTU_set_rect(srect, x, y, 1, 1);
    
    mx = x;
    my = y;
    
	Boolean is = maskrect(srect) || (state & CS_SELECTED
	                                 && OXTU_point_in_rect(geteffectiverect(), x, y)
	                                 && sizehandles(x, y) != 0);
    
	if (is || state & CS_MFOCUSED)
	{
		if (focused.IsBoundTo(this) || getstack() -> gettool(this) == T_POINTER)
		{
			if (OXTDragDropIsTarget())
				message_with_args(OXTM_drag_move, x, y);
			else
				message_with_args(OXTM_mouse_move, x, y);
		}
	}
	
	switch (getstack()->gettool(this))
	{
	case T_BROWSE:
	case T_HELP:
	case T_POINTER:
		if (state & CS_MFOCUSED)
			return True;
		break;
	case T_BUTTON:
	case T_SCROLLBAR:
	case T_PLAYER:
	case T_FIELD:
	case T_IMAGE:
	case T_GRAPHIC:
		if ((is && state & CS_SELECTED) || state & CS_MFOCUSED)
			return True;
		else
			return False;
		break;
	default:
		is = False;
		break;
	}
	return is;
}

void OXTControl::munfocus()
{
	if (focused.IsBoundTo(this))
	{
		if (state & CS_MFOCUSED)
		{
			mfocus(mx, my);
			// IM-2013-08-07: [[ Bug 10671 ]] Release grabbed controls when removing focus
			state &= ~(CS_MFOCUSED | CS_GRAB);
			message(OXTM_mouse_release);
		}
		else
			leave();
	}
	mx = rect.x - 1;
	my = rect.y - 1;
}

Boolean OXTControl::doubledown(uint2 which)
{
	switch (which)
	{
	case Button1:
		switch (getstack()->gettool(this))
		{
		case T_BROWSE:
		case T_BUTTON:
		case T_FIELD:
		case T_SCROLLBAR:
		case T_PLAYER:
		case T_IMAGE:
		case T_GRAPHIC:
		case T_POINTER:
			message_with_valueref_args(OXTM_mouse_double_down, OXTSTR("1"));
			break;
		default:
			return False;
		}
		break;
	case Button2:
	case Button3:
		message_with_args(OXTM_mouse_double_down, which);
		break;
	}
	return True;
}

Boolean OXTControl::doubleup(uint2 which)
{
	switch (which)
	{
	case Button1:
		switch (getstack()->gettool(this))
		{
		case T_BUTTON:
		case T_FIELD:
		case T_SCROLLBAR:
		case T_PLAYER:
		case T_IMAGE:
		case T_GRAPHIC:
		case T_POINTER:
			// MW-2010-10-15: [[ Bug 9055 ]] Pass false here to prevent 'mouseUp' being sent.
			end(false, false);
			[[fallthrough]];
		case T_BROWSE:
			message_with_valueref_args(OXTM_mouse_double_up, OXTSTR("1"));
			break;
		default:
			return False;
		}
		break;
	case Button2:
	case Button3:
		message_with_args(OXTM_mouse_double_up, which);
		break;
	}
	return True;
}

void OXTControl::timer(OXTNameRef mptr, OXTParameter *params)
{
	if (OXTNameIsEqualToCaseless(mptr, OXTM_idle))
	{
		if (opened && getstack()->gettool(this) == T_BROWSE)
		{
			Boolean again = False;
			OXTRectangle srect;
			OXTU_set_rect(srect, mx, my, 1, 1);
			if (maskrect(srect))
			{
				if (conditionalmessage(HH_MOUSE_WITHIN, OXTM_mouse_within) == ES_ERROR)
					OXTUncaughtErrorOfRepeatedMessage(this);
				else
					again = True;
			}
			if (state & CS_MFOCUSED)
			{
				if (conditionalmessage(HH_MOUSE_STILL_DOWN, OXTM_mouse_still_down) == ES_ERROR)
					OXTUncaughtErrorOfRepeatedMessage(this);
				else
					again = True;
			}
			if (hasownhandler(HH_IDLE))
			{
				if (message(OXTM_idle) == ES_ERROR)
					OXTUncaughtErrorOfRepeatedMessage(this);
				else
					again = True;
			}
			if (again)
				OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
		}
	}
	else
		OXTObject::timer(mptr, params);
}

uint2 OXTControl::gettransient() const
{
	if (state & CS_KFOCUSED && OXTThemeGetLook() == LF_MOTIF
	        && !(extraflags & EF_NO_FOCUS_BORDER))
		return OXTfocuswidth;
	return 0;
}

void OXTControl::dirtyhandles(void)
{
	if (getselected())
		getcard()->dirtyselection(rect);
}

void OXTControl::select()
{
	state |= CS_SELECTED;
	kunfocus();

	getcard()->dirtyselection(rect);
}

void OXTControl::deselect()
{
	if (state & CS_SELECTED)
	{
		getcard()->dirtyselection(rect);

        state &= ~(CS_SELECTED | CS_MOVE | CS_SIZE | CS_CREATE);
	}
}

Boolean OXTControl::del(bool p_check_flag)
{
	if (!isdeletable(p_check_flag))
	    return False;
	
	// A handler of the message may delete the control, or what it is on
	OXTObjectKeeper t_keeper(this);
	OXTObjectDeletion t_deletion(this);

    switch (gettype())
	{
	case CT_BUTTON:
		t_deletion.message(OXTM_delete_button);
		break;
	case CT_EPS:
		t_deletion.message(OXTM_delete_eps);
		break;
	case CT_FIELD:
		t_deletion.message(OXTM_delete_field);
		break;
	case CT_IMAGE:
		t_deletion.message(OXTM_delete_image);
		break;
	case CT_SCROLLBAR:
		t_deletion.message(OXTM_delete_scrollbar);
		break;
	case CT_PLAYER:
		t_deletion.message(OXTM_delete_player);
		break;
	case CT_GRAPHIC:
		t_deletion.message(OXTM_delete_graphic);
		break;
	case CT_GROUP:
		t_deletion.message(OXTM_delete_group);
		t_deletion.message(OXTM_delete_background);
		break;
    case CT_WIDGET:
        t_deletion.message(OXTM_delete_widget);
        break;
	default:
		break;
	}

	// (A handler of these may have started to edit the group, too)
	if (!isdeleted())
		endediting();
	if (!t_deletion.takes())
		return False;

	leavecards();
	if (isdeleted())
		return False;

	// IM-2016-10-05: [[ Bug 17008 ]] Dirty selection handles when object deleted
	// OXT-Beyond: (also those of an editMode, and of what is in a group)
	if (opened)
		dirtyhandles();

    // IM-2012-05-16 [[ BZ 10212 ]] deleting the dragtarget control in response
    // to a 'dragdrop' message would leave the drag pointing to the deleted
    // object, leading to an infinite loop if the target was a field
    OXTDragDropForgetObject(this, true);
    
	if (!parent->dropcontrol(this))
		return False;

    // OXTObject now does things on del(), so we must make sure we finish by
    // calling its implementation.
    return OXTObject::del(p_check_flag);
}

void OXTControl::paste(void)
{
	if (OXTDefaultStackGet()->getmode() != WM_TOP_LEVEL)
		return;

	parent = OXTDefaultStackGet()->getchild(CT_THIS, kOXTEmptyString, CT_CARD);
	OXTCard *cptr = parent.GetAs<OXTCard>();
	obj_id = 0;
	//newcontrol->resetfontindex(oldstack);
	if (!OXTU_point_in_rect(cptr->getrect(), rect.x + (rect.width >> 1),
	                       rect.y + (rect.height >> 1)))
		setrect(OXTU_center_rect(cptr->getrect(), rect));
	attach(OP_NONE, false);
	if (!isdeleted() && getstack()->gettool(this) == T_POINTER && opened)
	{
		state |= CS_SELECTED;
		OXTSelectedObjectsReplace(this);
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
		layer_redrawall();
	}
}

/* The OXTRereferenceChildrenVisitor visits each of a control's descendents
 * recursively and makes sure they have a weak-proxy and that the parent is
 * updated. */
class OXTRereferenceChildrenVisitor: public OXTObjectVisitor
{
public:
    static void Visit(OXTControl *p_control)
    {
        OXTRereferenceChildrenVisitor t_visitor(p_control);
        
        /* Make sure the control has a weak proxy (needed to set the parent of
         * its children!). */
        p_control->ensure_weak_proxy();
        
        /* Now visit the controls children. */
        p_control->visit_children(0, 0, &t_visitor);
    }

private:
    OXTRereferenceChildrenVisitor(OXTObject *p_new_parent)
        : m_new_parent(p_new_parent)
    {
    }

    bool OnControl(OXTControl* p_control)
    {
        /* Update the control's parent */
        p_control->setparent(m_new_parent);
        
        /* Update its children */
        OXTRereferenceChildrenVisitor::Visit(p_control);
        
        return true;
    }
    
    OXTObject *m_new_parent;
};

void OXTControl::getplace(uint2& r_layer, uint4& r_group)
{
	r_layer = 0;
	getcard()->count(CT_LAYER, CT_UNDEFINED, this, r_layer, True);
	r_group = parent->gettype() == CT_GROUP ? parent->getid() : 0;
}

void OXTControl::undo(Ustruct *us)
{
	OXTRectangle newrect = rect;
	switch (us->type)
	{
	case UT_MOVE:
		if (!(flags & F_LOCK_LOCATION))
		{
			newrect.x -= us->ud.deltas.x;
			newrect.y -= us->ud.deltas.y;
			us->ud.deltas.x = -us->ud.deltas.x;
			us->ud.deltas.y = -us->ud.deltas.y;
		}
		break;
	case UT_SIZE:
		newrect = us->ud.rect;
		us->ud.rect = rect;
		break;
	case UT_DELETE:
		{
			OXTCard *card = (OXTCard *)parent->getcard();
            
            /* Visit the control and its children, creating weak_proxys and
             * reparenting as we go. */
            OXTRereferenceChildrenVisitor::Visit(this);
            
			OXTObjectKeeper t_keeper(this);
			s_control_host->PutBack(card, this, us->ud.place.layer, us->ud.place.group);
			// (Those that come back together are selected then)
			us->type = UT_REPLACE;
		}
		return;
	case UT_REPLACE:
		{
			uint2 t_layer;
			uint4 t_group;
			getplace(t_layer, t_group);
			// Only then the control is the record's
			if (delforundo(true))
			{
				us->type = UT_DELETE;
				us->ud.place.layer = t_layer;
				us->ud.place.group = t_group;
			}
		}
		return;
	default:
		break;
	}
	
	// MW-2011-08-18: [[ Layers ]] Set the rect.
	layer_setrect(newrect, false);
	
	// MW-2011-10-03: [[ Scrolling ]] Make sure the parent is notified.
	resizeparent();
}

// MW-2011-09-06: [[ Redraw ]] Added 'sprite' option - if true, ink and opacity are not set.
void OXTControl::draw(OXTDC *dc, const OXTRectangle &dirty, bool p_isolated, bool p_sprite)
{
	fprintf(stderr, "Control: ERROR tried to draw control id %d\n", obj_id);
}

Boolean OXTControl::kfocusset(OXTControl *target)
{
	if (target == this)
		return True;
	return False;
}

OXTControl *OXTControl::clone(Boolean attach, Object_pos p, bool invisible)
{
	fprintf(stderr, "Control: ERROR tried to clone control id %d\n", obj_id);
	return NULL;
}

size_t OXTControl::getsizeofcarddata(uint4 p_card_id, size_t& x_largest)
{
	// (Whether it is hilited there)
	return 64;
}

OXTControl *OXTControl::findnum(Chunk_term type, uint2 &num)
{
	if ((type == gettype() || type == CT_LAYER) && num-- == 0)
		return this;
	else
		return NULL;
}

OXTControl *OXTControl::findname(Chunk_term type, OXTNameRef p_name)
{
	if ((type == gettype() || type == CT_LAYER)
	        && OXTU_matchname(p_name, gettype(), getname()))
		return this;
	else
		return NULL;
}

OXTControl *OXTControl::findid(Chunk_term type, uint4 inid, Boolean alt)
{
	if ((type == gettype() || type == CT_LAYER)
	    && (inid == obj_id || (alt && inid == altid)))
		return this;
	else
		return NULL;
}

Boolean OXTControl::count(Chunk_term type, OXTObject *stop, uint2 &num)
{
	if (type == gettype() || type == CT_LAYER)
		num++;
	if (stop == this)
		return True;
	return False;
}

Boolean OXTControl::maskrect(const OXTRectangle &srect)
{
	if (!(flags & F_VISIBLE || showinvisible()))
		return False;
	OXTRectangle drect = OXTU_intersect_rect(srect, rect);
	return drect.width != 0 && drect.height != 0;
}

void OXTControl::installaccels(OXTStack *stack)
{ }

void OXTControl::removeaccels(OXTStack *stack)
{ }

OXTCdata *OXTControl::getdata(uint4 cardid, Boolean clone)
{
	return NULL;
}

void OXTControl::replacedata(OXTCdata *&data, uint4 newid)
{ }

void OXTControl::compactdata()
{ }

void OXTControl::resetfontindex(OXTStack *oldstack)
{
}

Exec_stat OXTControl::hscroll(int4 offset, Boolean doredraw)
{
	return ES_NORMAL;
}
Exec_stat OXTControl::vscroll(int4 offset, Boolean doredraw)
{
	return ES_NORMAL;
}
void OXTControl::readscrollbars()
{ }
void OXTControl::setsbrects()
{ }
void OXTControl::resetscrollbars(Boolean move)
{ }
void OXTControl::fliph()
{ }
void OXTControl::flipv()
{ }

void OXTControl::attach(Object_pos p, bool invisible)
{
	int2 v1 = rect.x;
	int2 v2 = rect.y;
	if (p == OP_CENTER && v1 == -1 && v2 == -1)
		positionrel(getcard()->getrect(), OP_CENTER, OP_MIDDLE);
	else
		if (p == OP_OFFSET)
		{
			OXTRectangle newrect = rect;
			newrect.x += OXTcloneoffset;
			newrect.y += OXTcloneoffset;
			setrect(newrect);
		}
	if (obj_id == 0)
	{
		// (The controls of a background that is pasted keep their ids. What is new comes
		// after them)
		getstack()->skipids(highestid());
		obj_id = getstack()->newid();
		
		// MW-2011-08-09: If we are attaching a group, make sure the object
		//   id's are non-zero.
		ensureids();
	}

	if (invisible)
		setflag(False, F_VISIBLE);

	parent->takecontrol(this);
	newmessage();
}

void OXTControl::drawsnapshot(OXTDC *dc, const OXTRectangle& p_rect)
{
	// MW-2011-09-06: [[ Redraw ]] Render the control isolated, but not as a sprite.
	draw(dc, p_rect, true, false);
}

bool OXTControl::setlayer(OXTCard *p_card, uint2 p_layer)
{
	return s_control_host -> Relayer(p_card, this, p_layer);
}

void OXTControl::redraw(OXTDC *dc, const OXTRectangle &dirty)
{
    // SN-2014-11-14: [[ Bug 14028 ]] Use the current control visibility state
	if (!opened || !(getflag(F_VISIBLE) || showinvisible()))
		return;

	// MW-2009-06-11: [[ Bitmap Effects ]] A control needs to be (partially)
	//   redrawn if the dirty region touches it or one of its effects.
	OXTRectangle trect = OXTU_intersect_rect(dirty, geteffectiverect());

	// OXT-Beyond: an image can take another size now, and is drawn with that one
	if (trect.width != 0 && trect.height != 0 && updaterect())
		trect = OXTU_intersect_rect(dirty, geteffectiverect());

	if (trect.width != 0 && trect.height != 0)
	{
		dc->save();
		
		dc -> setopacity(255);
		dc -> setfunction(GXcopy);
        
        /* Apply the layerClipRect property, if set. */
        if (m_layer_has_clip_rect)
        {
            trect = OXTU_intersect_rect(trect, m_layer_clip_rect);
        }
        
		dc->cliprect(trect);
        
		// MW-2011-09-06: [[ Redraw ] Make sure we draw the control normally (not
		//   as a sprite).
		draw(dc, trect, false, false);
		
		dc->restore();
	}
}

void OXTControl::sizerects(const OXTRectangle &p_object_rect, OXTRectangle r_rects[8])
{
	int2 x[3];
	int2 y[3];

	uint2 handlesize = OXTsizewidth;

	x[0] = p_object_rect.x - (handlesize >> 1);
	x[1] = p_object_rect.x + ((p_object_rect.width - handlesize) >> 1);
	x[2] = p_object_rect.x + p_object_rect.width - (handlesize >> 1);
	y[0] = p_object_rect.y - (handlesize >> 1);
	y[1] = p_object_rect.y + ((p_object_rect.height - handlesize) >> 1);
	y[2] = p_object_rect.y + p_object_rect.height - (handlesize >> 1);
	
	uint2 i;
	uint2 j;
	uint2 k = 0;
	for (i = 0 ; i < 3 ; i++)
		for (j = 0 ; j < 3 ; j++)
			if (i != 1 || j != 1)
			{
				r_rects[k].width = r_rects[k].height = handlesize;
				r_rects[k].x = x[j];
				r_rects[k].y = y[i];
				k++;
			}
}

void OXTControl::drawselection(OXTDC *dc, const OXTRectangle& p_dirty)
{
    OXTAssert(getopened() != 0 && (getflag(F_VISIBLE) || showinvisible()));
    
    if (!getselected())
    {
        return;
    }
    
	if (OXTInputIsDragging())
		return;

	dc -> setopacity(255);
    dc -> setquality(QUALITY_SMOOTH);
    dc -> setfunction(GXcopy);

    drawmarquee(dc, rect);
    
    OXTRectangle rects[8];
    sizerects(rect, rects);
    if (flags & F_LOCK_LOCATION)
        dc->setfillstyle(FillStippled, nil, 0, 0);
    else
        dc->setfillstyle(FillSolid, nil, 0, 0);
    dc->setforeground(OXTInterfaceSystemColorSettings() . selection_handle_color);

    for (uint2 i = 0; i < 8; i++)
        dc->fillarc(rects[i], 0, 360, false);
    if (flags & F_LOCK_LOCATION)
        dc->setfillstyle(FillSolid, nil, 0, 0);

    dc->setquality(QUALITY_DEFAULT);
}

// Whether an arrow is drawn white, as the words of the theme are, where the background that this
// object fills its box with is dark. It is black on every other background, and on a screen that
// has no such arrows
static bool OXTControlArrowIsWhite(OXTObject *p_back, OXTDC *p_dc)
{
	if (!OXTscreen -> haswhitearrowsondark())
		return false;

	// The colour the arrow's box is filled with (a pattern keeps black)
	OXTColor t_color;
	OXTPatternRef t_pattern = nil;
	int2 t_x, t_y;
	if (!p_back -> getforecolor(DI_BACK, False, False, t_color, t_pattern, t_x, t_y, p_dc -> gettype(), p_back))
		return false;

	// Rec. 601 luma, out of 65535
	uint32_t t_luma;
	t_luma = (299 * uint32_t(t_color . red) + 587 * uint32_t(t_color . green) + 114 * uint32_t(t_color . blue)) / 1000;
	return t_luma < 32768;
}

void OXTControl::drawarrow(OXTDC *dc, int2 x, int2 y, uint2 size,
                          Arrow_direction dir, Boolean border, Boolean hilite)
{
	OXTRectangle trect;
	OXTU_set_rect(trect, x, y, size, size);
	OXTPoint ap[5];
	int2 ho = hilite && OXTThemeGetLook() == LF_WIN95 ? 0 : -1;
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->iswidgetsupported(WTHEME_TYPE_ARROW))
	{
		//fill winfo structure for arrow
		return;//exit
	}
	switch (OXTThemeGetLook())
	{
	case LF_MOTIF:
		if (dir == AD_UP || dir == AD_DOWN)
		{
			ap[0].x = x + (size >> 1);
			if (dir == AD_UP)
			{
				ap[1].x = x + size - 1;
				ap[2].x = x + 1;
				ap[0].y = y + 1;
				ap[1].y = ap[2].y = y + size - 2;
			}
			else
			{
				ap[1].x = x + 1;
				ap[2].x = x + size - 1;
				ap[0].y = y + size - 1;
				ap[1].y = ap[2].y = y + 1;
			}
		}
		else
		{
			ap[0].y = y + (size >> 1);
			if (dir == AD_LEFT)
			{
				ap[0].x = x;
				ap[1].x = ap[2].x = x + size - 2;
				ap[1].y = y + size - 1;
				ap[2].y = y + 1;
			}
			else
			{
				ap[0].x = x + size - 1;
				ap[1].x = ap[2].x = x + 1;
				ap[1].y = y + 1;
				ap[2].y = y + size - 1;
			}
		}
		setforeground(dc, DI_BACK, False);
		dc->fillpolygon(ap, 3);
		uint1 i;
		for (i = 0 ; i < 2 ; i++)
		{
			setforeground(dc, flags & F_3D ? DI_BOTTOM : DI_BORDER, hilite);
			if (dir == AD_UP || dir == AD_LEFT)
				dc->drawlines(ap, 3);
			else
				dc->drawline(ap[0].x, ap[0].y, ap[2].x, ap[2].y);
			setforeground(dc, flags & F_3D ? DI_TOP : DI_BORDER, hilite);
			if (dir == AD_UP || dir == AD_LEFT)
				dc->drawline(ap[0].x, ap[0].y, ap[2].x, ap[2].y);
			else
				dc->drawlines(ap, 3);
			switch (dir)
			{
			case AD_UP:
				ap[0].y++;
				ap[1].x--;
				ap[1].y--;
				ap[2].x++;
				ap[2].y--;
				break;
			case AD_DOWN:
				ap[0].y--;
				ap[1].x++;
				ap[1].y++;
				ap[2].x--;
				ap[2].y++;
				break;
			case AD_LEFT:
				ap[0].x++;
				ap[1].y--;
				ap[1].x--;
				ap[2].y++;
				ap[2].x--;
				break;
			case AD_RIGHT:
				ap[0].x--;
				ap[1].y++;
				ap[1].x++;
				ap[2].y--;
				ap[2].x++;
				break;
			}
		}
	default:
		{
			if (border)
			{
				if (flags & F_OPAQUE && hilite && IsMacLF())
					setforeground(dc, DI_HILITE, False);
				else
					if (gettype() == CT_SCROLLBAR && parent->gettype() == CT_FIELD)
						parent->getparent()->setforeground(dc, DI_BACK, False);
					else
						setforeground(dc, DI_BACK, False);
				dc->fillrect(trect);
			}
			if (IsMacLF())
				size += 2;
			uint2 abase = (size >> 1) - 2;
			if (IsMacLF())
				abase++;
			uint2 aheight = abase >> 1;
			uint2 abp = (size - abase) >> 1;
			uint2 ahp = (size - aheight) >> 1;
			if (dir == AD_UP || dir == AD_DOWN)
			{
				ap[0].x = x + abp + ho;
				ap[1].x = ap[0].x + abase;
				ap[2].x = ap[0].x + aheight;
				if (dir == AD_UP)
				{
					ap[2].y = y + ahp + ho;
					ap[0].y = ap[1].y = ap[2].y + aheight;
				}
				else
				{
					ap[0].y = ap[1].y = y + ahp + ho;
					ap[2].y = ap[0].y + aheight;
				}
				ap[3] = ap[2];
				if (abase & 1)
					ap[2].x++;
				ap[4] = ap[0];
			}
			else
			{
				ap[0].y = y + abp + ho;
				ap[1].y = ap[0].y + abase;
				ap[2].y = ap[0].y + aheight;
				if (dir == AD_RIGHT)
				{
					ap[0].x = ap[1].x = x + ahp + ho;
					ap[2].x = ap[0].x + aheight;
				}
				else
				{
					ap[2].x = x + ahp + ho;
					ap[0].x = ap[1].x = ap[2].x + aheight;
				}
				ap[3] = ap[2];
				if (abase & 1)
					ap[2].y++;
				ap[4] = ap[0];
			}
			if (flags & F_OPAQUE)
				if (hilite && !border && IsMacLF())
					setforeground(dc, DI_BACK, False, True);
				else
					if (flags & F_DISABLED && OXTThemeGetLook() != LF_MOTIF)
						dc->setforeground(dc->getgray());
					// (the object whose colour the box is filled with, above)
					else if (OXTControlArrowIsWhite(gettype() == CT_SCROLLBAR && parent->gettype() == CT_FIELD
					                               ? parent->getparent() : this, dc))
						dc->setforeground(dc->getwhite());
					else
						dc->setforeground(dc->getblack());
			else
				setforeground(dc, DI_FORE, False);
			dc->fillpolygon(ap, 5);
			dc->drawlines(ap, 5);
			if (border)
			{
				if (IsMacLF())
				{
					size -= 2;
					OXTU_set_rect(trect, x, y, size, size);
					draw3d(dc, trect, hilite ? ETCH_SUNKEN : ETCH_RAISED, 1);
				}
				else
				{
					OXTU_set_rect(trect, x, y, size, size);
					if (hilite)
						drawborder(dc, trect, 1);
					else
						draw3d(dc, trect, ETCH_RAISED_SMALL, DEFAULT_BORDER);
				}
			}
		}
		break;
	}
}

Boolean OXTControl::moveable()
{
	return !(flags & F_LOCK_LOCATION);
}

void OXTControl::newmessage()
{
	bool t_success;
	t_success = true;
	
	OXTAutoStringRef t_message_str;
	if (t_success)
		t_success = OXTStringFormat(&t_message_str, "new%s", gettypestring());
	
	OXTNewAutoNameRef t_message;
	if (t_success)
		t_success = OXTNameCreate(*t_message_str, &t_message);
	
	if (t_success)
		message(*t_message);

	if (gettype() == CT_GROUP)
		message(OXTM_new_background);
}

void OXTControl::enter()
{
    OXTControlHandle t_this(this);
    
    if (focused.IsValid() && !focused.IsBoundTo(this))
    {
        leave();
    }
    
    if (!t_this.IsValid())
    {
        return;
    }
    
	if (OXTDragDropIsTarget())
	{
		OXTDragDropSetAction(DRAG_ACTION_NONE);
		OXTDragDropSetDestination(this);
        
        // Give the script a chance to respond to the drag operation. If it
        // doesn't complete successfully or passes, attempt an
        // automatic drag-drop operation (if this is a field object).
		if (message(OXTM_drag_enter) != ES_NORMAL)
			dragentered();
	}
	else
		message(OXTM_mouse_enter);
    // AL-2013-01-14: [[ Bug 11343 ]] Add timer if the object handles mouseWithin in the behavior chain.
    if(!t_this.IsValid())
    {
        return;
    }
    if (handlesmessage(OXTM_mouse_within) && !hasownhandler(HH_IDLE))
		OXTscreen->addtimer(this, OXTM_idle, OXTInterfaceRateSettings() . idle_rate);
	if (getstack()->gettool(this) == T_BROWSE)
		s_control_host->SetToolTip(tooltip);
	focused = this;
}

void OXTControl::leave()
{
	OXTControlHandle oldfocused = focused;
	if (OXTDragDropIsTarget())
	{
		if (oldfocused.IsValid())
        {
            oldfocused->dragleft(getstack());
            oldfocused->message(OXTM_drag_leave);
        }
		OXTDragDropSetAction(DRAG_ACTION_NONE);
		OXTDragDropSetDestination(nil);
	}
	else if (oldfocused.IsValid())
    {
		oldfocused->message(OXTM_mouse_leave);
    }
    
    focused = nullptr;
}

Boolean OXTControl::sbfocus(int2 x, int2 y, OXTScrollbar *hsb, OXTScrollbar *vsb)
{
	if (state & (CS_HSCROLL | CS_VSCROLL))
	{
		// OXT-Beyond: a handler of scrollbarDrag can delete it
		OXTObjectKeeper t_keeper(this);
		if (state & CS_HSCROLL && hsb != nil)
			hsb->mfocus(x, y);
		else if (vsb != nil)
			vsb->mfocus(x, y);
		readscrollbars();
		OXTscreen->sync(getw());
		mx = x;
		my = y;
		message_with_args(OXTM_mouse_move, x, y);
		return True;
	}
	else
		if (!(state & CS_SELECTED) &&
		    ((flags & F_HSCROLLBAR && OXTU_point_in_rect(hsb->getrect(), x, y)) ||
		     (flags & F_VSCROLLBAR && OXTU_point_in_rect(vsb->getrect(), x, y))) &&
		    (gettype() == CT_GROUP || getstack()->gettool(this) == T_BROWSE))
		{
			if(OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemepropbool(WTHEME_PROP_SUPPORTHOVERING))
			{
				if (flags & F_HSCROLLBAR && OXTU_point_in_rect(hsb->getrect(), x, y))
					hsb->mfocus(x, y);
				else if (flags & F_VSCROLLBAR && OXTU_point_in_rect(vsb->getrect(), x, y))
					vsb->mfocus(x, y);
			}
			mx = x;
			my = y;
			
			bool t_drag_move;
			t_drag_move = OXTDragDropIsTarget();
			
			OXTObject *t_target;
			if (gettype() == CT_GROUP)
				t_target = getcard();
			else
				t_target = this;

			t_target -> message_with_args(t_drag_move ? OXTM_drag_move : OXTM_mouse_move, x, y);

			return True;
		}
		else
		{
			if (hsb != NULL)
				hsb -> munfocus();
			if (vsb != NULL)
				vsb -> munfocus();
		}
	return False;
}

Boolean OXTControl::sbdown(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb)
{
	OXTObjectKeeper t_keeper(this);
	if (flags & F_HSCROLLBAR && OXTU_point_in_rect(hsb->getrect(), mx, my))
	{
		state |= CS_HSCROLL;
		hsb->mfocus(mx, my);
		hsb->mdown(which);
		readscrollbars();
		return True;
	}
	if (flags & F_VSCROLLBAR && OXTU_point_in_rect(vsb->getrect(), mx, my))
	{
		state |= CS_VSCROLL;
		vsb->mfocus(mx, my);
		vsb->mdown(which);
		readscrollbars();
		return True;
	}
	return False;
}

// MW-2007-08-30: [[ Bug 3118 ]] This can be called when hsb or vsb are NULL causing
//   a crash.
Boolean OXTControl::sbup(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb)
{
	OXTObjectKeeper t_keeper(this);
	if (state & CS_HSCROLL)
	{
		state &= ~CS_HSCROLL;
		if (hsb != NULL)
			hsb->mup(which, false);
		readscrollbars();
		return True;
	}
	if (state & CS_VSCROLL)
	{
		state &= ~CS_VSCROLL;
		if (vsb != NULL)
			vsb->mup(which, false);
		readscrollbars();
		return True;
	}
	return False;
}

Boolean OXTControl::sbdoubledown(uint2 which, OXTScrollbar *hsb,
                                OXTScrollbar *vsb)
{
	OXTObjectKeeper t_keeper(this);
	if (flags & F_HSCROLLBAR
	        && OXTU_point_in_rect(hsb->getrect(), mx, my))
	{
		state |= CS_HSCROLL;
		hsb->doubledown(which);
		readscrollbars();
		return True;
	}
	if (flags & F_VSCROLLBAR
	        && OXTU_point_in_rect(vsb->getrect(), mx, my))
	{
		state |= CS_VSCROLL;
		vsb->doubledown(which);
		readscrollbars();
		return True;
	}
	return False;
}

Boolean OXTControl::sbdoubleup(uint2 which, OXTScrollbar *hsb, OXTScrollbar *vsb)
{
	OXTObjectKeeper t_keeper(this);
	if (state & CS_HSCROLL)
	{
		state &= ~CS_HSCROLL;
		if (hsb != NULL)
			hsb->doubleup(which);
		readscrollbars();
		return True;
	}
	if (state & CS_VSCROLL)
	{
		state &= ~CS_VSCROLL;
		if (vsb != NULL)
			vsb->doubleup(which);
		readscrollbars();
		return True;
	}
	return False;
}

// OXT-Beyond: takes away the scrollbar of a field or a group. A script can do that in a
//   handler of the message that this very scrollbar sends when the mouse moves it. It was
//   freed at once then, which ended the engine. Now that is as with any other object that a
//   script deletes, and who still needs it can keep it (OXTObjectKeeper)
void OXTControl::discardscrollbar(OXTScrollbar *&x_scrollbar)
{
	if (x_scrollbar == nullptr)
		return;

	while (x_scrollbar->getopened() != 0)
		x_scrollbar->close();
	x_scrollbar->removereferences();
	x_scrollbar->scheduledelete();
	x_scrollbar = nullptr;
}

Exec_stat OXTControl::setsbprop(Properties which, bool p_enable,
                               int4 tx, int4 ty, uint2 &sbw,
                               OXTScrollbar *&hsb, OXTScrollbar *&vsb,
                               Boolean &dirty)
{
	dirty = False;
	Exec_stat stat = ES_NORMAL;
	switch (which)
	{
	case P_HSCROLLBAR:
		dirty = getflag(F_HSCROLLBAR) != p_enable;
		if (p_enable)
			flags |= F_HSCROLLBAR;
		else
			flags &= ~F_HSCROLLBAR;
	
		if (dirty)
		{
			if (flags & F_HSCROLLBAR)
			{
				hsb = s_control_host->CreateScrollbar();
				hsb->setparent(this);
				hsb->setflag(False, F_TRAVERSAL_ON);
				hsb->setflag(flags & F_3D, F_3D);
				hsb->setflag(flags & F_DISABLED, F_DISABLED);
				if (opened)
				{
					// MW-2010-12-10: [[ Out-of-bound Scroll ]] Make sure we reset the scroll to be in
					//   bounds when we display the scrollbar.
					hscroll(0, True);
					
					hsb->open();
					OXTRectangle trect = hsb->getrect();
					sbw = trect.height;
					trect.width = trect.height + 1; // make sure SB is horizontal
					hsb->setrect(trect);
					setsbrects();
				}
				hsb->allowmessages(False);
			}
			else
			{
				// PM-2015-07-16: [[ Bug 11569 ]] Unset CS_HSCROLL when the hscrollBar of a control is set to false
			    state &= ~CS_HSCROLL;
				discardscrollbar(hsb);
				if (opened)
					setsbrects();
			}

			// MW-2011-09-21: [[ Layers ]] Changing the property affects the
			//   object's adorned status.
			m_layer_attr_changed = true;
		}
		break;
	case P_VSCROLLBAR:
		dirty = getflag(F_VSCROLLBAR) != p_enable;
		if (p_enable)
			flags |= F_VSCROLLBAR;
		else
			flags &= ~F_VSCROLLBAR;
		
		if (dirty)
		{
			if (flags & F_VSCROLLBAR)
			{
				vsb = s_control_host->CreateScrollbar();
				vsb->setparent(this);
				vsb->setflag(False, F_TRAVERSAL_ON);
				vsb->setflag(flags & F_3D, F_3D);
				vsb->setflag(flags & F_DISABLED, F_DISABLED);
				if (opened)
				{
					// MW-2010-12-10: [[ Out-of-bound Scroll ]] Make sure we reset the scroll to be in
					//   bounds when we display the scrollbar.
					vscroll(0, True);
					
					vsb->open();
					sbw = vsb->getrect().width;
					setsbrects();
				}
				vsb->allowmessages(False);
			}
			else
			{
				// PM-2015-07-16: [[ Bug 11569 ]] Unset CS_VSCROLL when the vscrollBar of a control is set to false
				state &= ~CS_VSCROLL;
				discardscrollbar(vsb);
				if (opened)
					setsbrects();
			}

			// MW-2011-09-21: [[ Layers ]] Changing the property affects the
			//   object's adorned status.
			m_layer_attr_changed = true;
		}
		break;
			
	default:
		break;
	}
	return stat;
}

void OXTControl::grab()
{
	if (state & CS_MFOCUSED)
	{
		state |= CS_GRAB;
		xoffset = mx - rect.x;
		yoffset = my - rect.y;
	}
}

void OXTControl::ungrab(uint2 which)
{
	state &= ~CS_GRAB;
	
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();

	message_with_args(OXTM_mouse_up, which);
}

void OXTControl::drawfocus(OXTDC *dc, const OXTRectangle &dirty)
{
	if (OXTThemeGetLook() == LF_WIN95 || extraflags & EF_NO_FOCUS_BORDER)
		return;
	OXTRectangle trect;
	trect = OXTU_reduce_rect(rect, -OXTfocuswidth);
	// (A theme draws it inside of a control that has nothing beyond its rect drawn again, as
	// an image: around it, it would stay on the screen when the focus has gone)
	if (OXTThemeGetCurrent() == NULL ||
		!OXTThemeGetCurrent() -> drawfocusborder(dc, dirty, gettransient() == 0 ? rect : trect))
	{
		setforeground(dc, DI_FOCUS, False, True);
		if (IsMacEmulatedLF())
			trect = OXTU_reduce_rect(trect, 1);
		drawborder(dc, trect, OXTfocuswidth);
	}
}


void OXTControl::getwidgetthemeinfo(OXTWidgetInfo &widgetinfo)
{
	uint4 wstate = 0;
	if (flags & F_DISABLED)
		wstate |= WTHEME_STATE_DISABLED;
	else
		if (state & CS_MFOCUSED && !(state & CS_SELECTED)
		        && OXTU_point_in_rect(rect, mx, my))
			wstate |= WTHEME_STATE_PRESSED;
	widgetinfo.state = wstate;
	widgetinfo.part = WTHEME_PART_UNDEFINED;
	widgetinfo.attributes = WTHEME_ATT_CLEAR;
	widgetinfo.datatype = WTHEME_DATA_NONE;
	widgetinfo.data = NULL;
	widgetinfo.whichobject = this;
}

void OXTControl::unlink(OXTControl *p_control)
{
}

// MW-2011-08-18: [[ Layers ]] The effective rect is the rect encompassing the
//   control on *it's* layer, any recursive affected area due to nested effects
//   is handled by the layer mechanism.
OXTRectangle OXTControl::geteffectiverect(void) const
{
	OXTRectangle t_rect;
	t_rect = OXTU_reduce_rect(rect, -gettransient());

	if (m_bitmap_effects != nil)
		OXTBitmapEffectsComputeBounds(m_bitmap_effects, t_rect, t_rect);

	return t_rect;
}

OXTObject *OXTControl::hittest(int32_t x, int32_t y)
{
	if (!(flags & F_VISIBLE || showinvisible()) ||
	    (flags & F_DISABLED && getstack()->gettool(this) == T_BROWSE))
		return nil;
	
	OXTRectangle r;
	OXTU_set_rect(r, x, y, 1, 1);
	if (maskrect(r))
		return this;
	return nil;
}
