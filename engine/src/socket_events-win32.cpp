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

// How the engine hears of its sockets on Windows, which sends a message, or sets an event
// for an engine that has no windows, which then asks for it (dskw32wait.cpp).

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

////////////////////////////////////////////////////////////////////////////////

void OXTSocket::setselect(uint2 sflags)
{
	long event = FD_CLOSE;
	if (!connected)
		event |= FD_CONNECT;
	if (sflags & BIONB_TESTWRITE)
		event |= FD_WRITE;
	if (sflags & BIONB_TESTREAD)
		event |= FD_READ;

	askfor(event);
}

bool OXTWindowsSocketsHaveWindow(void)
{
#if defined(_WINDOWS_SERVER)
	// (In LiveCode its sockets asked for messages to a window that it did not have: none was
	// ever connected.)
	return false;
#else
	return OXTStartupHasUI();
#endif
}

// A window has the messages from WM_USER to WM_APP for itself. The first few are those that
// any window of the engine can get (w32dc.h).
static const UINT kFirstSocketMessage = WM_USER + 0x100;

UINT OXTSocket::windowmessage() const
{
	return kFirstSocketMessage + UINT(number % (WM_APP - kFirstSocketMessage));
}

bool OXTSocket::askfor(long p_events)
{
	if (!OXTWindowsSocketsHaveWindow())
		return WSAEventSelect(fd, OXTWindowsGetSocketEvent(), p_events) == 0;

	// What Windows has posted stays in the queue when the socket is closed, and the next
	// socket gets its descriptor. (All of them had one message in LiveCode. So a socket that
	// was opened in the handler that had closed another could end at once, with the other's
	// error or without one.)
	return WSAAsyncSelect(fd, OXTWindowsGetSocketWindow(), windowmessage(), p_events) == 0;
}

bool OXTSocketsUpdateWatch(void)
{
	return true;
}

void OXTSocketsStopWatch(void)
{
}

////////////////////////////////////////////////////////////////////////////////

#if defined(_WINDOWS_DESKTOP)

void OXTSocketsReadWhatIsLeft(void)
{
	// (With nothing left, a read was answered in LiveCode too, and socketClosed came a
	// second time with that, if a message was there before the engine had let go of the
	// socket.)
	for (uindex_t i = 0; i < OXTsockets.GetCount(); i++)
		if (OXTsockets[i]->fd == 0 && OXTsockets[i]->nread != 0)
			OXTsockets[i]->readsome();
}

bool OXTSocketsHandleWindowMessage(HWND p_window, UINT p_message, WPARAM wParam, LPARAM lParam)
{
	if (p_window != OXTWindowsGetSocketWindow() || p_message < kFirstSocketMessage || p_message >= WM_APP)
		return false;

	OXTSocketsReadWhatIsLeft();

	uindex_t i;
	for (i = 0 ; i < OXTsockets.GetCount() ; i++)
		if (wParam == OXTsockets[i]->fd && p_message == OXTsockets[i]->windowmessage())
			break;
	if (i < OXTsockets.GetCount())
	{
		if (WSAGETSELECTERROR(lParam))
		{
			OXTsockets[i]->error = new (nothrow) char[16 + I4L];
			snprintf(OXTsockets[i]->error, 16 + I4L, "Error %d on socket",
			        WSAGETSELECTERROR(lParam));
			OXTsockets[i]->doclose();
		}
		else
		{
			/* I.M
			 * TODO - look in to this further:
			 * we sometimes get FD_READ, but there's no data ready to read
			 * so trying to read when using SSL results in us getting stuck
			 * in SSTATE_RETRYREAD, which won't be cleared until data is
			 * available to read.  As a quick fix, we can check the socket with select()
			 */
			int t_events = 0;
			TIMEVAL t_time = {0,0};
			fd_set rmaskfd, wmaskfd, emaskfd;
			FD_ZERO(&rmaskfd);
			FD_ZERO(&wmaskfd);
			FD_ZERO(&emaskfd);
			FD_SET(wParam, &rmaskfd);
			FD_SET(wParam, &emaskfd);
			select(0, &rmaskfd, &wmaskfd, &emaskfd, &t_time);
			if (FD_ISSET(wParam, &emaskfd))
				t_events = t_events;
			if (FD_ISSET(wParam, &rmaskfd))
				t_events |= FD_READ;
			if (FD_ISSET(wParam, &wmaskfd))
				t_events |= FD_WRITE;
			switch (WSAGETSELECTEVENT(lParam))
			{
			case FD_OOB: // bogus, from OXTS_read_socket
			case FD_READ:
				if (t_events & FD_READ)
					OXTsockets[i]->readsome();
				break;
			case FD_WRITE:
				OXTsockets[i]->writesome();
				OXTsockets[i]->setselect();
				break;
			case FD_CONNECT:
				OXTsockets[i]->writesome();
				OXTsockets[i]->readsome();
				OXTsockets[i]->setselect();
				break;
			case FD_ACCEPT:
				OXTsockets[i]->acceptone();
				break;
			case FD_CLOSE:
				OXTsockets[i]->readsome();
#ifdef OXTSSL

				if (OXTsockets[i]->fd != 0 && !OXTsockets[i]->secure)
#else

				if (OXTsockets[i]->fd != 0)
#endif

					OXTsockets[i]->doend();
				break;
			}
		}
	}
	return true;
}

#endif

struct ReadySocket
{
	uint64_t number;
	uint32_t events;
};

// Asks about the sockets from p_first on, as many as select() takes at once, and
// adds those that something can be done with
static void ask_sockets(uindex_t p_first, OXTAutoArray<ReadySocket>& x_ready)
{
	uindex_t t_last = OXTMin(p_first + FD_SETSIZE, OXTsockets.GetCount());
	fd_set t_read, t_write, t_exception;
	FD_ZERO(&t_read);
	FD_ZERO(&t_write);
	FD_ZERO(&t_exception);
	for (uindex_t i = p_first; i < t_last; i++)
	{
		uint32_t t_events = OXTsockets[i]->eventswanted();
		if (t_events & kOXTSocketEventRead)
			FD_SET(OXTsockets[i]->fd, &t_read);
		if (t_events & kOXTSocketEventWrite)
			FD_SET(OXTsockets[i]->fd, &t_write);
		if (t_events & kOXTSocketEventException)
			FD_SET(OXTsockets[i]->fd, &t_exception);
	}

	// (it fails when it is asked about none)
	struct timeval t_no_time = {0, 0};
	if (t_read.fd_count + t_write.fd_count + t_exception.fd_count == 0 ||
	    select(0, &t_read, &t_write, &t_exception, &t_no_time) <= 0)
		return;

	for (uindex_t i = p_first; i < t_last; i++)
	{
		ReadySocket t_socket;
		t_socket.number = OXTsockets[i]->number;
		t_socket.events = 0;
		if (FD_ISSET(OXTsockets[i]->fd, &t_read))
			t_socket.events |= kOXTSocketEventRead;
		if (FD_ISSET(OXTsockets[i]->fd, &t_write))
			t_socket.events |= kOXTSocketEventWrite;
		if (FD_ISSET(OXTsockets[i]->fd, &t_exception))
			t_socket.events |= kOXTSocketEventException;
		// (a sender that a listener has heard has the listener's descriptor)
		if ((t_socket.events & OXTsockets[i]->eventswanted()) != 0)
			OXTMust(x_ready.Push(t_socket));
	}
}

static void ask_all_sockets(OXTAutoArray<ReadySocket>& r_ready)
{
	for (uindex_t i = 0; i < OXTsockets.GetCount(); i += FD_SETSIZE)
		ask_sockets(i, r_ready);
}

bool OXTSocketsAnyReady(void)
{
	OXTAutoArray<ReadySocket> t_ready;
	ask_all_sockets(t_ready);
	return t_ready.Size() != 0;
}

bool OXTSocketsHandleReady(void)
{
	OXTAutoArray<ReadySocket> t_ready;
	ask_all_sockets(t_ready);
	for (uindex_t i = 0; i < t_ready.Size(); i++)
	{
		// (it can be gone, or go because of the one before it)
		uindex_t t_index;
		if (OXTsockets.FindNumber(t_ready[i].number, t_index))
			OXTsockets[t_index]->handleevents(t_ready[i].events);
	}
	return t_ready.Size() != 0;
}

bool OXTSocketsHandleAsked(void)
{
	for (uindex_t i = 0; i < OXTsockets.GetCount(); i++)
	{
		// (A secure one is asked when it is connected: that starts the handshake.)
		if (OXTsockets[i]->doread && (OXTsockets[i]->connected || !OXTsockets[i]->secure))
		{
			OXTsockets[i]->readsome();
			i = 0;
		}
	}

	bool t_any = false;
	for (uindex_t i = 0; i < OXTsockets.GetCount(); i++)
	{
		OXTSocket *t_socket = OXTsockets[i];
		if (t_socket->added && t_socket->fd != 0 && t_socket->resolve_state != kOXTSocketStateResolving
		    && t_socket->resolve_state != kOXTSocketStateError)
		{
			t_socket->added = False;
			t_any = true;
		}
	}
	return t_any;
}
