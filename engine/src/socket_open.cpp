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

// Opening, accepting and closing sockets. (These were in opensslsocket.cpp.)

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

#include "util.h"
#include "variable.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "osspec.h"

#include "socket.h"
#include "socket_system.h"

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
extern Boolean wsainit(void);
#endif

////////////////////////////////////////////////////////////////////////////////

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
bool MCS_init_sockets()
{
	return wsainit() == True;
}

#else
bool MCS_init_sockets()
{
	return true;
}

#endif

// Makes a socket that nothing waits for. The result says so when there can be none.
static bool create_socket(Boolean p_datagram, MCSocketHandle& r_socket)
{
	MCSocketHandle t_socket = MCS_take_socket(socket(AF_INET, p_datagram ? SOCK_DGRAM : SOCK_STREAM, 0));
	if (!MCS_valid_socket(t_socket))
	{
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
		MCS_seterrno(WSAGetLastError());
#endif
		MCScriptResultSet("can't create socket");
		return false;
	}

#ifdef SO_NOSIGPIPE
	int t_no_signal = 1;
	setsockopt(t_socket, SOL_SOCKET, SO_NOSIGPIPE, (void *)&t_no_signal, sizeof(int));
#endif

	unsigned long t_no_waiting = 1;
	MCS_socket_ioctl(t_socket, FIONBIO, t_no_waiting);

	r_socket = t_socket;
	return true;
}

bool MCS_connect_socket(MCSocket *p_socket, struct sockaddr_in *p_addr)
{
	p_socket->resolve_state = kMCSocketStateConnecting;	
	if (p_socket != NULL && p_socket->fd != 0)
	{
		
        // check to see if a local host or port has been passed and if so, attempt to bind
        // if no local host has been passed then, if set, use the network interface
        MCAutoStringRef t_from_host;
        MCAutoNumberRef t_from_port;
        if (!MCValueIsEmpty(*p_socket->from))
        {
            if (!MCS_name_to_host_and_port(MCNameGetString(*p_socket->from), &t_from_host, &t_from_port))
            {
                p_socket->error = strclone("error parsing the local host and port");
                p_socket->doclose();
                return false;
            }
        }
        if (!t_from_host.IsSet() && MCNetworkConnectionSettings() . default_interface != NULL)
        {
            if (!MCStringCreateWithCString(MCNetworkConnectionSettings() . default_interface, &t_from_host))
            {
                p_socket->error = strclone("error parsing the network interface address");
                p_socket->doclose();
                return false;
            }
        }

        if (t_from_host.IsSet() || t_from_port.IsSet())
        {
            // the 0 defaults tell the OS to choose any avaliable host or port
            if (!t_from_host.IsSet())
            {
                if (!MCStringCreateWithCString("0.0.0.0", &t_from_host))
                {
                    p_socket->error = strclone("error setting the default local host");
                    p_socket->doclose();
                    return false;
                }
            }
            else if (!t_from_port.IsSet())
            {
                if (!MCNumberCreateWithUnsignedInteger(0, &t_from_port))
                {
                    p_socket->error = strclone("error setting the default local port");
                    p_socket->doclose();
                    return false;
                }
            }

            struct sockaddr_in t_bind_addr;
            if (!MCS_host_and_port_to_sockaddr(*t_from_host, *t_from_port, t_bind_addr))
            {
                p_socket->error = strclone("can't resolve local host and port");
                p_socket->doclose();
                return false;
            }

            // setting the SO_REUSEADDR option allows the same local address to be used to connect to multiple hosts
            int t_port_reuse = 1;
            if (setsockopt(p_socket->fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&t_port_reuse, sizeof(t_port_reuse)) != 0)
            {
                p_socket->error = strclone("can't use the local port");
                p_socket->doclose();
                return false;
            }

#ifdef SO_REUSEPORT
            // some platforms also require the SO_REUSEPORT option to be set in order to use the same local port for multiple connections
            t_port_reuse = 1;
            if (setsockopt(p_socket->fd, SOL_SOCKET, SO_REUSEPORT, (const char *)&t_port_reuse, sizeof(t_port_reuse)) != 0)
            {
				switch (errno)
				{
					case ENOPROTOOPT:
						// option not supported by OS, ignore error
						break;
					default:
						p_socket->error = strclone("can't use the local port");
						p_socket->doclose();
						return false;
				}
            }
#endif

            if (bind(p_socket->fd, (struct sockaddr *)&t_bind_addr, sizeof(struct sockaddr_in)) != 0)
            {
                p_socket->error = strclone("can't bind to local host and port");
                p_socket->doclose();
                return false;
            }
        }

		p_socket->setselect();

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

		if (connect(p_socket->fd, (struct sockaddr *)p_addr, sizeof(struct sockaddr_in)) == SOCKET_ERROR && errno != EINTR)
		{
			int wsaerr = WSAGetLastError();
			if (wsaerr != WSAEWOULDBLOCK)
			{
				p_socket->error = strclone("can't connect to host");
				p_socket->doclose();
				return false;
			}
		}
#else
		if ((connect(p_socket->fd, (struct sockaddr *)p_addr, sizeof(struct sockaddr_in)) == -1 && errno != EINPROGRESS && errno != EINTR))
		{
				p_socket->error = strclone("can't connect to host");
				p_socket->doclose();
			return false;
		}
#endif

	}
	return MCSocketsUpdateWatch();
}

typedef struct _mc_open_socket_callback_info
{
	MCSocket *m_socket;
	struct sockaddr_in m_sockaddr;
} MCOpenSocketCallbackInfo;

bool open_socket_resolve_callback(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen)
{
	MCOpenSocketCallbackInfo *t_info = (MCOpenSocketCallbackInfo*)p_context;
	MCSocket *t_socket = t_info->m_socket;
	if (t_socket->closing)
		t_socket->resolve_state = kMCSocketStateClosed;
	else
	{
		if (p_resolved)
		{
			struct sockaddr_in *t_addr = (struct sockaddr_in*)p_addr;
			t_addr->sin_family = t_info->m_sockaddr.sin_family;
			t_addr->sin_port = t_info->m_sockaddr.sin_port;
			MCS_connect_socket(t_socket, t_addr);
		}
		else
		{
			t_socket->resolve_state = kMCSocketStateError;
			t_socket->error = strclone("can't resolve hostname");
			t_socket->doclose();
		}
	}
	MCMemoryDelete(t_info);
	return false;
}

// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
MCSocket *MCS_open_socket(MCNameRef name, MCNameRef from, Boolean datagram, MCObject *o, MCNameRef mess, Boolean secure, Boolean sslverify, MCStringRef sslcertfile, MCNameRef hostname)
{
	if (!MCS_init_sockets())
		return NULL;

	struct sockaddr_in t_addr;
	if (mess == NULL)
	{
		if (!MCS_name_to_sockaddr(MCNameGetString(name), t_addr))
		{
			if (MCScriptResultIsClear())
				MCScriptResultSet("can't resolve hostname");
			return NULL;
		}
	}

	MCSocketHandle sock;
	if (!create_socket(datagram, sock))
		return NULL;

	// HH-2017-01-26: [[ Bug 18454 ]] Set the broadcast flagged base on property 'allowDatagramBroadcasts'
	if(datagram)
	{
		int t_broadcast;
		t_broadcast = MCNetworkConnectionSettings() . allow_datagram_broadcasts ? 1 : 0;
		setsockopt(sock, SOL_SOCKET, SO_BROADCAST, (const char *)&t_broadcast, sizeof(t_broadcast));
	}

	MCSocket *s = NULL;
	s = (MCSocket *)new MCSocket(name, from, o, mess, datagram, sock, False, False,secure);

	if (s != NULL)
	{
		s->setselect();

		if (secure)
		{
			s->sslstate |= SSTATE_RETRYCONNECT;
		}

		s->sslverify = sslverify;
		
		// MM-2014-06-13: [[ Bug 12567 ]] Added support for specifying an end host name to verify against.
		if (s -> sslverify)
			MCValueAssign(s -> endhostname, hostname);

		if (mess == NULL)
		{
			if (!MCS_connect_socket(s, &t_addr))
			{
				if (s->error != NULL)
					MCScriptResultSet(MCString(s->error));
				else
					MCScriptResultSet("can't connect to host");
				delete s;
				s = NULL;
			}
		}
		else
		{
			MCOpenSocketCallbackInfo *t_info = nullptr;
			/* UNCHECKED */ MCMemoryNew(t_info);
			t_info->m_socket = s;
			s->resolve_state = kMCSocketStateResolving;
			if (!MCS_name_to_sockaddr(MCNameGetString(s->name), &t_info->m_sockaddr, open_socket_resolve_callback, t_info))
			{
				MCMemoryDelete(t_info);
				delete s;
				s = nil;

				if (MCScriptResultIsClear())
					MCScriptResultSet("can't resolve hostname");
			}
		}
	}
	return s;
}

void MCS_close_socket(MCSocket *s)
{
	s->deletereads();

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	if (s->wevents == NULL)
#else
	if (s->wevents == NULL || (s->secure && s->sslstate & SSLRETRYFLAGS))
#endif
		s->deletewrites();

	s->closing = True;
	MCSocketsUpdateWatch();
}

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
static void set_result_to_last_error(void)
{
	int t_error = WSAGetLastError();
	MCS_seterrno(t_error);
	char buffer[17 + I4L];
	sprintf(buffer, "Error %d on socket", t_error);
	MCScriptResultSet(buffer);
}
#endif

MCSocket *MCS_accept(uint2 port, MCObject *object, MCNameRef message, Boolean datagram,Boolean secure,Boolean sslverify, MCStringRef sslcertfile)
{
	if (!MCS_init_sockets())
		return NULL;

	MCSocketHandle sock;
	if (!create_socket(datagram, sock))
		return NULL;

	int on = 1;
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (char *)&on, sizeof(on));

#ifdef SO_REUSEPORT
    on = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, (const char *)&on, sizeof(on)) != 0)
    {
		switch (errno)
		{
			case ENOPROTOOPT:
				// option not supported by OS, ignore error
				break;
			default:
				MCScriptResultSet("can't reuse port");
				MCS_destroy_socket(sock);
				return NULL;
		}
    }
#endif

	mc_sockaddr_in_t addr;

	memset((char *)&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	
	if (MCNetworkConnectionSettings() . default_interface != NULL)
	{
		MCAutoStringRef t_interface;
		if (!MCStringCreateWithCString(MCNetworkConnectionSettings() . default_interface, &t_interface) ||
			!MCS_name_to_sockaddr(*t_interface, addr))
		{
			MCScriptResultSet("can't resolve network interface");
			MCS_destroy_socket(sock);
			return NULL;
		}
	}
	else
		addr.sin_addr.s_addr = MCSwapInt32HostToNetwork(INADDR_ANY);
	
	addr.sin_port = MCSwapInt16HostToNetwork(port);
	
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)

	if (bind(sock, (struct sockaddr *)&addr, sizeof(addr))
	        || (!datagram && listen(sock, SOMAXCONN)))
	{
		set_result_to_last_error();
		MCS_destroy_socket(sock);
		return NULL;
	}
#else
	if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
	{
		MCScriptResultSet("Error binding socket");
		MCS_destroy_socket(sock);
		return NULL;
	}
	if (!datagram)
		listen(sock, SOMAXCONN);
#endif
    
    if (0 == port)
    {
        socklen_t addrsize = sizeof(addr);
        if (getsockname(sock, (sockaddr *)&addr, &addrsize) < 0)
        {
            MCScriptResultSet("can't get bound port");
            MCS_destroy_socket(sock);
            return NULL;
        }
        
        port =  MCSwapInt16NetworkToHost(((struct sockaddr_in *)&addr)->sin_port);
    }
    
    // AL-2015-01-05: [[ Bug 14287 ]] Create name using the number of chars written to the string.
    uindex_t t_length;
    /* UNCHECKED */ MCAutoPointer<char_t[]> t_port_chars = new (nothrow) char_t[U2L];
    t_length = sprintf((char *)(*t_port_chars), "%d", port);

	MCNewAutoNameRef t_portname;
	if (!MCNameCreateWithNativeChars(*t_port_chars, t_length, &t_portname))
        return nil;
    
	MCSocket *t_socket = new MCSocket(*t_portname, NULL, object, message, datagram, sock, True, False, secure);
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
	// (one that has come since listen() is told of, too)
	if (!t_socket->askfor(datagram ? FD_READ : FD_ACCEPT))
	{
		set_result_to_last_error();
		delete t_socket;
		return NULL;
	}
#endif
	return t_socket;
}

// MM-2014-02-12: [[ SecureSocket ]] New secure socket command. If socket is not already secure, flag as secure to ensure future communications are encrypted.
// MM-2014-06-13: [[ Bug 12567 ]] Added support for passing in host name to verify against.
void MCS_secure_socket(MCSocket *s, Boolean sslverify, MCNameRef end_hostname)
{
	if (!s -> secure)
	{
		s -> secure = True;
		s -> sslverify = sslverify;
		s -> sslstate |= SSTATE_RETRYCONNECT;
		
		if (s -> sslverify)
			MCValueAssign(s -> endhostname, end_hostname);
	}
}

////////////////////////////////////////////////////////////////////////////////
