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

#ifndef __MC_SOCKET_EVENTS__
#define __MC_SOCKET_EVENTS__

////////////////////////////////////////////////////////////////////////////////

// What there is to hear of a socket: what select() tells
enum
{
	// Something came, or a connection to accept, or the connection has ended
	kMCSocketEventRead = 1 << 0,
	// More can be written, or the connection was made, or it was refused
	kMCSocketEventWrite = 1 << 1,
	// Urgent data came, or (on Windows) the connection was refused
	kMCSocketEventException = 1 << 2,
};

////////////////////////////////////////////////////////////////////////////////

#endif
