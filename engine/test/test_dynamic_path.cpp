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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "dispatch.h"
#include "globals.h"
#include "mcerror.h"
#include "messagepath.h"
#include "osspec.h"
#include "stack.h"
#include "system.h"
#include "templateobjects.h"
#include "uidc.h"
#include "undolst.h"
#include "util.h"

// The card that a handler went to, and whether the message that is on its way has yet to
// go there (messagepath.h). Which way a message goes then is in the script tests
// (tests/lcs/core/engine/dynamic-path.livecodescript).

namespace
{

class dynamic_path : public ::testing::Test
{
protected:
	MCStack *m_stack = nil;
	MCCard *m_card = nil;

	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		if (MCsystem == nil)
			MCS_preinit();
		X_clear_globals();
		MCundos = new MCUndolist;
		ASSERT_TRUE(MCErrorsInitialize());
		MCscreen = new MCUIDC;
		MCDeletedObjectsSetup();
		MCdispatcher = new MCDispatch;
		MCTemplatesOpen();

		m_stack = new MCStack;
		m_card = new MCCard;
		m_card -> setparent(m_stack);
	}

	void TearDown() override
	{
		delete m_card;
		delete m_stack;
		MCTemplatesClose();
		delete MCdispatcher;
		MCdispatcher = nil;
		MCDeletedObjectsTeardown();
		MCMessagePathFinalize();
		delete MCscreen;
		MCscreen = nil;
		MCErrorsFinalize();
		delete MCundos;
		MCundos = nil;
		MCFinalize();
	}

	void delete_card(void)
	{
		delete m_card;
		m_card = nil;
	}
};

} // namespace

TEST_F(dynamic_path, there_is_none_at_the_start)
{
	EXPECT_EQ(nullptr, MCMessagePathGetDynamicCard());
	EXPECT_FALSE(MCMessagePathIsDynamic());

	// No handler has gone anywhere
	MCMessagePathStart t_start(true);
	EXPECT_FALSE(MCMessagePathIsDynamic());
}

TEST_F(dynamic_path, is_for_what_is_called_or_dispatched)
{
	MCMessagePathSetDynamicCard(m_card);
	EXPECT_EQ(m_card, MCMessagePathGetDynamicCard());
	EXPECT_FALSE(MCMessagePathIsDynamic());
	{
		MCMessagePathStart t_start(true);
		EXPECT_TRUE(MCMessagePathIsDynamic());
	}
	{
		MCMessagePathStart t_start(false);
		EXPECT_FALSE(MCMessagePathIsDynamic());
	}
	EXPECT_FALSE(MCMessagePathIsDynamic());
}

TEST_F(dynamic_path, a_message_in_between_changes_nothing)
{
	MCMessagePathSetDynamicCard(m_card);
	MCMessagePathStart t_start(true);
	{
		MCMessagePathStart t_in_between(false);
		EXPECT_FALSE(MCMessagePathIsDynamic());
		{
			MCMessagePathStart t_one_more(true);
			EXPECT_TRUE(MCMessagePathIsDynamic());
			MCMessagePathEndDynamic();
			EXPECT_FALSE(MCMessagePathIsDynamic());
		}
		EXPECT_FALSE(MCMessagePathIsDynamic());
	}
	EXPECT_TRUE(MCMessagePathIsDynamic());

	// It goes to the card once
	MCMessagePathEndDynamic();
	EXPECT_FALSE(MCMessagePathIsDynamic());
	EXPECT_EQ(m_card, MCMessagePathGetDynamicCard());
}

TEST_F(dynamic_path, ends_with_the_card)
{
	MCMessagePathSetDynamicCard(m_card);
	MCMessagePathStart t_start(true);
	delete_card();
	EXPECT_FALSE(MCMessagePathIsDynamic());
	EXPECT_EQ(nullptr, MCMessagePathGetDynamicCard());
}

// While the debugger has a script, and while a message that waited is handled, what belongs
// to the script that is in the middle of something is put aside
TEST_F(dynamic_path, comes_back_with_the_script)
{
	MCMessagePathSetDynamicCard(m_card);
	MCSaveprops t_props;
	MCU_saveprops(t_props);
	MCU_resetprops(False);
	EXPECT_EQ(nullptr, MCMessagePathGetDynamicCard());
	MCU_restoreprops(t_props);
	EXPECT_EQ(m_card, MCMessagePathGetDynamicCard());
}

// (This read the memory of the card that was gone)
TEST_F(dynamic_path, does_not_come_back_when_the_card_is_gone)
{
	MCMessagePathSetDynamicCard(m_card);
	MCSaveprops t_props;
	MCU_saveprops(t_props);
	MCU_resetprops(False);
	delete_card();
	MCU_restoreprops(t_props);
	EXPECT_EQ(nullptr, MCMessagePathGetDynamicCard());
}
