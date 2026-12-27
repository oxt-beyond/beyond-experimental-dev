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

// The numbers that the tests make things up with

#ifndef __TEST_RANDOM_NUMBERS_H__
#define __TEST_RANDOM_NUMBERS_H__

#include "foundation.h"

#include <cstdlib>

// The same numbers on every platform
class Numbers
{
public:
	explicit Numbers(uint64_t p_seed) : m_state(p_seed * 0x9E3779B97F4A7C15ull + 1) {}
	
	// 0 to p_limit - 1
	uindex_t below(uindex_t p_limit)
	{
		m_state ^= m_state << 13;
		m_state ^= m_state >> 7;
		m_state ^= m_state << 17;
		return p_limit == 0 ? 0 : uint32_t(m_state >> 32) % p_limit;
	}
	
private:
	uint64_t m_state;
};

// The tests that make things up take the cases 1 to p_count, or the ones that
// the environment variable names, as "FIRST,COUNT"
inline void WhichCases(const char *p_variable, uint64_t p_count, uint64_t& r_first, uint64_t& r_end)
{
	r_first = 1;
	const char *t_given;
	t_given = getenv(p_variable);
	if (t_given != nullptr)
	{
		char *t_rest;
		r_first = strtoull(t_given, &t_rest, 10);
		if (*t_rest == ',')
			p_count = strtoull(t_rest + 1, nullptr, 10);
	}
	r_end = r_first + p_count;
}

#endif
