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

// OXT-Beyond: the numbers of random() and "any", which belong to the
// randomSeed (randomnumbers.h).

#include "gtest/gtest.h"

#include "prefix.h"

#include "randomnumbers.h"

#include <stdint.h>
#include <stdlib.h>

namespace
{

// The number as the 48 bits that it has
uint64_t bits_of(real8 p_number)
{
	return (uint64_t)(p_number * 281474976710656.0);
}

TEST(random_numbers, belong_to_a_seed)
{
	// What the engine gave before it had this class, as LiveCode's does
	static const struct { int4 seed; uint64_t numbers[3]; } kKnown[] =
	{
		{ 0, { 0x2BBB62DC5101ULL, 0xBFF993816378ULL, 0x18ABD0152A23ULL } },
		{ 1, { 0x0AA849495101ULL, 0x74599DEA6378ULL, 0xD5B694CA2A23ULL } },
		{ 123456789, { 0x0D6E92CD5101ULL, 0x0683831E6378ULL, 0x1969E3EE2A23ULL } },
		{ INT32_MAX, { 0xCCCE7C6F5101ULL, 0x8B9989186378ULL, 0xDBA10B602A23ULL } },
		{ -1, { 0x4CCE7C6F5101ULL, 0x0B9989186378ULL, 0x5BA10B602A23ULL } },
		{ INT32_MIN, { 0xABBB62DC5101ULL, 0x3FF993816378ULL, 0x98ABD0152A23ULL } },
	};
	for (const auto& t_known : kKnown)
	{
		MCRandomNumbers t_numbers;
		t_numbers.SetSeed(t_known.seed);
		for (uint64_t t_number : t_known.numbers)
			EXPECT_EQ(bits_of(t_numbers.Next()), t_number) << "seed " << t_known.seed;
	}
}

#if !defined(_WIN32)
// The C library has had the same ones for longer
TEST(random_numbers, are_those_of_drand48)
{
	for (int4 t_seed : { 0, 1, 42, -7, 2026 })
	{
		MCRandomNumbers t_numbers;
		t_numbers.SetSeed(t_seed);
		srand48(t_seed);
		for (int i = 0; i < 1000; i++)
			ASSERT_EQ(t_numbers.Next(), drand48()) << "seed " << t_seed << ", number " << i;
	}
}
#endif

TEST(random_numbers, begin_again_with_the_seed)
{
	MCRandomNumbers t_numbers;
	t_numbers.SetSeed(5);
	real8 t_first = t_numbers.Next();
	real8 t_second = t_numbers.Next();
	EXPECT_NE(t_first, t_second);
	EXPECT_EQ(t_numbers.GetSeed(), 5);

	t_numbers.SetSeed(5);
	EXPECT_EQ(t_numbers.Next(), t_first);
	EXPECT_EQ(t_numbers.Next(), t_second);
}

TEST(random_numbers, of_two_do_not_mix)
{
	MCRandomNumbers t_one, t_other;
	t_one.SetSeed(1);
	t_other.SetSeed(2);
	t_other.Next();
	EXPECT_EQ(bits_of(t_one.Next()), 0x0AA849495101ULL);
	t_other.SetSeed(1);
	EXPECT_EQ(bits_of(t_one.Next()), 0x74599DEA6378ULL);
	EXPECT_EQ(t_one.GetSeed(), 1);
}

TEST(random_numbers, stay_below_the_limit)
{
	MCRandomNumbers t_numbers;
	t_numbers.SetSeed(3);
	int t_count[6] = { 0 };
	for (int i = 0; i < 6000; i++)
	{
		int4 t_number = t_numbers.NextBelow(6);
		ASSERT_GE(t_number, 0);
		ASSERT_LT(t_number, 6);
		t_count[t_number]++;
	}
	// (the numbers of a seed are always the same, so this passes or fails always)
	for (int t_times : t_count)
	{
		EXPECT_GT(t_times, 900);
		EXPECT_LT(t_times, 1100);
	}

	EXPECT_EQ(t_numbers.NextBelow(1), 0);
	EXPECT_EQ(t_numbers.NextBelow(0), 0);
	for (int i = 0; i < 1000; i++)
		ASSERT_GE(t_numbers.NextBelow(INT32_MAX), 0);
}

}
