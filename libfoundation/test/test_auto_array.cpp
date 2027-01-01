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

// The lists that the engine fills bit by bit (OXTAutoArray and
// OXTAutoValueRefArrayBase, both with OXTMemoryExtendArray): they get room for
// more elements than were asked for, and nobody can tell. The last test is of the owner of
// a single value (OXTAutoValueRef and its like).

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

// How often a list of p_count elements is moved while it is filled one by one.
static uindex_t CountOfMoves(uindex_t p_count)
{
    int *t_array = nil;
    uindex_t t_count = 0, t_room = 0, t_moves = 0;
    for (uindex_t i = 0; i < p_count; i++)
    {
        uindex_t t_old_room = t_room;
        EXPECT_TRUE(OXTMemoryExtendArray(i + 1, t_array, t_count, t_room));
        EXPECT_EQ(t_count, i + 1);
        EXPECT_GE(t_room, t_count);
        if (t_room != t_old_room)
            t_moves += 1;
        t_array[i] = int(i);
    }
    for (uindex_t i = 0; i < p_count; i++)
        EXPECT_EQ(t_array[i], int(i));
    OXTMemoryDeleteArray(t_array);
    return t_moves;
}

TEST(auto_array, extend_moves_seldom)
{
    EXPECT_EQ(CountOfMoves(4), 4u);
    // Half as many again each time, so 100,000 times as many elements take
    // some thirty moves more.
    EXPECT_LT(CountOfMoves(1000), 20u);
    EXPECT_LT(CountOfMoves(1000000), 40u);
}

TEST(auto_array, extend_takes_what_is_asked_for_at_once)
{
    int *t_array = nil;
    uindex_t t_count = 0, t_room = 0;

    // The first time, and when it is a lot, there is no room to spare.
    ASSERT_TRUE(OXTMemoryExtendArray(100, t_array, t_count, t_room));
    EXPECT_EQ(t_count, 100u);
    EXPECT_EQ(t_room, 100u);
    ASSERT_TRUE(OXTMemoryExtendArray(1000, t_array, t_count, t_room));
    EXPECT_EQ(t_count, 1000u);
    EXPECT_EQ(t_room, 1000u);
    ASSERT_TRUE(OXTMemoryExtendArray(1001, t_array, t_count, t_room));
    EXPECT_EQ(t_count, 1001u);
    EXPECT_EQ(t_room, 1500u);

    // As many as there are already, and no elements at all
    ASSERT_TRUE(OXTMemoryExtendArray(1001, t_array, t_count, t_room));
    EXPECT_EQ(t_count, 1001u);
    OXTMemoryDeleteArray(t_array);

    t_array = nil;
    t_count = t_room = 0;
    ASSERT_TRUE(OXTMemoryExtendArray(0, t_array, t_count, t_room));
    EXPECT_TRUE(t_array != nil);
    EXPECT_EQ(t_count, 0u);
    OXTMemoryDeleteArray(t_array);
}

TEST(auto_array, new_elements_are_zero)
{
    OXTAutoArray<int> t_array;
    uindex_t t_size = 0;
    for (uindex_t t_step = 1; t_size < 5000; t_step = t_step % 7 + 1)
    {
        ASSERT_TRUE(t_array.Extend(t_size + t_step));
        ASSERT_EQ(t_array.Size(), t_size + t_step);
        for (uindex_t i = t_size; i < t_size + t_step; i++)
        {
            ASSERT_EQ(t_array[i], 0);
            t_array[i] = int(i) + 1;
        }
        t_size += t_step;
    }
    for (uindex_t i = 0; i < t_size; i++)
        ASSERT_EQ(t_array[i], int(i) + 1);

    // Those that were taken away don't come back
    t_array.Shrink(10);
    ASSERT_EQ(t_array.Size(), 10u);
    ASSERT_TRUE(t_array.Extend(12));
    EXPECT_EQ(t_array[9], 10);
    EXPECT_EQ(t_array[10], 0);
    EXPECT_EQ(t_array[11], 0);

    ASSERT_TRUE(t_array.Resize(5));
    ASSERT_TRUE(t_array.Resize(8));
    EXPECT_EQ(t_array[4], 5);
    EXPECT_EQ(t_array[5], 0);
    EXPECT_EQ(t_array[7], 0);
}

TEST(auto_array, push_and_pop)
{
    OXTAutoArray<int> t_array;
    int t_value = -1;
    EXPECT_FALSE(t_array.Pop(t_value));
    EXPECT_EQ(t_value, -1);

    for (int i = 0; i < 1000; i++)
        ASSERT_TRUE(t_array.Push(i));
    ASSERT_EQ(t_array.Size(), 1000u);
    for (int i = 999; i >= 500; i--)
    {
        ASSERT_TRUE(t_array.Pop(t_value));
        ASSERT_EQ(t_value, i);
    }
    ASSERT_EQ(t_array.Size(), 500u);
    for (int i = 500; i < 2000; i++)
        ASSERT_TRUE(t_array.Push(i));
    ASSERT_EQ(t_array.Size(), 2000u);
    for (uindex_t i = 0; i < 2000; i++)
        ASSERT_EQ(t_array[i], int(i));

    // One that was taken off leaves nothing in its place
    for (int i = 0; i < 1000; i++)
        ASSERT_TRUE(t_array.Pop(t_value));
    ASSERT_TRUE(t_array.Extend(1500));
    EXPECT_EQ(t_array[999], 999);
    for (uindex_t i = 1000; i < 1500; i++)
        ASSERT_EQ(t_array[i], 0);
}

TEST(auto_array, take_and_fill_again)
{
    OXTAutoArray<int> t_array;
    for (int i = 0; i < 100; i++)
        ASSERT_TRUE(t_array.Push(i));

    int *t_taken;
    uindex_t t_count;
    t_array.Take(t_taken, t_count);
    EXPECT_EQ(t_count, 100u);
    EXPECT_EQ(t_taken[99], 99);
    OXTMemoryDeleteArray(t_taken);

    EXPECT_TRUE(t_array.Ptr() == nil);
    EXPECT_EQ(t_array.Size(), 0u);
    ASSERT_TRUE(t_array.Push(7));
    EXPECT_EQ(t_array.Size(), 1u);
    EXPECT_EQ(t_array[0], 7);

    t_array.Delete();
    EXPECT_EQ(t_array.Size(), 0u);
    ASSERT_TRUE(t_array.New(3));
    EXPECT_EQ(t_array[2], 0);
    ASSERT_TRUE(t_array.Push(8));
    EXPECT_EQ(t_array.Size(), 4u);
    EXPECT_EQ(t_array[2], 0);
    EXPECT_EQ(t_array[3], 8);

    // One that is filled from outside
    t_array.Delete();
    ASSERT_TRUE(OXTMemoryNewArray(2, t_array.PtrRef(), t_array.SizeRef()));
    ASSERT_TRUE(t_array.Push(9));
    EXPECT_EQ(t_array.Size(), 3u);
    EXPECT_EQ(t_array[1], 0);
    EXPECT_EQ(t_array[2], 9);
}

TEST(auto_array, values_are_kept_and_released)
{
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringFormat(&t_string, "a text of %d numbers", 5));
    uindex_t t_before = OXTValueGetRetainCount(*t_string);

    {
        OXTAutoStringRefArray t_array;
        for (uindex_t i = 0; i < 1000; i++)
            ASSERT_TRUE(t_array.Push(*t_string));
        EXPECT_EQ(t_array.Count(), 1000u);
        EXPECT_EQ(OXTValueGetRetainCount(*t_string), t_before + 1000);

        OXTAutoStringRefArray t_other;
        for (uindex_t i = 0; i < 10; i++)
            ASSERT_TRUE(t_other.Append(t_array));
        EXPECT_EQ(t_other.Count(), 10000u);
        EXPECT_EQ(OXTValueGetRetainCount(*t_string), t_before + 11000);
        EXPECT_EQ(t_other[9999], *t_string);

        // Emptied, it can be filled again.
        t_array.Reset();
        EXPECT_EQ(t_array.Count(), 0u);
        EXPECT_EQ(OXTValueGetRetainCount(*t_string), t_before + 10000);
        ASSERT_TRUE(t_array.Push(*t_string));
        EXPECT_EQ(t_array.Count(), 1u);
        t_array.Reset();
        t_array.Reset();
        EXPECT_EQ(OXTValueGetRetainCount(*t_string), t_before + 10000);

        // What was not filled is released as nothing.
        ASSERT_TRUE(t_array.Extend(3));
        t_array[1] = OXTValueRetain(*t_string);
        EXPECT_TRUE(t_array[0] == nil && t_array[2] == nil);
    }
    EXPECT_EQ(OXTValueGetRetainCount(*t_string), t_before);
}

TEST(auto_array, values_taken_as_list)
{
    OXTAutoValueRefArray t_array;
    for (int i = 1; i <= 100; i++)
    {
        OXTAutoNumberRef t_number;
        ASSERT_TRUE(OXTNumberCreateWithInteger(i, &t_number));
        ASSERT_TRUE(t_array.Push(*t_number));
    }

    OXTAutoProperListRef t_list;
    ASSERT_TRUE(t_array.TakeAsProperList(&t_list));
    EXPECT_EQ(OXTProperListGetLength(*t_list), 100u);
    for (int i = 1; i <= 100; i++)
        EXPECT_EQ(OXTNumberFetchAsInteger((OXTNumberRef)OXTProperListFetchElementAtIndex(*t_list, i - 1)), i);

    EXPECT_EQ(t_array.Count(), 0u);
    ASSERT_TRUE(t_array.Push(kOXTTrue));
    EXPECT_EQ(t_array.Count(), 1u);
    EXPECT_EQ(t_array[0], (OXTValueRef)kOXTTrue);
}

// An owner whose value is replaced by something that is in it, which nothing else holds: the
// new one has to be kept before the old one is let go of
TEST(auto_value, reset_to_what_is_in_the_old_value)
{
    OXTAutoArrayRef t_array;
    ASSERT_TRUE(OXTArrayCreateMutable(&t_array));
    {
        OXTAutoStringRef t_text;
        ASSERT_TRUE(OXTStringFormat(&t_text, "a text that only the array %s", "holds"));
        ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_array, 1, *t_text));
    }

    OXTValueRef t_element = nil;
    OXTAutoValueRef t_value(*t_array);
    t_array.Reset();
    ASSERT_TRUE(OXTArrayFetchValueAtIndex((OXTArrayRef)*t_value, 1, t_element));
    ASSERT_EQ(OXTValueGetRetainCount(t_element), 1u);

    t_value.Reset(t_element);
    EXPECT_EQ(*t_value, t_element);
    EXPECT_EQ(OXTValueGetRetainCount(t_element), 1u);
    EXPECT_TRUE(OXTStringIsEqualToCString((OXTStringRef)*t_value, "a text that only the array holds",
                                          kOXTStringOptionCompareExact));

    // Its own value again, and then none
    t_value.Reset(t_element);
    EXPECT_EQ(OXTValueGetRetainCount(t_element), 1u);
    t_value.Reset();
    EXPECT_FALSE(t_value.IsSet());
}
