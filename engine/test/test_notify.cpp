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

#include "clock.h"
#include "globals.h"
#include "notify.h"
#include "startup.h"
#include "system.h"
#include "uidc.h"
#include "wakeup.h"

#include <atomic>
#include <chrono>
#include <thread>

#if defined(__linux__)
#include <dlfcn.h>
#include <fcntl.h>
#include <malloc.h>
#include <unistd.h>
#endif

////////////////////////////////////////////////////////////////////////////////

// What wakes the engine when it waits (wakeup.h): another thread that has
// something for it (notify.h), and what asks it to look at its events. OXTS_poll is
// where an engine without windows sleeps meanwhile.

#if defined(FEATURE_NOTIFY)

#if defined(_LINUX)
// (the wait asks GLib, too, which the engine loads when it starts)
extern "C" void initialise_required_weak_link_glib();
#endif

namespace
{

typedef std::chrono::steady_clock Clock;

// A wait that nothing ends is this long, and one that something ends is over
// before half of it, on a computer that is busy too
const double kLongWait = 10;

// The engine's own clock, which counts how often the engine sleeps
class CountingClock : public OXTSystemClock
{
public:
	bool Wait(double p_duration, int p_descriptor) override
	{
		sleeps++;
		return OXTSystemClock::Wait(p_duration, p_descriptor);
	}

	int sleeps = 0;
};

class wake_up : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		ASSERT_TRUE(OXTSInitialize());
		if (OXTsystem == nil)
			OXTS_preinit();
#if defined(_LINUX)
		initialise_required_weak_link_glib();
#endif

		// With windows a Mac wakes the application, and there is none here
		m_has_ui = OXTStartupHasUI();
		OXTStartupSetHasUI(false);
		m_screen = OXTscreen;
		// (The screen makes the queue of notifications and takes it away again)
		OXTScreenReplace(new (nothrow) OXTUIDC);
		m_count = 0;
		// (GLib wakes itself once when it starts, that of Ubuntu 20.04 does)
		turn(0);
	}

	void TearDown() override
	{
		delete OXTscreen;
		OXTScreenReplace(m_screen);
		OXTStartupSetHasUI(m_has_ui);
		OXTSFinalize();
		OXTFinalize();
	}

	// What the engine does in each turn of a wait: it looks what there is to do,
	// and sleeps
	double turn(double p_wait)
	{
		OXTNotifyDispatch(true);
		Clock::time_point t_start = Clock::now();
		OXTS_poll(p_wait, -1);
		return seconds_since(t_start);
	}

	static double seconds_since(Clock::time_point p_start)
	{
		return std::chrono::duration<double>(Clock::now() - p_start).count();
	}

	void push(void)
	{
		OXTNotifyPush([](void *p_self) { static_cast<wake_up *>(p_self)->m_count++; }, this, false, false);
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
		OXTNotifyDispatch(true);
		EXPECT_EQ(m_count, t_before + 1);
		return t_time;
	}

	// How often the engine sleeps in a "wait" of p_seconds
	int sleeps_in_a_wait(double p_seconds)
	{
		CountingClock t_clock;
		OXTscreen->setclock(&t_clock);
		Clock::time_point t_start = Clock::now();
		EXPECT_FALSE(OXTscreen->wait(p_seconds, False, False));
		EXPECT_GE(seconds_since(t_start), p_seconds - 0.05);
		OXTscreen->setclock(nullptr);
		return t_clock.sleeps;
	}

	std::atomic<int> m_count;

private:
	bool m_has_ui;
	OXTUIDC *m_screen;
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
		OXTNotifyDispatch(true);
		push();
		Clock::time_point t_start = Clock::now();
		OXTS_poll(kLongWait, -1);
		EXPECT_LT(seconds_since(t_start), kLongWait / 2);
	}
}

// As for an event that the engine has posted for itself (OXTscreen->pingwait). There
// is no notification then, and so nothing said that the engine had been woken: what
// another thread had for it next did not wake it.
TEST_F(wake_up, a_notification_ends_a_wait_after_a_ping)
{
	for (int i = 0; i < 3; i++)
	{
		OXTWakeUp();
		EXPECT_LT(turn(kLongWait), kLongWait / 2);
		EXPECT_LT(wait_for_a_push(), kLongWait / 2);
	}
}

TEST_F(wake_up, a_ping_ends_a_wait_after_a_ping)
{
	for (int i = 0; i < 3; i++)
	{
		OXTWakeUp();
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
		OXTNotifyDispatch(true);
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

// (The engine of a server never slept on Windows)
TEST_F(wake_up, an_engine_that_waits_sleeps_until_its_time_is_over)
{
	EXPECT_LT(sleeps_in_a_wait(0.3), 30);
}

#if defined(_LINUX_DESKTOP)
// A source of GLib that has nothing to do, and wants to be looked at again at once,
// every time. That of Chromium's message loop is like that, from the first browser of
// a stack on until the engine quits: the engine did not sleep any more, and was busy
// all the time.
TEST_F(wake_up, an_engine_sleeps_beside_a_source_that_is_never_ready)
{
	// (GLib's GSource and GSourceFuncs. The engine does not make sources itself)
	struct SourceFuncs
	{
		int (*prepare)(void *, int *);
		int (*check)(void *);
		int (*dispatch)(void *, void *, void *);
		void *finalize, *closure_callback, *closure_marshal;
	};
	static SourceFuncs s_funcs = {
		[](void *, int *r_timeout) { *r_timeout = 0; return 0; },
		[](void *) { return 0; },
		[](void *, void *, void *) { return 1; },
		nullptr, nullptr, nullptr};
	void *t_glib = dlopen("libglib-2.0.so.0", RTLD_LAZY);
	ASSERT_TRUE(t_glib != nullptr);
	auto t_new = reinterpret_cast<void *(*)(SourceFuncs *, unsigned int)>(dlsym(t_glib, "g_source_new"));
	auto t_attach = reinterpret_cast<unsigned int (*)(void *, void *)>(dlsym(t_glib, "g_source_attach"));
	auto t_destroy = reinterpret_cast<void (*)(void *)>(dlsym(t_glib, "g_source_destroy"));
	auto t_unref = reinterpret_cast<void (*)(void *)>(dlsym(t_glib, "g_source_unref"));
	ASSERT_TRUE(t_new != nullptr && t_attach != nullptr && t_destroy != nullptr && t_unref != nullptr);

	// (as large as GLib's own on every system)
	void *t_source = t_new(&s_funcs, 256);
	t_attach(t_source, nullptr);
	turn(0);

	// It looks at the source as often as it runs Chromium's loop, which is every 10
	// milliseconds, and something else still wakes it
	EXPECT_LT(sleeps_in_a_wait(0.3), 60);
	EXPECT_GE(sleeps_in_a_wait(0.3), 5);
	for (int i = 0; i < 3; i++)
		EXPECT_LT(wait_for_a_push(), 0.5);

	t_destroy(t_source);
	t_unref(t_source);
	dlclose(t_glib);
}
#endif

#if defined(_LINUX) && defined(__GLIBC__)
// What the main thread has from malloc()
static size_t memory_in_use(void)
{
#if __GLIBC_PREREQ(2, 33)
	return size_t(mallinfo2().uordblks);
#else
	return size_t(mallinfo().uordblks);
#endif
}

// (An engine that runs for days waits many million times)
TEST_F(wake_up, a_wait_keeps_no_memory)
{
	turn(0);
	size_t t_before = memory_in_use();
	for (int i = 0; i < 1000; i++)
		turn(0);
	EXPECT_LE(memory_in_use(), t_before);
}
#endif

#if defined(_LINUX)
// That of a service, or of a program that runs at a set time, is at its end from the
// start. The engine of a server looked there in every wait, and never slept.
TEST_F(wake_up, an_engine_sleeps_when_its_standard_input_is_at_its_end)
{
	int t_input = dup(STDIN_FILENO);
	int t_nothing = open("/dev/null", O_RDONLY);
	ASSERT_NE(t_nothing, -1);
	ASSERT_EQ(dup2(t_nothing, STDIN_FILENO), STDIN_FILENO);
	close(t_nothing);
	OXTStartupSetHasUI(true);

	EXPECT_LT(sleeps_in_a_wait(0.3), 30);
#if defined(MODE_SERVER)
	// A script's "wait for messages" is over then, though, as it was in LiveCode, and
	// no other wait. (Nothing is dispatched here, which needs all of a running engine)
	Clock::time_point t_start = Clock::now();
	EXPECT_FALSE(OXTscreen->waitforscript(kLongWait, False, True));
	EXPECT_LT(seconds_since(t_start), kLongWait / 2);

	t_start = Clock::now();
	EXPECT_FALSE(OXTscreen->wait(0.3, False, True));
	EXPECT_GT(seconds_since(t_start), 0.25);
#endif

	if (t_input != -1)
	{
		dup2(t_input, STDIN_FILENO);
		close(t_input);
	}
	else
		close(STDIN_FILENO);
}
#endif

#endif
