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
#include "mcio.h"
#include "sysdefs.h"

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
#include "tilecache.h"

#include "dispatch.h"
#include "parentscript.h"
#include "stacklst.h"
#include "cardlst.h"
#include "redraw.h"
#include "external.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

MCPropertyInfo MCCard::kProperties[] =
{
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_LAYER, InterfaceLayer, MCCard, Layer)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_NUMBER, InterfaceLayer, MCCard, Layer)

	DEFINE_RW_OBJ_PROPERTY(P_CANT_DELETE, Bool, MCCard, CantDelete)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_SEARCH, Bool, MCCard, DontSearch)
	DEFINE_RW_OBJ_PROPERTY(P_MARKED, Bool, MCCard, Marked)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_PICT, Bool, MCCard, ShowPict)

	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_LEFT, Int16, MCCard, FormattedLeft)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_TOP, Int16, MCCard, FormattedTop)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int16, MCCard, FormattedHeight)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int16, MCCard, FormattedWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_RECT, Rectangle, MCCard, FormattedRect)

	DEFINE_RO_OBJ_PROPERTY(P_BACKGROUND_NAMES, String, MCCard, BackgroundNames)
	DEFINE_RO_OBJ_PROPERTY(P_BACKGROUND_IDS, String, MCCard, BackgroundIds)
	DEFINE_RO_OBJ_PROPERTY(P_SHARED_GROUP_NAMES, String, MCCard, SharedGroupNames)
	DEFINE_RO_OBJ_PROPERTY(P_SHARED_GROUP_IDS, String, MCCard, SharedGroupIds)
	DEFINE_RO_OBJ_PROPERTY(P_GROUP_IDS, String, MCCard, GroupIds)
	DEFINE_RO_OBJ_PROPERTY(P_GROUP_NAMES, String, MCCard, GroupNames)
    // MERG-2015-05-01: [[ ChildControlProps ]] Add ability to list both
    //   immediate and all descendent controls of a card.
    DEFINE_RO_OBJ_PART_PROPERTY(P_CONTROL_IDS, String, MCCard, ControlIds)
	DEFINE_RO_OBJ_PART_PROPERTY(P_CONTROL_NAMES, String, MCCard, ControlNames)
    DEFINE_RO_OBJ_PROPERTY(P_CHILD_CONTROL_IDS, String, MCCard, ChildControlIds)
	DEFINE_RO_OBJ_PROPERTY(P_CHILD_CONTROL_NAMES, String, MCCard, ChildControlNames)
	DEFINE_RO_OBJ_PROPERTY(P_DEFAULT_BUTTON, OptionalString, MCCard, DefaultButton)

	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_VISIBLE)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_INVISIBLE)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_ENABLED)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_DISABLED)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_TRAVERSAL_ON)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_SHADOW)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_LOCK_LOCATION)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_TOOL_TIP)
	// MW-2012-03-13: [[ UnicodeToolTip ]] Cards don't have tooltips.
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_UNICODE_TOOL_TIP)

	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_RECTANGLE, Rectangle, MCObject, Rectangle)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_RECTANGLE, Rectangle, MCObject, Rectangle)

	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_WIDTH, UInt16, MCObject, Width)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_WIDTH, UInt16, MCObject, Width)
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_HEIGHT, UInt16, MCObject, Height)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_HEIGHT, UInt16, MCObject, Height)

	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_LEFT, Int16, MCObject, Left)
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_RIGHT, Int16, MCObject, Right)
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM, Int16, MCObject, Bottom)
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP, Int16, MCObject, Top)

	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP_LEFT, Point, MCObject, TopLeft)
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP_RIGHT, Point, MCObject, TopRight)	
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM_LEFT, Point, MCObject, BottomLeft)
	DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM_RIGHT, Point, MCObject, BottomRight)

	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_LEFT, Int16, MCObject, Left)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_RIGHT, Int16, MCObject, Right)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM, Int16, MCObject, Bottom)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TOP, Int16, MCObject, Top)

	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TOP_LEFT, Point, MCObject, TopLeft)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TOP_RIGHT, Point, MCObject, TopRight)	
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM_LEFT, Point, MCObject, BottomLeft)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM_RIGHT, Point, MCObject, BottomRight)
};

MCObjectPropertyTable MCCard::kPropertyTable =
{
	&MCObject::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

void MCCard::GetLayer(MCExecContext &ctxt, MCInterfaceLayer &r_layer)
{
	uint16_t t_num;
	getstack()->count(CT_CARD, CT_UNDEFINED, this, t_num);
	
	r_layer.layer = t_num;
}

void MCCard::SetLayer(MCExecContext &ctxt, const MCInterfaceLayer &p_layer)
{
	if (parent)
		getstack()->renumber(this, p_layer.layer);
}

void MCCard::GetCantDelete(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_C_CANT_DELETE);
}

void MCCard::SetCantDelete(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_C_CANT_DELETE);
}

void MCCard::GetDontSearch(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_C_DONT_SEARCH);
}

void MCCard::SetDontSearch(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_C_DONT_SEARCH);
}

void MCCard::GetMarked(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_MARKED);
}

void MCCard::SetMarked(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_MARKED);
}

void MCCard::GetShowPict(MCExecContext& ctxt, bool& r_value)
{
	r_value = true;
}

void MCCard::SetShowPict(MCExecContext& ctxt, bool value)
{
	// NO OP
}

void MCCard::GetPropList(MCExecContext& ctxt, Properties which, uint32_t part_id, MCStringRef& r_props)
{
	clean();

	MCAutoListRef t_prop_list;

	bool t_success;
	t_success = true;

	if (t_success)
		t_success = MCListCreateMutable('\n', &t_prop_list);

	if (t_success && objptrs != nil)
	{
		bool t_want_background;
		t_want_background = which == P_BACKGROUND_NAMES || which == P_BACKGROUND_IDS;
		
		bool t_want_shared;
		t_want_shared = which == P_SHARED_GROUP_NAMES || which == P_SHARED_GROUP_IDS;

        bool t_controls;
        t_controls = which == P_CHILD_CONTROL_NAMES ||  which == P_CHILD_CONTROL_IDS || which == P_CONTROL_NAMES || which == P_CONTROL_IDS;
        
		MCObjptr *optr = objptrs;
		
        do
		{
            MCObject *t_object;
            t_object = optr -> getref();
            
            optr = optr -> next();
            
            if (t_object->gettype() == CT_GROUP)
            {
                if (t_want_background && !static_cast<MCGroup *>(t_object)  -> isbackground())
                    continue;
                
                if (t_want_shared && !static_cast<MCGroup *>(t_object) -> isshared())
                    continue;
            }
            else if (!t_controls)
                continue;
            

			MCAutoStringRef t_property;

			if (which == P_BACKGROUND_NAMES || which == P_SHARED_GROUP_NAMES || which == P_GROUP_NAMES ||
                which == P_CONTROL_NAMES || which == P_CHILD_CONTROL_NAMES)
			{
				t_object -> GetShortName(ctxt, &t_property);
				t_success = !ctxt . HasError();
			}
			else
			{
				uint32_t t_id;
				t_object -> GetId(ctxt, t_id);
				t_success = MCStringFormat(&t_property, "%d", t_id);
			}

			if (t_success)
				t_success = MCListAppend(*t_prop_list, *t_property);
            
            if (t_success && t_object->gettype() == CT_GROUP && (which == P_CONTROL_IDS || which == P_CONTROL_NAMES))
            {
                MCAutoStringRef t_group_props;
                if (which ==  P_CONTROL_IDS)
                    static_cast<MCGroup *>(t_object) -> GetControlIds(ctxt, part_id, &t_group_props);
                else
                    static_cast<MCGroup *>(t_object) -> GetControlNames(ctxt, part_id, &t_group_props);
                
                // MERG-2013-11-03: [[ ChildControlProps ]] Handle empty groups
                if (!MCStringIsEmpty(*t_group_props))
                    t_success = MCListAppend(*t_prop_list , *t_group_props);
            }

		}
		while (t_success && optr != objptrs);

		if (!opened)
			clear();
	}

	if (t_success)
		t_success = MCListCopyAsString(*t_prop_list, r_props);

	if (t_success)
		return;

	ctxt . Throw();
}

void MCCard::GetBackgroundNames(MCExecContext& ctxt, MCStringRef& r_names)
{
	GetPropList(ctxt, P_BACKGROUND_NAMES, 0, r_names);
}

void MCCard::GetBackgroundIds(MCExecContext& ctxt, MCStringRef& r_ids)
{
	GetPropList(ctxt, P_BACKGROUND_IDS, 0, r_ids);
}

void MCCard::GetSharedGroupNames(MCExecContext& ctxt, MCStringRef& r_names)
{
	GetPropList(ctxt, P_SHARED_GROUP_NAMES, 0, r_names);
}

void MCCard::GetSharedGroupIds(MCExecContext& ctxt, MCStringRef& r_ids)
{
	GetPropList(ctxt, P_SHARED_GROUP_IDS, 0, r_ids);
}

void MCCard::GetGroupNames(MCExecContext& ctxt, MCStringRef& r_names)
{
	GetPropList(ctxt, P_GROUP_NAMES, 0, r_names);
}

void MCCard::GetGroupIds(MCExecContext& ctxt, MCStringRef& r_ids)
{
	GetPropList(ctxt, P_GROUP_IDS, 0, r_ids);
}

void MCCard::GetControlNames(MCExecContext& ctxt, uint32_t part_id, MCStringRef& r_names)
{
    GetPropList(ctxt, P_CONTROL_NAMES, part_id, r_names);
}

void MCCard::GetControlIds(MCExecContext& ctxt, uint32_t part_id, MCStringRef& r_ids)
{
    GetPropList(ctxt, P_CONTROL_IDS, part_id, r_ids);
}

void MCCard::GetChildControlNames(MCExecContext& ctxt, MCStringRef& r_names)
{
    GetPropList(ctxt, P_CHILD_CONTROL_NAMES, 0, r_names);
}

void MCCard::GetChildControlIds(MCExecContext& ctxt, MCStringRef& r_ids)
{
    GetPropList(ctxt, P_CHILD_CONTROL_IDS, 0, r_ids);
}

void MCCard::GetFormattedLeft(MCExecContext& ctxt, integer_t& r_value)
{
	MCRectangle minrect = computecrect();
	r_value = minrect . x;
}

void MCCard::GetFormattedTop(MCExecContext& ctxt, integer_t& r_value)
{
	MCRectangle minrect = computecrect();
	r_value = minrect . y;
}

void MCCard::GetFormattedHeight(MCExecContext& ctxt, integer_t& r_value)
{
	MCRectangle minrect = computecrect();
	r_value = minrect . height;
}

void MCCard::GetFormattedWidth(MCExecContext& ctxt, integer_t& r_value)
{
	MCRectangle minrect = computecrect();
	r_value = minrect . width;
}

void MCCard::GetFormattedRect(MCExecContext& ctxt, MCRectangle& r_rect)
{
	r_rect = computecrect();
}

void MCCard::GetDefaultButton(MCExecContext& ctxt, MCStringRef& r_button)
{
	if (defbutton == nil && odefbutton == nil)
		return;
	else
		if (defbutton != nil)
			defbutton -> GetLongId(ctxt, 0, r_button);
		else
			odefbutton -> GetLongId(ctxt, 0, r_button);
}

void MCCard::SetForePixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetForePixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetBackPixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetBackPixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetHilitePixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetHilitePixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetBorderPixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetBorderPixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetTopPixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetTopPixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetBottomPixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetBottomPixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetShadowPixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetShadowPixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetFocusPixel(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetFocusPixel(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetForeColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetForeColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetBackColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetBackColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetHiliteColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetHiliteColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetBorderColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetBorderColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetTopColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetTopColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetBottomColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetBottomColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetShadowColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetShadowColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetFocusColor(MCExecContext& ctxt, const MCInterfaceNamedColor& r_color)
{
    MCObject::SetFocusColor(ctxt, r_color);
    getstack() -> dirtyall();
}

void MCCard::SetForePattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetForePattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetBackPattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetBackPattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetHilitePattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetHilitePattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetBorderPattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetBorderPattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetTopPattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetTopPattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetBottomPattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetBottomPattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetShadowPattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetShadowPattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetFocusPattern(MCExecContext& ctxt, uinteger_t* pixel)
{
    MCObject::SetFocusPattern(ctxt, pixel);
    getstack() -> dirtyall();
}

void MCCard::SetTextHeight(MCExecContext& ctxt, uinteger_t* height)
{
    MCObject::SetTextHeight(ctxt, height);
    getstack() -> dirtyall();
}

void MCCard::SetTextFont(MCExecContext& ctxt, MCStringRef font)
{
    MCObject::SetTextFont(ctxt, font);
    if (!ctxt . HasError())
       getstack() -> dirtyall();     
}

void MCCard::SetTextSize(MCExecContext& ctxt, uinteger_t* size)
{
    MCObject::SetTextSize(ctxt, size);
    getstack() -> dirtyall();
}

void MCCard::SetTextStyle(MCExecContext& ctxt, const MCInterfaceTextStyle& p_style)
{
    MCObject::SetTextStyle(ctxt, p_style);
    getstack() -> dirtyall();
}

void MCCard::SetTheme(MCExecContext& ctxt, intenum_t p_theme)
{
    MCObject::SetTheme(ctxt, p_theme);
    getstack() -> dirtyall();
}

// OXT-Beyond: the card's border is drawn with the card, and MCObject's
// setters redraw controls only, so a card whose showBorder, borderWidth or
// threeD changed kept its old border on the screen until something else
// redrew it (rc.6.4: a border of 20 that did not show, and a 3D
// border that stayed after threeD was turned off). The card redraws, as
// for its colours above.
void MCCard::SetShowBorder(MCExecContext& ctxt, bool setting)
{
    MCObject::SetShowBorder(ctxt, setting);
    getstack() -> dirtyall();
}

void MCCard::SetBorderWidth(MCExecContext& ctxt, uinteger_t width)
{
    MCObject::SetBorderWidth(ctxt, width);
    getstack() -> dirtyall();
}

void MCCard::Set3D(MCExecContext& ctxt, bool setting)
{
    MCObject::Set3D(ctxt, setting);
    getstack() -> dirtyall();
}
