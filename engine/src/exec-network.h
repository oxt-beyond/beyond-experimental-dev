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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_NETWORK__
#define __MC_EXEC_NETWORK__

// URLs, sockets, and names on the network.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCNetworkInitialize(void);
void MCNetworkFinalize(void);

void MCNetworkEvalDNSServers(MCExecContext& ctxt, MCStringRef& r_servers);
void MCNetworkEvalCachedUrls(MCExecContext& ctxt, MCStringRef& r_string);
void MCNetworkEvalUrlStatus(MCExecContext& ctxt, MCStringRef p_url, MCStringRef& r_status);
void MCNetworkEvalHostAddress(MCExecContext& ctxt, MCNameRef p_socket, MCStringRef& r_address);
void MCNetworkEvalPeerAddress(MCExecContext& ctxt, MCNameRef p_socket, MCStringRef& r_address);
void MCNetworkEvalHostAddressToName(MCExecContext& ctxt, MCStringRef p_address, MCStringRef &r_name);
void MCNetworkEvalHostNameToAddress(MCExecContext& ctxt, MCStringRef p_hostname, MCNameRef p_message, MCStringRef& r_string);
void MCNetworkEvalHostName(MCExecContext& ctxt, MCStringRef& r_string);
void MCNetworkEvalOpenSockets(MCExecContext& ctxt, MCStringRef& r_string);

void MCNetworkEvalHTTPProxyForURL(MCExecContext& ctxt, MCStringRef p_url, MCStringRef p_host, MCStringRef& r_proxy);
void MCNetworkEvalHTTPProxyForURLWithPAC(MCExecContext& ctxt, MCStringRef p_url, MCStringRef p_host, MCStringRef p_pac, MCStringRef& r_proxy);

void MCNetworkExecCloseSocket(MCExecContext& ctxt, MCNameRef p_socket);

void MCNetworkExecDeleteUrl(MCExecContext& ctxt, MCStringRef p_target);

void MCNetworkExecLoadUrl(MCExecContext& ctxt, MCStringRef p_url, MCNameRef p_message);
void MCNetworkExecUnloadUrl(MCExecContext& ctxt, MCStringRef p_url);

void MCNetworkExecOpenSocket(MCExecContext& ctxt, MCNameRef p_name, MCNameRef p_from_address, MCNameRef p_message, MCNameRef p_end_hostname);
void MCNetworkExecOpenSecureSocket(MCExecContext& ctxt, MCNameRef p_name, MCNameRef p_from_address, MCNameRef p_message, MCNameRef p_end_hostname, bool p_with_verification);
void MCNetworkExecOpenDatagramSocket(MCExecContext& ctxt, MCNameRef p_name, MCNameRef p_from_address, MCNameRef p_message, MCNameRef p_end_hostname);

void MCNetworkExecPostToUrl(MCExecContext& ctxt, MCValueRef p_data, MCStringRef p_url);

void MCNetworkExecAcceptConnectionsOnPort(MCExecContext& ctxt, uint2 p_port, MCNameRef p_message);
void MCNetworkExecAcceptDatagramConnectionsOnPort(MCExecContext& ctxt, uint2 p_port, MCNameRef p_message);
void MCNetworkExecAcceptSecureConnectionsOnPort(MCExecContext& ctxt, uint2 p_port, MCNameRef p_message, bool p_with_verification);

void MCNetworkExecReadFromSocketFor(MCExecContext& ctxt, MCNameRef p_socket, uint4 p_count, int p_unit_type, MCNameRef p_message);
void MCNetworkExecReadFromSocketUntil(MCExecContext& ctxt, MCNameRef p_socket, MCStringRef p_sentinel, MCNameRef p_message);

void MCNetworkExecWriteToSocket(MCExecContext& ctxt, MCNameRef p_socket, MCStringRef p_data, MCNameRef p_message);

void MCNetworkExecPutIntoUrl(MCExecContext& ctxt, MCValueRef value, int prep, MCUrlChunkPtr url);

void MCNetworkExecReturnValueAndUrlResult(MCExecContext& ctxt, MCValueRef value, MCValueRef url_result);

void MCNetworkGetUrlResponse(MCExecContext& ctxt, MCStringRef& r_value);

void MCNetworkGetFtpProxy(MCExecContext& ctxt, MCStringRef& r_value);
void MCNetworkSetFtpProxy(MCExecContext& ctxt, MCStringRef p_value);
void MCNetworkGetHttpProxy(MCExecContext& ctxt, MCStringRef& r_value);
void MCNetworkSetHttpProxy(MCExecContext& ctxt, MCStringRef p_value);
void MCNetworkGetHttpHeaders(MCExecContext& ctxt, MCStringRef& r_value);
void MCNetworkSetHttpHeaders(MCExecContext& ctxt, MCStringRef p_value);
void MCNetworkGetSocketTimeout(MCExecContext& ctxt, double& r_value);
void MCNetworkSetSocketTimeout(MCExecContext& ctxt, double p_value);

void MCNetworkGetDefaultNetworkInterface(MCExecContext& ctxt, MCStringRef& r_value);
void MCNetworkSetDefaultNetworkInterface(MCExecContext& ctxt, MCStringRef p_value);
void MCNetworkGetNetworkInterfaces(MCExecContext& ctxt, MCStringRef& r_value);

void MCNetworkGetAllowDatagramBroadcasts(MCExecContext& ctxt, bool& r_value);
void MCNetworkSetAllowDatagramBroadcasts(MCExecContext& ctxt, bool p_value);

void MCNetworkExecSetUrl(MCExecContext& ctxt, MCValueRef p_value, MCStringRef p_url);
void MCNetworkExecPutIntoUrl(MCExecContext& ctxt, MCStringRef p_value, int p_where, MCStringRef p_url);

void MCNetworkMarkUrl(MCExecContext& ctxt, MCStringRef p_url, MCMarkedText& r_mark);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_NETWORK__
