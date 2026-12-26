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

#if defined(__linux__) || defined(TARGET_PLATFORM_MACOS_X)

#include "dskunxwait.h"
#include "globals.h"
#include "sysunxpipe.h"

#include <chrono>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <sys/resource.h>
#include <thread>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

// How the engine sleeps on Linux, and on macOS without windows (dskunxwait.h).
// What another thread wakes it with is in test_notify.cpp.

namespace
{

typedef std::chrono::steady_clock Clock;

// A wait that nothing ends is this long, and one that something ends is over
// before half of it, on a computer that is busy too
const double kLongWait = 10;

class unix_wait : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(m_pipe.Open());
		m_shell = MCshellfd;
		MCshellfd = -1;
	}

	void TearDown() override
	{
		MCshellfd = m_shell;
	}

	// Waits for the end of the pipe that is read, or for p_descriptor, and says how
	// long that took
	double wait(double p_seconds, bool& r_came, int p_descriptor)
	{
		m_wanted.fd = p_descriptor;
		m_wanted.events = POLLIN;
		m_wanted.revents = 0x7f;
		Clock::time_point t_start = Clock::now();
		r_came = MCUnixWait(p_seconds, &m_wanted, 1);
		return std::chrono::duration<double>(Clock::now() - t_start).count();
	}

	double wait(double p_seconds, bool& r_came)
	{
		return wait(p_seconds, r_came, m_pipe.GetReadEnd());
	}

	void put(void)
	{
		EXPECT_EQ(write(m_pipe.GetWriteEnd(), "x", 1), 1);
	}

	MCUnixPipe m_pipe;
	struct pollfd m_wanted;

private:
	int m_shell;
};

}

TEST_F(unix_wait, lasts_its_time_when_nothing_comes)
{
	bool t_came;
	EXPECT_GE(wait(0.2, t_came), 0.199);
	EXPECT_FALSE(t_came);
	EXPECT_EQ(m_wanted.revents, 0);
}

TEST_F(unix_wait, ends_with_something_to_read)
{
	bool t_came;
	put();
	EXPECT_LT(wait(kLongWait, t_came), kLongWait / 2);
	EXPECT_TRUE(t_came);
	EXPECT_NE(m_wanted.revents & POLLIN, 0);
}

TEST_F(unix_wait, ends_with_something_that_comes_meanwhile)
{
	bool t_came;
	std::thread t_thread([this]
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(30));
		put();
	});
	double t_time = wait(kLongWait, t_came);
	t_thread.join();
	EXPECT_LT(t_time, kLongWait / 2);
	EXPECT_TRUE(t_came);
	EXPECT_NE(m_wanted.revents & POLLIN, 0);
}

TEST_F(unix_wait, ends_when_the_other_end_of_a_pipe_is_closed)
{
	bool t_came;
	m_pipe.CloseWriteEnd();
	EXPECT_LT(wait(kLongWait, t_came), kLongWait / 2);
	EXPECT_TRUE(t_came);
	EXPECT_NE(m_wanted.revents & (POLLIN | POLLHUP), 0);
}

TEST_F(unix_wait, looks_at_several_and_says_which)
{
	MCUnixPipe t_others[2];
	ASSERT_TRUE(t_others[0].Open());
	ASSERT_TRUE(t_others[1].Open());
	struct pollfd t_wanted[4];
	t_wanted[0].fd = t_others[0].GetReadEnd();
	t_wanted[1].fd = -1;
	t_wanted[2].fd = m_pipe.GetReadEnd();
	t_wanted[3].fd = t_others[1].GetWriteEnd();
	for (int i = 0; i < 4; i++)
		t_wanted[i].events = i == 3 ? POLLOUT : POLLIN;

	put();
	EXPECT_TRUE(MCUnixWait(kLongWait, t_wanted, 4));
	EXPECT_EQ(t_wanted[0].revents, 0);
	EXPECT_EQ(t_wanted[1].revents, 0);
	EXPECT_EQ(t_wanted[2].revents, POLLIN);
	EXPECT_EQ(t_wanted[3].revents, POLLOUT);
}

TEST_F(unix_wait, can_be_for_nothing_but_the_time)
{
	bool t_came;
	EXPECT_GE(wait(0.1, t_came, -1), 0.099);
	EXPECT_FALSE(t_came);
	EXPECT_EQ(m_wanted.revents, 0);
	EXPECT_FALSE(MCUnixWait(0, nullptr, 0));
}

// shell() waits for what the command writes
TEST_F(unix_wait, ends_with_what_a_shell_command_writes)
{
	bool t_came;
	MCshellfd = m_pipe.GetReadEnd();
	EXPECT_GE(wait(0.1, t_came, -1), 0.099);
	EXPECT_FALSE(t_came);
	put();
	EXPECT_LT(wait(kLongWait, t_came, -1), kLongWait / 2);
	EXPECT_TRUE(t_came);
}

// select() has room for 1,024 files, and wrote past its end for one that was opened
// after so many others
TEST_F(unix_wait, any_number_of_files_can_be_open)
{
	const int kHigh = 1500;
	struct rlimit t_limit, t_new_limit;
	ASSERT_EQ(getrlimit(RLIMIT_NOFILE, &t_limit), 0);
	t_new_limit = t_limit;
	if (t_limit.rlim_cur <= rlim_t(kHigh))
	{
		t_new_limit.rlim_cur = kHigh + 1;
		if (setrlimit(RLIMIT_NOFILE, &t_new_limit) != 0)
			return;
	}
	ASSERT_EQ(dup2(m_pipe.GetReadEnd(), kHigh), kHigh);

	bool t_came;
	EXPECT_GE(wait(0.1, t_came, kHigh), 0.099);
	EXPECT_FALSE(t_came);
	put();
	EXPECT_LT(wait(kLongWait, t_came, kHigh), kLongWait / 2);
	EXPECT_TRUE(t_came);
	EXPECT_EQ(m_wanted.revents, POLLIN);

	MCshellfd = kHigh;
	EXPECT_LT(wait(kLongWait, t_came, -1), kLongWait / 2);
	EXPECT_TRUE(t_came);

	close(kHigh);
	setrlimit(RLIMIT_NOFILE, &t_limit);
}

// An animation that waits for a part of a millisecond keeps its speed: the wait is
// neither over at once nor a whole millisecond
TEST_F(unix_wait, keeps_the_parts_of_a_millisecond)
{
	bool t_came;
	double t_time = 0;
	for (int i = 0; i < 200; i++)
		t_time += wait(0.0005, t_came);
	EXPECT_GE(t_time, 0.1);

	t_time = 0;
	for (int i = 0; i < 100; i++)
		t_time += wait(0.0015, t_came);
	EXPECT_GE(t_time, 0.15);
}

TEST_F(unix_wait, no_time_at_all_only_looks)
{
	bool t_came;
	for (double t_seconds : {0.0, -1.0, double(NAN), -double(INFINITY)})
	{
		EXPECT_LT(wait(t_seconds, t_came), kLongWait / 2);
		EXPECT_FALSE(t_came);
	}
	put();
	for (double t_seconds : {0.0, -1.0, double(NAN), 1e30, double(INFINITY)})
	{
		EXPECT_LT(wait(t_seconds, t_came), kLongWait / 2);
		EXPECT_TRUE(t_came);
	}
}

// So the engine looks what a signal has left it to do: that a program that it
// started has ended, or that it is to quit
TEST_F(unix_wait, ends_with_a_signal)
{
	struct sigaction t_action, t_old_action;
	memset(&t_action, 0, sizeof(t_action));
	t_action.sa_handler = [](int) {};
	t_action.sa_flags = SA_RESTART;
	ASSERT_EQ(sigaction(SIGUSR1, &t_action, &t_old_action), 0);

	pthread_t t_main = pthread_self();
	std::thread t_thread([t_main]
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		pthread_kill(t_main, SIGUSR1);
	});
	bool t_came;
	EXPECT_LT(wait(kLongWait, t_came), kLongWait / 2);
	EXPECT_FALSE(t_came);
	t_thread.join();
	sigaction(SIGUSR1, &t_old_action, nullptr);
}

#endif
