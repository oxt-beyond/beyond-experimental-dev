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


// Of values that are equal, one is kept in a table, which MCValueInter gives for
// each of them. A value goes out of the table when nothing holds it any more.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include <algorithm>
#include <chrono>
#include <deque>

static MCValueRef MakeUnique(int p_number)
{
    MCAutoStringRef t_text;
    MCValueRef t_unique;
    if (!MCStringFormat(&t_text, "unique %d", p_number) ||
        !MCValueInter(*t_text, t_unique))
        return nullptr;
    return t_unique;
}

TEST(unique_values, equal_ones_are_one)
{
    MCAutoValueRef t_one, t_again, t_other;
    t_one.Give(MakeUnique(1));
    t_again.Give(MakeUnique(1));
    t_other.Give(MakeUnique(2));
    ASSERT_TRUE(*t_one != nullptr);
    EXPECT_EQ(*t_one, *t_again);
    EXPECT_NE(*t_one, *t_other);
    EXPECT_EQ(2u, MCValueGetRetainCount(*t_one));

    // Of all kinds: the numbers 5 and 5.0 are equal, too
    MCAutoNumberRef t_integer, t_real;
    MCAutoValueRef t_unique_integer, t_unique_real;
    ASSERT_TRUE(MCNumberCreateWithInteger(5, &t_integer));
    ASSERT_TRUE(MCNumberCreateWithReal(5.0, &t_real));
    ASSERT_TRUE(MCValueInter(*t_integer, &t_unique_integer));
    ASSERT_TRUE(MCValueInter(*t_real, &t_unique_real));
    EXPECT_EQ(*t_unique_integer, *t_unique_real);

    // One that can be changed isn't the unique one, but its copy is
    MCAutoStringRef t_mutable;
    ASSERT_TRUE(MCStringMutableCopy((MCStringRef)*t_one, &t_mutable));
    MCAutoValueRef t_of_mutable;
    ASSERT_TRUE(MCValueInter(*t_mutable, &t_of_mutable));
    EXPECT_EQ(*t_one, *t_of_mutable);
    ASSERT_TRUE(MCStringAppend(*t_mutable, MCSTR("!")));
    EXPECT_TRUE(MCStringIsEqualToCString((MCStringRef)*t_one, "unique 1", kMCStringOptionCompareExact));
}

TEST(unique_values, stay_fast_when_many_come_and_go)
{
    // There are 10,000 at any time. The time for 1,000 new ones: at first, and
    // when 60,000 have come and gone. Before, each new one was compared with
    // all the others then.
    // (The shortest of a few times, as other programs run too.)
    std::deque<MCValueRef> t_values;
    int t_next = 0;
    auto t_step = [&](int p_count)
    {
        auto t_start = std::chrono::steady_clock::now();
        for (int i = 0; i < p_count; i++)
        {
            t_values.push_back(MakeUnique(t_next++));
            MCValueRelease(t_values.front());
            t_values.pop_front();
        }
        return std::chrono::steady_clock::now() - t_start;
    };
    while (t_next < 10000)
        t_values.push_back(MakeUnique(t_next++));

    auto t_new = t_step(500);
    t_new = std::min(t_new, t_step(500));
    t_step(60000);
    auto t_used = t_step(500);
    for (int i = 0; i < 4; i++)
        t_used = std::min(t_used, t_step(500));
    EXPECT_LT(t_used, t_new * 20);

    int t_wrong = 0;
    for (size_t i = 0; i < t_values.size(); i++)
    {
        MCAutoValueRef t_again;
        t_again.Give(MakeUnique(t_next - int(t_values.size()) + int(i)));
        t_wrong += *t_again != t_values[i];
        MCValueRelease(t_values[i]);
    }
    EXPECT_EQ(0, t_wrong);
}
