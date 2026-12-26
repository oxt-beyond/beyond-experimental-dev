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

#ifndef __SYSUNXPIPE_H__
#define __SYSUNXPIPE_H__

////////////////////////////////////////////////////////////////////////////////

// The pipes of Linux, macOS and Android: those to and from the programs that the
// first two start (dskunxprocess.h), and the one that wakes the thread waiting
// for the sockets of all three (sysunxsocketwatch.h).
//
// Nothing of the engine is used here.

////////////////////////////////////////////////////////////////////////////////

// A program that is started later does not get p_fd
bool MCUnixSetCloseOnExec(int p_fd);

// Reads and writes of p_fd no longer wait
bool MCUnixSetNonBlocking(int p_fd);

// A pipe that only the program started with one of its ends gets. An end that
// was not taken is closed at the end.
class MCUnixPipe
{
public:
	MCUnixPipe(void);
	~MCUnixPipe(void);

	// False with errno set
	bool Open(void);

	int GetReadEnd(void) const { return m_ends[0]; }
	int GetWriteEnd(void) const { return m_ends[1]; }

	void CloseReadEnd(void) { CloseEnd(0); }
	void CloseWriteEnd(void) { CloseEnd(1); }

	// The end is the caller's from now on
	int TakeReadEnd(void) { return TakeEnd(0); }
	int TakeWriteEnd(void) { return TakeEnd(1); }

private:
	MCUnixPipe(const MCUnixPipe&);
	MCUnixPipe& operator=(const MCUnixPipe&);

	void CloseEnd(int p_end);
	int TakeEnd(int p_end);

	int m_ends[2];
};

////////////////////////////////////////////////////////////////////////////////

#endif
