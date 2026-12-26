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

enum MCSocketType {
    MCSOCK_TCP,
    MCSOCK_DATAGRAM,
    MCSOCK_SSL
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

class MCSocketread : public MCDLlist
{
public:
	uint4 size;
	char *until;
	real8 timeout;
	MCObjectHandle optr;
	MCNameRef message;
	MCSocketread(uint4 s, char *u, MCObject *o, MCNameRef m);
	~MCSocketread();
	MCSocketread *next()
	{
		return (MCSocketread *)MCDLlist::next();
	}
	MCSocketread *prev()
	{
		return (MCSocketread *)MCDLlist::prev();
	}
	void appendto(MCSocketread *&list)
	{
		MCDLlist::appendto((MCDLlist *&)list);
	}
	MCSocketread *remove
	(MCSocketread *&list)
	{
		return (MCSocketread *)MCDLlist::remove
			       ((MCDLlist *&)list);
	}
};

class MCSocketwrite : public MCDLlist
{
public:
	real8 timeout;
	MCObjectHandle optr;
	MCNameRef message;
	char *buffer;
	uint4 size;
	uint4 done;
	Boolean writedone;

    // MM-2014-02-12: [[ SecureSocket ]] We now store against each individual write if it should be encrypted (rather than checking against socket).
	Boolean secure;
    
	MCSocketwrite(MCStringRef d, MCObject *o, MCNameRef m, Boolean secure);
	~MCSocketwrite();
	MCSocketwrite *next()
	{
		return (MCSocketwrite *)MCDLlist::next();
	}
	MCSocketwrite *prev()
	{
		return (MCSocketwrite *)MCDLlist::prev();
	}
	void appendto(MCSocketwrite *&list)
	{
		MCDLlist::appendto((MCDLlist *&)list);
	}
	MCSocketwrite *remove
	(MCSocketwrite *&list)
	{
		return (MCSocketwrite *)MCDLlist::remove
			       ((MCDLlist *&)list);
	}
};

typedef enum _mcsocketstate
{
	kMCSocketStateNew,
	kMCSocketStateResolving,
	kMCSocketStateConnecting,
	kMCSocketStateClosed,
	kMCSocketStateError,
} MCSocketState ;

class MCSocket
{
public:
	MCNameRef name;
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
	MCSocketState resolve_state;
	MCObjectHandle object;
	MCNameRef message;
	MCSocketread *revents;
	MCSocketwrite *wevents;
	char *rbuffer;
	uint4 rsize;
	uint4 nread;
	char *error;
	real8 timeout;
	MCSocketHandle fd;	
	// No other socket ever has the same (MCSocketList::Add), as another one gets
	// this one's descriptor when it is closed. 0 for one that is not in the list.
	uint64_t number;
	// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
	MCNameRef endhostname;
    MCNewAutoNameRef from;
    
	MCSocket(MCNameRef n, MCNameRef f, MCObject *o, MCNameRef m, Boolean d, MCSocketHandle sock, Boolean a, Boolean s, Boolean issecure);

	// (In socket_events.cpp.) What the engine has to hear of the socket now:
	// kMCSocketEventRead and so on. And what it does when some of it was found.
	uint32_t eventswanted() const;
	bool awaitsanswer() const;
	void handleevents(uint32_t p_events);

	// Tells Windows what to send messages about
	void setselect();
	void setselect(uint2 sflags);

	void close();
	Boolean init(MCSocketHandle newfd);

	// MM-2014-02-12: [[ SecureSocket ]] Pass if the read/write should be encrypted rather than checking against socket.
	int4 write(const char *buffer, uint4 towrite, Boolean securewrite);
	int4 read(char *buffer, uint4 toread, Boolean secureread);
	
	uint2 sslstate;
	Boolean sslverify;
	void doclose();
	// The other end has closed the connection
	void doend();

	void acceptone();

	~MCSocket();
	void deletereads();
	void deletewrites();
	void orphansharers();

	Boolean read_done();
	void readsome();
	void writesome();
	void processreadqueue();

	//ssl methods
	//ssl specific

	// What went wrong with the connection, from when it did until the script is
	// told (sslgraberror)
	MCAutoStringRef sslerror;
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

#ifdef MCSSL
	SSL *_ssl_conn;
	SSL_CTX *_ssl_context;
#endif
};

typedef bool (*MCHostNameResolveCallback)(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen);
typedef void (*MCSockAddrToStringCallback)(void *p_context, bool p_resolved, const char *p_hostname);

bool MCSocketHostNameResolve(const char *p_name, const char *p_port, int p_socktype, bool p_blocking,
							 MCHostNameResolveCallback p_callback, void *p_context);
bool MCSocketAddrToString(struct sockaddr *p_sockaddr, int p_addrlen, bool p_lookup_hostname, bool p_blocking,
						MCSockAddrToStringCallback p_callback, void *p_context);

bool MCS_name_to_sockaddr(MCStringRef p_name_in, struct sockaddr_in *r_addr,
						  MCHostNameResolveCallback p_callback, void *p_context);

bool MCS_name_to_sockaddr(MCStringRef p_name, struct sockaddr_in &r_addr);

bool MCS_name_to_host_and_port(MCStringRef p_name, MCStringRef &r_host, MCNumberRef &r_port);
bool MCS_host_and_port_to_sockaddr(MCStringRef p_host, MCNumberRef p_port, struct sockaddr_in *r_addr, MCHostNameResolveCallback p_callback, void *p_context);
bool MCS_host_and_port_to_sockaddr(MCStringRef p_host, MCNumberRef p_port, struct sockaddr_in &r_addr);


bool addrinfo_lookup(const char *p_name, const char *p_port, int p_socktype, struct addrinfo *&r_addrinfo);
bool sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, char *&r_string);

bool MCS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, bool p_blocking,
							MCSockAddrToStringCallback p_callback, void *p_context);
bool MCS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, MCStringRef &r_string);
bool MCS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, MCStringRef& r_string);

// (These are in socket_events.cpp. The engine for the web has its own.)

// To be called when a socket may want to hear of something else than before
// (MCSocket::eventswanted). False when nothing can be heard of any socket.
bool MCSocketsUpdateWatch(void);

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
// For an engine without windows on Windows, which asks its sockets itself
// (dskw32wait.cpp).
//
// Reads what a script has asked for since, and says whether a socket has sent a
// message since
bool MCSocketsHandleAsked(void);
// Whether something can be done with a socket now, and does it
bool MCSocketsAnyReady(void);
bool MCSocketsHandleReady(void);
#endif

// Adds a socket to MCsockets, or takes one out and deletes it, or all of them
// when the engine quits
void MCSocketsAppendToSocketList(MCSocket *s);
void MCSocketsRemoveFromSocketList(uint32_t socket_no);
void MCSocketsDeleteAll(void);

#endif // SOCKET_H
