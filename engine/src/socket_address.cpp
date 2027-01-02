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

// Names and addresses: of this computer, of others, and of the two ends of a
// connection. (These were in opensslsocket.cpp. What asks for the address of a
// name, in a thread of its own, is in socket_resolve.cpp.)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "command-host.h"
#include "object.h"
#include "osspec.h"

#include "socket.h"
#include "socket_list.h"
#include "socket_system.h"

////////////////////////////////////////////////////////////////////////////////

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
int inet_aton(const char *cp, struct in_addr *inp)
{
	unsigned long rv = inet_addr(cp);
	if (rv == -1)
		return False;
	memcpy(inp, &rv, sizeof(unsigned long));
	return True;
}
#endif

// The parts of "host:port|id": where there is none it is empty
static bool OXTNetworkSplitSocketId(OXTStringRef p_sock, OXTStringRef& r_host, OXTStringRef& r_port, OXTStringRef& r_id)
{
	uindex_t t_len;
	uindex_t t_port_index, t_id_index;
	uindex_t t_port_len, t_id_len;
	t_len = OXTStringGetLength(p_sock);
	if (OXTStringFirstIndexOfChar(p_sock, '|', 0, kOXTStringOptionCompareExact, t_id_index))
	{
		t_id_index += 1;
		t_id_len = t_len - t_id_index;
		t_len -= t_id_len + 1;
	}
	else
		t_id_index = t_id_len = 0;

	if (OXTStringFirstIndexOfChar(p_sock, ':', 0, kOXTStringOptionCompareExact, t_port_index) &&
		t_port_index < t_len)
	{
		t_port_index += 1;
		t_port_len = t_len - t_port_index;
		t_len -= t_port_len + 1;
	}
	else
		t_port_index = t_port_len = 0;

	return OXTStringCopySubstring(p_sock, OXTRangeMake(0, t_len), r_host) &&
		OXTStringCopySubstring(p_sock, OXTRangeMake(t_port_index, t_port_len), r_port) &&
		OXTStringCopySubstring(p_sock, OXTRangeMake(t_id_index, t_id_len), r_id);
}

static bool OXTNetworkGetHostFromSocketId(OXTStringRef p_socket, OXTStringRef& r_host)
{
	OXTAutoStringRef t_port, t_id;
	return OXTNetworkSplitSocketId(p_socket, r_host, &t_port, &t_id);
}

////////////////////////////////////////////////////////////////////////////////
//
// IP / hostname lookup functions
//

bool OXTS_ha(OXTSocket *s, OXTStringRef& r_string)
{
	mc_sockaddr_in_t addr;

	socklen_t addrsize = sizeof(addr);
	// OXT-Beyond: a socket whose host is still looked up has no address yet. It is
	//   0.0.0.0 then, as for one that the system has and that is not connected.
	if (s->fd == 0 || getsockname(s->fd, (sockaddr *)&addr, &addrsize) != 0)
	{
		memset(&addr, 0, sizeof(addr));
		addr.sin_family = AF_INET;
		addrsize = sizeof(addr);
	}

	return OXTS_sockaddr_to_string((sockaddr *)&addr, addrsize, false, r_string);
}

bool OXTS_hn(OXTStringRef& r_string)
{
	if (!OXTS_init_sockets())
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	OXTAutoNativeCharArray t_buffer;
	if (!t_buffer.Resize(MAXHOSTNAMELEN + 1))
		return false;

	gethostname((char*)t_buffer.Chars(), MAXHOSTNAMELEN);
	t_buffer.Shrink(OXTCStringLength((char*)t_buffer.Chars()));

	return t_buffer.CreateStringAndRelease(r_string);
}

bool OXTS_aton(OXTStringRef p_address, OXTStringRef& r_name)
{
	if (!OXTS_init_sockets())
	{
		r_name = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	OXTAutoStringRef t_host;
	if (!OXTNetworkGetHostFromSocketId(p_address, &t_host))
		return false;

	bool t_success = true;

	struct sockaddr_in t_addr;
	t_success = OXTS_name_to_sockaddr(*t_host, t_addr);
	if (t_success)
	{
		t_success = OXTS_sockaddr_to_string((sockaddr*)&t_addr, sizeof(t_addr), true, r_name);
	}
	if (t_success)
	{
		OXTsockets.GetScriptHost()->SetResult("");
	}
	else
	{
		OXTsockets.GetScriptHost()->SetResult("invalid host address");
		r_name = OXTValueRetain(kOXTEmptyString);
		t_success = true;
	}

	return t_success;
}


bool OXTS_dnsresolve(OXTStringRef p_hostname, OXTStringRef& r_dns)
{
	if (!OXTS_init_sockets())
		return false;

	bool t_success = true;

	struct sockaddr_in t_addr;
	t_success = OXTS_name_to_sockaddr(p_hostname, t_addr);
	if (t_success)
	{

		t_success = OXTS_sockaddr_to_string((sockaddr*)&t_addr, sizeof(t_addr), false, r_dns);
	}

	if (t_success)
		return true;
	else
		return false;
}

bool ntoa_callback(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen)
{
	if (p_resolved)
	{
		OXTListRef t_list = (OXTListRef) p_context;
		OXTAutoStringRef t_name;
		if (OXTS_sockaddr_to_string(p_addr, p_addrlen, false, &t_name))
			return OXTListAppend(t_list, *t_name);
	}
	return true;
}

typedef struct _mc_ntoa_message_callback_info
{
	OXTObjectHandle target;
	OXTStringRef name;
	OXTNameRef message;
	OXTListRef list;
} OXTNToAMessageCallbackInfo;

static void free_ntoa_message_callback_info(OXTNToAMessageCallbackInfo *t_info)
{
	if (t_info != NULL)
	{
		OXTValueRelease(t_info->message);
		OXTValueRelease(t_info->name);
		OXTValueRelease(t_info->list);
		delete t_info;
	}
}

bool ntoa_message_callback(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen)
{
	OXTNToAMessageCallbackInfo *t_info = (OXTNToAMessageCallbackInfo*)p_context;
	ntoa_callback(t_info->list, p_resolved, p_final, p_addr, p_addrlen);

	if (p_final)
	{
        if (t_info -> target . IsValid())
        {
            OXTAutoStringRef t_string;
            OXTMust(OXTListCopyAsString(t_info->list, &t_string));
            OXTsockets.GetScriptHost()->Send(t_info->target, t_info->message, t_info->name, *t_string);
        }
		free_ntoa_message_callback_info(t_info);
	}
	return true;
}

bool OXTS_ntoa(OXTStringRef p_hostname, OXTObject *p_target, OXTNameRef p_message, OXTListRef& r_addr)
{
	if (!OXTS_init_sockets())
	{
		r_addr = OXTValueRetain(kOXTEmptyList);
		return true;
	}

	OXTAutoStringRef t_host;
	if (!OXTNetworkGetHostFromSocketId(p_hostname, &t_host))
		return false;

	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	bool t_success = true;
    OXTAutoMallocPointer<char> t_host_cstring;
    if (!OXTStringConvertToCString(*t_host, &t_host_cstring))
        return false;

	if (OXTNameIsEqualToCaseless(p_message, kOXTEmptyName))
	{
		t_success = OXTSocketHostNameResolve(*t_host_cstring, NULL, SOCK_STREAM, true, ntoa_callback, *t_list);
	}
	else
	{
		OXTNToAMessageCallbackInfo *t_info = new (nothrow) OXTNToAMessageCallbackInfo();
		t_success = t_info != NULL;
		if (t_success)
		{
			t_info->message = OXTValueRetain(p_message);
			t_success = OXTStringCopy(p_hostname, t_info->name);
		}
		if (t_success)
			t_success = OXTListCreateMutable('\n', t_info->list);

		if (t_success)
		{
			t_info->target = p_target->GetHandle();
			t_success = OXTSocketHostNameResolve(*t_host_cstring, NULL, SOCK_STREAM, false, ntoa_message_callback, t_info);
		}
		
		if (!t_success)
			free_ntoa_message_callback_info(t_info);
	}

	if (!t_success)
	{
		/* RESULT - !t_success doesn't necessarily mean an invalid address here */
		OXTsockets.GetScriptHost()->SetResult("invalid host address");
	}
	else
	{
		OXTsockets.GetScriptHost()->SetResult("");
	}

	if (t_success)
		t_success = OXTListCopy(*t_list, r_addr);

	return t_success;
}

bool OXTS_pa(OXTSocket *s, OXTStringRef& r_string)
{
	struct sockaddr_in addr;
	socklen_t addrsize = sizeof(addr);
    
	if (getpeername(s->fd, (sockaddr *)&addr, &addrsize) == 0)
        return OXTS_sockaddr_to_string((sockaddr *)&addr, addrsize, false, r_string);
    else
    {
        // Backwards compatibility
        r_string = OXTValueRetain(kOXTEmptyString);
        return false;
    }
}

#if !defined(_WINDOWS_DESKTOP) && !defined(_WINDOWS_SERVER) && !defined(_MACOSX)
// (Windows' is in sysw32network.cpp and macOS' in sysosxnetwork.cpp)
bool OXTS_hostaddress(OXTStringRef &r_host_address)
{
	r_host_address = OXTValueRetain(kOXTEmptyString);
	return true;
}
#endif

////////////////////////////////////////////////////////////////////////////////
