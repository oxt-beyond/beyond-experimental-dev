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

#include "notificationqueue.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

// What other threads have for the engine to do (notificationqueue.h). What wakes
// the engine for it is in test_notify.cpp.

namespace
{

std::atomic<int> s_wakes(0);
void count_wake(void)
{
	s_wakes++;
}

class notification_queue : public ::testing::Test
{
protected:
	notification_queue() : m_queue(count_wake) {}

	void SetUp() override
	{
		s_wakes = 0;
		m_queue.Open();
	}

	// Something for the main thread to do, which writes its name in the log
	struct Step
	{
		notification_queue *test;
		std::string name;
	};

	Step *step(const char *p_name)
	{
		return new Step{this, p_name};
	}

	static void run(void *p_step)
	{
		Step *t_step = static_cast<Step *>(p_step);
		t_step->test->m_log += t_step->name + " ";
		delete t_step;
	}

	static void run_always(void *p_step, int p_dropped)
	{
		Step *t_step = static_cast<Step *>(p_step);
		t_step->test->m_log += t_step->name + (p_dropped != 0 ? "(dropped) " : " ");
		delete t_step;
	}

	// Adds others
	static void run_first(void *p_test)
	{
		notification_queue *t_test = static_cast<notification_queue *>(p_test);
		t_test->m_log += "first ";
		t_test->add("third");
		t_test->add("safe", true);
	}

	// Has the others called, as a script that waits does
	static void run_nested(void *p_test)
	{
		notification_queue *t_test = static_cast<notification_queue *>(p_test);
		t_test->m_log += "( ";
		EXPECT_TRUE(t_test->m_queue.Dispatch(true));
		EXPECT_FALSE(t_test->m_queue.Dispatch(true));
		t_test->m_log += ") ";
	}

	bool add(const char *p_name, bool p_safe = false)
	{
		return m_queue.Add(run, step(p_name), false, p_safe, false);
	}

	bool add_always(const char *p_name, bool p_safe = false)
	{
		return m_queue.Add(reinterpret_cast<MCNotificationQueue::Function>(run_always), step(p_name), false, p_safe, true);
	}

	// Waits on another thread, until p_name has been added there
	void add_and_wait_elsewhere(const char *p_name, bool p_safe, std::thread& r_thread, std::atomic<int>& r_answer)
	{
		int t_before = s_wakes;
		r_answer = -1;
		r_thread = std::thread([this, p_name, p_safe, &r_answer]
		{
			r_answer = m_queue.Add(run, step(p_name), true, p_safe, false) ? 1 : 0;
		});
		while (s_wakes == t_before)
			std::this_thread::yield();
	}

	MCNotificationQueue m_queue;
	std::string m_log;
};

}

TEST_F(notification_queue, calls_in_the_order_in_which_they_were_added)
{
	EXPECT_FALSE(m_queue.Dispatch(true));
	EXPECT_TRUE(add("a"));
	EXPECT_TRUE(add("b"));
	EXPECT_TRUE(add("c"));
	EXPECT_EQ(m_log, "");
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "a b c ");
	EXPECT_FALSE(m_queue.Dispatch(true));

	// (it is empty now, and starts again)
	EXPECT_TRUE(add("d"));
	EXPECT_TRUE(add("e"));
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "a b c d e ");
}

TEST_F(notification_queue, safe_ones_wait_until_they_are_asked_for)
{
	add("safe1", true);
	add("a");
	add("safe2", true);
	add("b");
	EXPECT_TRUE(m_queue.Dispatch(false));
	EXPECT_EQ(m_log, "a b ");
	EXPECT_FALSE(m_queue.Dispatch(false));
	add("c");
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "a b c safe1 safe2 ");
	EXPECT_FALSE(m_queue.Dispatch(true));
}

TEST_F(notification_queue, wakes_the_main_thread_for_each)
{
	add("a");
	EXPECT_EQ(s_wakes, 1);
	add("b", true);
	add_always("c");
	EXPECT_EQ(s_wakes, 3);
	m_queue.Dispatch(true);
	EXPECT_EQ(s_wakes, 3);
}

// What wakes the main thread can have the queue looked at before it comes back: it
// has what was added then, and is not locked
TEST_F(notification_queue, wakes_the_main_thread_when_it_is_there)
{
	static MCNotificationQueue *s_queue;
	static bool s_dispatched;
	MCNotificationQueue t_queue([] { s_dispatched = s_queue->Dispatch(false); });
	s_queue = &t_queue;
	s_dispatched = false;
	t_queue.Open();
	EXPECT_TRUE(t_queue.Add(run, step("a"), false, false, false));
	EXPECT_TRUE(s_dispatched);
	EXPECT_EQ(m_log, "a ");
}

TEST_F(notification_queue, one_can_be_added_by_another)
{
	m_queue.Add(run_first, this, false, false, false);
	add("second");
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "first second third safe ");
}

TEST_F(notification_queue, one_can_have_the_others_called)
{
	m_queue.Add(run_nested, this, false, false, false);
	add("a");
	add("safe", true);
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "( a safe ) ");
	EXPECT_FALSE(m_queue.Dispatch(true));
}

TEST_F(notification_queue, calls_one_that_is_called_always_as_the_others)
{
	add_always("a");
	add_always("safe", true);
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "a safe ");
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(notification_queue, a_thread_can_wait_for_it)
{
	std::thread t_thread;
	std::atomic<int> t_answer;
	add("before");
	add_and_wait_elsewhere("a", false, t_thread, t_answer);
	add("after");
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	EXPECT_EQ(t_answer, -1);

	EXPECT_TRUE(m_queue.Dispatch(false));
	t_thread.join();
	EXPECT_EQ(t_answer, 1);
	EXPECT_EQ(m_log, "before a after ");
}

TEST_F(notification_queue, a_thread_can_wait_for_a_safe_one)
{
	std::thread t_thread;
	std::atomic<int> t_answer;
	add_and_wait_elsewhere("safe", true, t_thread, t_answer);
	EXPECT_FALSE(m_queue.Dispatch(false));
	std::this_thread::sleep_for(std::chrono::milliseconds(50));
	EXPECT_EQ(t_answer, -1);

	EXPECT_TRUE(m_queue.Dispatch(true));
	t_thread.join();
	EXPECT_EQ(t_answer, 1);
	EXPECT_EQ(m_log, "safe ");
}

TEST_F(notification_queue, many_threads_can_wait)
{
	const int kThreads = 8, kEach = 200;
	std::atomic<int> t_calls(0), t_wrong(0), t_going(kThreads);
	std::thread::id t_main = std::this_thread::get_id();

	struct Call
	{
		std::atomic<int> *calls;
		std::thread::id thread;
		static void run(void *p_call)
		{
			Call *t_call = static_cast<Call *>(p_call);
			t_call->thread = std::this_thread::get_id();
			(*t_call->calls)++;
		}
	};

	std::vector<std::thread> t_threads;
	for (int t = 0; t < kThreads; t++)
		t_threads.emplace_back([&]
		{
			for (int i = 0; i < kEach; i++)
			{
				// It has been called when this comes back, by the main thread
				Call t_call{&t_calls, std::thread::id()};
				if (!m_queue.Add(Call::run, &t_call, true, i % 2 != 0, false) || t_call.thread != t_main)
					t_wrong++;
			}
			t_going--;
		});
	while (t_going > 0)
		m_queue.Dispatch(true);
	for (std::thread& t_thread : t_threads)
		t_thread.join();
	EXPECT_EQ(t_calls, kThreads * kEach);
	EXPECT_EQ(t_wrong, 0);
}

TEST_F(notification_queue, the_main_thread_does_not_wait_for_itself)
{
	add("a");
	EXPECT_TRUE(m_queue.Add(run, step("now"), true, false, false));
	EXPECT_EQ(m_log, "now ");
	EXPECT_TRUE(m_queue.Add(reinterpret_cast<MCNotificationQueue::Function>(run_always), step("now2"), true, false, true));
	EXPECT_EQ(m_log, "now now2 ");

	// It may not be the time for a safe one, and there will be none
	Step *t_step = step("never");
	EXPECT_FALSE(m_queue.Add(run, t_step, true, true, false));
	delete t_step;

	m_queue.Dispatch(true);
	EXPECT_EQ(m_log, "now now2 a ");
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(notification_queue, those_that_are_left_when_it_is_closed_are_not_called)
{
	EXPECT_TRUE(m_queue.IsOpen());
	// (the test's own, as nobody else frees them then)
	Step t_left{this, "left"}, t_left_safe{this, "left-safe"};
	m_queue.Add(run, &t_left, false, false, false);
	add_always("a");
	m_queue.Add(run, &t_left_safe, false, true, false);
	add_always("b", true);

	m_queue.Close();
	EXPECT_FALSE(m_queue.IsOpen());
	EXPECT_EQ(m_log, "a(dropped) b(dropped) ");
	EXPECT_FALSE(m_queue.Dispatch(true));
}

TEST_F(notification_queue, a_closed_one_takes_nothing)
{
	m_queue.Close();
	s_wakes = 0;
	Step t_step{this, "never"};
	MCNotificationQueue::Function t_always = reinterpret_cast<MCNotificationQueue::Function>(run_always);
	EXPECT_FALSE(m_queue.Add(run, &t_step, false, false, false));
	EXPECT_FALSE(m_queue.Add(run, &t_step, false, true, false));
	EXPECT_FALSE(m_queue.Add(t_always, &t_step, false, false, true));
	std::thread t_thread([&]
	{
		EXPECT_FALSE(m_queue.Add(run, &t_step, true, false, false));
		EXPECT_FALSE(m_queue.Add(run, &t_step, true, true, false));
	});
	t_thread.join();
	EXPECT_EQ(s_wakes, 0);
	EXPECT_EQ(m_log, "");
}

TEST_F(notification_queue, can_be_opened_again)
{
	m_queue.Close();
	m_queue.Close();
	m_queue.Open();
	EXPECT_TRUE(m_queue.IsOpen());
	EXPECT_TRUE(add("a"));
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(m_log, "a ");
}

TEST_F(notification_queue, a_thread_that_waits_goes_on_when_it_is_closed)
{
	std::thread t_thread;
	std::atomic<int> t_answer(-1);
	// (the test's own, as nobody frees it)
	Step t_step{this, "never"};
	int t_before = s_wakes;
	t_thread = std::thread([&] { t_answer = m_queue.Add(run, &t_step, true, true, false) ? 1 : 0; });
	while (s_wakes == t_before)
		std::this_thread::yield();
	m_queue.Close();
	t_thread.join();
	EXPECT_NE(t_answer, -1);
	EXPECT_EQ(m_log, "");
}

// Before the engine has a screen, and with it a queue, it can have threads
TEST_F(notification_queue, what_comes_before_it_is_opened_is_kept)
{
	MCNotificationQueue t_queue(count_wake);
	EXPECT_FALSE(t_queue.IsOpen());
	EXPECT_TRUE(t_queue.Add(run, step("early"), false, false, false));
	t_queue.Open();
	EXPECT_TRUE(t_queue.Dispatch(true));
	EXPECT_EQ(m_log, "early ");
}

////////////////////////////////////////////////////////////////////////////////

// Nothing is lost, called twice or out of its thread's order, whatever comes at the
// same time
TEST_F(notification_queue, many_threads_can_add_at_once)
{
	const int kThreads = 6, kEach = 5000;
	std::vector<int> t_next(kThreads, 0);
	int t_wrong = 0;
	std::atomic<int> t_going(kThreads);

	struct Item
	{
		std::vector<int> *next;
		int *wrong;
		int thread, number;
		static void run(void *p_item)
		{
			Item *t_item = static_cast<Item *>(p_item);
			if ((*t_item->next)[t_item->thread]++ != t_item->number)
				(*t_item->wrong)++;
			delete t_item;
		}
	};

	std::vector<std::thread> t_threads;
	for (int t = 0; t < kThreads; t++)
		t_threads.emplace_back([&, t]
		{
			for (int i = 0; i < kEach; i++)
				m_queue.Add(Item::run, new Item{&t_next, &t_wrong, t, i}, false, false, false);
			t_going--;
		});
	while (t_going > 0)
		m_queue.Dispatch(true);
	for (std::thread& t_thread : t_threads)
		t_thread.join();
	m_queue.Dispatch(true);

	for (int t = 0; t < kThreads; t++)
		EXPECT_EQ(t_next[t], kEach);
	EXPECT_EQ(t_wrong, 0);
	EXPECT_EQ(s_wakes, kThreads * kEach);
}

// Adding one takes the same time however many there are: a script that starts many
// jobs and does not wait has them all here (it was a walk to the end of the list
// for each, and 20,000 took 40 seconds)
TEST_F(notification_queue, many_can_be_in_it)
{
	static int s_calls;
	s_calls = 0;
	const int kMany = 300000;
	for (int i = 0; i < kMany; i++)
		m_queue.Add([](void *) { s_calls++; }, nullptr, false, i % 2 == 0, false);
	EXPECT_TRUE(m_queue.Dispatch(true));
	EXPECT_EQ(s_calls, kMany);
}
