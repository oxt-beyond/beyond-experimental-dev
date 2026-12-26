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

// How the engine hears that something can be done with a socket, and what it does
// then. A thread waits for it on Linux, macOS and Android (sysunxsocketwatch.h).
// Windows sends a message, or MCWindowsDesktop::Poll asks for it in an engine
// that has no windows (dskw32.cpp). The server engines of Linux and macOS never
// ask, as in LiveCode.

#include "prefix.h"

#include "globdefs.h"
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

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
extern Boolean MCnoui;
extern HWND sockethwnd;
extern HANDLE g_socket_wakeup;
#endif

////////////////////////////////////////////////////////////////////////////////

uint32_t MCSocket::eventswanted() const
{
	if (fd == 0 || resolve_state == kMCSocketStateResolving || resolve_state == kMCSocketStateError)
		return 0;

	// The descriptor of a sender that a listener has heard is the listener's,
	// which has its own events. An orphan's is closed, or by now someone else's.
	// (In LiveCode it was asked about all the same, and as that failed at once,
	// the engine kept a processor busy until it quit.)
	if (shared || orphaned)
		return 0;

	// A write without a message is that of a command that waits (MCS_write_socket).
	// Once all of it is written that command is over, though it may not have looked
	// yet, and whatever comes now is for after it. (In LiveCode the other end could
	// have answered and closed the connection by the time the command looked, on a
	// busy computer. The result was then that of a write that had failed, and
	// socketClosed did not come.)
	if (wevents != NULL && wevents->message == NULL && wevents->done == wevents->size)
		return 0;

	uint32_t t_events = 0;
	if (accepting || (connected && !closing))
		t_events |= kMCSocketEventRead;
	if (!accepting && (!connected || wevents != NULL))
		t_events |= kMCSocketEventWrite;
	// (a command that waits for this socket does not hear of it: handleevents)
	if (!waiting)
		t_events |= kMCSocketEventException;
	return t_events;
}

void MCSocket::handleevents(uint32_t p_events)
{
	// What was found can be of no interest any more: the socket has been closed,
	// say, and is only there for what is still to be written
	p_events &= eventswanted();

	if (p_events & kMCSocketEventException)
	{
		error = strclone("select error");
		doclose();
		return;
	}

	/* read first here, otherwise a situation can arise when select indicates
	 * read & write on the socket as part of the sslconnect handshaking
	 * and so consumed during writesome() leaving no data to read
	 */
	if (p_events & kMCSocketEventRead)
		readsome();
	// (the read can have found the end of the connection)
	if ((p_events & kMCSocketEventWrite) && fd != 0)
		writesome();
}

////////////////////////////////////////////////////////////////////////////////

void MCSocket::setselect()
{
	uint2 bioselectstate = 0;
	if (fd)
	{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
		if (connected && !closing && ((!shared && revents != NULL) || accepting || datagram))
#else

		if (connected && !closing && ((!shared && revents != NULL) || accepting))
#endif

			bioselectstate |= BIONB_TESTREAD;
		if (!connected || wevents != NULL)
			bioselectstate |= BIONB_TESTWRITE;
		setselect(bioselectstate);
	}
}

void MCSocket::setselect(uint2 sflags)
{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	long event = FD_CLOSE;
	if (!connected)
		event |= FD_CONNECT;
	if (sflags & BIONB_TESTWRITE)
		event |= FD_WRITE;
	if (sflags & BIONB_TESTREAD)
		event |= FD_READ;

	if (!MCnoui)
	{
		WSAAsyncSelect(fd, sockethwnd, WM_USER, event);
	}
	else
	{
		WSAEventSelect(fd, g_socket_wakeup, event);
	}
#endif
}

////////////////////////////////////////////////////////////////////////////////

#if defined(USE_SOCKET_WATCHER)

static void tell_of_found_sockets(void);

// (It is there until the engine has ended, however it does: the thread may still
// be running then.)
static MCSocketWatcher& s_watcher = *new MCSocketWatcher(tell_of_found_sockets);

static void handle_found_sockets(void *p_context)
{
	MCAutoArray<MCWatchedSocket> t_found;
	s_watcher.TakeFound(t_found);
	for (uindex_t i = 0; i < t_found.Size(); i++)
	{
		// (it can be gone, or go because of the one before it)
		uindex_t t_index;
		if (MCsockets.FindNumber(t_found[i].number, t_index))
			MCsockets[t_index]->handleevents(t_found[i].events);
	}

	MCSocketsUpdateWatch();
	s_watcher.LookAgain();
}

// On the watcher's thread
static void tell_of_found_sockets(void)
{
	MCNotifyPush(handle_found_sockets, nullptr, false, false);
}

bool MCSocketsUpdateWatch(void)
{
	MCAutoArray<MCWatchedSocket> t_watched;
	for (uindex_t i = 0; i < MCsockets.GetCount(); i++)
	{
		MCWatchedSocket t_socket;
		t_socket.number = MCsockets[i]->number;
		t_socket.descriptor = MCsockets[i]->fd;
		t_socket.events = MCsockets[i]->eventswanted();
		if (t_socket.events != 0 && !t_watched.Push(t_socket))
			return false;
	}
	return s_watcher.Watch(t_watched.Ptr(), t_watched.Size());
}

#else

bool MCSocketsUpdateWatch(void)
{
	return true;
}

#endif

////////////////////////////////////////////////////////////////////////////////

void MCSocketsAppendToSocketList(MCSocket *p_socket)
{
	/* UNCHECKED */ MCsockets.Add(p_socket);
	MCSocketsUpdateWatch();
}

void MCSocketsRemoveFromSocketList(uint32_t p_socket_no)
{
	MCsockets.Remove(p_socket_no);
	MCSocketsUpdateWatch();
}

void MCSocketsDeleteAll(void)
{
	MCsockets.Clear();
#if defined(USE_SOCKET_WATCHER)
	s_watcher.Stop();
#endif
}

////////////////////////////////////////////////////////////////////////////////
