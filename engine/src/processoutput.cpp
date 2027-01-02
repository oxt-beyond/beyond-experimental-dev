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

#include "processoutput.h"

#include <stdint.h>
#include <stdlib.h>

////////////////////////////////////////////////////////////////////////////////

OXTProcessOutput::OXTProcessOutput(void)
	: m_bytes(nullptr), m_length(0), m_capacity(0)
{
}

OXTProcessOutput::~OXTProcessOutput(void)
{
	free(m_bytes);
}

char *OXTProcessOutput::MakeRoom(size_t p_count)
{
	// The engine counts bytes in 32 bits
	if (p_count > UINT32_MAX - m_length)
		return nullptr;

	if (m_capacity - m_length < p_count)
	{
		// Twice as much as there was, so that a long output is not copied each
		// time that some more of it comes
		size_t t_capacity = m_capacity * 2;
		if (t_capacity < m_length + p_count)
			t_capacity = m_length + p_count;
		char *t_bytes = (char *)realloc(m_bytes, t_capacity);
		if (t_bytes == nullptr)
			return nullptr;

		m_bytes = t_bytes;
		m_capacity = t_capacity;
	}
	return m_bytes + m_length;
}

char *OXTProcessOutput::Take(size_t& r_length)
{
	char *t_bytes = (char *)realloc(m_bytes, m_length > 0 ? m_length : 1);
	// (The block as it was does as well when it can't be made smaller)
	if (t_bytes == nullptr)
		t_bytes = m_bytes;
	if (t_bytes == nullptr)
		return nullptr;

	r_length = m_length;
	m_bytes = nullptr;
	m_length = m_capacity = 0;
	return t_bytes;
}

////////////////////////////////////////////////////////////////////////////////
