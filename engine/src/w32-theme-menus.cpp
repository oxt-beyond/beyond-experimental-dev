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

void OXTNativeTheme::loadmenucolors(void)
{
	OXTExecContext ctxt(nil, nil, nil);
	for (uindex_t i = 0; i < kMenuColorCount; i++)
	{
		m_menu_colors[i] . Reset();

		// (One that is not there, or is no text, is the usual one: getmenucolor)
		OXTAutoStringRef t_key, t_type, t_error, t_color;
		OXTAutoValueRef t_value;
		if (OXTStringCreateWithCString(s_menu_color_keys[i], &t_key)
			&& OXTS_query_registry(*t_key, &t_value, &t_type, &t_error)
			&& *t_value != nil
			&& ctxt . ConvertToMutableString(*t_value, &t_color)
			&& OXTStringFindAndReplaceChar(*t_color, ' ', ',', kOXTCompareExact)
			&& t_color . MakeImmutable())
			m_menu_colors[i] = *t_color;
	}
}

void OXTNativeTheme::getmenucolor(Widget_Color p_which, OXTStringRef& r_color)
{
	// (The colours that a user has chosen are for light menus)
	if ((p_which == WCOLOR_TEXT || p_which == WCOLOR_BACK) && OXTWin32ThemeIsDark())
		r_color = OXTValueRetain(p_which == WCOLOR_TEXT ? OXTSTR("255,255,255") : OXTSTR("32,32,32"));
	else if (*m_menu_colors[p_which] != nil)
		r_color = OXTValueRetain(*m_menu_colors[p_which]);
	else
		OXTMust(OXTStringCreateWithCString(s_usual_menu_colors[p_which], r_color));
}

////////////////////////////////////////////////////////////////////////////////

// The greys of a menu, which is as dark or as light as a window
struct OXTWin32ThemeMenuGreys
{
	uint2 back;
	// Its border, and the lines between its items
	uint2 line;
};

static OXTWin32ThemeMenuGreys OXTWin32ThemeGetMenuGreys(void)
{
	if (OXTWin32ThemeIsDark())
		return { 0x20, 0x40 };
	return { 0xF0, 0xC0 };
}

bool OXTNativeTheme::drawmenubackground(OXTDC *dc, const OXTRectangle& dirty, const OXTRectangle& rect, bool p_gutter)
{
	OXTWin32ThemeMenuGreys t_greys;
	t_greys = OXTWin32ThemeGetMenuGreys();

	OXTWin32ThemeSetGrey(dc, t_greys . line);
	dc -> setfillstyle(FillSolid, nil, 0, 0);
	dc -> drawrect(rect);

	// Only the part that is asked for: the card of a menu that is longer than its
	// window would paint over the arrows at its ends, which are drawn first
	// (OXTStack::clipmenu). A point more all round, because the part's edge can be in
	// the middle of a pixel on a scaled screen, which two halves would not quite cover
	OXTRectangle t_inside;
	t_inside = OXTU_make_rect(rect . x + 1, rect . y + 1, rect . width - 2, rect . height - 2);
	OXTWin32ThemeSetGrey(dc, t_greys . back);
	dc -> fillrect(OXTU_intersect_rect(t_inside, OXTU_reduce_rect(dirty, -1)));
	return true;
}

bool OXTNativeTheme::drawmenubarbackground(OXTDC *dc, const OXTRectangle& dirty, const OXTRectangle& rect, bool is_active)
{
	OXTWin32ThemeSetGrey(dc, OXTWin32ThemeGetMenuGreys() . back);
	dc -> setfillstyle(FillSolid, nil, 0, 0);
	dc -> fillrect(rect);
	return true;
}

// Fills the rect of a menu, or of an item, that the mouse is on or that is open:
// with the menu's own colour for it, or the system's
static void OXTWin32ThemeFillHilite(OXTContext *p_context, OXTButton *p_button, const OXTThemeMenuHilite *p_hilite)
{
	p_context -> setforeground(p_hilite != nil ? p_hilite -> back : OXTInterfaceSystemColorSettings() . hilite_color);
	p_context -> setfillstyle(FillSolid, nil, 0, 0);
	p_context -> fillrect(p_button -> getrect());
}

bool OXTNativeTheme::drawmenuheaderbackground(OXTContext *p_context, const OXTRectangle& p_dirty, OXTButton *p_button, const OXTThemeMenuHilite *p_hilite)
{
	if (p_button -> getstate(CS_ARMED) || p_button -> gethovering())
		OXTWin32ThemeFillHilite(p_context, p_button, p_hilite);
	return true;
}

static void OXTWin32ThemeDrawMenuCheckmark(OXTContext *p_context, const OXTRectangle& p_item)
{
	int2 t_x, t_y;
	t_x = p_item . x + 4;
	t_y = p_item . y + (p_item . height >> 1) - 3;

	OXTPoint t_points[6];
	t_points[0] = OXTPointMake(t_x, t_y + 3);
	t_points[1] = OXTPointMake(t_x + 2, t_y + 5);
	t_points[2] = OXTPointMake(t_x + 7, t_y);
	t_points[3] = OXTPointMake(t_x + 7, t_y + 3);
	t_points[4] = OXTPointMake(t_x + 2, t_y + 8);
	t_points[5] = OXTPointMake(t_x, t_y + 6);
	p_context -> fillpolygon(t_points, 6);
}

static void OXTWin32ThemeDrawSubmenuArrow(OXTContext *p_context, const OXTRectangle& p_item)
{
	int2 t_x, t_y;
	t_x = p_item . x + p_item . width - 9;
	t_y = p_item . y + (p_item . height >> 1);

	OXTPoint t_points[3];
	t_points[0] = OXTPointMake(t_x, t_y);
	t_points[1] = OXTPointMake(t_x - 4, t_y + 4);
	t_points[2] = OXTPointMake(t_x - 4, t_y - 4);
	p_context -> fillpolygon(t_points, 3);
}

bool OXTNativeTheme::drawmenuitembackground(OXTContext *p_context, const OXTRectangle& p_dirty, OXTButton *p_button, const OXTThemeMenuHilite *p_hilite)
{
	OXTRectangle t_rect;
	t_rect = p_button -> getrect();

	if (p_button -> getmenucontrol() != MENUCONTROL_ITEM)
	{
		// A line between items
		OXTWin32ThemeSetGrey(p_context, OXTWin32ThemeGetMenuGreys() . line);
		p_context -> setfillstyle(FillSolid, nil, 0, 0);
		p_context -> fillrect(OXTU_make_rect(t_rect . x + 2, t_rect . y + t_rect . height / 2, t_rect . width - 4, 1));
		return true;
	}

	if (p_button -> getstate(CS_ARMED))
		OXTWin32ThemeFillHilite(p_context, p_button, p_hilite);

	bool t_is_checked, t_has_submenu;
	t_is_checked = p_button -> getstate(CS_HILITED);
	t_has_submenu = p_button -> getmenumode() == WM_CASCADE;
	if (t_is_checked || t_has_submenu)
	{
		if (p_button -> getstate(CS_ARMED) && p_hilite != nil)
			p_context -> setforeground(p_hilite -> words);
		else
			p_context -> setforeground(OXTWin32ThemeIsDark() ? p_context -> getwhite() : p_context -> getblack());
		p_context -> setfillstyle(FillSolid, nil, 0, 0);
		if (t_is_checked)
			OXTWin32ThemeDrawMenuCheckmark(p_context, t_rect);
		if (t_has_submenu)
			OXTWin32ThemeDrawSubmenuArrow(p_context, t_rect);
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////
