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

#if !defined(__WINDOWS__)
#include <pthread.h>
#include <stdlib.h>
#else
#include <windows.h>
#endif

namespace
{

const uint32_t kKilobyte = 1024;
const uint32_t kMegabyte = 1024 * 1024;

char s_stack[kMegabyte];

class callstack : public ::testing::Test
{
protected:
	void SetUp() override
	{
		m_size = OXTCallStackGetSize();
		m_next_size = OXTCallStackGetNextSize();
		OXTCallStackInitialize();
		OXTCallStackBegin(end());
	}

	void TearDown() override
	{
		OXTCallStackSetSize(m_size);
		OXTCallStackSetNextSize(m_next_size);
		OXTCallStackInitialize();
		// (the tests that call handlers do it from here)
		char t_here;
		OXTCallStackBegin(&t_here);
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

// Calls itself until the stack is nearly full, or until handlers are too deep, and gives
// how much of it is taken then
typedef bool (*Full)(void *p_here);
const size_t kFrame = 1000;
size_t fill_stack(const char *p_bottom, Full p_full = OXTCallStackIsNearlyFull)
{
	volatile char t_frame[kFrame];
	t_frame[0] = 0;
	char *t_here = const_cast<char *>(&t_frame[0]);
	size_t t_taken = p_bottom - t_here;
	if (!p_full(t_here))
		t_taken = fill_stack(p_bottom, p_full);
	// (or this call would take the place of the one before it)
	t_frame[1] = 0;
	return t_taken;
}

// Calls a function in a thread that has a stack of so many bytes
struct OnAStack
{
	void (*function)(void *);
	void *context;
};

#if defined(__WINDOWS__)
DWORD WINAPI run_on_a_stack(void *p_context)
#else
void *run_on_a_stack(void *p_context)
#endif
{
	OnAStack *self = static_cast<OnAStack *>(p_context);
	self -> function(self -> context);
	return 0;
}

bool call_on_a_stack(size_t p_size, void (*p_function)(void *), void *p_context)
{
	OnAStack t_call = { p_function, p_context };
#if defined(__WINDOWS__)
	HANDLE t_thread = CreateThread(nullptr, p_size, run_on_a_stack, &t_call, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
	if (t_thread == nullptr)
		return false;
	WaitForSingleObject(t_thread, INFINITE);
	CloseHandle(t_thread);
	return true;
#else
	// (In memory of its own. When only the size is asked for, the system can give the thread
	// a larger one that another thread has left: glibc does, up to four times as large)
	void *t_memory = nullptr;
	if (posix_memalign(&t_memory, 64 * kKilobyte, p_size) != 0)
		return false;
	pthread_attr_t t_attributes;
	pthread_t t_thread;
	pthread_attr_init(&t_attributes);
	bool t_called = pthread_attr_setstack(&t_attributes, t_memory, p_size) == 0 &&
		pthread_create(&t_thread, &t_attributes, run_on_a_stack, &t_call) == 0;
	pthread_attr_destroy(&t_attributes);
	t_called = t_called && pthread_join(t_thread, nullptr) == 0;
	free(t_memory);
	return t_called;
#endif
}

// How much of a stack could be taken
struct Taken
{
	bool full_at_once;
	size_t nearly_full;
	size_t too_deep;
	void (*begin)(void *) = OXTCallStackBegin;
};

void measure_stack(void *p_context)
{
	Taken *r_taken = static_cast<Taken *>(p_context);
	char t_here;
	r_taken -> begin(&t_here);
	OXTCallStackSetRecursionLimit(100 * kMegabyte, &t_here);
	r_taken -> full_at_once = OXTCallStackIsNearlyFull(&t_here) || OXTHandlersAreTooDeep(&t_here);
	r_taken -> nearly_full = fill_stack(&t_here);
	r_taken -> too_deep = fill_stack(&t_here, OXTHandlersAreTooDeep);
}

TEST_F(callstack, is_measured_from_where_it_begins)
{
	EXPECT_EQ(0u, OXTCallStackGetTaken(end()));
	EXPECT_EQ(5000u, OXTCallStackGetTaken(with(5000)));

	OXTCallStackBegin(with(2000));
	EXPECT_EQ(3000u, OXTCallStackGetTaken(with(5000)));
	// (a function that was called before the one that said where it begins)
	EXPECT_EQ(2000u, OXTCallStackGetTaken(end()));
}

TEST_F(callstack, handlers_can_go_as_deep_as_the_limit)
{
	EXPECT_EQ(400000u, OXTCallStackGetRecursionLimit());
	EXPECT_FALSE(OXTHandlersAreTooDeep(with(0)));
	EXPECT_FALSE(OXTHandlersAreTooDeep(with(400000)));
	EXPECT_TRUE(OXTHandlersAreTooDeep(with(400001)));

	OXTCallStackSetRecursionLimit(500000, with(1000));
	EXPECT_EQ(500000u, OXTCallStackGetRecursionLimit());
	EXPECT_FALSE(OXTHandlersAreTooDeep(with(500000)));
	EXPECT_TRUE(OXTHandlersAreTooDeep(with(500001)));

	// What an engine that starts in the same process has
	OXTCallStackInitialize();
	EXPECT_EQ(400000u, OXTCallStackGetRecursionLimit());
}

TEST_F(callstack, the_limit_leaves_room_where_it_is_set)
{
	OXTCallStackSetRecursionLimit(10, with(100000));
	EXPECT_EQ(300000u, OXTCallStackGetRecursionLimit());

	OXTCallStackSetRecursionLimit(10, with(1000));
#ifdef _WINDOWS
	EXPECT_EQ(65536u, OXTCallStackGetRecursionLimit());
#else
	EXPECT_EQ(3000u, OXTCallStackGetRecursionLimit());
#endif

	// (Only the engine for Windows knows how large its stack really is)
	OXTCallStackSetRecursionLimit(100 * kMegabyte, with(1000));
#ifdef _WINDOWS
	EXPECT_EQ(OXTCallStackGetSize() - 65536, OXTCallStackGetRecursionLimit());
#else
	EXPECT_EQ(100 * kMegabyte, OXTCallStackGetRecursionLimit());
#endif
}

TEST_F(callstack, a_message_can_go_without_the_limit)
{
	{
		OXTNoRecursionLimit t_no_limit;
		EXPECT_FALSE(OXTHandlersAreTooDeep(with(400001)));
		EXPECT_FALSE(OXTHandlersAreTooDeep(s_stack));
		// (the limit is there to be read and set all the same)
		EXPECT_EQ(400000u, OXTCallStackGetRecursionLimit());
		{
			OXTNoRecursionLimit t_another;
			EXPECT_FALSE(OXTHandlersAreTooDeep(with(400001)));
		}
		EXPECT_FALSE(OXTHandlersAreTooDeep(with(400001)));
	}
	EXPECT_TRUE(OXTHandlersAreTooDeep(with(400001)));
}

TEST_F(callstack, the_next_one_can_have_another_size)
{
	EXPECT_EQ(8 * kMegabyte, OXTCallStackGetSize());
	EXPECT_EQ(8 * kMegabyte, OXTCallStackGetNextSize());

	OXTCallStackSetNextSize(2 * kMegabyte);
	EXPECT_EQ(8 * kMegabyte, OXTCallStackGetSize());
	EXPECT_EQ(2 * kMegabyte, OXTCallStackGetNextSize());
	EXPECT_EQ(400000u, OXTCallStackGetRecursionLimit());

	// The next one can be smaller than was asked for
	OXTCallStackSetSize(kMegabyte);
	EXPECT_EQ(kMegabyte, OXTCallStackGetSize());
	EXPECT_EQ(kMegabyte, OXTCallStackGetNextSize());
	EXPECT_EQ(400000u, OXTCallStackGetRecursionLimit());

	// and the limit comes down when it is more than that has
	OXTCallStackSetSize(300000);
	EXPECT_EQ(300000u - 65536u, OXTCallStackGetRecursionLimit());

	// The sizes are what the process has: an engine that starts in it again
	// has them too
	OXTCallStackInitialize();
	EXPECT_EQ(300000u, OXTCallStackGetSize());
}

TEST_F(callstack, is_nearly_full_before_it_is)
{
	char t_here;
	OXTCallStackBegin(&t_here);
	EXPECT_FALSE(OXTCallStackIsNearlyFull(&t_here));

	// It stops, whatever the stack of the tests is like, and not at once
	EXPECT_GT(fill_stack(&t_here), 100000u);
	EXPECT_FALSE(OXTCallStackIsNearlyFull(&t_here));

	// (the recursionLimit is for handlers)
	OXTCallStackSetRecursionLimit(100, &t_here);
	EXPECT_GT(fill_stack(&t_here), 100000u);
}

// A limit that is as large as the stack, or larger, is none
TEST_F(callstack, handlers_stop_before_the_stack_is_full)
{
	char t_here;
	OXTCallStackBegin(&t_here);
	OXTCallStackSetRecursionLimit(100 * kMegabyte, &t_here);
	EXPECT_FALSE(OXTHandlersAreTooDeep(&t_here));

	// Before what is in a handler is too deep, and not much before that
	size_t t_nearly_full = fill_stack(&t_here);
	size_t t_too_deep = fill_stack(&t_here, OXTHandlersAreTooDeep);
	EXPECT_GT(t_too_deep, 100000u);
	EXPECT_LT(t_too_deep, t_nearly_full);
	EXPECT_LT(t_nearly_full - t_too_deep, 16384u + 3 * kFrame);

	// The debugger's message has some of what is left for the rest
	{
		OXTNoRecursionLimit t_no_limit;
		EXPECT_GT(fill_stack(&t_here), t_nearly_full + 30 * kFrame);
		EXPECT_GT(fill_stack(&t_here, OXTHandlersAreTooDeep), t_nearly_full + 30 * kFrame);
	}
	EXPECT_LT(fill_stack(&t_here), t_nearly_full + 3 * kFrame);
}

TEST_F(callstack, a_small_one_can_be_used_as_well)
{
	const size_t kSizes[] = { 128 * kKilobyte, 256 * kKilobyte, 512 * kKilobyte, kMegabyte, 2 * kMegabyte };
	for (size_t t_size : kSizes)
	{
		// (a thread can have the number of one that has ended, and a stack in its place)
		OXTCallStackBegin(end());

		Taken t_taken = {};
		if (!call_on_a_stack(t_size, measure_stack, &t_taken))
		{
			// (there are systems with pages so large that a stack cannot be so small)
			EXPECT_EQ(128 * kKilobyte, t_size);
			continue;
		}
		SCOPED_TRACE(t_size);
		EXPECT_FALSE(t_taken . full_at_once);
		EXPECT_GT(t_taken . nearly_full, t_size / 2);
		EXPECT_LT(t_taken . nearly_full, t_size);
		EXPECT_GT(t_taken . too_deep, t_size / 2);
		EXPECT_LT(t_taken . too_deep, t_size);
	}
}

// (the main loop says it again at each message, from functions that are more or less deep)
TEST_F(callstack, can_begin_again_and_on_another_one)
{
	for (void (*t_begin)(void *) : { OXTCallStackBegin, OXTCallStackBeginAgain })
	{
		SCOPED_TRACE(t_begin == OXTCallStackBegin ? "begin" : "begin again");

		char t_here;
		t_begin(&t_here);
		size_t t_taken = fill_stack(&t_here);

		char t_there[2000];
		t_begin(t_there);
		EXPECT_EQ(0u, OXTCallStackGetTaken(t_there));
		t_begin(&t_here);
		EXPECT_LT(fill_stack(&t_here), t_taken + 3 * kFrame);
		EXPECT_GT(fill_stack(&t_here) + 3 * kFrame, t_taken);

		Taken t_of_another = {};
		t_of_another . begin = t_begin;
		ASSERT_TRUE(call_on_a_stack(512 * kKilobyte, measure_stack, &t_of_another));
		EXPECT_LT(t_of_another . nearly_full, 512 * kKilobyte);
		EXPECT_GT(t_of_another . nearly_full, 256 * kKilobyte);

		t_begin(&t_here);
		EXPECT_FALSE(OXTCallStackIsNearlyFull(&t_here));
		EXPECT_LT(fill_stack(&t_here), t_taken + 3 * kFrame);
		EXPECT_GT(fill_stack(&t_here) + 3 * kFrame, t_taken);

		// On none that the system knows, and back
		t_begin(end());
		EXPECT_FALSE(OXTCallStackIsNearlyFull(with(kMegabyte)));
		t_begin(&t_here);
		EXPECT_LT(fill_stack(&t_here), t_taken + 3 * kFrame);
	}
}

TEST_F(callstack, is_never_nearly_full_when_its_end_is_not_known)
{
	// (the array is on no stack that the system knows of)
	EXPECT_FALSE(OXTCallStackIsNearlyFull(end()));
	EXPECT_FALSE(OXTCallStackIsNearlyFull(with(kMegabyte)));
}

} // namespace
