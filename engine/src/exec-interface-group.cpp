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
#include "oxtio.h"
#include "sysdefs.h"

#include "oxterror.h"
#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "util.h"
#include "group.h"
#include "image.h"
#include "redraw.h"
#include "scrolbar.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTGroup::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_CANT_DELETE, Bool, OXTGroup, CantDelete)
	DEFINE_RW_OBJ_PROPERTY(P_MENU_USES_HILITE_COLOR, Bool, OXTObject, MenuUsesHiliteColor)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_SEARCH, Bool, OXTGroup, DontSearch)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_PICT, Bool, OXTGroup, ShowPict)
	DEFINE_RW_OBJ_PART_PROPERTY(P_RADIO_BEHAVIOR, Bool, OXTGroup, RadioBehavior)
	DEFINE_RW_OBJ_PROPERTY(P_TAB_GROUP_BEHAVIOR, Bool, OXTGroup, TabGroupBehavior)
	DEFINE_RW_OBJ_PART_PROPERTY(P_HILITED_BUTTON, Int16, OXTGroup, HilitedButton)
	DEFINE_RW_OBJ_PART_PROPERTY(P_HILITED_BUTTON_ID, Int16, OXTGroup, HilitedButtonId)
	DEFINE_RW_OBJ_PART_PROPERTY(P_HILITED_BUTTON_NAME, String, OXTGroup, HilitedButtonName)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_NAME, Bool, OXTGroup, ShowName)
	DEFINE_RW_OBJ_PROPERTY(P_LABEL, String, OXTGroup, Label)
	DEFINE_RW_OBJ_PROPERTY(P_UNICODE_LABEL, BinaryString, OXTGroup, UnicodeLabel)
	DEFINE_RW_OBJ_PROPERTY(P_HSCROLL, Int32, OXTGroup, HScroll)
	DEFINE_RW_OBJ_PROPERTY(P_VSCROLL, Int32, OXTGroup, VScroll)
	DEFINE_RW_OBJ_PROPERTY(P_UNBOUNDED_HSCROLL, Bool, OXTGroup, UnboundedHScroll)
	DEFINE_RW_OBJ_PROPERTY(P_UNBOUNDED_VSCROLL, Bool, OXTGroup, UnboundedVScroll)
	DEFINE_RW_OBJ_PROPERTY(P_HSCROLLBAR, Bool, OXTGroup, HScrollbar)
	DEFINE_RW_OBJ_PROPERTY(P_VSCROLLBAR, Bool, OXTGroup, VScrollbar)
	DEFINE_RW_OBJ_PROPERTY(P_SCROLLBAR_WIDTH, Int16, OXTGroup, ScrollbarWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_LEFT, Int16, OXTGroup, FormattedLeft)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int16, OXTGroup, FormattedHeight)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_TOP, Int16, OXTGroup, FormattedTop)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int16, OXTGroup, FormattedWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_RECT, Rectangle, OXTGroup, FormattedRect)
	DEFINE_RW_OBJ_PROPERTY(P_BACKGROUND_BEHAVIOR, Bool, OXTGroup, BackgroundBehavior)
	DEFINE_RW_OBJ_PROPERTY(P_SHARED_BEHAVIOR, Bool, OXTGroup, SharedBehavior)
	DEFINE_RW_OBJ_PROPERTY(P_BOUNDING_RECT, OptionalRectangle, OXTGroup, BoundingRect)
	DEFINE_RW_OBJ_PROPERTY(P_BACK_SIZE, Point, OXTGroup, BackSize)
	DEFINE_RW_OBJ_PROPERTY(P_SELECT_GROUPED_CONTROLS, Bool, OXTGroup, SelectGroupedControls)
    DEFINE_RO_OBJ_LIST_PROPERTY(P_CARD_NAMES, LinesOfString, OXTGroup, CardNames)
    DEFINE_RO_OBJ_LIST_PROPERTY(P_CARD_IDS, LinesOfLooseUInt, OXTGroup, CardIds)
    // MERG-2013-05-01: [[ ChildControlProps ]] Add ability to list both
    //   immediate and all descendent controls of a group.
    DEFINE_RO_OBJ_PART_PROPERTY(P_CONTROL_IDS, String, OXTGroup, ControlIds)
	DEFINE_RO_OBJ_PART_PROPERTY(P_CONTROL_NAMES, String, OXTGroup, ControlNames)
    DEFINE_RO_OBJ_PROPERTY(P_CHILD_CONTROL_IDS, String, OXTGroup, ChildControlIds)
	DEFINE_RO_OBJ_PROPERTY(P_CHILD_CONTROL_NAMES, String, OXTGroup, ChildControlNames)
    // MERG-2013-06-02: [[ GrpLckUpdates ]] Handle setting of the lockUpdates property.
    DEFINE_RW_OBJ_PROPERTY(P_LOCK_UPDATES, Bool, OXTGroup, LockUpdates)
    // MERG-2013-08-12: [[ ClipsToRect ]] If true group clips to the set rect rather than the rect of children
    DEFINE_RW_OBJ_PROPERTY(P_CLIPS_TO_RECT, Bool, OXTGroup, ClipsToRect)
    // PM-2015-07-02: [[ Bug 13262 ]] Make sure we attach/detach the player when showing/hiding a group that has a player
};

OXTObjectPropertyTable OXTGroup::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

void OXTGroup::SetChildDisabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	OXTRedrawLockScreen();
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		OXTErrorsLocked t_locked;
		do
		{
			cptr -> SetDisabled(ctxt, part, setting);
			// MM-2012-09-05: [[ Property Listener ]] Make sure any group props which also effect children send the propertyChanged message to listeners of the children.
			cptr -> signallisteners(setting ? P_DISABLED : P_ENABLED);
			cptr = cptr->next();
		}
		while (cptr != controls);
	}

	if (vscrollbar != NULL)
	{
		vscrollbar->setflag(flags & F_3D, F_3D);
		vscrollbar->setflag(flags & F_OPAQUE, F_OPAQUE);
		vscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
	}
	if (hscrollbar != NULL)
	{
		hscrollbar->setflag(flags & F_3D, F_3D);
		hscrollbar->setflag(flags & F_OPAQUE, F_OPAQUE);
		hscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
	}

	OXTRedrawUnlockScreen();
}

void OXTGroup::UpdateBorder(void)
{
    if (computeminrect(False))
        Redraw();

    // OXT-Beyond: the scrollbars lie inside the border. Those of a group with
    //   lockLoc on stayed where they were until the group was opened again.
    if (opened && flags & F_SCROLLBAR)
        setsbrects();
}

void OXTGroup::UpdateMargins()
{
    if (leftmargin == defaultmargin && rightmargin == defaultmargin
        && topmargin == defaultmargin && bottommargin == defaultmargin)
        flags &= ~F_MARGINS;
    else
        flags |= F_MARGINS;
    
    bool t_dirty;
    t_dirty = computeminrect(False);
    resetscrollbars(False);
    
    if (t_dirty)
        Redraw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTGroup::GetCantDelete(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_G_CANT_DELETE);
}

void OXTGroup::SetCantDelete(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_G_CANT_DELETE))
		Redraw();
}

void OXTGroup::GetDontSearch(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_G_DONT_SEARCH);
}

void OXTGroup::SetDontSearch(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_G_DONT_SEARCH))
		Redraw();
}

void OXTGroup::GetShowPict(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = true;
}

void OXTGroup::SetShowPict(OXTExecContext& ctxt, bool setting)
{
	//NO OP
}

void OXTGroup::GetRadioBehavior(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
	r_setting = getflag(F_RADIO_BEHAVIOR);
}

void OXTGroup::SetRadioBehavior(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_RADIO_BEHAVIOR);

	radio(part, kfocused);
	radio(part, mfocused);

	if (t_dirty)
		Redraw();
}

void OXTGroup::GetTabGroupBehavior(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_TAB_GROUP_BEHAVIOR);
}

void OXTGroup::SetTabGroupBehavior(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_TAB_GROUP_BEHAVIOR))
		Redraw();
}

void OXTGroup::GetHilitedButton(OXTExecContext& ctxt, uint32_t part, integer_t& r_button)
{
	if (controls != NULL)
	{
        bool t_found;
        t_found = false;
		OXTControl *cptr = controls;
		uint2 which = 1;
		do
		{
			if (cptr->gettype() == CT_BUTTON)
			{
				OXTButton *bptr = (OXTButton *)cptr;
				if (!(mgrabbed == True && cptr == mfocused)
                    && !bptr->gethilite(part).isFalse())
                {
                    t_found = true;
					break;
                }
				which++;
			}
			cptr = cptr->next();
		}
		while (cptr != controls);
        // PM-2014-12-08: [[ Bug 14170 ]] Return 0 in case there is no hilitedButton
		r_button = (t_found ? (integer_t)which : 0);
	}
	else
		r_button = 0;
}
void OXTGroup::SetHilitedButton(OXTExecContext& ctxt, uint32_t part, integer_t p_button)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		uint2 which = 1;
		do
		{
			if (cptr->gettype() == CT_BUTTON)
			{
				OXTButton *bptr = (OXTButton *)cptr;
				bptr->resethilite(part, p_button == (integer_t)which);
				which++;
			}
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

void OXTGroup::GetHilitedButtonId(OXTExecContext& ctxt, uint32_t part, integer_t& r_id)
{
	OXTButton *bptr = gethilitedbutton(part);
	if (bptr != NULL)
		r_id = bptr->getid();
	else
		r_id = 0;
}

void OXTGroup::SetHilitedButtonId(OXTExecContext& ctxt, uint32_t part, integer_t p_id)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if (cptr->gettype() == CT_BUTTON)
			{
				OXTButton *bptr = (OXTButton *)cptr;
				bptr->resethilite(part, p_id == (integer_t) bptr->getid());
			}
			cptr = (OXTControl *)cptr->next();
		}
		while (cptr != controls);
	}
}

void OXTGroup::GetHilitedButtonName(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_name)
{
    OXTButton *bptr = gethilitedbutton(part);
    if (bptr != NULL)
        bptr -> GetShortName(ctxt, r_name);
    else
        r_name = OXTValueRetain(kOXTEmptyString);
}

void OXTGroup::SetHilitedButtonName(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_name)
{
	if (controls != NULL)
	{
		OXTControl *cptr = controls;
		do
		{
			if (cptr->gettype() == CT_BUTTON)
			{
				OXTButton *bptr = (OXTButton *)cptr;
                // SN-2014-04-08 [[ Bug 12150 ]] LiveCode crashes when changing the window kind
                // Clicking on the button attemps to hilite the option "title,menu,maximize,minimise,close"
                // but only "title,menu,minimize,maximise,close" exists, returning a nil NameRef
                OXTNameRef t_nameref;
                t_nameref = OXTNameLookupCaseless(p_name);
                if (t_nameref != nil)
                    bptr->resethilite(part, bptr->hasname(t_nameref));
                else
                    bptr->resethilite(part, false);
			}
			cptr = cptr->next();
		}
		while (cptr != controls);
	}
}

void OXTGroup::GetShowName(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_NAME);
}

void OXTGroup::SetShowName(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_NAME))
	{
		// MW-2011-09-21: [[ Layers ]] Changing the showName property
		//   affects the layer attrs.
		m_layer_attr_changed = true;

		// OXT-Beyond: a group with lockLoc on, or with its size unchanged for
		//   another reason, went on showing its name, or none.
		computeminrect(False);
		if (opened)
			setsbrects();
		Redraw();
	}
}

void OXTGroup::GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label)
{
	r_label = OXTValueRetain(label);
}

void OXTGroup::SetLabel(OXTExecContext& ctxt, OXTStringRef p_label)
{
	OXTValueAssign(label, p_label);
	flags |= F_LABEL;
	Redraw();
}

void OXTGroup::GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label)
{
	OXTDataRef t_data;
	if (OXTStringEncode(label, kOXTStringEncodingUTF16, false, t_data))
	{
		r_label = t_data;
		return;
	}

	ctxt.Throw();
}

void OXTGroup::SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label)
{
	OXTStringRef t_string;
	if (OXTStringDecode(p_label, kOXTStringEncodingUTF16, false, t_string))
	{
		OXTValueAssign(label, t_string);
		return;
	}
	
	ctxt.Throw();
}

void OXTGroup::GetHScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = scrollx;
}

void OXTGroup::SetHScroll(OXTExecContext& ctxt, integer_t p_scroll)
{
	DoSetHScroll(ctxt, scrollx, p_scroll);
	
	if (!ctxt . HasError())
		boundcontrols();
}

void OXTGroup::GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = scrolly;
}

void OXTGroup::SetVScroll(OXTExecContext& ctxt, integer_t p_scroll)
{
	DoSetVScroll(ctxt, scrolly, p_scroll);
	
	if (!ctxt . HasError())
		boundcontrols();
}

void OXTGroup::GetUnboundedHScroll(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_UNBOUNDED_HSCROLL);
}

void OXTGroup::SetUnboundedHScroll(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_UNBOUNDED_HSCROLL);
	
	if (opened && !getflag(F_UNBOUNDED_HSCROLL))
		hscroll(0, True);

	if (t_dirty)
		Redraw();
}

void OXTGroup::GetUnboundedVScroll(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_UNBOUNDED_VSCROLL);
}

void OXTGroup::SetUnboundedVScroll(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_UNBOUNDED_VSCROLL);
	
	if (opened && !getflag(F_UNBOUNDED_VSCROLL))
		vscroll(0, True);

	if (t_dirty)
		Redraw();
}

void OXTGroup::GetHScrollbar(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HSCROLLBAR);
}

void OXTGroup::SetHScrollbar(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_HSCROLLBAR))
	{	
		DoSetHScrollbar(ctxt, hscrollbar, scrollbarwidth);
		if (!ctxt . HasError())
			boundcontrols();
		Redraw();
	}
}

void OXTGroup::GetVScrollbar(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_VSCROLLBAR);
}

void OXTGroup::SetVScrollbar(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_VSCROLLBAR))
	{	
		DoSetVScrollbar(ctxt, vscrollbar, scrollbarwidth);
		if (!ctxt . HasError())
			boundcontrols();
		Redraw();
	}
}

void OXTGroup::GetScrollbarWidth(OXTExecContext& ctxt, integer_t& r_width)
{
	r_width = scrollbarwidth;
}

void OXTGroup::SetScrollbarWidth(OXTExecContext& ctxt, integer_t p_width)
{
	if (scrollbarwidth != p_width)
	{
		DoSetScrollbarWidth(ctxt, scrollbarwidth, p_width);
		Redraw();
	}
}

void OXTGroup::GetFormattedLeft(OXTExecContext& ctxt, integer_t& r_left)
{
	r_left = minrect . x;
}

void OXTGroup::GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height)
{
	r_height = minrect . height;
}

void OXTGroup::GetFormattedTop(OXTExecContext& ctxt, integer_t& r_top)
{
	r_top = minrect . y;
}

void OXTGroup::GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width)
{
	r_width = minrect . width;
}

void OXTGroup::GetFormattedRect(OXTExecContext& ctxt, OXTRectangle& r_rect)
{
	r_rect = minrect;
}

void OXTGroup::GetBackgroundBehavior(OXTExecContext& ctxt, bool& r_setting)
{
	// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than F_GROUP_ONLY.
	r_setting = isbackground();
}

void OXTGroup::SetBackgroundBehavior(OXTExecContext& ctxt, bool setting)
{
	// MW-2011-08-09: [[ Groups ]] backgroundBehavior maps to !F_GROUP_ONLY.
	//   We can only set the flag to true on non-nested groups.
	changeflag(setting, F_GROUP_ONLY);
	flags ^= F_GROUP_ONLY;

	// Compute whether the parent is a group
	bool t_parent_is_group;
	t_parent_is_group = false;
	if (getparent() != nil && getparent() -> gettype() == CT_GROUP)
		t_parent_is_group = true;
	else if (getstack() -> isediting())
		t_parent_is_group = true;
		
	// MW-2011-08-09: [[ Groups ]] If setting a group to background, make sure it is not nested.
	if (isbackground() && t_parent_is_group)
	{
		setflag(True, F_GROUP_ONLY);
		ctxt . LegacyThrow(EE_GROUP_CANNOTBEBGORSHARED);
		return;
	}

	// MW-2011-08-10: [[ Groups ]] If the group is now a background, make sure it is also shared.
	if (isbackground())
		setflag(True, F_GROUP_SHARED);
}
void OXTGroup::GetSharedBehavior(OXTExecContext& ctxt, bool& r_setting)
{
	// MW-2011-08-09: [[ Groups ]] Returns whether the group is shared.
	r_setting = isshared() && (!parent || parent -> gettype() == CT_CARD);
}

void OXTGroup::SetSharedBehavior(OXTExecContext& ctxt, bool setting)
{
	// MW-2011-08-09: [[ Groups ]] sharedBehavior maps to F_GROUP_SHARED.
	//   We can only set the flag to true on non-nested groups.
	//   We can only set the flag to false on groups that are placed on a single card.
	bool t_was_shared;
	t_was_shared = isshared();
	changeflag(setting, F_GROUP_SHARED);

	// Compute whether the parent is a group
	bool t_parent_is_group;
	t_parent_is_group = false;
	if (getparent() != nil && getparent() -> gettype() == CT_GROUP)
		t_parent_is_group = true;
	else if (getstack() -> isediting())
		t_parent_is_group = true;
		
	// MW-2011-08-09: [[ Groups ]] If setting a group to shared, make sure it is not nested.
	if (isshared() && t_parent_is_group)
	{
		// (One that relayer has put into a group may be on other cards still)
		setflag(t_was_shared, F_GROUP_SHARED);
		ctxt . LegacyThrow(EE_GROUP_CANNOTBEBGORSHARED);
		return;
	}
	
	// MW-2011-08-09: [[ Groups ]] If setting a group to non-shared, make sure it is on a single card.
	if (!isshared())
	{
		int t_found;
		t_found = 0;
		OXTCard *t_cards;
		t_cards = getstack() -> getcards();
		OXTCard *t_card;
		t_card = t_cards;
		if (t_card != nil)
			do
			{
				if (t_card -> getchildid(getid()))
				{
					t_found += 1;
					if (t_found > 1)
						break;
				}
				t_card = t_card -> next();
			}
			while(t_card != t_cards);

		// MW-2011-08-09: If the found count is 0 or more than 1, we cannot turn the shared flag off.
		// (Nor when it is in a group and on a card besides)
		if (t_found != 1 || getstack() -> getgroupwith(this) != nil)
		{
			setflag(True, F_GROUP_SHARED);
			ctxt . LegacyThrow(EE_GROUP_CANNOTBENONSHARED);
		}
	}
}

void OXTGroup::GetBoundingRect(OXTExecContext& ctxt, OXTRectangle*& r_rect)
{
	if (flags & F_BOUNDING_RECT)
		*r_rect = minrect;
	else
		r_rect = nil;
}

void OXTGroup::SetBoundingRect(OXTExecContext& ctxt, OXTRectangle* p_rect)
{
	bool t_dirty;
	t_dirty = false; 

	if (p_rect == nil)
	{
		flags &= ~F_BOUNDING_RECT;
		t_dirty = computeminrect(False);
	}
	else
	{
		if (minrect . x != p_rect -> x || minrect . y != p_rect -> y || 
			minrect . width != p_rect -> width || minrect . height != p_rect -> height)
		{
			minrect = *p_rect;
			resetscrollbars(False);
			t_dirty = true;
		}
		flags |= F_BOUNDING_RECT;
	}

	if (t_dirty)
		Redraw();
}

void OXTGroup::GetBackSize(OXTExecContext& ctxt, OXTPoint& r_size)
{
	r_size . x = rect . width;
	r_size . y = rect . height;
}

void OXTGroup::SetBackSize(OXTExecContext& ctxt, OXTPoint p_size)
{		
	// MW-2011-08-18: [[ Layers ]] Store the old rect then notify and invalidate.
	OXTRectangle t_old_rect;
	t_old_rect = rect;
	rect.width = p_size . x;
	rect.height = p_size . y;

	// OXT-Beyond: the scrollbars stayed where they were until the group was
	//   opened again.
	if (opened && flags & F_SCROLLBAR)
		setsbrects();

	layer_rectchanged(t_old_rect, true);
}

void OXTGroup::GetSelectGroupedControls(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = (flags & F_SELECT_GROUP) == False;
}

void OXTGroup::SetSelectGroupedControls(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_SELECT_GROUP);
	flags ^= F_SELECT_GROUP;
}

void OXTGroup::SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
    SetDisabled(ctxt, part, !setting);
}

void OXTGroup::SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	if (changeflag(setting, F_DISABLED))
	{
		SetChildDisabled(ctxt, part, setting);
		Redraw();
	}
}

void OXTGroup::SetShowBorder(OXTExecContext& ctxt, bool setting)
{
    OXTControl::SetShowBorder(ctxt, setting);
    UpdateBorder();
}

void OXTGroup::SetTextHeight(OXTExecContext& ctxt, uinteger_t* height)
{
    OXTObject::SetTextHeight(ctxt, height);
    resetscrollbars(False);
}

void OXTGroup::SetTextSize(OXTExecContext& ctxt, uinteger_t* size)
{
    OXTObject::SetTextSize(ctxt, size);
    if (computeminrect(False))
        Redraw();
}

void OXTGroup::SetBorderWidth(OXTExecContext& ctxt, uinteger_t width)
{
    OXTObject::SetBorderWidth(ctxt, width);
    UpdateBorder();
}

void OXTGroup::SetLeftMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetLeftMargin(ctxt, p_margin);
    UpdateMargins();
}

void OXTGroup::SetRightMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetRightMargin(ctxt, p_margin);
    UpdateMargins();
}

void OXTGroup::SetTopMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetTopMargin(ctxt, p_margin);
    UpdateMargins();
}

void OXTGroup::SetBottomMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetBottomMargin(ctxt, p_margin);
    UpdateMargins();
}

void OXTGroup::SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins)
{
    OXTControl::SetMargins(ctxt, p_margins);
    UpdateMargins();
}

void OXTGroup::GetCardNames(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_list)
{
    OXTObject::GetCardNames(ctxt, getstack()->getcards(), false, getid(), r_count, r_list);
}

void OXTGroup::GetCardIds(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_ids)
{
    OXTObject::GetCardIds(ctxt, getstack()->getcards(), false, getid(), r_count, r_ids);
}

void OXTGroup::GetPropList(OXTExecContext& ctxt, Properties which, uint32_t part_id, OXTStringRef& r_props)
{
	OXTAutoListRef t_prop_list;
    
	bool t_success;
	t_success = true;
    
	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_prop_list);
    
    // MERG-2013-08-14: [[ ChildControlProps ]] Resolved crash when group contains no controls
	if (t_success && controls != nil)
	{
        OXTObject *t_object = controls;
        OXTObject *t_start_object = t_object;
		
        do
		{
			OXTAutoStringRef t_property;
            
			if (which == P_CHILD_CONTROL_NAMES || which == P_CONTROL_NAMES)
			{
				t_object -> GetShortName(ctxt, &t_property);
				t_success = !ctxt . HasError();
			}
			else
			{
				uint32_t t_id;
				t_object -> GetId(ctxt, t_id);
				t_success = OXTStringFormat(&t_property, "%d", t_id);
			}
            
			if (t_success)
				t_success = OXTListAppend(*t_prop_list, *t_property);
            
            if (t_success && t_object->gettype() == CT_GROUP && (which == P_CONTROL_IDS || which == P_CONTROL_NAMES))
            {
                OXTAutoStringRef t_group_props;
                if (which ==  P_CONTROL_IDS)
                    static_cast<OXTGroup *>(t_object) -> GetControlIds(ctxt, part_id, &t_group_props);
                else
                    static_cast<OXTGroup *>(t_object) -> GetControlNames(ctxt, part_id, &t_group_props);
                
                // MERG-2013-11-03: [[ ChildControlProps ]] Handle empty groups
                if (!OXTStringIsEmpty(*t_group_props))
                    t_success = OXTListAppend(*t_prop_list, *t_group_props);
            }
            
            t_object = t_object -> next();
		}
		while (t_success && t_object != t_start_object);
	}
    
	if (t_success)
		t_success = OXTListCopyAsString(*t_prop_list, r_props);
    
	if (t_success)
		return;
    
	ctxt . Throw();
}

void OXTGroup::GetControlNames(OXTExecContext& ctxt, uint32_t part_id, OXTStringRef& r_names)
{
    GetPropList(ctxt, P_CONTROL_NAMES, part_id, r_names);
}

void OXTGroup::GetControlIds(OXTExecContext& ctxt, uint32_t part_id, OXTStringRef& r_ids)
{
    GetPropList(ctxt, P_CONTROL_IDS, part_id, r_ids);
}

void OXTGroup::GetChildControlNames(OXTExecContext& ctxt, OXTStringRef& r_names)
{
    GetPropList(ctxt, P_CHILD_CONTROL_NAMES, 0, r_names);
}

void OXTGroup::GetChildControlIds(OXTExecContext& ctxt, OXTStringRef& r_ids)
{
    GetPropList(ctxt, P_CHILD_CONTROL_IDS, 0, r_ids);
}

void OXTGroup::GetLockUpdates(OXTExecContext& ctxt, bool& r_locked)
{
    // MW-2013-06-20: [[ GrpLckUpdates ]] [[ Bug 10960 ]] Add accessor for 'the lockUpdates'
    r_locked = m_updates_locked;
}

void OXTGroup::SetLockUpdates(OXTExecContext& ctxt, bool p_locked)
{
    m_updates_locked = p_locked;
    
    // When the lock is turned off, make sure we update the group.
    if (!p_locked)
        computeminrect(True);
}


// MERG-2013-08-12: [[ ClipsToRect ]]
void OXTGroup::SetClipsToRect(OXTExecContext& ctxt, bool p_clips_to_rect)
{
    m_clips_to_rect = p_clips_to_rect;
    computeminrect(True);
}

void OXTGroup::GetClipsToRect(OXTExecContext& ctxt, bool& r_clips_to_rect)
{
    r_clips_to_rect = m_clips_to_rect;
}

// PM-2015-07-02: [[ Bug 13262 ]] Make sure we attach/detach the player when
//  showing/hiding a group that has a player
void OXTGroup::SetVisible(OXTExecContext &ctxt, uinteger_t part, bool setting)
{
	OXTControl::SetVisible(ctxt, part, setting);
}

void OXTGroup::SetOpaque(OXTExecContext &ctxt, bool setting)
{
	if (changeflag(setting, F_OPAQUE))
	{
		sync_mfocus(false, false);
		OXTObject::Redraw();
		m_layer_attr_changed = true;
	}
}
