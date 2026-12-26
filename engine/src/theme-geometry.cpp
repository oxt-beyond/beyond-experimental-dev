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

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"
#include "theme-geometry.h"

////////////////////////////////////////////////////////////////////////////////

namespace {

// A bar as it is along itself, so that one that stands is worked out as one that lies
struct Bar
{
	Bar(const MCRectangle& p_rect, bool p_vertical)
		: vertical(p_vertical),
		  start(p_vertical ? p_rect . y : p_rect . x),
		  length(p_vertical ? p_rect . height : p_rect . width),
		  side(p_vertical ? p_rect . x : p_rect . y),
		  thickness(p_vertical ? p_rect . width : p_rect . height)
	{
	}

	// What is between two places along it, and so far across
	MCRectangle Between(int32_t p_from, int32_t p_to, int32_t p_side, int32_t p_thickness) const
	{
		if (vertical)
			return MCU_make_rect(p_side, p_from, p_thickness, p_to - p_from);
		return MCU_make_rect(p_from, p_side, p_to - p_from, p_thickness);
	}

	// As thick as the bar is
	MCRectangle Between(int32_t p_from, int32_t p_to) const
	{
		return Between(p_from, p_to, side, thickness);
	}

	bool vertical;
	int32_t start;
	int32_t length;
	int32_t side;
	int32_t thickness;
};

} // anonymous namespace

////////////////////////////////////////////////////////////////////////////////

Widget_Part MCThemeScrollbarPartAt(const MCThemeScrollbarParts& p_parts, int2 p_x, int2 p_y)
{
	if (MCU_point_in_rect(p_parts . less, p_x, p_y))
		return WTHEME_PART_ARROW_DEC;
	if (MCU_point_in_rect(p_parts . more, p_x, p_y))
		return WTHEME_PART_ARROW_INC;
	if (MCU_point_in_rect(p_parts . after, p_x, p_y))
		return WTHEME_PART_TRACK_INC;
	if (MCU_point_in_rect(p_parts . thumb, p_x, p_y))
		return WTHEME_PART_THUMB;
	if (MCU_point_in_rect(p_parts . before, p_x, p_y))
		return WTHEME_PART_TRACK_DEC;
	return WTHEME_PART_UNDEFINED;
}

MCRectangle MCThemeScrollbarPartGetRect(const MCThemeScrollbarParts& p_parts, Widget_Part p_part)
{
	switch (p_part)
	{
	case WTHEME_PART_ARROW_DEC:
		return p_parts . less;
	case WTHEME_PART_ARROW_INC:
		return p_parts . more;
	case WTHEME_PART_TRACK_DEC:
		return p_parts . before;
	case WTHEME_PART_TRACK_INC:
		return p_parts . after;
	case WTHEME_PART_THUMB:
		return p_parts . thumb;
	default:
		return kMCEmptyRectangle;
	}
}

////////////////////////////////////////////////////////////////////////////////

// Where a thumb starts along its bar, and how long it is
struct MCThemeThumbPlace
{
	int32_t start;
	int32_t length;
};

// A thumb that is as long as what it stands for, that is p_size of the range, but no
// shorter than this. Its track is so long, and starts here
static MCThemeThumbPlace MCThemePlaceThumb(int32_t p_from, int32_t p_track, const MCWidgetScrollBarInfo& p_values, double p_size, int32_t p_shortest)
{
	MCThemeThumbPlace t_thumb;
	t_thumb . start = p_from;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range == 0.0 || fabs(t_range) == p_values . thumbsize)
	{
		// (There is nowhere to go)
		t_thumb . length = p_track - 1;
		return t_thumb;
	}

	t_thumb . start += (int32_t)(p_track * (p_values . thumbpos - p_values . startvalue) / t_range);
	t_range = fabs(t_range);
	t_thumb . length = (uint2)(int32_t)(p_size * p_track / t_range);
	if (t_thumb . length < p_shortest)
	{
		// It is longer than it should be, so it goes less far
		t_thumb . start -= (int32_t)((p_shortest - t_thumb . length) * (p_values . thumbpos + p_size - p_values . startvalue) / t_range);
		t_thumb . start = MCMax(t_thumb . start, p_from);
		t_thumb . length = p_shortest;
	}
	return t_thumb;
}

// One that is always as long, and goes so far from there
static MCThemeThumbPlace MCThemePlaceFixedThumb(int32_t p_from, int32_t p_way, const MCWidgetScrollBarInfo& p_values)
{
	MCThemeThumbPlace t_thumb;
	t_thumb . start = p_from;
	t_thumb . length = kMCThemeFixedThumbLength;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	t_range -= t_range < 0 ? -p_values . thumbsize : p_values . thumbsize;
	if (t_range != 0.0)
		t_thumb . start += (int32_t)(p_way * (p_values . thumbpos - p_values . startvalue) / t_range);
	return t_thumb;
}

////////////////////////////////////////////////////////////////////////////////

// The arrows of GTK's scrollbars are so long, and what the thumb stands for is p_size
static MCThemeScrollbarParts MCThemeGtkGetParts(const Bar& p_bar, const MCThemeGtkScrollbarMetrics& p_metrics, int32_t p_arrow, bool p_has_thumb, const MCWidgetScrollBarInfo& p_values, double p_size, bool p_proportional)
{
	int32_t t_thickness;
	t_thickness = p_metrics . thickness;
	if (t_thickness < 1)
		t_thickness += 2 * p_metrics . border;

	int32_t t_side;
	t_side = p_bar . side + p_metrics . border;

	int32_t t_first, t_from, t_to, t_last;
	t_first = p_bar . start + p_metrics . border;
	t_from = t_first + p_arrow;
	t_last = p_bar . start + p_bar . length - p_metrics . border;
	t_to = t_last - p_arrow;

	MCThemeScrollbarParts t_parts;
	t_parts . less = p_bar . Between(t_first, t_from, t_side, t_thickness);
	t_parts . more = p_bar . Between(t_to, t_last, t_side, t_thickness);
	if (!p_has_thumb)
	{
		t_parts . thumb = kMCEmptyRectangle;
		t_parts . before = p_bar . Between(p_bar . start, p_bar . start + p_bar . length, p_bar . side, t_thickness);
		t_parts . after = t_parts . before;
		return t_parts;
	}

	MCThemeThumbPlace t_thumb;
	if (p_proportional)
		t_thumb = MCThemePlaceThumb(t_from, t_to - t_from, p_values, p_size, p_bar . thickness);
	else
		// (The way of one that stands is wrong)
		t_thumb = MCThemePlaceFixedThumb(p_bar . start + p_bar . thickness, (p_bar . vertical ? 0 : p_bar . length) - 2 * p_bar . thickness - kMCThemeFixedThumbLength, p_values);

	// The track is as thick as the arrows and what is around them
	int32_t t_end, t_track_thickness;
	t_end = t_thumb . start + t_thumb . length;
	t_track_thickness = t_thickness + 2 * p_metrics . border;
	t_parts . thumb = p_bar . Between(t_thumb . start, t_end, t_side, t_thickness);
	t_parts . before = p_bar . Between(t_from, t_thumb . start, p_bar . side, t_track_thickness);
	t_parts . after = p_bar . Between(t_end, t_to, p_bar . side, t_track_thickness);
	return t_parts;
}

MCThemeScrollbarParts MCThemeGtkScrollbarGetParts(const MCRectangle& p_rect, bool p_vertical, const MCThemeGtkScrollbarMetrics& p_metrics, const MCWidgetScrollBarInfo& p_values, bool p_proportional)
{
	Bar t_bar(p_rect, p_vertical);

	// (A short one is all track)
	bool t_has_thumb;
	t_has_thumb = p_values . thumbsize != 0 && t_bar . length > t_bar . thickness * 3;
	return MCThemeGtkGetParts(t_bar, p_metrics, p_metrics . arrow, t_has_thumb, p_values, p_values . thumbsize, p_proportional);
}

MCThemeScrollbarParts MCThemeGtkSliderGetParts(const MCRectangle& p_rect, bool p_vertical, const MCThemeGtkScrollbarMetrics& p_metrics, const MCWidgetScrollBarInfo& p_values, bool p_proportional)
{
	// (Its thumb stands for one value)
	MCWidgetScrollBarInfo t_values;
	t_values = p_values;
	t_values . thumbsize = 1;
	return MCThemeGtkGetParts(Bar(p_rect, p_vertical), p_metrics, 0, true, t_values, p_vertical ? 1 : 0, p_proportional);
}

MCRectangle MCThemeGtkScrollbarGetTrack(const MCRectangle& p_rect, bool p_vertical, const MCThemeScrollbarParts& p_parts, int32_t p_border)
{
	// (The track of a short one is there twice)
	int32_t t_length;
	t_length = Bar(p_parts . less, p_vertical) . length + Bar(p_parts . more, p_vertical) . length;
	t_length += Bar(p_parts . thumb, p_vertical) . length;
	t_length += Bar(p_parts . before, p_vertical) . length + Bar(p_parts . after, p_vertical) . length;
	t_length += 2 * p_border;

	Bar t_bar(p_rect, p_vertical);
	return t_bar . Between(t_bar . start, t_bar . start + t_length, t_bar . side, Bar(p_parts . after, p_vertical) . thickness);
}

////////////////////////////////////////////////////////////////////////////////

bool MCThemeWindowsScrollbarIsShort(const MCRectangle& p_rect, bool p_vertical)
{
	Bar t_bar(p_rect, p_vertical);
	return t_bar . thickness * 2 >= t_bar . length;
}

MCThemeScrollbarParts MCThemeWindowsScrollbarGetParts(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, int32_t p_shortest_thumb, bool p_off, bool p_proportional)
{
	Bar t_bar(p_rect, p_vertical);

	MCThemeScrollbarParts t_parts;
	if (MCThemeWindowsScrollbarIsShort(p_rect, p_vertical))
	{
		int32_t t_half;
		t_half = t_bar . length / 2;
		t_parts . less = t_bar . Between(t_bar . start, t_bar . start + t_half);
		t_parts . more = t_bar . Between(t_bar . start + t_half, t_bar . start + 2 * t_half);
		t_parts . thumb = kMCEmptyRectangle;
		t_parts . before = kMCEmptyRectangle;
		t_parts . after = kMCEmptyRectangle;
		return t_parts;
	}

	// The arrows are square, and the track is what is between them
	int32_t t_from, t_to, t_track;
	t_from = t_bar . start + t_bar . thickness;
	t_to = t_bar . start + t_bar . length - t_bar . thickness;
	t_track = t_to - t_from;

	int32_t t_offset, t_thumb_length;
	t_offset = t_track;
	t_thumb_length = 0;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (!p_off && t_range != 0)
	{
		t_thumb_length = (int32_t)ceil(t_track * p_values . thumbsize / t_range);
		if (t_thumb_length < p_shortest_thumb || !p_proportional)
		{
			t_thumb_length = p_shortest_thumb;
			t_offset = (int32_t)floor((t_track - t_thumb_length) * (p_values . thumbpos - p_values . startvalue) / (t_range - (t_range > 0 ? p_values . thumbsize : -p_values . thumbsize)));
		}
		else
			t_offset = (int32_t)floor(t_track * (p_values . thumbpos - p_values . startvalue) / t_range);

		// (There is none where it does not fit)
		if (t_thumb_length > t_track)
		{
			t_thumb_length = 0;
			t_offset = t_track;
		}
	}

	int32_t t_thumb;
	t_thumb = t_from + t_offset;
	t_parts . less = t_bar . Between(t_bar . start, t_from);
	t_parts . before = t_bar . Between(t_from, t_thumb);
	t_parts . thumb = t_bar . Between(t_thumb, t_thumb + t_thumb_length);
	t_parts . after = t_bar . Between(t_thumb + t_thumb_length, t_to);
	t_parts . more = t_bar . Between(t_to, t_bar . start + t_bar . length);
	return t_parts;
}

MCThemeScrollbarParts MCThemeWindowsSliderGetParts(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, uint2 p_thumb_width, uint2 p_thumb_height)
{
	Bar t_bar(p_rect, p_vertical);

	MCThemeScrollbarParts t_parts;
	t_parts . less = kMCEmptyRectangle;
	t_parts . more = kMCEmptyRectangle;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range == 0)
	{
		t_parts . thumb = kMCEmptyRectangle;
		t_parts . before = p_rect;
		t_parts . after = t_bar . Between(t_bar . start + t_bar . length, t_bar . start + t_bar . length);
		return t_parts;
	}

	int32_t t_thumb_length, t_thumb;
	t_thumb_length = p_vertical ? p_thumb_height : p_thumb_width;
	t_thumb = t_bar . start + (int32_t)floor((t_bar . length - t_thumb_length) * (p_values . thumbpos - p_values . startvalue) / t_range);
	t_parts . before = t_bar . Between(t_bar . start, t_thumb);
	t_parts . thumb = t_bar . Between(t_thumb, t_thumb + t_thumb_length, t_bar . side, p_vertical ? p_thumb_width : p_thumb_height);
	t_parts . after = t_bar . Between(t_thumb + t_thumb_length, t_bar . start + t_bar . length);
	return t_parts;
}

////////////////////////////////////////////////////////////////////////////////

MCRectangle MCThemeLookScrollbarGetThumb(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, int32_t p_shortest_thumb, bool p_proportional)
{
	Bar t_bar(p_rect, p_vertical);

	// (The arrows are square)
	int32_t t_from, t_track;
	t_from = t_bar . start + t_bar . thickness;
	t_track = t_bar . length - 2 * t_bar . thickness;

	MCThemeThumbPlace t_thumb;
	if (p_proportional)
		t_thumb = MCThemePlaceThumb(t_from, t_track + 1, p_values, p_values . thumbsize, p_shortest_thumb);
	else
		t_thumb = MCThemePlaceFixedThumb(t_from, t_track - kMCThemeFixedThumbLength, p_values);
	return t_bar . Between(t_thumb . start, t_thumb . start + t_thumb . length);
}

MCRectangle MCThemeLookScaleGetThumb(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, uint2 p_thumb_length, uint2 p_thumb_thickness)
{
	Bar t_bar(p_rect, p_vertical);

	int32_t t_thumb;
	t_thumb = t_bar . start;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range != 0.0)
		t_thumb += (int32_t)((t_bar . length - p_thumb_length) * (p_values . thumbpos - p_values . startvalue) / t_range);
	return t_bar . Between(t_thumb, t_thumb + p_thumb_length, t_bar . side, p_thumb_thickness);
}

////////////////////////////////////////////////////////////////////////////////

MCRectangle MCThemeProgressBarGetDone(const MCRectangle& p_rect, bool p_vertical, const MCWidgetScrollBarInfo& p_values, int32_t p_border)
{
	Bar t_bar(p_rect, p_vertical);

	int32_t t_done;
	t_done = (int32_t)(p_values . thumbpos / (p_values . endvalue - p_values . startvalue) * t_bar . length);

	int32_t t_shown;
	t_shown = MCMax(t_done - p_border, 0);
	if (p_vertical)
	{
		int32_t t_top;
		t_top = t_bar . start + t_bar . length - t_done;
		return t_bar . Between(t_top, t_top + t_shown);
	}
	return t_bar . Between(t_bar . start, t_bar . start + t_shown);
}

////////////////////////////////////////////////////////////////////////////////
