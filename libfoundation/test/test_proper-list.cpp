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

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-span.h"
#include "foundation-auto.h"

#include <initializer_list>
#include <vector>

TEST(properlist, createwithforeignvalues_bridgable)
{
    float t_floats[] = { 1.1, 2.1, 3.1, 5, 10 };
    size_t t_float_count = sizeof(t_floats) / sizeof(t_floats[0]);
    
    MCAutoProperListRef t_float_list;
    ASSERT_TRUE(MCProperListCreateWithForeignValues(kMCFloatTypeInfo, MCMakeSpan(t_floats), &t_float_list));
    ASSERT_EQ(MCProperListGetLength(*t_float_list), t_float_count);
    for(size_t i = 0; i < t_float_count; i++)
    {
        MCValueRef t_element = MCProperListFetchElementAtIndex(*t_float_list, i);
        ASSERT_EQ(MCValueGetTypeInfo(t_element), kMCNumberTypeInfo);
        if (MCValueGetTypeInfo(t_element) == kMCNumberTypeInfo)
        {
            ASSERT_EQ(MCNumberFetchAsReal((MCNumberRef)t_element), t_floats[i]);
        }
    }
}

TEST(properlist, createwithforeignvalues_unbridgable)
{
    float t_floats[] = { 1.1, 2.1, 3.1, 5, 10 };
    void *t_pointers[] = { nullptr, &t_floats[1], nullptr, &t_floats[2] };
    size_t t_pointer_count = sizeof(t_pointers) / sizeof(t_pointers[0]);
    
    MCAutoProperListRef t_pointer_list;
    ASSERT_TRUE(MCProperListCreateWithForeignValues(kMCPointerTypeInfo, MCMakeSpan(t_pointers), &t_pointer_list));
    ASSERT_EQ(MCProperListGetLength(*t_pointer_list), t_pointer_count);
    for(size_t i = 0; i < t_pointer_count; i++)
    {
        MCValueRef t_element = MCProperListFetchElementAtIndex(*t_pointer_list, i);
        ASSERT_EQ(MCValueGetTypeInfo(t_element), kMCPointerTypeInfo);
        if (MCValueGetTypeInfo(t_element) == kMCPointerTypeInfo)
        {
            ASSERT_EQ(*static_cast<void **>(MCForeignValueGetContentsPtr(((MCForeignValueRef)t_element))), t_pointers[i]);
        }
    }
}

// OXT-Beyond: from here on.

static MCProperListRef MakeNumbers(std::initializer_list<integer_t> p_numbers)
{
    MCAutoProperListRef t_list;
    if (!MCProperListCreateMutable(&t_list))
        return nullptr;
    for (integer_t t_number : p_numbers)
    {
        MCAutoNumberRef t_value;
        if (!MCNumberCreateWithInteger(t_number, &t_value) ||
            !MCProperListPushElementOntoBack(*t_list, *t_value))
            return nullptr;
    }
    return t_list.Take();
}

static std::vector<integer_t> NumbersOf(MCProperListRef p_list)
{
    std::vector<integer_t> t_numbers;
    for (uindex_t i = 0; i < MCProperListGetLength(p_list); i++)
        t_numbers.push_back(MCNumberFetchAsInteger((MCNumberRef)MCProperListFetchElementAtIndex(p_list, i)));
    return t_numbers;
}

typedef std::vector<integer_t> Numbers;

static compare_t CompareNumbers(const MCValueRef *p_left, const MCValueRef *p_right)
{
    return MCNumberFetchAsInteger((MCNumberRef)*p_left) - MCNumberFetchAsInteger((MCNumberRef)*p_right);
}

static compare_t CompareTens(void *, const MCValueRef p_left, const MCValueRef p_right)
{
    return MCNumberFetchAsInteger((MCNumberRef)p_left) / 10 - MCNumberFetchAsInteger((MCNumberRef)p_right) / 10;
}

TEST(properlist, sort_in_both_directions)
{
    MCAutoProperListRef t_list;
    t_list.Give(MakeNumbers({3, 1, 5, 2, 4}));
    ASSERT_TRUE(MCProperListSort(*t_list, false, CompareNumbers));
    EXPECT_EQ(Numbers({1, 2, 3, 4, 5}), NumbersOf(*t_list));
    ASSERT_TRUE(MCProperListSort(*t_list, true, CompareNumbers));
    EXPECT_EQ(Numbers({5, 4, 3, 2, 1}), NumbersOf(*t_list));

    // Equal ones stay as they were, in both directions
    t_list.Reset();
    t_list.Give(MakeNumbers({21, 11, 22, 12, 1, 23}));
    ASSERT_TRUE(MCProperListStableSort(*t_list, false, CompareTens, nullptr));
    EXPECT_EQ(Numbers({1, 11, 12, 21, 22, 23}), NumbersOf(*t_list));
    ASSERT_TRUE(MCProperListStableSort(*t_list, true, CompareTens, nullptr));
    EXPECT_EQ(Numbers({21, 22, 23, 11, 12, 1}), NumbersOf(*t_list));
}

TEST(properlist, can_be_put_into_itself_while_it_is_shared)
{
    for (int t_how = 0; t_how < 2; t_how++)
    {
        SCOPED_TRACE(t_how);
        MCAutoProperListRef t_list, t_copy;
        t_list.Give(MakeNumbers({1, 2, 3}));
        ASSERT_TRUE(MCProperListMutableCopy(*t_list, &t_copy));
        if (t_how == 0)
        {
            ASSERT_TRUE(MCProperListAppendList(*t_list, *t_list));
            EXPECT_EQ(Numbers({1, 2, 3, 1, 2, 3}), NumbersOf(*t_list));
        }
        else
        {
            ASSERT_TRUE(MCProperListInsertList(*t_list, *t_list, 1));
            EXPECT_EQ(Numbers({1, 1, 2, 3, 2, 3}), NumbersOf(*t_list));
        }
        EXPECT_EQ(Numbers({1, 2, 3}), NumbersOf(*t_copy));
    }
}

TEST(properlist, equal_ones_have_the_same_hash)
{
    MCAutoProperListRef t_list, t_copy, t_other;
    t_list.Give(MakeNumbers({1, 2, 3}));
    t_other.Give(MakeNumbers({1, 2, 3}));
    ASSERT_TRUE(MCProperListMutableCopy(*t_list, &t_copy));
    ASSERT_TRUE(MCProperListIsEqualTo(*t_list, *t_other));
    EXPECT_EQ(MCValueHash(*t_other), MCValueHash(*t_list));
    EXPECT_EQ(MCValueHash(*t_other), MCValueHash(*t_copy));
}
