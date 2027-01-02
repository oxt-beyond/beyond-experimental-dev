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
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtstring.h"
#include "oxttheme.h"
#include "util.h"
#include "object.h"

#include "context.h"

Boolean OXTTheme::load(void)
{
	return False;
}
uint2 OXTTheme::getthemeid()
	{
	return 0;
	}
uint2 OXTTheme::getthemefamilyid()
{
	return 0;
}

int4 OXTTheme::getmetric(Widget_Metric wmetric)
{
	return 0;
}

Boolean OXTTheme::iswidgetsupported(Widget_Type wtype)
{
	return False;
}

void OXTTheme::getwidgetrect(const OXTWidgetInfo &winfo, Widget_Metric wmetric, const OXTRectangle &srect, OXTRectangle &drect)
{
}

Boolean OXTTheme::drawwidget(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &d)
{
	return False;
}

Widget_Part OXTTheme::hittest(const OXTWidgetInfo &winfo, int2 mx, int2 my, const OXTRectangle &drect)
{
	return WTHEME_PART_UNDEFINED;
}

Boolean OXTTheme::getthemepropbool(Widget_ThemeProps themeprop)
{
	return False;
}

void OXTTheme::getmenucolor(Widget_Color p_which, OXTStringRef& r_color)
{
	r_color = OXTValueRetain(kOXTEmptyString);
}

void OXTTheme::unload()
{
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-09-14: [[ Bug 9719 ]] Default implementation has an empty OXTThemeDrawInfo.
uint32_t OXTTheme::getthemedrawinfosize(void)
{
	return 0;
}

int32_t OXTTheme::fetchtooltipstartingheight(void)
{
	return 0;
}

bool OXTTheme::applythemetotooltipwindow(Window window, const OXTRectangle& rect)
{
	return false;
}

bool OXTTheme::drawtooltipbackground(OXTContext *context, const OXTRectangle& rect)
{
	return false;
}

bool OXTTheme::settooltiptextcolor(OXTContext *context)
{
	return false;
}

bool OXTTheme::drawmenubackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, bool with_gutter)
{
	return false;
}

bool OXTTheme::drawmenubarbackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, bool is_active)
{
	return false;
}

bool OXTTheme::drawmenuheaderbackground(OXTContext *context, const OXTRectangle& dirty, OXTButton *button, const OXTThemeMenuHilite *hilite)
{
	return false;
}

bool OXTTheme::drawmenuitembackground(OXTContext *context, const OXTRectangle& dirty, OXTButton *button, const OXTThemeMenuHilite *hilite)
{
	return false;
}

bool OXTTheme::drawfocusborder(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect)
{
	return false;
}

bool OXTTheme::drawmetalbackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, OXTObject *object)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

// Which look the controls have, on the thread that draws them
static struct
{
	uint2 look;
	OXTTheme *theme;
} s_current;

OXTTheme *OXTThemeGetCurrent(void)
{
	return s_current . theme;
}

uint2 OXTThemeGetLook(void)
{
	return s_current . look;
}

void OXTThemeClear(void)
{
	s_current . look = LF_MOTIF;
	s_current . theme = nil;
}

void OXTThemeSetCurrent(OXTTheme *p_theme, uint2 p_look)
{
	s_current . theme = p_theme;
	s_current . look = p_look;
}
