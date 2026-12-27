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


#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include "foundation-private.h"

#include "foundation-system.h"

#include <string.h>

// Binary data that something is added to: how its block gets larger
// (__MCMemoryGrow), and that the bytes are right. The strings' tests of the
// same are in test_string.cpp. Then searching in data that shares its bytes with
// a copy, and putting it into itself.

static const byte_t kPiece[] = { 0, 1, 0xFF, 3, 0x80, 5, 6 };

static void expect_pieces(MCDataRef p_data, uindex_t p_times)
{
    ASSERT_EQ(7 * p_times, MCDataGetLength(p_data));
    for (uindex_t i = 0; i < 7 * p_times; i++)
        ASSERT_EQ(kPiece[i % 7], MCDataGetByteAtIndex(p_data, i)) << i;
}

// Puts p_times kPiece after p_data and returns how often its block became too
// small. With p_look, an immutable copy is made and let go of after each piece.
static uindex_t grow(MCDataRef p_data, uindex_t p_times, bool p_look, uindex_t& r_copied)
{
    uindex_t t_changes = 0;
    const void *t_block = p_data -> bytes;
    uindex_t t_capacity = p_data -> capacity;
    r_copied = 0;
    for (uindex_t i = 0; i < p_times; i++)
    {
        uindex_t t_length = MCDataGetLength(p_data);
        if (!MCDataAppendBytes(p_data, kPiece, 7))
        {
            ADD_FAILURE() << "piece " << i;
            break;
        }
        if (p_data -> bytes != t_block || p_data -> capacity != t_capacity)
        {
            t_changes++;
            r_copied += t_length;
            t_block = p_data -> bytes;
            t_capacity = p_data -> capacity;
        }
        if (p_look)
        {
            MCAutoDataRef t_copy;
            EXPECT_TRUE(MCDataCopy(p_data, &t_copy));
            EXPECT_FALSE(MCDataIsMutable(*t_copy));
        }
    }
    return t_changes;
}

TEST(data, many_pieces_are_copied_few_times)
{
    MCAutoDataRef t_data;
    ASSERT_TRUE(MCDataCreateMutable(0, &t_data));
    uindex_t t_copied;
    EXPECT_LT(grow(*t_data, 100000, false, t_copied), 100u);
    EXPECT_LE(t_copied, 9u * 700000);
    EXPECT_LE((*t_data) -> capacity - 700000, 700000u / 8 + 64);
    expect_pieces(*t_data, 100000);
}

TEST(data, looking_at_long_data_takes_no_room)
{
    MCAutoDataRef t_data;
    ASSERT_TRUE(MCDataCreateMutable(0, &t_data));
    uindex_t t_copied;
    // (each copy of short data is cut to size)
    grow(*t_data, 3000, true, t_copied);
    EXPECT_LT(grow(*t_data, 97000, true, t_copied), 100u);
    EXPECT_LE(t_copied, 9u * 700000);
    expect_pieces(*t_data, 100000);
}

TEST(data, pieces_that_fill_the_block_to_the_end)
{
    // 32 KB each: without a NUL after the bytes, no room is left over when a
    // block gets just what is needed
    static byte_t t_piece[32768];
    for (uindex_t t_look = 0; t_look < 2; t_look++)
    {
        MCAutoDataRef t_data;
        ASSERT_TRUE(MCDataCreateMutable(0, &t_data));
        uindex_t t_changes = 0;
        const void *t_block = nullptr;
        for (uindex_t i = 0; i < 1024; i++)
        {
            memset(t_piece, i & 0xFF, sizeof(t_piece));
            ASSERT_TRUE(MCDataAppendBytes(*t_data, t_piece, sizeof(t_piece)));
            if ((*t_data) -> bytes != t_block)
                t_changes++;
            t_block = (*t_data) -> bytes;
            if (t_look != 0)
            {
                MCAutoDataRef t_copy;
                ASSERT_TRUE(MCDataCopy(*t_data, &t_copy));
            }
        }
        EXPECT_LT(t_changes, 60u);
        ASSERT_EQ(1024u * 32768, MCDataGetLength(*t_data));
        for (uindex_t i = 0; i < 1024 * 32768; i += 32767)
            ASSERT_EQ((i / 32768) & 0xFF, MCDataGetByteAtIndex(*t_data, i)) << i;
    }
}

TEST(data, copies_do_not_share_the_room)
{
    MCAutoDataRef t_data;
    ASSERT_TRUE(MCDataCreateMutable(0, &t_data));
    uindex_t t_copied;
    grow(*t_data, 10000, false, t_copied);
    while ((*t_data) -> capacity - MCDataGetLength(*t_data) < 1000)
        ASSERT_TRUE(MCDataAppendBytes(*t_data, kPiece, 7));
    uindex_t t_times = MCDataGetLength(*t_data) / 7;

    MCDataRef t_copy = nullptr;
    ASSERT_TRUE(MCDataCopy(*t_data, t_copy));
    ASSERT_TRUE(MCDataAppendBytes(*t_data, (const byte_t *)"xyz", 3));
    ASSERT_EQ(t_times * 7 + 3, MCDataGetLength(*t_data));
    expect_pieces(t_copy, t_times);

    // The copy has the block now, and the room in it is its own
    MCAutoDataRef t_other;
    ASSERT_TRUE(MCDataMutableCopyAndRelease(t_copy, &t_other));
    uindex_t t_more = (*t_other) -> capacity - MCDataGetLength(*t_other);
    for (uindex_t i = 0; i < t_more; i++)
        ASSERT_TRUE(MCDataAppendByte(*t_other, 9));
    EXPECT_EQ(9, MCDataGetByteAtIndex(*t_other, t_times * 7));
    EXPECT_EQ('x', MCDataGetByteAtIndex(*t_data, t_times * 7));
    EXPECT_EQ('y', MCDataGetByteAtIndex(*t_data, t_times * 7 + 1));
}

TEST(data, insert_puts_the_bytes_at_their_place)
{
    MCAutoDataRef t_data;
    ASSERT_TRUE(MCDataCreateMutable(0, &t_data));
    ASSERT_TRUE(MCDataAppendBytes(*t_data, (const byte_t *)"abcdef", 6));
    ASSERT_TRUE(MCDataInsertBytes(*t_data, 2, (const byte_t *)"XYZ", 3));
    ASSERT_EQ(9u, MCDataGetLength(*t_data));
    EXPECT_EQ(0, memcmp(MCDataGetBytePtr(*t_data), "abXYZcdef", 9));

    // Also into itself, and at the end
    ASSERT_TRUE(MCDataInsert(*t_data, 9, *t_data));
    ASSERT_TRUE(MCDataInsert(*t_data, 1, *t_data));
    ASSERT_EQ(36u, MCDataGetLength(*t_data));
    EXPECT_EQ(0, memcmp(MCDataGetBytePtr(*t_data), "aabXYZcdefabXYZcdefbXYZcdefabXYZcdef", 36));
}

TEST(data, copy_and_release_lets_go_of_the_original)
{
    MCAutoDataRef t_contents;
    ASSERT_TRUE(MCDataCreateWithBytes(kPiece, 7, &t_contents));
    ASSERT_EQ(1u, MCValueGetRetainCount(*t_contents));

    // A mutable copy that nothing was changed in yet has the original's bytes
    MCDataRef t_mutable = nullptr;
    ASSERT_TRUE(MCDataMutableCopy(*t_contents, t_mutable));
    ASSERT_EQ(2u, MCValueGetRetainCount(*t_contents));
    MCDataRef t_copy = nullptr;
    ASSERT_TRUE(MCDataCopyAndRelease(t_mutable, t_copy));
    EXPECT_EQ(*t_contents, t_copy);
    EXPECT_EQ(2u, MCValueGetRetainCount(*t_contents));
    MCValueRelease(t_copy);
    EXPECT_EQ(1u, MCValueGetRetainCount(*t_contents));

    // One that is referred to twice keeps the other reference
    MCAutoDataRef t_shared;
    ASSERT_TRUE(MCDataCreateMutable(0, &t_shared));
    ASSERT_TRUE(MCDataAppendBytes(*t_shared, kPiece, 7));
    MCValueRetain(*t_shared);
    ASSERT_TRUE(MCDataCopyAndRelease(*t_shared, t_copy));
    EXPECT_EQ(1u, MCValueGetRetainCount(*t_shared));
    expect_pieces(t_copy, 1);
    MCValueRelease(t_copy);
    expect_pieces(*t_shared, 1);
}

// Data whose bytes are in another one that it shares them with. That is so with
// mutable data that a copy was made of, until one of the two is changed.
static MCDataRef MakeSharing(const char *p_bytes, MCDataRef& r_copy)
{
    MCDataRef t_data;
    if (!MCDataCreateMutable(0, t_data) ||
        !MCDataAppendBytes(t_data, (const byte_t *)p_bytes, uindex_t(strlen(p_bytes))) ||
        !MCDataMutableCopy(t_data, r_copy))
        return nullptr;
    return t_data;
}

static MCDataRef MakeData(const char *p_bytes)
{
    MCDataRef t_data;
    if (!MCDataCreateWithBytes((const byte_t *)p_bytes, uindex_t(strlen(p_bytes)), t_data))
        return nullptr;
    return t_data;
}

TEST(data, bytes_that_are_shared_are_found)
{
    MCAutoDataRef t_data, t_copy, t_plain;
    t_data.Give(MakeSharing("one two one", &t_copy));
    t_plain.Give(MakeData("one two one"));
    MCAutoDataRef t_one, t_one_copy, t_two;
    t_one.Give(MakeSharing("one", &t_one_copy));
    t_two.Give(MakeData("two"));

    for (MCDataRef t_in : {*t_data, *t_copy, *t_plain})
    {
        EXPECT_TRUE(MCDataContains(t_in, *t_two));
        EXPECT_FALSE(MCDataBeginsWith(t_in, *t_two));
        EXPECT_FALSE(MCDataEndsWith(t_in, *t_two));
        for (MCDataRef t_what : {*t_one, *t_one_copy})
        {
            EXPECT_TRUE(MCDataContains(t_in, t_what));
            EXPECT_TRUE(MCDataBeginsWith(t_in, t_what));
            EXPECT_TRUE(MCDataEndsWith(t_in, t_what));

            uindex_t t_index;
            ASSERT_TRUE(MCDataFirstIndexOf(t_in, t_what, MCRangeMake(0, 11), t_index));
            EXPECT_EQ(0u, t_index);
            ASSERT_TRUE(MCDataFirstIndexOf(t_in, t_what, MCRangeMake(1, 10), t_index));
            EXPECT_EQ(7u, t_index);
            ASSERT_TRUE(MCDataLastIndexOf(t_in, t_what, MCRangeMake(0, 11), t_index));
            EXPECT_EQ(8u, t_index);
        }
    }

    // Two that are equal have the same hash, as in a set of unique values
    EXPECT_TRUE(MCDataIsEqualTo(*t_data, *t_plain));
    EXPECT_EQ(MCValueHash(*t_plain), MCValueHash(*t_data));
    EXPECT_EQ(MCValueHash(*t_plain), MCValueHash(*t_copy));
}

TEST(data, the_first_place_is_looked_for_in_the_range_only)
{
    MCAutoDataRef t_data, t_needle;
    t_data.Give(MakeData("aabbaabb"));
    t_needle.Give(MakeData("bb"));

    uindex_t t_index;
    // (all of it has to be in the range)
    EXPECT_FALSE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(0, 2), t_index));
    EXPECT_FALSE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(0, 3), t_index));
    EXPECT_FALSE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(3, 4), t_index));
    ASSERT_TRUE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(0, 4), t_index));
    EXPECT_EQ(2u, t_index);
    ASSERT_TRUE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(3, 5), t_index));
    EXPECT_EQ(3u, t_index);
    ASSERT_TRUE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(3, UINDEX_MAX), t_index));
    EXPECT_EQ(3u, t_index);
    EXPECT_FALSE(MCDataFirstIndexOf(*t_data, *t_needle, MCRangeMake(9, 5), t_index));
    EXPECT_FALSE(MCDataFirstIndexOf(*t_data, kMCEmptyData, MCRangeMake(0, 8), t_index));
}

TEST(data, can_be_put_into_itself_while_it_is_shared)
{
    for (int t_how = 0; t_how < 4; t_how++)
    {
        SCOPED_TRACE(t_how);
        MCAutoDataRef t_data, t_copy;
        t_data.Give(MakeSharing("abc", &t_copy));
        ASSERT_TRUE(*t_data != nullptr);
        switch (t_how)
        {
        case 0:
            ASSERT_TRUE(MCDataAppend(*t_data, *t_data));
            break;
        case 1:
            ASSERT_TRUE(MCDataPrepend(*t_data, *t_data));
            break;
        case 2:
            ASSERT_TRUE(MCDataInsert(*t_data, 1, *t_data));
            break;
        default:
            ASSERT_TRUE(MCDataReplace(*t_data, MCRangeMake(1, 1), *t_data));
            break;
        }
        MCAutoDataRef t_expected;
        t_expected.Give(MakeData(t_how < 2 ? "abcabc" : t_how == 2 ? "aabcbc" : "aabcc"));
        EXPECT_TRUE(MCDataIsEqualTo(*t_data, *t_expected));
        MCAutoDataRef t_before;
        t_before.Give(MakeData("abc"));
        EXPECT_TRUE(MCDataIsEqualTo(*t_copy, *t_before));
    }
}

TEST(data, new_data_with_room_is_empty)
{
    MCAutoDataRef t_data;
    ASSERT_TRUE(MCDataCreateMutable(1000, &t_data));
    EXPECT_TRUE(MCDataIsEmpty(*t_data));
    ASSERT_TRUE(MCDataAppendBytes(*t_data, kPiece, 7));
    expect_pieces(*t_data, 1);
}

TEST(data, random_bytes_are_as_many_as_asked_for)
{
    for (size_t t_count : {size_t(0), size_t(1), size_t(33), size_t(5000)})
    {
        MCAutoDataRef t_data, t_other;
        ASSERT_TRUE(MCSRandomData(uindex_t(t_count), &t_data));
        ASSERT_TRUE(MCSRandomData(uindex_t(t_count), &t_other));
        EXPECT_EQ(t_count, MCDataGetLength(*t_data));
        EXPECT_FALSE(MCDataIsMutable(*t_data));
        // (33 equal bytes come once in 2 to the 264th)
        if (t_count >= 33)
            EXPECT_FALSE(MCDataIsEqualTo(*t_data, *t_other));
    }
}
