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
#include "mcio.h"



#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

extern Boolean wsainit(void);

////////////////////////////////////////////////////////////////////////////////

bool MCS_getnetworkinterfaces(MCStringRef& r_interfaces)
{
	bool t_success;
	t_success = true;
	
	MCAutoListRef t_list;
	t_success = MCListCreateMutable('\n', &t_list);
	
	PIP_ADAPTER_INFO t_adapter_info;
	t_adapter_info = NULL;
	if (t_success)
		t_success = MCMemoryAllocate(sizeof(IP_ADAPTER_INFO), t_adapter_info);
	
	// An initial call to GetAdaptersInfo is needed to determine the size of the buffer we
	//	need to allocate.
	ULONG t_output_buffer_len;
	if (t_success)
	{
		t_output_buffer_len = sizeof(IP_ADAPTER_INFO);
		if (GetAdaptersInfo(t_adapter_info, &t_output_buffer_len) == ERROR_BUFFER_OVERFLOW) 
		{
			MCMemoryDelete(t_adapter_info);
			t_success = MCMemoryAllocate(t_output_buffer_len, t_adapter_info); 
		}
	}
	
    if (t_success)
	{
		if (GetAdaptersInfo(t_adapter_info, &t_output_buffer_len) == NO_ERROR)
		{
			PIP_ADAPTER_INFO t_adapter;
			for (t_adapter = t_adapter_info; t_adapter != NULL; t_adapter = t_adapter->Next)
			{
				// Each adapter may have several IP addresses, so be sure to list them all.
				PIP_ADDR_STRING t_ip_addr;
				for(t_ip_addr = &t_adapter->IpAddressList; t_ip_addr != NULL; t_ip_addr = t_ip_addr->Next)
				{
					if (t_success)
					{
						MCAutoStringRef t_interface;
						MCStringFormat(&t_interface, "%s", t_ip_addr->IpAddress.String);
						t_success = MCListAppend(*t_list, *t_interface);
					}
				}
					
			}
		}
	}
	
    if (t_adapter_info != NULL)
        MCMemoryDelete(t_adapter_info);

	if (t_success)
		return MCListCopyAsString(*t_list, r_interfaces);

	return false;
}
/*
void MCS_getnetworkinterfaces(MCExecPoint& ep)
{
	ep.clear();

	bool t_success;
	t_success = true;
	
	PIP_ADAPTER_INFO t_adapter_info;
	t_adapter_info = NULL;
	if (t_success)
		t_success = MCMemoryAllocate(sizeof(IP_ADAPTER_INFO), t_adapter_info);
	
	// An initial call to GetAdaptersInfo is needed to determine the size of the buffer we
	//	need to allocate.
	ULONG t_output_buffer_len;
	if (t_success)
	{
		t_output_buffer_len = sizeof(IP_ADAPTER_INFO);
		if (GetAdaptersInfo(t_adapter_info, &t_output_buffer_len) == ERROR_BUFFER_OVERFLOW) 
		{
			MCMemoryDelete(t_adapter_info);
			t_success = MCMemoryAllocate(t_output_buffer_len, t_adapter_info); 
		}
	}
	
    if (t_success)
	{
		if (GetAdaptersInfo(t_adapter_info, &t_output_buffer_len) == NO_ERROR)
		{
			PIP_ADAPTER_INFO t_adapter;
			for (t_adapter = t_adapter_info; t_adapter != NULL; t_adapter = t_adapter->Next)
			{
				// Each adapter may have several IP addresses, so be sure to list them all.
				PIP_ADDR_STRING t_ip_addr;
				for(t_ip_addr = &t_adapter->IpAddressList; t_ip_addr != NULL; t_ip_addr = t_ip_addr->Next)
				{
					if (ep.getsvalue().getlength() != 0)
						ep.appendstringf("\n");
					ep.appendstringf("%s", t_ip_addr->IpAddress.String);
				}
			}
		}
	}
	
    if (t_adapter_info != NULL)
        MCMemoryDelete(t_adapter_info);
}
*/
////////////////////////////////////////////////////////////////////////////////

// The first interface that runs, is not the loopback and has family AF_INET.
// Ideally, we would search for the one which has the 'internet gateway' defined -
// but it isn't clear how one might do that.
bool MCS_hostaddress(MCStringRef &r_host_address)
{
	if (!wsainit())
		return NULL;

	SOCKET t_socket;
	t_socket = socket(AF_INET, SOCK_DGRAM, 0);
	if (t_socket != INVALID_SOCKET)
	{
		INTERFACE_INFO t_interfaces[32];
		DWORD t_result_length;
		int t_result = WSAIoctl(t_socket, SIO_GET_INTERFACE_LIST, NULL, 0, (LPVOID)t_interfaces, sizeof(t_interfaces), &t_result_length, NULL, NULL);
		closesocket(t_socket);
		if (t_result != SOCKET_ERROR)
		{
			for(unsigned int i = 0; i < (t_result_length / sizeof(INTERFACE_INFO)); ++i)
			{
				if ((t_interfaces[i] . iiFlags & IFF_UP) != 0 &&
					(t_interfaces[i] . iiFlags & IFF_LOOPBACK) == 0 &&
					t_interfaces[i] . iiAddress . Address . sa_family == AF_INET)
					return MCStringCreateWithCString(inet_ntoa(t_interfaces[i] . iiAddress . AddressIn . sin_addr), r_host_address);
			}
		}
	}

	r_host_address = MCValueRetain(kMCEmptyString);
	return true;
}

////////////////////////////////////////////////////////////////////////////////
