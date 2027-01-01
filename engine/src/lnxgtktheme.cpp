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

// Warning: X headers define True and False!

#include "lnxprefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtstring.h"
#include "util.h"
#include "globals.h"
#include "interface-settings.h"
#include "redraw.h"

#include "context.h"
#include "lnx-appearance.h"
#include "lnxtheme.h"

#include <gdk/gdkx.h>
#include <gtk/gtk.h>

////////////////////////////////////////////////////////////////////////////////

extern void gtk_init(void);

static gboolean reload_theme(void)
{
	if (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEGTK)
	{
		// (which removes the pictures of the theme before)
		OXTThemeGetCurrent()->unload();
		OXTThemeGetCurrent()->load();

		// MW-2011-08-17: [[ Redraw ]] The theme has changed so redraw everything.
		OXTRedrawDirtyScreen();

		OXTLinuxAppearanceThemeHasChanged();
	}
	return TRUE;
}

Boolean OXTNativeTheme::load()
{
	static Boolean initialised = False;

	if (!OXTscreen -> hasfeature(PLATFORM_FEATURE_NATIVE_THEMES))
		return False;

	if (!initialised)
	{
		gtk_init();

		initialised = True;
		GtkSettings *settings = gtk_settings_get_default();
		if (settings)
		{
			OXTLinuxAppearanceStart();
			g_signal_connect_data(settings, "notify::gtk-theme-name", G_CALLBACK(reload_theme),
			                      NULL, NULL, (GConnectFlags)0);
		}
	}

	OXTColor t_background;
	moz_gtk_get_widget_color(GTK_STATE_NORMAL, t_background . red, t_background . green, t_background . blue);
	OXTscreen -> background_pixel = t_background;

	// MW-2012-01-27: [[ Bug 9511 ]] Set the hilite color based on the current GTK theme.
	OXTSystemColorSettings t_colors;
	t_colors = OXTInterfaceSystemColorSettings();
	moz_gtk_get_widget_color(GTK_STATE_SELECTED, t_colors . hilite_color . red, t_colors . hilite_color . green, t_colors . hilite_color . blue);
	OXTInterfaceChangeSystemColors(t_colors);

	return True;
}

void OXTNativeTheme::unload()
{
	moz_gtk_shutdown();
	OXTThemeGtkForgetPictures();
}

uint2 OXTNativeTheme::getthemeid()
{
	return LF_NATIVEGTK;
}

uint2 OXTNativeTheme::getthemefamilyid()
{
	return LF_WIN95; //gtk inherits from the win95 theme
}

Boolean OXTNativeTheme::getthemepropbool(Widget_ThemeProps themeprop)
{
	//some themes support hovering and those themes need to redraw controls
	//when mouse is over control. GTK supports this.
	return themeprop == WTHEME_PROP_SUPPORTHOVERING;
}

// MW-2011-09-14: [[ Bug 9719 ]] Return the actual size of the (opaque) OXTThemeDrawInfo struct.
uint32_t OXTNativeTheme::getthemedrawinfosize(void)
{
	return sizeof(OXTThemeDrawInfo);
}

Boolean OXTNativeTheme::iswidgetsupported(Widget_Type wtype)
{
	//return whether widget part is supported
	Boolean ret = False;

	switch(wtype)
	{
	case WTHEME_TYPE_UNDEFINED:
	case WTHEME_TYPE_CHECKBOX:
	case WTHEME_TYPE_PUSHBUTTON:
	case WTHEME_TYPE_RADIOBUTTON:
	case WTHEME_TYPE_OPTIONBUTTON:
	case WTHEME_TYPE_COMBO:
	case WTHEME_TYPE_COMBOBUTTON:
	case WTHEME_TYPE_COMBOTEXT:
	case WTHEME_TYPE_PULLDOWN:
	case WTHEME_TYPE_TABPANE:
	case WTHEME_TYPE_TAB:
	case WTHEME_TYPE_TEXTFIELD_FRAME:
#ifdef _LINUX_GTK3
	case WTHEME_TYPE_TEXTFIELD_FILL:
#endif
	case WTHEME_TYPE_SCROLLBAR:
	case WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL:

	case WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_UP:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT:
	case WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT:
	case WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL:
		// "pane separators"
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL:
	case WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL:
	case WTHEME_TYPE_SMALLSCROLLBAR:
	case WTHEME_TYPE_MENUITEMHIGHLIGHT:
	case WTHEME_TYPE_SLIDER_TRACK_VERTICAL:
	case WTHEME_TYPE_PROGRESSBAR:
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_PROGRESSBAR_HORIZONTAL:
	case WTHEME_TYPE_PROGRESSBAR_VERTICAL:
	case WTHEME_TYPE_PROGRESSBAR_CHUNK:
	case WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL:
	case WTHEME_TYPE_TOOLTIP:
		ret = True;
		break;
	default:
		ret = False;
	}

	return ret;
}

////////////////////////////////////////////////////////////////////////////////

// What the theme says of its scrollbars, or of its sliders
static OXTThemeGtkScrollbarMetrics gtk_scrollbar_metrics(bool p_slider)
{
	gint t_thickness, t_border, t_arrow;
	t_thickness = t_border = t_arrow = 0;
	if (p_slider)
		moz_gtk_get_slider_metrics(&t_thickness, &t_border, &t_arrow);
	else
		moz_gtk_get_scrollbar_metrics(&t_thickness, &t_border, &t_arrow);

	OXTThemeGtkScrollbarMetrics t_metrics;
	t_metrics . thickness = t_thickness;
	t_metrics . border = t_border;
	t_metrics . arrow = t_arrow;
	return t_metrics;
}

int4 OXTNativeTheme::getmetric(Widget_Metric wmetric)
{
	int4 t_value = 0;
	switch (wmetric)
	{
	case WTHEME_METRIC_TABNONSELECTEDOFFSET:
		return 1;
	case WTHEME_METRIC_TABOVERLAP:
		return -1;
	case WTHEME_METRIC_TABRIGHTMARGIN:
	case WTHEME_METRIC_TABLEFTMARGIN:
		return 12;
	case WTHEME_METRIC_TRACKSIZE:
		{
			// As wide as a scrollbar is
			OXTThemeGtkScrollbarMetrics t_metrics;
			t_metrics = gtk_scrollbar_metrics(false);
			return t_metrics . border * 2 + t_metrics . thickness;
		}
	case WTHEME_METRIC_CHECKBUTTON_INDICATORSIZE:
		moz_gtk_checkbox_get_metrics(&t_value, NULL);
		break;
	case WTHEME_METRIC_CHECKBUTTON_INDICATORSPACING:
		moz_gtk_checkbox_get_metrics(NULL, &t_value);
		break;
	case WTHEME_METRIC_RADIOBUTTON_INDICATORSIZE:
		moz_gtk_radiobutton_get_metrics(&t_value, NULL);
		break;
	case WTHEME_METRIC_RADIOBUTTON_INDICATORSPACING:
		moz_gtk_radiobutton_get_metrics(NULL, &t_value);
		break;
	default:
		break;
	}
	return t_value;
}

OXTThemeScrollbarParts OXTNativeTheme::getscrollbarparts(const OXTWidgetInfo& winfo, const OXTRectangle& srect)
{
	// (What has no values has no parts)
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return OXTThemeScrollbarParts();

	const OXTWidgetScrollBarInfo& t_values = *(const OXTWidgetScrollBarInfo *)winfo.data;

	bool t_vertical;
	t_vertical = (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0;
	if (winfo.type == WTHEME_TYPE_SLIDER)
		return OXTThemeGtkSliderGetParts(srect, t_vertical, gtk_scrollbar_metrics(true), t_values);
	return OXTThemeGtkScrollbarGetParts(srect, t_vertical, gtk_scrollbar_metrics(false), t_values, OXTInterfaceControlSettings() . proportional_thumbs);
}

// The button of a combo box is at its right end, as wide as the combo box is high
static OXTRectangle OXTThemeGtkGetComboButton(const OXTRectangle& p_rect)
{
	return OXTU_make_rect(p_rect . x + p_rect . width - p_rect . height, p_rect . y, p_rect . height, p_rect . height);
}

void OXTNativeTheme::getwidgetrect(const OXTWidgetInfo &winfo, Widget_Metric wmetric, const OXTRectangle &srect, OXTRectangle &drect)
{
	switch (wmetric)
	{
	case WTHEME_METRIC_CONTENTSIZE:
		{
			// What is inside of its border
			gint t_across, t_down;
			if (moz_gtk_get_widget_border(OXTThemeGtkGetWidget(winfo) . type, &t_across, &t_down) == MOZ_GTK_SUCCESS)
				OXTU_set_rect(drect, srect . x + t_across, srect . y + t_down, srect . width - t_across * 2, srect . height - t_down * 2);
		}
		break;

	case WTHEME_METRIC_DRAWSIZE:
		// What a scrollbar, or a slider, fills of it: the theme says how thick they are.
		// (The border at the ends is that of a scrollbar, of a slider too)
		if (winfo.type == WTHEME_TYPE_SCROLLBAR || winfo.type == WTHEME_TYPE_SLIDER)
			drect = OXTThemeGtkScrollbarGetTrack(srect, (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0, getscrollbarparts(winfo, srect), gtk_scrollbar_metrics(false) . border);
		break;

	case WTHEME_METRIC_PARTSIZE:
		switch (winfo.type)
		{
		case WTHEME_TYPE_SCROLLBAR:
		case WTHEME_TYPE_PROGRESSBAR:
		case WTHEME_TYPE_SLIDER:
			drect = OXTThemeScrollbarPartGetRect(getscrollbarparts(winfo, srect), winfo.part);
			break;
		case WTHEME_TYPE_COMBO:
			if (winfo.part == WTHEME_PART_COMBOBUTTON)
				drect = OXTThemeGtkGetComboButton(srect);
			else if (winfo.part == WTHEME_PART_COMBOTEXT)
				drect = OXTU_subtract_rect(srect, OXTThemeGtkGetComboButton(srect));
			break;
		default:
			break;
		}
		break;

	default:
		break;
	}
}

////////////////////////////////////////////////////////////////////////////////

// The arrow of a short scrollbar that is at a place
static Widget_Part OXTThemeGtkSpinButtonPartAt(const OXTRectangle& p_rect, int2 p_x, int2 p_y)
{
	// FG-2014-07-30: [[ Bugfix 13025 ]] Spinbox arrows were inverted
	const struct { GtkArrowType type; Widget_Part part; } kArrows[] =
	{
		{ GTK_ARROW_UP, WTHEME_PART_ARROW_DEC },
		{ GTK_ARROW_DOWN, WTHEME_PART_ARROW_INC },
	};
	GdkRectangle t_rect = { p_rect . x, p_rect . y, p_rect . width, p_rect . height };
	for (const auto& t_arrow : kArrows)
	{
		GdkRectangle t_button, t_picture;
		spinbutton_get_rects(t_arrow . type, &t_rect, t_button, t_picture);
		if (OXTU_point_in_rect(OXTU_make_rect(t_button . x, t_button . y, t_button . width, t_button . height), p_x, p_y))
			return t_arrow . part;
	}
	return WTHEME_PART_UNDEFINED;
}

Widget_Part OXTNativeTheme::hittest(const OXTWidgetInfo &winfo, int2 mx, int2 my, const OXTRectangle &drect)
{
	switch (winfo.type)
	{
	case WTHEME_TYPE_SMALLSCROLLBAR:
		return OXTThemeGtkSpinButtonPartAt(drect, mx, my);
	case WTHEME_TYPE_SLIDER:
	case WTHEME_TYPE_SCROLLBAR:
		return OXTThemeScrollbarPartAt(getscrollbarparts(winfo, drect), mx, my);
	default:
		return OXTU_point_in_rect(drect, mx, my) ? WTHEME_PART_ALL : WTHEME_PART_UNDEFINED;
	}
}

////////////////////////////////////////////////////////////////////////////////

// Draws it as large as p_size, into p_rect
static void OXTThemeGtkDrawWidget(OXTDC *dc, const OXTWidgetInfo& p_info, const OXTRectangle& p_size, const OXTRectangle& p_rect)
{
	OXTThemeDrawInfo t_info;
	t_info . picture . widget = OXTThemeGtkGetWidget(p_info);
	t_info . picture . width = p_size . width;
	t_info . picture . height = p_size . height;
	t_info . rect = p_rect;
	dc -> drawtheme(THEME_DRAW_TYPE_GTK, &t_info);
}

// Draw one of the parts. Those that the mouse is not on, and does not hold, are as they are
// without it
void OXTNativeTheme::drawpart(OXTDC *dc, const OXTWidgetInfo& winfo, Widget_Part p_part, Widget_Type p_type, const OXTRectangle& p_rect)
{
	OXTWidgetInfo t_info;
	memset(&t_info, 0, sizeof(OXTWidgetInfo));
	t_info.type = p_type;
	t_info.state = winfo.part == p_part ? winfo.state : winfo.state & WTHEME_STATE_DISABLED;
	t_info.datatype = winfo.datatype;
	t_info.data = winfo.data;
	drawwidget(dc, t_info, p_rect);
}

void OXTNativeTheme::drawprogressbar(OXTDC *dc, const OXTWidgetInfo &winfo, const OXTRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return;

	bool t_vertical;
	t_vertical = (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0;

	OXTWidgetInfo twinfo = winfo;
	twinfo.type = t_vertical ? WTHEME_TYPE_PROGRESSBAR_VERTICAL : WTHEME_TYPE_PROGRESSBAR_HORIZONTAL;
	twinfo.state = winfo.state & WTHEME_STATE_DISABLED;
	drawwidget(dc, twinfo, drect);

	// Across it, what is done is inside the border. Along it, the border is left out at the
	// end of what is done. (A bar whose border the theme doesn't tell has none)
	OXTRectangle t_inside = drect;
	getwidgetrect(twinfo, WTHEME_METRIC_CONTENTSIZE, drect, t_inside);

	uint1 t_border;
	t_border = drect.width - t_inside.width;
	if (t_vertical)
		t_inside.height = drect.height;
	else
		t_inside.width = drect.width;
	if (t_inside.width == 0 || t_inside.height == 0)
		return;

	twinfo.type = t_vertical ? WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL : WTHEME_TYPE_PROGRESSBAR_CHUNK;
	drawwidget(dc, twinfo, OXTThemeProgressBarGetDone(t_inside, t_vertical, *(const OXTWidgetScrollBarInfo *)winfo.data, t_border));
}

void OXTNativeTheme::drawSlider(OXTDC *dc, const OXTWidgetInfo &winfo,
                               const OXTRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return;

	bool t_vertical;
	t_vertical = (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0;

	OXTRectangle t_thumb, t_track;
	t_thumb = getscrollbarparts(winfo, drect) . thumb;
	getwidgetrect(winfo, WTHEME_METRIC_DRAWSIZE, drect, t_track);
#ifdef _LINUX_GTK3
	// OXT-Beyond: these are as wide as the theme's slider is, also in one that is
	// narrower. GTK 3's track and knob are drawn in the middle of what they are
	// given, so there they were too low, and the slider's edge cut the knob off.
	// (GTK 2's engine draws the sliders of old stacks that way, and still does.)
	if (t_vertical)
	{
		t_thumb.width = OXTMin(t_thumb.width, drect.width);
		t_track.width = OXTMin(t_track.width, drect.width);
	}
	else
	{
		t_thumb.height = OXTMin(t_thumb.height, drect.height);
		t_track.height = OXTMin(t_track.height, drect.height);
	}
#endif

	drawpart(dc, winfo, WTHEME_PART_TRACK_DEC, t_vertical ? WTHEME_TYPE_SLIDER_TRACK_VERTICAL : WTHEME_TYPE_SLIDER_TRACK_HORIZONTAL, t_track);
	if (t_thumb.width != 0 && t_thumb.height != 0)
		drawpart(dc, winfo, WTHEME_PART_THUMB, t_vertical ? WTHEME_TYPE_SLIDER_THUMB_VERTICAL : WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL, t_thumb);
}

void OXTNativeTheme::drawScrollbar(OXTDC *dc, const OXTWidgetInfo &winfo,
                                  const OXTRectangle &drect)
{
	if (winfo.datatype != WTHEME_DATA_SCROLLBAR)
		return;

	bool t_vertical;
	t_vertical = (winfo.attributes & WTHEME_ATT_SBVERTICAL) != 0;

	OXTThemeScrollbarParts t_parts;
	t_parts = getscrollbarparts(winfo, drect);

	// Crux needs the track to be the same size as the actual scroll bar, so we
	// paint that first.
	OXTRectangle t_track;
	getwidgetrect(winfo, WTHEME_METRIC_DRAWSIZE, drect, t_track);
	drawpart(dc, winfo, WTHEME_PART_TRACK_DEC, t_vertical ? WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL : WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL, t_track);

	drawpart(dc, winfo, WTHEME_PART_ARROW_DEC, t_vertical ? WTHEME_TYPE_SCROLLBAR_BUTTON_UP : WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT, t_parts . less);
	drawpart(dc, winfo, WTHEME_PART_ARROW_INC, t_vertical ? WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN : WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT, t_parts . more);

	//TS - 2007-10-25 - theme adjustments
	OXTRectangle t_thumb;
	t_thumb = t_parts . thumb;
	if (t_vertical)
		t_thumb.height++;
	else
		t_thumb.width++;
	if (t_thumb.width != 0 && t_thumb.height != 0)
		drawpart(dc, winfo, WTHEME_PART_THUMB, t_vertical ? WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL : WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL, t_thumb);
}

// The frame of a field is drawn without what is inside of it, which has a colour of its own
// (and so its pictures are small). Each of its edges is that of a field that is only 8 pixels
// high, or wide
void OXTNativeTheme::drawfieldframe(OXTDC *dc, const OXTWidgetInfo& winfo, const OXTRectangle& drect)
{
	const int4 kField = 8;
	const int4 kEdge = 3;

	int4 t_right, t_bottom;
	t_right = drect . x + drect . width;
	t_bottom = drect . y + drect . height;

	const struct { OXTRectangle field; OXTRectangle edge; } kEdges[] =
	{
		// at the top, and at the bottom
		{ OXTU_make_rect(drect . x, drect . y, drect . width, kField), OXTU_make_rect(drect . x, drect . y, drect . width, kEdge) },
		{ OXTU_make_rect(drect . x, t_bottom - kField, drect . width, kField), OXTU_make_rect(drect . x, t_bottom - kEdge, drect . width, kEdge) },
		// between them at the left, and at the right
		{ OXTU_make_rect(drect . x, drect . y, kField, drect . height), OXTU_make_rect(drect . x, drect . y + kEdge, kEdge, drect . height - 2 * kEdge) },
		{ OXTU_make_rect(t_right - kField, drect . y, kField, drect . height), OXTU_make_rect(t_right - kEdge, drect . y + kEdge, kEdge, drect . height - 2 * kEdge) },
	};
	for (const auto& t_edge : kEdges)
	{
		dc -> save();
		dc -> cliprect(t_edge . edge);
		OXTThemeGtkDrawWidget(dc, winfo, t_edge . field, t_edge . field);
		dc -> restore();
	}
}

#ifdef _LINUX_GTK3
void OXTNativeTheme::drawfieldfill(OXTDC *dc, const OXTRectangle& drect)
{
	// Fill what the frame below is around with the colour, or the pattern,
	// that dc has
	GtkBorder t_inset;
	gint t_radius;
	gboolean t_below_frame;
	moz_gtk3_get_entry_inside(&t_inset, &t_radius, &t_below_frame);
	// (the frame's corners are as round as a control 8 pixels high can
	// have them)
	t_radius = OXTU_min(t_radius, 8 / 2);
	OXTRectangle t_inside;
	t_inside . x = drect . x + t_inset . left;
	t_inside . y = drect . y + t_inset . top;
	t_inside . width = OXTU_max(drect . width - t_inset . left - t_inset . right, 0);
	t_inside . height = OXTU_max(drect . height - t_inset . top - t_inset . bottom, 0);
	dc -> setquality(QUALITY_SMOOTH);
	// Below a line, only as far as its middle: half a pixel
	dc -> fillroundrect(t_inside, OXTU_max(2 * t_radius - (t_below_frame ? 1 : 0), 0), t_below_frame);
	dc -> setquality(QUALITY_DEFAULT);
}
#endif

Boolean OXTNativeTheme::drawwidget(OXTDC *dc, const OXTWidgetInfo & winfo, const OXTRectangle & drect)
{
	if (drect . width == 0 || drect . height == 0)
		return False;

	switch (winfo.type)
	{
	case WTHEME_TYPE_SLIDER:
		drawSlider(dc, winfo, drect);
		break;

	case WTHEME_TYPE_SCROLLBAR:
		drawScrollbar(dc, winfo, drect);
		break;

	case WTHEME_TYPE_PROGRESSBAR:
		drawprogressbar(dc, winfo, drect);
		break;

	case WTHEME_TYPE_COMBO:
		{
			OXTRectangle t_button;
			t_button = OXTThemeGtkGetComboButton(drect);
			OXTWidgetInfo t_info = winfo;
			t_info.type = WTHEME_TYPE_TEXTFIELD_FRAME;
			drawwidget(dc, t_info, OXTU_subtract_rect(drect, t_button));
			t_info.type = WTHEME_TYPE_COMBOBUTTON;
			drawwidget(dc, t_info, t_button);
		}
		break;

	case WTHEME_TYPE_TEXTFIELD_FRAME:
		drawfieldframe(dc, winfo, drect);
		break;

#ifdef _LINUX_GTK3
	case WTHEME_TYPE_TEXTFIELD_FILL:
		drawfieldfill(dc, drect);
		break;
#endif

	case WTHEME_TYPE_TAB:
		{
			// Not over the pane's edge
			OXTRectangle t_rect = drect;
			t_rect . height -= 1;
			OXTThemeGtkDrawWidget(dc, winfo, drect, t_rect);
		}
		break;

	default:
		OXTThemeGtkDrawWidget(dc, winfo, drect, drect);
		break;
	}
	return True;
}

OXTTheme *OXTThemeCreateNative(void)
{
	return new OXTNativeTheme;
}

////////////////////////////////////////////////////////////////////////////////
