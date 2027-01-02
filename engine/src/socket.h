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

#ifndef SOCKET_H
#define SOCKET_H

#include "dllst.h"
#include "object.h"

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
#include <winsock2.h>
#else
#include <sys/select.h>
#endif

enum OXTSocketType {
    OXTSOCK_TCP,
    OXTSOCK_DATAGRAM,
    OXTSOCK_SSL
};

#define SSTATE_NONE 0
#define SSTATE_CONNECTED    (1UL << 1)
#define SSTATE_RETRYCONNECT    (1UL << 2)
#define SSTATE_RETRYREAD    (1UL << 3)
#define SSTATE_RETRYWRITE    (1UL << 4)
#define SSTATE_FATALERROR  (1UL << 5)
#define SSTATE_RETRYACCEPT  (1UL << 6)
// The handshake goes on when the other end has answered
#define SSTATE_AWAITANSWER  (1UL << 7)

#define SSLRETRYFLAGS (SSTATE_RETRYCONNECT | SSTATE_RETRYREAD | SSTATE_RETRYWRITE | SSTATE_RETRYACCEPT)

class OXTSocketread : public OXTDLlist
{
public:
	uint4 size;
	char *until;
	real8 timeout;
	OXTObjectHandle optr;
	OXTNameRef message;
	// (until is its own from now on: it goes back with OXTMemoryDeleteArray)
	OXTSocketread(uint4 s, char *u, OXTObject *o, OXTNameRef m);
	~OXTSocketread();
	OXTSocketread *next()
	{
		return (OXTSocketread *)OXTDLlist::next();
	}
	OXTSocketread *prev()
	{
		return (OXTSocketread *)OXTDLlist::prev();
	}
	void appendto(OXTSocketread *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	OXTSocketread *remove
	(OXTSocketread *&list)
	{
		return (OXTSocketread *)OXTDLlist::remove
			       ((OXTDLlist *&)list);
	}
};

class OXTSocketwrite : public OXTDLlist
{
public:
	real8 timeout;
	OXTObjectHandle optr;
	OXTNameRef message;
	char *buffer;
	uint4 size;
	uint4 done;
	Boolean writedone;

    // MM-2014-02-12: [[ SecureSocket ]] We now store against each individual write if it should be encrypted (rather than checking against socket).
	Boolean secure;
    
	// (buffer is its own from now on: it goes back with OXTMemoryDeleteArray)
	OXTSocketwrite(char *buffer, uint4 size, OXTObject *o, OXTNameRef m, Boolean secure);
	~OXTSocketwrite();
	OXTSocketwrite *next()
	{
		return (OXTSocketwrite *)OXTDLlist::next();
	}
	OXTSocketwrite *prev()
	{
		return (OXTSocketwrite *)OXTDLlist::prev();
	}
	void appendto(OXTSocketwrite *&list)
	{
		OXTDLlist::appendto((OXTDLlist *&)list);
	}
	OXTSocketwrite *remove
	(OXTSocketwrite *&list)
	{
		return (OXTSocketwrite *)OXTDLlist::remove
			       ((OXTDLlist *&)list);
	}
};

typedef enum _mcsocketstate
{
	kOXTSocketStateNew,
	kOXTSocketStateResolving,
	kOXTSocketStateConnecting,
	kOXTSocketStateClosed,
	kOXTSocketStateError,
} OXTSocketState ;

class OXTSocket
{
public:
	OXTNameRef name;
	Boolean closing;
	Boolean waiting;
	Boolean datagram;
	Boolean accepting;
	Boolean doread;
	Boolean added;
	Boolean connected;
	Boolean shared;
	// OXT-Beyond: a shared socket (the name a datagram listener gives a
	// sender it hears) whose listener has closed. Its fd still holds the
	// number of the listener's closed descriptor, which the system may give
	// to something else: an orphan is never polled and never written
	// through. It stays listed, as it was in LiveCode, until it is closed,
	// its object is deleted, or a listener hears its sender again and
	// adopts it.
	Boolean orphaned;
	OXTSocketState resolve_state;
	OXTObjectHandle object;
	OXTNameRef message;
	OXTSocketread *revents;
	OXTSocketwrite *wevents;
	char *rbuffer;
	uint4 rsize;
	uint4 nread;
	char *error;
	real8 timeout;
	OXTSocketHandle fd;	
	// No other socket ever has the same (OXTSocketList::NewNumber), as another one gets
	// this one's descriptor when it is closed.
	uint64_t number;
	// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
	OXTNameRef endhostname;
    OXTNewAutoNameRef from;
    
	OXTSocket(OXTNameRef n, OXTNameRef f, OXTObject *o, OXTNameRef m, Boolean d, OXTSocketHandle sock, Boolean a, Boolean s, Boolean issecure);

	// (In socket_events.cpp.) What the engine has to hear of the socket now:
	// kOXTSocketEventRead and so on. And what it does when some of it was found.
	uint32_t eventswanted() const;
	bool awaitsanswer() const;
	void handleevents(uint32_t p_events);

	// (In socket_list.cpp.) It has ended and nothing is left to read of it, so it goes the
	// next time that somebody looks (IO_cleansockets)
	bool isover() const;

	// Tells Windows what to send messages about
	void setselect();
	void setselect(uint2 sflags);
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	// p_events is FD_READ and so on. False if Windows cannot (WSAGetLastError() says why).
	bool askfor(long p_events);
	// The message that this socket has asked for. No other one has the same, or gets what
	// was still to be said about this one when it was closed.
	UINT windowmessage() const;
#endif

	void close();
	Boolean init(OXTSocketHandle newfd);

	// MM-2014-02-12: [[ SecureSocket ]] Pass if the read/write should be encrypted rather than checking against socket.
	int4 write(const char *buffer, uint4 towrite, Boolean securewrite);
	int4 read(char *buffer, uint4 toread, Boolean secureread);
	
	uint2 sslstate;
	Boolean sslverify;
	void doclose();
	// The other end has closed the connection
	void doend();

	void acceptone();

	~OXTSocket();
	void deletereads();
	void deletewrites();
	void orphansharers();

	Boolean read_done();
	void readsome();
	void writesome();
	void beginhandshake();
	void processreadqueue();

	//ssl methods
	//ssl specific

	// What went wrong with the connection, from when it did until the script is
	// told (sslgraberror)
	OXTAutoStringRef sslerror;
	void sslkeeperror();
	char *sslgraberror();
	int4 sslwrite(const char *buffer, uint4 towrite);
	int4 sslread(char *buffer, uint4 toread);
	Boolean secure;
	Boolean initsslcontext();
	Boolean sslconnect();
	Boolean sslaccept();
	void sslclose();
protected:
#if defined(_MACOSX)
    CFSocketRef cfsockref;
	CFRunLoopSourceRef rlref;
#endif

	static Boolean sslinited;
	static Boolean sslinit();

#ifdef OXTSSL
	SSL *_ssl_conn;
	SSL_CTX *_ssl_context;
#endif
};

typedef bool (*OXTHostNameResolveCallback)(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen);
typedef void (*OXTSockAddrToStringCallback)(void *p_context, bool p_resolved, const char *p_hostname);

bool OXTSocketHostNameResolve(const char *p_name, const char *p_port, int p_socktype, bool p_blocking,
							 OXTHostNameResolveCallback p_callback, void *p_context);
bool OXTSocketAddrToString(struct sockaddr *p_sockaddr, int p_addrlen, bool p_lookup_hostname, bool p_blocking,
						OXTSockAddrToStringCallback p_callback, void *p_context);

bool OXTS_name_to_sockaddr(OXTStringRef p_name_in, struct sockaddr_in *r_addr,
						  OXTHostNameResolveCallback p_callback, void *p_context);

bool OXTS_name_to_sockaddr(OXTStringRef p_name, struct sockaddr_in &r_addr);

bool OXTS_name_to_host_and_port(OXTStringRef p_name, OXTStringRef &r_host, OXTNumberRef &r_port);
bool OXTS_host_and_port_to_sockaddr(OXTStringRef p_host, OXTNumberRef p_port, struct sockaddr_in *r_addr, OXTHostNameResolveCallback p_callback, void *p_context);
bool OXTS_host_and_port_to_sockaddr(OXTStringRef p_host, OXTNumberRef p_port, struct sockaddr_in &r_addr);


bool addrinfo_lookup(const char *p_name, const char *p_port, int p_socktype, struct addrinfo *&r_addrinfo);
bool sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, char *&r_string);

bool OXTS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, bool p_blocking,
							OXTSockAddrToStringCallback p_callback, void *p_context);
bool OXTS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, OXTStringRef &r_string);
bool OXTS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, OXTStringRef& r_string);

// (These are in socket_events.cpp, socket_events-posix.cpp and socket_events-win32.cpp. The
// engine for the web has its own.)

// To be called when a socket may want to hear of something else than before
// (OXTSocket::eventswanted). False when nothing can be heard of any socket.
bool OXTSocketsUpdateWatch(void);

// No socket is heard of any more. (All of them are gone.)
void OXTSocketsStopWatch(void);

#if defined(_WINDOWS_DESKTOP)
// What the window of the sockets is told: something can be done with one of them. False
// for a message that is not a socket's.
bool OXTSocketsHandleWindowMessage(HWND p_window, UINT p_message, WPARAM p_descriptor, LPARAM p_event);
// Gives a read that still waits what is left of a connection that has ended
void OXTSocketsReadWhatIsLeft(void);
#endif

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
// For an engine without windows on Windows, which asks its sockets itself
// (dskw32wait.cpp).
//
// Reads what a script has asked for since, and says whether a socket has sent a
// message since
bool OXTSocketsHandleAsked(void);
// Whether something can be done with a socket now, and does it
bool OXTSocketsAnyReady(void);
bool OXTSocketsHandleReady(void);
#endif

// Adds a socket to OXTsockets, or takes one out and deletes it, or all of them
// when the engine quits
void OXTSocketsAppendToSocketList(OXTSocket *s);
void OXTSocketsRemoveFromSocketList(uint32_t socket_no);
void OXTSocketsDeleteAll(void);

#endif // SOCKET_H
