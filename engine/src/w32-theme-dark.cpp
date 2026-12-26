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

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "context.h"
#include "globals.h"
#include "graphics_util.h"
#include "uidc.h"

#include "w32theme.h"
#include "w32-theme-dark.h"

////////////////////////////////////////////////////////////////////////////////

bool MCWin32ThemeIsDark(void)
{
	MCSystemAppearance t_appearance;
	MCscreen -> getsystemappearance(t_appearance);
	return t_appearance == kMCSystemAppearanceDark;
}

void MCWin32ThemeSetGrey(MCDC *p_dc, uint2 p_level)
{
	MCColor t_color;
	t_color . red = t_color . green = t_color . blue = (p_level << 8) | p_level;
	p_dc -> setforeground(t_color);
}

////////////////////////////////////////////////////////////////////////////////

// What the parts of a scrollbar lie on is a little darker than a window
const uint2 kMCWin32ThemeDarkTrack = 0x17;

static bool MCWin32ThemeIsDisabled(const MCWidgetInfo& p_info)
{
	return (p_info . state & WTHEME_STATE_DISABLED) != 0;
}

static bool MCWin32ThemeIsHovered(const MCWidgetInfo& p_info)
{
	return (p_info . state & WTHEME_STATE_HOVER) != 0;
}

static bool MCWin32ThemeIsPressed(const MCWidgetInfo& p_info)
{
	return (p_info . state & WTHEME_STATE_PRESSED) != 0;
}

enum MCWin32ThemeDirection
{
	kMCWin32ThemeUp,
	kMCWin32ThemeDown,
	kMCWin32ThemeLeft,
	kMCWin32ThemeRight,
};

// A triangle, twice as wide as p_half and half as high, with its middle at a place
static void MCWin32ThemeDrawTriangle(MCDC *p_dc, int2 p_x, int2 p_y, MCWin32ThemeDirection p_direction, int2 p_half, uint2 p_level)
{
	int2 t_depth;
	t_depth = p_half / 2;
	// (Which way its tip is)
	int2 t_tip;
	t_tip = p_direction == kMCWin32ThemeDown || p_direction == kMCWin32ThemeRight ? t_depth : -t_depth;

	MCPoint t_points[3];
	if (p_direction == kMCWin32ThemeUp || p_direction == kMCWin32ThemeDown)
	{
		t_points[0] = MCPointMake(p_x - p_half, p_y - t_tip);
		t_points[1] = MCPointMake(p_x + p_half, p_y - t_tip);
		t_points[2] = MCPointMake(p_x, p_y + t_tip);
	}
	else
	{
		t_points[0] = MCPointMake(p_x - t_tip, p_y - p_half);
		t_points[1] = MCPointMake(p_x - t_tip, p_y + p_half);
		t_points[2] = MCPointMake(p_x + t_tip, p_y);
	}

	MCWin32ThemeSetGrey(p_dc, p_level);
	p_dc -> setfillstyle(FillSolid, nil, 0, 0);
	p_dc -> fillpolygon(t_points, 3);
}

// The arrow of a scrollbar's button. It is smaller in a smaller button, and there is none in
// one that is very small
static void MCWin32ThemeDrawArrow(MCDC *p_dc, const MCRectangle& p_rect, MCWin32ThemeDirection p_direction, uint2 p_level)
{
	int4 t_half;
	t_half = MCMin(4, (MCMin(p_rect . width, p_rect . height) - 4) / 2);
	if (t_half >= 2)
		MCWin32ThemeDrawTriangle(p_dc, p_rect . x + p_rect . width / 2, p_rect . y + p_rect . height / 2, p_direction, t_half, p_level);
}

////////////////////////////////////////////////////////////////////////////////

static void MCWin32ThemeDrawDarkTrack(MCDC *p_dc, const MCWidgetInfo&, const MCRectangle& p_rect)
{
	MCWin32ThemeSetGrey(p_dc, kMCWin32ThemeDarkTrack);
	p_dc -> fillrect(p_rect);
}

static void MCWin32ThemeDrawDarkThumb(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	// The track is seen at both of its sides
	MCWin32ThemeDrawDarkTrack(p_dc, p_info, p_rect);

	MCRectangle t_thumb;
	t_thumb = p_rect;
	if (p_info . type == WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL && t_thumb . width > 4)
	{
		t_thumb . x += 1;
		t_thumb . width -= 2;
	}
	else if (p_info . type == WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL && t_thumb . height > 4)
	{
		t_thumb . y += 1;
		t_thumb . height -= 2;
	}

	uint2 t_level;
	if (MCWin32ThemeIsDisabled(p_info))
		t_level = 0x30;
	else if (MCWin32ThemeIsPressed(p_info))
		t_level = 0x9E;
	else if (MCWin32ThemeIsHovered(p_info))
		t_level = 0x7A;
	else
		t_level = 0x4D;
	MCWin32ThemeSetGrey(p_dc, t_level);
	p_dc -> fillrect(t_thumb);
}

// The thumbs of Windows' own dark scrollbars have none
static void MCWin32ThemeDrawDarkGripper(MCDC *, const MCWidgetInfo&, const MCRectangle&)
{
}

static void MCWin32ThemeDrawDarkScrollbarButton(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	uint2 t_back, t_arrow;
	t_back = kMCWin32ThemeDarkTrack;
	t_arrow = 0xA0;
	if (MCWin32ThemeIsDisabled(p_info))
		t_arrow = 0x50;
	else if (MCWin32ThemeIsHovered(p_info))
	{
		t_back = MCWin32ThemeIsPressed(p_info) ? 0x4D : 0x2D;
		t_arrow = 0xD0;
	}

	MCWin32ThemeSetGrey(p_dc, t_back);
	p_dc -> fillrect(p_rect);
	MCWin32ThemeDrawArrow(p_dc, p_rect, (MCWin32ThemeDirection)(p_info . type - WTHEME_TYPE_SCROLLBAR_BUTTON_UP), t_arrow);
}

// The two arrows of a short scrollbar are boxes, as push buttons are
static void MCWin32ThemeDrawDarkSpinButton(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	uint2 t_back, t_arrow;
	t_back = 0x2D;
	t_arrow = 0xA0;
	if (MCWin32ThemeIsDisabled(p_info))
		t_arrow = 0x50;
	else if (MCWin32ThemeIsHovered(p_info))
	{
		t_back = MCWin32ThemeIsPressed(p_info) ? 0x4D : 0x3C;
		t_arrow = 0xD0;
	}

	MCWin32ThemeSetGrey(p_dc, t_back);
	p_dc -> fillrect(p_rect);
	p_dc -> setforeground(p_dc -> getgray());
	p_dc -> drawrect(p_rect);

	MCWin32ThemeDirection t_direction;
	switch (p_info . part)
	{
	case WTHEME_PART_SPIN_ARROW_UP: t_direction = kMCWin32ThemeUp; break;
	case WTHEME_PART_SPIN_ARROW_DOWN: t_direction = kMCWin32ThemeDown; break;
	case WTHEME_PART_SPIN_ARROW_LEFT: t_direction = kMCWin32ThemeLeft; break;
	default: t_direction = kMCWin32ThemeRight; break;
	}
	MCWin32ThemeDrawArrow(p_dc, p_rect, t_direction, t_arrow);
}

////////////////////////////////////////////////////////////////////////////////

// A box in the colour of a dark window, with a grey border
static void MCWin32ThemeDrawDarkBox(MCDC *p_dc, const MCWidgetInfo&, const MCRectangle& p_rect)
{
	p_dc -> setforeground(p_dc -> getbg());
	p_dc -> fillrect(p_rect);
	p_dc -> setforeground(p_dc -> getgray());
	p_dc -> drawrect(p_rect);
}

// An option menu and a combo box have an arrow, as in the light style, in the middle of what
// their label keeps free for it
static void MCWin32ThemeDrawDarkMenuButton(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	MCWin32ThemeDrawDarkBox(p_dc, p_info, p_rect);

	int4 t_free;
	if (p_info . type == WTHEME_TYPE_COMBO)
		t_free = MCMax(p_rect . height - 2, 0);
	else
		t_free = kMCWin32ThemeOptionMenuArrowWidth;
	MCWin32ThemeDrawTriangle(p_dc, p_rect . x + p_rect . width - 1 - t_free / 2, p_rect . y + p_rect . height / 2, kMCWin32ThemeDown, 4, MCWin32ThemeIsDisabled(p_info) ? 0x70 : 0xC8);
}

////////////////////////////////////////////////////////////////////////////////

static void MCWin32ThemeDrawDarkTab(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	MCRectangle t_tab;
	t_tab = p_rect;

	// The chosen one has no line at its bottom, where it covers the border of the pane
	if ((p_info . state & WTHEME_STATE_HILITED) != 0)
	{
		p_dc -> setforeground(p_dc -> getbg());
		p_dc -> fillrect(t_tab);

		int2 t_right, t_bottom;
		t_right = t_tab . x + t_tab . width - 1;
		t_bottom = t_tab . y + t_tab . height - 1;
		p_dc -> setforeground(p_dc -> getgray());
		p_dc -> drawline(t_tab . x, t_bottom, t_tab . x, t_tab . y);
		p_dc -> drawline(t_tab . x, t_tab . y, t_right, t_tab . y);
		p_dc -> drawline(t_right, t_tab . y, t_right, t_bottom);
		return;
	}

	// The others are a little lighter, and end above the pane as in the light style
	if (t_tab . height > 1)
		t_tab . height--;
	MCWin32ThemeSetGrey(p_dc, (p_info . state & (WTHEME_STATE_HOVER | WTHEME_STATE_PRESSED)) != 0 ? 0x3C : 0x2D);
	p_dc -> fillrect(t_tab);
	p_dc -> setforeground(p_dc -> getgray());
	p_dc -> drawrect(t_tab);
}

////////////////////////////////////////////////////////////////////////////////

typedef void (*MCWin32ThemeDarkDrawing)(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect);

static MCWin32ThemeDarkDrawing MCWin32ThemeFindDarkDrawing(Widget_Type p_type)
{
	switch (p_type)
	{
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
		return MCWin32ThemeDrawDarkTrack;

	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
		return MCWin32ThemeDrawDarkThumb;

	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
		return MCWin32ThemeDrawDarkGripper;

	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
		return MCWin32ThemeDrawDarkScrollbarButton;

	case WTHEME_TYPE_SPIN:
		return MCWin32ThemeDrawDarkSpinButton;

	case WTHEME_TYPE_PUSHBUTTON:
	case WTHEME_TYPE_TABPANE:
		return MCWin32ThemeDrawDarkBox;

	case WTHEME_TYPE_OPTIONBUTTON:
	case WTHEME_TYPE_COMBO:
		return MCWin32ThemeDrawDarkMenuButton;

	case WTHEME_TYPE_TAB:
		return MCWin32ThemeDrawDarkTab;

	default:
		return nullptr;
	}
}

bool MCWin32ThemeDrawDark(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect)
{
	MCWin32ThemeDarkDrawing t_draw;
	t_draw = MCWin32ThemeFindDarkDrawing(p_info . type);
	if (t_draw == nullptr || !MCWin32ThemeIsDark())
		return false;

	t_draw(p_dc, p_info, p_rect);
	return true;
}

////////////////////////////////////////////////////////////////////////////////
