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

// The palette of a picture that is exported with an optimized one
// (iquantize_new.cpp). What scripts get is in
// tests/lcs/core/graphics/export-palettes.livecodescript.

#include "gtest/gtest.h"

#include "prefix.h"

#include "objdefs.h"
#include "parsedef.h"

#include "uidc.h"
#include "image.h"
#include "iquantization.h"

namespace
{

class quantization : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
	}

	void TearDown() override
	{
		OXTFinalize();
	}

	static OXTWeightedPixel gray(uint8_t p_level, uint32_t p_count)
	{
		OXTWeightedPixel t_pixel = {};
		t_pixel . channel[0] = t_pixel . channel[1] = t_pixel . channel[2] = p_level;
		t_pixel . count = p_count;
		return t_pixel;
	}
};

// A large scan, nearly all of it white. 255 for each of its points is more than
// fits in 32 bits, and white came out as a dark gray
TEST_F(quantization, white_stays_white_in_a_large_picture)
{
	OXTWeightedPixel t_pixels[3] = { gray(0, 1), gray(250, 1), gray(255, 25000000) };
	OXTWeightedPixel *t_colors = nil;
	ASSERT_TRUE(OXTImageMedianCutQuantization(t_pixels, 3, 2, t_colors));
	for (uint32_t c = 0; c < 3; c++)
	{
		EXPECT_EQ(OXTMin(t_colors[0] . channel[c], t_colors[1] . channel[c]), 0);
		EXPECT_EQ(OXTMax(t_colors[0] . channel[c], t_colors[1] . channel[c]), 255);
	}
	OXTMemoryDeleteArray(t_colors);
}

// An icon has fewer points than a palette has places. The rest of them are
// black, and not other colours that the picture does not have
TEST_F(quantization, a_small_picture_leaves_the_rest_of_the_palette_black)
{
	uint32_t t_points[3] = { OXTGPixelPackNative(255, 0, 0, 255), OXTGPixelPackNative(255, 0, 0, 255), OXTGPixelPackNative(0, 0, 255, 255) };
	OXTImageBitmap t_picture = {};
	t_picture . width = 3;
	t_picture . height = 1;
	t_picture . stride = sizeof(t_points);
	t_picture . data = t_points;

	OXTColor *t_colors = nil;
	ASSERT_TRUE(OXTImageGenerateOptimalPaletteWithWeightedPixels(&t_picture, 256, t_colors));
	uint32_t t_red = 0, t_blue = 0, t_black = 0;
	for (uint32_t i = 0; i < 256; i++)
	{
		if (t_colors[i] . green != 0)
			continue;
		if (t_colors[i] . red == 0xffff && t_colors[i] . blue == 0)
			t_red++;
		else if (t_colors[i] . red == 0 && t_colors[i] . blue == 0xffff)
			t_blue++;
		else if (t_colors[i] . red == 0 && t_colors[i] . blue == 0)
			t_black++;
	}
	EXPECT_GE(t_red, 1u);
	EXPECT_GE(t_blue, 1u);
	EXPECT_GE(t_black, 253u);
	EXPECT_EQ(t_red + t_blue + t_black, 256u);
	OXTMemoryDeleteArray(t_colors);
}

}
