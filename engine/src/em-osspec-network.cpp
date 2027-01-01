/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#include "prefix.h"

#include "em-util.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "sysdefs.h"
#include "osspec.h"
#include "globals.h"
#include "scriptresult.h"
#include "network-settings.h"
#include "util.h"
#include "variable.h"
#include "socket.h"
#include "socket_list.h"
#include "param.h"
#include "oxtstring.h"

/* ================================================================
 * Socket handling
 *
 * OXT-Beyond: a web page cannot open a TCP socket, but it can open a
 * WebSocket, so "open socket to" a ws:// or wss:// URL opens one
 * (em-socket.js), and the socket then works as one of the desktop's
 * does: the socket's name is what the script gave (the URL, and a
 * "|<id>" after it to open more than one to the same URL), "with
 * message" sends the message when it has opened, "read from socket"
 * reads what the server sent (each message's bytes, one after the
 * other: a text message's as UTF-8) for a count, until a string, or
 * all there is, waiting or with a message, "write to socket" sends the
 * bytes written as one message (a text message when they are UTF-8,
 * a binary one otherwise), and socketClosed, socketError and
 * socketTimeout come as on the desktop. "open secure socket to" a
 * ws:// URL opens a wss:// one.
 *
 * Any other name (host:port) fails as it always did, with "not
 * supported" in the result, as do datagram sockets; "accept
 * connections" is not possible in a page.
 * ================================================================ */

/* em-socket.js */
extern "C" uint32_t OXTEmscriptenSocketOpen(const unichar_t *p_url, size_t p_length);
extern "C" bool OXTEmscriptenSocketSend(uint32_t p_id, const byte_t *p_bytes, size_t p_length);
extern "C" void OXTEmscriptenSocketClose(uint32_t p_id);

/* The events of a WebSocket (LiveCodeSocket's in em-socket.js) */
enum OXTEmscriptenSocketEvent
{
	kOXTEmscriptenSocketEventOpen = 1,
	kOXTEmscriptenSocketEventData = 2,
	kOXTEmscriptenSocketEventError = 3,
	kOXTEmscriptenSocketEventClose = 4,
};

/* What a script is told when there is no memory for what has come, or for
 * what it writes (as in socket_io.cpp) */
static const char kOutOfMemory[] = "Out of memory";

/* The desktop engines' sockets go by the time that was read last
 * (OXTS_lasttime). These read it (OXTS_time) */

/* The URL of the socket named p_name: the name without any "|<id>",
 * if it is a ws:// or wss:// URL (wss:// for a secure socket) */
static bool
OXTEmscriptenSocketURL(OXTNameRef p_name, bool p_secure, OXTStringRef &r_url)
{
	OXTStringRef t_name;
	t_name = OXTNameGetString(p_name);

	uindex_t t_bar;
	if (!OXTStringFirstIndexOfChar(t_name, '|', 0, kOXTStringOptionCompareExact, t_bar))
		t_bar = OXTStringGetLength(t_name);

	OXTAutoStringRef t_url;
	if (!OXTStringCopySubstring(t_name, OXTRangeMake(0, t_bar), &t_url))
		return false;

	if (OXTStringBeginsWithCString(*t_url, (const char_t *)"wss://", kOXTStringOptionCompareCaseless))
	{
		r_url = OXTValueRetain(*t_url);
		return true;
	}

	if (!OXTStringBeginsWithCString(*t_url, (const char_t *)"ws://", kOXTStringOptionCompareCaseless))
		return false;

	if (!p_secure)
	{
		r_url = OXTValueRetain(*t_url);
		return true;
	}

	OXTAutoStringRef t_rest;
	if (!OXTStringCopySubstring(*t_url, OXTRangeMake(5, OXTStringGetLength(*t_url) - 5), &t_rest))
		return false;
	return OXTStringFormat(r_url, "wss://%@", *t_rest);
}

/* The sockets that have a WebSocket, to find a socket by the id of its
 * WebSocket: those the script has, and one that a script is waiting
 * to open (it joins OXTsockets once it is open) */
static OXTSocket **s_web_sockets = nil;
static uindex_t s_web_socket_count = 0;

static void
OXTEmscriptenSocketRegister(OXTSocket *p_socket)
{
	OXTMust(OXTMemoryResizeArray(s_web_socket_count + 1, s_web_sockets, s_web_socket_count));
	s_web_sockets[s_web_socket_count - 1] = p_socket;
}

static void
OXTEmscriptenSocketUnregister(OXTSocket *p_socket)
{
	for (uindex_t i = 0; i < s_web_socket_count; i++)
	{
		if (s_web_sockets[i] != p_socket)
			continue;
		for (uindex_t j = i + 1; j < s_web_socket_count; j++)
			s_web_sockets[j - 1] = s_web_sockets[j];
		s_web_socket_count--;
		return;
	}
}

static OXTSocket *
OXTEmscriptenSocketFind(uint32_t p_id)
{
	for (uindex_t i = 0; i < s_web_socket_count; i++)
		if (s_web_sockets[i]->fd != 0 && uint32_t(s_web_sockets[i]->fd) == p_id)
			return s_web_sockets[i];
	return nil;
}

/* Sends the bytes of a write, and the write's message */
static bool
OXTEmscriptenSocketSendWrite(OXTSocket *p_socket, OXTSocketwrite *p_write)
{
	if (!OXTEmscriptenSocketSend(uint32_t(p_socket->fd), (const byte_t *)p_write->buffer, p_write->size))
		return false;
	p_write->done = p_write->size;
	p_write->writedone = True;
	if (p_write->message != nil && p_write->optr.IsValid())
		OXTscreen->delaymessage(p_write->optr, p_write->message, OXTNameGetString(p_socket->name));
	return true;
}

/* True if p_write is in the (circular) list p_list */
static bool
OXTEmscriptenSocketHasWrite(OXTSocketwrite *p_list, OXTSocketwrite *p_write)
{
	OXTSocketwrite *t_write;
	t_write = p_list;
	while (t_write != nil)
	{
		if (t_write == p_write)
			return true;
		t_write = t_write->next();
		if (t_write == p_list)
			break;
	}
	return false;
}

/* Called by the page (em-socket.js) for each event of a WebSocket. It
 * runs no script: it queues the socket's messages, as the desktop's
 * socket thread does. */
extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenSocketHandleEvent(uint32_t p_id, int32_t p_event, byte_t *p_bytes, uint32_t p_length, int32_t p_flag)
{
	OXTSocket *s;
	s = OXTEmscriptenSocketFind(p_id);
	if (s == nil)
	{
		free(p_bytes);
		return;
	}

	switch (p_event)
	{
	case kOXTEmscriptenSocketEventOpen:
		/* As writesome() does on the desktop: the message of "open
		 * socket ... with message", then the writes made before */
		if (!s->connected && s->message != nil && s->object.IsValid())
		{
			OXTscreen->delaymessage(s->object, s->message, OXTNameGetString(s->name));
			OXTValueRelease(s->message);
			s->message = nil;
		}
		s->connected = True;
		s->added = True;
		while (s->wevents != nil)
		{
			OXTSocketwrite *t_write;
			t_write = s->wevents;
			if (!OXTEmscriptenSocketSendWrite(s, t_write))
				break;
			t_write->remove(s->wevents);
			/* A write with no message belongs to the script waiting
			 * for it (OXTS_write_socket), which deletes it */
			if (t_write->message != nil)
				delete t_write;
		}
		/* Closed by the script while its writes waited: they are
		 * sent, and it goes, with no message */
		if (s->closing && s->wevents == nil)
			s->deletewrites();
		break;

	case kOXTEmscriptenSocketEventData:
		if (p_length > 0)
		{
			/* (The page gives no bytes when it had no memory for them) */
			bool t_has_room;
			t_has_room = p_bytes != nil;
			if (t_has_room && s->nread + p_length > s->rsize)
			{
				uint4 t_size;
				t_size = s->nread + p_length + 4096;
				t_has_room = OXTU_tryrealloc(&s->rbuffer, s->nread, t_size, sizeof(char));
				if (t_has_room)
					s->rsize = t_size;
			}
			if (!t_has_room)
			{
				if (s->error == nil)
					s->error = strclone(kOutOfMemory);
				s->doclose();
				break;
			}
			memcpy(s->rbuffer + s->nread, p_bytes, p_length);
			s->nread += p_length;
			if (s->revents != nil)
				s->revents->timeout = OXTS_time() + OXTNetworkConnectionSettings() . socket_timeout;
			s->processreadqueue();
		}
		break;

	case kOXTEmscriptenSocketEventError:
		/* The close that follows reports it */
		if (s->error == nil)
			s->error = strclone(s->connected ? "connection lost" : "can't connect to host");
		break;

	case kOXTEmscriptenSocketEventClose:
		if (p_flag == 0 && s->error == nil)
			s->error = strclone(s->connected ? "connection lost" : "can't connect to host");
		/* The socket has no WebSocket now: what it read can still be
		 * read, then it goes (IO_cleansockets) */
		s->fd = 0;
		if (s->closing)
			s->deletewrites();
		else if (s->error == nil && s->revents != nil && s->revents->message != nil)
		{
			/* Reads with a message that wait for more than came: at the
			 * end they are done (read_done() gives them what is left,
			 * "eof"), and the last sends socketClosed when nothing is
			 * left to read (processreadqueue) */
			s->deletewrites();
			s->processreadqueue();
		}
		else
			s->doclose();
		break;
	}

	free(p_bytes);
}

OXTSocket *
OXTS_accept(uint16_t p_port,
           OXTObject *p_object,
           OXTNameRef p_message,
           Boolean p_datagram,
           Boolean p_secure,
           Boolean p_sslverify,
           OXTStringRef p_sslcertfile)
{
	OXTEmscriptenNotImplemented();
	return nil;
}

/* The socket's own address: a page has none it can know */
bool
OXTS_ha(OXTSocket *p_socket,
       OXTStringRef & r_address)
{
	r_address = OXTValueRetain(kOXTEmptyString);
	return true;
}

OXTSocket *
OXTS_open_socket(OXTNameRef p_name,
                OXTNameRef p_from,
                Boolean p_datagram,
                OXTObject *p_object,
                OXTNameRef p_message,
                Boolean p_secure,
                Boolean p_sslverify,
                OXTStringRef p_sslcertfile,
                OXTNameRef p_end_hostname)
{
	OXTAutoStringRef t_url;
	if (p_datagram || !OXTEmscriptenSocketURL(p_name, p_secure, &t_url))
	{
		OXTScriptResultSet("not supported");
		return nil;
	}

	OXTAutoStringRefAsUTF16String t_url_utf16;
	if (!t_url_utf16.Lock(*t_url))
	{
		OXTScriptResultSet("can't connect to host");
		return nil;
	}

	uint32_t t_id;
	t_id = OXTEmscriptenSocketOpen(t_url_utf16.Ptr(), t_url_utf16.Size());
	if (t_id == 0)
	{
		OXTScriptResultSet("invalid WebSocket URL");
		return nil;
	}

	OXTSocket *s;
	s = new (nothrow) OXTSocket(p_name, p_from, p_object, p_message, False, OXTSocketHandle(t_id), False, False, p_secure);
	if (s == nil)
	{
		OXTEmscriptenSocketClose(t_id);
		OXTScriptResultSet("can't create socket");
		return nil;
	}
	s->sslverify = p_sslverify;
	s->resolve_state = kOXTSocketStateConnecting;

	if (p_message == nil)
	{
		/* As on the desktop, "open socket" without a message returns
		 * when the socket is open, or has failed */
		s->waiting = True;
		while (!s->connected && s->error == nil && s->fd != 0)
		{
			if (OXTS_time() > s->timeout)
			{
				s->error = strclone("timeout");
				break;
			}
			if (OXTscreen->wait(READ_INTERVAL, False, True))
			{
				s->error = strclone("interrupted");
				break;
			}
		}
		s->waiting = False;
		if (!s->connected)
		{
			if (s->error != nil)
				OXTScriptResultSet(OXTString(s->error));
			else
				OXTScriptResultSet("can't connect to host");
			delete s;
			return nil;
		}
	}

	s->resolve_state = kOXTSocketStateNew;
	return s;
}

void
OXTS_close_socket(OXTSocket *p_socket)
{
	/* As on the desktop: what is waiting to be read goes, what is
	 * waiting to be written is sent first */
	p_socket->deletereads();
	if (p_socket->wevents == nil)
		p_socket->deletewrites();
	p_socket->closing = True;
}

OXTDataRef
OXTS_read_socket(OXTSocket *s,
                OXTExecContext & ctxt,
                uint4 p_length,
                const char *p_until,
                OXTNameRef p_message)
{
	OXTDataRef t_data;
	t_data = nil;

	OXTAutoMallocPointer<char> t_until;
	if (p_until != nil && !OXTCStringClone(p_until, &t_until))
	{
		OXTScriptResultSet(kOutOfMemory);
		return nil;
	}
	OXTSocketread *eptr = new (nothrow) OXTSocketread(p_length, t_until.Release(), ctxt.GetObject(), p_message);
	eptr->appendto(s->revents);

	if (p_message != nil)
	{
		s->processreadqueue();
		ctxt.SetTheResultToEmpty();
		return nil;
	}

	/* As on the desktop: wait until the read is done, the socket has
	 * failed or closed, or the socketTimeoutInterval has passed. The
	 * wait lets the browser give the engine what the server sends. */
	s->waiting = True;
	bool t_continue;
	t_continue = true;
	if (OXTscreen->wait(0.0, False, True))
	{
		OXTScriptResultSet("interrupted");
		t_continue = false;
	}

	while (t_continue)
	{
		if (eptr == s->revents && s->read_done())
		{
			uint4 size = eptr->size;
			if (p_until != nil && *p_until == '\n' && !*(p_until + 1)
			        && size && s->rbuffer[size - 1] == '\r')
				size--;
			/* (What there is no memory for stays, for the next read) */
			if (!OXTDataCreateWithBytes((const byte_t *)s->rbuffer, size, t_data))
			{
				OXTScriptResultSet(kOutOfMemory);
				break;
			}
			s->nread -= eptr->size;
			memmove(s->rbuffer, s->rbuffer + eptr->size, s->nread);
			break;
		}
		if (s->error != nil)
		{
			OXTScriptResultSet(s->error);
			break;
		}
		if (s->fd == 0)
		{
			OXTScriptResultSet("eof");
			break;
		}
		if (OXTS_time() > eptr->timeout)
		{
			OXTScriptResultSet("timeout");
			break;
		}
		if (OXTscreen->wait(READ_INTERVAL, False, True))
		{
			OXTScriptResultSet("interrupted");
			break;
		}
	}
	eptr->remove(s->revents);
	delete eptr;
	s->waiting = False;
	return t_data;
}

void
OXTS_write_socket(const OXTStringRef p_data,
                 OXTSocket *s,
                 OXTObject *p_object,
                 OXTNameRef p_message)
{
	OXTAutoMallocPointer<char> t_buffer;
	if (!OXTStringConvertToCString(p_data, &t_buffer))
	{
		OXTScriptResultSet(kOutOfMemory);
		return;
	}
	OXTSocketwrite *eptr = new (nothrow) OXTSocketwrite(t_buffer.Release(), OXTStringGetLength(p_data), p_object, p_message, s->secure);

	if (s->connected && s->wevents == nil && s->fd != 0)
	{
		/* A WebSocket takes the whole message at once */
		if (!OXTEmscriptenSocketSendWrite(s, eptr))
			OXTScriptResultSet("socket closed");
		delete eptr;
		return;
	}

	if (s->fd == 0)
	{
		OXTScriptResultSet(s->error != nil ? s->error : "socket closed");
		delete eptr;
		return;
	}

	/* Not open yet: the write is sent when it opens
	 * (OXTEmscriptenSocketHandleEvent) */
	eptr->appendto(s->wevents);
	if (p_message != nil)
		return;

	/* As on the desktop, a write without a message returns when it has
	 * been written */
	s->waiting = True;
	while (true)
	{
		if (eptr->writedone)
			break;
		if (s->error != nil)
		{
			OXTScriptResultSet(s->error);
			break;
		}
		if (s->fd == 0)
		{
			OXTScriptResultSet("socket closed");
			break;
		}
		if (OXTS_time() > eptr->timeout)
		{
			OXTScriptResultSet("timeout");
			break;
		}
		if (OXTscreen->wait(READ_INTERVAL, False, True))
		{
			OXTScriptResultSet("interrupted");
			break;
		}
	}
	/* Sent (and so taken from the list), or not (the result says why):
	 * then it is taken from it here */
	if (OXTEmscriptenSocketHasWrite(s->wevents, eptr))
		eptr->remove(s->wevents);
	delete eptr;
	s->waiting = False;
}

void
OXTS_secure_socket(OXTSocket *p_socket,
                  Boolean p_sslverify,
                  OXTNameRef p_end_hostname)
{
	/* A wss:// socket is secure from the start; another cannot become so */
	OXTScriptResultSet("not supported");
}

/* The peer's address: the socket's URL */
bool
OXTS_pa(OXTSocket *p_socket,
       OXTStringRef & r_address)
{
	return OXTEmscriptenSocketURL(p_socket->name, p_socket->secure, r_address);
}

void
OXTSocketsAppendToSocketList(OXTSocket *p_socket)
{
	OXTMust(OXTsockets.Add(p_socket));
}

void
OXTSocketsRemoveFromSocketList(uint32_t p_socket_no)
{
	OXTsockets.Remove(p_socket_no);
}

void
OXTSocketsDeleteAll(void)
{
	OXTsockets.Clear();
}

/* The socket's reads and writes, and the socket, as socket_io.cpp
 * has them where it can */

OXTSocketread::OXTSocketread(uint4 s, char *u, OXTObject *o, OXTNameRef m)
{
	size = s;
	until = u;
	timeout = OXTS_time() + OXTNetworkConnectionSettings() . socket_timeout;
	optr = o;
	message = m != nil ? OXTValueRetain(m) : nil;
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
	timeout = OXTS_time() + OXTNetworkConnectionSettings() . socket_timeout;
	secure = securewrite;
	optr = o;
	done = 0;
	writedone = False;
	message = m != nil ? OXTValueRetain(m) : nil;
}

OXTSocketwrite::~OXTSocketwrite()
{
	OXTValueRelease(message);
	OXTMemoryDeleteArray(buffer);
}

OXTSocket::OXTSocket(OXTNameRef n, OXTNameRef f, OXTObject *o, OXTNameRef m, Boolean d, OXTSocketHandle sock, Boolean a, Boolean s, Boolean issecure)
    : from(f)
{
	name = OXTValueRetain(n);
	object = o;
	message = m != nil ? OXTValueRetain(m) : nil;
	datagram = d;
	accepting = a;
	connected = False;
	shared = s;
	orphaned = False;
	fd = sock;
	number = OXTsockets.NewNumber();
	closing = doread = added = waiting = False;
	revents = nil;
	wevents = nil;
	rbuffer = nil;
	error = nil;
	rsize = nread = 0;
	timeout = OXTS_time() + OXTNetworkConnectionSettings() . socket_timeout;
	sslstate = 0;
	sslverify = False;
	secure = issecure;
	resolve_state = kOXTSocketStateNew;
	endhostname = OXTValueRetain(kOXTEmptyName);
	OXTEmscriptenSocketRegister(this);
}

OXTSocket::~OXTSocket()
{
	OXTEmscriptenSocketUnregister(this);
	if (fd != 0)
		close();
	OXTValueRelease(name);
	OXTValueRelease(message);
	deletereads();
	while (wevents != nil)
	{
		OXTSocketwrite *eptr = wevents->remove(wevents);
		delete eptr;
	}
	delete[] rbuffer;
	delete[] error;
	OXTValueRelease(endhostname);
}

void
OXTSocket::deletereads()
{
	while (revents != nil)
	{
		OXTSocketread *eptr = revents->remove(revents);
		delete eptr;
	}
	nread = 0;
}

void
OXTSocket::deletewrites()
{
	while (wevents != nil)
	{
		OXTSocketwrite *eptr = wevents->remove(wevents);
		/* A write with no message belongs to the script waiting for it
		 * (OXTS_write_socket), which deletes it when the socket has
		 * closed: deleting it here would leave that script reading
		 * freed memory */
		if (eptr->message != nil)
			delete eptr;
	}
	if (fd != 0)
	{
		close();
		fd = 0;
	}
}

void
OXTSocket::close()
{
	if (fd != 0)
		OXTEmscriptenSocketClose(uint32_t(fd));
}

/* As socket_io.cpp's */
Boolean
OXTSocket::read_done()
{
	if (revents->until != nil)
	{
		if (!*revents->until)
		{
			revents->size = nread;
			if (fd == 0)
				OXTScriptResultSet("eof");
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
				revents->size = nread;
				if (fd == 0)
					OXTScriptResultSet("eof");
			}
			return True;
		}
	}
	if (fd == 0 && error == nil)
	{
		revents->size = nread;
		OXTScriptResultSet("eof");
		return True;
	}
	return False;
}

/* As socket_io.cpp's: the reads with a message that what was read
 * completes, each sent its data. A read without one is that of a script
 * that waits, which takes its data itself (OXTS_read_socket) */
void
OXTSocket::processreadqueue()
{
	while (revents != nil && revents->message != nil)
	{
		if (!read_done())
			break;

		uint4 size = revents->size;
		if (size > 1 && revents->until != nil && *revents->until == '\n'
		        && !*(revents->until + 1) && rbuffer[size - 1] == '\r')
			rbuffer[--size] = '\n';

		OXTAutoDataRef t_data;
		if (!OXTDataCreateWithBytes((const byte_t *)rbuffer, size, &t_data))
		{
			/* (It can have failed before, with what came for another read) */
			delete[] error;
			error = strclone(kOutOfMemory);
			doclose();
			return;
		}

		nread -= revents->size;
		memmove(rbuffer, rbuffer + revents->size, nread);
		OXTSocketread *e = revents->remove(revents);
		if (e->optr.IsValid())
		{
			OXTParameter *params = new (nothrow) OXTParameter;
			params->setvalueref_argument(name);
			params->setnext(new OXTParameter);
			params->getnext()->setvalueref_argument(*t_data);
			OXTscreen->addmessage(e->optr, e->message, OXTscreen->clocktime(), params);
		}
		delete e;
		/* (once, after the last of them: at the end every read waiting
		 * is done at once) */
		if (nread == 0 && fd == 0 && (revents == nil || revents->message == nil) && object.IsValid())
			OXTscreen->delaymessage(object, OXTM_socket_closed, OXTNameGetString(name));
		added = True;
	}
}

/* As socket_io.cpp's: socketError, or socketClosed when nothing
 * is left to read (otherwise the last read sends it) */
void
OXTSocket::doclose()
{
	deletewrites();

	if (waiting)
		return;

	if (error != nil)
	{
		if (object.IsValid())
		{
			OXTAutoStringRef t_error;
			OXTMust(OXTStringCreateWithCString(error, &t_error));
			OXTscreen->delaymessage(object, OXTM_socket_error, OXTNameGetString(name), *t_error);
		}
		added = True;
	}
	else if (nread == 0)
	{
		if (object.IsValid())
			OXTscreen->delaymessage(object, OXTM_socket_closed, OXTNameGetString(name));
		added = True;
	}
}

/* ================================================================
 * Host names and addresses
 * ================================================================ */

bool
OXTS_hn(OXTStringRef & r_name)
{
	r_name = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool
OXTS_aton(OXTStringRef p_address,
         OXTStringRef & r_name)
{
	r_name = OXTValueRetain(kOXTEmptyString);
	return true;
}

bool
OXTS_ntoa(OXTStringRef p_hostname,
         OXTObject *p_target,
         OXTNameRef p_message,
         OXTListRef & r_addresses)
{
	r_addresses = OXTValueRetain(kOXTEmptyList);
	return true;
}

bool
OXTS_dnsresolve(OXTStringRef p_hostname,
               OXTStringRef & r_address)
{
	return false;
}

bool
OXTS_hostaddress(OXTStringRef & r_address)
{
	return false;
}
