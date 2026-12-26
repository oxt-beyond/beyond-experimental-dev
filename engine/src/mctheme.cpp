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
#include "mcstring.h"
#include "mctheme.h"
#include "util.h"
#include "object.h"

#include "context.h"

Boolean MCTheme::load(void)
{
	return False;
}
uint2 MCTheme::getthemeid()
	{
	return 0;
	}
uint2 MCTheme::getthemefamilyid()
{
	return 0;
}
int4 MCTheme::getmetric(Widget_Metric wmetric)
{
	return 0;
}
Boolean MCTheme::iswidgetsupported(Widget_Type wtype)
{
	return False;
}

int4 MCTheme::getwidgetmetric(const MCWidgetInfo &winfo,Widget_Metric wmetric)
{
	return 0;
};

void MCTheme::getwidgetrect(const MCWidgetInfo &winfo, Widget_Metric wmetric, const MCRectangle &srect, MCRectangle &drect)
{
}

Boolean MCTheme::drawwidget(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &d)
{
	return False;
}

Widget_Part MCTheme::hittest(const MCWidgetInfo &winfo, int2 mx, int2 my, const MCRectangle &drect)
{
	return WTHEME_PART_UNDEFINED;
}

Boolean MCTheme::getthemepropbool(Widget_ThemeProps themeprop)
{
	return False;
}
void MCTheme::getthemecolor(const MCWidgetInfo &winfo,Widget_Color ctype, MCStringRef &r_themecolor )
{
	r_themecolor = MCValueRetain(kMCEmptyString);
}

void MCTheme::unload()
{
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-09-14: [[ Bug 9719 ]] Default implementation has an empty MCThemeDrawInfo.
uint32_t MCTheme::getthemedrawinfosize(void)
{
	return 0;
}

int32_t MCTheme::fetchtooltipstartingheight(void)
{
	return 0;
}

bool MCTheme::applythemetotooltipwindow(Window window, const MCRectangle& rect)
{
	return false;
}

bool MCTheme::drawtooltipbackground(MCContext *context, const MCRectangle& rect)
{
	return false;
}

bool MCTheme::settooltiptextcolor(MCContext *context)
{
	return false;
}

bool MCTheme::drawmenubackground(MCContext *context, const MCRectangle& dirty, const MCRectangle& rect, bool with_gutter)
{
	return false;
}

bool MCTheme::drawmenubarbackground(MCContext *context, const MCRectangle& dirty, const MCRectangle& rect, bool is_active)
{
	return false;
}

bool MCTheme::drawmenuheaderbackground(MCContext *context, const MCRectangle& dirty, MCButton *button)
{
	return false;
}

bool MCTheme::drawmenuitembackground(MCContext *context, const MCRectangle& dirty, MCButton *button)
{
	return false;
}

bool MCTheme::drawfocusborder(MCContext *context, const MCRectangle& dirty, const MCRectangle& rect)
{
	return false;
}

bool MCTheme::drawmetalbackground(MCContext *context, const MCRectangle& dirty, const MCRectangle& rect, MCObject *object)
{
	return false;
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

// Which look the controls have, on the thread that draws them
static struct
{
	uint2 look;
	MCTheme *theme;
} s_current;

MCTheme *MCThemeGetCurrent(void)
{
	return s_current . theme;
}

uint2 MCThemeGetLook(void)
{
	return s_current . look;
}

void MCThemeClear(void)
{
	s_current . look = LF_MOTIF;
	s_current . theme = nil;
}

void MCThemeOpen(void)
{
	MCTheme *t_theme;
	t_theme = MCThemeCreateNative();
	if (t_theme == nil)
		return;

	if (t_theme -> load())
	{
		s_current . theme = t_theme;
		s_current . look = t_theme -> getthemefamilyid();
	}
	else
	{
		// Fall back to the Win95 theme if the Windows theme failed to load
		if (t_theme -> getthemefamilyid() == LF_WIN95)
			s_current . look = LF_WIN95;
		delete t_theme;
	}
}

static void MCThemeDelete(MCTheme *p_theme)
{
	if (p_theme != nil)
		p_theme -> unload();
	delete p_theme;
}

void MCThemeClose(void)
{
	MCThemeDelete(s_current . theme);
	s_current . theme = nil;
}

bool MCThemeSetLook(uint2 p_look)
{
	MCTheme *t_theme;
	t_theme = nil;
	if (p_look == LF_AM)
	{
		if (s_current . theme != nil)
			return false;

		// (The web engine has none, and one may fail to load)
		t_theme = MCThemeCreateNative();
		if (t_theme == nil || !t_theme -> load())
		{
			delete t_theme;
			return false;
		}
		p_look = t_theme -> getthemefamilyid();
	}
	else if (s_current . theme == nil && s_current . look == p_look)
		return false;

	MCTheme *t_old_theme;
	t_old_theme = s_current . theme;
	s_current . theme = t_theme;
	s_current . look = p_look;
	MCThemeDelete(t_old_theme);
	return true;
}
