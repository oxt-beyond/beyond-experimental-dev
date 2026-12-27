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

// (the engine of a server has no windows)
#if defined(_WINDOWS_DESKTOP) && !defined(MODE_SERVER)

#include "engine_with_objects.h"

#include "exec.h"
#include "interface-settings.h"
#include "screens.h"
#include "util.h"

#include "w32dc.h"

////////////////////////////////////////////////////////////////////////////////

namespace
{

void expect_backdrop(const MCRectangle& p_workarea, bool p_over_taskbar, int p_x, int p_y, int p_width, int p_height)
{
	MCDisplay t_main;
	t_main . viewport = MCU_make_rect(0, 0, 1280, 720);
	t_main . workarea = p_workarea;

	MCRectangle t_rect = MCWindowsGetRectOfBackdrop(t_main, p_over_taskbar);
	EXPECT_EQ(t_rect . x, p_x);
	EXPECT_EQ(t_rect . y, p_y);
	EXPECT_EQ(t_rect . width, p_width);
	EXPECT_EQ(t_rect . height, p_height);
}

}  // namespace

TEST(BackdropOnWindows, begins_where_the_taskbar_ends)
{
	{
		SCOPED_TRACE("at the bottom");
		expect_backdrop(MCU_make_rect(0, 0, 1280, 680), false, 0, 0, 1280, 680);
	}
	{
		SCOPED_TRACE("at the top");
		expect_backdrop(MCU_make_rect(0, 40, 1280, 680), false, 0, 40, 1280, 680);
	}
	{
		// (as high as the screen, so two pixels stay free, see below)
		SCOPED_TRACE("at the left");
		expect_backdrop(MCU_make_rect(60, 0, 1220, 720), false, 60, 0, 1220, 718);
	}
	{
		SCOPED_TRACE("at the right");
		expect_backdrop(MCU_make_rect(0, 0, 1220, 720), false, 0, 0, 1220, 718);
	}
}

// One that hides itself comes back when the mouse is at the edge of the screen
TEST(BackdropOnWindows, leaves_an_edge_for_a_taskbar_that_hides_itself)
{
	expect_backdrop(MCU_make_rect(0, 0, 1280, 720), false, 0, 0, 1280, 718);
}

TEST(BackdropOnWindows, covers_the_taskbar_that_a_script_has_hidden)
{
	expect_backdrop(MCU_make_rect(0, 0, 1280, 680), true, 0, 0, 1280, 720);
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

// One of 1920 by 1080 pixels at 150 percent, with a taskbar at its bottom
class ScreenAt150Percent : public MCUIDC
{
public:
	bool platform_getdisplays(bool p_effective, MCDisplayList& x_displays) override
	{
		x_displays . add(MCU_make_rect(0, 0, 1280, 720), MCU_make_rect(0, 0, 1280, 680), 1.5, true);
		return true;
	}

	MCRectangle logicaltoscreenrect(const MCRectangle& p_rect) override
	{
		return MCU_make_rect(p_rect . x * 3 / 2, p_rect . y * 3 / 2, p_rect . width * 3 / 2, p_rect . height * 3 / 2);
	}
};

class WindowsOfStacks : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		delete MCscreen;
		MCscreen = new ScreenAt150Percent;
		m_bounding_rect = MCInterfaceWindowSettings() . bounding_rect;
		MCInterfaceChangeWindowBoundingRect(MCU_make_rect(0, 0, 1280, 720));
	}

	void TearDown() override
	{
		MCInterfaceChangeWindowBoundingRect(m_bounding_rect);
		EngineWithObjects::TearDown();
	}

	// How small and how large Windows may make the window of a stack, and how much of that is
	// the frame
	static MINMAXINFO sizes_of(MCStack *p_stack, POINT& r_frame)
	{
		uint32_t t_style, t_extended_style;
		p_stack -> getstyle(t_style, t_extended_style);
		RECT t_frame = {0, 0, 0, 0};
		AdjustWindowRectEx(&t_frame, t_style, FALSE, t_extended_style);
		r_frame . x = t_frame . right - t_frame . left;
		r_frame . y = t_frame . bottom - t_frame . top;

		MINMAXINFO t_sizes = {};
		p_stack -> constrain(intptr_t(&t_sizes));
		return t_sizes;
	}

private:
	MCRectangle m_bounding_rect;
};

}  // namespace

// maxWidth, minWidth and so on are points, whatever the window is made larger or smaller by
TEST_F(WindowsOfStacks, LimitsAreInPointsWhenMaximizedToo)
{
	MCStack *t_stack = make_stack();
	MCExecContext ctxt(nil, nil, nil);
	t_stack -> SetMinWidth(ctxt, 200);
	t_stack -> SetMinHeight(ctxt, 100);
	t_stack -> SetMaxWidth(ctxt, 600);
	t_stack -> SetMaxHeight(ctxt, 400);

	POINT t_frame;
	MINMAXINFO t_sizes = sizes_of(t_stack, t_frame);
	EXPECT_EQ(300 + t_frame . x, t_sizes . ptMinTrackSize . x);
	EXPECT_EQ(150 + t_frame . y, t_sizes . ptMinTrackSize . y);
	EXPECT_EQ(900 + t_frame . x, t_sizes . ptMaxTrackSize . x);
	EXPECT_EQ(600 + t_frame . y, t_sizes . ptMaxTrackSize . y);
	EXPECT_EQ(900 + t_frame . x, t_sizes . ptMaxSize . x);
	EXPECT_EQ(600 + t_frame . y, t_sizes . ptMaxSize . y);
	delete t_stack;
}

// One without a limit fills what the taskbar leaves
TEST_F(WindowsOfStacks, WithoutALimitItFillsTheScreen)
{
	MCStack *t_stack = make_stack();
	POINT t_frame;
	MINMAXINFO t_sizes = sizes_of(t_stack, t_frame);
	EXPECT_EQ(1920, t_sizes . ptMaxSize . x);
	EXPECT_EQ(1020, t_sizes . ptMaxSize . y);
	EXPECT_EQ(0, t_sizes . ptMaxPosition . x);
	EXPECT_EQ(0, t_sizes . ptMaxPosition . y);
	delete t_stack;
}

#endif
