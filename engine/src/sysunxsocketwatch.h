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

#ifndef __SYSUNXSOCKETWATCH_H__
#define __SYSUNXSOCKETWATCH_H__

#include <pthread.h>

#include "sysunxpipe.h"

////////////////////////////////////////////////////////////////////////////////

// One socket that is watched, and what for; or one that was found, and with
// what
struct OXTWatchedSocket
{
	// The engine's number for it (OXTSocketList::Add). No other socket ever gets
	// it, as another one gets its descriptor once this one is closed.
	uint64_t number;
	int descriptor;
	// kOXTSocketEventRead and so on
	uint32_t events;
};

// How Linux, macOS and Android hear of their sockets: a thread that waits until
// something can be done with one of them.
//
// The thread has no part in the engine's sockets, which only the main thread
// may touch. The main thread gives it a list of descriptors and gets back a
// list of what was found, both of them copies. So neither ever waits for the
// other, and a socket can be closed and deleted while it is being watched.
//
// All functions but the thread's own are for one thread, the main one.
class OXTSocketWatcher
{
public:
	// p_tell is called when something was found, on the watcher's thread. It
	// sees to it that the main thread calls TakeFound soon. If it cannot, it
	// gives false, and is called again in a moment.
	explicit OXTSocketWatcher(bool (*p_tell)(void));

	// What to watch from now on. The thread is started if it does not run; false
	// when it cannot be.
	bool Watch(const OXTWatchedSocket *p_sockets, uindex_t p_count);

	// What was found, if anything. Nothing more is looked for before
	// LookAgain: what was found would be found again until it is dealt with.
	void TakeFound(OXTAutoArray<OXTWatchedSocket>& r_found);
	void LookAgain(void);

	// Ends the thread. Watch starts another one.
	void Stop(void);

private:
	OXTSocketWatcher(const OXTSocketWatcher&);
	OXTSocketWatcher& operator=(const OXTSocketWatcher&);

	bool Start(void);
	void Wake(void);
	static void *Run(void *p_watcher);
	void Run(void);

	bool (*m_tell)(void);

	// Only the main thread uses these
	bool m_running;
	pthread_t m_thread;

	// A byte in here wakes the thread
	OXTUnixPipe m_wake;

	pthread_mutex_t m_lock;
	// What both threads use, with the lock:
	OXTAutoArray<OXTWatchedSocket> m_sockets;
	bool m_sockets_changed;
	OXTAutoArray<OXTWatchedSocket> m_found;
	// Something was found, and LookAgain was not called yet
	bool m_holding;
	// There is a byte in the pipe. There is never more than one, so that a
	// thread that does not get to read it holds nobody up.
	bool m_woken;
	bool m_stopping;
};

////////////////////////////////////////////////////////////////////////////////

#endif
