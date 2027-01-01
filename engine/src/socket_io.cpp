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
#include "oxtio.h"

#include "command-host.h"
#include "object.h"
#include "exec.h"
#include "oxtstring.h"
#include "oxtutility.h"
#include "network-settings.h"

#include "startup.h"
#include "osspec.h"

#include "socket.h"
#include "socket_events.h"
#include "socket_list.h"
#include "socket_system.h"

#define READ_SOCKET_SIZE  4096

// What a script is told when there is no memory for what has come, or for what it
// writes: in the result, or with socketError
static const char kOutOfMemory[] = "Out of memory";

////////////////////////////////////////////////////////////////////////////////

// PM-2015-01-20: [[ Bug 14409 ]] Return nil in case of failure
OXTDataRef OXTS_read_socket(OXTSocket *s, OXTExecContext &ctxt, uint4 length, const char *until, OXTNameRef mptr)
{
    OXTDataRef t_data;
    t_data = nil;
    
	if (s->datagram)
	{
        OXTValueAssign(s->message, mptr);
		s->object = ctxt . GetObject();
	}
	else if (s->accepting)
		OXTsockets.GetScriptHost()->SetResult("can't read from this socket");
	else
	{
		OXTAutoMallocPointer<char> t_until;
		if (until != nil && !OXTCStringClone(until, &t_until))
		{
			OXTsockets.GetScriptHost()->SetResult(kOutOfMemory);
			return nil;
		}
		OXTSocketread *eptr = new (nothrow) OXTSocketread(length, t_until . Release(), ctxt . GetObject(), mptr);
		eptr->appendto(s->revents);
		s->setselect();
		if (until == NULL)
		{
			// (Without memory for all of it, readsome gets some for what has come)
			if (length > s->rsize - s->nread && length <= UINT32_MAX - s->nread
				&& OXTU_tryrealloc(&s->rbuffer, s->nread, length + s->nread, sizeof(char)))
				s->rsize = length + s->nread;
		}
		if (mptr != NULL)
		{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
			if (!OXTStartupHasUI())
			{
				s->doread = True;
				SetEvent(OXTWindowsGetSocketEvent());
			}
			else
				PostMessageA(OXTWindowsGetSocketWindow(), s->windowmessage(), s->fd, FD_OOB);
#else
			s->doread = True;
#endif
			s->beginhandshake();
			s->processreadqueue();
			OXTsockets.GetScriptHost()->ClearResult();
			
		}
		else
		{
			s->waiting = True;

			// SN-2015-05-11: [[ Bug 14466 ]] On a native Windows machine,
			//  the time between the call to WSAAsyncSelect in setselect()
			//  and the call to s->read_done() below might not be enough
			//  to let Windows send the message to OXTWindowProc.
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
			OXTSocketsUpdateWatch();
			if (OXTsockets.GetScriptHost()->Wait(0.0, true))
			{
				OXTsockets.GetScriptHost()->SetResult("interrupted");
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
					// (What there is no memory for stays, for the next read)
					if (!OXTDataCreateWithBytes((const byte_t *)s->rbuffer, size, t_data))
					{
						OXTsockets.GetScriptHost()->SetResult(kOutOfMemory);
						break;
					}
					s->nread -= eptr->size;
					// MW-2010-11-19: [[ Bug 9182 ]] This should be a memmove (I think)
					memmove(s->rbuffer, s->rbuffer + eptr->size, s->nread);
					break;
				}
				if (s->error != NULL)
				{
					OXTsockets.GetScriptHost()->SetResult(s->error);
					break;
				}
				if (s->fd == 0)
				{
					OXTsockets.GetScriptHost()->SetResult("eof");
					break;
				}
				if (OXTS_lasttime() > eptr->timeout)
				{
					OXTsockets.GetScriptHost()->SetResult("timeout");
					break;
				}
				OXTsockets.GetScriptHost()->KeepPlaying();
				if (OXTsockets.GetScriptHost()->Wait(READ_INTERVAL, true))
				{
					OXTsockets.GetScriptHost()->SetResult("interrupted");
					break;
				}
			}
			eptr->remove(s->revents);
			delete eptr;
			s->waiting = False;
		}
	}
	OXTSocketsUpdateWatch();

    // SN-2015-01-29: [[ Bug 14409 ]] The function must return something
    return t_data;
}

void OXTS_write_socket(const OXTStringRef d, OXTSocket *s, OXTObject *optr, OXTNameRef mptr)
{
	if (s->datagram)
	{
        // OXT-Beyond: (as long as it is itself: the text can have more units
        // than it has chars, and what is behind them in the memory went out)
        OXTAutoStringRefAsCString temp_d;
        bool t_has_text = temp_d.Lock(d);

        // OXT-Beyond: a sender's name whose listener has closed answers
        // with the error a closed descriptor gave in LiveCode, without
        // touching the descriptor: its number may be someone else's by now
        // (LiveCode sent the datagram through whatever held it)
        if (!t_has_text || (s->shared && s->orphaned))
        {
            mptr = NULL;
            OXTsockets.GetScriptHost()->SetResult("error sending datagram");
        }
        else if (s->shared)
		{
            OXTAutoCustomPointer<char,OXTMemoryDeleteArray> t_name_copy;
            OXTMust(OXTStringConvertToCString(OXTNameGetString(s->name), &t_name_copy));

			char *portptr = strchr(*t_name_copy, ':');
			*portptr = '\0';
			struct sockaddr_in to;
			memset((char *)&to, 0, sizeof(to));
			to.sin_family = AF_INET;
			uint2 port = atoi(portptr + 1);
			to.sin_port = OXTSwapInt16HostToNetwork(port);
			if (!inet_aton(*t_name_copy, (in_addr *)&to.sin_addr.s_addr)
				|| sendto(s->fd, *temp_d, temp_d.Size(), 0,
						  (sockaddr *)&to, sizeof(to)) < 0)
			{
				mptr = NULL;
				OXTsockets.GetScriptHost()->SetResult("error sending datagram");
			}
		}
		else if (send(s->fd, *temp_d, temp_d.Size(), 0) < 0)
		{
			mptr = NULL;
			OXTsockets.GetScriptHost()->SetResult("error sending datagram");
		}
		if (mptr != NULL)
		{
			OXTsockets.GetScriptHost()->Send(optr, mptr, OXTNameGetString(s->name));
			s->added = True;
		}
	}
	else
	{
		// MM-2014-02-12: [[ SecureSocket ]] Store against the write if it should be encrypted.
		//  This way, upon securing a socket, all pending writes will remain unencrypted whilst all new writes will be encrypted.
		OXTAutoMallocPointer<char> t_buffer;
		if (!OXTStringConvertToCString(d, &t_buffer))
		{
			OXTsockets.GetScriptHost()->SetResult(kOutOfMemory);
			return;
		}
		OXTSocketwrite *eptr = new (nothrow) OXTSocketwrite(t_buffer . Release(), OXTStringGetLength(d), optr, mptr, s->secure);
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
					OXTsockets.GetScriptHost()->SetResult(s->error);
					break;
				}
				if (s->fd == 0)
				{
					OXTsockets.GetScriptHost()->SetResult("socket closed");
					break;
				}
				if (OXTS_lasttime() > eptr->timeout)
				{
					OXTsockets.GetScriptHost()->SetResult("timeout");
					break;
				}
				if (s->wevents != NULL && eptr == s->wevents
				        && eptr->done == eptr->size)
					break;
				OXTsockets.GetScriptHost()->KeepPlaying();
				// (it can be the first that has to wait to be written)
				OXTSocketsUpdateWatch();
				if (OXTsockets.GetScriptHost()->Wait(READ_INTERVAL, true))
				{
					OXTsockets.GetScriptHost()->SetResult("interrupted");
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
    
	OXTSocketsUpdateWatch();
}

////////////////////////////////////////////////////////////////////////////////

OXTSocketread::OXTSocketread(uint4 s, char *u, OXTObject *o, OXTNameRef m)
{
	size = s;
	until = u;
	timeout = OXTS_lasttime() + OXTNetworkConnectionSettings() . socket_timeout;
	optr = o;
	if (m != nil)
        message = OXTValueRetain(m);
    else
		message = nil;
}

OXTSocketread::~OXTSocketread()
{
	OXTValueRelease(message);
	OXTMemoryDeleteArray(until);
}

OXTSocketwrite::OXTSocketwrite(char *p_buffer, uint4 p_size, OXTObject *o, OXTNameRef m, Boolean securewrite)
{
	buffer = p_buffer;
	size = p_size;
	timeout = OXTS_lasttime() + OXTNetworkConnectionSettings() . socket_timeout;
	secure = securewrite;
	optr = o;
	done = 0;
	if (m != nil)
        message = OXTValueRetain(m);
	else
		message = nil;
}

OXTSocketwrite::~OXTSocketwrite()
{
	if (message != NULL)
		OXTValueRelease(message);
	OXTMemoryDeleteArray(buffer);
}

////////////////////////////////////////////////////////////////////////////////

OXTSocket::OXTSocket(OXTNameRef n, OXTNameRef f, OXTObject *o, OXTNameRef m, Boolean d, OXTSocketHandle sock, Boolean a, Boolean s, Boolean issecure)
    : from(f)
{
	name = OXTValueRetain(n);
	object = o;
	if (m != nil)
        message = OXTValueRetain(m);
	else
		message = nil;
	datagram = d;
	accepting = a;
	connected = datagram;
	shared = s;
	orphaned = False;
	fd = sock;
	number = OXTsockets.NewNumber();
	closing = doread = added = waiting = False;
	revents = NULL;
	wevents = NULL;
	rbuffer = NULL;
	error = NULL;
	rsize = nread = 0;
	timeout = OXTS_lasttime() + OXTNetworkConnectionSettings() . socket_timeout;
	_ssl_context = NULL;
	_ssl_conn = NULL;
	sslstate = SSTATE_NONE; // Not on Mac?
	sslverify = False;
	secure = issecure;
	resolve_state = kOXTSocketStateNew;
	init(fd);
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
	endhostname = OXTValueRetain(kOXTEmptyName);
}

OXTSocket::~OXTSocket()
{
	OXTValueRelease(name);
	OXTValueRelease(message);
	deletereads();
	deletewrites();

	// OXT-Beyond: OXTU_realloc made the read buffer with new[]
	delete[] rbuffer;
    
    delete[] error;
	
	// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
	OXTValueRelease(endhostname);
}

void OXTSocket::deletereads()
{
	while (revents != NULL)
	{
		OXTSocketread *eptr = revents->remove(revents);
		delete eptr;
	}
	nread = 0;
}

void OXTSocket::deletewrites()
{
	while (wevents != NULL)
	{
		OXTSocketwrite *eptr = wevents->remove(wevents);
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
void OXTSocket::orphansharers()
{
	for (uindex_t i = 0 ; i < OXTsockets.GetCount() ; i++)
	{
		OXTSocket *t_socket = OXTsockets[i];
		if (t_socket != this && t_socket->shared && t_socket->fd == fd)
			t_socket->orphaned = True;
	}
}

Boolean OXTSocket::read_done()
{
	if (revents->until != NULL)
	{
		if (!*revents->until)
		{
			revents->size = nread;
			if (fd == 0)
				OXTsockets.GetScriptHost()->SetResult("eof");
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
						OXTsockets.GetScriptHost()->SetResult("eof");
				}
			}
			return True;
		}
	}
	if (fd == 0 && error == NULL)
	{
		revents->size = nread;
		OXTsockets.GetScriptHost()->SetResult("eof");
		return True;
	}
	return False;
}

// What a script knows the other end by. (It is short: a number for each part of the address)
static void copy_name_of_sender(const struct sockaddr_in& p_address, int p_number, OXTNameRef& r_name)
{
	OXTAutoStringRef t_name;
	OXTMust(OXTStringFormat(&t_name, "%s:%d", inet_ntoa(p_address.sin_addr), p_number));
	OXTMust(OXTNameCreate(*t_name, r_name));
}

// The name of a connection that has come. One computer can come to two listeners from the
// same port: an FTP server does that, which sends all its files from port 20. Then there is
// a number behind the name of the second connection, as the dictionary always said. (In
// LiveCode both had one name, and what a script did with the second it did to the first.)
static void copy_name_of_connection(const struct sockaddr_in& p_address, int p_number, OXTNameRef& r_name)
{
	OXTNewAutoNameRef t_name;
	copy_name_of_sender(p_address, p_number, &t_name);
	for (unsigned int i = 2; OXTsockets.IsTaken(*t_name); i++)
	{
		OXTAutoStringRef t_numbered;
		OXTMust(OXTStringFormat(&t_numbered, "%s:%d|%u", inet_ntoa(p_address.sin_addr), p_number, i));
		t_name.Reset();
		OXTMust(OXTNameCreate(*t_numbered, &t_name));
	}
	r_name = t_name.Take();
}

// A connection has come to this listener. The script is told the name of a socket
// of its own for it, which on Windows ends in the number of its handle and not in
// the port that it came from.
void OXTSocket::acceptone()
{
	struct sockaddr_in t_address;
	socklen_t t_length = sizeof(t_address);
	OXTSocketHandle t_handle = OXTS_take_socket(accept(fd, (struct sockaddr *)&t_address, &t_length));
	if (!OXTS_valid_socket(t_handle))
		return;

	// (nobody is left who could be told of it, or close it)
	if (!object . IsValid())
	{
		OXTS_destroy_socket(t_handle);
		return;
	}

	unsigned long t_no_waiting = 1;
	OXTS_socket_ioctl(t_handle, FIONBIO, t_no_waiting);

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	int t_number = (int)t_handle;
	// (it is not secured there, as in LiveCode)
	Boolean t_secure = False;
#else
	int t_number = OXTSwapInt16NetworkToHost(t_address.sin_port);
	Boolean t_secure = secure;
#endif

	OXTNewAutoNameRef t_name;
	copy_name_of_connection(t_address, t_number, &t_name);

	OXTSocket *t_socket;
	t_socket = new (nothrow) OXTSocket(*t_name, NULL, object, NULL, False, t_handle, False, False, t_secure);
	if (t_socket != NULL)
	{
		OXTSocketsAppendToSocketList(t_socket);
		t_socket -> connected = True;
		if (t_secure)
			t_socket -> sslaccept();
		t_socket -> setselect();
	}
	OXTsockets.GetScriptHost()->Send(object, message, OXTNameGetString(*t_name), OXTNameGetString(name));
	added = True;
}

void OXTSocket::readsome()
{
	struct sockaddr_in addr;
	socklen_t addrsize = sizeof(addr);
	if (datagram)
	{
		int l = 0;
		// (Only on Windows is it all of this that is written)
		unsigned long t_available = 0;
		OXTS_socket_ioctl(fd, FIONREAD, t_available);
		// (That can be all that waits. A datagram is never longer than this.)
		l = t_available < 65535 ? (int)t_available : 65535;

		char *dbuffer = new (nothrow) char[l + 1]; // don't allocate 0
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

		l++; // Not on MacOS/UNIX?
		if ((l = recvfrom(fd, dbuffer, l, 0, (struct sockaddr *)&addr, &addrsize))
		        == SOCKET_ERROR)
		{
			delete[] dbuffer;
			error = new (nothrow) char[21 + I4L];
			snprintf(error, 21 + I4L, "Error %d on socket", WSAGetLastError());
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
				snprintf(error, 21 + I4L, "Error %d reading socket", errno);
				doclose();
			}
		}
#endif
		else
		{
			if (message != NULL && object . IsValid())
			{
				OXTNewAutoNameRef t_name;
				copy_name_of_sender(addr, OXTSwapInt16NetworkToHost(addr.sin_port), &t_name);
				uindex_t index;
				if (accepting && !IO_findsocket(*t_name, index))
				{
                    OXTSocket *t_socket;
                    t_socket = new (nothrow) OXTSocket(*t_name, NULL, object, NULL, True, fd, False, True,False);
                    if (t_socket != NULL)
                        OXTSocketsAppendToSocketList(t_socket);
				}
				else if (accepting && OXTsockets[index]->shared
				         && OXTsockets[index]->orphaned)
				{
					// OXT-Beyond: the sender's name was left by a listener
					// that has closed. Answering it goes through this one
					// now. (In LiveCode a write to it went through whatever
					// held the closed listener's descriptor number, which
					// was this listener only when it happened to be given
					// the same number.)
					OXTsockets[index]->fd = fd;
					OXTsockets[index]->object = object;
					OXTsockets[index]->orphaned = False;
				}
				
				OXTAutoDataRef t_data;
				if (OXTDataCreateWithBytes((const byte_t *)dbuffer, l, &t_data))
					OXTsockets.GetScriptHost()->SendData(object, message, *t_name, *t_data, name);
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
					unsigned long t_available = 0;
					OXTS_socket_ioctl(fd, FIONREAD, t_available);
					l = t_available;

					if (l == 0) l++; // don't read 0
				}
				uint4 newsize = nread + l;
				if (newsize > rsize)
				{
					newsize += READ_SOCKET_SIZE;
					if (!OXTU_tryrealloc(&rbuffer, nread, newsize, sizeof(char)))
					{
						error = strclone(kOutOfMemory);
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
								snprintf(error, 21 + I4L, "Error %d reading socket", errno);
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
						revents->timeout = OXTS_lasttime() + OXTNetworkConnectionSettings() . socket_timeout;
				}
			}
			doread = False;
			processreadqueue();
		}
	}
}

// A secure connection begins with what is read from it or written to it first. A read
// that came before the connection was there, or that has a message, did not begin it in
// LiveCode, but on Windows. So nothing was heard of a server that speaks first, as those
// for mail do, until something was written to it.
void OXTSocket::beginhandshake()
{
	// (What is still to be written goes first: it can be from before the socket was
	// made a secure one.)
	if (secure && connected && !closing && fd != 0 && revents != NULL && wevents == NULL
	        && (sslstate & SSTATE_RETRYCONNECT) && !(sslstate & SSTATE_AWAITANSWER))
		readsome();
}

// Answers the reads with a message that enough has come for. One without a message
// is that of a command that waits, and always the last: it takes what is there
// itself, when its turn has come (OXTS_read_socket). The others are answered while a
// command waits too. LiveCode left them for later then, which could be never.
void OXTSocket::processreadqueue()
{
	while (revents != NULL && revents->message != NULL)
	{
		if (read_done())
		{
			uint4 size = revents->size;
			if (size > 1 && revents->until != NULL && *revents->until == '\n'
			        && !*(revents->until + 1) && rbuffer[size - 1] == '\r')
				rbuffer[--size] = '\n';

			OXTAutoDataRef t_data;
			if (!OXTDataCreateWithBytes((const byte_t *)rbuffer, size, &t_data))
			{
				// (It can have failed before, with what came for another read)
				delete[] error;
				error = strclone(kOutOfMemory);
				doclose();
				return;
			}
			
			nread -= revents->size;
			// MW-2010-11-19: [[ Bug 9182 ]] This should be a memmove (I think)
			memmove(rbuffer, rbuffer + revents->size, nread);
			OXTSocketread *e = revents->remove
			                  (revents);
			if (e -> optr . IsValid())
				OXTsockets.GetScriptHost()->SendData(e->optr, e->message, name, *t_data);
			delete e;
			if (nread == 0 && fd == 0)
			{
				// (once: a read after this one, which there is nothing
				// left for, is not answered)
				while (revents != NULL && revents->message != NULL)
					delete revents->remove(revents);
				if (object . IsValid())
					OXTsockets.GetScriptHost()->Send(object, OXTM_socket_closed, OXTNameGetString(name));
			}
			added = True;
		}
		else
			break;
	}
}

void OXTSocket::writesome()
{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	if (!connected && message != NULL && object . IsValid())
	{
#else
	if (!accepting && !connected && message != NULL && object . IsValid())
	{
#endif
		OXTsockets.GetScriptHost()->Send(object, message, OXTNameGetString(name));
		added = True;
		OXTValueRelease(message);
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
					snprintf(error, 16 + I4L, "Error %d on socket", errno);
				}
				doclose();
			}
			break;
		}
		else
		{
			wevents->done += nwritten;
			wevents->timeout = OXTS_lasttime() + OXTNetworkConnectionSettings() . socket_timeout;
			if (wevents->done == wevents->size && wevents->message != NULL)
			{
				OXTSocketwrite *e = wevents->remove
				                   (wevents);
                if (e -> optr . IsValid())
                    OXTsockets.GetScriptHost()->Send(e->optr, e->message, OXTNameGetString(name));
				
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

void OXTSocket::doclose()
{
	deletewrites();

	if (!waiting)
	{
		if (error != NULL)
		{
            if (object . IsValid())
            {
                OXTAutoStringRef t_error;
                OXTMust(OXTStringCreateWithCString(error, &t_error));
                OXTsockets.GetScriptHost()->Send(object, OXTM_socket_error, OXTNameGetString(name), *t_error);
            }
			added = True;
		}
		else
			if (nread == 0)
			{
				if (object . IsValid())
                    OXTsockets.GetScriptHost()->Send(object, OXTM_socket_closed, OXTNameGetString(name));
				added = True;
			}
	}
}

// Where something has come that no read has taken, a read with a message waits for
// more: this is the time to give it what there is ("until eof" waits for nothing
// else), and the last one sends socketClosed. That was so in a Windows engine with
// windows; the others left such a read to its timeout, again and again.
void OXTSocket::doend()
{
	doclose();
	if (error == NULL && nread != 0)
		processreadqueue();
}

Boolean OXTSocket::init(OXTSocketHandle newfd)
{
	fd = newfd;
	return True;
}

void OXTSocket::close()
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
		OXTSocketsUpdateWatch();
	}
}

// MM-2014-02-12: [[ SecureSocket ]] Updated to pass in if this write should be encrypted, rather than checking against socket.
int4 OXTSocket::write(const char *buffer, uint4 towrite, Boolean securewrite)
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
int4 OXTSocket::read(char *buffer, uint4 toread, Boolean secureread)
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
