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


// When all open stacks are drawn again: the controls that the system draws look otherwise when
// the application goes to the background or comes to the front, and with other colours of the
// desktop (desktop.cpp). And when nothing is: at the ticks of the controls that once moved

#include "gtest/gtest.h"

#include "prefix.h"

// (the engine of a server has no windows, and Linux has code of its own for this)
#if (defined(_MAC_DESKTOP) || defined(_WINDOWS_DESKTOP)) && !defined(MODE_SERVER)

#include "engine_with_objects.h"
#include "actions.h"
#include "button.h"
#include "mcstring.h"
#include "scrolbar.h"
#include "stacklst.h"
#include "util.h"

extern void MCPlatformHandleSystemAppearanceChanged(void);
#if defined(_MAC_DESKTOP)
extern void MCPlatformHandleApplicationSuspend(void);
extern void MCPlatformHandleApplicationResume(void);
#endif

////////////////////////////////////////////////////////////////////////////////

namespace
{

// A stack that is open as far as drawing it is concerned: it has a card, a size and no window
class OpenStack: public MCStack
{
public:
	void open_with(MCCard *p_card)
	{
		cards = curcard = p_card;
		rect = m_view_rect = m_view_stack_visible_rect = MCU_make_rect(0, 0, 200, 100);
		opened = 1;
	}

	void close_again(void)
	{
		opened = 0;
	}

	// Whether it is to be drawn again, once
	bool take_redraw(void)
	{
		bool t_redraw;
		t_redraw = m_view_need_redraw;
		m_view_need_redraw = false;
		return t_redraw;
	}
};

#if defined(_MAC_DESKTOP)
// A control that is open on the card of such a stack
template<class Control> class OpenControl: public Control
{
public:
	OpenControl(MCCard *p_card, uint4 p_flags, uint4 p_state)
	{
		this -> parent = p_card;
		this -> flags |= p_flags;
		this -> state |= p_state;
		this -> rect = MCU_make_rect(10, 10, 100, 20);
		this -> opened = 1;
	}

	~OpenControl(void)
	{
		this -> opened = 0;
	}
};
#endif

} // namespace

class DesktopApplication: public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		m_message = MCM_system_appearance_changed;
		MCM_system_appearance_changed = MCNAME("systemAppearanceChanged");
		MCstacks = new MCStacklist(true);
		for (OpenStack *&t_stack : m_stacks)
		{
			t_stack = new OpenStack;
			t_stack -> open_with(make_card(t_stack, "C"));
			MCstacks -> add(t_stack);
		}
		MCdefaultstackptr = m_stacks[0];
	}

	void TearDown() override
	{
		// (what is to be drawn again after a statement, while there are stacks)
		MCActionsRunAll();
		for (OpenStack *t_stack : m_stacks)
		{
			MCstacks -> remove(t_stack);
			t_stack -> close_again();
			delete t_stack;
		}
		delete MCstacks;
		MCstacks = nil;
		MCM_system_appearance_changed = m_message;
		EngineWithObjects::TearDown();
	}

	// That each of the stacks is to be drawn again, once
	void expect_redraw(void)
	{
		for (OpenStack *t_stack : m_stacks)
		{
			EXPECT_TRUE(t_stack -> take_redraw());
			EXPECT_FALSE(t_stack -> take_redraw());
		}
	}

	OpenStack *m_stacks[3];

private:
	MCNameRef m_message;
};

////////////////////////////////////////////////////////////////////////////////

TEST_F(DesktopApplication, OtherColoursOfTheDesktop)
{
	MCPlatformHandleSystemAppearanceChanged();
	expect_redraw();
}

#if defined(_MAC_DESKTOP)
TEST_F(DesktopApplication, GoesToTheBackgroundAndComesBack)
{
	// (there is no script here for the messages about it)
	MCdefaultstackptr = nil;

	MCPlatformHandleApplicationResume();
	EXPECT_TRUE(MCUIDC::isapplicationactive());
	expect_redraw();

	// The name of a default button is white on the accent colour until then
	MCPlatformHandleApplicationSuspend();
	EXPECT_FALSE(MCUIDC::isapplicationactive());
	expect_redraw();
}

TEST_F(DesktopApplication, ComesToTheFrontBeforeThereAreStacks)
{
	MCStacklist *t_stacks;
	t_stacks = MCstacks;
	MCstacks = nil;
	MCdefaultstackptr = nil;

	MCPlatformHandleApplicationResume();
	EXPECT_TRUE(MCUIDC::isapplicationactive());
	MCPlatformHandleApplicationSuspend();
	EXPECT_FALSE(MCUIDC::isapplicationactive());

	MCstacks = t_stacks;
}

////////////////////////////////////////////////////////////////////////////////

// The names that the timers of buttons and scrollbars know
class ControlsThatTick: public DesktopApplication
{
protected:
	void SetUp() override
	{
		DesktopApplication::SetUp();
		m_names[0] = MCM_internal;
		m_names[1] = MCM_internal2;
		m_names[2] = MCM_internal3;
		MCM_internal = MCNAME("internal");
		MCM_internal2 = MCNAME("internal2");
		MCM_internal3 = MCNAME("internal3");
	}

	void TearDown() override
	{
		MCM_internal = m_names[0];
		MCM_internal2 = m_names[1];
		MCM_internal3 = m_names[2];
		DesktopApplication::TearDown();
	}

	MCNameRef m_names[3];
};

// Each tick ends a "wait for messages", so they go on while the control can be seen, but the
// control is not drawn for them
static void expect_ticks(OpenStack *p_stack, MCControl& p_control, MCNameRef p_message)
{
	/* UNCHECKED */ p_stack -> take_redraw();

	p_control . timer(p_message, nil);
	EXPECT_TRUE(MCscreen -> hasmessages());
	EXPECT_FALSE(p_stack -> take_redraw());

	// In a minimized stack they stop, until the control is drawn again
	MCscreen -> cancelmessageobject(&p_control, nil);
	p_stack -> setstate(True, CS_ICONIC);
	p_control . timer(p_message, nil);
	EXPECT_FALSE(MCscreen -> hasmessages());
	EXPECT_TRUE(p_stack -> take_redraw());
	p_stack -> setstate(False, CS_ICONIC);

	// And nothing is left of them when it is hidden
	p_control . setflag(False, F_VISIBLE);
	p_control . timer(p_message, nil);
	EXPECT_FALSE(MCscreen -> hasmessages());
	EXPECT_FALSE(p_stack -> take_redraw());
	p_control . setflag(True, F_VISIBLE);
}

static void expect_no_ticks(OpenStack *p_stack, MCControl& p_control, MCNameRef p_message)
{
	/* UNCHECKED */ p_stack -> take_redraw();
	p_control . timer(p_message, nil);
	EXPECT_FALSE(MCscreen -> hasmessages());
	EXPECT_FALSE(p_stack -> take_redraw());
}

TEST_F(ControlsThatTick, ADefaultButtonTicksAndIsNotDrawn)
{
	OpenControl<MCButton> t_button(m_stacks[0] -> getcurcard(), 0, CS_SHOW_DEFAULT);
	expect_ticks(m_stacks[0], t_button, MCM_internal);

	t_button . setflag(True, F_DISABLED);
	expect_no_ticks(m_stacks[0], t_button, MCM_internal);

	OpenControl<MCButton> t_other(m_stacks[0] -> getcurcard(), 0, 0);
	expect_no_ticks(m_stacks[0], t_other, MCM_internal);
}

TEST_F(ControlsThatTick, AProgressBarTicksAndIsNotDrawn)
{
	OpenControl<MCScrollbar> t_bar(m_stacks[0] -> getcurcard(), F_PROGRESS, 0);
	expect_ticks(m_stacks[0], t_bar, MCM_internal3);

	OpenControl<MCScrollbar> t_other(m_stacks[0] -> getcurcard(), 0, 0);
	expect_no_ticks(m_stacks[0], t_other, MCM_internal3);
}
#endif

#endif
