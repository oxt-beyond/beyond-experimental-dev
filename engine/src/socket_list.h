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

#ifndef __OXT_SOCKET_LIST__
#define __OXT_SOCKET_LIST__

class OXTScriptHost;
class OXTSocket;

////////////////////////////////////////////////////////////////////////////////

// The sockets of the engine: those that a script has opened or listens with,
// and those that came of listening. One stays here until it is closed and has
// no more to be read (IO_cleansockets). They are in the order in which "the
// openSockets" gives them.
class OXTSocketList
{
public:
	constexpr OXTSocketList(void)
		: m_sockets(nullptr), m_count(0), m_last_number(0), m_script_host(nullptr)
	{
	}

	// The engine, as far as the sockets need it. It is the caller's
	void SetScriptHost(OXTScriptHost *p_host) { m_script_host = p_host; }
	OXTScriptHost *GetScriptHost(void) const { return m_script_host; }

	uindex_t GetCount(void) const { return m_count; }
	OXTSocket *operator [] (uindex_t p_index) const { return m_sockets[p_index]; }

	// The number of a new socket, higher than that of any other so far
	uint64_t NewNumber(void) { return ++m_last_number; }

	// Adds a socket, after all others (they were made before it), and deletes it
	// when its time has come. False when there is no memory left: then it is still
	// the caller's.
	bool Add(OXTSocket *p_socket);

	// Takes a socket out, and deletes it. Those after it move up by one.
	void Remove(uindex_t p_index);

	// Takes all of them out, the last one first, and deletes them
	void Clear(void);

	// The first socket of that name. Upper and lower case are the same.
	bool Find(OXTNameRef p_name, uindex_t& r_index) const;

	// Whether a socket has that name that is not over: a new one of this name would be taken
	// for it
	bool IsTaken(OXTNameRef p_name) const;

	// The socket of that number, if it is still here
	bool FindNumber(uint64_t p_number, uindex_t& r_index) const;

private:
	OXTSocketList(const OXTSocketList&);
	OXTSocketList& operator = (const OXTSocketList&);

	OXTSocket **m_sockets;
	uindex_t m_count;
	uint64_t m_last_number;
	OXTScriptHost *m_script_host;
};

extern OXTSocketList OXTsockets;

////////////////////////////////////////////////////////////////////////////////

#endif
