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
#include "osspec.h"

#include "globals.h"
#include "scriptresult.h"
#include "object.h"
#include "graphics_util.h"
#include "interface-settings.h"
#include "param.h"
#include "startup.h"
#include "system.h"
#include "undolst.h"
#include "util.h"
#include "variable.h"

#include "clock.h"
#include "notify.h"
#include "uidc.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// What the engine does with time: the pending messages ("send ... in", idle,
// the engine's own timers), a wait, and the moves (uidc.cpp). They go by an
// OXTClock (clock.h); here it is one that moves only when a wait sleeps, by
// what the wait asked to sleep, so each test says to the second what is done
// when, and takes no time.
//
// These hold what the engine did before it had such a clock: the order and
// the times below are what scripts have always seen. Each time is a whole
// number of 1/64 seconds, so none of the sums is rounded.

namespace
{

// 14 November 2023, about: a time as large as the engine's are, which leaves
// a double no more digits than it has there
const double kStart = 1700000000.0;

class FakeClock : public OXTClock
{
public:
	double now = kStart;
	// Every sleep, as it was asked for
	std::vector<double> waits;

	double Now(void) override
	{
		return now;
	}

	bool Wait(double p_duration, int) override
	{
		waits.push_back(p_duration);
		if (m_wake != nullptr && now + p_duration >= m_wake_at)
		{
			// Something of the machine's comes in, and wakes the wait
			now = m_wake_at;
			std::function<void(void)> t_wake;
			std::swap(t_wake, m_wake);
			t_wake();
			return true;
		}
		now += p_duration;
		return false;
	}

	// What comes in while a wait sleeps, and when
	void wake_at(double p_time, std::function<void(void)> p_wake)
	{
		m_wake_at = kStart + p_time;
		m_wake = p_wake;
	}

private:
	double m_wake_at = 0;
	std::function<void(void)> m_wake;
};

// An object that writes down what it is sent, and when
class Listener : public OXTObject
{
public:
	Listener(FakeClock& p_clock, std::vector<std::string>& p_log)
		: m_clock(p_clock), m_log(p_log)
	{
	}

	bool visit_self(OXTObjectVisitor *) override
	{
		return true;
	}

	void timer(OXTNameRef p_message, OXTParameter *) override
	{
		char t_line[128];
		snprintf(t_line, sizeof(t_line), "%s at %g", OXTStringGetCString(OXTNameGetString(p_message)), m_clock.now - kStart);
		m_log.push_back(t_line);
		m_clock.now += m_takes;
		if (m_then != nullptr)
		{
			OXTNameRef t_then = m_then;
			m_then = nullptr;
			OXTscreen->addmessage(this, t_then, OXTscreen->clocktime(), nullptr);
		}
	}

	// How long its handler runs
	void takes(double p_time)
	{
		m_takes = p_time;
	}

	// What its handler sends, in 0 seconds
	void then_sends(OXTNameRef p_message)
	{
		m_then = p_message;
	}

private:
	FakeClock& m_clock;
	std::vector<std::string>& m_log;
	double m_takes = 0;
	OXTNameRef m_then = nullptr;
};

typedef std::vector<std::string> Log;
typedef std::vector<double> Times;

class pending_messages : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());

		// The parts of a running engine that an object and the pending
		// messages reach. The system's is the engine's own, which an object
		// that goes away asks for the time; no test goes by it.
		if (OXTsystem == nil)
			OXTS_preinit();
		m_screen = OXTscreen;
		m_idle = OXTM_idle;
		m_idle_rate = OXTInterfaceRateSettings() . idle_rate;
		OXTUndoInitialize();
		ASSERT_TRUE(OXTScriptResultInitialize());
		OXTM_idle = OXTNAME("idle");
		OXTInterfaceChangeIdleRate(250);
		OXTDeletedObjectsSetup();

		m_dc = new OXTUIDC;
		m_dc->setclock(&m_clock);
		OXTScreenReplace(m_dc);
		m_object = new Listener(m_clock, m_log);
	}

	void TearDown() override
	{
		delete m_object;
		OXTDeletedObjectsTeardown();
		delete m_dc;
		OXTScriptResultFinalize();
		OXTUndoFinalize();
		OXTScreenReplace(m_screen);
		OXTM_idle = m_idle;
		OXTInterfaceChangeIdleRate(m_idle_rate);
		OXTFinalize();
	}

	// "send <name> to me in <delay> seconds"
	bool send(const char *p_name, double p_delay)
	{
		OXTNewAutoNameRef t_name;
		return OXTNameCreateWithNativeChars((const char_t *)p_name, OXTCStringLength(p_name), &t_name) &&
		       m_dc->addusermessage(m_object, *t_name, m_dc->clocktime() + p_delay, nullptr);
	}

	uint32_t sent_id(void)
	{
		// (the result, as the script gets it)
		OXTValueRef t_id = OXTScriptResultGet();
		return OXTValueGetTypeCode(t_id) != kOXTValueTypeCodeString ? 0 :
		       uint32_t(atoi(OXTStringGetCString(static_cast<OXTStringRef>(t_id))));
	}

	FakeClock m_clock;
	Log m_log;
	OXTUIDC *m_dc = nullptr;
	Listener *m_object = nullptr;

private:
	OXTUIDC *m_screen;
	OXTNameRef m_idle;
	int m_idle_rate;
};

} // namespace

TEST_F(pending_messages, a_wait_lasts_its_time)
{
	EXPECT_FALSE(m_dc->wait(2.5, False, False));
	EXPECT_EQ(m_clock.now, kStart + 2.5);
	// ...in one sleep: nothing else was to be done
	EXPECT_EQ(m_clock.waits, Times({2.5}));
}

TEST_F(pending_messages, a_wait_of_no_time_or_less_does_not_sleep)
{
	EXPECT_FALSE(m_dc->wait(0, True, False));
	EXPECT_FALSE(m_dc->wait(-3, True, False));
	EXPECT_EQ(m_clock.now, kStart);
	EXPECT_EQ(m_clock.waits, Times());
}

TEST_F(pending_messages, messages_come_in_order_of_their_time)
{
	ASSERT_TRUE(send("third", 3));
	ASSERT_TRUE(send("first", 1));
	ASSERT_TRUE(send("second", 1.5));
	EXPECT_FALSE(m_dc->wait(4, True, False));
	EXPECT_EQ(m_log, Log({"first at 1", "second at 1.5", "third at 3"}));
	EXPECT_EQ(m_clock.now, kStart + 4);
	// The wait sleeps until the next message, and looks round again without
	// sleeping once it has handled one
	EXPECT_EQ(m_clock.waits, Times({1, 0, 0.5, 0, 1.5, 0, 1}));
}

TEST_F(pending_messages, messages_for_one_time_come_in_the_order_they_were_sent)
{
	for (const char *t_name : {"a", "b", "c", "d"})
		ASSERT_TRUE(send(t_name, 1));
	ASSERT_TRUE(send("before", 0.5));
	ASSERT_TRUE(send("e", 1));
	m_dc->wait(1.5, True, False);
	EXPECT_EQ(m_log, Log({"before at 0.5", "a at 1", "b at 1", "c at 1", "d at 1", "e at 1"}));
}

TEST_F(pending_messages, a_message_due_now_comes_in_a_wait_of_no_time)
{
	ASSERT_TRUE(send("now", 0));
	ASSERT_TRUE(send("as_well", 0));
	ASSERT_TRUE(send("soon", 0.015625));
	m_dc->wait(0, True, False);
	// One of them: a wait that is over ends when it has handled a message
	EXPECT_EQ(m_log, Log({"now at 0"}));
	m_dc->wait(0, True, False);
	EXPECT_EQ(m_log, Log({"now at 0", "as_well at 0"}));
	m_dc->wait(0, True, False);
	EXPECT_EQ(m_log.size(), 2u);
}

TEST_F(pending_messages, a_message_sent_in_a_handler_comes_after_those_that_are_due)
{
	ASSERT_TRUE(send("first", 1));
	ASSERT_TRUE(send("second", 1));
	ASSERT_TRUE(send("later", 1.25));
	m_object->then_sends(OXTNAME("from_first"));
	m_dc->wait(2, True, False);
	EXPECT_EQ(m_log, Log({"first at 1", "second at 1", "from_first at 1", "later at 1.25"}));
}

TEST_F(pending_messages, a_late_message_keeps_its_place)
{
	// Its handler runs past the times of the next two, which then come at
	// once, the earlier first
	ASSERT_TRUE(send("slow", 1));
	ASSERT_TRUE(send("b", 2.5));
	ASSERT_TRUE(send("a", 2));
	m_object->takes(2);
	m_dc->wait(1.5, True, False);
	EXPECT_EQ(m_log, Log({"slow at 1"}));
	m_object->takes(0);
	m_dc->wait(1, True, False);
	EXPECT_EQ(m_log, Log({"slow at 1", "a at 3", "b at 3"}));
	EXPECT_EQ(m_clock.now, kStart + 4);
}

TEST_F(pending_messages, a_wait_for_messages_ends_after_one)
{
	ASSERT_TRUE(send("first", 1));
	ASSERT_TRUE(send("second", 1));
	m_dc->wait(10, True, True);
	EXPECT_EQ(m_log, Log({"first at 1"}));
	EXPECT_EQ(m_clock.now, kStart + 1);
}

#if defined(FEATURE_NOTIFY)
// As a socket's: another thread tells the engine of what has come (notify.h),
// and what the engine then does posts the message. The wait slept on after
// that, until its own time or that of the next message there was before.
// (The screen makes the queue of notifications and takes it away again.)
TEST_F(pending_messages, a_message_from_a_notification_comes_at_once)
{
	// With windows a Mac wakes the application, and there is none here
	bool t_has_ui = OXTStartupHasUI();
	OXTStartupSetHasUI(false);
	m_clock.wake_at(0.5, [this]
	{
		OXTNotifyPush([](void *p_object)
		{
			OXTscreen->addmessage(static_cast<Listener *>(p_object), OXTNAME("opened"), OXTscreen->clocktime(), nullptr);
		}, m_object, false, false);
	});
	ASSERT_TRUE(send("other", 2));
	m_dc->wait(3, True, False);
	OXTStartupSetHasUI(t_has_ui);

	EXPECT_EQ(m_log, Log({"opened at 0.5", "other at 2"}));
	EXPECT_EQ(m_clock.now, kStart + 3);
	// (when it has been told of something, it looks round without sleeping)
	EXPECT_EQ(m_clock.waits, Times({2, 0, 0, 1.5, 0, 1}));
}
#endif

TEST_F(pending_messages, a_wait_without_messages_leaves_the_scripts_own)
{
	ASSERT_TRUE(send("mine", 1));
	m_dc->wait(3, False, False);
	EXPECT_EQ(m_log, Log());
	EXPECT_EQ(m_clock.now, kStart + 3);
	// ...and does not wake for them
	EXPECT_EQ(m_clock.waits, Times({3}));
	EXPECT_TRUE(m_dc->hasmessages());
	m_dc->wait(0, True, False);
	EXPECT_EQ(m_log, Log({"mine at 3"}));
}

TEST_F(pending_messages, the_engines_timers_come_in_any_wait)
{
	m_dc->addtimer(m_object, OXTNAME("blink"), 500);
	ASSERT_TRUE(send("mine", 0.25));
	m_dc->wait(1, False, False);
	// Late, with a message of the script's before it in the queue: a wait
	// that will not handle that one looks no further for a time to wake at
	EXPECT_EQ(m_log, Log());
	EXPECT_EQ(m_clock.waits, Times({1}));
	m_dc->wait(0, False, False);
	EXPECT_EQ(m_log, Log({"blink at 1"}));
	// On time without
	m_dc->cancelmessageid(sent_id());
	m_dc->addtimer(m_object, OXTNAME("blink"), 500);
	m_dc->wait(1, False, False);
	EXPECT_EQ(m_log, Log({"blink at 1", "blink at 1.5"}));
}

TEST_F(pending_messages, a_timer_set_again_starts_again)
{
	m_dc->addtimer(m_object, OXTNAME("blink"), 500);
	m_dc->wait(0.25, False, False);
	m_dc->addtimer(m_object, OXTNAME("blink"), 500);
	m_dc->wait(2, False, False);
	EXPECT_EQ(m_log, Log({"blink at 0.75"}));
	EXPECT_FALSE(m_dc->hasmessages());
}

TEST_F(pending_messages, idle_is_put_off_by_a_wait_without_messages)
{
	m_dc->addtimer(m_object, OXTM_idle, 500);
	m_dc->wait(2, False, False);
	EXPECT_EQ(m_log, Log());
	EXPECT_EQ(m_clock.now, kStart + 2);
	// Put off by the idleRate (250) each time it was due: at 0.5, 0.75 and
	// so on. At 2 the wait was over before it looked again.
	EXPECT_EQ(m_clock.waits, Times({0.5, 0.25, 0.25, 0.25, 0.25, 0.25, 0.25}));
	m_dc->wait(1, True, False);
	EXPECT_EQ(m_log, Log({"idle at 2"}));
}

TEST_F(pending_messages, a_message_that_is_cancelled_does_not_come)
{
	ASSERT_TRUE(send("a", 1));
	uint32_t t_a = sent_id();
	ASSERT_TRUE(send("b", 1));
	EXPECT_EQ(sent_id(), t_a + 1);
	ASSERT_TRUE(send("c", 2));
	m_dc->cancelmessageid(t_a);
	m_dc->cancelmessageid(t_a + 100);
	m_dc->wait(3, True, False);
	EXPECT_EQ(m_log, Log({"b at 1", "c at 2"}));
}

TEST_F(pending_messages, an_objects_messages_are_cancelled_by_name_in_any_case)
{
	Listener *t_other = new Listener(m_clock, m_log);
	ASSERT_TRUE(send("Tick", 1));
	ASSERT_TRUE(send("tock", 1));
	ASSERT_TRUE(send("tick", 2));
	m_dc->addmessage(t_other, OXTNAME("tick"), m_clock.now + 1.5, nullptr);
	m_dc->cancelmessageobject(m_object, OXTNAME("tick"));
	m_dc->wait(3, True, False);
	EXPECT_EQ(m_log, Log({"tock at 1", "tick at 1.5"}));
	delete t_other;
}

TEST_F(pending_messages, a_message_to_an_object_that_is_gone_is_dropped)
{
	Listener *t_other = new Listener(m_clock, m_log);
	m_dc->addmessage(t_other, OXTNAME("never"), m_clock.now + 1, nullptr);
	ASSERT_TRUE(send("b", 2));
	delete t_other;
	m_dc->wait(3, True, False);
	EXPECT_EQ(m_log, Log({"b at 2"}));
	EXPECT_FALSE(m_dc->hasmessages());
}

TEST_F(pending_messages, a_message_is_there_to_dispatch_from_its_time_on)
{
	EXPECT_FALSE(m_dc->hasmessagestodispatch());
	ASSERT_TRUE(send("a", 1));
	EXPECT_FALSE(m_dc->hasmessagestodispatch());
	m_clock.now += 1 - 0.015625;
	EXPECT_FALSE(m_dc->hasmessagestodispatch());
	m_clock.now += 0.015625;
	EXPECT_TRUE(m_dc->hasmessagestodispatch());
}

TEST_F(pending_messages, when_the_clock_goes_back_messages_wait_for_their_time)
{
	// As when the machine's clock is set: a message is due at a time, not
	// after a while
	ASSERT_TRUE(send("a", 1));
	m_clock.now -= 60;
	m_dc->wait(2, True, False);
	EXPECT_EQ(m_log, Log());
	m_dc->wait(60, True, False);
	EXPECT_EQ(m_log, Log({"a at 1"}));
}

TEST_F(pending_messages, a_script_can_have_65535_and_the_engine_more)
{
	OXTNameRef t_name = OXTNAME("many");
	for (uint32_t i = 0; i < 65535; i++)
		ASSERT_TRUE(m_dc->addusermessage(m_object, t_name, kStart + 1, nullptr));
	EXPECT_FALSE(m_dc->addusermessage(m_object, t_name, kStart + 1, nullptr));
	m_dc->addtimer(m_object, OXTNAME("blink"), 500);
	m_clock.now += 0.5;
	m_dc->wait(0, True, False);
	EXPECT_EQ(m_log, Log({"blink at 0.5"}));
	m_dc->cancelmessageobject(m_object, nil);
	EXPECT_FALSE(m_dc->hasmessages());
}

TEST_F(pending_messages, a_locked_move_goes_on_from_where_it_was)
{
	// From 0,0 to 64,0 in 4 seconds: 16 pixels a second
	OXTPoint *t_points = new OXTPoint[2];
	t_points[0] = OXTPointMake(0, 0);
	t_points[1] = OXTPointMake(64, 0);
	double t_duration = 4;
	m_dc->addmove(m_object, t_points, 2, t_duration, True);
	EXPECT_EQ(t_duration, 4);

	double t_now, t_next = 0;
	t_now = m_clock.now += 1;
	m_dc->handlepending(t_now, t_next, False);
	EXPECT_EQ(m_object->getrect().x, 16);

	// "lock moves" for ten seconds: it stands still, and then goes on from
	// where it was
	m_dc->setlockmoves(True);
	t_now = m_clock.now += 10;
	m_dc->handlepending(t_now, t_next, False);
	EXPECT_EQ(m_object->getrect().x, 16);
	m_dc->setlockmoves(False);
	m_dc->handlepending(t_now, t_next, False);
	EXPECT_EQ(m_object->getrect().x, 16);
	t_now = m_clock.now += 2;
	m_dc->handlepending(t_now, t_next, False);
	EXPECT_EQ(m_object->getrect().x, 48);
	t_now = m_clock.now += 5;
	m_dc->handlepending(t_now, t_next, False);
	EXPECT_EQ(m_object->getrect().x, 64);
}

TEST_F(pending_messages, without_another_clock_the_time_is_the_machines)
{
	m_dc->setclock(nil);
	double t_before = OXTS_time();
	double t_time = m_dc->clocktime();
	double t_after = OXTS_time();
	EXPECT_LE(t_before, t_time);
	EXPECT_LE(t_time, t_after);
	// (seconds since 1970, and after 2025)
	EXPECT_GT(t_time, 1735689600.0);
}
