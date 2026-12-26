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

#ifndef __MC_THEME_GEOMETRY__
#define __MC_THEME_GEOMETRY__

#include "mctheme.h"

////////////////////////////////////////////////////////////////////////////////

// Where the parts of a scrollbar, a slider and a progress bar are. Those of GTK, of
// Windows and of the looks that the engine draws are each a little different, so each has
// a function of its own here. (A Mac says itself where the parts of its own are, and is
// told what it needs for that.) None of them asks the system or an object: they are given
// what they need to know.

struct MCThemeScrollbarParts
{
	// The arrow to its start and the one to its end. A slider has none
	MCRectangle less;
	MCRectangle more;
	// What the user moves, and the track before it and after it
	MCRectangle thumb;
	MCRectangle before;
	MCRectangle after;
};

// What is at a place, and where a part is
Widget_Part MCThemeScrollbarPartAt(const MCThemeScrollbarParts& p_parts, int2 p_x, int2 p_y);
MCRectangle MCThemeScrollbarPartGetRect(const MCThemeScrollbarParts& p_parts, Widget_Part p_part);

// A thumb is as long as what it stands for, or all have this length (the
// proportionalThumbs is false)
const int32_t kMCThemeFixedThumbLength = 17;

////////////////////////////////////////

// What a theme of GTK says of its scrollbars or of its sliders, in pixels: how thick the
// thumb and the arrows are, what is around them, and how long an arrow is
struct MCThemeGtkScrollbarMetrics
{
	int32_t thickness;
	int32_t border;
	int32_t arrow;
};

MCThemeScrollbarParts MCThemeGtkScrollbarGetParts(const MCRectangle& p_rect, bool p_vertical, const MCThemeGtkScrollbarMetrics& p_metrics, const MCWidgetScrollBarInfo& p_values, bool p_proportional);
MCThemeScrollbarParts MCThemeGtkSliderGetParts(const MCRectangle& p_rect, bool p_vertical, const MCThemeGtkScrollbarMetrics& p_metrics, const MCWidgetScrollBarInfo& p_values);
// What is drawn below them: it is as long as all of them and the border at both ends
MCRectangle MCThemeGtkScrollbarGetTrack(const MCRectangle& p_rect, bool p_vertical, const MCThemeScrollbarParts& p_parts, int32_t p_border);

////////////////////////////////////////

// The shortest thumb is what the theme of Windows says. One that is off has no thumb
MCThemeScrollbarParts MCThemeWindowsScrollbarGetParts(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, int32_t p_shortest_thumb, bool p_off, bool p_proportional);
// The thumb of a slider is as large as the theme says
MCThemeScrollbarParts MCThemeWindowsSliderGetParts(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, uint2 p_thumb_width, uint2 p_thumb_height);

// Whether a scrollbar is so short that it is two arrows and nothing else
bool MCThemeWindowsScrollbarIsShort(const MCRectangle& p_rect, bool p_vertical);

////////////////////////////////////////

// What a Mac is told of a scrollbar, a slider or a progress bar, in pixels of its length: how
// far it can go, how far it has gone, and how long the thumb of a scrollbar is. With nowhere
// to go there is no thumb
struct MCThemeMacTrack
{
	int32_t length;
	int32_t value;
	int32_t thumb;
};

MCThemeMacTrack MCThemeMacScrollbarGetTrack(const MCRectangle& p_rect, const MCWidgetScrollBarInfo& p_values);
// (Of a progress bar, too)
MCThemeMacTrack MCThemeMacSliderGetTrack(const MCRectangle& p_rect, const MCWidgetScrollBarInfo& p_values);

// Whether a scrollbar that stands is so short that it is two small arrows and nothing else
bool MCThemeMacScrollbarIsShort(const MCRectangle& p_rect);

////////////////////////////////////////

// The looks that the engine draws have square arrows, so only the thumb is asked for. The
// rectangle is what is inside the border
MCRectangle MCThemeLookScrollbarGetThumb(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, int32_t p_shortest_thumb, bool p_proportional);
// The thumb of a scale is as large as the look says
MCRectangle MCThemeLookScaleGetThumb(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, uint2 p_thumb_length, uint2 p_thumb_thickness);

////////////////////////////////////////

// How much of a progress bar is done: from the left, or from the bottom of one that
// stands. What is left out at the end is as wide as the border
MCRectangle MCThemeProgressBarGetDone(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, int32_t p_border);

////////////////////////////////////////////////////////////////////////////////

#endif
