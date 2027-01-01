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

#include "gtest/gtest.h"

#include "prefix.h"

#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "imagebitmap.h"

#include <vector>

// Copying a part of a picture into another one (imagebitmap.cpp), as pasting, turning and
// cropping do. The place that it goes to can be beyond the right or bottom edge of the
// other picture. There the width that is left was worked out without a sign, and the
// memory after the picture was written.

namespace
{

// A picture inside a larger piece of memory, which shows what is written beside it
class Picture
{
public:
	enum { kWidth = 10, kHeight = 8, kAround = 60, kStride = kWidth + 2 * kAround, kRows = kHeight + 2 * kAround };

	explicit Picture(uint32_t p_first)
		: m_pixels(kStride * kRows)
	{
		for (size_t i = 0; i < m_pixels . size(); i++)
			m_pixels[i] = p_first + uint32_t(i);
		m_bitmap . width = kWidth;
		m_bitmap . height = kHeight;
		m_bitmap . stride = kStride * sizeof(uint32_t);
		m_bitmap . data = &m_pixels[size_t(kAround) * kStride + kAround];
		m_bitmap . has_transparency = false;
		m_bitmap . has_alpha = false;
	}

	OXTImageBitmap *Get()
	{
		return &m_bitmap;
	}

	uint32_t &At(int p_x, int p_y)
	{
		return m_pixels[size_t(kAround + p_y) * kStride + kAround + p_x];
	}

	bool operator == (const Picture &p_other) const
	{
		return m_pixels == p_other . m_pixels;
	}

private:
	std::vector<uint32_t> m_pixels;
	OXTImageBitmap m_bitmap;
};

}

TEST(imagebitmap, a_copied_part_stays_inside)
{
	static const int kPlaces[] = {-20, -3, 0, 4, 9, 10, 11, 30};
	static const uint32_t kSizes[] = {0, 1, 5, 40};

	for (int sx : kPlaces) for (int sy : kPlaces) for (int dx : kPlaces) for (int dy : kPlaces)
	for (uint32_t w : kSizes) for (uint32_t h : kSizes)
	{
		Picture t_from(1000000), t_to(0), t_expected(0);

		// A part or a place above or left of the picture is taken as its edge
		int t_from_x = sx < 0 ? 0 : sx, t_from_y = sy < 0 ? 0 : sy;
		int t_to_x = dx < 0 ? 0 : dx, t_to_y = dy < 0 ? 0 : dy;
		for (int y = 0; y < int(h); y++) for (int x = 0; x < int(w); x++)
			if (t_from_x + x < Picture::kWidth && t_from_y + y < Picture::kHeight &&
			    t_to_x + x < Picture::kWidth && t_to_y + y < Picture::kHeight)
				t_expected . At(t_to_x + x, t_to_y + y) = t_from . At(t_from_x + x, t_from_y + y);

		OXTImageBitmapCopyRegionToBitmap(t_from . Get(), t_to . Get(), sx, sy, dx, dy, w, h);
		ASSERT_TRUE(t_to == t_expected) << w << "x" << h << " from " << sx << "," << sy << " to " << dx << "," << dy;
	}
}

// An image takes the pixels of the bitmap that it is made of. Of one with more rows than an
// int can count there can be none, and the pixels are then still the bitmap's.
TEST(imagebitmap, only_an_image_takes_the_pixels)
{
	OXTImageBitmap *t_bitmap = nil;
	OXTGImageRef t_image = nil;
	ASSERT_TRUE(OXTImageBitmapCreate(0, 0x80000000u, t_bitmap));
	void *t_pixels = t_bitmap -> data;
	EXPECT_FALSE(OXTImageBitmapCopyAsOXTGImageAndRelease(t_bitmap, false, t_image));
	ASSERT_NE(nullptr, t_bitmap);
	EXPECT_EQ(t_pixels, t_bitmap -> data);
	EXPECT_EQ(nullptr, t_image);
	OXTImageFreeBitmap(t_bitmap);

	t_bitmap = nil;
	ASSERT_TRUE(OXTImageBitmapCreate(3, 2, t_bitmap));
	OXTImageBitmapSet(t_bitmap, 0xFF102030);
	t_pixels = t_bitmap -> data;
	ASSERT_TRUE(OXTImageBitmapCopyAsOXTGImageAndRelease(t_bitmap, false, t_image));
	EXPECT_EQ(nullptr, t_bitmap);
	OXTGRaster t_raster;
	ASSERT_TRUE(OXTGImageGetRaster(t_image, t_raster));
	EXPECT_EQ(t_pixels, t_raster . pixels);
	EXPECT_EQ(3u, t_raster . width);
	EXPECT_EQ(2u, t_raster . height);
	EXPECT_EQ(0xFF102030u, static_cast<uint32_t *>(t_raster . pixels)[5]);
	OXTGImageRelease(t_image);
}
