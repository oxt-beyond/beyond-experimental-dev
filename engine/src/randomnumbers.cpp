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

#include "prefix.h"

#include "randomnumbers.h"

////////////////////////////////////////////////////////////////////////////////

MCRandomNumbers MCrandomnumbers;

// Each number has 48 bits, and is worked out from the one before it
static const uint64_t kFactor = 0x5DEECE66DULL;
static const uint64_t kAddend = 0xB;
static const uint64_t kMask = (1ULL << 48) - 1;

void MCRandomNumbers::SetSeed(int4 p_seed)
{
	m_seed = p_seed;
	m_last = FirstOf(p_seed);
}

real8 MCRandomNumbers::Next(void)
{
	m_last = (m_last * kFactor + kAddend) & kMask;
	return (real8)m_last / (real8)(kMask + 1);
}

int4 MCRandomNumbers::NextBelow(int4 p_limit)
{
	return (int4)(Next() * (real8)p_limit);
}

////////////////////////////////////////////////////////////////////////////////
