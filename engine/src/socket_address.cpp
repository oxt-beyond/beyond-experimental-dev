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
#include "mcio.h"

#include "object.h"
#include "stack.h"
#include "card.h"
#include "mcerror.h"
#include "exec.h"

#include "util.h"
#include "variable.h"
#include "globals.h"
#include "scriptresult.h"
#include "osspec.h"

#include "socket.h"
#include "socket_system.h"

extern bool MCNetworkGetHostFromSocketId(MCStringRef p_socket, MCStringRef& r_host);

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

bool MCS_compare_host_domain(MCStringRef p_host_a, MCStringRef p_host_b)
{
	struct sockaddr_in t_host_a, t_host_b;

	if (MCS_name_to_sockaddr(p_host_a, t_host_a) && MCS_name_to_sockaddr(p_host_b, t_host_b))
	{
		return t_host_a.sin_addr.s_addr == t_host_b.sin_addr.s_addr;
	}
	else
		return false;
}

////////////////////////////////////////////////////////////////////////////////
//
// IP / hostname lookup functions
//

bool MCS_ha(MCSocket *s, MCStringRef& r_string)
{
	mc_sockaddr_in_t addr;

	socklen_t addrsize = sizeof(addr);
	getsockname(s->fd, (sockaddr *)&addr, &addrsize);

	return MCS_sockaddr_to_string((sockaddr *)&addr, addrsize, false, r_string);
}

bool MCS_hn(MCStringRef& r_string)
{
	if (!MCS_init_sockets())
	{
		r_string = MCValueRetain(kMCEmptyString);
		return true;
	}

	MCAutoNativeCharArray t_buffer;
	if (!t_buffer.Resize(MAXHOSTNAMELEN + 1))
		return false;

	gethostname((char*)t_buffer.Chars(), MAXHOSTNAMELEN);
	t_buffer.Shrink(MCCStringLength((char*)t_buffer.Chars()));

	return t_buffer.CreateStringAndRelease(r_string);
}

bool MCS_aton(MCStringRef p_address, MCStringRef& r_name)
{
	if (!MCS_init_sockets())
	{
		r_name = MCValueRetain(kMCEmptyString);
		return true;
	}

	MCAutoStringRef t_host;
	if (!MCNetworkGetHostFromSocketId(p_address, &t_host))
		return false;

	bool t_success = true;

	struct sockaddr_in t_addr;
	t_success = MCS_name_to_sockaddr(*t_host, t_addr);
	if (t_success)
	{
		t_success = MCS_sockaddr_to_string((sockaddr*)&t_addr, sizeof(t_addr), true, r_name);
	}
	if (t_success)
	{
		MCScriptResultSet("");
	}
	else
	{
		MCScriptResultSet("invalid host address");
		r_name = MCValueRetain(kMCEmptyString);
		t_success = true;
	}

	return t_success;
}


bool MCS_dnsresolve(MCStringRef p_hostname, MCStringRef& r_dns)
{
	if (!MCS_init_sockets())
		return false;

	bool t_success = true;

	struct sockaddr_in t_addr;
	t_success = MCS_name_to_sockaddr(p_hostname, t_addr);
	if (t_success)
	{

		t_success = MCS_sockaddr_to_string((sockaddr*)&t_addr, sizeof(t_addr), false, r_dns);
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
		MCListRef t_list = (MCListRef) p_context;
		MCAutoStringRef t_name;
		if (MCS_sockaddr_to_string(p_addr, p_addrlen, false, &t_name))
			return MCListAppend(t_list, *t_name);
	}
	return true;
}

typedef struct _mc_ntoa_message_callback_info
{
	MCObjectHandle target;
	MCStringRef name;
	MCNameRef message;
	MCListRef list;
} MCNToAMessageCallbackInfo;

static void free_ntoa_message_callback_info(MCNToAMessageCallbackInfo *t_info)
{
	if (t_info != NULL)
	{
		MCValueRelease(t_info->message);
		MCValueRelease(t_info->name);
		MCValueRelease(t_info->list);
		delete t_info;
	}
}

bool ntoa_message_callback(void *p_context, bool p_resolved, bool p_final, struct sockaddr *p_addr, int p_addrlen)
{
	MCNToAMessageCallbackInfo *t_info = (MCNToAMessageCallbackInfo*)p_context;
	ntoa_callback(t_info->list, p_resolved, p_final, p_addr, p_addrlen);

	if (p_final)
	{
        if (t_info -> target . IsValid())
        {
            MCAutoStringRef t_string;
            /* UNCHECKED */ MCListCopyAsString(t_info->list, &t_string);
            MCscreen->delaymessage(t_info->target, t_info->message, t_info->name, *t_string);
        }
		free_ntoa_message_callback_info(t_info);
	}
	return true;
}

bool MCS_ntoa(MCStringRef p_hostname, MCObject *p_target, MCNameRef p_message, MCListRef& r_addr)
{
	if (!MCS_init_sockets())
	{
		r_addr = MCValueRetain(kMCEmptyList);
		return true;
	}

	MCAutoStringRef t_host;
	if (!MCNetworkGetHostFromSocketId(p_hostname, &t_host))
		return false;

	MCAutoListRef t_list;
	if (!MCListCreateMutable('\n', &t_list))
		return false;

	bool t_success = true;
    MCAutoMallocPointer<char> t_host_cstring;
    /* UNCHECKED */ MCStringConvertToCString(*t_host, &t_host_cstring);

	if (MCNameIsEqualToCaseless(p_message, kMCEmptyName))
	{
		t_success = MCSocketHostNameResolve(*t_host_cstring, NULL, SOCK_STREAM, true, ntoa_callback, *t_list);
	}
	else
	{
		MCNToAMessageCallbackInfo *t_info = new (nothrow) MCNToAMessageCallbackInfo();
		t_success = t_info != NULL;
		if (t_success)
		{
			t_info->message = MCValueRetain(p_message);
			t_success = MCStringCopy(p_hostname, t_info->name);
		}
		if (t_success)
			t_success = MCListCreateMutable('\n', t_info->list);

		if (t_success)
		{
			t_info->target = p_target->GetHandle();
			t_success = MCSocketHostNameResolve(*t_host_cstring, NULL, SOCK_STREAM, false, ntoa_message_callback, t_info);
		}
		
		if (!t_success)
			free_ntoa_message_callback_info(t_info);
	}

	if (!t_success)
	{
		/* RESULT - !t_success doesn't necessarily mean an invalid address here */
		MCScriptResultSet("invalid host address");
	}
	else
	{
		MCScriptResultSet("");
	}

	if (t_success)
		t_success = MCListCopy(*t_list, r_addr);

	return t_success;
}

bool MCS_pa(MCSocket *s, MCStringRef& r_string)
{
	struct sockaddr_in addr;
	socklen_t addrsize = sizeof(addr);
    
	if (getpeername(s->fd, (sockaddr *)&addr, &addrsize) == 0)
        return MCS_sockaddr_to_string((sockaddr *)&addr, addrsize, false, r_string);
    else
    {
        // Backwards compatibility
        r_string = MCValueRetain(kMCEmptyString);
        return false;
    }
}

#if !defined(_WINDOWS_DESKTOP) && !defined(_WINDOWS_SERVER) && !defined(_MACOSX)
// (Windows' is in sysw32network.cpp and macOS' in sysosxnetwork.cpp)
bool MCS_hostaddress(MCStringRef &r_host_address)
{
	r_host_address = MCValueRetain(kMCEmptyString);
	return true;
}
#endif

////////////////////////////////////////////////////////////////////////////////
