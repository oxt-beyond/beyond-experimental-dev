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

#ifndef __DSKUNXWAIT_H__
#define __DSKUNXWAIT_H__

#include <poll.h>
#include <stddef.h>

////////////////////////////////////////////////////////////////////////////////

// How the engine sleeps when there is nothing for it to do, on Linux, and on macOS
// without windows. (With windows macOS waits for their events: mac-core.mm.)

// Sleeps for p_seconds at most. What another thread has for the engine ends that
// (MCWakeUp, wakeup.h), and so do what shell() waits for (MCshellfd), and what the
// caller waits for itself: x_others, as for poll(). A descriptor of -1 is none.
//
// Whether something came. What did for the caller is in the revents.
bool MCUnixWait(double p_seconds, struct pollfd *x_others, size_t p_count);

// poll() with a time in seconds, of which it keeps the part of a millisecond too
int MCUnixPoll(struct pollfd *x_descriptors, size_t p_count, double p_seconds);

////////////////////////////////////////////////////////////////////////////////

#endif
