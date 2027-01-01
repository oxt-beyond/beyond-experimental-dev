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
	Bar(const OXTRectangle& p_rect, bool p_vertical)
		: vertical(p_vertical),
		  start(p_vertical ? p_rect . y : p_rect . x),
		  length(p_vertical ? p_rect . height : p_rect . width),
		  side(p_vertical ? p_rect . x : p_rect . y),
		  thickness(p_vertical ? p_rect . width : p_rect . height)
	{
	}

	// What is between two places along it, and so far across
	OXTRectangle Between(int64_t p_from, int64_t p_to, int32_t p_side, int32_t p_thickness) const
	{
		if (vertical)
			return OXTU_make_rect(p_side, (int2)p_from, p_thickness, (uint2)(p_to - p_from));
		return OXTU_make_rect((int2)p_from, p_side, (uint2)(p_to - p_from), p_thickness);
	}

	// As thick as the bar is
	OXTRectangle Between(int64_t p_from, int64_t p_to) const
	{
		return Between(p_from, p_to, side, thickness);
	}

	bool vertical;
	int32_t start;
	int32_t length;
	int32_t side;
	int32_t thickness;
};

// So far from a place. (A script can give a scrollbar numbers that put its thumb billions of
// pixels away, or nowhere. As much of such a place is kept as there are bits for.)
inline int32_t Moved(int32_t p_place, int32_t p_way)
{
	return (int32_t)((uint32_t)p_place + (uint32_t)p_way);
}

inline int32_t MovedBack(int32_t p_place, int32_t p_way)
{
	return (int32_t)((uint32_t)p_place - (uint32_t)p_way);
}

} // anonymous namespace

////////////////////////////////////////////////////////////////////////////////

Widget_Part OXTThemeScrollbarPartAt(const OXTThemeScrollbarParts& p_parts, int2 p_x, int2 p_y)
{
	if (OXTU_point_in_rect(p_parts . less, p_x, p_y))
		return WTHEME_PART_ARROW_DEC;
	if (OXTU_point_in_rect(p_parts . more, p_x, p_y))
		return WTHEME_PART_ARROW_INC;
	if (OXTU_point_in_rect(p_parts . after, p_x, p_y))
		return WTHEME_PART_TRACK_INC;
	if (OXTU_point_in_rect(p_parts . thumb, p_x, p_y))
		return WTHEME_PART_THUMB;
	if (OXTU_point_in_rect(p_parts . before, p_x, p_y))
		return WTHEME_PART_TRACK_DEC;
	return WTHEME_PART_UNDEFINED;
}

OXTRectangle OXTThemeScrollbarPartGetRect(const OXTThemeScrollbarParts& p_parts, Widget_Part p_part)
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
		return kOXTEmptyRectangle;
	}
}

////////////////////////////////////////////////////////////////////////////////

// A stretch along a bar: that of a track, or of a thumb
struct OXTThemeStretch
{
	int32_t start;
	int32_t length;
};

// A thumb that is as long on its track as what it stands for is in the range, but no
// shorter than this
static OXTThemeStretch OXTThemePlaceThumb(const OXTThemeStretch& p_track, const OXTWidgetScrollBarInfo& p_values, int32_t p_shortest)
{
	OXTThemeStretch t_thumb;
	t_thumb . start = p_track . start;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range == 0.0 || fabs(t_range) == p_values . thumbsize)
	{
		// (There is nowhere to go)
		t_thumb . length = p_track . length - 1;
		return t_thumb;
	}

	t_thumb . start = Moved(t_thumb . start, OXTRealToInteger<int32_t>(p_track . length * (p_values . thumbpos - p_values . startvalue) / t_range));
	t_range = fabs(t_range);
	t_thumb . length = (uint2)OXTRealToInteger<int32_t>(p_values . thumbsize * p_track . length / t_range);
	if (t_thumb . length < p_shortest)
	{
		// It is longer than it should be, so it goes less far
		double t_gone;
		if (p_values . endvalue > p_values . startvalue)
			t_gone = p_values . thumbpos + p_values . thumbsize - p_values . startvalue;
		else
			t_gone = p_values . startvalue + p_values . thumbsize - p_values . thumbpos;
		t_thumb . start = MovedBack(t_thumb . start, OXTRealToInteger<int32_t>((p_shortest - t_thumb . length) * t_gone / t_range));
		t_thumb . start = OXTMax(t_thumb . start, p_track . start);
		t_thumb . length = p_shortest;
	}
	return t_thumb;
}

// One that is always as long. (Where there is no place for it, it stays at the start)
static OXTThemeStretch OXTThemePlaceFixedThumb(const OXTThemeStretch& p_track, const OXTWidgetScrollBarInfo& p_values)
{
	OXTThemeStretch t_thumb;
	t_thumb . start = p_track . start;
	t_thumb . length = kOXTThemeFixedThumbLength;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	t_range -= t_range < 0 ? -p_values . thumbsize : p_values . thumbsize;
	if (t_range != 0.0 && p_track . length > kOXTThemeFixedThumbLength)
		t_thumb . start = Moved(t_thumb . start, OXTRealToInteger<int32_t>((p_track . length - kOXTThemeFixedThumbLength) * (p_values . thumbpos - p_values . startvalue) / t_range));
	return t_thumb;
}

////////////////////////////////////////////////////////////////////////////////

// The track of a theme of GTK is between two arrows that are so long
static OXTThemeStretch OXTThemeGtkGetTrack(const Bar& p_bar, const OXTThemeGtkScrollbarMetrics& p_metrics, int32_t p_arrow)
{
	OXTThemeStretch t_track;
	t_track . start = p_bar . start + p_metrics . border + p_arrow;
	t_track . length = p_bar . length - 2 * (p_metrics . border + p_arrow);
	return t_track;
}

static OXTThemeScrollbarParts OXTThemeGtkGetParts(const Bar& p_bar, const OXTThemeGtkScrollbarMetrics& p_metrics, const OXTThemeStretch& p_track, const OXTThemeStretch *p_thumb)
{
	int32_t t_thickness;
	t_thickness = p_metrics . thickness;
	if (t_thickness < 1)
		t_thickness += 2 * p_metrics . border;

	int32_t t_side, t_track_end;
	t_side = p_bar . side + p_metrics . border;
	t_track_end = p_track . start + p_track . length;

	OXTThemeScrollbarParts t_parts;
	t_parts . less = p_bar . Between(p_bar . start + p_metrics . border, p_track . start, t_side, t_thickness);
	t_parts . more = p_bar . Between(t_track_end, p_bar . start + p_bar . length - p_metrics . border, t_side, t_thickness);
	if (p_thumb == nil)
	{
		t_parts . thumb = kOXTEmptyRectangle;
		t_parts . before = p_bar . Between(p_bar . start, p_bar . start + p_bar . length, p_bar . side, t_thickness);
		t_parts . after = t_parts . before;
		return t_parts;
	}

	// The track is as thick as the arrows and what is around them
	int64_t t_thumb_end;
	int32_t t_track_thickness;
	t_thumb_end = (int64_t)p_thumb -> start + p_thumb -> length;
	t_track_thickness = t_thickness + 2 * p_metrics . border;
	t_parts . thumb = p_bar . Between(p_thumb -> start, t_thumb_end, t_side, t_thickness);
	t_parts . before = p_bar . Between(p_track . start, p_thumb -> start, p_bar . side, t_track_thickness);
	t_parts . after = p_bar . Between(t_thumb_end, t_track_end, p_bar . side, t_track_thickness);
	return t_parts;
}

OXTThemeScrollbarParts OXTThemeGtkScrollbarGetParts(const OXTRectangle& p_rect, bool p_vertical, const OXTThemeGtkScrollbarMetrics& p_metrics, const OXTWidgetScrollBarInfo& p_values, bool p_proportional)
{
	Bar t_bar(p_rect, p_vertical);

	OXTThemeStretch t_track;
	t_track = OXTThemeGtkGetTrack(t_bar, p_metrics, p_metrics . arrow);

	// (A short one is all track)
	if (p_values . thumbsize == 0 || t_bar . length <= t_bar . thickness * 3)
		return OXTThemeGtkGetParts(t_bar, p_metrics, t_track, nil);

	OXTThemeStretch t_thumb;
	if (p_proportional)
		t_thumb = OXTThemePlaceThumb(t_track, p_values, t_bar . thickness);
	else
		t_thumb = OXTThemePlaceFixedThumb(t_track, p_values);
	return OXTThemeGtkGetParts(t_bar, p_metrics, t_track, &t_thumb);
}

OXTThemeScrollbarParts OXTThemeGtkSliderGetParts(const OXTRectangle& p_rect, bool p_vertical, const OXTThemeGtkScrollbarMetrics& p_metrics, const OXTWidgetScrollBarInfo& p_values)
{
	Bar t_bar(p_rect, p_vertical);

	OXTThemeStretch t_track;
	t_track = OXTThemeGtkGetTrack(t_bar, p_metrics, 0);

	// Its thumb stands for no part of the range. It is as long as the slider is thick, and
	// that of a slider that has only one value stays at the start
	OXTWidgetScrollBarInfo t_values;
	t_values = p_values;
	t_values . thumbsize = 0;

	OXTThemeStretch t_thumb;
	if (t_values . endvalue != t_values . startvalue)
		t_thumb = OXTThemePlaceThumb(t_track, t_values, t_bar . thickness);
	else
	{
		t_thumb . start = t_track . start;
		t_thumb . length = t_bar . thickness;
	}
	return OXTThemeGtkGetParts(t_bar, p_metrics, t_track, &t_thumb);
}

OXTRectangle OXTThemeGtkScrollbarGetTrack(const OXTRectangle& p_rect, bool p_vertical, const OXTThemeScrollbarParts& p_parts, int32_t p_border)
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

bool OXTThemeWindowsScrollbarIsShort(const OXTRectangle& p_rect, bool p_vertical)
{
	Bar t_bar(p_rect, p_vertical);
	return t_bar . thickness * 2 >= t_bar . length;
}

OXTThemeScrollbarParts OXTThemeWindowsScrollbarGetParts(const OXTRectangle& p_rect, bool p_vertical, const OXTWidgetScrollBarInfo& p_values, int32_t p_shortest_thumb, bool p_off, bool p_proportional)
{
	Bar t_bar(p_rect, p_vertical);

	OXTThemeScrollbarParts t_parts;
	if (OXTThemeWindowsScrollbarIsShort(p_rect, p_vertical))
	{
		int32_t t_half;
		t_half = t_bar . length / 2;
		t_parts . less = t_bar . Between(t_bar . start, t_bar . start + t_half);
		t_parts . more = t_bar . Between(t_bar . start + t_half, t_bar . start + 2 * t_half);
		t_parts . thumb = kOXTEmptyRectangle;
		t_parts . before = kOXTEmptyRectangle;
		t_parts . after = kOXTEmptyRectangle;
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
		t_thumb_length = OXTRealToInteger<int32_t>(ceil(t_track * p_values . thumbsize / fabs(t_range)));
		if (t_thumb_length < p_shortest_thumb || !p_proportional)
		{
			t_thumb_length = p_shortest_thumb;
			t_offset = OXTRealToInteger<int32_t>(floor((t_track - t_thumb_length) * (p_values . thumbpos - p_values . startvalue) / (t_range - (t_range > 0 ? p_values . thumbsize : -p_values . thumbsize))));
		}
		else
			t_offset = OXTRealToInteger<int32_t>(floor(t_track * (p_values . thumbpos - p_values . startvalue) / t_range));

		// (There is none where it does not fit)
		if (t_thumb_length > t_track)
		{
			t_thumb_length = 0;
			t_offset = t_track;
		}
	}

	int32_t t_thumb;
	t_thumb = Moved(t_from, t_offset);
	t_parts . less = t_bar . Between(t_bar . start, t_from);
	t_parts . before = t_bar . Between(t_from, t_thumb);
	t_parts . thumb = t_bar . Between(t_thumb, (int64_t)t_thumb + t_thumb_length);
	t_parts . after = t_bar . Between((int64_t)t_thumb + t_thumb_length, t_to);
	t_parts . more = t_bar . Between(t_to, t_bar . start + t_bar . length);
	return t_parts;
}

OXTThemeScrollbarParts OXTThemeWindowsSliderGetParts(const OXTRectangle& p_rect, bool p_vertical, const OXTWidgetScrollBarInfo& p_values, uint2 p_thumb_width, uint2 p_thumb_height)
{
	Bar t_bar(p_rect, p_vertical);

	OXTThemeScrollbarParts t_parts;
	t_parts . less = kOXTEmptyRectangle;
	t_parts . more = kOXTEmptyRectangle;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range == 0)
	{
		t_parts . thumb = kOXTEmptyRectangle;
		t_parts . before = p_rect;
		t_parts . after = t_bar . Between(t_bar . start + t_bar . length, t_bar . start + t_bar . length);
		return t_parts;
	}

	int32_t t_thumb_length, t_thumb;
	t_thumb_length = p_vertical ? p_thumb_height : p_thumb_width;
	t_thumb = Moved(t_bar . start, OXTRealToInteger<int32_t>(floor((t_bar . length - t_thumb_length) * (p_values . thumbpos - p_values . startvalue) / t_range)));
	t_parts . before = t_bar . Between(t_bar . start, t_thumb);
	t_parts . thumb = t_bar . Between(t_thumb, (int64_t)t_thumb + t_thumb_length, t_bar . side, p_vertical ? p_thumb_width : p_thumb_height);
	t_parts . after = t_bar . Between((int64_t)t_thumb + t_thumb_length, t_bar . start + t_bar . length);
	return t_parts;
}

////////////////////////////////////////////////////////////////////////////////

// (A Mac's lies where it is wider than high, whatever its style says)
static int32_t OXTThemeMacGetLength(const OXTRectangle& p_rect)
{
	return p_rect . width > p_rect . height ? p_rect . width : p_rect . height;
}

OXTThemeMacTrack OXTThemeMacScrollbarGetTrack(const OXTRectangle& p_rect, const OXTWidgetScrollBarInfo& p_values)
{
	OXTThemeMacTrack t_track = { 0, 0, 0 };

	double t_range, t_way;
	t_range = p_values . endvalue - p_values . startvalue;
	t_way = t_range - (t_range < 0 ? -p_values . thumbsize : p_values . thumbsize);
	if (t_range == 0.0 || t_way == 0.0)
		return t_track;

	// MW-2014-04-10: [[ Bug 12027 ]] Calculate all the values in pixels (rather than relative to INT2_MAX). This
	//   means we know the size of the thumb (viewsize) and thus can work-around the HiDPI rendering glitch.
	int32_t t_length;
	t_length = OXTThemeMacGetLength(p_rect);
	t_track . thumb = OXTRealToInteger<int32_t>(p_values . thumbsize / fabs(t_range) * t_length);
	t_track . length = MovedBack(t_length, t_track . thumb);
	t_track . value = OXTRealToInteger<int32_t>((p_values . thumbpos - p_values . startvalue) * t_track . length / t_way);
	return t_track;
}

OXTThemeMacTrack OXTThemeMacSliderGetTrack(const OXTRectangle& p_rect, const OXTWidgetScrollBarInfo& p_values)
{
	OXTThemeMacTrack t_track = { 0, 0, 0 };

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range == 0.0)
		return t_track;

	t_track . length = OXTThemeMacGetLength(p_rect);
	t_track . value = OXTRealToInteger<int32_t>((p_values . thumbpos - p_values . startvalue) * t_track . length / t_range);
	return t_track;
}

bool OXTThemeMacScrollbarIsShort(const OXTRectangle& p_rect)
{
	return p_rect . height > p_rect . width && (p_rect . width == 0 || p_rect . height / p_rect . width < 3);
}

////////////////////////////////////////////////////////////////////////////////

OXTRectangle OXTThemeLookScrollbarGetThumb(const OXTRectangle& p_rect, bool p_vertical, const OXTWidgetScrollBarInfo& p_values, int32_t p_shortest_thumb, bool p_proportional)
{
	Bar t_bar(p_rect, p_vertical);

	// (The arrows are square)
	OXTThemeStretch t_track;
	t_track . start = t_bar . start + t_bar . thickness;
	t_track . length = t_bar . length - 2 * t_bar . thickness;

	OXTThemeStretch t_thumb;
	if (p_proportional)
	{
		t_track . length += 1;
		t_thumb = OXTThemePlaceThumb(t_track, p_values, p_shortest_thumb);
	}
	else
		t_thumb = OXTThemePlaceFixedThumb(t_track, p_values);
	return t_bar . Between(t_thumb . start, (int64_t)t_thumb . start + t_thumb . length);
}

OXTRectangle OXTThemeLookScaleGetThumb(const OXTRectangle& p_rect, bool p_vertical, const OXTWidgetScrollBarInfo& p_values, uint2 p_thumb_length, uint2 p_thumb_thickness)
{
	Bar t_bar(p_rect, p_vertical);

	int32_t t_thumb;
	t_thumb = t_bar . start;

	double t_range;
	t_range = p_values . endvalue - p_values . startvalue;
	if (t_range != 0.0)
		t_thumb = Moved(t_thumb, OXTRealToInteger<int32_t>((t_bar . length - p_thumb_length) * (p_values . thumbpos - p_values . startvalue) / t_range));
	return t_bar . Between(t_thumb, (int64_t)t_thumb + p_thumb_length, t_bar . side, p_thumb_thickness);
}

////////////////////////////////////////////////////////////////////////////////

OXTRectangle OXTThemeProgressBarGetDone(const OXTRectangle& p_rect, bool p_vertical, const OXTWidgetScrollBarInfo& p_values, int32_t p_border)
{
	Bar t_bar(p_rect, p_vertical);

	// (From one value to the same one there is nothing to do)
	double t_range, t_share;
	t_range = p_values . endvalue - p_values . startvalue;
	t_share = t_range != 0.0 ? (p_values . thumbpos - p_values . startvalue) / t_range : 0.0;

	int32_t t_done;
	t_done = OXTRealToInteger<int32_t>(OXTClamp(t_share, 0.0, 1.0) * t_bar . length);

	int32_t t_shown;
	t_shown = OXTMax(t_done - p_border, 0);
	if (p_vertical)
	{
		int32_t t_top;
		t_top = t_bar . start + t_bar . length - t_done;
		return t_bar . Between(t_top, t_top + t_shown);
	}
	return t_bar . Between(t_bar . start, t_bar . start + t_shown);
}

////////////////////////////////////////////////////////////////////////////////
