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

#include "eventqueue.h"
#include "inputstate.h"
#include "lockmessages.h"
#include "stacklst.h"
#include "tooltip.h"
#include "currentstacks.h"

// The mouse and the modifier keys as the objects are told of them (inputstate.cpp), and what
// the events of the engine's own queue make of them (eventqueue.cpp: the web and mobile
// engines). The stacks here have no window: no object is told of anything. That is in the
// script tests (tests/lcs/core/interface/mouse-and-keys.livecodescript).

namespace
{

class inputstate : public EngineWithObjects
{
protected:
	OXTStack *m_one = nil;
	OXTStack *m_two = nil;
	OXTCard *m_card_one = nil;
	OXTCard *m_card_two = nil;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		OXTMessagesSetLocked(true);
		// (Asked for the menu that has a key)
		OXTOpenStacksInitialize();
		m_one = make_stack();
		m_card_one = make_card(m_one, "a");
		m_one -> appendcard(m_card_one);
		m_two = make_stack();
		m_card_two = make_card(m_two, "b");
		m_two -> appendcard(m_card_two);
		OXTDefaultStackSet(m_one);
	}

	void TearDown() override
	{
		while (OXTEventQueueDispatch())
			;
		OXTDefaultStackSet(nil);
		if (m_one != nil)
			delete m_one;
		if (m_two != nil)
			delete m_two;
		OXTOpenStacksFinalize();
		EngineWithObjects::TearDown();
	}

	static void dispatch_all(void)
	{
		while (OXTEventQueueDispatch())
			;
	}

	static void expect_mouse(OXTStack *p_stack, int p_x, int p_y)
	{
		EXPECT_EQ(p_stack, OXTInputGetMouseStack());
		EXPECT_EQ(p_x, OXTInputGetMouseX());
		EXPECT_EQ(p_y, OXTInputGetMouseY());
	}

	static void expect_click(OXTStack *p_stack, int p_x, int p_y)
	{
		EXPECT_EQ(p_stack, OXTInputGetClickStack());
		EXPECT_EQ(p_x, OXTInputGetClickX());
		EXPECT_EQ(p_y, OXTInputGetClickY());
	}
};

} // namespace

TEST_F(inputstate, nothing_at_the_start)
{
	expect_mouse(nil, 0, 0);
	expect_click(nil, 0, 0);
	EXPECT_EQ(0, OXTInputGetButtons());
	EXPECT_EQ(0, OXTInputGetModifiers());
	EXPECT_EQ(0u, OXTInputGetEventTime());

	OXTInputSetMouseStack(m_one);
	OXTInputSetMouseLoc(3, 4);
	OXTInputSetClickStack(m_two);
	OXTInputSetClickLoc(-5, 6);
	EXPECT_FALSE(OXTInputIsTripleClick());
	OXTInputSetTripleClick(true);
	EXPECT_TRUE(OXTInputIsTripleClick());
	OXTInputSetButtons(3);
	OXTInputSetModifiers(MS_SHIFT | MS_CONTROL);
	OXTInputSetEventTime(700);
	expect_mouse(m_one, 3, 4);
	expect_click(m_two, -5, 6);
	EXPECT_EQ(3, OXTInputGetButtons());
	EXPECT_EQ(MS_SHIFT | MS_CONTROL, OXTInputGetModifiers());
	EXPECT_EQ(700u, OXTInputGetEventTime());

	// (Android starts the engine again in the same process)
	OXTInputInitialize();
	expect_mouse(nil, 0, 0);
	expect_click(nil, 0, 0);
	EXPECT_FALSE(OXTInputIsTripleClick());
	EXPECT_EQ(0, OXTInputGetButtons());
	EXPECT_EQ(0, OXTInputGetModifiers());
	EXPECT_EQ(0u, OXTInputGetEventTime());
}

TEST_F(inputstate, buttons_go_down_and_up)
{
	OXTInputAddButtons(1);
	OXTInputAddButtons(4);
	EXPECT_EQ(5, OXTInputGetButtons());
	OXTInputAddButtons(4);
	EXPECT_EQ(5, OXTInputGetButtons());
	OXTInputRemoveButtons(1);
	EXPECT_EQ(4, OXTInputGetButtons());
	OXTInputRemoveButtons(2);
	EXPECT_EQ(4, OXTInputGetButtons());
	OXTInputSetButtons(2);
	EXPECT_EQ(2, OXTInputGetButtons());
	OXTInputRemoveButtons(2);
	EXPECT_EQ(0, OXTInputGetButtons());
}

// Each click of a script is another one, and what the mouse itself does is none, also while a handler
// of a script's click waits for it
TEST_F(inputstate, who_presses)
{
	EXPECT_EQ(0u, OXTInputGetScriptClick());
	uint32_t t_first;
	{
		OXTInputPress t_script(kOXTInputPresserScript);
		t_first = OXTInputGetScriptClick();
		EXPECT_NE(0u, t_first);
		{
			OXTInputPress t_mouse(kOXTInputPresserMouse);
			EXPECT_EQ(0u, OXTInputGetScriptClick());
			OXTInputPress t_inner(kOXTInputPresserScript);
			EXPECT_NE(0u, OXTInputGetScriptClick());
			EXPECT_NE(t_first, OXTInputGetScriptClick());
		}
		EXPECT_EQ(t_first, OXTInputGetScriptClick());
	}
	EXPECT_EQ(0u, OXTInputGetScriptClick());

	OXTInputPress t_next(kOXTInputPresserScript);
	EXPECT_NE(0u, OXTInputGetScriptClick());
	EXPECT_NE(t_first, OXTInputGetScriptClick());
}

TEST_F(inputstate, stack_that_is_deleted_is_no_stack)
{
	OXTInputSetMouseStack(m_one);
	OXTInputSetMouseLoc(3, 4);
	OXTInputSetClickStack(m_one);
	OXTInputSetClickLoc(5, 6);
	OXTDefaultStackSet(m_two);
	delete m_one;
	m_one = nil;
	expect_mouse(nil, 3, 4);
	expect_click(nil, 5, 6);

	OXTInputSetMouseStack(m_two);
	OXTInputSetClickStack(m_two);
	expect_mouse(m_two, 3, 4);
	expect_click(m_two, 5, 6);
	OXTInputSetMouseStack(nil);
	expect_mouse(nil, 3, 4);
	expect_click(m_two, 5, 6);
}

TEST_F(inputstate, events_of_the_queue)
{
	OXTEventQueuePostMouseFocus(m_one, 10, true);
	OXTEventQueuePostMousePosition(m_one, 11, MS_SHIFT, 30, 40);
	dispatch_all();
	expect_mouse(m_one, 30, 40);
	expect_click(nil, 0, 0);
	EXPECT_EQ(MS_SHIFT, OXTInputGetModifiers());
	EXPECT_EQ(11u, OXTInputGetEventTime());

	OXTEventQueuePostMousePress(m_one, 12, MS_CONTROL, kOXTMousePressStateDown, 0);
	OXTEventQueuePostMousePress(m_one, 13, MS_CONTROL, kOXTMousePressStateDown, 2);
	dispatch_all();
	expect_click(m_one, 30, 40);
	EXPECT_EQ(5, OXTInputGetButtons());
	EXPECT_EQ(MS_CONTROL, OXTInputGetModifiers());
	EXPECT_EQ(13u, OXTInputGetEventTime());

	OXTEventQueuePostMousePosition(m_one, 14, 0, 50, 60);
	OXTEventQueuePostMousePress(m_one, 15, 0, kOXTMousePressStateUp, 0);
	dispatch_all();
	expect_mouse(m_one, 50, 60);
	expect_click(m_one, 30, 40);
	EXPECT_EQ(4, OXTInputGetButtons());
	EXPECT_EQ(0, OXTInputGetModifiers());
	EXPECT_EQ(15u, OXTInputGetEventTime());

	OXTEventQueuePostMouseWheel(m_one, 16, MS_SHIFT, 0, 1);
	dispatch_all();
	EXPECT_EQ(MS_SHIFT, OXTInputGetModifiers());
	EXPECT_EQ(16u, OXTInputGetEventTime());

	OXTEventQueuePostMouseFocus(m_one, 17, false);
	dispatch_all();
	expect_mouse(nil, 50, 60);
	expect_click(m_one, 30, 40);
}

// An event that is for another stack than the one with the mouse says nothing
TEST_F(inputstate, events_for_a_stack_without_the_mouse)
{
	OXTEventQueuePostMouseFocus(m_one, 10, true);
	OXTEventQueuePostMousePosition(m_one, 11, 0, 30, 40);
	OXTEventQueuePostMousePosition(m_two, 12, MS_SHIFT, 1, 2);
	OXTEventQueuePostMousePress(m_two, 13, MS_SHIFT, kOXTMousePressStateDown, 0);
	OXTEventQueuePostMouseWheel(m_two, 14, MS_SHIFT, 0, 1);
	OXTEventQueuePostMouseFocus(m_two, 15, false);
	dispatch_all();
	expect_mouse(m_one, 30, 40);
	expect_click(nil, 0, 0);
	EXPECT_EQ(0, OXTInputGetButtons());
	EXPECT_EQ(0, OXTInputGetModifiers());
	EXPECT_EQ(11u, OXTInputGetEventTime());

	OXTEventQueuePostMouseFocus(m_two, 16, true);
	dispatch_all();
	expect_mouse(m_two, 30, 40);

	// The events of a stack that is deleted go with it
	OXTEventQueuePostMouseFocus(m_one, 17, true);
	OXTEventQueuePostMousePosition(m_one, 18, 0, 5, 6);
	OXTDefaultStackSet(m_two);
	delete m_one;
	m_one = nil;
	dispatch_all();
	expect_mouse(m_two, 30, 40);
}

// the mouseClick takes a click from the queue, with all that comes before it
TEST_F(inputstate, click_from_the_queue)
{
	EXPECT_FALSE(OXTEventQueueGetMouseClick(0));
	OXTEventQueuePostMouseFocus(m_one, 10, true);
	OXTEventQueuePostMousePosition(m_one, 11, 0, 30, 40);
	dispatch_all();

	OXTEventQueuePostMousePress(m_one, 12, 0, kOXTMousePressStateDown, 0);
	EXPECT_FALSE(OXTEventQueueGetMouseClick(0));
	OXTEventQueuePostMousePress(m_one, 13, MS_SHIFT, kOXTMousePressStateUp, 0);
	EXPECT_TRUE(OXTEventQueueGetMouseClick(0));
	EXPECT_FALSE(OXTEventQueueGetMouseClick(0));
	expect_click(m_one, 30, 40);
	EXPECT_EQ(MS_SHIFT, OXTInputGetModifiers());

	// The mouse has moved before the click: it was clicked there
	OXTEventQueuePostMousePosition(m_one, 14, 0, 70, 80);
	OXTEventQueuePostMousePress(m_one, 15, 0, kOXTMousePressStateDown, 0);
	OXTEventQueuePostMousePress(m_one, 16, 0, kOXTMousePressStateUp, 0);
	EXPECT_TRUE(OXTEventQueueGetMouseClick(0));
	expect_click(m_one, 70, 80);
	expect_mouse(m_one, 30, 40);
	EXPECT_FALSE(OXTEventQueueDispatch());
}

// A script that only waits for the mouseClick is told of no event: the one that says that the
// mouse has come into the stack is in the queue still
TEST_F(inputstate, click_from_the_queue_before_the_mouse_is_in_a_stack)
{
	OXTEventQueuePostMouseFocus(m_two, 10, true);
	OXTEventQueuePostMousePosition(m_two, 11, 0, 30, 40);
	OXTEventQueuePostMousePress(m_two, 12, 0, kOXTMousePressStateDown, 0);
	OXTEventQueuePostMousePress(m_two, 13, 0, kOXTMousePressStateUp, 0);
	EXPECT_TRUE(OXTEventQueueGetMouseClick(0));
	expect_click(m_two, 30, 40);
	EXPECT_EQ(nullptr, OXTInputGetMouseStack());
}

// A field selects by lines after the third of three quick clicks
TEST_F(inputstate, third_click_of_a_quick_three)
{
	// (the queue counts on: what comes after the third is no third one)
	const bool t_expected[] = { false, false, true, false, false, false };
	const uint4 t_long_ago = 100000;

	OXTEventQueuePostMouseFocus(m_one, t_long_ago, true);
	OXTEventQueuePostMousePosition(m_one, t_long_ago, 0, 30, 40);
	for (uint4 i = 0; i < 6; i++)
	{
		OXTEventQueuePostMousePress(m_one, t_long_ago + 1 + i * 20, 0, kOXTMousePressStateDown, 0);
		dispatch_all();
		EXPECT_EQ(t_expected[i], OXTInputIsTripleClick()) << "click " << i + 1;
		OXTEventQueuePostMousePress(m_one, t_long_ago + 11 + i * 20, 0, kOXTMousePressStateUp, 0);
		dispatch_all();
		EXPECT_EQ(t_expected[i], OXTInputIsTripleClick()) << "after click " << i + 1;
	}

	// One that comes late is a first one
	OXTEventQueuePostMousePress(m_one, t_long_ago + 50000, 0, kOXTMousePressStateDown, 0);
	dispatch_all();
	EXPECT_FALSE(OXTInputIsTripleClick());
	OXTEventQueuePostMousePress(m_one, t_long_ago + 50001, 0, kOXTMousePressStateUp, 0);
	dispatch_all();
}
