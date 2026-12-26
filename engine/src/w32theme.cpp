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

#include "mcstring.h"
#include "mctheme.h"
#include "util.h"
#include "globals.h"
#include "interface-settings.h"
#include "osspec.h"

#include "context.h"
#include "button.h"

#include "w32dc.h"
#include "w32theme.h"
#include "w32-theme-dark.h"
#include "w32-theme-parts.h"

#include "graphics_util.h"
#include "resolution.h"
#include "theme-pixels.h"

#include <vssym32.h>

////////////////////////////////////////////////////////////////////////////////

Boolean MCNativeTheme::load()
{
	if (m_library == nullptr)
		return False;

	loadmenucolors();

	// (Without a visual style there is no class of it)
	return getclassof(WTHEME_TYPE_PUSHBUTTON) != NULL;
}

void MCNativeTheme::unload()
{
	for (MCAutoStringRef& x_color : m_menu_colors)
		x_color . Reset();
	m_classes . Close();
}

HTHEME MCNativeTheme::getclassof(Widget_Type p_type)
{
	return m_classes . Get(MCWin32ThemeGetClassOf(p_type));
}

Boolean MCNativeTheme::iswidgetsupported(Widget_Type wtype)
{
	return getclassof(wtype) != NULL;
}

int4 MCNativeTheme::getmetric(Widget_Metric wmetric)
{
	switch (wmetric)
	{
	case WTHEME_METRIC_TABSTARTOFFSET:
		return 2;
	case WTHEME_METRIC_TABOVERLAP:
		return -1;
	case WTHEME_METRIC_TABNONSELECTEDOFFSET:
		return 2;
	case WTHEME_METRIC_TABRIGHTMARGIN:
		return 12;
	case WTHEME_METRIC_TABLEFTMARGIN:
		return 11;
	// MH-2007-03-16 [[ Bug 3598 ]] Adding in support for option menu button arrow size for appropriate clipping.
	case WTHEME_METRIC_OPTIONBUTTONARROWSIZE:
		return kMCWin32ThemeOptionMenuArrowWidth;
	default:
		break;
	}
	return 0;
}

Boolean MCNativeTheme::getthemepropbool(Widget_ThemeProps themeprop)
{
	return themeprop == WTHEME_PROP_SUPPORTHOVERING;
}

Widget_Part MCNativeTheme::hittest(const MCWidgetInfo &winfo, int2 mx, int2 my, const MCRectangle &drect)
{
	switch (winfo.type)
	{
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
		return hittestscrollcontrols(winfo,mx,my,drect);
	default:
		return MCU_point_in_rect(drect, mx, my)?WTHEME_PART_ALL:WTHEME_PART_UNDEFINED;
	}
}

Widget_Part MCNativeTheme::hittestscrollcontrols(const MCWidgetInfo &winfo, int2 mx,int2 my, const MCRectangle &drect)
{
	return MCThemeScrollbarPartAt(getscrollbarparts(winfo, drect), mx, my);
}

void MCNativeTheme::getwidgetrect(const MCWidgetInfo &winfo, Widget_Metric wmetric, const MCRectangle &srect,
                                  MCRectangle &drect)
{
	if (wmetric == WTHEME_METRIC_PARTSIZE || wmetric == WTHEME_METRIC_CONTENTSIZE && winfo.type == WTHEME_TYPE_COMBOTEXT && winfo . part == WTHEME_PART_COMBOTEXT)
	{
		switch (winfo.type)
		{
		case WTHEME_TYPE_SCROLLBAR:
		case WTHEME_TYPE_PROGRESSBAR:
		case WTHEME_TYPE_SLIDER:
			drect = MCThemeScrollbarPartGetRect(getscrollbarparts(winfo, srect), winfo.part);
			return;
		case WTHEME_TYPE_COMBO:
		case WTHEME_TYPE_COMBOTEXT:
			{
				// The button is square, as high as the inside of the frame
				const int4 t_frame = 1;
				int4 t_button;
				t_button = srect . height - 2 * t_frame;

				if (winfo.part == WTHEME_PART_COMBOBUTTON)
					drect = MCU_make_rect(srect . x + srect . width - t_frame - t_button, srect . y + t_frame, t_button, t_button);
				else if (winfo.part == WTHEME_PART_COMBOTEXT)
				{
					drect = srect;
					if (wmetric == WTHEME_METRIC_CONTENTSIZE)
					{
						drect = MCU_reduce_rect(srect, t_frame);
						drect.width -= t_button;
					}
				}
				return;
			}
		}
		MCTheme::getwidgetrect(winfo,wmetric,srect,drect);
	}
	else
	{
		RECT trect;
		HTHEME htheme = getclassof(winfo.type);
		if (!htheme)
			return;
		int4 part, state;
		if (!MCWin32ThemeGetPartAndState(winfo, part, state))
			return;
		SetRect(&trect,srect.x,srect.y,
		        srect.width+srect.x,srect.height+srect.y);
		// OXT-Beyond: has a DC in no-UI mode too (w32dc.h)
		HDC tdc = MCWin32GetScreenSourceDC();
		if (!tdc)
			return;
		if (wmetric == WTHEME_METRIC_CONTENTSIZE)
		{
			RECT contentrect;
			if (m_library -> get_content_rect(htheme, tdc, part, state, &trect,&contentrect) == S_OK)
			{
				drect.x = (int2)contentrect.left;
				drect.y = (int2)contentrect.top;
				drect.width = uint2(contentrect.right - contentrect.left);
				drect.height = uint2(contentrect.bottom - contentrect.top);
			}
			return;
		}
		else
		{
			THEMESIZE themesize = TS_MIN;
			if (wmetric == WTHEME_METRIC_OPTIMUMSIZE)
				themesize = TS_TRUE;
			else if (wmetric == WTHEME_METRIC_DRAWSIZE)
				themesize = TS_DRAW;
			SIZE tsize;
			if (m_library -> get_part_size(htheme, tdc, part, state, &trect, themesize, &tsize) == S_OK)
			{
				drect.x = srect.x;
				drect.y = srect.y;
				// OXT-Beyond: the size is in pixels of the screen, and was
				// taken for points: at 150 percent a slider's knob was half
				// as large again, and its tip was cut off (theme-pixels.h)
				int32_t t_dpi;
				t_dpi = MCResGetUsePixelScaling() ? GetDeviceCaps(tdc, LOGPIXELSX) : 96;
				drect.width = (uint2)MCThemePointsForPixels(tsize.cx, t_dpi);
				drect.height = (uint2)MCThemePointsForPixels(tsize.cy, t_dpi);
				return;
			}
		}
		MCTheme::getwidgetrect(winfo,wmetric,srect,drect);
	}
}

uint2 MCNativeTheme::getthemeid()
{
	return LF_NATIVEWIN; //it's a native windows theme
}

uint2 MCNativeTheme::getthemefamilyid()
{
	return LF_WIN95; //however it belongs to the win32 theme family
}

Boolean MCNativeTheme::drawwidget(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (MCWin32ThemeDrawDark(dc, winfo, drect))
		return True;

	HTHEME htheme = getclassof(winfo.type);
	if (!htheme)
		return False;
	int4 part, state;
	if (!MCWin32ThemeGetPartAndState(winfo, part, state))
		return False;

	MCRectangle crect = drect;
	MCRectangle trect = drect;
	bool t_clip_interior = false;
	MCRectangle t_interior;

	switch (winfo.type)
	{
	case WTHEME_TYPE_COMBO:
		{
			MCWidgetInfo twinfo = winfo;
			MCRectangle comboentryrect,combobuttonrect;
			//draw text box
			twinfo.part = WTHEME_PART_COMBOTEXT;
			getwidgetrect(twinfo, WTHEME_METRIC_PARTSIZE,drect,comboentryrect);
			twinfo.part = WTHEME_PART_COMBOBUTTON;
			getwidgetrect(twinfo, WTHEME_METRIC_PARTSIZE,drect,combobuttonrect);

			twinfo.type = WTHEME_TYPE_COMBOBUTTON;
			drawwidget(dc, twinfo, combobuttonrect);
			
			twinfo.type = WTHEME_TYPE_COMBOTEXT;

			drawwidget(dc, twinfo, comboentryrect);
			return True;
		}

	case WTHEME_TYPE_OPTIONBUTTON:
		{
			MCWidgetInfo twinfo = winfo;
			MCRectangle arrowrect;
			
			MCU_set_rect(arrowrect, trect . x + trect . width - 4 - 7 - 4 - 2, trect . y, 4 + 7 + 4, trect . height);

			twinfo.type = WTHEME_TYPE_OPTIONBUTTONTEXT;
			drawwidget(dc, twinfo, trect);

			twinfo.type = WTHEME_TYPE_OPTIONBUTTONARROW;
			drawwidget(dc, twinfo, arrowrect);
			return True;
		}

	case WTHEME_TYPE_TAB:
		{
			if (winfo.attributes & WTHEME_ATT_TABFIRSTSELECTED &&
			        winfo.state & WTHEME_STATE_HILITED)
			{
				//align to edge of pane
				trect.x -= 2;
				trect.height++;
				trect.width +=2;
				crect = trect;
				crect.height--;
			}
			if (!(winfo.state & WTHEME_STATE_HILITED))
				crect.height--; //make sure non hilited tab doesn't draw over tab pane
			if (winfo.attributes & WTHEME_ATT_TABRIGHTEDGE ||
			        winfo.attributes & WTHEME_ATT_TABLEFTEDGE)
			{
				//hardcoded to make it draw correctly
				uint1 edgeSize = 2;
				// Armed with the size of the edge, we now need to either shift to the left or to the
				// right.  The clip rect won't include this extra area, so we know that we're
				// effectively shifting the edge out of view (such that it won't be painted).
				if (winfo.attributes & WTHEME_ATT_TABLEFTEDGE)
					// The right edge should not be drawn.  Extend our rect by the edge size.
					trect.width += edgeSize;
				else
				{
					// The left edge should not be drawn.  Move the widget rect's left coord back.
					trect.x -= edgeSize;
					trect.width += edgeSize;
				}
			}
			break;
		}
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SMALLSCROLLBAR:
		return drawscrollcontrols(dc, winfo, drect);
	case WTHEME_TYPE_PROGRESSBAR:
		return drawprogressbar(dc, winfo, drect);
	case WTHEME_TYPE_SLIDER:
		return drawslider(dc, winfo, drect);
	case WTHEME_TYPE_COMBOTEXT:
	case WTHEME_TYPE_TEXTFIELD_FRAME:
	case WTHEME_TYPE_TEXTFIELD_FILL:
		//this is used to draw border of text fields and not contents..
		//there is a drawthemebackex call which can do this, but only in win2000!.
		MCRectangle tfcontentrect;
		getwidgetrect(winfo,WTHEME_METRIC_CONTENTSIZE,crect,tfcontentrect);
		if (winfo . type == WTHEME_TYPE_TEXTFIELD_FRAME || winfo . type == WTHEME_TYPE_COMBOTEXT)
		{
			t_clip_interior = true;
			t_interior = tfcontentrect;

			// MW-2007-07-05: [[ Bug 2508 ]] - Missing single pixel border on XP fields
			t_interior = MCU_reduce_rect(t_interior, 1);
		}
		else
			crect = tfcontentrect;
		break;
	case WTHEME_TYPE_SECONDARYGROUP_FRAME:
	case WTHEME_TYPE_GROUP_FRAME:
	case WTHEME_TYPE_GROUP_FILL:
	case WTHEME_TYPE_SECONDARYGROUP_FILL:
		if (winfo . datatype == WTHEME_DATA_RECT)
		{
			t_clip_interior = true;
			t_interior = *(MCRectangle *)winfo . data;
		}
		break;
	}

	MCThemeDrawInfo t_info;
	t_info . theme = (MCWinSysHandle)htheme;
	t_info . part = part;
	t_info . state = state;
	t_info . bounds = trect;
	t_info . clip = crect;
	t_info . clip_interior = t_clip_interior;
	if (t_clip_interior)
		t_info . interior = t_interior;
	dc -> drawtheme(THEME_DRAW_TYPE_BACKGROUND, &t_info);

	return True;
}


Boolean MCNativeTheme::drawprogressbar(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return False;

	bool t_vertical;
	t_vertical = (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0;

	MCWidgetInfo twinfo = winfo;
	twinfo.type = t_vertical ? WTHEME_TYPE_PROGRESSBAR_VERTICAL : WTHEME_TYPE_PROGRESSBAR_HORIZONTAL;
	twinfo.state = winfo.state & WTHEME_STATE_DISABLED;
	drawwidget(dc, twinfo, drect);

	MCRectangle t_inside;
	getwidgetrect(twinfo,WTHEME_METRIC_CONTENTSIZE,drect,t_inside);
	if (t_inside.width == 0 || t_inside.height == 0)
		return True;

	twinfo.type = t_vertical ? WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL : WTHEME_TYPE_PROGRESSBAR_CHUNK;
	drawwidget(dc, twinfo, MCThemeProgressBarGetDone(t_inside, t_vertical, *(const MCWidgetScrollBarInfo *)winfo.data, 0));
	return True;
}

Boolean MCNativeTheme::drawslider(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return False;

	bool t_vertical;
	t_vertical = (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0;

	MCRectangle t_thumb;
	t_thumb = getscrollbarparts(winfo, drect) . thumb;

	uint4 t_default_state;
	t_default_state = winfo.state & WTHEME_STATE_DISABLED;

	MCWidgetInfo twinfo;
	memset(&twinfo,0,sizeof(MCWidgetInfo)); //clear widget info

	// The track is as thick as the theme says, and behind the middle of the thumb
	twinfo.type = t_vertical ? WTHEME_TYPE_SLIDER_TRACK_VERTICAL : WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL;
	twinfo.state = winfo.part == WTHEME_PART_TRACK_DEC || winfo.part == WTHEME_PART_TRACK_INC ? winfo.state : t_default_state;
	MCRectangle t_track;
	t_track = getoptimumsize(twinfo, drect);
	if (t_vertical)
	{
		t_track.height = drect.height;
		t_track.x += (t_thumb.width - t_track.width) >> 1;
	}
	else
	{
		t_track.width = drect.width;
		t_track.y += (t_thumb.height - t_track.height) >> 1;
	}
	drawwidget(dc, twinfo, t_track);

	twinfo.type = t_vertical ? WTHEME_TYPE_SLIDER_THUMB_VERTICAL : WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL;
	twinfo.state = winfo.part == WTHEME_PART_THUMB ? winfo.state : t_default_state;
	drawwidget(dc, twinfo, t_thumb);
	return True;
}

Boolean MCNativeTheme::drawscrollcontrols(MCDC *dc, const MCWidgetInfo &winfo, const MCRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return False;

	bool t_vertical;
	t_vertical = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0;

	MCThemeScrollbarParts t_parts;
	t_parts = getscrollbarparts(winfo, drect);

	uint4 t_default_state;
	t_default_state = winfo.state & WTHEME_STATE_DISABLED;
	t_default_state |= winfo . state & WTHEME_STATE_CONTROL_HOVER;

	MCWidgetInfo twinfo;
	memset(&twinfo,0,sizeof(MCWidgetInfo)); //clear widget info

	if (MCThemeWindowsScrollbarIsShort(drect, t_vertical))
	{
		twinfo . type = WTHEME_TYPE_SPIN;
		twinfo . part = t_vertical ? WTHEME_PART_SPIN_ARROW_UP : WTHEME_PART_SPIN_ARROW_LEFT;
		twinfo . state = winfo . part == WTHEME_PART_ARROW_DEC ? winfo . state : t_default_state;
		drawwidget(dc, twinfo, t_parts . less);

		twinfo . part = t_vertical ? WTHEME_PART_SPIN_ARROW_DOWN : WTHEME_PART_SPIN_ARROW_RIGHT;
		twinfo . state = winfo . part == WTHEME_PART_ARROW_INC ? winfo . state : t_default_state;
		drawwidget(dc, twinfo, t_parts . more);
		return True;
	}

	twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_BUTTON_UP : WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT;
	twinfo . state = winfo . part == WTHEME_PART_ARROW_DEC ? winfo . state : t_default_state;
	drawwidget(dc, twinfo, t_parts . less);

	twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL : WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL;
	twinfo . part = WTHEME_PART_TRACK_DEC;
	twinfo . state = winfo . part == WTHEME_PART_TRACK_DEC ? winfo . state : t_default_state;
	drawwidget(dc, twinfo, t_parts . before);

	if ((t_parts . thumb . height != 0 && t_parts . thumb . width != 0) || (winfo . state & WTHEME_STATE_DISABLED) == 0)
	{
		twinfo . type =  t_vertical ? WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL : WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL;
		twinfo . state = winfo . part == WTHEME_PART_THUMB ? winfo . state : t_default_state;
		drawwidget(dc, twinfo, t_parts . thumb);

		// The gripper is in its middle, where there is place for it
		twinfo.type = t_vertical ? WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL : WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL;
		twinfo.state = t_default_state;

		MCRectangle t_gripper;
		t_gripper = getoptimumsize(twinfo, t_parts . thumb);
		t_gripper . x += (t_parts . thumb . width - t_gripper . width) / 2;
		t_gripper . y += (t_parts . thumb . height - t_gripper . height) / 2;
		if (t_vertical ? t_gripper . y > t_parts . thumb . y : t_gripper . x > t_parts . thumb . x)
			drawwidget(dc, twinfo, t_gripper);
	}

	twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL : WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL;
	twinfo . part = WTHEME_PART_TRACK_INC;
	twinfo . state = winfo . part == WTHEME_PART_TRACK_INC ? winfo . state : t_default_state;
	drawwidget(dc, twinfo, t_parts . after);

	twinfo . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN : WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT;
	twinfo . state = winfo . part == WTHEME_PART_ARROW_INC ? winfo . state : t_default_state;
	drawwidget(dc, twinfo, t_parts . more);
	return True;
}

// How large the theme says that this is
MCRectangle MCNativeTheme::getoptimumsize(const MCWidgetInfo& winfo, const MCRectangle& srect)
{
	MCRectangle t_rect;
	t_rect = kMCEmptyRectangle;
	getwidgetrect(winfo, WTHEME_METRIC_OPTIMUMSIZE, srect, t_rect);
	return t_rect;
}

MCThemeScrollbarParts MCNativeTheme::getscrollbarparts(const MCWidgetInfo& winfo, const MCRectangle& srect)
{
	// (What has no values has no parts)
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return MCThemeScrollbarParts();

	const MCWidgetScrollBarInfo& t_values = *(const MCWidgetScrollBarInfo *)winfo.data;

	bool t_vertical;
	t_vertical = (winfo . attributes & WTHEME_ATT_SBVERTICAL) != 0;

	MCWidgetInfo t_thumb_info;
	memset(&t_thumb_info, 0, sizeof(MCWidgetInfo));

	MCRectangle t_thumb;
	if (winfo.type == WTHEME_TYPE_SLIDER)
	{
		t_thumb_info . type = t_vertical ? WTHEME_TYPE_SLIDER_THUMB_VERTICAL : WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL;
		t_thumb = getoptimumsize(t_thumb_info, srect);
		return MCThemeWindowsSliderGetParts(srect, t_vertical, t_values, t_thumb . width, t_thumb . height);
	}

	// (The theme is asked for the thumb of one that is off. It is as long as the others)
	t_thumb_info . type = t_vertical ? WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL : WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL;
	t_thumb_info . state = WTHEME_STATE_DISABLED;
	t_thumb = getoptimumsize(t_thumb_info, srect);
	return MCThemeWindowsScrollbarGetParts(srect, t_vertical, t_values, t_vertical ? t_thumb . height : t_thumb . width, (winfo . state & WTHEME_STATE_DISABLED) != 0, MCInterfaceControlSettings() . proportional_thumbs);
}

////////////////////////////////////////////////////////////////////////////////

// MW-2011-09-14: [[ Bug 9719 ]] Override to return the actual sizeof(MCThemeDrawInfo).
uint32_t MCNativeTheme::getthemedrawinfosize(void)
{
	return sizeof(MCThemeDrawInfo);
}

int32_t MCNativeTheme::fetchtooltipstartingheight(void)
{
	return 3;
}

bool MCNativeTheme::applythemetotooltipwindow(Window p_window, const MCRectangle& p_rect)
{
	// IM-2014-04-21: [[ Bug 12235 ]] Scale themed tooltip rect to screen coords
	MCRectangle t_screen_rect;
	t_screen_rect = MCscreen->logicaltoscreenrect(p_rect);

	RECT t_win_rect;
	SetRect(&t_win_rect, 0, 0, t_screen_rect . width, t_screen_rect . height);

	HDC t_dc;
	t_dc = GetDC(NULL);

	// A tooltip can have round corners. (Its window owns the region then)
	HRGN t_region;
	t_region = NULL;
	if (m_library -> get_region(getclassof(WTHEME_TYPE_TOOLTIP), t_dc, TTP_STANDARD, TTSS_NORMAL, &t_win_rect, &t_region) == S_OK &&
		!SetWindowRgn((HWND)p_window -> handle . window, t_region, TRUE))
		DeleteObject(t_region);

	ReleaseDC(NULL, t_dc);

	return true;
}

bool MCNativeTheme::drawtooltipbackground(MCContext *p_context, const MCRectangle& p_rect)
{
	MCWidgetInfo t_info;
	memset(&t_info, 0, sizeof(MCWidgetInfo));
	t_info . type = WTHEME_TYPE_TOOLTIP;
	t_info . part = WTHEME_PART_ALL;
	drawwidget(p_context, t_info, p_rect);
	return true;
}

bool MCNativeTheme::settooltiptextcolor(MCContext *p_context)
{
	MCColor t_color;
	t_color . red = 64;
	t_color . green = 64;
	t_color . blue = 64;
	p_context -> setforeground(t_color);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

MCTheme *MCThemeCreateNative(void)
{
	return new MCNativeTheme;
}

////////////////////////////////////////////////////////////////////////////////

typedef void (*MCGDIDrawFunc)(HDC p_hdc, void *p_context);
bool MCGDIDrawAlpha(uint32_t p_width, uint32_t p_height, MCGDIDrawFunc p_draw, void *p_context, MCImageBitmap *&r_bitmap);
void MCGDIDrawTheme(HDC p_dc, void *p_context);

typedef struct
{
	MCThemeDrawType type;
	MCThemeDrawInfo *info;
	MCPoint origin;
} MCGDIThemeDrawContext;

bool MCThemeDraw(MCGContextRef p_context, MCThemeDrawType p_type, MCThemeDrawInfo *p_info_ptr)
{
	bool t_success = true;

	MCImageBitmap *t_bitmap = nil;
	int32_t t_x, t_y;
	uint32_t t_width, t_height;

	MCGRectangle t_dst;

	MCRectangle t_old_bounds, t_old_interior, t_old_clip;
	t_old_bounds = p_info_ptr->bounds;
	t_old_clip = p_info_ptr->clip;
	t_old_interior = p_info_ptr->interior;

	MCGAffineTransform t_transform;
	t_transform = MCGContextGetDeviceTransform(p_context);

	// IM-2013-12-13: [[ HiDPI ]] Improve scaled UI appearance by rendering at transformed size.
	if (MCGAffineTransformIsRectangular(t_transform))
	{
		// render theme elements at scaled size

		MCGRectangle t_scaled_bounds;
		t_scaled_bounds = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->bounds), t_transform);

		MCGRectangle t_scaled_interior;
		t_scaled_interior = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->interior), t_transform);

		MCGRectangle t_scaled_clip;
		t_scaled_clip = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(p_info_ptr->clip), t_transform);

		MCRectangle t_int_bounds;
		t_int_bounds = MCGRectangleGetIntegerInterior(t_scaled_bounds);

		MCRectangle t_int_interior;
		t_int_interior = MCGRectangleGetIntegerBounds(t_scaled_interior);

		MCRectangle t_int_clip;
		t_int_clip = MCGRectangleGetIntegerBounds(t_scaled_clip);
		t_int_clip = MCU_intersect_rect(t_int_clip, t_int_bounds);


		t_width = t_int_clip.width;
		t_height = t_int_clip.height;

		p_info_ptr->bounds = t_int_bounds;
		p_info_ptr->interior = t_int_interior;
		p_info_ptr->clip = t_int_clip;

		t_x = t_int_clip.x;
		t_y = t_int_clip.y;

		t_dst = MCGRectangleApplyAffineTransform(MCRectangleToMCGRectangle(t_int_clip), MCGAffineTransformInvert(t_transform));
	}
	else
	{
		// render at normalsize & draw into target rect
	t_x = p_info_ptr->bounds.x;
	t_y = p_info_ptr->bounds.y;

	t_width = p_info_ptr->bounds.width;
	t_height = p_info_ptr->bounds.height;

		t_dst = MCGRectangleMake(t_x, t_y, t_width, t_height);
	}

	MCGDIThemeDrawContext t_context;
	t_context.type = p_type;
	t_context.info = p_info_ptr;
	t_context.origin = MCPointMake(t_x, t_y);


	// render theme to bitmap
	t_success = MCGDIDrawAlpha(t_width, t_height, MCGDIDrawTheme, &t_context, t_bitmap);
	if (t_success)
	{
		MCGRaster t_raster;
		t_raster = MCImageBitmapGetMCGRaster(t_bitmap, true);
		t_raster.format = kMCGRasterFormat_ARGB;

		
		// MM-2013-12-16: [[ Bug 11567 ]] Use bilinear filter when drawing theme elements.
        // MM-2014-01-27: [[ UpdateImageFilters ]] Updated to use new libgraphics image filter types (was bilinear).
		MCGContextDrawPixels(p_context, t_raster, t_dst, kMCGImageFilterMedium);
	}

	p_info_ptr->bounds = t_old_bounds;
	p_info_ptr->interior = t_old_interior;
	p_info_ptr->clip = t_old_clip;

	MCImageFreeBitmap(t_bitmap);

	return t_success;
}

void MCGDIDrawTheme(HDC p_dc, void *p_context)
{
	MCGDIThemeDrawContext *t_context = (MCGDIThemeDrawContext*)p_context;

	MCThemeDrawInfo& p_info = *t_context->info;

	HRGN t_clip_region = NULL;

	// IM-2013-12-13: [[ HiDPI ]] Use context origin to offset drawing rects
	int32_t t_xoff, t_yoff;
	t_xoff = t_context->origin.x;
	t_yoff = t_context->origin.y;

	MCRectangle t_bounds, t_interior, t_clip;
	t_bounds = MCU_offset_rect(p_info.bounds, -t_xoff, -t_yoff);
	t_interior = MCU_offset_rect(p_info.interior, -t_xoff, -t_yoff);
	t_clip = MCU_offset_rect(p_info.clip, -t_xoff, -t_yoff);

	if (p_info . clip_interior)
	{
		HRGN t_outside_region;
		t_outside_region = CreateRectRgn(t_bounds.x, t_bounds.y, t_bounds.x + t_bounds.width, t_bounds.y + t_bounds.height);

		HRGN t_inside_region;
		t_inside_region = CreateRectRgn(t_interior.x, t_interior.y, t_interior.x + t_interior.width, t_interior.y + t_interior.height);

		CombineRgn(t_inside_region, t_outside_region, t_inside_region, RGN_DIFF);
		DeleteObject(t_outside_region);

		t_clip_region = t_inside_region;
	}

	SaveDC(p_dc);

	if (t_clip_region != NULL)
		SelectClipRgn(p_dc, t_clip_region);

	RECT t_widget_rect;
	RECT t_clip_rect;
	SetRect(&t_widget_rect, t_bounds.x, t_bounds.y, t_bounds.x + t_bounds.width, t_bounds.y + t_bounds.height);
	SetRect(&t_clip_rect, t_clip.x, t_clip.y, t_clip.x + t_clip.width, t_clip.y + t_clip.height);
	MCWin32ThemeGetLibrary() -> draw_background(p_info . theme, p_dc, p_info . part, p_info . state, &t_widget_rect, &t_clip_rect);

	RestoreDC(p_dc, -1);

	if (t_clip_region != NULL)
		DeleteObject(t_clip_region);
}

////////////////////////////////////////////////////////////////////////////////
