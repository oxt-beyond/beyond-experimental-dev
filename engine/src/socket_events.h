/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef __OXT_SOCKET_EVENTS__
#define __OXT_SOCKET_EVENTS__

////////////////////////////////////////////////////////////////////////////////

// What there is to hear of a socket: what select() tells
enum
{
	// Something came, or a connection to accept, or the connection has ended
	kOXTSocketEventRead = 1 << 0,
	// More can be written, or the connection was made, or it was refused
	kOXTSocketEventWrite = 1 << 1,
	// Urgent data came, or (on Windows) the connection was refused
	kOXTSocketEventException = 1 << 2,
};

////////////////////////////////////////////////////////////////////////////////

#if defined(_WINDOWS_DESKTOP) || defined(_WINDOWS_SERVER)
// What Windows tells of a socket comes as a message to this window. It is there from the first
// socket on.
HWND OXTWindowsGetSocketWindow(void);

// An engine without windows has this in its place. It is set when there is something for one of
// the sockets, and ends the sleep of such an engine (OXTWindowsWait, dskw32wait.h).
HANDLE OXTWindowsGetSocketEvent(void);

// Which of the two it is: the server engine never has windows.
bool OXTWindowsSocketsHaveWindow(void);
#endif

////////////////////////////////////////////////////////////////////////////////

#endif
