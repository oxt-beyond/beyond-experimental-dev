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

// (the engine of a server draws no controls)
#if defined(TARGET_PLATFORM_MACOS_X) && !defined(MODE_SERVER)

#include "globdefs.h"
#include "util.h"
#include "graphics.h"
#include "context.h"
#include "mctheme.h"
#include "osxtheme.h"

#include <algorithm>

////////////////////////////////////////////////////////////////////////////////

// What the Mac's theme draws, each time alone in a picture. What it looks like
// next to what another engine draws is for tools/ci/theme_check.py.

namespace
{

const uint32_t kWidth = 240;
const uint32_t kHeight = 240;

struct Pixel
{
	uint8_t red, green, blue, alpha;

	bool operator==(const Pixel& p_other) const
	{
		return red == p_other . red && green == p_other . green && blue == p_other . blue && alpha == p_other . alpha;
	}
};

std::ostream& operator<<(std::ostream& p_stream, const Pixel& p_pixel)
{
	return p_stream << int(p_pixel . red) << "," << int(p_pixel . green) << "," << int(p_pixel . blue) << "," << int(p_pixel . alpha);
}

class mac_theme : public testing::Test
{
protected:
	void TearDown() override
	{
		MCGImageRelease(m_picture);
	}

	void Draw(MCThemeDrawType p_type, MCThemeDrawInfo p_info)
	{
		// (whatever the desktop has)
		p_info . light_appearance = true;

		MCGContextRef t_context = nullptr;
		ASSERT_TRUE(MCGContextCreate(kWidth, kHeight, true, t_context));
		EXPECT_TRUE(MCThemeDraw(t_context, p_type, &p_info));
		MCGImageRelease(m_picture);
		m_picture = nullptr;
		EXPECT_TRUE(MCGContextCopyImage(t_context, m_picture));
		MCGContextRelease(t_context);
		ASSERT_NE(nullptr, m_picture);
	}

	Pixel At(int p_x, int p_y) const
	{
		uint32_t t_pixel = 0;
		EXPECT_TRUE(MCGImageGetPixel(m_picture, p_x, p_y, t_pixel)) << p_x << "," << p_y;
		Pixel t_result;
		MCGPixelUnpackNative(t_pixel, t_result . red, t_result . green, t_result . blue, t_result . alpha);
		return t_result;
	}

	// How many pixels long the thumb of a scrollbar is: what is darker than its track
	int GetThumbLength(const MCRectangle& p_rect) const
	{
		bool t_lying = p_rect . width > p_rect . height;
		int t_length = t_lying ? p_rect . width : p_rect . height;
		int t_count = 0;
		for (int i = 0; i < t_length; i++)
		{
			Pixel t_pixel = t_lying ? At(p_rect . x + i, p_rect . y + p_rect . height / 2) : At(p_rect . x + p_rect . width / 2, p_rect . y + i);
			if (t_pixel . alpha == 255 && t_pixel . green < 200)
				t_count += 1;
			else if (t_pixel . alpha < 255 && t_pixel . alpha > 60)
				t_count += 1;
		}
		return t_count;
	}

private:
	MCGImageRef m_picture = nullptr;
};

MCWidgetScrollBarInfo Values(double p_start, double p_end, double p_thumb, double p_position)
{
	MCWidgetScrollBarInfo t_values = {};
	t_values . startvalue = p_start;
	t_values . endvalue = p_end;
	t_values . thumbsize = p_thumb;
	t_values . thumbpos = p_position;
	return t_values;
}

const Pixel kNothing = { 0, 0, 0, 0 };

} // namespace

////////////////////////////////////////////////////////////////////////////////

// (The number that says how long it is did not reach AppKit, so it was always as
// short as can be)
TEST_F(mac_theme, a_thumb_is_as_long_as_what_is_seen_of_the_whole)
{
	for (const MCRectangle& t_rect : { MCU_make_rect(10, 20, 200, 16), MCU_make_rect(20, 10, 16, 200) })
		for (int t_percent : { 25, 50, 75 })
		{
			MCThemeDrawInfo t_info = {};
			t_info . type = WTHEME_TYPE_SCROLLBAR;
			t_info . dest = t_rect;
			t_info . bounds = t_rect;
			t_info . track = MCThemeMacScrollbarGetTrack(t_rect, Values(0, 100, t_percent, 10));
			Draw(THEME_DRAW_TYPE_SCROLLBAR, t_info);
			// (AppKit leaves out some pixels at its ends)
			EXPECT_NEAR(2 * t_percent, GetThumbLength(t_rect), 8) << t_percent << "%";
		}
}

TEST_F(mac_theme, the_frame_of_a_group_has_four_equal_sides)
{
	for (Widget_Type t_type : { WTHEME_TYPE_GROUP_FRAME, WTHEME_TYPE_GROUP_FILL })
	{
		MCThemeDrawInfo t_info = {};
		t_info . type = t_type;
		t_info . dest = MCU_make_rect(10, 20, 80, 60);
		// (The box begins below the label)
		t_info . bounds = MCU_make_rect(10, 36, 80, 44);
		Draw(THEME_DRAW_TYPE_GROUP, t_info);

		const MCRectangle& t_box = t_info . bounds;
		Pixel t_line = At(10, 36);
		EXPECT_EQ(255, t_line . alpha);
		EXPECT_GT(200, t_line . green);
		EXPECT_LT(140, t_line . green);
		Pixel t_inside = At(12, 38);
		if (t_type == WTHEME_TYPE_GROUP_FILL)
		{
			EXPECT_EQ(255, t_inside . alpha);
			EXPECT_LT(t_line . green, t_inside . green);
		}
		else
			EXPECT_EQ(kNothing, t_inside);

		for (int t_y = 15; t_y < 90; t_y++)
			for (int t_x = 5; t_x < 100; t_x++)
			{
				Pixel t_expected = kNothing;
				if (MCU_point_in_rect(t_box, t_x, t_y))
					t_expected = MCU_point_in_rect(MCU_reduce_rect(t_box, 1), t_x, t_y) ? t_inside : t_line;
				ASSERT_EQ(t_expected, At(t_x, t_y)) << "at " << t_x << "," << t_y;
			}
	}
}

// The engine asks for it in a rect that is 2 points larger than the control's on each
// side. The frame of a field is a line that begins 1 point within its rect
TEST_F(mac_theme, the_ring_is_around_the_frame_of_a_field)
{
	MCRectangle t_field = MCU_make_rect(20, 30, 100, 40);
	MCThemeDrawInfo t_info = {};
	t_info . type = WTHEME_TYPE_TEXTFIELD_FRAME;
	t_info . dest = t_field;
	Draw(THEME_DRAW_TYPE_FRAME, t_info);
	for (int i = 0; i < 6; i++)
		EXPECT_EQ(i == 1 ? 255 : 0, At(20 + i, 50) . alpha) << "the frame, " << i << " points into the field";

	t_info . dest = MCU_reduce_rect(t_field, -2);
	Draw(THEME_DRAW_TYPE_FOCUS_RECT, t_info);
	for (int i = -4; i < 8; i++)
	{
		bool t_ring = i >= -2 && i < 1;
		EXPECT_EQ(t_ring, At(20 + i, 50) . alpha > 0) << "from the left, " << i;
		EXPECT_EQ(t_ring, At(119 - i, 50) . alpha > 0) << "from the right, " << i;
		EXPECT_EQ(t_ring, At(70, 30 + i) . alpha > 0) << "from the top, " << i;
		EXPECT_EQ(t_ring, At(70, 69 - i) . alpha > 0) << "from the bottom, " << i;
	}
	EXPECT_EQ(At(18, 50), At(19, 50));
	EXPECT_EQ(At(18, 50), At(20, 50));
	EXPECT_EQ(At(18, 50), At(70, 28));

	// Where there is no room for it, there is none
	t_info . dest = MCU_make_rect(20, 30, 5, 40);
	Draw(THEME_DRAW_TYPE_FOCUS_RECT, t_info);
	EXPECT_EQ(kNothing, At(20, 50));
}

#endif
