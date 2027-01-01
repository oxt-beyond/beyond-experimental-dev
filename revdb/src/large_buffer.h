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
   Seth Morrow (2026-2027); its Git history and CHANGELOG.md say what
   changed. */

#ifndef __LARGE_BUFFER__
#define __LARGE_BUFFER__

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// A text that grows, of which nobody knows the length before. Without memory nothing more is added,
// and there is none in the end: only that has to be looked at.
class large_buffer_t
{
public:
	large_buffer_t(void)
		: m_data(NULL),
		  m_length(0),
		  m_capacity(0),
		  m_failed(false)
	{
	}

	~large_buffer_t(void)
	{
		free(m_data);
	}

	large_buffer_t(const large_buffer_t&) = delete;
	large_buffer_t& operator = (const large_buffer_t&) = delete;

	void append(char p_char)
	{
		append(&p_char, 1);
	}

	void append(const void *p_data, size_t p_length)
	{
		// (with no data there may be no buffer, and no pointer to the data)
		if (p_length == 0)
			return;

		if (m_failed || (p_length > m_capacity - m_length && !extend(p_length)))
			return;

		memcpy(m_data + m_length, p_data, p_length);
		m_length += p_length;
	}

	// What was to be added could not be made, for want of memory
	void fail(void)
	{
		m_failed = true;
	}

	bool failed(void) const
	{
		return m_failed;
	}

	const char *ptr(void) const
	{
		return m_data;
	}

	size_t length(void) const
	{
		return m_length;
	}

	void clear(void)
	{
		free(m_data);
		m_data = NULL;
		m_length = 0;
		m_capacity = 0;
		m_failed = false;
	}

	// Gives the text to the caller, who frees it. If there was no memory for
	// all of it, or nothing was appended, there is none.
	char *grab(void)
	{
		char *t_data = NULL;
		if (!m_failed && m_data != NULL)
		{
			// The buffer stays where it is if it can't be made smaller
			t_data = (char *)realloc(m_data, m_length);
			if (t_data == NULL)
				t_data = m_data;
			m_data = NULL;
		}

		clear();
		return t_data;
	}

private:
	char *m_data;
	size_t m_length;
	size_t m_capacity;
	bool m_failed;

	bool extend(size_t p_amount)
	{
		size_t t_needed, t_capacity;
		t_needed = m_length + p_amount;
		if (t_needed < 4096)
			t_capacity = (t_needed + 4095) & ~(size_t)4095;
		else if (t_needed < 65536)
			t_capacity = (t_needed + 65535) & ~(size_t)65535;
		else
			t_capacity = (t_needed + 1024 * 1024 - 1) & ~(size_t)(1024 * 1024 - 1);

		char *t_new_data;
		t_new_data = (char *)realloc(m_data, t_capacity);
		if (t_new_data == NULL)
		{
			t_capacity = t_needed;
			t_new_data = (char *)realloc(m_data, t_capacity);
			if (t_new_data == NULL)
			{
				m_failed = true;
				return false;
			}
		}

		m_data = t_new_data;
		m_capacity = t_capacity;
		return true;
	}
};

#endif
