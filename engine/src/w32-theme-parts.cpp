/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "prefix.h"

#include "w32-theme-parts.h"

#include <uxtheme.h>
#include <vssym32.h>

////////////////////////////////////////////////////////////////////////////////

// Nearly all parts have the same numbers for their states, though each has names of its own
// for them in vssym32.h: PBS_HOT for a push button, ETS_HOT for a field
enum
{
	kMCWin32ThemeStateNormal = 1,
	kMCWin32ThemeStateHot = 2,
	kMCWin32ThemeStatePressed = 3,
	kMCWin32ThemeStateDisabled = 4,

	// Of a push button, a field and a tab
	kMCWin32ThemeStateFocused = 5,
	// Of a part of a scrollbar, while the mouse is over another part of it
	kMCWin32ThemeStateHover = 5,
};

static_assert(PBS_NORMAL == kMCWin32ThemeStateNormal && PBS_HOT == kMCWin32ThemeStateHot && PBS_PRESSED == kMCWin32ThemeStatePressed && PBS_DISABLED == kMCWin32ThemeStateDisabled && PBS_DEFAULTED == kMCWin32ThemeStateFocused, "a push button");
static_assert(ETS_NORMAL == kMCWin32ThemeStateNormal && ETS_HOT == kMCWin32ThemeStateHot && ETS_SELECTED == kMCWin32ThemeStatePressed && ETS_DISABLED == kMCWin32ThemeStateDisabled && ETS_FOCUSED == kMCWin32ThemeStateFocused, "a field");
static_assert(TIS_NORMAL == kMCWin32ThemeStateNormal && TIS_HOT == kMCWin32ThemeStateHot && TIS_SELECTED == kMCWin32ThemeStatePressed && TIS_DISABLED == kMCWin32ThemeStateDisabled && TIS_FOCUSED == kMCWin32ThemeStateFocused, "a tab");
static_assert(SCRBS_NORMAL == kMCWin32ThemeStateNormal && SCRBS_HOT == kMCWin32ThemeStateHot && SCRBS_PRESSED == kMCWin32ThemeStatePressed && SCRBS_DISABLED == kMCWin32ThemeStateDisabled && SCRBS_HOVER == kMCWin32ThemeStateHover, "a part of a scrollbar");

// A pressed button looks as if it were not while the mouse is not on it
static int4 MCWin32ThemeGetState(uint4 p_state)
{
	if ((p_state & WTHEME_STATE_DISABLED) != 0)
		return kMCWin32ThemeStateDisabled;
	if ((p_state & WTHEME_STATE_HOVER) != 0)
		return (p_state & WTHEME_STATE_PRESSED) != 0 ? kMCWin32ThemeStatePressed : kMCWin32ThemeStateHot;
	return kMCWin32ThemeStateNormal;
}

// The focus is seen under the mouse, too
static int4 MCWin32ThemeGetStateWithFocus(uint4 p_state)
{
	int4 t_state;
	t_state = MCWin32ThemeGetState(p_state);
	if ((p_state & WTHEME_STATE_HASFOCUS) != 0 && (t_state == kMCWin32ThemeStateNormal || t_state == kMCWin32ThemeStateHot))
		return kMCWin32ThemeStateFocused;
	return t_state;
}

// A thumb stays pressed wherever the mouse goes
static int4 MCWin32ThemeGetThumbState(uint4 p_state)
{
	if ((p_state & (WTHEME_STATE_DISABLED | WTHEME_STATE_PRESSED)) == WTHEME_STATE_PRESSED)
		return kMCWin32ThemeStatePressed;
	return MCWin32ThemeGetState(p_state);
}

static int4 MCWin32ThemeGetDisabledOrNormal(uint4 p_state)
{
	return (p_state & WTHEME_STATE_DISABLED) != 0 ? kMCWin32ThemeStateDisabled : kMCWin32ThemeStateNormal;
}

////////////////////////////////////////////////////////////////////////////////

bool MCWin32ThemeGetPartAndState(const MCWidgetInfo& p_info, int4& r_part, int4& r_state)
{
	switch (p_info . type)
	{
	case WTHEME_TYPE_PUSHBUTTON:
		r_part = BP_PUSHBUTTON;
		r_state = MCWin32ThemeGetStateWithFocus(p_info . state);
		if (r_state == kMCWin32ThemeStateNormal && (p_info . state & WTHEME_STATE_HASDEFAULT) != 0)
			r_state = PBS_DEFAULTED;
		return true;

	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_RADIOBUTTON:
		r_part = p_info . type == WTHEME_TYPE_CHECKBOX ? BP_CHECKBOX : BP_RADIOBUTTON;
		r_state = MCWin32ThemeGetState(p_info . state);
		if ((p_info . state & WTHEME_STATE_HILITED) != 0)
			r_state += CBS_CHECKEDNORMAL - CBS_UNCHECKEDNORMAL;
		return true;

	case WTHEME_TYPE_GROUP_FRAME:
	case WTHEME_TYPE_GROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FRAME:
	case WTHEME_TYPE_SECONDARYGROUP_FILL:
		r_part = BP_GROUPBOX;
		r_state = MCWin32ThemeGetDisabledOrNormal(p_info . state);
		return true;

	case WTHEME_TYPE_COMBOTEXT:
	case WTHEME_TYPE_TEXTFIELD_FRAME:
	case WTHEME_TYPE_TEXTFIELD_FILL:
		r_part = EP_EDITTEXT;
		if ((p_info . state & (WTHEME_STATE_DISABLED | WTHEME_STATE_READONLY)) == WTHEME_STATE_READONLY)
			r_state = ETS_READONLY;
		else
			r_state = MCWin32ThemeGetStateWithFocus(p_info . state);
		return true;

	case WTHEME_TYPE_COMBOBUTTON:
		r_part = CP_DROPDOWNBUTTON;
		r_state = MCWin32ThemeGetState(p_info . state);
		return true;

	case WTHEME_TYPE_OPTIONBUTTONTEXT:
		r_part = CP_READONLY;
		r_state = MCWin32ThemeGetState(p_info . state);
		return true;

	case WTHEME_TYPE_OPTIONBUTTONARROW:
		r_part = CP_DROPDOWNBUTTONRIGHT;
		r_state = CBXSR_NORMAL;
		return true;

	case WTHEME_TYPE_TOOLTIP:
		r_part = TTP_STANDARD;
		r_state = TTSS_NORMAL;
		return true;

	case WTHEME_TYPE_TABPANE:
		r_part = TABP_PANE;
		r_state = kMCWin32ThemeStateNormal;
		return true;

	case WTHEME_TYPE_TAB:
		if ((p_info . state & (WTHEME_STATE_DISABLED | WTHEME_STATE_HILITED)) == WTHEME_STATE_HILITED)
		{
			r_part = TABP_TOPTABITEM;
			r_state = TTIS_SELECTED;
			return true;
		}
		r_part = TABP_TABITEMBOTHEDGE;
		r_state = MCWin32ThemeGetStateWithFocus(p_info . state);
		return true;

	case WTHEME_TYPE_PROGRESSBAR:
	case WTHEME_TYPE_PROGRESSBAR_HORIZONTAL:
	case WTHEME_TYPE_PROGRESSBAR_VERTICAL:
		r_part = p_info . type == WTHEME_TYPE_PROGRESSBAR_VERTICAL ? PP_BARVERT : PP_BAR;
		r_state = MCWin32ThemeGetDisabledOrNormal(p_info . state);
		return true;

	case WTHEME_TYPE_PROGRESSBAR_CHUNK:
	case WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL:
		r_part = p_info . type == WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL ? PP_CHUNKVERT : PP_CHUNK;
		r_state = MCWin32ThemeGetDisabledOrNormal(p_info . state);
		return true;

	case WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_TRACK_VERTICAL:
		r_part = p_info . type == WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL ? TKP_TRACK : TKP_TRACKVERT;
		r_state = MCWin32ThemeGetState(p_info . state);
		if (r_state == kMCWin32ThemeStateHot)
			r_state = kMCWin32ThemeStateNormal;
		return true;

	// The knob has a point at its bottom or at its right
	case WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SLIDER_THUMB_VERTICAL:
		r_part = p_info . type == WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL ? TKP_THUMBBOTTOM : TKP_THUMBRIGHT;
		r_state = MCWin32ThemeGetThumbState(p_info . state);
		if (r_state == kMCWin32ThemeStateDisabled)
			r_state = TUS_DISABLED;
		return true;

	// The four arrows of a scrollbar are one part. Each has states of its own, with those
	// for the mouse over another part of the scrollbar behind all others
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
		{
			int4 t_arrow;
			t_arrow = p_info . type - WTHEME_TYPE_SCROLLBAR_BUTTON_UP;
			r_part = SBP_ARROWBTN;
			r_state = MCWin32ThemeGetState(p_info . state);
			if (r_state == kMCWin32ThemeStateNormal && (p_info . state & WTHEME_STATE_CONTROL_HOVER) != 0)
				r_state = ABS_UPHOVER + t_arrow;
			else
				r_state += t_arrow * (ABS_DOWNNORMAL - ABS_UPNORMAL);
		}
		return true;

	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
		r_part = p_info . type == WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL ? SBP_LOWERTRACKHORZ : SBP_UPPERTRACKVERT;
		r_state = MCWin32ThemeGetState(p_info . state);
		if (r_state == kMCWin32ThemeStateHot)
			r_state = kMCWin32ThemeStateNormal;
		return true;

	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
		if (p_info . type == WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL)
			r_part = SBP_THUMBBTNHORZ;
		else if (p_info . type == WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL)
			r_part = SBP_THUMBBTNVERT;
		else if (p_info . type == WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL)
			r_part = SBP_GRIPPERHORZ;
		else
			r_part = SBP_GRIPPERVERT;
		r_state = MCWin32ThemeGetThumbState(p_info . state);
		if (r_state == kMCWin32ThemeStateNormal && (p_info . state & WTHEME_STATE_CONTROL_HOVER) != 0)
			r_state = kMCWin32ThemeStateHover;
		return true;

	case WTHEME_TYPE_SPIN:
		switch (p_info . part)
		{
		case WTHEME_PART_SPIN_ARROW_UP: r_part = SPNP_UP; break;
		case WTHEME_PART_SPIN_ARROW_DOWN: r_part = SPNP_DOWN; break;
		case WTHEME_PART_SPIN_ARROW_RIGHT: r_part = SPNP_UPHORZ; break;
		default: r_part = SPNP_DOWNHORZ; break;
		}
		r_state = MCWin32ThemeGetState(p_info . state);
		return true;

	// These are drawn by their parts
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_COMBO:
	case WTHEME_TYPE_OPTIONBUTTON:
		r_part = r_state = 0;
		return true;

	default:
		r_part = r_state = 0;
		return false;
	}
}

////////////////////////////////////////////////////////////////////////////////
