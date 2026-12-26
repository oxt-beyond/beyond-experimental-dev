/* Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

// What goes through a socket: the reads and writes that wait for their turn, and
// the messages that tell a script of them. (These were in opensslsocket.cpp.)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "mcio.h"

#include "object.h"
#include "stack.h"
#include "card.h"
#include "mcerror.h"
#include "exec.h"
#include "network-settings.h"

#include "param.h"
#include "util.h"
#include "variable.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "osspec.h"

#include "socket.h"
#include "socket_list.h"
#include "socket_system.h"

extern real8 curtime;

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
extern HWND sockethwnd;
extern "C" char *strdup(const char *);
extern HANDLE g_socket_wakeup;
#endif

#define READ_SOCKET_SIZE  4096

////////////////////////////////////////////////////////////////////////////////

// PM-2015-01-20: [[ Bug 14409 ]] Return nil in case of failure
MCDataRef MCS_read_socket(MCSocket *s, MCExecContext &ctxt, uint4 length, const char *until, MCNameRef mptr)
{
    MCDataRef t_data;
    t_data = nil;
    
	if (s->datagram)
	{
        MCValueAssign(s->message, mptr);
		s->object = ctxt . GetObject();
	}
	else if (s->accepting)
		MCScriptResultSet("can't read from this socket");
	else
	{
		MCSocketread *eptr = new (nothrow) MCSocketread(length, until != nil ? strdup(until) : nil, ctxt . GetObject(), mptr);
		eptr->appendto(s->revents);
		s->setselect();
		if (until == NULL)
		{
			if (length > s->rsize - s->nread)
			{
				MCU_realloc((char **)&s->rbuffer, s->nread,
				            length + s->nread, sizeof(char));
				s->rsize = length + s->nread;
			}
		}
		if (mptr != NULL)
		{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
			if (!MCStartupHasUI())
			{
				s->doread = True;
				SetEvent(g_socket_wakeup);
			}
			else
				PostMessageA(sockethwnd, s->windowmessage(), s->fd, FD_OOB);
#else
			s->doread = True;
#endif
			s->processreadqueue();
			ctxt . SetTheResultToEmpty();
			
		}
		else
		{
			s->waiting = True;

			// SN-2015-05-11: [[ Bug 14466 ]] On a native Windows machine,
			//  the time between the call to WSAAsyncSelect in setselect()
			//  and the call to s->read_done() below might not be enough
			//  to let Windows send the message to MCWindowProc.
            //  If that occurs, with a read until empty, no byte will be
			//  found by read_done, and the read will always return an
			//  an empty value the first time.
			s -> readsome();

			// SN-2015-03-30: [[ Bug 14466 ]] We want a wait to occur
			//  to avoid any tigh script loop such as
			//     repeat forever
			//        read from socket tSocket until empty
			//        if it is not empty then exit repeat
			//     end repeat
			//  to hang: the wait statement, in the following loop, would
			//  never be reached since s->read_done always returns true
			//  when reading until empty.
			bool t_continue;
			t_continue = true;
			MCSocketsUpdateWatch();
			if (MCscreen->wait(0.0, False, True))
			{
				MCScriptResultSet("interrupted");
				t_continue = false;
			}

			while (t_continue)
			{
				if (eptr == s->revents && s->read_done())
				{
					uint4 size = eptr->size;
					if (until != NULL && *until == '\n' && !*(until + 1)
					        && size && s->rbuffer[size - 1] == '\r')
						size--;
					/* UNCHECKED */ MCDataCreateWithBytes((const byte_t *)s->rbuffer, size, t_data);
					s->nread -= eptr->size;
					// MW-2010-11-19: [[ Bug 9182 ]] This should be a memmove (I think)
					memmove(s->rbuffer, s->rbuffer + eptr->size, s->nread);
					break;
				}
				if (s->error != NULL)
				{
					MCScriptResultSet(s->error);
					break;
				}
				if (s->fd == 0)
				{
					MCScriptResultSet("eof");
					break;
				}
				if (curtime > eptr->timeout)
				{
					MCScriptResultSet("timeout");
					break;
				}
				MCU_play();
				if (MCscreen->wait(READ_INTERVAL, False, True))
				{
					MCScriptResultSet("interrupted");
					break;
				}
			}
			eptr->remove(s->revents);
			delete eptr;
			s->waiting = False;
		}
	}
	MCSocketsUpdateWatch();

    // SN-2015-01-29: [[ Bug 14409 ]] The function must return something
    return t_data;
}

void MCS_write_socket(const MCStringRef d, MCSocket *s, MCObject *optr, MCNameRef mptr)
{
	if (s->datagram)
	{
        MCAutoStringRefAsCString temp_d;
        /* UNCHECKED */ temp_d.Lock(d);

        // OXT-Beyond: a sender's name whose listener has closed answers
        // with the error a closed descriptor gave in LiveCode, without
        // touching the descriptor: its number may be someone else's by now
        // (LiveCode sent the datagram through whatever held it)
        if (s->shared && s->orphaned)
        {
            mptr = NULL;
            MCScriptResultSet("error sending datagram");
        }
        else if (s->shared)
		{
            MCAutoCustomPointer<char,MCMemoryDeleteArray> t_name_copy;
            /* UNCHECKED */ MCStringConvertToCString(MCNameGetString(s->name),
                                                     &t_name_copy);

			char *portptr = strchr(*t_name_copy, ':');
			*portptr = '\0';
			struct sockaddr_in to;
			memset((char *)&to, 0, sizeof(to));
			to.sin_family = AF_INET;
			uint2 port = atoi(portptr + 1);
			to.sin_port = MCSwapInt16HostToNetwork(port);
			if (!inet_aton(*t_name_copy, (in_addr *)&to.sin_addr.s_addr)
				|| sendto(s->fd, *temp_d, MCStringGetLength(d), 0,
						  (sockaddr *)&to, sizeof(to)) < 0)
			{
				mptr = NULL;
				MCScriptResultSet("error sending datagram");
			}
		}
		else if (send(s->fd, *temp_d, MCStringGetLength(d), 0) < 0)
		{
			mptr = NULL;
			MCScriptResultSet("error sending datagram");
		}
		if (mptr != NULL)
		{
			MCscreen->delaymessage(optr, mptr, MCNameGetString(s->name));
			s->added = True;
		}
	}
	else
	{
		// MM-2014-02-12: [[ SecureSocket ]] Store against the write if it should be encrypted.
		//  This way, upon securing a socket, all pending writes will remain unencrypted whilst all new writes will be encrypted.
		MCSocketwrite *eptr = new (nothrow) MCSocketwrite(d, optr, mptr, s->secure);
		eptr->appendto(s->wevents);
		s->setselect();
		if (mptr == NULL)
		{
			s->waiting = True;
			if (s->connected)
				s->writesome();
			while (True)
			{
				if (s->error != NULL)
				{
					MCScriptResultSet(s->error);
					break;
				}
				if (s->fd == 0)
				{
					MCScriptResultSet("socket closed");
					break;
				}
				if (curtime > eptr->timeout)
				{
					MCScriptResultSet("timeout");
					break;
				}
				if (s->wevents != NULL && eptr == s->wevents
				        && eptr->done == eptr->size)
					break;
				MCU_play();
				// (it can be the first that has to wait to be written)
				MCSocketsUpdateWatch();
				if (MCscreen->wait(READ_INTERVAL, False, True))
				{
					MCScriptResultSet("interrupted");
					break;
				}
			}
			if (s->wevents != NULL)
			{
				eptr->remove
				(s->wevents);
				delete eptr;
			}
			s->waiting = False;
		}
		else
			if (s->connected)
				s->writesome();
	}
    
	MCSocketsUpdateWatch();
}

////////////////////////////////////////////////////////////////////////////////

MCSocketread::MCSocketread(uint4 s, char *u, MCObject *o, MCNameRef m)
{
	size = s;
	until = u;
	timeout = curtime + MCNetworkConnectionSettings() . socket_timeout;
	optr = o;
	if (m != nil)
        message = MCValueRetain(m);
    else
		message = nil;
}

MCSocketread::~MCSocketread()
{
	MCValueRelease(message);
	// OXT-Beyond: until is a strdup (malloc)
	free(until);
}

MCSocketwrite::MCSocketwrite(MCStringRef d, MCObject *o, MCNameRef m, Boolean securewrite)
{
    char *temp_d;
    /* UNCHECKED */ MCStringConvertToCString(d, temp_d);
	
    buffer = temp_d;
	size = MCStringGetLength(d);
	timeout = curtime + MCNetworkConnectionSettings() . socket_timeout;
	secure = securewrite;
	optr = o;
	done = 0;
	if (m != nil)
        message = MCValueRetain(m);
	else
		message = nil;
}

MCSocketwrite::~MCSocketwrite()
{
	if (message != NULL)
		MCValueRelease(message);
	// OXT-Beyond: buffer is the C string the constructor made with
	//   MCStringConvertToCString (malloc). It was freed with delete, and
	//   only when the write had a message: a write without one leaked it
	MCMemoryDeallocate(buffer);
}

////////////////////////////////////////////////////////////////////////////////

MCSocket::MCSocket(MCNameRef n, MCNameRef f, MCObject *o, MCNameRef m, Boolean d, MCSocketHandle sock, Boolean a, Boolean s, Boolean issecure)
    : from(f)
{
	name = MCValueRetain(n);
	object = o;
	if (m != nil)
        message = MCValueRetain(m);
	else
		message = nil;
	datagram = d;
	accepting = a;
	connected = datagram;
	shared = s;
	orphaned = False;
	fd = sock;
	number = MCsockets.NewNumber();
	closing = doread = added = waiting = False;
	revents = NULL;
	wevents = NULL;
	rbuffer = NULL;
	error = NULL;
	rsize = nread = 0;
	timeout = curtime + MCNetworkConnectionSettings() . socket_timeout;
	_ssl_context = NULL;
	_ssl_conn = NULL;
	sslstate = SSTATE_NONE; // Not on Mac?
	sslverify = False;
	secure = issecure;
	resolve_state = kMCSocketStateNew;
	init(fd);
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
	endhostname = MCValueRetain(kMCEmptyName);
}

MCSocket::~MCSocket()
{
	MCValueRelease(name);
	MCValueRelease(message);
	deletereads();
	deletewrites();

	// OXT-Beyond: MCU_realloc made the read buffer with new[]
	delete[] rbuffer;
    
    delete[] error;
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
	MCValueRelease(endhostname);
}

void MCSocket::deletereads()
{
	while (revents != NULL)
	{
		MCSocketread *eptr = revents->remove(revents);
		delete eptr;
	}
	nread = 0;
}

void MCSocket::deletewrites()
{
	while (wevents != NULL)
	{
		MCSocketwrite *eptr = wevents->remove(wevents);
		delete eptr;
	}
	if (fd != 0)
	{
		if (!shared)
		{
			// OXT-Beyond: a datagram listener's descriptor is shared with
			// the sockets readsome() named after the senders it heard. They
			// keep their names, as they did in LiveCode, but are orphaned:
			// the descriptor they would poll and write through is closing.
			if (datagram && accepting)
				orphansharers();
			close();
		}
		fd = 0;
	}
}

// OXT-Beyond: see deletewrites.
void MCSocket::orphansharers()
{
	for (uindex_t i = 0 ; i < MCsockets.GetCount() ; i++)
	{
		MCSocket *t_socket = MCsockets[i];
		if (t_socket != this && t_socket->shared && t_socket->fd == fd)
			t_socket->orphaned = True;
	}
}

Boolean MCSocket::read_done()
{
	if (revents->until != NULL)
	{
		if (!*revents->until)
		{
			revents->size = nread;
			if (fd == 0)
				MCScriptResultSet("eof");
			return True;
		}
		if (*revents->until != '\004')
		{
			char *sptr = rbuffer;
			char *eptr = rbuffer + nread;
			char *dptr = revents->until;
			while (sptr < eptr)
			{
				if (*sptr++ == *dptr)
				{
					char *tsptr = sptr;
					char *tdptr = dptr + 1;
					while (tsptr < eptr && *tdptr && *tsptr == *tdptr)
					{
						tsptr++;
						tdptr++;
					}
					if (!*tdptr)
					{
						revents->size = tsptr - rbuffer;
						return True;
					}
				}
			}
		}
	}
	else
	{
		if (nread >= revents->size)
		{
			if (revents->size == 0)
			{
				if (nread == 0)
					return False;
				else
				{
					revents->size = nread;
					if (fd == 0)
						MCScriptResultSet("eof");
				}
			}
			return True;
		}
	}
	if (fd == 0 && error == NULL)
	{
		revents->size = nread;
		MCScriptResultSet("eof");
		return True;
	}
	return False;
}

// A connection has come to this listener. The script is told the name of a socket
// of its own for it, which on Windows ends in the number of its handle and not in
// the port that it came from.
void MCSocket::acceptone()
{
	struct sockaddr_in t_address;
	socklen_t t_length = sizeof(t_address);
	MCSocketHandle t_handle = MCS_take_socket(accept(fd, (struct sockaddr *)&t_address, &t_length));
	if (!MCS_valid_socket(t_handle))
		return;

	// (nobody is left who could be told of it, or close it)
	if (!object . IsValid())
	{
		MCS_destroy_socket(t_handle);
		return;
	}

	unsigned long t_no_waiting = 1;
	MCS_socket_ioctl(t_handle, FIONBIO, t_no_waiting);

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	int t_number = (int)t_handle;
	// (it is not secured there, as in LiveCode)
	Boolean t_secure = False;
#else
	int t_number = MCSwapInt16NetworkToHost(t_address.sin_port);
	Boolean t_secure = secure;
#endif

	MCAutoStringRef t_name_string;
	MCNewAutoNameRef t_name;
	/* UNCHECKED */ MCStringFormat(&t_name_string, "%s:%d", inet_ntoa(t_address.sin_addr), t_number);
	/* UNCHECKED */ MCNameCreate(*t_name_string, &t_name);

	MCSocket *t_socket;
	t_socket = new (nothrow) MCSocket(*t_name, NULL, object, NULL, False, t_handle, False, False, t_secure);
	if (t_socket != NULL)
	{
		MCSocketsAppendToSocketList(t_socket);
		t_socket -> connected = True;
		if (t_secure)
			t_socket -> sslaccept();
		t_socket -> setselect();
	}
	MCscreen->delaymessage(object, message, MCNameGetString(*t_name), MCNameGetString(name));
	added = True;
}

void MCSocket::readsome()
{
	struct sockaddr_in addr;
	socklen_t addrsize = sizeof(addr);
	if (datagram)
	{
		int l = 0;
		unsigned long t_available;
		MCS_socket_ioctl(fd, FIONREAD, t_available);
		l = t_available;

		char *dbuffer = new (nothrow) char[l + 1]; // don't allocate 0
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

		l++; // Not on MacOS/UNIX?
		if ((l = recvfrom(fd, dbuffer, l, 0, (struct sockaddr *)&addr, &addrsize))
		        == SOCKET_ERROR)
		{
			delete[] dbuffer;
			error = new (nothrow) char[21 + I4L];
			sprintf(error, "Error %d on socket", WSAGetLastError());
			doclose();
		}
#else
		if ((l = recvfrom(fd, dbuffer, l, 0,
						  (struct sockaddr *)&addr, &addrsize)) < 0)
		{
			delete[] dbuffer;
			if (!doread && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
			{
				error = new (nothrow) char[21 + I4L];
				sprintf(error, "Error %d reading socket", errno);
				doclose();
			}
		}
#endif
		else
		{
			if (message != NULL && object . IsValid())
			{
				char *t = inet_ntoa(addr.sin_addr);
				MCAutoStringRef n;
				MCNewAutoNameRef t_name;
				/* UNCHECKED */ MCStringCreateMutable(strlen(t) + U2L, &n);
				/* UNCHECKED */ MCStringAppendFormat(*n, "%s:%d", t, MCSwapInt16NetworkToHost(addr.sin_port));
				/* UNCHECKED */ MCNameCreate(*n, &t_name);
				uindex_t index;
				if (accepting && !IO_findsocket(*t_name, index))
				{
                    MCSocket *t_socket;
                    t_socket = new (nothrow) MCSocket(*t_name, NULL, object, NULL, True, fd, False, True,False);
                    if (t_socket != NULL)
                        MCSocketsAppendToSocketList(t_socket);
				}
				else if (accepting && MCsockets[index]->shared
				         && MCsockets[index]->orphaned)
				{
					// OXT-Beyond: the sender's name was left by a listener
					// that has closed. Answering it goes through this one
					// now. (In LiveCode a write to it went through whatever
					// held the closed listener's descriptor number, which
					// was this listener only when it happened to be given
					// the same number.)
					MCsockets[index]->fd = fd;
					MCsockets[index]->object = object;
					MCsockets[index]->orphaned = False;
				}
				
				MCAutoDataRef t_data;
				if (MCDataCreateWithBytes((const byte_t *)dbuffer, l, &t_data))
				{
					MCParameter *params = new (nothrow) MCParameter;
					params->setvalueref_argument(*t_name);
					params->setnext(new (nothrow) MCParameter);
					params->getnext()->setvalueref_argument(*t_data);
					params->getnext()->setnext(new (nothrow) MCParameter);
					params->getnext()->getnext()->setvalueref_argument(name);
					MCscreen->addmessage(object, message, curtime, params);
				}
			}
			delete[] dbuffer;
		}
		added = True;
		doread = False;
	}
	else
	{
		if (accepting)
		{
			acceptone();
			added = True;
		}
		else
		{
			if (fd != 0)
			{
				int l = 0;
				if (secure)
					l = READ_SOCKET_SIZE * 16;
				else
				{
					unsigned long t_available;
					MCS_socket_ioctl(fd, FIONREAD, t_available);
					l = t_available;

					if (l == 0) l++; // don't read 0
				}
				uint4 newsize = nread + l;
				if (newsize > rsize)
				{
					newsize += READ_SOCKET_SIZE;
					MCU_realloc((char **)&rbuffer, nread, newsize, sizeof(char));
					if (rbuffer == NULL)
					{
						error = strclone("Out of memory");
						doclose();

						return;
					}
					rsize = newsize;
				}
				errno = 0;
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

				// MM-2014-02-12: [[ SecureSocket ]] If a scoket is secured, all data read should be assumed to be encrypted.
				if ((l = read(rbuffer + nread, l, secure)) <= 0 || l == SOCKET_ERROR )
				{
					int wsaerr = WSAGetLastError();
					// OXT-Beyond: see the other platforms' test below.
					if ((sslstate & SSTATE_FATALERROR) ||
					    (!doread && errno != EAGAIN && wsaerr != WSAEWOULDBLOCK && wsaerr != WSAENOTCONN && errno != EINTR))
					{
#else
				// MM-2014-02-12: [[ SecureSocket ]] If a scoket is secured, all data read should be assumed to be encrypted.
				if ((l = read(rbuffer + nread, l, secure)) <= 0)
				{
					// OXT-Beyond: a read the script asked for (doread) may
					// find nothing yet, and that is no error; but a handshake
					// that failed in it is (SSTATE_FATALERROR). It was taken
					// for "nothing yet", so with a `read ... with message`
					// waiting when the handshake finished, a certificate for
					// another host was accepted and the next read delivered
					// the server's data. LiveCode had the same hole.
					if ((sslstate & SSTATE_FATALERROR) ||
					    (!doread && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
					{
#endif
						if (errno != 0)
						{
							if (secure)
								error = sslgraberror();
							else
							{
								error = new (nothrow) char[21 + I4L];
								sprintf(error, "Error %d reading socket", errno);
							}
						}
						doend();

						return;
					}
				}
				else
				{
					nread += l;
					if (revents != NULL)
						revents->timeout = curtime + MCNetworkConnectionSettings() . socket_timeout;
				}
			}
			doread = False;
			processreadqueue();
		}
	}
}

// Answers the reads with a message that enough has come for. One without a message
// is that of a command that waits, and always the last: it takes what is there
// itself, when its turn has come (MCS_read_socket). The others are answered while a
// command waits too. LiveCode left them for later then, which could be never.
void MCSocket::processreadqueue()
{
	while (revents != NULL && revents->message != NULL)
	{
		if (read_done())
		{
			uint4 size = revents->size;
			if (size > 1 && revents->until != NULL && *revents->until == '\n'
			        && !*(revents->until + 1) && rbuffer[size - 1] == '\r')
				rbuffer[--size] = '\n';

			MCAutoDataRef t_data;
			/* UNCHECKED */ MCDataCreateWithBytes((const byte_t *)rbuffer, size, &t_data);
			
			nread -= revents->size;
			// MW-2010-11-19: [[ Bug 9182 ]] This should be a memmove (I think)
			memmove(rbuffer, rbuffer + revents->size, nread);
			MCSocketread *e = revents->remove
			                  (revents);
			if (e -> optr . IsValid())
			{
				MCParameter *params = new (nothrow) MCParameter;
				params->setvalueref_argument(name);
				params->setnext(new MCParameter);
				params->getnext()->setvalueref_argument(*t_data);
				MCscreen->addmessage(e->optr, e->message, curtime, params);
			}
			delete e;
			if (nread == 0 && fd == 0)
			{
				// (once: a read after this one, which there is nothing
				// left for, is not answered)
				while (revents != NULL && revents->message != NULL)
					delete revents->remove(revents);
				if (object . IsValid())
					MCscreen->delaymessage(object, MCM_socket_closed, MCNameGetString(name));
			}
			added = True;
		}
		else
			break;
	}
}

void MCSocket::writesome()
{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	if (!connected && message != NULL && object . IsValid())
	{
#else
	if (!accepting && !connected && message != NULL && object . IsValid())
	{
#endif
		MCscreen->delaymessage(object, message, MCNameGetString(name));
		added = True;
		MCValueRelease(message);
		message = NULL;
	}

	connected = True;
	while (wevents != NULL)
	{
		uint4 towrite = wevents->size - wevents->done;

		// MM-2014-02-12: [[ SecureSocket ]] The write should only be encrypted if the write object has been flagged as secured.
		//  (Was previously using the secure flag stored against the socket).
		int4 nwritten = write( wevents->buffer + wevents->done, towrite, wevents->secure);
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

		if (nwritten == SOCKET_ERROR)
		{
			int wsaerr = WSAGetLastError();
			if (wsaerr != WSAEWOULDBLOCK && wsaerr != WSAENOTCONN && errno != EAGAIN)
#else
		if (nwritten == -1)
		{
			if (errno == EPIPE)
#endif
			{
				if (secure)
					error = sslgraberror();
				else
				{
					error = new (nothrow) char[16 + I4L];
					sprintf(error, "Error %d on socket", errno);
				}
				doclose();
			}
			break;
		}
		else
		{
			wevents->done += nwritten;
			wevents->timeout = curtime + MCNetworkConnectionSettings() . socket_timeout;
			if (wevents->done == wevents->size && wevents->message != NULL)
			{
				MCSocketwrite *e = wevents->remove
				                   (wevents);
                if (e -> optr . IsValid())
                    MCscreen->delaymessage(e->optr, e->message, MCNameGetString(name));
				
                added = True;
				delete e;
			}
			else
				break;
		}
	}
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	if (closing && wevents == NULL)
#else
	if (closing && (wevents == NULL || errno == EPIPE))
	//secure && sslstate & SSTATE_RETRYREAD)) {
#endif
	{
		waiting = True;
		doclose();
	}
}

void MCSocket::doclose()
{
	deletewrites();

	if (!waiting)
	{
		if (error != NULL)
		{
            if (object . IsValid())
            {
                MCAutoStringRef t_error;
                /* UNCHECKED */ MCStringCreateWithCString(error, &t_error);
                MCscreen->delaymessage(object, MCM_socket_error, MCNameGetString(name), *t_error);
            }
			added = True;
		}
		else
			if (nread == 0)
			{
				if (object . IsValid())
                    MCscreen->delaymessage(object, MCM_socket_closed, MCNameGetString(name));
				added = True;
			}
	}
}

// Where something has come that no read has taken, a read with a message waits for
// more: this is the time to give it what there is ("until eof" waits for nothing
// else), and the last one sends socketClosed. That was so in a Windows engine with
// windows; the others left such a read to its timeout, again and again.
void MCSocket::doend()
{
	doclose();
	if (error == NULL && nread != 0)
		processreadqueue();
}

Boolean MCSocket::init(MCSocketHandle newfd)
{
	fd = newfd;
	return True;
}

void MCSocket::close()
{

	if (fd)
	{
		if (secure)
			sslclose();
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
		closesocket(fd);
#else

		::close(fd);
#endif

		fd = 0;
		// (as long as the descriptor is watched, the other end does not hear of
		// this on Linux)
		MCSocketsUpdateWatch();
	}
}

// MM-2014-02-12: [[ SecureSocket ]] Updated to pass in if this write should be encrypted, rather than checking against socket.
int4 MCSocket::write(const char *buffer, uint4 towrite, Boolean securewrite)
{
	if (securewrite)
		return sslwrite(buffer, towrite);

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	return send(fd, buffer, towrite, 0);
#else
	return ::write(fd, buffer, towrite);
#endif
}

// MM-2014-02-12: [[ SecureSocket ]] Updated to pass in if this read is encrypted, rather than checking against socket.
int4 MCSocket::read(char *buffer, uint4 toread, Boolean secureread)
{
	if (secureread)
		return sslread(buffer, toread);

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	return recv(fd, buffer, toread, 0);
#else
	return ::read(fd, buffer, toread);
#endif
}

////////////////////////////////////////////////////////////////////////////////
