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

// OXT-Beyond: an array's kind mark (MCArrayKindMark), LiveCode 11's
// sequence and dictionary. The mark is part of the array's flags: it
// survives copies, mutable copies and the indirect arrays they make, and
// equality and hashing ignore it. Then values at the end of a path of keys,
// which can be longer than the stack has room for calls, and how arrays and lists
// in each other go and become immutable.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

static MCArrayRef MakeSequence(uindex_t p_count)
{
    MCArrayRef t_array;
    if (!MCArrayCreateMutable(t_array))
        return nil;
    for (uindex_t i = 1; i <= p_count; i++)
    {
        MCAutoNumberRef t_number;
        if (!MCNumberCreateWithInteger(i * 10, &t_number) ||
            !MCArrayStoreValueAtIndex(t_array, i, *t_number))
        {
            MCValueRelease(t_array);
            return nil;
        }
    }
    return t_array;
}

TEST(array, kindmark_none_by_default)
{
    MCAutoArrayRef t_array;
    t_array.Give(MakeSequence(2));
    ASSERT_TRUE(*t_array != nil);
    EXPECT_EQ(MCArrayGetKindMark(*t_array), kMCArrayKindMarkNone);
    EXPECT_EQ(MCArrayGetKindMark(kMCEmptyArray), kMCArrayKindMarkNone);
}

TEST(array, kindmark_set_and_clear)
{
    MCAutoArrayRef t_array;
    t_array.Give(MakeSequence(2));
    ASSERT_TRUE(MCArraySetKindMark(*t_array, kMCArrayKindMarkSequence));
    EXPECT_EQ(MCArrayGetKindMark(*t_array), kMCArrayKindMarkSequence);
    ASSERT_TRUE(MCArraySetKindMark(*t_array, kMCArrayKindMarkDictionary));
    EXPECT_EQ(MCArrayGetKindMark(*t_array), kMCArrayKindMarkDictionary);
    ASSERT_TRUE(MCArraySetKindMark(*t_array, kMCArrayKindMarkNone));
    EXPECT_EQ(MCArrayGetKindMark(*t_array), kMCArrayKindMarkNone);
    // The elements are untouched
    EXPECT_EQ(MCArrayGetCount(*t_array), 2u);
}

TEST(array, kindmark_survives_copy)
{
    MCAutoArrayRef t_array;
    t_array.Give(MakeSequence(3));
    ASSERT_TRUE(MCArraySetKindMark(*t_array, kMCArrayKindMarkSequence));

    MCAutoArrayRef t_copy;
    ASSERT_TRUE(MCArrayCopy(*t_array, &t_copy));
    EXPECT_FALSE(MCArrayIsMutable(*t_copy));
    EXPECT_EQ(MCArrayGetKindMark(*t_copy), kMCArrayKindMarkSequence);

    // The mutable array is now indirect: storing into it copies its
    // contents, and the mark goes with them
    MCAutoNumberRef t_number;
    ASSERT_TRUE(MCNumberCreateWithInteger(40, &t_number));
    ASSERT_TRUE(MCArrayStoreValueAtIndex(*t_array, 4, *t_number));
    EXPECT_EQ(MCArrayGetKindMark(*t_array), kMCArrayKindMarkSequence);
    EXPECT_EQ(MCArrayGetCount(*t_array), 4u);
    EXPECT_EQ(MCArrayGetCount(*t_copy), 3u);
    EXPECT_EQ(MCArrayGetKindMark(*t_copy), kMCArrayKindMarkSequence);
}

TEST(array, kindmark_survives_mutable_copy)
{
    MCAutoArrayRef t_array;
    t_array.Give(MakeSequence(2));
    ASSERT_TRUE(MCArraySetKindMark(*t_array, kMCArrayKindMarkDictionary));
    MCAutoArrayRef t_immutable;
    ASSERT_TRUE(MCArrayCopy(*t_array, &t_immutable));

    MCAutoArrayRef t_mutable;
    ASSERT_TRUE(MCArrayMutableCopy(*t_immutable, &t_mutable));
    EXPECT_EQ(MCArrayGetKindMark(*t_mutable), kMCArrayKindMarkDictionary);

    // Changing the mark of the mutable copy leaves the original alone
    ASSERT_TRUE(MCArraySetKindMark(*t_mutable, kMCArrayKindMarkSequence));
    EXPECT_EQ(MCArrayGetKindMark(*t_mutable), kMCArrayKindMarkSequence);
    EXPECT_EQ(MCArrayGetKindMark(*t_immutable), kMCArrayKindMarkDictionary);
    EXPECT_EQ(MCArrayGetCount(*t_mutable), 2u);
}

TEST(array, kindmark_copy_with_kind_mark)
{
    MCAutoArrayRef t_array;
    t_array.Give(MakeSequence(2));
    MCAutoArrayRef t_immutable;
    ASSERT_TRUE(MCArrayCopy(*t_array, &t_immutable));

    MCAutoArrayRef t_sequence;
    ASSERT_TRUE(MCArrayCopyWithKindMark(*t_immutable, kMCArrayKindMarkSequence, &t_sequence));
    EXPECT_FALSE(MCArrayIsMutable(*t_sequence));
    EXPECT_EQ(MCArrayGetKindMark(*t_sequence), kMCArrayKindMarkSequence);
    EXPECT_EQ(MCArrayGetKindMark(*t_immutable), kMCArrayKindMarkNone);

    // The same mark again is the same array
    MCAutoArrayRef t_again;
    ASSERT_TRUE(MCArrayCopyWithKindMark(*t_sequence, kMCArrayKindMarkSequence, &t_again));
    EXPECT_EQ(*t_again, *t_sequence);

    // An empty array can carry a mark: it is then not the shared empty array
    MCAutoArrayRef t_empty_dictionary;
    ASSERT_TRUE(MCArrayCopyWithKindMark(kMCEmptyArray, kMCArrayKindMarkDictionary, &t_empty_dictionary));
    EXPECT_EQ(MCArrayGetKindMark(*t_empty_dictionary), kMCArrayKindMarkDictionary);
    EXPECT_EQ(MCArrayGetKindMark(kMCEmptyArray), kMCArrayKindMarkNone);
    EXPECT_TRUE(MCArrayIsEmpty(*t_empty_dictionary));
}

TEST(array, kindmark_ignored_by_equality_and_hash)
{
    MCAutoArrayRef t_plain, t_marked;
    t_plain.Give(MakeSequence(3));
    t_marked.Give(MakeSequence(3));
    ASSERT_TRUE(MCArraySetKindMark(*t_marked, kMCArrayKindMarkDictionary));
    EXPECT_TRUE(MCValueIsEqualTo(*t_plain, *t_marked));
    EXPECT_EQ(MCValueHash(*t_plain), MCValueHash(*t_marked));

    MCAutoArrayRef t_empty_sequence;
    ASSERT_TRUE(MCArrayCopyWithKindMark(kMCEmptyArray, kMCArrayKindMarkSequence, &t_empty_sequence));
    EXPECT_TRUE(MCValueIsEqualTo(*t_empty_sequence, kMCEmptyArray));
}

////////////////////////////////////////////////////////////////////////////////

typedef std::vector<MCNameRef> Path;

static bool StoreOnPath(const MCAutoArrayRef& p_array, const Path& p_path, MCValueRef p_value, bool p_case_sensitive = false)
{
    return MCArrayStoreValueOnPath(*p_array, p_case_sensitive, p_path.data(), p_path.size(), p_value);
}

static bool RemoveOnPath(const MCAutoArrayRef& p_array, const Path& p_path, bool p_case_sensitive = false)
{
    return MCArrayRemoveValueOnPath(*p_array, p_case_sensitive, p_path.data(), p_path.size());
}

// The value at the end of the path, or nil
static MCValueRef FetchOnPath(const MCAutoArrayRef& p_array, const Path& p_path, bool p_case_sensitive = false)
{
    MCValueRef t_value;
    if (!MCArrayFetchValueOnPath(*p_array, p_case_sensitive, p_path.data(), p_path.size(), t_value))
        return nil;
    return t_value;
}

// The number of elements of the array at the end of the path, or -1 if there
// is no array
static int CountOnPath(const MCAutoArrayRef& p_array, const Path& p_path)
{
    MCValueRef t_value;
    t_value = FetchOnPath(p_array, p_path);
    if (t_value == nil || MCValueGetTypeCode(t_value) != kMCValueTypeCodeArray)
        return -1;
    return MCArrayGetCount((MCArrayRef)t_value);
}

TEST(array, path_store_and_fetch)
{
    MCNameRef a = MCNAME("a"), b = MCNAME("b"), c = MCNAME("c"), d = MCNAME("d");

    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));

    // The arrays on the way to the value are made
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, c}, MCSTR("one")));
    EXPECT_EQ(MCArrayGetCount(*t_array), 1u);
    EXPECT_EQ(CountOnPath(t_array, {a}), 1);
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 1);
    EXPECT_EQ(FetchOnPath(t_array, {a, b, c}), MCSTR("one"));

    // A value beside it, and one beside each array
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, d}, MCSTR("two")));
    ASSERT_TRUE(StoreOnPath(t_array, {a, c}, MCSTR("three")));
    ASSERT_TRUE(StoreOnPath(t_array, {d}, MCSTR("four")));
    EXPECT_EQ(MCArrayGetCount(*t_array), 2u);
    EXPECT_EQ(CountOnPath(t_array, {a}), 2);
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 2);
    EXPECT_EQ(FetchOnPath(t_array, {a, b, c}), MCSTR("one"));
    EXPECT_EQ(FetchOnPath(t_array, {a, b, d}), MCSTR("two"));
    EXPECT_EQ(FetchOnPath(t_array, {a, c}), MCSTR("three"));
    EXPECT_EQ(FetchOnPath(t_array, {d}), MCSTR("four"));

    // Another value in its place
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, c}, MCSTR("five")));
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 2);
    EXPECT_EQ(FetchOnPath(t_array, {a, b, c}), MCSTR("five"));

    // There is nothing where a key is missing, or past a value that is not
    // an array
    EXPECT_EQ(FetchOnPath(t_array, {b}), MCValueRef(nil));
    EXPECT_EQ(FetchOnPath(t_array, {b, a, c}), MCValueRef(nil));
    EXPECT_EQ(FetchOnPath(t_array, {a, d, c}), MCValueRef(nil));
    EXPECT_EQ(FetchOnPath(t_array, {a, b, c, d}), MCValueRef(nil));

    // Storing past such a value puts an array in its place
    ASSERT_TRUE(StoreOnPath(t_array, {d, a, b}, MCSTR("six")));
    EXPECT_EQ(MCArrayGetCount(*t_array), 2u);
    EXPECT_EQ(CountOnPath(t_array, {d}), 1);
    EXPECT_EQ(CountOnPath(t_array, {d, a}), 1);
    EXPECT_EQ(FetchOnPath(t_array, {d, a, b}), MCSTR("six"));
}

TEST(array, path_case)
{
    MCNameRef a = MCNAME("a"), A = MCNAME("A"), b = MCNAME("b"), B = MCNAME("B");

    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));

    ASSERT_TRUE(StoreOnPath(t_array, {a, b}, MCSTR("one"), true));
    EXPECT_EQ(FetchOnPath(t_array, {A, B}, false), MCSTR("one"));
    EXPECT_EQ(FetchOnPath(t_array, {A, b}, true), MCValueRef(nil));
    EXPECT_EQ(FetchOnPath(t_array, {a, B}, true), MCValueRef(nil));

    ASSERT_TRUE(StoreOnPath(t_array, {A, B}, MCSTR("two"), false));
    EXPECT_EQ(MCArrayGetCount(*t_array), 1u);
    EXPECT_EQ(FetchOnPath(t_array, {a, b}, true), MCSTR("two"));

    ASSERT_TRUE(StoreOnPath(t_array, {a, B}, MCSTR("three"), true));
    ASSERT_TRUE(StoreOnPath(t_array, {A, B}, MCSTR("four"), true));
    EXPECT_EQ(MCArrayGetCount(*t_array), 2u);
    EXPECT_EQ(CountOnPath(t_array, {a}), 2);
    EXPECT_EQ(FetchOnPath(t_array, {a, b}, true), MCSTR("two"));
    EXPECT_EQ(FetchOnPath(t_array, {a, B}, true), MCSTR("three"));
    EXPECT_EQ(FetchOnPath(t_array, {A, B}, true), MCSTR("four"));

    ASSERT_TRUE(RemoveOnPath(t_array, {A, b}, true));
    EXPECT_EQ(FetchOnPath(t_array, {A, B}, true), MCSTR("four"));
    ASSERT_TRUE(RemoveOnPath(t_array, {A, B}, true));
    EXPECT_EQ(FetchOnPath(t_array, {A, B}, true), MCValueRef(nil));
    EXPECT_EQ(CountOnPath(t_array, {a}), 2);
}

TEST(array, path_remove)
{
    MCNameRef a = MCNAME("a"), b = MCNAME("b"), c = MCNAME("c"), d = MCNAME("d");

    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, c}, MCSTR("one")));
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, d}, MCSTR("two")));
    ASSERT_TRUE(StoreOnPath(t_array, {a, c}, MCSTR("three")));

    // Nothing goes where there is nothing on the path
    ASSERT_TRUE(RemoveOnPath(t_array, {b}));
    ASSERT_TRUE(RemoveOnPath(t_array, {b, a, c}));
    ASSERT_TRUE(RemoveOnPath(t_array, {a, d, c}));
    ASSERT_TRUE(RemoveOnPath(t_array, {a, c, d}));
    EXPECT_EQ(CountOnPath(t_array, {a}), 2);
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 2);
    EXPECT_EQ(FetchOnPath(t_array, {a, c}), MCSTR("three"));

    // The arrays that it was in stay, also when they are empty
    ASSERT_TRUE(RemoveOnPath(t_array, {a, b, c}));
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 1);
    EXPECT_EQ(FetchOnPath(t_array, {a, b, d}), MCSTR("two"));
    ASSERT_TRUE(RemoveOnPath(t_array, {a, b, d}));
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 0);
    EXPECT_EQ(CountOnPath(t_array, {a}), 2);

    ASSERT_TRUE(RemoveOnPath(t_array, {a, b}));
    EXPECT_EQ(CountOnPath(t_array, {a, b}), -1);
    EXPECT_EQ(CountOnPath(t_array, {a}), 1);
    ASSERT_TRUE(RemoveOnPath(t_array, {a}));
    EXPECT_TRUE(MCArrayIsEmpty(*t_array));
}

TEST(array, path_leaves_copies_alone)
{
    MCNameRef a = MCNAME("a"), b = MCNAME("b"), c = MCNAME("c"), d = MCNAME("d");

    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, c}, MCSTR("one")));

    // What a copy shares with the array is copied before it changes
    MCAutoArrayRef t_copy, t_second_copy;
    ASSERT_TRUE(MCArrayCopy(*t_array, &t_copy));
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, c}, MCSTR("two")));
    ASSERT_TRUE(StoreOnPath(t_array, {a, b, d}, MCSTR("three")));
    EXPECT_EQ(FetchOnPath(t_copy, {a, b, c}), MCSTR("one"));
    EXPECT_EQ(CountOnPath(t_copy, {a, b}), 1);

    ASSERT_TRUE(MCArrayCopy(*t_array, &t_second_copy));
    ASSERT_TRUE(RemoveOnPath(t_array, {a, b, c}));
    EXPECT_EQ(CountOnPath(t_array, {a, b}), 1);
    EXPECT_EQ(FetchOnPath(t_second_copy, {a, b, c}), MCSTR("two"));
    EXPECT_EQ(CountOnPath(t_second_copy, {a, b}), 2);
    EXPECT_EQ(FetchOnPath(t_copy, {a, b, c}), MCSTR("one"));
}

TEST(array, path_longer_than_the_stack)
{
    MCNameRef a = MCNAME("a"), b = MCNAME("b");

    // (a call for each step would fill 8 MB of stack, if it took 40 bytes)
    Path t_path(200000, a);

    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));
    ASSERT_TRUE(StoreOnPath(t_array, t_path, MCSTR("one")));
    EXPECT_EQ(FetchOnPath(t_array, t_path), MCSTR("one"));

    // Again, now that all the arrays are there, and beside it
    ASSERT_TRUE(StoreOnPath(t_array, t_path, MCSTR("two")));
    EXPECT_EQ(FetchOnPath(t_array, t_path), MCSTR("two"));
    Path t_beside(t_path);
    t_beside.back() = b;
    EXPECT_EQ(FetchOnPath(t_array, t_beside), MCValueRef(nil));
    ASSERT_TRUE(StoreOnPath(t_array, t_beside, MCSTR("three")));
    EXPECT_EQ(FetchOnPath(t_array, t_beside), MCSTR("three"));

    ASSERT_TRUE(RemoveOnPath(t_array, t_path));
    EXPECT_EQ(FetchOnPath(t_array, t_path), MCValueRef(nil));
    EXPECT_EQ(FetchOnPath(t_array, t_beside), MCSTR("three"));

    uindex_t t_depth;
    t_depth = 1;
    MCValueRef t_inner;
    t_inner = *t_array;
    while (MCArrayFetchValue((MCArrayRef)t_inner, false, a, t_inner) &&
           MCValueGetTypeCode(t_inner) == kMCValueTypeCodeArray)
        t_depth += 1;
    EXPECT_EQ(t_depth, t_path.size());
}

// p_count arrays, or arrays and lists in turn, each in the next, with p_value in the
// first
static MCValueRef MakeNested(uindex_t p_count, bool p_lists, MCValueRef p_value)
{
    MCNewAutoNameRef t_key;
    EXPECT_TRUE(MCNameCreate(MCSTR("in"), &t_key));
    MCAutoValueRef t_value;
    t_value = p_value;
    for (uindex_t i = 0; i < p_count; i++)
    {
        if (p_lists && i % 2 == 1)
        {
            MCAutoProperListRef t_list;
            EXPECT_TRUE(MCProperListCreateMutable(&t_list));
            EXPECT_TRUE(MCProperListPushElementOntoBack(*t_list, *t_value));
            EXPECT_TRUE(t_list.MakeImmutable());
            t_value.Reset(*t_list);
        }
        else
        {
            MCAutoArrayRef t_array;
            EXPECT_TRUE(MCArrayCreateMutable(&t_array));
            EXPECT_TRUE(MCArrayStoreValue(*t_array, false, *t_key, *t_value));
            EXPECT_TRUE(t_array.MakeImmutable());
            t_value.Reset(*t_array);
        }
    }
    return t_value.Take();
}

TEST(array, nested_ones_need_no_stack_to_go)
{
    MCAutoStringRef t_text;
    ASSERT_TRUE(MCStringFormat(&t_text, "%d", 1));
    uindex_t t_count;
    t_count = MCValueGetRetainCount(*t_text);

    // There is no room on the stack for as many calls
    for (int i = 0; i < 2; i++)
    {
        MCValueRef t_nested;
        t_nested = MakeNested(250000, i == 1, *t_text);
        EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count + 1);
        MCValueRelease(t_nested);
        EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count);
    }
}

// The same, with all of them mutable, and each held only by the next
static MCValueRef MakeNestedMutable(uindex_t p_count, bool p_lists, MCValueRef p_value)
{
    MCNewAutoNameRef t_key;
    EXPECT_TRUE(MCNameCreate(MCSTR("in"), &t_key));
    MCAutoValueRef t_value;
    t_value = p_value;
    for (uindex_t i = 0; i < p_count; i++)
    {
        MCValueRef t_next = nil;
        if (p_lists && i % 2 == 1)
        {
            EXPECT_TRUE(MCProperListCreateMutable((MCProperListRef&)t_next));
            EXPECT_TRUE(MCProperListPushElementOntoBack((MCProperListRef)t_next, *t_value));
        }
        else
        {
            EXPECT_TRUE(MCArrayCreateMutable((MCArrayRef&)t_next));
            EXPECT_TRUE(MCArrayStoreValue((MCArrayRef)t_next, false, *t_key, *t_value));
        }
        t_value.Give(t_next);
    }
    return t_value.Take();
}

// What is in the first of them; and how many of them, from the last one on, can't be changed
static MCValueRef FirstValue(MCValueRef p_nested, uindex_t& r_immutable)
{
    MCNewAutoNameRef t_key;
    EXPECT_TRUE(MCNameCreate(MCSTR("in"), &t_key));
    r_immutable = 0;
    MCValueRef t_value = p_nested;
    for (;;)
    {
        bool t_mutable;
        MCValueRef t_inner = nil;
        if (MCValueGetTypeCode(t_value) == kMCValueTypeCodeArray)
        {
            t_mutable = MCArrayIsMutable((MCArrayRef)t_value);
            if (!MCArrayFetchValue((MCArrayRef)t_value, false, *t_key, t_inner))
                return nil;
        }
        else if (MCValueGetTypeCode(t_value) == kMCValueTypeCodeProperList)
        {
            t_mutable = MCProperListIsMutable((MCProperListRef)t_value);
            t_inner = MCProperListFetchElementAtIndex((MCProperListRef)t_value, 0);
        }
        else
            return t_value;
        if (!t_mutable)
            r_immutable += 1;
        t_value = t_inner;
    }
}

TEST(array, nested_ones_need_no_stack_to_become_immutable)
{
    MCAutoStringRef t_text;
    ASSERT_TRUE(MCStringFormat(&t_text, "%d", 4));
    uindex_t t_count;
    t_count = MCValueGetRetainCount(*t_text);

    for (int i = 0; i < 2; i++)
    {
        // (the last of them is an array)
        uindex_t t_depth = 250001;
        MCAutoValueRef t_nested, t_copy;
        t_nested.Give(MakeNestedMutable(t_depth, i == 1, *t_text));
        uindex_t t_immutable;
        EXPECT_EQ(FirstValue(*t_nested, t_immutable), *t_text);
        EXPECT_EQ(t_immutable, 0u);

        ASSERT_TRUE(MCValueCopy(*t_nested, &t_copy));
        EXPECT_EQ(FirstValue(*t_copy, t_immutable), *t_text);
        EXPECT_EQ(t_immutable, t_depth);

        // The one that was copied can still be changed, and the copy stays as it is
        ASSERT_TRUE(MCArrayIsMutable((MCArrayRef)*t_nested));
        ASSERT_TRUE(MCArrayStoreValue((MCArrayRef)*t_nested, false, MCNAME("in"), kMCEmptyString));
        EXPECT_EQ(FirstValue(*t_nested, t_immutable), kMCEmptyString);
        EXPECT_EQ(FirstValue(*t_copy, t_immutable), *t_text);
        EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count + 1);

        t_copy.Reset();
        EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count);
    }
}

TEST(array, one_that_something_else_holds_stays_mutable)
{
    // It is in the array twice
    MCAutoArrayRef t_array, t_inner;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));
    ASSERT_TRUE(MCArrayCreateMutable(&t_inner));
    ASSERT_TRUE(MCArrayStoreValue(*t_inner, false, MCNAME("in"), MCSTR("before")));
    ASSERT_TRUE(MCArrayStoreValue(*t_array, false, MCNAME("one"), *t_inner));
    ASSERT_TRUE(MCArrayStoreValue(*t_array, false, MCNAME("two"), *t_inner));

    MCAutoArrayRef t_copy;
    ASSERT_TRUE(MCArrayCopy(*t_array, &t_copy));
    ASSERT_TRUE(MCArrayIsMutable(*t_inner));
    ASSERT_TRUE(MCArrayStoreValue(*t_inner, false, MCNAME("in"), MCSTR("after")));

    for (MCNameRef t_key : {MCNAME("one"), MCNAME("two")})
    {
        MCValueRef t_value;
        ASSERT_TRUE(MCArrayFetchValue(*t_copy, false, t_key, t_value));
        uindex_t t_immutable;
        EXPECT_EQ(FirstValue(t_value, t_immutable), MCSTR("before"));
        EXPECT_EQ(t_immutable, 1u);
    }
}

TEST(array, nested_ones_stay_while_others_hold_them)
{
    MCAutoStringRef t_text;
    ASSERT_TRUE(MCStringFormat(&t_text, "%d", 2));
    uindex_t t_count;
    t_count = MCValueGetRetainCount(*t_text);

    // The one 500 deep is in two others
    MCValueRef t_shared, t_first, t_second;
    t_shared = MakeNested(500, false, *t_text);
    t_first = MakeNested(500, false, t_shared);
    t_second = MakeNested(100, true, t_shared);
    EXPECT_EQ(MCValueGetRetainCount(t_shared), 3u);

    MCValueRelease(t_first);
    EXPECT_EQ(MCValueGetRetainCount(t_shared), 2u);
    MCValueRelease(t_second);
    EXPECT_EQ(MCValueGetRetainCount(t_shared), 1u);
    EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count + 1);
    MCValueRelease(t_shared);
    EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count);
}

TEST(array, many_nested_ones_side_by_side_all_go)
{
    MCAutoStringRef t_text;
    ASSERT_TRUE(MCStringFormat(&t_text, "%d", 3));
    uindex_t t_count;
    t_count = MCValueGetRetainCount(*t_text);

    MCArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(t_array));
    for (index_t i = 1; i <= 300; i++)
    {
        MCAutoValueRef t_nested;
        t_nested.Give(MakeNested(uindex_t(i), i % 3 == 0, *t_text));
        ASSERT_TRUE(MCArrayStoreValueAtIndex(t_array, i, *t_nested));
    }
    EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count + 300);

    // (and those of an array that is changed while a copy has it)
    MCArrayRef t_copy;
    ASSERT_TRUE(MCArrayMutableCopy(t_array, t_copy));
    ASSERT_TRUE(MCArrayStoreValueAtIndex(t_copy, 300, kMCEmptyString));
    EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count + 300);
    MCValueRelease(t_array);
    EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count + 299);
    MCValueRelease(t_copy);
    EXPECT_EQ(MCValueGetRetainCount(*t_text), t_count);
}

// An array that keys go into and out of. The keys are numbers.
class Queue
{
public:
    explicit Queue(void)
    {
        EXPECT_TRUE(MCArrayCreateMutable(&m_array));
    }

    MCArrayRef Array(void) { return *m_array; }

    void Put(uint32_t p_number)
    {
        MCNewAutoNameRef t_key;
        ASSERT_TRUE(KeyOf(p_number, &t_key));
        ASSERT_TRUE(MCArrayStoreValue(*m_array, false, *t_key, kMCTrue));
    }

    void Remove(uint32_t p_number)
    {
        MCNewAutoNameRef t_key;
        ASSERT_TRUE(KeyOf(p_number, &t_key));
        ASSERT_TRUE(MCArrayRemoveValue(*m_array, false, *t_key));
    }

    bool Has(uint32_t p_number)
    {
        MCNewAutoNameRef t_key;
        MCValueRef t_value;
        return KeyOf(p_number, &t_key) &&
            MCArrayFetchValue(*m_array, false, *t_key, t_value);
    }

    // One number that says in which order the keys are
    uint64_t Order(void)
    {
        uint64_t t_order = 14695981039346656037ull;
        MCArrayApply(*m_array, AddToOrder, &t_order);
        return t_order;
    }

private:
    MCAutoArrayRef m_array;

    static bool KeyOf(uint32_t p_number, MCNameRef& r_key)
    {
        std::string t_text = std::to_string(p_number);
        return MCNameCreateWithNativeChars((const char_t *)t_text.data(), uindex_t(t_text.size()), r_key);
    }

    static bool AddToOrder(void *p_context, MCArrayRef, MCNameRef p_key, MCValueRef)
    {
        uint64_t& x_order = *static_cast<uint64_t *>(p_context);
        MCStringRef t_text = MCNameGetString(p_key);
        for (uindex_t i = 0; i < MCStringGetLength(t_text); i++)
            x_order = (x_order ^ MCStringGetCharAtIndex(t_text, i)) * 1099511628211ull;
        x_order = (x_order ^ '\n') * 1099511628211ull;
        return true;
    }
};

TEST(array, keys_keep_the_order_that_they_had)
{
    // The numbers are those of the code before the search for a key could end at
    // the furthest one. `the keys` gives the keys in this order, so it stays:
    // while an array has no more than 155 keys, or no more than about half of
    // them were replaced by others.
    static const struct
    {
        uint32_t keys;
        uint32_t replaced;
        uint64_t order;
    } kCases[] =
    {
        {20, 0, 1470332265623356531ull},
        {20, 200, 7392917024572622401ull},
        {155, 0, 3168320738486009384ull},
        {155, 1000, 15814086302653771407ull},
        {1000, 0, 15262226703106630857ull},
        {1000, 400, 7056779571252298929ull},
        {20000, 0, 11792012664637649049ull},
        {20000, 8000, 10811721801489672766ull},
    };
    for (const auto& t_case : kCases)
    {
        SCOPED_TRACE(t_case . keys);
        Queue t_queue;
        std::vector<uint32_t> t_in;
        uint32_t t_next = 0;
        for (; t_next < t_case . keys; t_next++)
        {
            t_in.push_back(t_next);
            t_queue.Put(t_next);
        }
        for (uint32_t i = 0; i < t_case . replaced; i++, t_next++)
        {
            uint32_t& x_one = t_in[(i * 7919u) % t_case . keys];
            t_queue.Remove(x_one);
            x_one = t_next;
            t_queue.Put(t_next);
        }
        EXPECT_EQ(t_case . keys, MCArrayGetCount(t_queue.Array()));
        EXPECT_EQ(t_case . order, t_queue.Order()) << t_case . replaced << " replaced";
    }
}

TEST(array, used_as_a_queue_stays_fast)
{
    // The time for 2,000 keys that are put in and 2,000 that are removed, from
    // the oldest on, in an array of 20,000: in a new one, and when 60,000 went
    // through it. Before, this took some hundred times as long as in a new one.
    // (The shortest of a few times, as other programs run too.)
    Queue t_queue;
    uint32_t t_next = 0, t_oldest = 0;
    auto t_step = [&](uint32_t p_count)
    {
        auto t_start = std::chrono::steady_clock::now();
        for (uint32_t i = 0; i < p_count; i++)
        {
            t_queue.Put(t_next++);
            t_queue.Remove(t_oldest++);
        }
        return std::chrono::steady_clock::now() - t_start;
    };
    while (t_next < 20000)
        t_queue.Put(t_next++);

    auto t_new = t_step(1000);
    t_new = std::min(t_new, t_step(1000));
    for (int i = 0; i < 28; i++)
        t_step(2000);
    auto t_used = t_step(1000);
    for (int i = 0; i < 4; i++)
        t_used = std::min(t_used, t_step(1000));
    EXPECT_LT(t_used, t_new * 60);

    // What is in it is right, too
    EXPECT_EQ(20000u, MCArrayGetCount(t_queue.Array()));
    uint32_t t_wrong = 0;
    for (uint32_t i = 0; i < t_next + 1000; i++)
        t_wrong += t_queue.Has(i) != (i >= t_oldest && i < t_next);
    EXPECT_EQ(0u, t_wrong);

    // And when all were removed and others put in
    while (t_oldest < t_next)
        t_queue.Remove(t_oldest++);
    EXPECT_EQ(0u, MCArrayGetCount(t_queue.Array()));
    t_queue.Put(5);
    EXPECT_TRUE(t_queue.Has(5));
    EXPECT_FALSE(t_queue.Has(t_next - 1));
}

TEST(array, equal_ones_have_the_same_hash)
{
    MCAutoArrayRef t_array, t_copy, t_other;
    t_array.Give(MakeSequence(3));
    t_other.Give(MakeSequence(3));
    ASSERT_TRUE(MCArrayMutableCopy(*t_array, &t_copy));
    ASSERT_TRUE(MCValueIsEqualTo(*t_array, *t_other));
    EXPECT_EQ(MCValueHash(*t_other), MCValueHash(*t_array));
    EXPECT_EQ(MCValueHash(*t_other), MCValueHash(*t_copy));
}

TEST(array, a_value_can_be_put_where_it_is)
{
    // It is the only one that has the value
    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCArrayCreateMutable(&t_array));
    {
        MCAutoStringRef t_text;
        ASSERT_TRUE(MCStringFormat(&t_text, "%d in it", 1));
        MCAutoArrayRef t_nested;
        ASSERT_TRUE(MCArrayCreateMutable(&t_nested));
        ASSERT_TRUE(MCArrayStoreValue(*t_nested, false, MCNAME("text"), *t_text));
        ASSERT_TRUE(MCArrayStoreValue(*t_array, false, MCNAME("one"), *t_nested));
    }

    MCValueRef t_value;
    ASSERT_TRUE(MCArrayFetchValue(*t_array, false, MCNAME("one"), t_value));
    ASSERT_TRUE(MCArrayStoreValue(*t_array, false, MCNAME("one"), t_value));
    ASSERT_TRUE(MCArrayFetchValue(*t_array, false, MCNAME("one"), t_value));
    ASSERT_EQ(kMCValueTypeCodeArray, MCValueGetTypeCode(t_value));

    // And what is in it can take its place
    ASSERT_TRUE(MCArrayFetchValue((MCArrayRef)t_value, false, MCNAME("text"), t_value));
    ASSERT_TRUE(MCArrayStoreValue(*t_array, false, MCNAME("one"), t_value));
    ASSERT_TRUE(MCArrayFetchValue(*t_array, false, MCNAME("one"), t_value));
    ASSERT_EQ(kMCValueTypeCodeString, MCValueGetTypeCode(t_value));
    EXPECT_TRUE(MCStringIsEqualToCString((MCStringRef)t_value, "1 in it", kMCStringOptionCompareExact));
}
