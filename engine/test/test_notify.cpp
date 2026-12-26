/* Copyright (C) 2026 OpenXTalk-Beyond contributors

This file is part of OpenXTalk-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

#include "gtest/gtest.h"

#include "prefix.h"

#include "foundation-system.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "globals.h"
#include "notify.h"
#include "system.h"
#include "uidc.h"

#include <atomic>
#include <chrono>
#include <thread>

////////////////////////////////////////////////////////////////////////////////

// What wakes the engine when it waits (notify.h): another thread that has
// something for it, and what asks it to look at its events. MCS_poll is where an
// engine without windows sleeps meanwhile.

#if defined(FEATURE_NOTIFY)

#if defined(TARGET_PLATFORM_LINUX)
// (the wait asks GLib, too, which the engine loads when it starts)
extern "C" void initialise_required_weak_link_glib();
#endif

namespace
{

typedef std::chrono::steady_clock Clock;

// A wait that nothing ends is this long, and one that something ends is over
// before half of it, on a computer that is busy too
const double kLongWait = 10;

class wake_up : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		ASSERT_TRUE(MCSInitialize());
		if (MCsystem == nil)
			MCS_preinit();
#if defined(TARGET_PLATFORM_LINUX)
		initialise_required_weak_link_glib();
#endif

		// With windows a Mac wakes the application, and there is none here
		m_no_ui = MCnoui;
		MCnoui = True;
		m_screen = MCscreen;
		// (The screen makes the queue of notifications and takes it away again)
		MCscreen = new (nothrow) MCUIDC;
		m_count = 0;
		// (GLib wakes itself once when it starts, that of Ubuntu 20.04 does)
		turn(0);
	}

	void TearDown() override
	{
		delete MCscreen;
		MCscreen = m_screen;
		MCnoui = m_no_ui;
		MCSFinalize();
		MCFinalize();
	}

	// What the engine does in each turn of a wait: it looks what there is to do,
	// and sleeps
	double turn(double p_wait)
	{
		MCNotifyDispatch(true);
		Clock::time_point t_start = Clock::now();
		MCS_poll(p_wait, 0);
		return seconds_since(t_start);
	}

	static double seconds_since(Clock::time_point p_start)
	{
		return std::chrono::duration<double>(Clock::now() - p_start).count();
	}

	void push(void)
	{
		MCNotifyPush([](void *p_self) { static_cast<wake_up *>(p_self)->m_count++; }, this, false, false);
	}

	// How long a wait takes that another thread ends with a notification
	double wait_for_a_push(void)
	{
		int t_before = m_count;
		std::thread t_thread([this]
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
			push();
		});
		double t_time = turn(kLongWait);
		t_thread.join();
		MCNotifyDispatch(true);
		EXPECT_EQ(m_count, t_before + 1);
		return t_time;
	}

	std::atomic<int> m_count;

private:
	Boolean m_no_ui;
	MCUIDC *m_screen;
};

}

TEST_F(wake_up, nothing_ends_a_wait)
{
	EXPECT_GE(turn(0.2), 0.15);
}

TEST_F(wake_up, a_notification_ends_a_wait)
{
	for (int i = 0; i < 3; i++)
		EXPECT_LT(wait_for_a_push(), kLongWait / 2);
}

TEST_F(wake_up, a_notification_before_the_wait_ends_it)
{
	for (int i = 0; i < 3; i++)
	{
		MCNotifyDispatch(true);
		push();
		Clock::time_point t_start = Clock::now();
		MCS_poll(kLongWait, 0);
		EXPECT_LT(seconds_since(t_start), kLongWait / 2);
	}
}

// As for an event that the engine has posted for itself (MCscreen->pingwait). There
// is no notification then, and so nothing said that the engine had been woken: what
// another thread had for it next did not wake it.
TEST_F(wake_up, a_notification_ends_a_wait_after_a_ping)
{
	for (int i = 0; i < 3; i++)
	{
		MCNotifyPing(false);
		EXPECT_LT(turn(kLongWait), kLongWait / 2);
		EXPECT_LT(wait_for_a_push(), kLongWait / 2);
	}
}

TEST_F(wake_up, a_ping_ends_a_wait_after_a_ping)
{
	for (int i = 0; i < 3; i++)
	{
		MCNotifyPing(false);
		EXPECT_LT(turn(kLongWait), kLongWait / 2);
	}
}

// A script that never sleeps, as it waits for no time at all, takes what another
// thread has for it all the same. The pipe that wakes the engine was full after
// 65,536 of them, and the other thread stood still in the next.
TEST_F(wake_up, an_engine_that_does_not_sleep_does_not_stop_the_other_thread)
{
	// (static, or Visual C++ wants the thread to capture it)
	static const int kMany = 70000;
	std::atomic<bool> t_stop(false);
	std::thread t_thread([this, &t_stop]
	{
		for (int i = 0; i < kMany && !t_stop; i++)
		{
			push();
			while (m_count <= i && !t_stop)
				std::this_thread::yield();
		}
	});

	int t_last = 0;
	Clock::time_point t_when = Clock::now();
	while (m_count < kMany && seconds_since(t_when) < kLongWait)
	{
		MCNotifyDispatch(true);
		if (m_count != t_last)
		{
			t_last = m_count;
			t_when = Clock::now();
		}
	}
	EXPECT_EQ(m_count, kMany);

	// (so that a thread that stands still can go on, and end)
	t_stop = true;
	Clock::time_point t_start = Clock::now();
	int t_turns = 0;
	while (seconds_since(t_start) < 0.3)
	{
		turn(0.3);
		t_turns++;
	}
	t_thread.join();

	// Then the engine sleeps again, and is not woken once more for each
	EXPECT_LT(t_turns, 100);
	EXPECT_LT(wait_for_a_push(), kLongWait / 2);
}

#endif
