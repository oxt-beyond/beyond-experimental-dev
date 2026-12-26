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

#include "sysunxpipe.h"

#include <fcntl.h>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

bool MCUnixSetCloseOnExec(int p_fd)
{
	int t_flags = fcntl(p_fd, F_GETFD);
	return t_flags != -1 && fcntl(p_fd, F_SETFD, t_flags | FD_CLOEXEC) != -1;
}

bool MCUnixSetNonBlocking(int p_fd)
{
	int t_flags = fcntl(p_fd, F_GETFL);
	return t_flags != -1 && fcntl(p_fd, F_SETFL, t_flags | O_NONBLOCK) != -1;
}

MCUnixPipe::MCUnixPipe(void)
{
	m_ends[0] = m_ends[1] = -1;
}

MCUnixPipe::~MCUnixPipe(void)
{
	CloseReadEnd();
	CloseWriteEnd();
}

bool MCUnixPipe::Open(void)
{
	CloseReadEnd();
	CloseWriteEnd();

	if (pipe(m_ends) != 0)
	{
		m_ends[0] = m_ends[1] = -1;
		return false;
	}

	for (int i = 0; i < 2; i++)
	{
		// An engine that was started without an input or an output can get 0,
		// 1 or 2 here, which the program needs for its own
		if (m_ends[i] < 3)
		{
			int t_moved = fcntl(m_ends[i], F_DUPFD, 3);
			if (t_moved == -1)
				return false;
			close(m_ends[i]);
			m_ends[i] = t_moved;
		}
		if (!MCUnixSetCloseOnExec(m_ends[i]))
			return false;
	}
	return true;
}

void MCUnixPipe::CloseEnd(int p_end)
{
	if (m_ends[p_end] != -1)
		close(m_ends[p_end]);
	m_ends[p_end] = -1;
}

int MCUnixPipe::TakeEnd(int p_end)
{
	int t_end = m_ends[p_end];
	m_ends[p_end] = -1;
	return t_end;
}

////////////////////////////////////////////////////////////////////////////////
