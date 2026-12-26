/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "gtest/gtest.h"

#include "prefix.h"

#include "areachoice.h"
#include "util.h"

#include <vector>

////////////////////////////////////////////////////////////////////////////////

// The area of the screen that a user draws (areachoice.h)

namespace
{

MCPoint at(int16_t p_x, int16_t p_y)
{
	MCPoint t_place = {p_x, p_y};
	return t_place;
}

MCRectangle area(int16_t p_x, int16_t p_y, uint16_t p_width, uint16_t p_height)
{
	MCRectangle t_area = {p_x, p_y, p_width, p_height};
	return t_area;
}

// The outlines that are to be seen: one that is inverted once more is gone
class Choice: public MCAreaChoice
{
public:
	std::vector<MCRectangle> outlines;
	int drawn = 0;

protected:
	virtual void InvertOutline(const MCRectangle& p_area)
	{
		drawn++;
		for (size_t i = 0; i < outlines . size(); i++)
		{
			if (MCU_equal_rect(outlines[i], p_area))
			{
				outlines . erase(outlines . begin() + i);
				return;
			}
		}
		outlines . push_back(p_area);
	}
};

class AreaChoice: public ::testing::Test
{
protected:
	void expect_outline(const MCRectangle& p_area)
	{
		ASSERT_EQ(1u, m_choice . outlines . size());
		expect_area(p_area, m_choice . outlines[0]);
	}

	void expect_done_with(const MCRectangle& p_area)
	{
		EXPECT_TRUE(m_choice . IsDone());
		EXPECT_FALSE(m_choice . IsCancelled());
		EXPECT_TRUE(m_choice . outlines . empty());
		expect_area(p_area, m_choice . GetArea());
	}

	static void expect_area(const MCRectangle& p_expected, const MCRectangle& p_area)
	{
		EXPECT_EQ(p_expected . x, p_area . x);
		EXPECT_EQ(p_expected . y, p_area . y);
		EXPECT_EQ(p_expected . width, p_area . width);
		EXPECT_EQ(p_expected . height, p_area . height);
	}

	Choice m_choice;
};

} // namespace

TEST_F(AreaChoice, FromOneCornerToTheOther)
{
	EXPECT_FALSE(m_choice . IsDone());
	m_choice . Press(at(100, 50));
	expect_outline(area(100, 50, 1, 1));
	m_choice . Move(at(150, 60));
	expect_outline(area(100, 50, 51, 11));
	m_choice . Move(at(180, 90));
	expect_outline(area(100, 50, 81, 41));
	EXPECT_FALSE(m_choice . IsDone());
	// (where it comes up counts, also when no move there was told before)
	EXPECT_TRUE(m_choice . Release(at(200, 130)));
	expect_done_with(area(100, 50, 101, 81));
}

TEST_F(AreaChoice, FromAnyCorner)
{
	m_choice . Press(at(200, 130));
	m_choice . Move(at(250, 60));
	expect_outline(area(200, 60, 51, 71));
	m_choice . Move(at(150, 200));
	expect_outline(area(150, 130, 51, 71));
	m_choice . Release(at(100, 50));
	expect_done_with(area(100, 50, 101, 81));
}

TEST_F(AreaChoice, OnAScreenLeftOfTheMainOne)
{
	m_choice . Press(at(-300, -20));
	m_choice . Release(at(-201, 79));
	expect_done_with(area(-300, -20, 100, 100));
}

TEST_F(AreaChoice, AMouseThatStandsStillDrawsNothing)
{
	m_choice . Press(at(100, 50));
	m_choice . Move(at(150, 60));
	int t_drawn = m_choice . drawn;
	m_choice . Move(at(150, 60));
	EXPECT_EQ(t_drawn, m_choice . drawn);
	expect_outline(area(100, 50, 51, 11));
}

TEST_F(AreaChoice, AClickHasAPlaceButNoSize)
{
	m_choice . Press(at(100, 50));
	m_choice . Release(at(102, 52));
	expect_done_with(area(100, 50, 0, 0));
}

TEST_F(AreaChoice, ALineIsNoClick)
{
	m_choice . Press(at(100, 50));
	m_choice . Release(at(103, 50));
	expect_done_with(area(100, 50, 4, 1));
}

TEST_F(AreaChoice, BeforeAPressNothingBegins)
{
	m_choice . Move(at(10, 10));
	EXPECT_FALSE(m_choice . Release(at(20, 20)));
	EXPECT_FALSE(m_choice . IsDone());
	EXPECT_EQ(0, m_choice . drawn);
	m_choice . Press(at(100, 50));
	m_choice . Release(at(200, 130));
	expect_done_with(area(100, 50, 101, 81));
}

TEST_F(AreaChoice, ASecondPressBeginsAnew)
{
	m_choice . Press(at(100, 50));
	m_choice . Move(at(150, 60));
	m_choice . Press(at(150, 60));
	expect_outline(area(150, 60, 1, 1));
	m_choice . Release(at(170, 90));
	expect_done_with(area(150, 60, 21, 31));
}

TEST_F(AreaChoice, Cancelled)
{
	m_choice . Cancel();
	EXPECT_TRUE(m_choice . IsDone());
	EXPECT_TRUE(m_choice . IsCancelled());
	EXPECT_EQ(0, m_choice . drawn);
}

TEST_F(AreaChoice, CancelledWhileItIsDrawn)
{
	m_choice . Press(at(100, 50));
	m_choice . Move(at(150, 60));
	m_choice . Cancel();
	EXPECT_TRUE(m_choice . IsDone());
	EXPECT_TRUE(m_choice . IsCancelled());
	EXPECT_TRUE(m_choice . outlines . empty());
}

TEST_F(AreaChoice, WhatComesAfterTheEndIsTooLate)
{
	m_choice . Press(at(100, 50));
	m_choice . Release(at(200, 130));
	m_choice . Press(at(10, 10));
	m_choice . Move(at(20, 20));
	EXPECT_FALSE(m_choice . Release(at(30, 30)));
	m_choice . Cancel();
	expect_done_with(area(100, 50, 101, 81));
}
