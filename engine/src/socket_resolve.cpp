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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "command-host.h"
#include "object.h"

#include "network-settings.h"

#include "async-core.h"
#include "socket.h"
#include "socket_list.h"
#include "notify.h"

#include "ports.cpp"

// MW-2010-08-24: Make sure we include 'wspiapi' making it think we are
//   targetting Win2K to ensure that it 'makes' getaddrinfo.
#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
#include <ws2tcpip.h>
#include <wspiapi.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/param.h>
#endif

#ifdef TARGET_SUBPLATFORM_ANDROID
#include "mblandroidjava.h"
#endif

////////////////////////////////////////////////////////////////////////////////

uint32_t g_name_resolution_count = 0;

////////////////////////////////////////////////////////////////////////////////

bool addrinfo_lookup(const char *p_name, const char *p_port, int p_socktype, struct addrinfo *&r_addrinfo)
{
	struct addrinfo *t_addrinfo;
	struct addrinfo t_hints;

	OXTMemoryClear(&t_hints, sizeof(t_hints));
	t_hints.ai_socktype = p_socktype;
	// specify IPv4 addresses only
	t_hints.ai_family = AF_INET;
	t_hints.ai_flags = 0;

	int t_status;

	t_status = getaddrinfo(p_name, p_port, &t_hints, &t_addrinfo);

	if (t_status == 0)
	{
		r_addrinfo = t_addrinfo;
		return true;
	}
	else
		return false;
}

bool sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, char *&r_string)
{
	bool t_success = true;
	char *t_buffer = NULL;

	t_success = OXTMemoryAllocate(MAXHOSTNAMELEN, t_buffer);

	if (t_success)
	{
		int t_flags = 0;
		if (!p_lookup_hostname)
			t_flags |= NI_NUMERICHOST;
		int t_status = getnameinfo(p_addr, p_addrlen, t_buffer, MAXHOSTNAMELEN, NULL, 0, t_flags);
		t_success = (t_status == 0);
	}

	if (t_success)
		r_string = t_buffer;
	else
		OXTMemoryDeallocate(t_buffer);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

typedef void (*_thread_function)(void *p_context);
typedef void (*_notify_callback)(void *p_context);

struct _thread_notify_info
{
	_thread_function m_function;
	_notify_callback m_callback;
	void * m_context;
};

void notify_thread(void *p_context)
{
#ifdef TARGET_SUBPLATFORM_ANDROID
    // MM-2015-08-04: [[ Bug 15679 ]] Pushing the callback notification will call BreakWait which accesses the JNI.
    //   Make sure we attach this thread to the JVM so that we have a JNI interface pointer.
    OXTJavaAttachCurrentThread();
#endif
    
	_thread_notify_info *t_info;
	t_info = (_thread_notify_info*)p_context;

	t_info->m_function(t_info->m_context);

	// IM-2011-08-23: call OXTNotifyPush() with safe == false, as notification can be dispatched
	// during unsafe wait.  fixes broken hostnametoaddress call
	// (Somebody can wait for what was found. To add it takes memory, but not if this waits
	// until it was dealt with.)
	if (!OXTNotifyPush(t_info->m_callback, t_info->m_context, false, false))
		OXTNotifyPush(t_info->m_callback, t_info->m_context, true, false);
	OXTMemoryDelete(t_info);
    
#ifdef TARGET_SUBPLATFORM_ANDROID
    OXTJavaDetachCurrentThread();
#endif
}

bool launch_thread_with_notify(_thread_function p_thread, _notify_callback p_callback, void *p_context)
{
	bool t_success = true;
	_thread_notify_info *t_info = NULL;

	t_success = OXTMemoryNew(t_info);

	if (t_success)
	{
		t_info->m_function = p_thread;
		t_info->m_callback = p_callback;
		t_info->m_context = p_context;

		t_success = OXTAsyncThreadStart(notify_thread, t_info);
	}

	if (!t_success)
		OXTMemoryDelete(t_info);

	return t_success;
}

struct _addrinfo_lookup_info
{
	char *m_name;
	char *m_port;
	int m_socktype;

	bool m_success;
	addrinfo *m_addrinfo;

	bool m_blocking;
	bool m_finished;
	OXTHostNameResolveCallback m_callback;
	void *m_context;
};

void free_addrinfo_lookup_info(_addrinfo_lookup_info *t_info)
{
	if (t_info)
	{
		if (t_info->m_name)
			OXTCStringFree(t_info->m_name);
		if (t_info->m_port)
			OXTCStringFree(t_info->m_port);
		OXTMemoryDelete(t_info);
	}
}

void hostname_resolve_thread(void *p_context)
{
	_addrinfo_lookup_info *t_info = (_addrinfo_lookup_info*)p_context;

	struct addrinfo *t_addrinfo;
	bool t_success = addrinfo_lookup(t_info->m_name, t_info->m_port, t_info->m_socktype, t_addrinfo);

	if (t_success)
		t_info->m_addrinfo = t_addrinfo;

	t_info->m_success = t_success;
}

void hostname_resolve_notify_callback(void *p_context)
{
	_addrinfo_lookup_info *t_info = (_addrinfo_lookup_info*)p_context;

	g_name_resolution_count -= 1;
	
	if (t_info->m_success)
	{
		addrinfo *t_addrinfo = t_info->m_addrinfo;
		if (t_info->m_callback != NULL)
		{
			bool t_continue = true;
			addrinfo *t_node = t_addrinfo;

			while (t_node != NULL && t_continue)
			{
				t_continue = t_info->m_callback(t_info->m_context, true, t_node->ai_next == NULL, t_node->ai_addr, (int)t_node->ai_addrlen);
				t_node = t_node->ai_next;
			}
		}
		freeaddrinfo(t_addrinfo);
	}
	else
		t_info->m_callback(t_info->m_context, false, true, NULL, 0);

	if (t_info->m_blocking)
	{
		t_info->m_finished = true;
	}
	else
		free_addrinfo_lookup_info(t_info);
}

bool OXTSocketHostNameResolve(const char *p_name, const char *p_port, int p_socktype, bool p_blocking,
							OXTHostNameResolveCallback p_callback, void *p_context)
{
	_addrinfo_lookup_info *t_info = NULL;
	bool t_success = true;

	t_success = OXTMemoryNew(t_info);

	if (t_success)
	{
		t_info->m_socktype = p_socktype;

		t_info->m_finished = false;
		t_info->m_blocking = p_blocking;

		t_info->m_callback = p_callback;
		t_info->m_context = p_context;

		t_success = (OXTCStringClone(p_name, t_info->m_name) &&
			OXTCStringClone(p_port, t_info->m_port));
	}
    // SN-2014-12-16: [[ Bug 14181 ]] We can't notify on servers as there is no RunLoop.
    //  We do not create a thread to resolve the hostname.
	if (t_success)
#ifdef _SERVER
    {
        hostname_resolve_thread((void*)t_info);
        hostname_resolve_notify_callback((void*)t_info);
    }
#else
		t_success = launch_thread_with_notify(hostname_resolve_thread, hostname_resolve_notify_callback, t_info);
#endif
	if (t_success)
	{
		g_name_resolution_count += 1;
		if (p_blocking)
		{
			while (!t_info->m_finished)
			{
				// MW-2010-09-09: This call shouldn't allow dispatch.
				OXTsockets.GetScriptHost()->Wait(OXTNetworkConnectionSettings() . socket_timeout, true);
			}
			t_success = t_info->m_success;
			free_addrinfo_lookup_info(t_info);
		}
	}
	else
		free_addrinfo_lookup_info(t_info);
	
	return t_success;
}

bool hostname_resolve_first_sockaddr_callback(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen)
{
	if (p_resolved)
	{
		struct sockaddr_in *t_sockaddr = (struct sockaddr_in *)p_context;
		memcpy(&t_sockaddr->sin_addr, &((struct sockaddr_in *)p_addr)->sin_addr, sizeof(t_sockaddr->sin_addr));
	}
	return false;
}


bool OXTS_name_to_sockaddr(OXTStringRef p_name_in, struct sockaddr_in *r_addr, OXTHostNameResolveCallback p_callback, void *p_context)
{
	if (!OXTS_init_sockets())
		return false;

    OXTAutoStringRef t_name;
    uindex_t t_or;

    // support multiple opens to same host:port
    if (OXTStringFirstIndexOfChar(p_name_in, '|', 0, kOXTCompareExact, t_or))
    {
        if (!OXTStringCopySubstring(p_name_in, OXTRangeMake(0, t_or), &t_name))
            return false;
    }
    else
        t_name = p_name_in;

    // get port & id if set
    OXTAutoStringRef t_host;
    OXTAutoNumberRef t_port;
    if (!OXTS_name_to_host_and_port(*t_name, &t_host, &t_port))
        return false;
    
    // default port to http
    if (!t_port.IsSet())
    {
        if (!OXTNumberCreateWithUnsignedInteger(80, &t_port))
            return false;
    }

    return OXTS_host_and_port_to_sockaddr(*t_host, *t_port, r_addr, p_callback, p_context);
}

bool OXTS_name_to_sockaddr(OXTStringRef p_name, struct sockaddr_in &r_addr)
{
	return OXTS_name_to_sockaddr(p_name, &r_addr, NULL, NULL);
}

bool OXTS_name_to_host_and_port(OXTStringRef p_name, OXTStringRef &r_host, OXTNumberRef &r_port)
{
    OXTAutoStringRef t_host;
    OXTAutoNumberRef t_port;

    uindex_t t_colon;
    if (OXTStringFirstIndexOfChar(p_name, ':', 0, kOXTCompareExact, t_colon))
    {
        OXTAutoStringRef t_port_string;
        if (!OXTStringDivideAtIndex(p_name, t_colon, &t_host, &t_port_string))
        {
            OXTsockets.GetScriptHost()->SetResult("not a valid host:port string");
            return false;
        }
        
        if (!OXTNumberParse(*t_port_string, &t_port))
        {
            uint2 i;
            for (i = 0 ; i < ELEMENTS(port_table) ; i++)
            {
                if (OXTStringIsEqualToCString(*t_port_string, port_table[i].name, kOXTCompareExact))
                {
                    if (!OXTNumberCreateWithUnsignedInteger(port_table[i].port, &t_port))
                    {
                        OXTsockets.GetScriptHost()->SetResult("can't set port");
                        return false;
                    }
                    break;
                }
            }
            
            if (i == ELEMENTS(port_table))
            {
                OXTsockets.GetScriptHost()->SetResult("not a valid port");
                return false;
            }
        }

        if (!OXTNumberIsInteger(*t_port))
        {
            OXTsockets.GetScriptHost()->SetResult("not a valid port");
            return false;
        }

        integer_t t_port_int = OXTNumberFetchAsInteger(*t_port);
        if (t_port_int < 0 || t_port_int > UINT16_MAX)
        {
            OXTsockets.GetScriptHost()->SetResult("not a valid port");
            return false;
        }
    }
    else
        t_host = p_name;

    if (!OXTStringIsEmpty(*t_host))
        OXTValueAssign(r_host, *t_host);
    else
        r_host = NULL;
    if (t_port.IsSet())
        OXTValueAssign(r_port, *t_port);
    else
        r_port = NULL;
    return true;
}

bool OXTS_host_and_port_to_sockaddr(OXTStringRef p_host, OXTNumberRef p_port, struct sockaddr_in *r_addr, OXTHostNameResolveCallback p_callback, void *p_context)
{
    // OXT-Beyond: OXTS_name_to_host_and_port gives a nil host for a name with
    // nothing before its colon ("", ":80", "::1"), and OXTValueIsEmpty(nil)
    // crashed the engine: open socket to "" and hostAddressToName("") did,
    // in LiveCode Community 9.6.3 too. No host is no address, and the result
    // says so, as it does for a host name that no server knows.
    if (p_host == nil || p_port == nil)
    {
        OXTsockets.GetScriptHost()->SetResult("can't resolve hostname");
        return false;
    }

    if (OXTValueIsEmpty(p_host) || OXTValueIsEmpty(p_port))
        return false;
    
    OXTAutoMallocPointer<char> t_host;
    if (!OXTStringConvertToCString(p_host, &t_host))
        return false;
    
    uinteger_t t_port = OXTNumberFetchAsUnsignedInteger(p_port);
    OXTMemoryClear(r_addr, sizeof(struct sockaddr_in));
    r_addr->sin_family = AF_INET;
    r_addr->sin_port = OXTSwapInt16HostToNetwork((uint16_t) t_port);

    // if callback provided then start name resolve thread with that callback
    // else start name resolve thread with our own callback and wait for thread to finish
    if (p_callback == NULL)
        return OXTSocketHostNameResolve(*t_host, NULL, SOCK_STREAM, true, hostname_resolve_first_sockaddr_callback, r_addr);
    else
        return OXTSocketHostNameResolve(*t_host, NULL, SOCK_STREAM, false, p_callback, p_context);
}

bool OXTS_host_and_port_to_sockaddr(OXTStringRef p_host, OXTNumberRef p_port, struct sockaddr_in &r_addr)
{
    return OXTS_host_and_port_to_sockaddr(p_host, p_port, &r_addr, NULL, NULL);
}

////////////////////////////////////////////////////////////////////////////////

struct _sockaddr_to_string_info
{
	struct sockaddr *m_addr;
	int m_addrlen;

	bool m_success;
	char *m_string;

	bool m_blocking;
	bool m_finished;
	OXTSockAddrToStringCallback m_callback;
	void *m_context;
};

void free_sockaddr_to_string_info(_sockaddr_to_string_info *t_info)
{
	if (t_info)
	{
		if (t_info->m_addr)
			OXTMemoryDeallocate(t_info->m_addr);
		if (t_info->m_string)
			OXTCStringFree(t_info->m_string);
		OXTMemoryDelete(t_info);
	}
}

void sockaddr_to_string_thread(void *p_context)
{
	_sockaddr_to_string_info *t_info = (_sockaddr_to_string_info*)p_context;

	t_info->m_success = sockaddr_to_string(t_info->m_addr, t_info->m_addrlen, true, t_info->m_string);
}

void sockaddr_to_string_notify_callback(void *p_context)
{
	_sockaddr_to_string_info *t_info = (_sockaddr_to_string_info*)p_context;

	t_info->m_callback(t_info->m_context, t_info->m_success, t_info->m_string);

	if (t_info->m_blocking)
	{
		t_info->m_finished = true;
	}
	else
		free_sockaddr_to_string_info(t_info);
}

bool OXTSocketAddrToString(struct sockaddr *p_sockaddr, int p_addrlen, bool p_lookup_hostname, bool p_blocking,
						OXTSockAddrToStringCallback p_callback, void *p_context)
{
	_sockaddr_to_string_info *t_info = NULL;
	bool t_success = true;

	t_success = OXTMemoryNew(t_info);

	if (t_success)
	{
		t_success = OXTMemoryAllocateCopy(p_sockaddr, p_addrlen, t_info->m_addr);
		t_info->m_addrlen = p_addrlen;

		t_info->m_finished = false;
		t_info->m_blocking = p_blocking;

		t_info->m_callback = p_callback;
		t_info->m_context = p_context;
	}
	if (t_success)
	{
		t_success = launch_thread_with_notify(sockaddr_to_string_thread, sockaddr_to_string_notify_callback, t_info);
	}

	if (t_success)
	{
		g_name_resolution_count += 1;
		if (p_blocking)
		{
			while (!t_info->m_finished)
			{
				OXTsockets.GetScriptHost()->Wait(OXTNetworkConnectionSettings() . socket_timeout, true);
			}
			t_success = t_info->m_success;
			free_sockaddr_to_string_info(t_info);
		}
	}
	else
		free_sockaddr_to_string_info(t_info);

	return t_success;
}

bool OXTS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, bool p_blocking,
							OXTSockAddrToStringCallback p_callback, void *p_context)
{
	bool t_success = true;

	if (p_callback == NULL)
		return false;

	if (!p_lookup_hostname)
	{
		char *t_string;
        t_string = NULL;
		t_success = sockaddr_to_string(p_addr, p_addrlen, false, t_string);
		p_callback(p_context, t_success, t_string);
		OXTCStringFree(t_string);
	}
	else
	{
		t_success = OXTSocketAddrToString(p_addr, p_addrlen, p_lookup_hostname, p_blocking, p_callback, p_context);
	}

	return t_success;
}

struct _sockaddr_to_stringref_context
{
	bool success;
	OXTAutoStringRef name;
};

void sockaddr_to_stringref_callback(void *p_context, bool p_resolved, const char *p_name)
{
	struct _sockaddr_to_stringref_context* t_info = (_sockaddr_to_stringref_context*) p_context;

	t_info->success = p_resolved && OXTStringCreateWithNativeChars((const char_t*)p_name, OXTCStringLength(p_name), &t_info->name);
}

bool OXTS_sockaddr_to_string(struct sockaddr *p_addr, int p_addrlen, bool p_lookup_hostname, OXTStringRef& r_string)
{
	struct _sockaddr_to_stringref_context t_info;
	t_info.success = true;

	return OXTS_sockaddr_to_string(p_addr, p_addrlen, p_lookup_hostname, true, sockaddr_to_stringref_callback, &t_info) &&
		t_info.success && OXTStringCopy(*t_info.name, r_string);
}
