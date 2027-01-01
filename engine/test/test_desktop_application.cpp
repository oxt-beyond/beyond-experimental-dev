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
#include "oxtstring.h"
#include "scriptresult.h"
#include "scrolbar.h"
#include "stacklst.h"
#include "util.h"
#include "currentstacks.h"

extern void OXTPlatformHandleSystemAppearanceChanged(void);
#if defined(_MAC_DESKTOP)
extern void OXTPlatformHandleApplicationSuspend(void);
extern void OXTPlatformHandleApplicationResume(void);
#endif

////////////////////////////////////////////////////////////////////////////////

namespace
{

// A stack that is open as far as drawing it is concerned: it has a card, a size and no window
class OpenStack: public OXTStack
{
public:
	void open_with(OXTCard *p_card)
	{
		cards = curcard = p_card;
		rect = m_view_rect = m_view_stack_visible_rect = OXTU_make_rect(0, 0, 200, 100);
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
	OpenControl(OXTCard *p_card, uint4 p_flags, uint4 p_state)
	{
		this -> parent = p_card;
		this -> flags |= p_flags;
		this -> state |= p_state;
		this -> rect = OXTU_make_rect(10, 10, 100, 20);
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
		m_message = OXTM_system_appearance_changed;
		OXTM_system_appearance_changed = OXTNAME("systemAppearanceChanged");
		// (a Mac sets a script's result aside while it draws)
		ASSERT_TRUE(OXTScriptResultInitialize());
		OXTOpenStacksInitialize();
		for (OpenStack *&t_stack : m_stacks)
		{
			t_stack = new OpenStack;
			t_stack -> open_with(make_card(t_stack, "C"));
			OXTOpenStacksAdd(t_stack);
		}
		OXTDefaultStackSet(m_stacks[0]);
	}

	void TearDown() override
	{
		// (what is to be drawn again after a statement, while there are stacks)
		OXTActionsRunAll();
		for (OpenStack *t_stack : m_stacks)
		{
			OXTOpenStacksRemove(t_stack);
			t_stack -> close_again();
			delete t_stack;
		}
		OXTOpenStacksFinalize();
		OXTM_system_appearance_changed = m_message;
		OXTScriptResultFinalize();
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
	OXTNameRef m_message;
};

////////////////////////////////////////////////////////////////////////////////

TEST_F(DesktopApplication, OtherColoursOfTheDesktop)
{
	OXTPlatformHandleSystemAppearanceChanged();
	expect_redraw();
}

#if defined(_MAC_DESKTOP)
TEST_F(DesktopApplication, GoesToTheBackgroundAndComesBack)
{
	// (there is no script here for the messages about it)
	OXTDefaultStackSet(nil);

	OXTPlatformHandleApplicationResume();
	EXPECT_TRUE(OXTUIDC::isapplicationactive());
	expect_redraw();

	// The name of a default button is white on the accent colour until then
	OXTPlatformHandleApplicationSuspend();
	EXPECT_FALSE(OXTUIDC::isapplicationactive());
	expect_redraw();
}

TEST_F(DesktopApplication, ComesToTheFrontBeforeThereAreStacks)
{
	for (OpenStack *t_stack : m_stacks)
		OXTOpenStacksRemove(t_stack);
	OXTDefaultStackSet(nil);

	OXTPlatformHandleApplicationResume();
	EXPECT_TRUE(OXTUIDC::isapplicationactive());
	OXTPlatformHandleApplicationSuspend();
	EXPECT_FALSE(OXTUIDC::isapplicationactive());

	for (OpenStack *t_stack : m_stacks)
		OXTOpenStacksAdd(t_stack);
}

////////////////////////////////////////////////////////////////////////////////

// The names that the timers of buttons and scrollbars know
class ControlsThatTick: public DesktopApplication
{
protected:
	void SetUp() override
	{
		DesktopApplication::SetUp();
		m_names[0] = OXTM_internal;
		m_names[1] = OXTM_internal2;
		m_names[2] = OXTM_internal3;
		OXTM_internal = OXTNAME("internal");
		OXTM_internal2 = OXTNAME("internal2");
		OXTM_internal3 = OXTNAME("internal3");
	}

	void TearDown() override
	{
		OXTM_internal = m_names[0];
		OXTM_internal2 = m_names[1];
		OXTM_internal3 = m_names[2];
		DesktopApplication::TearDown();
	}

	OXTNameRef m_names[3];
};

// Each tick ends a "wait for messages", so they go on while the control can be seen, but the
// control is not drawn for them
static void expect_ticks(OpenStack *p_stack, OXTControl& p_control, OXTNameRef p_message)
{
	// (Nothing of before counts)
	p_stack -> take_redraw();

	p_control . timer(p_message, nil);
	EXPECT_TRUE(OXTscreen -> hasmessages());
	EXPECT_FALSE(p_stack -> take_redraw());

	// In a minimized stack they stop, until the control is drawn again
	OXTscreen -> cancelmessageobject(&p_control, nil);
	p_stack -> setstate(True, CS_ICONIC);
	p_control . timer(p_message, nil);
	EXPECT_FALSE(OXTscreen -> hasmessages());
	EXPECT_TRUE(p_stack -> take_redraw());
	p_stack -> setstate(False, CS_ICONIC);

	// And nothing is left of them when it is hidden
	p_control . setflag(False, F_VISIBLE);
	p_control . timer(p_message, nil);
	EXPECT_FALSE(OXTscreen -> hasmessages());
	EXPECT_FALSE(p_stack -> take_redraw());
	p_control . setflag(True, F_VISIBLE);
}

static void expect_no_ticks(OpenStack *p_stack, OXTControl& p_control, OXTNameRef p_message)
{
	// (Nothing of before counts)
	p_stack -> take_redraw();
	p_control . timer(p_message, nil);
	EXPECT_FALSE(OXTscreen -> hasmessages());
	EXPECT_FALSE(p_stack -> take_redraw());
}

TEST_F(ControlsThatTick, ADefaultButtonTicksAndIsNotDrawn)
{
	OpenControl<OXTButton> t_button(m_stacks[0] -> getcurcard(), 0, CS_SHOW_DEFAULT);
	expect_ticks(m_stacks[0], t_button, OXTM_internal);

	t_button . setflag(True, F_DISABLED);
	expect_no_ticks(m_stacks[0], t_button, OXTM_internal);

	OpenControl<OXTButton> t_other(m_stacks[0] -> getcurcard(), 0, 0);
	expect_no_ticks(m_stacks[0], t_other, OXTM_internal);
}

TEST_F(ControlsThatTick, AProgressBarTicksAndIsNotDrawn)
{
	OpenControl<OXTScrollbar> t_bar(m_stacks[0] -> getcurcard(), F_PROGRESS, 0);
	expect_ticks(m_stacks[0], t_bar, OXTM_internal3);

	OpenControl<OXTScrollbar> t_other(m_stacks[0] -> getcurcard(), 0, 0);
	expect_no_ticks(m_stacks[0], t_other, OXTM_internal3);
}
#endif

#endif
