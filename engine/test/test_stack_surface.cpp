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

#include "engine_with_objects.h"

#include <string>
#include <vector>

#include "stack.h"
#include "stack-surface.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

namespace
{

// A surface of 8 by 6 pixels, whose corner is at 100,50 of the window
class SmallSurface: public MCRasterStackSurface
{
public:
	explicit SmallSurface(MCGRegionRef p_region = nil, MCGRasterFormat p_format = kMCGRasterFormat_xRGB)
		: MCRasterStackSurface(p_region), m_format(p_format)
	{
	}

	bool Lock(void) override
	{
		SetPixels(pixels, kStride * sizeof(uint32_t), MCGIntegerRectangleMake(100, 50, kWidth, kHeight), m_format);
		return true;
	}

	void Unlock(void) override
	{
		TakePixels();
	}

	void Mask(const MCWindowShape *p_shape) { MaskPixels(p_shape); }

	// The colour, without how clear it is, at a place in the window
	uint32_t ColourAt(int p_x, int p_y) const { return PixelAt(p_x, p_y) & 0xffffff; }
	uint32_t PixelAt(int p_x, int p_y) const { return pixels[(p_y - 50) * kStride + p_x - 100]; }

	static const int kWidth = 8;
	static const int kHeight = 6;
	// (a row is longer than what is shown of it)
	static const int kStride = 10;

	uint32_t pixels[kStride * kHeight] = {};
	MCGIntegerRectangle drawn_on = MCGIntegerRectangleMake(0, 0, 0, 0);

protected:
	void WillBeDrawnOn(const MCGIntegerRectangle& p_area) override { drawn_on = p_area; }

private:
	MCGRasterFormat m_format;
};

const int SmallSurface::kWidth;
const int SmallSurface::kHeight;
const int SmallSurface::kStride;

void expect_rect(const MCGIntegerRectangle& p_rect, int p_x, int p_y, unsigned p_width, unsigned p_height)
{
	EXPECT_EQ(p_rect . origin . x, p_x);
	EXPECT_EQ(p_rect . origin . y, p_y);
	EXPECT_EQ(p_rect . size . width, p_width);
	EXPECT_EQ(p_rect . size . height, p_height);
}

// Fills all that can be drawn on, and more, with white
void fill(MCStackSurface& x_surface, const MCGIntegerRectangle& p_area)
{
	MCGContextRef t_context = nil;
	MCGRaster t_raster;
	ASSERT_TRUE(x_surface . LockGraphics(p_area, t_context, t_raster));
	MCGContextSetFillRGBAColor(t_context, 1, 1, 1, 1);
	MCGContextAddRectangle(t_context, MCGRectangleMake(0, 0, 1000, 1000));
	MCGContextFill(t_context);
	x_surface . UnlockGraphics(p_area, t_context, t_raster);
}

// Which pixels are white: a string for each row
std::vector<std::string> white(const SmallSurface& p_surface)
{
	std::vector<std::string> t_rows;
	for (int y = 50; y < 50 + SmallSurface::kHeight; y++)
	{
		std::string t_row;
		for (int x = 100; x < 100 + SmallSurface::kStride; x++)
			t_row += p_surface . ColourAt(x, y) == 0xffffff ? '#' : '.';
		t_rows . push_back(t_row);
	}
	return t_rows;
}

typedef std::vector<std::string> Rows;

}  // namespace

TEST(StackSurface, is_drawn_on_with_the_coordinates_of_the_window)
{
	SmallSurface t_surface;
	ASSERT_TRUE(t_surface . Lock());
	fill(t_surface, MCGIntegerRectangleMake(102, 51, 3, 2));
	EXPECT_EQ(white(t_surface), (Rows{"..........", "..###.....", "..###.....", "..........", "..........", ".........."}));
	expect_rect(t_surface . drawn_on, 102, 51, 3, 2);
}

TEST(StackSurface, is_drawn_on_only_where_it_is)
{
	SmallSurface t_surface;
	ASSERT_TRUE(t_surface . Lock());
	fill(t_surface, MCGIntegerRectangleMake(106, 40, 50, 12));
	EXPECT_EQ(white(t_surface), (Rows{"......##..", "......##..", "..........", "..........", "..........", ".........."}));
	expect_rect(t_surface . drawn_on, 106, 50, 2, 2);

	MCGContextRef t_context = nil;
	MCGRaster t_raster;
	MCGIntegerRectangle t_area;
	EXPECT_FALSE(t_surface . LockGraphics(MCGIntegerRectangleMake(0, 0, 100, 50), t_context, t_raster));
	EXPECT_FALSE(t_surface . LockPixels(MCGIntegerRectangleMake(108, 50, 2, 6), t_raster, t_area));
}

TEST(StackSurface, is_drawn_on_only_where_the_window_is_painted)
{
	MCGRegionRef t_region = nil;
	ASSERT_TRUE(MCGRegionCreate(t_region));
	ASSERT_TRUE(MCGRegionAddRect(t_region, MCGIntegerRectangleMake(100, 50, 2, 2)));
	ASSERT_TRUE(MCGRegionAddRect(t_region, MCGIntegerRectangleMake(105, 53, 3, 3)));

	SmallSurface t_surface(t_region);
	ASSERT_TRUE(t_surface . Lock());
	fill(t_surface, MCGIntegerRectangleMake(100, 50, 8, 6));
	EXPECT_EQ(white(t_surface), (Rows{"##........", "##........", "..........", ".....###..", ".....###..", ".....###.."}));
	MCGRegionDestroy(t_region);
}

TEST(StackSurface, gives_the_pixels_of_a_part_of_it)
{
	SmallSurface t_surface(nil, kMCGRasterFormat_ARGB);
	ASSERT_TRUE(t_surface . Lock());

	MCGRaster t_raster;
	MCGIntegerRectangle t_area;
	ASSERT_TRUE(t_surface . LockPixels(MCGIntegerRectangleMake(98, 52, 5, 100), t_raster, t_area));
	expect_rect(t_area, 100, 52, 3, 4);
	EXPECT_EQ(t_raster . pixels, t_surface . pixels + 2 * SmallSurface::kStride);
	EXPECT_EQ(t_raster . width, 3u);
	EXPECT_EQ(t_raster . height, 4u);
	EXPECT_EQ(t_raster . stride, SmallSurface::kStride * sizeof(uint32_t));
	EXPECT_EQ(t_raster . format, kMCGRasterFormat_ARGB);
	t_surface . UnlockPixels(t_area, t_raster);
}

TEST(StackSurface, has_nothing_to_draw_on_unless_it_is_locked)
{
	SmallSurface t_surface;
	MCGRaster t_raster;
	MCGIntegerRectangle t_area;
	EXPECT_FALSE(t_surface . LockPixels(MCGIntegerRectangleMake(100, 50, 8, 6), t_raster, t_area));

	ASSERT_TRUE(t_surface . Lock());
	EXPECT_TRUE(t_surface . LockPixels(MCGIntegerRectangleMake(100, 50, 8, 6), t_raster, t_area));
	t_surface . Unlock();
	EXPECT_FALSE(t_surface . LockPixels(MCGIntegerRectangleMake(100, 50, 8, 6), t_raster, t_area));

	// (and there is nothing of the platform's to draw on)
	void *t_target = nil;
	ASSERT_TRUE(t_surface . Lock());
	EXPECT_FALSE(t_surface . LockTarget(kMCStackSurfaceTargetCoreGraphics, t_target));
}

TEST(StackSurface, takes_a_part_of_an_image)
{
	// (white, but for the second column)
	uint32_t t_image_pixels[4 * 2];
	for (int i = 0; i < 8; i++)
		t_image_pixels[i] = i % 4 == 1 ? 0xff000000 : 0xffffffff;
	MCGRaster t_image_raster;
	t_image_raster . width = 4;
	t_image_raster . height = 2;
	t_image_raster . stride = 4 * sizeof(uint32_t);
	t_image_raster . format = kMCGRasterFormat_ARGB;
	t_image_raster . pixels = t_image_pixels;
	MCGImageRef t_image = nil;
	ASSERT_TRUE(MCGImageCreateWithRasterNoCopy(t_image_raster, t_image));

	SmallSurface t_surface;
	ASSERT_TRUE(t_surface . Lock());
	EXPECT_TRUE(t_surface . Composite(MCGRectangleMake(103, 52, 3, 2), t_image, MCGRectangleMake(0, 0, 3, 2), 1, kMCGBlendModeCopy));
	EXPECT_EQ(white(t_surface), (Rows{"..........", "..........", "...#.#....", "...#.#....", "..........", ".........."}));
	EXPECT_FALSE(t_surface . Composite(MCGRectangleMake(0, 0, 3, 2), t_image, MCGRectangleMake(0, 0, 3, 2), 1, kMCGBlendModeCopy));
	MCGImageRelease(t_image);
}

////////////////////////////////////////////////////////////////////////////////

// The windowShape begins at the window's corner, and is 104 by 54 here: it ends within the
// surface. It is half clear to the left of 102
class StackSurfaceWithShape: public ::testing::Test
{
protected:
	void SetUp(void) override
	{
		m_shape = {};
		m_shape . width = 104;
		m_shape . height = 54;
		m_shape . stride = 108;
		m_alpha . assign(108 * 54, 255);
		for (int y = 0; y < 54; y++)
			for (int x = 0; x < 102; x++)
				m_alpha[y * 108 + x] = 128;
		m_shape . data = m_alpha . data();

		ASSERT_TRUE(m_surface . Lock());
		for (uint32_t& t_pixel : m_surface . pixels)
			t_pixel = 0xffffff;
	}

	MCWindowShape m_shape;
	std::vector<char> m_alpha = std::vector<char>();
	SmallSurface m_surface;
};

TEST_F(StackSurfaceWithShape, is_as_clear_as_the_shape)
{
	m_surface . Mask(&m_shape);
	EXPECT_EQ(m_surface . PixelAt(100, 50), 0x80808080u);
	EXPECT_EQ(m_surface . PixelAt(101, 53), 0x80808080u);
	EXPECT_EQ(m_surface . PixelAt(102, 50), 0xffffffffu);
	EXPECT_EQ(m_surface . PixelAt(103, 53), 0xffffffffu);
	// to the right of the shape, and below it
	EXPECT_EQ(m_surface . PixelAt(104, 50), 0u);
	EXPECT_EQ(m_surface . PixelAt(107, 55), 0u);
	EXPECT_EQ(m_surface . PixelAt(100, 54), 0u);
	// (what is between two rows is nobody's)
	EXPECT_EQ(m_surface . PixelAt(108, 50), 0xffffffu);
}

TEST_F(StackSurfaceWithShape, is_all_clear_beside_the_shape)
{
	m_shape . width = 100;
	m_surface . Mask(&m_shape);
	EXPECT_EQ(m_surface . PixelAt(100, 50), 0u);
	EXPECT_EQ(m_surface . PixelAt(107, 55), 0u);
}

TEST_F(StackSurfaceWithShape, stays_as_it_is_with_a_shape_that_is_only_an_edge)
{
	m_surface . Mask(nil);
	EXPECT_EQ(m_surface . PixelAt(107, 55), 0xffffffu);
	m_shape . is_sharp = true;
	m_surface . Mask(&m_shape);
	EXPECT_EQ(m_surface . PixelAt(107, 55), 0xffffffu);
	m_shape . is_sharp = false;
	m_shape . data = nil;
	m_surface . Mask(&m_shape);
	EXPECT_EQ(m_surface . PixelAt(107, 55), 0xffffffu);
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

struct Asked
{
	int times = 0;
	MCStackSurface *surface = nil;
	MCRegionRef region = nil;
};

bool remember(MCStackSurface *p_surface, MCRegionRef p_region, void *p_context)
{
	Asked *t_asked = static_cast<Asked *>(p_context);
	t_asked -> times += 1;
	t_asked -> surface = p_surface;
	t_asked -> region = p_region;
	return true;
}

class StackPaintedBy: public EngineWithObjects
{
};

}  // namespace

TEST_F(StackPaintedBy, a_visual_effect_paints_its_own_stack)
{
	MCStack *t_stack = make_stack();
	MCStack *t_other = make_stack();
	MCGRegionRef t_region = nil;
	ASSERT_TRUE(MCGRegionCreate(t_region));
	SmallSurface t_surface;

	Asked t_asked;
	{
		MCStackPaintedBy t_painter(t_stack, remember, &t_asked);
		t_stack -> view_surface_paint(&t_surface, t_region);
		EXPECT_EQ(t_asked . times, 1);
		EXPECT_EQ(t_asked . surface, &t_surface);
		EXPECT_EQ(t_asked . region, (MCRegionRef)t_region);

		// (another one paints itself. The surface isn't locked, so nothing is drawn)
		t_other -> view_surface_paint(&t_surface, t_region);
		EXPECT_EQ(t_asked . times, 1);
	}
	t_stack -> view_surface_paint(&t_surface, t_region);
	EXPECT_EQ(t_asked . times, 1);

	MCGRegionDestroy(t_region);
	delete t_other;
	delete t_stack;
}
