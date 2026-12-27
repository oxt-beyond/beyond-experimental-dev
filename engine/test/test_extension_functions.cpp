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


/* Functions of the modules that LiveCode Builder's own syntax calls (libscript), with the numbers
 * that are at the ends: the script tests of extensions are in tests/lcs/core/engine-lcb. */

#include "gtest/gtest.h"

#include "prefix.h"

#include "foundation-auto.h"

#include <limits>
#include <vector>

extern "C" void MCArithmeticExecMultiplyIntegerByInteger(integer_t& x_target, integer_t p_number);
extern "C" void MCArithmeticExecDivideIntegerByInteger(integer_t& x_target, integer_t p_number);
extern "C" void MCListFetchElementRangeOf(index_t p_start, index_t p_finish, MCProperListRef p_target, MCProperListRef& r_output);
extern "C" void MCListStoreElementRangeOf(MCValueRef p_value, index_t p_start, index_t p_finish, MCProperListRef& x_target);
extern "C" void MCListSpliceIntoElementRangeOf(MCProperListRef p_list, index_t p_start, index_t p_finish, MCProperListRef& x_target);
extern "C" void MCListExecDeleteElementRangeOf(index_t p_start, index_t p_finish, MCProperListRef& x_target);

static const integer_t kLeast = std::numeric_limits<integer_t>::min();
static const integer_t kMost = std::numeric_limits<integer_t>::max();

class extension_functions : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
	}

	void TearDown() override
	{
		MCFinalize();
	}

	// Whether the last function has thrown an error, which is forgotten
	static bool failed(void)
	{
		if (!MCErrorIsPending())
			return false;
		MCErrorReset();
		return true;
	}
};

////////////////////////////////////////////////////////////////////////////////

// What doesn't fit leaves the number as it is.
TEST_F(extension_functions, multiply_integers)
{
	static const integer_t kNumbers[] = { kLeast, kLeast + 1, -65536, -46341, -5, -2, -1, 0, 1, 2, 5, 46341, 65536, kMost - 1, kMost };
	for (integer_t t_left : kNumbers)
	{
		for (integer_t t_right : kNumbers)
		{
			int64_t t_product = int64_t(t_left) * t_right;
			bool t_fits = t_product >= kLeast && t_product <= kMost;
			integer_t t_number = t_left;
			MCArithmeticExecMultiplyIntegerByInteger(t_number, t_right);
			EXPECT_EQ(t_fits ? t_product : t_left, t_number) << t_left << " times " << t_right;
			EXPECT_FALSE(failed());
		}
	}
}

TEST_F(extension_functions, divide_integers)
{
	static const integer_t kNumbers[] = { kLeast, kLeast + 1, -7, -2, -1, 0, 1, 2, 7, kMost - 1, kMost };
	for (integer_t t_left : kNumbers)
	{
		for (integer_t t_right : kNumbers)
		{
			integer_t t_number = t_left;
			MCArithmeticExecDivideIntegerByInteger(t_number, t_right);
			EXPECT_EQ(t_right == 0, failed()) << t_left << " divided by " << t_right;
			bool t_fits = t_right != 0 && !(t_left == kLeast && t_right == -1);
			EXPECT_EQ(t_fits ? t_left / t_right : t_left, t_number) << t_left << " divided by " << t_right;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

typedef std::vector<integer_t> Elements;

static MCProperListRef make_list(const Elements& p_elements)
{
	MCAutoProperListRef t_list;
	/* UNCHECKED */ MCProperListCreateMutable(&t_list);
	for (integer_t t_element : p_elements)
	{
		MCAutoNumberRef t_number;
		/* UNCHECKED */ MCNumberCreateWithInteger(t_element, &t_number);
		/* UNCHECKED */ MCProperListPushElementOntoBack(*t_list, *t_number);
	}
	MCProperListRef t_result;
	/* UNCHECKED */ MCProperListCopy(*t_list, t_result);
	return t_result;
}

static Elements elements_of(MCProperListRef p_list)
{
	Elements t_elements;
	for (uindex_t i = 0; i < MCProperListGetLength(p_list); i++)
		t_elements.push_back(MCNumberFetchAsInteger((MCNumberRef)MCProperListFetchElementAtIndex(p_list, i)));
	return t_elements;
}

// Elements from one to another, counted from the start or, below zero, from the end: from
// <first>, which counts from 0, up to but not with <end>. If the second one is before the first,
// there are none.
struct Range
{
	Range(size_t p_count, integer_t p_start, integer_t p_finish)
	{
		int64_t t_count = int64_t(p_count);
		first = p_start < 0 ? t_count + p_start : int64_t(p_start) - 1;
		end = p_finish < 0 ? t_count + p_finish + 1 : p_finish;
		valid = first >= 0 && end != first && end <= t_count;
		if (end < first)
			end = first;
	}

	int64_t first;
	int64_t end;
	bool valid;
};

TEST_F(extension_functions, ranges_of_a_list)
{
	std::vector<integer_t> t_places = { kLeast, kLeast + 1, kMost - 1, kMost };
	for (integer_t i = -7; i <= 7; i++)
		t_places.push_back(i);

	for (integer_t t_count = 0; t_count <= 4; t_count++)
	{
		Elements t_elements;
		for (integer_t i = 1; i <= t_count; i++)
			t_elements.push_back(i);

		for (integer_t t_start : t_places)
		{
			for (integer_t t_finish : t_places)
			{
				SCOPED_TRACE(::testing::Message() << "element " << t_start << " to " << t_finish << " of " << t_count);
				Range t_range(t_elements.size(), t_start, t_finish);

				MCAutoProperListRef t_list;
				t_list.Give(make_list(t_elements));
				MCAutoProperListRef t_part;
				MCListFetchElementRangeOf(t_start, t_finish, *t_list, &t_part);
				EXPECT_EQ(!t_range.valid, failed());
				if (t_range.valid)
				{
					Elements t_wanted;
					for (int64_t i = t_range.first; i < t_range.end; i++)
						t_wanted.push_back(t_elements[size_t(i)]);
					EXPECT_EQ(t_wanted, elements_of(*t_part));
				}

				// What is put where there are none goes before the first, which may come right after
				// the last of the list
				bool t_can_put = t_range.valid && t_range.first <= t_count;
				Elements t_deleted = t_elements;
				size_t t_first = size_t(t_can_put ? t_range.first : 0);
				if (t_can_put)
					t_deleted.erase(t_deleted.begin() + t_first, t_deleted.begin() + size_t(t_range.end));

				MCProperListRef t_target = make_list(t_elements);
				MCListExecDeleteElementRangeOf(t_start, t_finish, t_target);
				EXPECT_EQ(!t_can_put, failed());
				EXPECT_EQ(t_deleted, elements_of(t_target));
				MCValueRelease(t_target);

				Elements t_stored = t_deleted;
				if (t_can_put)
					t_stored.insert(t_stored.begin() + t_first, 99);
				MCAutoNumberRef t_number;
				ASSERT_TRUE(MCNumberCreateWithInteger(99, &t_number));
				t_target = make_list(t_elements);
				MCListStoreElementRangeOf(*t_number, t_start, t_finish, t_target);
				EXPECT_EQ(!t_can_put, failed());
				EXPECT_EQ(t_stored, elements_of(t_target));
				MCValueRelease(t_target);

				Elements t_spliced = t_deleted;
				if (t_can_put)
					t_spliced.insert(t_spliced.begin() + t_first, { 98, 99 });
				MCAutoProperListRef t_two;
				t_two.Give(make_list({ 98, 99 }));
				t_target = make_list(t_elements);
				MCListSpliceIntoElementRangeOf(*t_two, t_start, t_finish, t_target);
				EXPECT_EQ(!t_can_put, failed());
				EXPECT_EQ(t_spliced, elements_of(t_target));
				MCValueRelease(t_target);
			}
		}
	}
}
