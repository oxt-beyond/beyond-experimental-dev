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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dskw32wait.h"
#include "socket.h"
#include "wakeup.h"

#include <math.h>

////////////////////////////////////////////////////////////////////////////////

// (It is never closed, as another thread can be about to set it just then.)
static HANDLE s_wake_up = nullptr;

bool MCWakeUpInitialize(void)
{
	if (s_wake_up == nullptr)
		s_wake_up = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	return s_wake_up != nullptr;
}

void MCWakeUp(void)
{
	SetEvent(s_wake_up);
}

HANDLE MCWindowsGetWakeUpEvent(void)
{
	return s_wake_up;
}

////////////////////////////////////////////////////////////////////////////////

// What the sockets of an engine without windows set (dskw32.cpp)
extern HANDLE g_socket_wakeup;

static void sleep_until_woken(double p_seconds)
{
	HANDLE t_handles[2];
	DWORD t_count = 0;
	if (s_wake_up != nullptr)
		t_handles[t_count++] = s_wake_up;
	if (g_socket_wakeup != nullptr)
		t_handles[t_count++] = g_socket_wakeup;

	// Whole milliseconds, rounded up so that a short wait still waits; a wait of
	// INFINITE would never end.
	double t_milliseconds = ceil(MCMax(p_seconds, 0.0) * 1000.0);
	DWORD t_timeout = t_milliseconds < double(INFINITE - 1) ? DWORD(t_milliseconds) : INFINITE - 1;
	if (t_count != 0)
		WaitForMultipleObjects(t_count, t_handles, FALSE, t_timeout);
	else
		Sleep(t_timeout);
}

bool MCWindowsWait(double p_seconds)
{
	// The sockets set their event once for all that has come, so they are asked
	// before the sleep as well as after it. (select() cannot do the sleeping: it
	// fails at once when it is asked about no socket, and no other thread ends it.)
	bool t_handled = MCSocketsHandleAsked();
	// A wait of no time takes what has woken the engine too, as on macOS and Linux.
	// What it left ended the next wait at once.
	if (!t_handled && !MCSocketsAnyReady())
		sleep_until_woken(p_seconds);
	return MCSocketsHandleReady() || t_handled;
}

////////////////////////////////////////////////////////////////////////////////
