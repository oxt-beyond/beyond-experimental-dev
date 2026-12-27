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

// OXT-Beyond: how many points a part of the Windows theme needs
// (theme-pixels.h). Its size in pixels was taken for points, so a slider's
// knob was half as large again at 150 percent, on top of the screen's scale.

#include "gtest/gtest.h"

#include "theme-pixels.h"

// The fewest whole pixels that p_points points hold, wherever they begin.
static int32_t FewestWholePixels(int32_t p_points, int32_t p_dpi)
{
	int32_t t_fewest = INT32_MAX;
	// After 96 points the pixels begin at the same places again
	for (int32_t t_start = 0; t_start < 96; t_start++)
	{
		int32_t t_first = (t_start * p_dpi + 95) / 96;
		int32_t t_end = ((t_start + p_points) * p_dpi) / 96;
		if (t_end - t_first < t_fewest)
			t_fewest = t_end - t_first;
	}
	return t_fewest;
}

TEST(theme_pixels, nothing_changes_at_100_percent)
{
	for (int32_t i = 0; i <= 200; i++)
		EXPECT_EQ(i, MCThemePointsForPixels(i, 96));
}

TEST(theme_pixels, a_sliders_knob_keeps_its_size)
// The knob of Windows 10 and 11, whose picture is 11 by 19 pixels at 100
// percent and 15 by 27 at 150. It was 15 by 27 points there.
{
	EXPECT_EQ(11, MCThemePointsForPixels(11, 96));
	EXPECT_EQ(19, MCThemePointsForPixels(19, 96));
	EXPECT_EQ(11, MCThemePointsForPixels(15, 144));
	EXPECT_EQ(19, MCThemePointsForPixels(27, 144));

	// 200 percent, where a point is two whole pixels
	EXPECT_EQ(11, MCThemePointsForPixels(22, 192));
	EXPECT_EQ(11, MCThemePointsForPixels(21, 192));
	EXPECT_EQ(19, MCThemePointsForPixels(38, 192));
}

TEST(theme_pixels, holds_the_whole_part_and_no_more)
// The scales that Windows offers, and some that people set by hand.
{
	const int32_t t_dpis[] = { 96, 106, 115, 120, 133, 144, 168, 192, 216, 240, 288, 336, 384, 480 };
	for (int32_t t_dpi : t_dpis)
		for (int32_t t_pixels = 1; t_pixels <= 80; t_pixels++)
		{
			int32_t t_points = MCThemePointsForPixels(t_pixels, t_dpi);
			EXPECT_GE(FewestWholePixels(t_points, t_dpi), t_pixels)
				<< t_pixels << " pixels at " << t_dpi << " dpi do not always fit into " << t_points << " points";
			EXPECT_LT(FewestWholePixels(t_points - 1, t_dpi), t_pixels)
				<< t_pixels << " pixels at " << t_dpi << " dpi fit into fewer than " << t_points << " points";
		}
}

TEST(theme_pixels, no_part_grows)
// The scales that Windows offers, from 100 percent up in steps of 25: a part
// takes no more points than it did, when its pixels were taken for points. The
// one exception is a line of one or two pixels at 125 percent, which needs a
// point more to be whole everywhere.
{
	for (int32_t t_dpi = 96; t_dpi <= 480; t_dpi += 24)
		for (int32_t t_pixels = 1; t_pixels <= 80; t_pixels++)
		{
			int32_t t_most = t_pixels;
			if (t_dpi == 120 && t_pixels <= 2)
				t_most = t_pixels + 1;
			EXPECT_LE(MCThemePointsForPixels(t_pixels, t_dpi), t_most) << t_pixels << " pixels at " << t_dpi << " dpi";
		}
}

TEST(theme_pixels, no_size_or_no_screen_changes_nothing)
{
	EXPECT_EQ(0, MCThemePointsForPixels(0, 144));
	EXPECT_EQ(-3, MCThemePointsForPixels(-3, 144));
	EXPECT_EQ(15, MCThemePointsForPixels(15, 0));
	EXPECT_EQ(15, MCThemePointsForPixels(15, -1));
}
