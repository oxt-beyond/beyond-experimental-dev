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

#ifndef __MC_LINUX_THEME__
#define __MC_LINUX_THEME__

#ifndef __MC_THEME__
#include "mctheme.h"
#endif

#include "lnx-theme-pictures.h"
#include "theme-geometry.h"

// What the theme draws, and where. (A page that is printed keeps this, and draws it later)
struct MCThemeDrawInfo
{
	MCThemePictureKey picture;
	// It is as large as the picture, except for a tab, which leaves out its last line
	MCRectangle rect;
};

// To be called when the theme is another one: the pictures that are kept are of the one before
void MCThemeGtkForgetPictures(void);

class MCNativeTheme: public MCTheme
{
public:
	Boolean load();
	uint2 getthemeid();
	uint2 getthemefamilyid();
	Boolean iswidgetsupported(Widget_Type wtype);
	virtual int4 getmetric(Widget_Metric wmetric);
	virtual void getwidgetrect(const MCWidgetInfo &winfo, Widget_Metric wmetric, const MCRectangle &srect,
	                           MCRectangle &drect);
	Boolean getthemepropbool(Widget_ThemeProps themeprop);
	Boolean drawwidget(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &d);
	Widget_Part hittest(const MCWidgetInfo &winfo, int2 mx, int2 my, const MCRectangle &drect);
	void unload();

	// MW-2011-09-14: [[ Bug 9719 ]] Override to return the actual sizeof(MCThemeDrawInfo).
	virtual uint32_t getthemedrawinfosize(void);

private:
	void drawScrollbar(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect);
	void drawSlider(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect);
	void drawprogressbar(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect);
	void drawpart(MCDC *dc, const MCWidgetInfo& winfo, Widget_Part p_part, Widget_Type p_type, const MCRectangle& p_rect);
	void drawfieldframe(MCDC *dc, const MCWidgetInfo& winfo, const MCRectangle& drect);
#ifdef _LINUX_GTK3
	void drawfieldfill(MCDC *dc, const MCRectangle& drect);
#endif
	MCThemeScrollbarParts getscrollbarparts(const MCWidgetInfo& winfo, const MCRectangle& srect);
};

#endif
