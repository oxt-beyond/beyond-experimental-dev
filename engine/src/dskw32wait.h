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

#ifndef __DSKW32WAIT_H__
#define __DSKW32WAIT_H__

////////////////////////////////////////////////////////////////////////////////

// How an engine without windows sleeps on Windows when there is nothing for it to
// do. (One with windows waits for their messages, which is how it hears of its
// sockets too: MCScreenDC::handle, w32dcw32.cpp.)

// Sleeps for p_seconds at most. What another thread has for the engine ends that
// (MCWakeUp, wakeup.h), and so does a socket, which is dealt with. Whether one was.
bool MCWindowsWait(double p_seconds);

// What is set to wake the main thread. A wait for it resets it.
HANDLE MCWindowsGetWakeUpEvent(void);

////////////////////////////////////////////////////////////////////////////////

#endif
