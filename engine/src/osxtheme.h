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

#ifndef __MC_OSX_THEME__
#define __MC_OSX_THEME__

#ifndef __MC_THEME__
#include "mctheme.h"
#endif

#include "theme-geometry.h"

// What there is to draw (mac-theme-draw.mm). A printer keeps it until the page is printed, so
// it has everything that is needed, and points to nothing
struct MCThemeDrawInfo
{
	// The picture is as large as this, and goes here
	MCRectangle dest;
	// What is drawn within it: the box of a group is below its label, and only a part of a
	// background may have to be painted again
	MCRectangle bounds;

	// Which control it is, and its state (WTHEME_STATE_DISABLED and the others)
	Widget_Type type;
	uint4 state;
	uint4 attributes;
	Widget_Part part;

	// Of a scrollbar, a slider and a progress bar
	MCThemeMacTrack track;

	// OXT-Beyond: draw the control as the light appearance shows it, as one
	// printed in the dark appearance is (the dark appearance's labels are
	// left out of printing too: MCObject::getforecolor)
	bool light_appearance;
};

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

	// MW-2011-09-14: [[ Bug 9719 ]] Override to return the actual sizeof(MCThemeDrawInfo).
	virtual uint32_t getthemedrawinfosize(void);

	bool drawfocusborder(MCContext *p_context, const MCRectangle& p_dirty, const MCRectangle& p_rect);
	bool drawmetalbackground(MCContext *p_context, const MCRectangle& p_dirty, const MCRectangle& p_rect, MCObject *p_object);
};

#endif
