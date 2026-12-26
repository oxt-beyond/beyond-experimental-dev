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

#ifndef __MC_SOCKET_LIST__
#define __MC_SOCKET_LIST__

class MCSocket;

////////////////////////////////////////////////////////////////////////////////

// The sockets of the engine: those that a script has opened or listens with,
// and those that came of listening. One stays here until it is closed and has
// no more to be read (IO_cleansockets). They are in the order in which "the
// openSockets" gives them.
class MCSocketList
{
public:
	constexpr MCSocketList(void)
		: m_sockets(nullptr), m_count(0), m_last_number(0)
	{
	}

	uindex_t GetCount(void) const { return m_count; }
	MCSocket *operator [] (uindex_t p_index) const { return m_sockets[p_index]; }

	// Adds a socket, after all others, gives it its number, and deletes it when
	// its time has come. False when there is no memory left: then it is still
	// the caller's.
	bool Add(MCSocket *p_socket);

	// Takes a socket out, and deletes it. Those after it move up by one.
	void Remove(uindex_t p_index);

	// Takes all of them out, the last one first, and deletes them
	void Clear(void);

	// The first socket of that name. Upper and lower case are the same.
	bool Find(MCNameRef p_name, uindex_t& r_index) const;

	// The socket of that number, if it is still here
	bool FindNumber(uint64_t p_number, uindex_t& r_index) const;

private:
	MCSocketList(const MCSocketList&);
	MCSocketList& operator = (const MCSocketList&);

	MCSocket **m_sockets;
	uindex_t m_count;
	uint64_t m_last_number;
};

extern MCSocketList MCsockets;

////////////////////////////////////////////////////////////////////////////////

#endif
