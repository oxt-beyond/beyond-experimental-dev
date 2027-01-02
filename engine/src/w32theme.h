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

#ifndef __OXT_WINDOWS_THEME__
#define __OXT_WINDOWS_THEME__

#ifndef __OXT_THEME__
#include "oxttheme.h"
#endif

#include "theme-geometry.h"
#include "w32-theme-classes.h"

// How much of an option menu its arrow has
const int4 kOXTWin32ThemeOptionMenuArrowWidth = 20;

// OXT-Beyond: whether a part of the theme is a picture that has the same size
// in every place, which OXTThemeDraw fits into one that is larger than on the
// screen, as on a printed page
enum
{
	// It is not: a frame or a filling, which Windows draws in any size
	kOXTThemePictureNone = -1,
	// The whole part is one: a check box, a slider's knob. Windows enlarges it
	// by itself on some screens
	kOXTThemePictureWhole = 0,
	// Any other number: it has one inside a frame of so many pixels (at 100
	// percent), as the button of a combo box has its arrow. Windows never
	// enlarges that
};

struct OXTThemeDrawInfo
{
	OXTWinSysHandle theme;
	int4 part;
	int4 state;
	OXTRectangle bounds;
	OXTRectangle clip;
	bool clip_interior;
	OXTRectangle interior;
	int32_t picture;
};

class OXTNativeTheme: public OXTTheme
{
public:
	OXTNativeTheme(void)
		: m_library(OXTWin32ThemeGetLibrary()), m_classes(m_library)
	{
	}

	Boolean load();
	uint2 getthemeid();
	uint2 getthemefamilyid();
	Boolean iswidgetsupported(Widget_Type wtype);
	virtual int4 getmetric(Widget_Metric wmetric);
	virtual void getwidgetrect(const OXTWidgetInfo &winfo, Widget_Metric wmetric, const OXTRectangle &srect,
	                           OXTRectangle &drect);
	Boolean getthemepropbool(Widget_ThemeProps themeprop);
	Boolean drawwidget(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &d);
	Widget_Part hittest(const OXTWidgetInfo &winfo, int2 mx, int2 my, const OXTRectangle &drect);
	void unload();

	// MW-2011-09-14: [[ Bug 9719 ]] Override to return the actual sizeof(OXTThemeDrawInfo).
	virtual uint32_t getthemedrawinfosize(void);

	virtual bool applythemetotooltipwindow(Window window, const OXTRectangle& rect);
	virtual bool drawtooltipbackground(OXTContext *context, const OXTRectangle& rect);
	virtual bool settooltiptextcolor(OXTContext *context);
	virtual int32_t fetchtooltipstartingheight(void);

	virtual bool drawmenubackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, bool with_gutter);
	virtual bool drawmenubarbackground(OXTContext *context, const OXTRectangle& dirty, const OXTRectangle& rect, bool is_active);
	virtual bool drawmenuheaderbackground(OXTContext *context, const OXTRectangle& dirty, OXTButton *button, const OXTThemeMenuHilite *hilite);
	virtual bool drawmenuitembackground(OXTContext *context, const OXTRectangle& dirty, OXTButton *button, const OXTThemeMenuHilite *hilite);
	virtual void getmenucolor(Widget_Color p_which, OXTStringRef& r_color);

protected:
	void loadmenucolors(void);
	HTHEME getclassof(Widget_Type p_type);
	Boolean drawscrollcontrols(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &drect);
	Boolean drawprogressbar(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &drect);

	Boolean drawslider(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &drect);
	OXTRectangle getoptimumsize(const OXTWidgetInfo& winfo, const OXTRectangle& srect);
	OXTThemeScrollbarParts getscrollbarparts(const OXTWidgetInfo& winfo, const OXTRectangle& srect);
	Widget_Part hittestscrollcontrols(const OXTWidgetInfo &winfo, int2 mx,int2 my, const OXTRectangle &drect);

	const OXTWin32ThemeLibrary *m_library;
	OXTWin32ThemeClasses m_classes;

	// Those that the user has chosen, or nil. (By Widget_Color)
	static const uindex_t kMenuColorCount = 4;
	OXTAutoStringRef m_menu_colors[kMenuColorCount];
};

#endif
