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

#ifndef __MC_RANDOM_NUMBERS__
#define __MC_RANDOM_NUMBERS__

////////////////////////////////////////////////////////////////////////////////

// The numbers of random() and of "any" (any item, any card), and the randomSeed.
//
// A seed gives the same numbers on every platform and in every version: scripts
// set the randomSeed for just that. They are those of the C library's drand48().
//
// Whoever has seen a few of them can tell the next ones, so they are no good for
// a password or a key. randomBytes() and encryption ask the system for theirs
// (MCSRandomData).
class MCRandomNumbers
{
public:
	constexpr MCRandomNumbers(void)
		: m_seed(0), m_last(FirstOf(0))
	{
	}

	// Begins the numbers of a seed
	void SetSeed(int4 p_seed);

	// The seed that they began with
	int4 GetSeed(void) const { return m_seed; }

	// The next one: from 0 to just below 1
	real8 Next(void);

	// The next one as a whole number: from 0 to just below p_limit
	int4 NextBelow(int4 p_limit);

private:
	static constexpr uint64_t FirstOf(int4 p_seed)
	{
		return (uint64_t(uint32_t(p_seed)) << 16) | 0x330E;
	}

	int4 m_seed;
	uint64_t m_last;
};

// The engine's
extern MCRandomNumbers MCrandomnumbers;

////////////////////////////////////////////////////////////////////////////////

#endif
