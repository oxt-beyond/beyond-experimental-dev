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

#include "prefix.h"

#include "dskunxwait.h"
#include "globals.h"
#include "sysunxpipe.h"
#include "wakeup.h"

#include <errno.h>
#include <math.h>
#include <time.h>
#include <unistd.h>

#include <atomic>

#if defined(_MAC_DESKTOP)
extern void MCMacBreakWait(void);
#endif

////////////////////////////////////////////////////////////////////////////////

// The main thread wakes when there is something to read here. (It is never
// closed, as another thread can be about to write just then.)
static MCUnixPipe& s_wake_up = *new MCUnixPipe;

// There is a byte in it, or is at once. There is never more than one: an engine
// that does not sleep reads none, and a pipe that is full stops who writes to it.
static std::atomic<bool> s_woken(false);

bool MCWakeUpInitialize(void)
{
#if defined(_MAC_DESKTOP)
	if (!MCnoui)
		return true;
#endif
	return s_wake_up.GetReadEnd() != -1 || s_wake_up.Open();
}

void MCWakeUp(void)
{
#if defined(_MAC_DESKTOP)
	if (!MCnoui)
	{
		MCMacBreakWait();
		return;
	}
#endif

	if (!s_woken.exchange(true) && write(s_wake_up.GetWriteEnd(), "", 1) != 1)
		s_woken = false;
}

////////////////////////////////////////////////////////////////////////////////

int MCUnixPoll(struct pollfd *x_descriptors, size_t p_count, double p_seconds)
{
	// (what is not a time is none, and no engine runs for thirty years)
	if (!(p_seconds > 0))
		p_seconds = 0;
	if (p_seconds > 1e9)
		p_seconds = 1e9;

#if defined(__linux__)
	struct timespec t_time;
	t_time.tv_sec = time_t(p_seconds);
	t_time.tv_nsec = long((p_seconds - floor(p_seconds)) * 1e9);
	return ppoll(x_descriptors, p_count, &t_time, nullptr);
#else
	// macOS has only poll(), which counts milliseconds
	double t_milliseconds = floor(p_seconds * 1000);
	int t_ready = poll(x_descriptors, p_count, int(MCMin(t_milliseconds, double(INT32_MAX))));
	double t_rest = p_seconds - t_milliseconds / 1000;
	if (t_ready == 0 && t_rest > 0)
	{
		struct timespec t_time;
		t_time.tv_sec = 0;
		t_time.tv_nsec = long(t_rest * 1e9);
		nanosleep(&t_time, nullptr);
		t_ready = poll(x_descriptors, p_count, 0);
	}
	return t_ready;
#endif
}

bool MCUnixWait(double p_seconds, struct pollfd *x_others, size_t p_count)
{
	MCAutoArray<struct pollfd> t_all;
	if (!t_all.New(uindex_t(p_count + 2)))
		return false;
	struct pollfd& t_shell = t_all[0];
	struct pollfd& t_wake_up = t_all[1];
	t_shell.fd = MCshellfd;
	t_shell.events = POLLIN;
	t_wake_up.fd = s_wake_up.GetReadEnd();
	t_wake_up.events = POLLIN;
	for (size_t i = 0; i < p_count; i++)
		t_all[uindex_t(i + 2)] = x_others[i];

	int t_ready = MCUnixPoll(t_all.Ptr(), t_all.Size(), p_seconds);

	for (size_t i = 0; i < p_count; i++)
		x_others[i].revents = t_ready > 0 ? t_all[uindex_t(i + 2)].revents : 0;

	if (t_ready > 0 && t_wake_up.revents != 0)
	{
		// In this order. What comes in between writes no byte, as it still finds
		// that the engine was woken; it has put what it has where the engine looks
		// next, so nothing is lost.
		char t_byte;
		/* UNCHECKED */ read(t_wake_up.fd, &t_byte, 1);
		s_woken.exchange(false);
	}
	return t_ready > 0;
}

////////////////////////////////////////////////////////////////////////////////
