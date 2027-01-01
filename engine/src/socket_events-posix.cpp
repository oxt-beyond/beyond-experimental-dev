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

// How the engine hears of its sockets on Linux, macOS and Android: a thread waits for them
// (sysunxsocketwatch.h). The server engines never ask, as in LiveCode.

#include "prefix.h"

#include "globdefs.h"
#include "startup.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"

#include "notify.h"

#include "socket.h"
#include "socket_events.h"
#include "socket_list.h"

#if defined(_MAC_DESKTOP) || defined(_LINUX_DESKTOP) || defined(TARGET_SUBPLATFORM_ANDROID)
#define USE_SOCKET_WATCHER
#include "sysunxsocketwatch.h"
#endif

////////////////////////////////////////////////////////////////////////////////

// (The thread asks for what a socket wants by itself: OXTSocketsUpdateWatch)
void OXTSocket::setselect(uint2 sflags)
{
}

////////////////////////////////////////////////////////////////////////////////

#if defined(USE_SOCKET_WATCHER)

static bool tell_of_found_sockets(void);

// (It is there until the engine has ended, however it does: the thread may still
// be running then.)
static OXTSocketWatcher& s_watcher = *new OXTSocketWatcher(tell_of_found_sockets);

static void handle_found_sockets(void *p_context)
{
	OXTAutoArray<OXTWatchedSocket> t_found;
	s_watcher.TakeFound(t_found);
	for (uindex_t i = 0; i < t_found.Size(); i++)
	{
		// (it can be gone, or go because of the one before it)
		uindex_t t_index;
		if (OXTsockets.FindNumber(t_found[i].number, t_index))
			OXTsockets[t_index]->handleevents(t_found[i].events);
	}

	OXTSocketsUpdateWatch();
	s_watcher.LookAgain();
}

// On the watcher's thread
static bool tell_of_found_sockets(void)
{
	return OXTNotifyPush(handle_found_sockets, nullptr, false, false);
}

bool OXTSocketsUpdateWatch(void)
{
	OXTAutoArray<OXTWatchedSocket> t_watched;
	for (uindex_t i = 0; i < OXTsockets.GetCount(); i++)
	{
		OXTWatchedSocket t_socket;
		t_socket.number = OXTsockets[i]->number;
		t_socket.descriptor = OXTsockets[i]->fd;
		t_socket.events = OXTsockets[i]->eventswanted();
		if (t_socket.events != 0 && !t_watched.Push(t_socket))
			return false;
	}
	return s_watcher.Watch(t_watched.Ptr(), t_watched.Size());
}

void OXTSocketsStopWatch(void)
{
	s_watcher.Stop();
}

#else

bool OXTSocketsUpdateWatch(void)
{
	return true;
}

void OXTSocketsStopWatch(void)
{
}

#endif
