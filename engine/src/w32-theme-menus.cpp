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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"

#include "button.h"
#include "context.h"
#include "exec.h"
#include "globals.h"
#include "graphics_util.h"
#include "interface-settings.h"
#include "osspec.h"
#include "util.h"

#include "w32theme.h"
#include "w32-theme-dark.h"

////////////////////////////////////////////////////////////////////////////////

// Menus are drawn by the engine, in the light and in the dark appearance. The visual style of
// Windows has them, too, but not the dark ones.

// A user can choose the colours of menus. Windows keeps each as three numbers, "0 120 215"
static const char *const s_menu_color_keys[] =
{
	"HKEY_CURRENT_USER\\Control Panel\\Colors\\MenuText",
	"HKEY_CURRENT_USER\\Control Panel\\Colors\\MenuHilight",
	"HKEY_CURRENT_USER\\Control Panel\\Colors\\Menu",
	"HKEY_CURRENT_USER\\Control Panel\\Colors\\ButtonShadow",
};

// Those of a Windows that keeps none
static const char *const s_usual_menu_colors[] =
{
	"0,0,0",
	"255,0,0",
	"240,240,240",
	"155,155,155",
};

static_assert(WCOLOR_TEXT == 0 && WCOLOR_HILIGHT == 1 && WCOLOR_BACK == 2 && WCOLOR_BORDER == 3, "the order of the colours of menus");

void MCNativeTheme::loadmenucolors(void)
{
	MCExecContext ctxt(nil, nil, nil);
	for (uindex_t i = 0; i < kMenuColorCount; i++)
	{
		m_menu_colors[i] . Reset();

		MCAutoStringRef t_key, t_type, t_error, t_color;
		MCAutoValueRef t_value;
		if (MCStringCreateWithCString(s_menu_color_keys[i], &t_key)
			&& MCS_query_registry(*t_key, &t_value, &t_type, &t_error)
			&& *t_value != nil
			&& ctxt . ConvertToMutableString(*t_value, &t_color)
			&& MCStringFindAndReplaceChar(*t_color, ' ', ',', kMCCompareExact))
			/* UNCHECKED */ MCStringCopy(*t_color, &m_menu_colors[i]);
	}
}

void MCNativeTheme::getmenucolor(Widget_Color p_which, MCStringRef& r_color)
{
	// (The colours that a user has chosen are for light menus)
	if ((p_which == WCOLOR_TEXT || p_which == WCOLOR_BACK) && MCWin32ThemeIsDark())
		/* UNCHECKED */ MCStringCreateWithCString(p_which == WCOLOR_TEXT ? "255,255,255" : "32,32,32", r_color);
	else if (*m_menu_colors[p_which] != nil)
		r_color = MCValueRetain(*m_menu_colors[p_which]);
	else
		/* UNCHECKED */ MCStringCreateWithCString(s_usual_menu_colors[p_which], r_color);
}

////////////////////////////////////////////////////////////////////////////////

// The greys of a menu, which is as dark or as light as a window
struct MCWin32ThemeMenuGreys
{
	uint2 back;
	// Its border, and the lines between its items
	uint2 line;
};

static MCWin32ThemeMenuGreys MCWin32ThemeGetMenuGreys(void)
{
	if (MCWin32ThemeIsDark())
		return { 0x20, 0x40 };
	return { 0xF0, 0xC0 };
}

bool MCNativeTheme::drawmenubackground(MCDC *dc, const MCRectangle& dirty, const MCRectangle& rect, bool p_gutter)
{
	MCWin32ThemeMenuGreys t_greys;
	t_greys = MCWin32ThemeGetMenuGreys();

	MCWin32ThemeSetGrey(dc, t_greys . line);
	dc -> setfillstyle(FillSolid, nil, 0, 0);
	dc -> drawrect(rect);

	// Only the part that is asked for: the card of a menu that is longer than its
	// window would paint over the arrows at its ends, which are drawn first
	// (MCStack::clipmenu). A point more all round, because the part's edge can be in
	// the middle of a pixel on a scaled screen, which two halves would not quite cover
	MCRectangle t_inside;
	t_inside = MCU_make_rect(rect . x + 1, rect . y + 1, rect . width - 2, rect . height - 2);
	MCWin32ThemeSetGrey(dc, t_greys . back);
	dc -> fillrect(MCU_intersect_rect(t_inside, MCU_reduce_rect(dirty, -1)));
	return true;
}

bool MCNativeTheme::drawmenubarbackground(MCDC *dc, const MCRectangle& dirty, const MCRectangle& rect, bool is_active)
{
	MCWin32ThemeSetGrey(dc, MCWin32ThemeGetMenuGreys() . back);
	dc -> setfillstyle(FillSolid, nil, 0, 0);
	dc -> fillrect(rect);
	return true;
}

// Fills the rect of a menu, or of an item, that the mouse is on or that is open
static void MCWin32ThemeFillHilite(MCContext *p_context, MCButton *p_button)
{
	p_context -> setforeground(MCInterfaceSystemColorSettings() . hilite_color);
	p_context -> setfillstyle(FillSolid, nil, 0, 0);
	p_context -> fillrect(p_button -> getrect());
}

bool MCNativeTheme::drawmenuheaderbackground(MCContext *p_context, const MCRectangle& p_dirty, MCButton *p_button)
{
	if (p_button -> getstate(CS_ARMED) || p_button -> gethovering())
		MCWin32ThemeFillHilite(p_context, p_button);
	return true;
}

static void MCWin32ThemeDrawMenuCheckmark(MCContext *p_context, const MCRectangle& p_item)
{
	int2 t_x, t_y;
	t_x = p_item . x + 4;
	t_y = p_item . y + (p_item . height >> 1) - 3;

	MCPoint t_points[6];
	t_points[0] = MCPointMake(t_x, t_y + 3);
	t_points[1] = MCPointMake(t_x + 2, t_y + 5);
	t_points[2] = MCPointMake(t_x + 7, t_y);
	t_points[3] = MCPointMake(t_x + 7, t_y + 3);
	t_points[4] = MCPointMake(t_x + 2, t_y + 8);
	t_points[5] = MCPointMake(t_x, t_y + 6);
	p_context -> fillpolygon(t_points, 6);
}

static void MCWin32ThemeDrawSubmenuArrow(MCContext *p_context, const MCRectangle& p_item)
{
	int2 t_x, t_y;
	t_x = p_item . x + p_item . width - 9;
	t_y = p_item . y + (p_item . height >> 1);

	MCPoint t_points[3];
	t_points[0] = MCPointMake(t_x, t_y);
	t_points[1] = MCPointMake(t_x - 4, t_y + 4);
	t_points[2] = MCPointMake(t_x - 4, t_y - 4);
	p_context -> fillpolygon(t_points, 3);
}

bool MCNativeTheme::drawmenuitembackground(MCContext *p_context, const MCRectangle& p_dirty, MCButton *p_button)
{
	MCRectangle t_rect;
	t_rect = p_button -> getrect();

	if (p_button -> getmenucontrol() != MENUCONTROL_ITEM)
	{
		// A line between items
		MCWin32ThemeSetGrey(p_context, MCWin32ThemeGetMenuGreys() . line);
		p_context -> setfillstyle(FillSolid, nil, 0, 0);
		p_context -> fillrect(MCU_make_rect(t_rect . x + 2, t_rect . y + t_rect . height / 2, t_rect . width - 4, 1));
		return true;
	}

	if (p_button -> getstate(CS_ARMED))
		MCWin32ThemeFillHilite(p_context, p_button);

	bool t_is_checked, t_has_submenu;
	t_is_checked = p_button -> getstate(CS_HILITED);
	t_has_submenu = p_button -> getmenumode() == WM_CASCADE;
	if (t_is_checked || t_has_submenu)
	{
		p_context -> setforeground(MCWin32ThemeIsDark() ? p_context -> getwhite() : p_context -> getblack());
		p_context -> setfillstyle(FillSolid, nil, 0, 0);
		if (t_is_checked)
			MCWin32ThemeDrawMenuCheckmark(p_context, t_rect);
		if (t_has_submenu)
			MCWin32ThemeDrawSubmenuArrow(p_context, t_rect);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////
