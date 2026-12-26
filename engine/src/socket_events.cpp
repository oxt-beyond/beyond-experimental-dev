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
// Windows sends a message, or sets an event for an engine that has no windows,
// which then asks for it (dskw32wait.cpp). The server engines never ask, as in
// LiveCode.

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

// While a secure connection waits for the other end's part of the handshake, there
// is nothing to write to it. (In LiveCode it was written to all the same, again and
// again, which kept a processor busy for as long as it took.)
bool MCSocket::awaitsanswer() const
{
	return connected && (sslstate & SSTATE_AWAITANSWER) != 0;
}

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
	if (accepting || (connected && !closing) || awaitsanswer())
		t_events |= kMCSocketEventRead;
	if (!accepting && (!connected || wevents != NULL) && !awaitsanswer())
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
		if (awaitsanswer())
			bioselectstate = BIONB_TESTREAD;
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

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

struct ReadySocket
{
	uint64_t number;
	uint32_t events;
};

// Asks about the sockets from p_first on, as many as select() takes at once, and
// adds those that something can be done with
static void ask_sockets(uindex_t p_first, MCAutoArray<ReadySocket>& x_ready)
{
	uindex_t t_last = MCMin(p_first + FD_SETSIZE, MCsockets.GetCount());
	fd_set t_read, t_write, t_exception;
	FD_ZERO(&t_read);
	FD_ZERO(&t_write);
	FD_ZERO(&t_exception);
	for (uindex_t i = p_first; i < t_last; i++)
	{
		uint32_t t_events = MCsockets[i]->eventswanted();
		if (t_events & kMCSocketEventRead)
			FD_SET(MCsockets[i]->fd, &t_read);
		if (t_events & kMCSocketEventWrite)
			FD_SET(MCsockets[i]->fd, &t_write);
		if (t_events & kMCSocketEventException)
			FD_SET(MCsockets[i]->fd, &t_exception);
	}

	// (it fails when it is asked about none)
	struct timeval t_no_time = {0, 0};
	if (t_read.fd_count + t_write.fd_count + t_exception.fd_count == 0 ||
	    select(0, &t_read, &t_write, &t_exception, &t_no_time) <= 0)
		return;

	for (uindex_t i = p_first; i < t_last; i++)
	{
		ReadySocket t_socket;
		t_socket.number = MCsockets[i]->number;
		t_socket.events = 0;
		if (FD_ISSET(MCsockets[i]->fd, &t_read))
			t_socket.events |= kMCSocketEventRead;
		if (FD_ISSET(MCsockets[i]->fd, &t_write))
			t_socket.events |= kMCSocketEventWrite;
		if (FD_ISSET(MCsockets[i]->fd, &t_exception))
			t_socket.events |= kMCSocketEventException;
		// (a sender that a listener has heard has the listener's descriptor)
		if ((t_socket.events & MCsockets[i]->eventswanted()) != 0)
			/* UNCHECKED */ x_ready.Push(t_socket);
	}
}

static void ask_all_sockets(MCAutoArray<ReadySocket>& r_ready)
{
#if !defined(_WINDOWS_SERVER)
	for (uindex_t i = 0; i < MCsockets.GetCount(); i += FD_SETSIZE)
		ask_sockets(i, r_ready);
#endif
}

bool MCSocketsAnyReady(void)
{
	MCAutoArray<ReadySocket> t_ready;
	ask_all_sockets(t_ready);
	return t_ready.Size() != 0;
}

bool MCSocketsHandleReady(void)
{
	MCAutoArray<ReadySocket> t_ready;
	ask_all_sockets(t_ready);
	for (uindex_t i = 0; i < t_ready.Size(); i++)
	{
		// (it can be gone, or go because of the one before it)
		uindex_t t_index;
		if (MCsockets.FindNumber(t_ready[i].number, t_index))
			MCsockets[t_index]->handleevents(t_ready[i].events);
	}
	return t_ready.Size() != 0;
}

bool MCSocketsHandleAsked(void)
{
	for (uindex_t i = 0; i < MCsockets.GetCount(); i++)
	{
		// (A secure one is asked when it is connected: that starts the handshake.)
		if (MCsockets[i]->doread && (MCsockets[i]->connected || !MCsockets[i]->secure))
		{
			MCsockets[i]->readsome();
			i = 0;
		}
	}

	bool t_any = false;
	for (uindex_t i = 0; i < MCsockets.GetCount(); i++)
	{
		MCSocket *t_socket = MCsockets[i];
		if (t_socket->added && t_socket->fd != 0 && t_socket->resolve_state != kMCSocketStateResolving
		    && t_socket->resolve_state != kMCSocketStateError)
		{
			t_socket->added = False;
			t_any = true;
		}
	}
	return t_any;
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
