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

// Where the parts of scrollbars, sliders and progress bars are (theme-geometry.h)

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"
#include "theme-geometry.h"

#include <string>

namespace {

// "left,top,width,height" (a width that is less than none reads so)
std::string Text(const MCRectangle& p_rect)
{
	return std::to_string(p_rect . x) + "," + std::to_string(p_rect . y) + "," + std::to_string((int2)p_rect . width) + "," + std::to_string((int2)p_rect . height);
}

MCRectangle Turned(const MCRectangle& p_rect)
{
	return MCU_make_rect(p_rect . y, p_rect . x, p_rect . height, p_rect . width);
}

MCWidgetScrollBarInfo Values(double p_start, double p_end, double p_thumb_size, double p_at)
{
	MCWidgetScrollBarInfo t_values = {};
	t_values . startvalue = p_start;
	t_values . endvalue = p_end;
	t_values . thumbsize = p_thumb_size;
	t_values . thumbpos = p_at;
	return t_values;
}

// All five: the arrow to the start, the track before the thumb, the thumb, the track after
// it, and the other arrow
std::string Text(const MCThemeScrollbarParts& p_parts)
{
	return Text(p_parts . less) + " " + Text(p_parts . before) + " " + Text(p_parts . thumb) + " " + Text(p_parts . after) + " " + Text(p_parts . more);
}

MCThemeScrollbarParts Turned(const MCThemeScrollbarParts& p_parts)
{
	MCThemeScrollbarParts t_parts;
	t_parts . less = Turned(p_parts . less);
	t_parts . more = Turned(p_parts . more);
	t_parts . thumb = Turned(p_parts . thumb);
	t_parts . before = Turned(p_parts . before);
	t_parts . after = Turned(p_parts . after);
	return t_parts;
}

// What GTK's own theme says of scrollbars, and of sliders
const MCThemeGtkScrollbarMetrics kGtkScrollbar = { 14, 2, 14 };
const MCThemeGtkScrollbarMetrics kGtkSlider = { 14, 1, 14 };

const MCRectangle kLying = { 10, 20, 200, 18 };

} // anonymous namespace

////////////////////////////////////////////////////////////////////////////////

TEST(theme_geometry, gtk_scrollbar)
{
	EXPECT_EQ("12,22,14,14 26,20,0,18 26,22,42,14 68,20,126,18 194,22,14,14",
		Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 25, 0), true)));
	EXPECT_EQ("12,22,14,14 26,20,50,18 76,22,42,14 118,20,76,18 194,22,14,14",
		Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 25, 30), true)));
	EXPECT_EQ("12,22,14,14 26,20,126,18 152,22,42,14 194,20,0,18 194,22,14,14",
		Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 25, 75), true)));

	// From high to low is the same way round
	EXPECT_EQ("12,22,14,14 26,20,50,18 76,22,42,14 118,20,76,18 194,22,14,14",
		Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(100, 0, 25, 70), true)));
}

TEST(theme_geometry, gtk_thumb_is_as_long_as_the_bar_is_thick)
// From high to low it went as much too far as it is longer than what it stands for
{
	EXPECT_EQ("26,22,18,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 1, 0), true) . thumb));
	EXPECT_EQ("175,22,18,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 1, 99), true) . thumb));
	EXPECT_EQ("26,22,18,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(100, 0, 1, 100), true) . thumb));
	EXPECT_EQ("175,22,18,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(100, 0, 1, 1), true) . thumb));
}

TEST(theme_geometry, gtk_thumb_that_has_nowhere_to_go)
{
	EXPECT_EQ("26,22,167,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 25, 25, 0), true) . thumb));
	EXPECT_EQ("26,22,167,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(7, 7, 25, 7), true) . thumb));
}

TEST(theme_geometry, gtk_scrollbar_without_a_thumb)
// One that is no more than three times as long as thick is all track, and so is one that
// shows nothing
{
	const MCRectangle t_short = { 0, 0, 54, 18 };
	EXPECT_EQ("2,2,14,14 0,0,54,14 0,0,0,0 0,0,54,14 38,2,14,14",
		Text(MCThemeGtkScrollbarGetParts(t_short, false, kGtkScrollbar, Values(0, 100, 25, 0), true)));

	const MCRectangle t_longer = { 0, 0, 55, 18 };
	EXPECT_EQ("16,2,18,14", Text(MCThemeGtkScrollbarGetParts(t_longer, false, kGtkScrollbar, Values(0, 100, 25, 0), true) . thumb));

	EXPECT_EQ("12,22,14,14 10,20,200,14 0,0,0,0 10,20,200,14 194,22,14,14",
		Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 0, 0), true)));
}

TEST(theme_geometry, gtk_theme_with_a_thumb_of_no_thickness)
// What is around it is what there is
{
	const MCThemeGtkScrollbarMetrics t_metrics = { 0, 2, 14 };
	EXPECT_EQ("26,22,42,4", Text(MCThemeGtkScrollbarGetParts(kLying, false, t_metrics, Values(0, 100, 25, 0), true) . thumb));
}

TEST(theme_geometry, gtk_track)
// It is as long as the bar, and as thick as the theme says
{
	const MCRectangle t_thick = { 10, 20, 200, 40 };
	EXPECT_EQ("10,20,200,18", Text(MCThemeGtkScrollbarGetTrack(t_thick, false, MCThemeGtkScrollbarGetParts(t_thick, false, kGtkScrollbar, Values(0, 100, 25, 30), true), 2)));
	EXPECT_EQ("20,10,18,200", Text(MCThemeGtkScrollbarGetTrack(Turned(t_thick), true, MCThemeGtkScrollbarGetParts(Turned(t_thick), true, kGtkScrollbar, Values(0, 100, 25, 30), true), 2)));

	// That of a short one is counted twice
	const MCRectangle t_short = { 0, 0, 54, 18 };
	EXPECT_EQ("0,0,140,14", Text(MCThemeGtkScrollbarGetTrack(t_short, false, MCThemeGtkScrollbarGetParts(t_short, false, kGtkScrollbar, Values(0, 100, 25, 0), true), 2)));
}

TEST(theme_geometry, gtk_slider)
// It has no arrows, and a thumb that is as long as the slider is thick
{
	const MCRectangle t_rect = { 0, 0, 104, 16 };
	EXPECT_EQ("1,1,0,14 1,0,0,16 1,1,16,14 17,0,86,16 103,1,0,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(0, 100, 0, 0))));
	EXPECT_EQ("44,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(0, 100, 0, 50)) . thumb));
	EXPECT_EQ("87,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(0, 100, 0, 100)) . thumb));

	// From high to low it went past the end
	EXPECT_EQ("1,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(100, 0, 0, 100)) . thumb));
	EXPECT_EQ("44,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(100, 0, 0, 50)) . thumb));
	EXPECT_EQ("87,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(100, 0, 0, 0)) . thumb));

	// That of one that stands went as far down as if it stood for one value: here past the
	// end, by a tenth of the slider
	EXPECT_EQ("1,87,14,16", Text(MCThemeGtkSliderGetParts(Turned(t_rect), true, kGtkSlider, Values(0, 10, 0, 10)) . thumb));
	EXPECT_EQ("1,1,14,16", Text(MCThemeGtkSliderGetParts(Turned(t_rect), true, kGtkSlider, Values(0, 100, 0, 0)) . thumb));
	EXPECT_EQ("1,44,14,16", Text(MCThemeGtkSliderGetParts(Turned(t_rect), true, kGtkSlider, Values(0, 100, 0, 50)) . thumb));
	EXPECT_EQ("1,87,14,16", Text(MCThemeGtkSliderGetParts(Turned(t_rect), true, kGtkSlider, Values(0, 100, 0, 100)) . thumb));

	// That of one from 0 to 1, or with one value only, was as long as the slider
	EXPECT_EQ("1,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(0, 1, 0, 0)) . thumb));
	EXPECT_EQ("44,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(0, 1, 0, 0.5)) . thumb));
	EXPECT_EQ("87,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(0, 1, 0, 1)) . thumb));
	EXPECT_EQ("1,1,16,14", Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, Values(7, 7, 0, 7)) . thumb));
}

TEST(theme_geometry, gtk_thumbs_that_are_all_as_long)
// They go from one arrow to the other. That of one that stood went up instead of down, and
// where the bar was thinner than the arrow is long, the track before it was what the mouse met
{
	EXPECT_EQ("26,22,17,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 25, 0), false) . thumb));
	EXPECT_EQ("177,22,17,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(0, 100, 25, 75), false) . thumb));
	EXPECT_EQ("177,22,17,14", Text(MCThemeGtkScrollbarGetParts(kLying, false, kGtkScrollbar, Values(100, 0, 25, 25), false) . thumb));
	EXPECT_EQ("22,26,14,17", Text(MCThemeGtkScrollbarGetParts(Turned(kLying), true, kGtkScrollbar, Values(0, 100, 25, 0), false) . thumb));
	EXPECT_EQ("22,177,14,17", Text(MCThemeGtkScrollbarGetParts(Turned(kLying), true, kGtkScrollbar, Values(0, 100, 25, 75), false) . thumb));

	const MCRectangle t_thin = { 10, 20, 200, 12 };
	MCThemeScrollbarParts t_parts;
	t_parts = MCThemeGtkScrollbarGetParts(t_thin, false, kGtkScrollbar, Values(0, 100, 25, 0), false);
	EXPECT_EQ("26,20,0,18", Text(t_parts . before));
	EXPECT_EQ(WTHEME_PART_THUMB, MCThemeScrollbarPartAt(t_parts, 26, 26));
	EXPECT_EQ(WTHEME_PART_THUMB, MCThemeScrollbarPartAt(t_parts, 42, 26));
	EXPECT_EQ(WTHEME_PART_TRACK_INC, MCThemeScrollbarPartAt(t_parts, 43, 26));

	// One for which there is no place stays where it is
	const MCRectangle t_small = { 0, 0, 40, 12 };
	EXPECT_EQ("16,2,17,14", Text(MCThemeGtkScrollbarGetParts(t_small, false, kGtkScrollbar, Values(0, 100, 25, 75), false) . thumb));
}

////////////////////////////////////////////////////////////////////////////////

TEST(theme_geometry, windows_scrollbar)
{
	const MCRectangle t_rect = { 10, 20, 200, 17 };
	EXPECT_EQ("10,20,17,17 27,20,0,17 27,20,42,17 69,20,124,17 193,20,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 0), 8, false, true)));
	EXPECT_EQ("10,20,17,17 27,20,49,17 76,20,42,17 118,20,75,17 193,20,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 30), 8, false, true)));
	EXPECT_EQ("10,20,17,17 27,20,124,17 151,20,42,17 193,20,0,17 193,20,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 75), 8, false, true)));

	// From high to low it was as short as it can be
	EXPECT_EQ("10,20,17,17 27,20,49,17 76,20,42,17 118,20,75,17 193,20,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(100, 0, 25, 70), 8, false, true)));
	EXPECT_EQ("10,20,17,17 27,20,124,17 151,20,42,17 193,20,0,17 193,20,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(100, 0, 25, 25), 8, false, true)));
}

TEST(theme_geometry, windows_thumb_is_as_long_as_the_theme_says_at_least)
{
	const MCRectangle t_rect = { 10, 20, 200, 17 };
	EXPECT_EQ("27,20,8,17", Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 1, 0), 8, false, true) . thumb));
	EXPECT_EQ("185,20,8,17", Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 1, 99), 8, false, true) . thumb));

	// All of them have that length where they are not to show how much there is
	EXPECT_EQ("27,20,8,17", Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 0), 8, false, false) . thumb));
	EXPECT_EQ("185,20,8,17", Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 75), 8, false, false) . thumb));
	EXPECT_EQ("185,20,8,17", Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(100, 0, 25, 25), 8, false, false) . thumb));
}

TEST(theme_geometry, windows_scrollbar_without_a_thumb)
{
	// One that is off, or has only one value
	const MCRectangle t_rect = { 10, 20, 200, 17 };
	const char t_all_track[] = "10,20,17,17 27,20,166,17 193,20,0,17 193,20,0,17 193,20,17,17";
	EXPECT_EQ(t_all_track, Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 30), 8, true, true)));
	EXPECT_EQ(t_all_track, Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(7, 7, 25, 7), 8, false, true)));

	// One in which it does not fit
	const MCRectangle t_small = { 0, 0, 40, 17 };
	EXPECT_EQ("0,0,17,17 17,0,6,17 23,0,0,17 23,0,0,17 23,0,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_small, false, Values(0, 100, 25, 30), 8, false, true)));
}

TEST(theme_geometry, windows_short_scrollbar)
// It is two arrows, and nothing else
{
	const MCRectangle t_rect = { 0, 0, 34, 17 }, t_odd = { 0, 0, 33, 17 }, t_longer = { 0, 0, 35, 17 };
	EXPECT_TRUE(MCThemeWindowsScrollbarIsShort(t_rect, false));
	EXPECT_TRUE(MCThemeWindowsScrollbarIsShort(Turned(t_rect), true));
	EXPECT_FALSE(MCThemeWindowsScrollbarIsShort(t_longer, false));
	EXPECT_FALSE(MCThemeWindowsScrollbarIsShort(Turned(t_longer), true));

	EXPECT_EQ("0,0,17,17 0,0,0,0 0,0,0,0 0,0,0,0 17,0,17,17",
		Text(MCThemeWindowsScrollbarGetParts(t_rect, false, Values(0, 100, 25, 30), 8, false, true)));
	EXPECT_EQ("0,0,16,17 0,0,0,0 0,0,0,0 0,0,0,0 16,0,16,17",
		Text(MCThemeWindowsScrollbarGetParts(t_odd, false, Values(0, 100, 25, 30), 8, false, true)));
}

TEST(theme_geometry, windows_slider)
// Its thumb is as large as the theme says
{
	const MCRectangle t_rect = { 0, 0, 200, 30 };
	EXPECT_EQ("0,0,0,0 0,0,94,30 94,0,11,21 105,0,95,30 0,0,0,0", Text(MCThemeWindowsSliderGetParts(t_rect, false, Values(0, 100, 0, 50), 11, 21)));
	EXPECT_EQ("189,0,11,21", Text(MCThemeWindowsSliderGetParts(t_rect, false, Values(0, 100, 0, 100), 11, 21) . thumb));
	EXPECT_EQ("0,189,21,11", Text(MCThemeWindowsSliderGetParts(Turned(t_rect), true, Values(0, 100, 0, 100), 21, 11) . thumb));

	// One that has only one value has none
	EXPECT_EQ("0,0,0,0 0,0,200,30 0,0,0,0 200,0,0,30 0,0,0,0", Text(MCThemeWindowsSliderGetParts(t_rect, false, Values(7, 7, 0, 7), 11, 21)));
}

////////////////////////////////////////////////////////////////////////////////

// How far it has gone, how far it can go and how long its thumb is
std::string Text(const MCThemeMacTrack& p_track)
{
	return std::to_string(p_track . value) + " of " + std::to_string(p_track . length) + ", " + std::to_string(p_track . thumb);
}

TEST(theme_geometry, what_a_mac_is_told_of_a_scrollbar)
{
	for (const MCRectangle& t_rect : { kLying, Turned(kLying) })
	{
		EXPECT_EQ("0 of 150, 50", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(0, 100, 25, 0))));
		EXPECT_EQ("100 of 150, 50", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(0, 100, 25, 50))));
		EXPECT_EQ("150 of 150, 50", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(0, 100, 25, 75))));
		// From high to low its thumb is as long
		EXPECT_EQ("0 of 150, 50", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(100, 0, 25, 100))));
		EXPECT_EQ("100 of 150, 50", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(100, 0, 25, 50))));
		// There is nothing to scroll, or it goes from a number to the same
		EXPECT_EQ("0 of 0, 0", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(0, 100, 100, 0))));
		EXPECT_EQ("0 of 0, 0", Text(MCThemeMacScrollbarGetTrack(t_rect, Values(7, 7, 1, 7))));
	}
}

TEST(theme_geometry, what_a_mac_is_told_of_a_slider)
{
	for (const MCRectangle& t_rect : { kLying, Turned(kLying) })
	{
		EXPECT_EQ("50 of 200, 0", Text(MCThemeMacSliderGetTrack(t_rect, Values(0, 100, 25, 25))));
		EXPECT_EQ("100 of 200, 0", Text(MCThemeMacSliderGetTrack(t_rect, Values(-1, 1, 0, 0))));
		EXPECT_EQ("50 of 200, 0", Text(MCThemeMacSliderGetTrack(t_rect, Values(100, 0, 25, 75))));
		EXPECT_EQ("0 of 0, 0", Text(MCThemeMacSliderGetTrack(t_rect, Values(7, 7, 1, 7))));
	}
}

TEST(theme_geometry, mac_short_scrollbar)
{
	EXPECT_TRUE(MCThemeMacScrollbarIsShort(MCU_make_rect(0, 0, 15, 16)));
	EXPECT_TRUE(MCThemeMacScrollbarIsShort(MCU_make_rect(0, 0, 15, 44)));
	EXPECT_TRUE(MCThemeMacScrollbarIsShort(MCU_make_rect(0, 0, 0, 10)));
	EXPECT_FALSE(MCThemeMacScrollbarIsShort(MCU_make_rect(0, 0, 15, 45)));
	EXPECT_FALSE(MCThemeMacScrollbarIsShort(MCU_make_rect(0, 0, 15, 15)));
	// (One that lies is never one)
	EXPECT_FALSE(MCThemeMacScrollbarIsShort(MCU_make_rect(0, 0, 30, 15)));
}

TEST(theme_geometry, scrollbar_that_the_engine_draws)
{
	const MCRectangle t_rect = { 2, 2, 196, 16 };
	EXPECT_EQ("18,2,41,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 25, 0), 8, true)));
	EXPECT_EQ("67,2,41,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 25, 30), 8, true)));
	EXPECT_EQ("141,2,41,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 25, 75), 8, true)));

	// It is no shorter than that, or fills all of the track
	EXPECT_EQ("18,2,8,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 1, 0), 8, true)));
	EXPECT_EQ("174,2,8,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 1, 99), 8, true)));
	EXPECT_EQ("174,2,8,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(100, 0, 1, 1), 8, true)));
	EXPECT_EQ("18,2,164,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 25, 25, 0), 8, true)));

	// All are as long
	EXPECT_EQ("18,2,17,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 25, 0), 8, false)));
	EXPECT_EQ("165,2,17,16", Text(MCThemeLookScrollbarGetThumb(t_rect, false, Values(0, 100, 25, 75), 8, false)));

	// (Where there is no place for it, it stays at the start)
	const MCRectangle t_small = { 0, 0, 22, 5 };
	EXPECT_EQ("5,0,17,5", Text(MCThemeLookScrollbarGetThumb(t_small, false, Values(0, 100, 25, 75), 8, false)));
}

TEST(theme_geometry, scale_that_the_engine_draws)
{
	const MCRectangle t_rect = { 0, 0, 200, 20 };
	EXPECT_EQ("0,0,30,12", Text(MCThemeLookScaleGetThumb(t_rect, false, Values(0, 100, 0, 0), 30, 12)));
	EXPECT_EQ("85,0,30,12", Text(MCThemeLookScaleGetThumb(t_rect, false, Values(0, 100, 0, 50), 30, 12)));
	EXPECT_EQ("170,0,30,12", Text(MCThemeLookScaleGetThumb(t_rect, false, Values(0, 100, 0, 100), 30, 12)));
	EXPECT_EQ("170,0,30,12", Text(MCThemeLookScaleGetThumb(t_rect, false, Values(100, 0, 0, 0), 30, 12)));

	// One that has only one value is at its start
	EXPECT_EQ("0,0,30,12", Text(MCThemeLookScaleGetThumb(t_rect, false, Values(7, 7, 0, 7), 30, 12)));
}

////////////////////////////////////////////////////////////////////////////////

TEST(theme_geometry, progress_bar)
{
	const MCRectangle t_rect = { 3, 4, 200, 20 };
	EXPECT_EQ("3,4,0,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 100, 0, 0), 0)));
	EXPECT_EQ("3,4,50,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 100, 0, 25), 0)));
	EXPECT_EQ("3,4,200,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 100, 0, 100), 0)));

	// One that stands is filled from the bottom
	EXPECT_EQ("4,203,20,0", Text(MCThemeProgressBarGetDone(Turned(t_rect), true, Values(0, 100, 0, 0), 0)));
	EXPECT_EQ("4,153,20,50", Text(MCThemeProgressBarGetDone(Turned(t_rect), true, Values(0, 100, 0, 25), 0)));
	EXPECT_EQ("4,3,20,200", Text(MCThemeProgressBarGetDone(Turned(t_rect), true, Values(0, 100, 0, 100), 0)));

	// The border is left out at the end, and there is never less than nothing
	EXPECT_EQ("3,4,46,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 100, 0, 25), 4)));
	EXPECT_EQ("3,4,0,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 100, 0, 1), 4)));
	EXPECT_EQ("4,153,20,46", Text(MCThemeProgressBarGetDone(Turned(t_rect), true, Values(0, 100, 0, 25), 4)));

	// One that does not start at 0 was half done at its start
	EXPECT_EQ("3,4,0,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(100, 300, 0, 100), 0)));
	EXPECT_EQ("3,4,50,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(100, 300, 0, 150), 0)));
	EXPECT_EQ("3,4,200,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(100, 300, 0, 300), 0)));
	EXPECT_EQ("3,4,50,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(-50, 50, 0, -25), 0)));
	EXPECT_EQ("4,153,20,50", Text(MCThemeProgressBarGetDone(Turned(t_rect), true, Values(100, 300, 0, 150), 0)));

	// From high to low nothing was ever done
	EXPECT_EQ("3,4,50,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(100, 0, 0, 75), 0)));

	// There is never more than everything (the end can come nearer after the value was set),
	// and nothing to do from one value to the same one
	EXPECT_EQ("3,4,200,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 50, 0, 75), 0)));
	EXPECT_EQ("3,4,0,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(50, 100, 0, 25), 0)));
	EXPECT_EQ("3,4,0,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(7, 7, 0, 7), 0)));
	EXPECT_EQ("3,4,0,20", Text(MCThemeProgressBarGetDone(t_rect, false, Values(0, 0, 0, 0), 0)));
}

////////////////////////////////////////////////////////////////////////////////

TEST(theme_geometry, one_that_stands_is_as_one_that_lies)
{
	const MCRectangle t_rects[] = { { 0, 0, 200, 17 }, { -30, 12, 301, 16 }, { 5, 5, 60, 19 }, { 1, 2, 33, 17 }, { 0, 0, 90, 5 } };
	const double t_sizes[] = { 0, 1, 25, 60, 100 };
	for (const MCRectangle& t_rect : t_rects)
		for (double t_size : t_sizes)
			for (double t_at = 0; t_at <= 100; t_at += 12.5)
				for (bool t_proportional : { true, false })
				{
					MCWidgetScrollBarInfo t_values;
					t_values = Values(0, 100, t_size, t_at);
					SCOPED_TRACE(Text(t_rect) + " size " + std::to_string(t_size) + " at " + std::to_string(t_at));

					EXPECT_EQ(Text(MCThemeWindowsScrollbarGetParts(t_rect, false, t_values, 8, false, t_proportional)),
						Text(Turned(MCThemeWindowsScrollbarGetParts(Turned(t_rect), true, t_values, 8, false, t_proportional))));
					EXPECT_EQ(Text(MCThemeWindowsSliderGetParts(t_rect, false, t_values, 11, 21)),
						Text(Turned(MCThemeWindowsSliderGetParts(Turned(t_rect), true, t_values, 21, 11))));
					EXPECT_EQ(Text(MCThemeLookScrollbarGetThumb(t_rect, false, t_values, 8, t_proportional)),
						Text(Turned(MCThemeLookScrollbarGetThumb(Turned(t_rect), true, t_values, 8, t_proportional))));
					EXPECT_EQ(Text(MCThemeLookScaleGetThumb(t_rect, false, t_values, 11, 21)),
						Text(Turned(MCThemeLookScaleGetThumb(Turned(t_rect), true, t_values, 11, 21))));

					EXPECT_EQ(Text(MCThemeGtkSliderGetParts(t_rect, false, kGtkSlider, t_values)),
						Text(Turned(MCThemeGtkSliderGetParts(Turned(t_rect), true, kGtkSlider, t_values))));
					EXPECT_EQ(Text(MCThemeGtkScrollbarGetParts(t_rect, false, kGtkScrollbar, t_values, t_proportional)),
						Text(Turned(MCThemeGtkScrollbarGetParts(Turned(t_rect), true, kGtkScrollbar, t_values, t_proportional))));
				}
}

////////////////////////////////////////////////////////////////////////////////

TEST(theme_geometry, what_is_at_a_place)
{
	MCThemeScrollbarParts t_parts;
	t_parts = MCThemeWindowsScrollbarGetParts(MCU_make_rect(10, 20, 200, 17), false, Values(0, 100, 25, 30), 8, false, true);

	// Each part begins where the one before it ends
	EXPECT_EQ(WTHEME_PART_UNDEFINED, MCThemeScrollbarPartAt(t_parts, 9, 28));
	EXPECT_EQ(WTHEME_PART_ARROW_DEC, MCThemeScrollbarPartAt(t_parts, 10, 28));
	EXPECT_EQ(WTHEME_PART_ARROW_DEC, MCThemeScrollbarPartAt(t_parts, 26, 28));
	EXPECT_EQ(WTHEME_PART_TRACK_DEC, MCThemeScrollbarPartAt(t_parts, 27, 28));
	EXPECT_EQ(WTHEME_PART_TRACK_DEC, MCThemeScrollbarPartAt(t_parts, 75, 28));
	EXPECT_EQ(WTHEME_PART_THUMB, MCThemeScrollbarPartAt(t_parts, 76, 28));
	EXPECT_EQ(WTHEME_PART_THUMB, MCThemeScrollbarPartAt(t_parts, 117, 28));
	EXPECT_EQ(WTHEME_PART_TRACK_INC, MCThemeScrollbarPartAt(t_parts, 118, 28));
	EXPECT_EQ(WTHEME_PART_TRACK_INC, MCThemeScrollbarPartAt(t_parts, 192, 28));
	EXPECT_EQ(WTHEME_PART_ARROW_INC, MCThemeScrollbarPartAt(t_parts, 193, 28));
	EXPECT_EQ(WTHEME_PART_ARROW_INC, MCThemeScrollbarPartAt(t_parts, 209, 28));
	EXPECT_EQ(WTHEME_PART_UNDEFINED, MCThemeScrollbarPartAt(t_parts, 210, 28));
	EXPECT_EQ(WTHEME_PART_UNDEFINED, MCThemeScrollbarPartAt(t_parts, 80, 19));
	EXPECT_EQ(WTHEME_PART_UNDEFINED, MCThemeScrollbarPartAt(t_parts, 80, 37));

	// A thumb that is over the track before it is what is there
	t_parts . before = MCU_make_rect(27, 20, 60, 17);
	EXPECT_EQ(WTHEME_PART_THUMB, MCThemeScrollbarPartAt(t_parts, 80, 28));
}

TEST(theme_geometry, where_a_part_is)
{
	MCThemeScrollbarParts t_parts;
	t_parts = MCThemeWindowsScrollbarGetParts(MCU_make_rect(10, 20, 200, 17), false, Values(0, 100, 25, 30), 8, false, true);
	EXPECT_EQ("10,20,17,17", Text(MCThemeScrollbarPartGetRect(t_parts, WTHEME_PART_ARROW_DEC)));
	EXPECT_EQ("193,20,17,17", Text(MCThemeScrollbarPartGetRect(t_parts, WTHEME_PART_ARROW_INC)));
	EXPECT_EQ("27,20,49,17", Text(MCThemeScrollbarPartGetRect(t_parts, WTHEME_PART_TRACK_DEC)));
	EXPECT_EQ("118,20,75,17", Text(MCThemeScrollbarPartGetRect(t_parts, WTHEME_PART_TRACK_INC)));
	EXPECT_EQ("76,20,42,17", Text(MCThemeScrollbarPartGetRect(t_parts, WTHEME_PART_THUMB)));
	EXPECT_EQ("0,0,0,0", Text(MCThemeScrollbarPartGetRect(t_parts, WTHEME_PART_COMBOBUTTON)));
}
