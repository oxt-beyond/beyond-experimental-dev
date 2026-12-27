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

// OXT-Beyond: how deep handlers can call each other (callstack.h). The addresses
// are those in an array, so a stack can be as full as a test wants.

#include "gtest/gtest.h"

#include "prefix.h"

#include "callstack.h"

namespace
{

const uint32_t kMegabyte = 1024 * 1024;

char s_stack[kMegabyte];

class callstack : public ::testing::Test
{
protected:
	void SetUp() override
	{
		m_size = MCCallStackGetSize();
		m_next_size = MCCallStackGetNextSize();
		MCCallStackInitialize();
		MCCallStackBegin(end());
	}

	void TearDown() override
	{
		MCCallStackSetSize(m_size);
		MCCallStackSetNextSize(m_next_size);
		MCCallStackInitialize();
		// (the tests that call handlers do it from here)
		char t_here;
		MCCallStackBegin(&t_here);
	}

	// Stacks grow towards lower addresses
	static char *end(void)
	{
		return s_stack + sizeof(s_stack);
	}

	static char *with(uint32_t p_taken)
	{
		return end() - p_taken;
	}

private:
	uint32_t m_size;
	uint32_t m_next_size;
};

// Calls itself until the stack is nearly full, and gives how much of it is taken then
size_t fill_stack(const char *p_bottom)
{
	volatile char t_frame[1000];
	t_frame[0] = 0;
	char *t_here = const_cast<char *>(&t_frame[0]);
	size_t t_taken = p_bottom - t_here;
	if (!MCCallStackIsNearlyFull(t_here))
		t_taken = fill_stack(p_bottom);
	// (or this call would take the place of the one before it)
	t_frame[1] = 0;
	return t_taken;
}

TEST_F(callstack, is_measured_from_where_it_begins)
{
	EXPECT_EQ(0u, MCCallStackGetTaken(end()));
	EXPECT_EQ(5000u, MCCallStackGetTaken(with(5000)));

	MCCallStackBegin(with(2000));
	EXPECT_EQ(3000u, MCCallStackGetTaken(with(5000)));
	// (a function that was called before the one that said where it begins)
	EXPECT_EQ(2000u, MCCallStackGetTaken(end()));
}

TEST_F(callstack, handlers_can_go_as_deep_as_the_limit)
{
	EXPECT_EQ(400000u, MCCallStackGetRecursionLimit());
	EXPECT_FALSE(MCHandlersAreTooDeep(with(0)));
	EXPECT_FALSE(MCHandlersAreTooDeep(with(400000)));
	EXPECT_TRUE(MCHandlersAreTooDeep(with(400001)));

	MCCallStackSetRecursionLimit(500000, with(1000));
	EXPECT_EQ(500000u, MCCallStackGetRecursionLimit());
	EXPECT_FALSE(MCHandlersAreTooDeep(with(500000)));
	EXPECT_TRUE(MCHandlersAreTooDeep(with(500001)));

	// What an engine that starts in the same process has
	MCCallStackInitialize();
	EXPECT_EQ(400000u, MCCallStackGetRecursionLimit());
}

TEST_F(callstack, the_limit_leaves_room_where_it_is_set)
{
	MCCallStackSetRecursionLimit(10, with(100000));
	EXPECT_EQ(300000u, MCCallStackGetRecursionLimit());

	MCCallStackSetRecursionLimit(10, with(1000));
#ifdef _WINDOWS
	EXPECT_EQ(65536u, MCCallStackGetRecursionLimit());
#else
	EXPECT_EQ(3000u, MCCallStackGetRecursionLimit());
#endif

	// (Only the engine for Windows knows how large its stack really is)
	MCCallStackSetRecursionLimit(100 * kMegabyte, with(1000));
#ifdef _WINDOWS
	EXPECT_EQ(MCCallStackGetSize() - 65536, MCCallStackGetRecursionLimit());
#else
	EXPECT_EQ(100 * kMegabyte, MCCallStackGetRecursionLimit());
#endif
}

TEST_F(callstack, a_message_can_go_without_the_limit)
{
	{
		MCNoRecursionLimit t_no_limit;
		EXPECT_FALSE(MCHandlersAreTooDeep(with(400001)));
		EXPECT_FALSE(MCHandlersAreTooDeep(s_stack));
		// (the limit is there to be read and set all the same)
		EXPECT_EQ(400000u, MCCallStackGetRecursionLimit());
		{
			MCNoRecursionLimit t_another;
			EXPECT_FALSE(MCHandlersAreTooDeep(with(400001)));
		}
		EXPECT_FALSE(MCHandlersAreTooDeep(with(400001)));
	}
	EXPECT_TRUE(MCHandlersAreTooDeep(with(400001)));
}

TEST_F(callstack, the_next_one_can_have_another_size)
{
	EXPECT_EQ(8 * kMegabyte, MCCallStackGetSize());
	EXPECT_EQ(8 * kMegabyte, MCCallStackGetNextSize());

	MCCallStackSetNextSize(2 * kMegabyte);
	EXPECT_EQ(8 * kMegabyte, MCCallStackGetSize());
	EXPECT_EQ(2 * kMegabyte, MCCallStackGetNextSize());
	EXPECT_EQ(400000u, MCCallStackGetRecursionLimit());

	// The next one can be smaller than was asked for
	MCCallStackSetSize(kMegabyte);
	EXPECT_EQ(kMegabyte, MCCallStackGetSize());
	EXPECT_EQ(kMegabyte, MCCallStackGetNextSize());
	EXPECT_EQ(400000u, MCCallStackGetRecursionLimit());

	// and the limit comes down when it is more than that has
	MCCallStackSetSize(300000);
	EXPECT_EQ(300000u - 65536u, MCCallStackGetRecursionLimit());

	// The sizes are what the process has: an engine that starts in it again
	// has them too
	MCCallStackInitialize();
	EXPECT_EQ(300000u, MCCallStackGetSize());
}

TEST_F(callstack, is_nearly_full_before_it_is)
{
	char t_here;
	MCCallStackBegin(&t_here);
	EXPECT_FALSE(MCCallStackIsNearlyFull(&t_here));

	// It stops, whatever the stack of the tests is like, and not at once
	EXPECT_GT(fill_stack(&t_here), 100000u);
	EXPECT_FALSE(MCCallStackIsNearlyFull(&t_here));

	// (the recursionLimit is for handlers)
	MCCallStackSetRecursionLimit(100, &t_here);
	EXPECT_GT(fill_stack(&t_here), 100000u);
}

TEST_F(callstack, is_never_nearly_full_when_its_end_is_not_known)
{
	// (the array is on no stack that the system knows of)
	EXPECT_FALSE(MCCallStackIsNearlyFull(end()));
	EXPECT_FALSE(MCCallStackIsNearlyFull(with(kMegabyte)));
}

} // namespace
