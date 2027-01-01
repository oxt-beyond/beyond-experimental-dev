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

// So that macOS' select() takes descriptors above 1,023, as Linux' does
#define _DARWIN_UNLIMITED_SELECT

#include "prefix.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/select.h>
#include <unistd.h>

#include "socket_events.h"
#include "sysunxsocketwatch.h"
#include "unixthread.h"

#if defined(TARGET_SUBPLATFORM_ANDROID)
#include "mblandroidjava.h"
#endif

////////////////////////////////////////////////////////////////////////////////

namespace
{

// Descriptors for select(), however large. A fd_set holds those below 1,024,
// and FD_SET writes beyond its end for any other; so there are as many of them
// as it takes, one after the other, which is what select() reads.
class DescriptorSet
{
public:
	// Takes all out, and makes room for those below p_limit
	bool Clear(int p_limit)
	{
		uindex_t t_count = (p_limit + FD_SETSIZE - 1) / FD_SETSIZE;
		if (t_count > m_sets.Size() && !m_sets.Resize(t_count))
			return false;
		for (uindex_t i = 0; i < m_sets.Size(); i++)
			FD_ZERO(&m_sets[i]);
		return true;
	}

	void Add(int p_descriptor)
	{
		// (Clear made room for it)
		OXTAssert(m_sets.Ptr() != nil);
		FD_SET(p_descriptor % FD_SETSIZE, &m_sets[p_descriptor / FD_SETSIZE]);
	}

	bool Has(int p_descriptor)
	{
		return FD_ISSET(p_descriptor % FD_SETSIZE, &m_sets[p_descriptor / FD_SETSIZE]);
	}

	fd_set *Get(void) { return m_sets.Ptr(); }

private:
	OXTAutoArray<fd_set> m_sets;
};

bool IsClosed(int p_descriptor)
{
	return fcntl(p_descriptor, F_GETFD) == -1 && errno == EBADF;
}

} // namespace

////////////////////////////////////////////////////////////////////////////////

OXTSocketWatcher::OXTSocketWatcher(bool (*p_tell)(void))
	: m_tell(p_tell), m_running(false), m_sockets_changed(false), m_holding(false), m_woken(false), m_stopping(false)
{
	pthread_mutex_init(&m_lock, nullptr);
}

bool OXTSocketWatcher::Start(void)
{
	if (!m_wake.Open() || !OXTUnixSetNonBlocking(m_wake.GetReadEnd()) || !OXTUnixSetNonBlocking(m_wake.GetWriteEnd()))
		return false;

	m_running = OXTUnixStartThread(Run, this, m_thread);
	return m_running;
}

void OXTSocketWatcher::Stop(void)
{
	if (!m_running)
		return;

	pthread_mutex_lock(&m_lock);
	m_stopping = true;
	Wake();
	pthread_mutex_unlock(&m_lock);
	pthread_join(m_thread, nullptr);

	m_running = false;
	m_sockets.Delete();
	m_found.Delete();
	m_sockets_changed = m_holding = m_woken = m_stopping = false;
}

// With the lock
void OXTSocketWatcher::Wake(void)
{
	if (m_woken)
		return;
	m_woken = write(m_wake.GetWriteEnd(), "", 1) == 1;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSocketWatcher::Watch(const OXTWatchedSocket *p_sockets, uindex_t p_count)
{
	if (!m_running && !Start())
		return false;

	pthread_mutex_lock(&m_lock);

	bool t_same = p_count == m_sockets.Size();
	for (uindex_t i = 0; t_same && i < p_count; i++)
		t_same = p_sockets[i].number == m_sockets[i].number
			&& p_sockets[i].descriptor == m_sockets[i].descriptor
			&& p_sockets[i].events == m_sockets[i].events;

	bool t_success = true;
	if (!t_same)
	{
		t_success = m_sockets.Resize(p_count);
		if (t_success)
		{
			for (uindex_t i = 0; i < p_count; i++)
				m_sockets[i] = p_sockets[i];
			m_sockets_changed = true;
			Wake();
		}
	}

	pthread_mutex_unlock(&m_lock);
	return t_success;
}

void OXTSocketWatcher::TakeFound(OXTAutoArray<OXTWatchedSocket>& r_found)
{
	pthread_mutex_lock(&m_lock);
	m_found.Take(r_found.PtrRef(), r_found.SizeRef());
	pthread_mutex_unlock(&m_lock);
}

void OXTSocketWatcher::LookAgain(void)
{
	pthread_mutex_lock(&m_lock);
	if (m_holding)
	{
		m_holding = false;
		Wake();
	}
	pthread_mutex_unlock(&m_lock);
}

////////////////////////////////////////////////////////////////////////////////

void *OXTSocketWatcher::Run(void *p_watcher)
{
#if defined(TARGET_SUBPLATFORM_ANDROID)
	OXTJavaAttachCurrentThread();
#endif

	static_cast<OXTSocketWatcher *>(p_watcher)->Run();

#if defined(TARGET_SUBPLATFORM_ANDROID)
	OXTJavaDetachCurrentThread();
#endif
	return nullptr;
}

void OXTSocketWatcher::Run(void)
{
	// The thread's own copy of what it watches. One that turns out to be closed
	// is watched for nothing any more: the main thread is about to say so.
	OXTAutoArray<OXTWatchedSocket> t_sockets;
	DescriptorSet t_read, t_write, t_exception;
	int t_wake = m_wake.GetReadEnd();

	pthread_mutex_lock(&m_lock);
	while (!m_stopping)
	{
		bool t_looking = !m_holding;
		if (t_looking && m_sockets_changed && t_sockets.Resize(m_sockets.Size()))
		{
			for (uindex_t i = 0; i < t_sockets.Size(); i++)
				t_sockets[i] = m_sockets[i];
			m_sockets_changed = false;
		}
		pthread_mutex_unlock(&m_lock);

		uindex_t t_count = t_looking ? t_sockets.Size() : 0;
		int t_limit = t_wake + 1;
		for (uindex_t i = 0; i < t_count; i++)
			if (t_sockets[i].events != 0 && t_sockets[i].descriptor >= t_limit)
				t_limit = t_sockets[i].descriptor + 1;

		int t_ready = -1;
		if (t_read.Clear(t_limit) && t_write.Clear(t_limit) && t_exception.Clear(t_limit))
		{
			t_read.Add(t_wake);
			for (uindex_t i = 0; i < t_count; i++)
			{
				if (t_sockets[i].events & kOXTSocketEventRead)
					t_read.Add(t_sockets[i].descriptor);
				if (t_sockets[i].events & kOXTSocketEventWrite)
					t_write.Add(t_sockets[i].descriptor);
				if (t_sockets[i].events & kOXTSocketEventException)
					t_exception.Add(t_sockets[i].descriptor);
			}
			t_ready = select(t_limit, t_read.Get(), t_write.Get(), t_exception.Get(), nullptr);
		}
		bool t_failed = t_ready < 0 && errno != EINTR;

		// A closed descriptor makes select() fail, or it is found with whatever was
		// asked for (Linux since 5.17)
		OXTAutoArray<OXTWatchedSocket> t_found;
		for (uindex_t i = 0; i < t_count && (t_ready > 0 || t_failed); i++)
		{
			OXTWatchedSocket t_socket = t_sockets[i];
			if (t_socket.events == 0)
				continue;

			uint32_t t_events = 0;
			if (t_ready > 0)
			{
				if (t_read.Has(t_socket.descriptor))
					t_events |= kOXTSocketEventRead;
				if (t_write.Has(t_socket.descriptor))
					t_events |= kOXTSocketEventWrite;
				if (t_exception.Has(t_socket.descriptor))
					t_events |= kOXTSocketEventException;
				if (t_events == 0)
					continue;
			}

			if (IsClosed(t_socket.descriptor))
			{
				t_sockets[i].events = 0;
				t_failed = false;
			}
			else if (t_events != 0)
			{
				t_socket.events = t_events;
				// (without memory for it, it is found again)
				if (!t_found.Push(t_socket))
				{
					t_failed = true;
					break;
				}
			}
		}
		// (whatever else it is, it need not take a processor)
		if (t_failed)
			usleep(10000);

		pthread_mutex_lock(&m_lock);
		if (t_ready > 0 && t_read.Has(t_wake))
		{
			char t_byte;
			if (read(t_wake, &t_byte, 1) == 1)
				m_woken = false;
		}
		if (t_found.Size() > 0 && !m_stopping)
		{
			m_found.Delete();
			t_found.Take(m_found.PtrRef(), m_found.SizeRef());
			m_holding = true;
			pthread_mutex_unlock(&m_lock);
			bool t_told = m_tell();
			if (!t_told)
				usleep(10000);
			pthread_mutex_lock(&m_lock);
			// (nobody is going to deal with it: it is found again)
			if (!t_told)
				m_holding = false;
		}
	}
	pthread_mutex_unlock(&m_lock);
}

////////////////////////////////////////////////////////////////////////////////
