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

// What a Mac's theme has, how large its parts are, and what is drawn of it
// (mac-theme-draw.mm draws it)

#include "osxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "mcstring.h"
#include "globals.h"
#include "mctheme.h"
#include "util.h"
#include "object.h"
#include "stack.h"

#include "context.h"
#include "theme-geometry.h"
#include "osxtheme.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

// Where the parts of a control are, HITheme says. (It draws no more than the small arrows)

static HIRect MCMacThemeGetHIRect(const MCRectangle& p_rect)
{
	return CGRectMake(p_rect . x, p_rect . y, p_rect . width, p_rect . height);
}

static MCRectangle MCMacThemeGetRectangle(const HIRect& p_rect)
{
	MCRectangle t_rect;
	t_rect . x = p_rect . origin . x;
	t_rect . y = p_rect . origin . y;
	t_rect . width = p_rect . size . width;
	t_rect . height = p_rect . size . height;
	return t_rect;
}

// How far a scrollbar, a slider or a progress bar has gone
static MCThemeMacTrack MCMacThemeGetTrack(const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	const MCWidgetScrollBarInfo& t_values = *(const MCWidgetScrollBarInfo *)p_info . data;
	if (p_info . type == WTHEME_TYPE_SLIDER || p_info . type == WTHEME_TYPE_PROGRESSBAR)
		return MCThemeMacSliderGetTrack(p_rect, t_values);
	return MCThemeMacScrollbarGetTrack(p_rect, t_values);
}

// And the same as HITheme wants it described
static HIThemeTrackDrawInfo MCMacThemeGetTrackInfo(const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	bool t_lying;
	t_lying = p_rect . width > p_rect . height;
	MCThemeMacTrack t_track;
	t_track = MCMacThemeGetTrack(p_info, p_rect);

	HIThemeTrackDrawInfo t_info = {};
	t_info . bounds = MCMacThemeGetHIRect(p_rect);
	t_info . max = t_track . length;
	t_info . value = t_track . value;
	t_info . attributes = kThemeTrackShowThumb;
	if (t_lying)
		t_info . attributes |= kThemeTrackHorizontal;

	// MW-2012-09-17: [[ Bug ]] If the app is inactive, then render the progressbar
	//   as such.
	if ((p_info . state & WTHEME_STATE_DISABLED) != 0)
		t_info . enableState = kThemeTrackDisabled;
	else if (MCUIDC::isapplicationactive())
		t_info . enableState = kThemeTrackActive;
	else
		t_info . enableState = kThemeTrackInactive;

	switch (p_info . type)
	{
	case WTHEME_TYPE_PROGRESSBAR:
		// MW-2010-12-05: [[ Bug 9211 ]] If the height of the control >= 20 then render as a large progress bar.
		t_info . kind = p_rect . height >= 20 ? kThemeLargeProgressBar : kThemeProgressBar;
		if (t_info . kind == kThemeProgressBar)
			t_info . attributes &= ~kThemeTrackShowThumb;
		break;
	case WTHEME_TYPE_SLIDER:
		t_info . kind = kThemeSlider;
		t_info . trackInfo . slider . thumbDir = (p_info . attributes & WTHEME_ATT_SHOWVALUE) != 0 ? kThemeThumbDownward : kThemeThumbPlain;
		// Two points in at each end, and always as thick
		t_info . bounds . origin . x += 2;
		t_info . bounds . origin . y += 2;
		t_info . bounds . size . width = t_lying ? t_info . bounds . size . width - 4 : 17;
		t_info . bounds . size . height = t_lying ? 14 : t_info . bounds . size . height - 4;
		break;
	default:
		t_info . kind = p_info . type == WTHEME_TYPE_SMALLSCROLLBAR ? kThemeSmallScrollBar : kThemeScrollBar;
		t_info . trackInfo . scrollbar . viewsize = t_track . thumb;
		break;
	}
	return t_info;
}

////////////////////////////////////////////////////////////////////////////////

Boolean MCNativeTheme::load()
{	
	return True;
}

// (All of them)
Boolean MCNativeTheme::iswidgetsupported(Widget_Type w)
{
	return True;
}

int4 MCNativeTheme::getmetric(Widget_Metric wmetric)
{
	switch (wmetric)
	{
	case WTHEME_METRIC_TABOVERLAP:
		return -1;
	case WTHEME_METRIC_TABRIGHTMARGIN:
		return 11;
	case WTHEME_METRIC_TABLEFTMARGIN:
		return 12;
	// MH-2007-03-16 [[ Bug 3598 ]] Adding support for the option button arrow size.
	case WTHEME_METRIC_OPTIONBUTTONARROWSIZE:
		return 21;
	case WTHEME_METRIC_TABBUTTON_HEIGHT:
		return 21;
	default:
		return 0;
	}
}

Boolean MCNativeTheme::getthemepropbool(Widget_ThemeProps themeprop)
{
	return themeprop == WTHEME_PROP_DRAWTABPANEFIRST ||
		themeprop == WTHEME_PROP_TABSELECTONMOUSEUP ||
		themeprop == WTHEME_PROP_TABBUTTONSOVERLAPPANE;
}

uint2 MCNativeTheme::getthemeid()
{
	return LF_NATIVEMAC;
}

uint2 MCNativeTheme::getthemefamilyid()
{
	return LF_MAC;
}

////////////////////////////////////////////////////////////////////////////////

void MCNativeTheme::getwidgetrect(const MCWidgetInfo &winfo, Widget_Metric wmetric, const MCRectangle &srect,
                                  MCRectangle &drect)
{
	switch (winfo . type)
	{
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
	case WTHEME_TYPE_PROGRESSBAR:
	case WTHEME_TYPE_SLIDER:
		if (wmetric == WTHEME_METRIC_PARTSIZE && winfo . part == WTHEME_PART_THUMB && winfo . datatype == WTHEME_DATA_SCROLLBAR)
		{
			HIThemeTrackDrawInfo t_info;
			t_info = MCMacThemeGetTrackInfo(winfo, srect);
			HIShapeRef t_shape;
			t_shape = NULL;
			if (HIThemeGetTrackThumbShape(&t_info, &t_shape) == noErr && t_shape != NULL)
			{
				HIRect t_thumb;
				HIShapeGetBounds(t_shape, &t_thumb);
				CFRelease(t_shape);
				drect = MCMacThemeGetRectangle(t_thumb);
			}
		}
		break;

	case WTHEME_TYPE_COMBO:
		if (wmetric == WTHEME_METRIC_PARTSIZE && winfo . part == WTHEME_PART_COMBOTEXT)
		{
			// As high as the box is, whatever the height of the button, and without its arrow
			HIThemeButtonDrawInfo t_info = {};
			t_info . kind = kThemeComboBox;
			t_info . state = kThemeStateActive;
			t_info . value = kThemeButtonOff;
			t_info . adornment = kThemeAdornmentNone;
			HIRect t_rect, t_box;
			t_rect = MCMacThemeGetHIRect(srect);
			t_box = t_rect;
			HIThemeGetButtonBackgroundBounds(&t_rect, &t_info, &t_box);
			drect = srect;
			drect . height = t_box . size . height - 1;
			drect = MCU_reduce_rect(drect, 2);
			drect . width -= 18;
		}
		break;

	case WTHEME_TYPE_COMBOTEXT:
		drect = srect;
		break;

	default:
		break;
	}
}

Boolean MCNativeTheme::drawwidget(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	MCThemeDrawInfo t_info = {};
	t_info . dest = drect;
	t_info . bounds = drect;
	t_info . type = winfo . type;
	t_info . state = winfo . state;
	t_info . attributes = winfo . attributes;
	t_info . part = winfo . part;
	t_info . light_appearance = dc -> gettype() == CONTEXT_TYPE_PRINTER;

	switch (winfo . type)
	{
	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_PUSHBUTTON:
	case WTHEME_TYPE_BEVELBUTTON:
	case WTHEME_TYPE_RADIOBUTTON:
	case WTHEME_TYPE_OPTIONBUTTON:
	case WTHEME_TYPE_PULLDOWN:
	case WTHEME_TYPE_COMBO:
		dc -> drawtheme(THEME_DRAW_TYPE_BUTTON, &t_info);
		break;

	case WTHEME_TYPE_TABPANE:
		dc -> drawtheme(THEME_DRAW_TYPE_TAB_PANE, &t_info);
		break;
	case WTHEME_TYPE_TAB:
		// MM-2012-11-18: [[ Bug 11456 ]] The height in the dest rect is based on font size.
		//   However, on OS X, tab buttons are always 22 pixels high, irrespective of font size. Was causing clipping with small font sizes.
		t_info . dest . height = 22;
		t_info . bounds . height = MCU_min(drect . height, 22);
		dc -> drawtheme(THEME_DRAW_TYPE_TAB, &t_info);
		break;

	// OXT-Beyond: a scrollbar with nothing to scroll is not skipped here any
	// more. The scrollbars of fields and groups are skipped before they get
	// here (MCScrollbar::draw), and a scrollbar control is drawn as its track
	// (THEME_DRAW_TYPE_SCROLLBAR), as on Windows and Linux.
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
	case WTHEME_TYPE_PROGRESSBAR:
		if (winfo . datatype != WTHEME_DATA_SCROLLBAR)
			break;
		t_info . track = MCMacThemeGetTrack(winfo, drect);
		dc -> drawtheme(winfo . type == WTHEME_TYPE_SLIDER ? THEME_DRAW_TYPE_SLIDER :
						winfo . type == WTHEME_TYPE_PROGRESSBAR ? THEME_DRAW_TYPE_PROGRESS : THEME_DRAW_TYPE_SCROLLBAR, &t_info);
		break;

	case WTHEME_TYPE_TEXTFIELD_FRAME:
	case WTHEME_TYPE_COMBOTEXT:
	case WTHEME_TYPE_LISTBOX_FRAME:
		dc -> drawtheme(THEME_DRAW_TYPE_FRAME, &t_info);
		break;

	case WTHEME_TYPE_GROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FRAME:
	case WTHEME_TYPE_GROUP_FRAME:
		if (winfo . datatype == WTHEME_DATA_RECT)
		{
			// The box is below the label
			const MCRectangle *t_label;
			t_label = (const MCRectangle *)winfo . data;
			t_info . bounds . y = t_label -> y + t_label -> height + 2;
			t_info . bounds . height = MCU_max(drect . y + drect . height - t_info . bounds . y, 0);
		}
		dc -> drawtheme(THEME_DRAW_TYPE_GROUP, &t_info);
		break;

	default:
		break;
	}

	return True;
}

// What HITheme calls the arrow to the start that is at the end, and the one to the end that is
// at the start. (Its header does not have them)
enum
{
	kMCMacThemePartEndArrowToStart = 28,
	kMCMacThemePartStartArrowToEnd = 29,
};

Widget_Part MCNativeTheme::hittest(const MCWidgetInfo &winfo, int2 mx, int2 my, const MCRectangle &drect)
{
	bool t_has_arrows;
	t_has_arrows = winfo . type == WTHEME_TYPE_SCROLLBAR || winfo . type == WTHEME_TYPE_SMALLSCROLLBAR;
	if ((!t_has_arrows && winfo . type != WTHEME_TYPE_SLIDER) || winfo . datatype != WTHEME_DATA_SCROLLBAR)
		return MCU_point_in_rect(drect, mx, my) ? WTHEME_PART_ALL : WTHEME_PART_UNDEFINED;

	// MW-2008-11-02: [[ Bug ]] If this scrollbar is rendered as a little arrows control, then
	//   ensure we hit-test it as such!
	if (t_has_arrows && MCThemeMacScrollbarIsShort(drect))
		return my <= drect . y + drect . height / 2 ? WTHEME_PART_ARROW_DEC : WTHEME_PART_ARROW_INC;

	HIThemeTrackDrawInfo t_info;
	t_info = MCMacThemeGetTrackInfo(winfo, drect);
	HIPoint t_place;
	t_place = CGPointMake(mx, my);
	ControlPartCode t_part;
	t_part = 0;

	if (t_has_arrows)
	{
		HIScrollBarTrackInfo t_bar = {};
		t_bar . enableState = t_info . enableState;
		t_bar . viewsize = t_info . trackInfo . scrollbar . viewsize;
		// (This leaves the arrows out of the bounds)
		if (HIThemeHitTestScrollBarArrows(&t_info . bounds, &t_bar, drect . width > drect . height, &t_place, &t_info . bounds, &t_part))
		{
			if (t_part == kControlUpButtonPart || t_part == kMCMacThemePartEndArrowToStart)
				return WTHEME_PART_ARROW_DEC;
			if (t_part == kControlDownButtonPart || t_part == kMCMacThemePartStartArrowToEnd)
				return WTHEME_PART_ARROW_INC;
			return WTHEME_PART_THUMB;
		}
	}

	if (HIThemeHitTestTrack(&t_info, &t_place, &t_part))
	{
		if (t_part == kControlPageUpPart)
			return WTHEME_PART_TRACK_DEC;
		if (t_part == kControlPageDownPart)
			return WTHEME_PART_TRACK_INC;
	}
	return WTHEME_PART_THUMB;
}

////////////////////////////////////////////////////////////////////////////////

uint32_t MCNativeTheme::getthemedrawinfosize(void)
{
	return sizeof(MCThemeDrawInfo);
}

bool MCNativeTheme::drawfocusborder(MCContext *p_context, const MCRectangle& p_dirty, const MCRectangle& p_rect)
{
	// What has the focus is of no interest on paper
	if (p_context -> gettype() == CONTEXT_TYPE_PRINTER)
		return true;

	MCThemeDrawInfo t_info = {};
	t_info . dest = p_rect;
	p_context -> drawtheme(THEME_DRAW_TYPE_FOCUS_RECT, &t_info);
	return true;
}

bool MCNativeTheme::drawmetalbackground(MCContext *p_context, const MCRectangle& p_dirty, const MCRectangle& p_rect, MCObject *p_object)
{
	if (p_context -> gettype() == CONTEXT_TYPE_PRINTER)
		return false;

	uint2 i;
	if (p_object -> getcindex(DI_BACK, i) || p_object -> getpindex(DI_BACK, i))
		return false;

	MCThemeDrawInfo t_info = {};
	t_info . dest = p_rect;
	t_info . bounds = p_dirty;

	p_context -> save();
	p_context -> cliprect(MCU_intersect_rect(p_rect, p_dirty));
	p_context -> drawtheme(THEME_DRAW_TYPE_BACKGROUND, &t_info);
	p_context -> restore();
	return true;
}

////////////////////////////////////////////////////////////////////////////////

MCTheme *MCThemeCreateNative(void)
{
	return new MCNativeTheme;
}

////////////////////////////////////////////////////////////////////////////////
