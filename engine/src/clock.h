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

#ifndef __MC_CLOCK__
#define __MC_CLOCK__

////////////////////////////////////////////////////////////////////////////////

// The time that the pending messages ("send ... in", idle, the engine's own
// timers), the waits and the moves go by. MCUIDC (uidc.h) holds the one it
// uses, and everything that puts a message in its queue asks it for the time
// (MCUIDC::clocktime), so that a test can give it a clock that moves only
// when the test says so (test/test_pending_messages.cpp).
//
// What a script asks for (the seconds, the milliseconds, the date) is not
// this but MCS_time, as is all else that needs the time of day.

class MCClock
{
public:
	virtual ~MCClock(void) {}

	// The time, in seconds. Only the difference between two of these is
	// used, but messages carry it and scripts can read it (the
	// pendingMessages), so the engine's is in seconds since 1970.
	virtual double Now(void) = 0;

	// Wait for a number of seconds, or until there is something for the
	// engine to do: from another thread, a socket or a process, or from
	// p_descriptor if it is not -1. Whether there was.
	virtual bool Wait(double p_duration, int p_descriptor) = 0;
};

// The machine's own: MCS_time and MCS_poll (sysspec.cpp).
class MCSystemClock : public MCClock
{
public:
	virtual double Now(void);
	virtual bool Wait(double p_duration, int p_descriptor);
};

////////////////////////////////////////////////////////////////////////////////

#endif
