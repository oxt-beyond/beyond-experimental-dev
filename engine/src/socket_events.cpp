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

// What a socket wants to hear of, and what the engine does when something can be done
// with it. How the engine hears of it is each system's: a thread waits for it on Linux,
// macOS and Android (socket_events-posix.cpp), and Windows sends a message
// (socket_events-win32.cpp).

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

// While a secure connection waits for the other end's part of the handshake, there
// is nothing to write to it. (In LiveCode it was written to all the same, again and
// again, which kept a processor busy for as long as it took.)
bool OXTSocket::awaitsanswer() const
{
	return connected && (sslstate & SSTATE_AWAITANSWER) != 0;
}

uint32_t OXTSocket::eventswanted() const
{
	if (fd == 0 || resolve_state == kOXTSocketStateResolving || resolve_state == kOXTSocketStateError)
		return 0;

	// The descriptor of a sender that a listener has heard is the listener's,
	// which has its own events. An orphan's is closed, or by now someone else's.
	// (In LiveCode it was asked about all the same, and as that failed at once,
	// the engine kept a processor busy until it quit.)
	if (shared || orphaned)
		return 0;

	// A write without a message is that of a command that waits (OXTS_write_socket).
	// Once all of it is written that command is over, though it may not have looked
	// yet, and whatever comes now is for after it. (In LiveCode the other end could
	// have answered and closed the connection by the time the command looked, on a
	// busy computer. The result was then that of a write that had failed, and
	// socketClosed did not come.)
	if (wevents != NULL && wevents->message == NULL && wevents->done == wevents->size)
		return 0;

	uint32_t t_events = 0;
	if (accepting || (connected && !closing) || awaitsanswer())
		t_events |= kOXTSocketEventRead;
	if (!accepting && (!connected || wevents != NULL) && !awaitsanswer())
		t_events |= kOXTSocketEventWrite;
	// (a command that waits for this socket does not hear of it: handleevents)
	if (!waiting)
		t_events |= kOXTSocketEventException;
	return t_events;
}

void OXTSocket::handleevents(uint32_t p_events)
{
	// What was found can be of no interest any more: the socket has been closed,
	// say, and is only there for what is still to be written
	p_events &= eventswanted();

	if (p_events & kOXTSocketEventException)
	{
		error = strclone("select error");
		doclose();
		return;
	}

	/* read first here, otherwise a situation can arise when select indicates
	 * read & write on the socket as part of the sslconnect handshaking
	 * and so consumed during writesome() leaving no data to read
	 */
	if (p_events & kOXTSocketEventRead)
		readsome();
	// (the read can have found the end of the connection)
	if ((p_events & kOXTSocketEventWrite) && fd != 0)
	{
		writesome();
		beginhandshake();
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTSocket::setselect()
{
	uint2 bioselectstate = 0;
	if (fd)
	{
		if (connected && !closing && ((!shared && revents != NULL) || accepting || datagram))
			bioselectstate |= BIONB_TESTREAD;
		if (!connected || wevents != NULL)
			bioselectstate |= BIONB_TESTWRITE;
		if (awaitsanswer())
			bioselectstate = BIONB_TESTREAD;
		setselect(bioselectstate);
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTSocketsAppendToSocketList(OXTSocket *p_socket)
{
	/* UNCHECKED */ OXTsockets.Add(p_socket);
	OXTSocketsUpdateWatch();
}

void OXTSocketsRemoveFromSocketList(uint32_t p_socket_no)
{
	OXTsockets.Remove(p_socket_no);
	OXTSocketsUpdateWatch();
}

void OXTSocketsDeleteAll(void)
{
	OXTsockets.Clear();
	OXTSocketsStopWatch();
}

////////////////////////////////////////////////////////////////////////////////
