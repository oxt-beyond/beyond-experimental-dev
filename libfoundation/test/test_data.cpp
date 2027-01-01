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

#include <string>

// Binary data that something is added to: how its block gets larger
// (__OXTMemoryGrow), and that the bytes are right. The strings' tests of the
// same are in test_string.cpp. Then searching in data that shares its bytes with
// a copy, and putting it into itself.

static const byte_t kPiece[] = { 0, 1, 0xFF, 3, 0x80, 5, 6 };

static void expect_pieces(OXTDataRef p_data, uindex_t p_times)
{
    ASSERT_EQ(7 * p_times, OXTDataGetLength(p_data));
    for (uindex_t i = 0; i < 7 * p_times; i++)
        ASSERT_EQ(kPiece[i % 7], OXTDataGetByteAtIndex(p_data, i)) << i;
}

// Puts p_times kPiece after p_data and returns how often its block became too
// small. With p_look, an immutable copy is made and let go of after each piece.
static uindex_t grow(OXTDataRef p_data, uindex_t p_times, bool p_look, uindex_t& r_copied)
{
    uindex_t t_changes = 0;
    const void *t_block = p_data -> bytes;
    uindex_t t_capacity = p_data -> capacity;
    r_copied = 0;
    for (uindex_t i = 0; i < p_times; i++)
    {
        uindex_t t_length = OXTDataGetLength(p_data);
        if (!OXTDataAppendBytes(p_data, kPiece, 7))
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
            OXTAutoDataRef t_copy;
            EXPECT_TRUE(OXTDataCopy(p_data, &t_copy));
            EXPECT_FALSE(OXTDataIsMutable(*t_copy));
        }
    }
    return t_changes;
}

TEST(data, many_pieces_are_copied_few_times)
{
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateMutable(0, &t_data));
    uindex_t t_copied;
    EXPECT_LT(grow(*t_data, 100000, false, t_copied), 100u);
    EXPECT_LE(t_copied, 9u * 700000);
    EXPECT_LE((*t_data) -> capacity - 700000, 700000u / 8 + 64);
    expect_pieces(*t_data, 100000);
}

TEST(data, looking_at_long_data_takes_no_room)
{
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateMutable(0, &t_data));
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
        OXTAutoDataRef t_data;
        ASSERT_TRUE(OXTDataCreateMutable(0, &t_data));
        uindex_t t_changes = 0;
        const void *t_block = nullptr;
        for (uindex_t i = 0; i < 1024; i++)
        {
            memset(t_piece, i & 0xFF, sizeof(t_piece));
            ASSERT_TRUE(OXTDataAppendBytes(*t_data, t_piece, sizeof(t_piece)));
            if ((*t_data) -> bytes != t_block)
                t_changes++;
            t_block = (*t_data) -> bytes;
            if (t_look != 0)
            {
                OXTAutoDataRef t_copy;
                ASSERT_TRUE(OXTDataCopy(*t_data, &t_copy));
            }
        }
        EXPECT_LT(t_changes, 60u);
        ASSERT_EQ(1024u * 32768, OXTDataGetLength(*t_data));
        for (uindex_t i = 0; i < 1024 * 32768; i += 32767)
            ASSERT_EQ((i / 32768) & 0xFF, OXTDataGetByteAtIndex(*t_data, i)) << i;
    }
}

TEST(data, copies_do_not_share_the_room)
{
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateMutable(0, &t_data));
    uindex_t t_copied;
    grow(*t_data, 10000, false, t_copied);
    while ((*t_data) -> capacity - OXTDataGetLength(*t_data) < 1000)
        ASSERT_TRUE(OXTDataAppendBytes(*t_data, kPiece, 7));
    uindex_t t_times = OXTDataGetLength(*t_data) / 7;

    OXTDataRef t_copy = nullptr;
    ASSERT_TRUE(OXTDataCopy(*t_data, t_copy));
    ASSERT_TRUE(OXTDataAppendBytes(*t_data, (const byte_t *)"xyz", 3));
    ASSERT_EQ(t_times * 7 + 3, OXTDataGetLength(*t_data));
    expect_pieces(t_copy, t_times);

    // The copy has the block now, and the room in it is its own
    OXTAutoDataRef t_other;
    ASSERT_TRUE(OXTDataMutableCopyAndRelease(t_copy, &t_other));
    uindex_t t_more = (*t_other) -> capacity - OXTDataGetLength(*t_other);
    for (uindex_t i = 0; i < t_more; i++)
        ASSERT_TRUE(OXTDataAppendByte(*t_other, 9));
    EXPECT_EQ(9, OXTDataGetByteAtIndex(*t_other, t_times * 7));
    EXPECT_EQ('x', OXTDataGetByteAtIndex(*t_data, t_times * 7));
    EXPECT_EQ('y', OXTDataGetByteAtIndex(*t_data, t_times * 7 + 1));
}

TEST(data, insert_puts_the_bytes_at_their_place)
{
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateMutable(0, &t_data));
    ASSERT_TRUE(OXTDataAppendBytes(*t_data, (const byte_t *)"abcdef", 6));
    ASSERT_TRUE(OXTDataInsertBytes(*t_data, 2, (const byte_t *)"XYZ", 3));
    ASSERT_EQ(9u, OXTDataGetLength(*t_data));
    EXPECT_EQ(0, memcmp(OXTDataGetBytePtr(*t_data), "abXYZcdef", 9));

    // Also into itself, and at the end
    ASSERT_TRUE(OXTDataInsert(*t_data, 9, *t_data));
    ASSERT_TRUE(OXTDataInsert(*t_data, 1, *t_data));
    ASSERT_EQ(36u, OXTDataGetLength(*t_data));
    EXPECT_EQ(0, memcmp(OXTDataGetBytePtr(*t_data), "aabXYZcdefabXYZcdefbXYZcdefabXYZcdef", 36));
}

TEST(data, copy_and_release_lets_go_of_the_original)
{
    OXTAutoDataRef t_contents;
    ASSERT_TRUE(OXTDataCreateWithBytes(kPiece, 7, &t_contents));
    ASSERT_EQ(1u, OXTValueGetRetainCount(*t_contents));

    // A mutable copy that nothing was changed in yet has the original's bytes
    OXTDataRef t_mutable = nullptr;
    ASSERT_TRUE(OXTDataMutableCopy(*t_contents, t_mutable));
    ASSERT_EQ(2u, OXTValueGetRetainCount(*t_contents));
    OXTDataRef t_copy = nullptr;
    ASSERT_TRUE(OXTDataCopyAndRelease(t_mutable, t_copy));
    EXPECT_EQ(*t_contents, t_copy);
    EXPECT_EQ(2u, OXTValueGetRetainCount(*t_contents));
    OXTValueRelease(t_copy);
    EXPECT_EQ(1u, OXTValueGetRetainCount(*t_contents));

    // One that is referred to twice keeps the other reference
    OXTAutoDataRef t_shared;
    ASSERT_TRUE(OXTDataCreateMutable(0, &t_shared));
    ASSERT_TRUE(OXTDataAppendBytes(*t_shared, kPiece, 7));
    OXTValueRetain(*t_shared);
    ASSERT_TRUE(OXTDataCopyAndRelease(*t_shared, t_copy));
    EXPECT_EQ(1u, OXTValueGetRetainCount(*t_shared));
    expect_pieces(t_copy, 1);
    OXTValueRelease(t_copy);
    expect_pieces(*t_shared, 1);
}

// Data whose bytes are in another one that it shares them with. That is so with
// mutable data that a copy was made of, until one of the two is changed.
static OXTDataRef MakeSharing(const char *p_bytes, OXTDataRef& r_copy)
{
    OXTDataRef t_data;
    if (!OXTDataCreateMutable(0, t_data) ||
        !OXTDataAppendBytes(t_data, (const byte_t *)p_bytes, uindex_t(strlen(p_bytes))) ||
        !OXTDataMutableCopy(t_data, r_copy))
        return nullptr;
    return t_data;
}

static OXTDataRef MakeData(const char *p_bytes)
{
    OXTDataRef t_data;
    if (!OXTDataCreateWithBytes((const byte_t *)p_bytes, uindex_t(strlen(p_bytes)), t_data))
        return nullptr;
    return t_data;
}

TEST(data, bytes_that_are_shared_are_found)
{
    OXTAutoDataRef t_data, t_copy, t_plain;
    t_data.Give(MakeSharing("one two one", &t_copy));
    t_plain.Give(MakeData("one two one"));
    OXTAutoDataRef t_one, t_one_copy, t_two;
    t_one.Give(MakeSharing("one", &t_one_copy));
    t_two.Give(MakeData("two"));

    for (OXTDataRef t_in : {*t_data, *t_copy, *t_plain})
    {
        EXPECT_TRUE(OXTDataContains(t_in, *t_two));
        EXPECT_FALSE(OXTDataBeginsWith(t_in, *t_two));
        EXPECT_FALSE(OXTDataEndsWith(t_in, *t_two));
        for (OXTDataRef t_what : {*t_one, *t_one_copy})
        {
            EXPECT_TRUE(OXTDataContains(t_in, t_what));
            EXPECT_TRUE(OXTDataBeginsWith(t_in, t_what));
            EXPECT_TRUE(OXTDataEndsWith(t_in, t_what));

            uindex_t t_index;
            ASSERT_TRUE(OXTDataFirstIndexOf(t_in, t_what, OXTRangeMake(0, 11), t_index));
            EXPECT_EQ(0u, t_index);
            ASSERT_TRUE(OXTDataFirstIndexOf(t_in, t_what, OXTRangeMake(1, 10), t_index));
            EXPECT_EQ(7u, t_index);
            ASSERT_TRUE(OXTDataLastIndexOf(t_in, t_what, OXTRangeMake(0, 11), t_index));
            EXPECT_EQ(8u, t_index);
        }
    }

    // Two that are equal have the same hash, as in a set of unique values
    EXPECT_TRUE(OXTDataIsEqualTo(*t_data, *t_plain));
    EXPECT_EQ(OXTValueHash(*t_plain), OXTValueHash(*t_data));
    EXPECT_EQ(OXTValueHash(*t_plain), OXTValueHash(*t_copy));
}

TEST(data, the_first_place_is_looked_for_in_the_range_only)
{
    OXTAutoDataRef t_data, t_needle;
    t_data.Give(MakeData("aabbaabb"));
    t_needle.Give(MakeData("bb"));

    uindex_t t_index;
    // (all of it has to be in the range)
    EXPECT_FALSE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(0, 2), t_index));
    EXPECT_FALSE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(0, 3), t_index));
    EXPECT_FALSE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(3, 4), t_index));
    ASSERT_TRUE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(0, 4), t_index));
    EXPECT_EQ(2u, t_index);
    ASSERT_TRUE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(3, 5), t_index));
    EXPECT_EQ(3u, t_index);
    ASSERT_TRUE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(3, UINDEX_MAX), t_index));
    EXPECT_EQ(3u, t_index);
    EXPECT_FALSE(OXTDataFirstIndexOf(*t_data, *t_needle, OXTRangeMake(9, 5), t_index));
    EXPECT_FALSE(OXTDataFirstIndexOf(*t_data, kOXTEmptyData, OXTRangeMake(0, 8), t_index));
}

TEST(data, can_be_put_into_itself_while_it_is_shared)
{
    for (int t_how = 0; t_how < 4; t_how++)
    {
        SCOPED_TRACE(t_how);
        OXTAutoDataRef t_data, t_copy;
        t_data.Give(MakeSharing("abc", &t_copy));
        ASSERT_TRUE(*t_data != nullptr);
        switch (t_how)
        {
        case 0:
            ASSERT_TRUE(OXTDataAppend(*t_data, *t_data));
            break;
        case 1:
            ASSERT_TRUE(OXTDataPrepend(*t_data, *t_data));
            break;
        case 2:
            ASSERT_TRUE(OXTDataInsert(*t_data, 1, *t_data));
            break;
        default:
            ASSERT_TRUE(OXTDataReplace(*t_data, OXTRangeMake(1, 1), *t_data));
            break;
        }
        OXTAutoDataRef t_expected;
        t_expected.Give(MakeData(t_how < 2 ? "abcabc" : t_how == 2 ? "aabcbc" : "aabcc"));
        EXPECT_TRUE(OXTDataIsEqualTo(*t_data, *t_expected));
        OXTAutoDataRef t_before;
        t_before.Give(MakeData("abc"));
        EXPECT_TRUE(OXTDataIsEqualTo(*t_copy, *t_before));
    }
}

TEST(data, new_data_with_room_is_empty)
{
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateMutable(1000, &t_data));
    EXPECT_TRUE(OXTDataIsEmpty(*t_data));
    ASSERT_TRUE(OXTDataAppendBytes(*t_data, kPiece, 7));
    expect_pieces(*t_data, 1);
}

TEST(data, random_bytes_are_as_many_as_asked_for)
{
    for (size_t t_count : {size_t(0), size_t(1), size_t(33), size_t(5000)})
    {
        OXTAutoDataRef t_data, t_other;
        ASSERT_TRUE(OXTSRandomData(uindex_t(t_count), &t_data));
        ASSERT_TRUE(OXTSRandomData(uindex_t(t_count), &t_other));
        EXPECT_EQ(t_count, OXTDataGetLength(*t_data));
        EXPECT_FALSE(OXTDataIsMutable(*t_data));
        // (33 equal bytes come once in 2 to the 264th)
        if (t_count >= 33)
        {
            EXPECT_FALSE(OXTDataIsEqualTo(*t_data, *t_other));
        }
    }
}

// Data that would have more bytes than an uindex_t can say with the new ones in it. Their number came
// out as a small one, the data was made shorter, and the new bytes were copied behind it.
TEST(data, no_more_bytes_than_can_be_counted)
{
	OXTAutoDataRef t_data;
	ASSERT_TRUE(OXTDataCreateMutable(0, &t_data));
	ASSERT_TRUE(OXTDataAppendBytes(*t_data, (const byte_t *)"0123456789", 10));
	static const byte_t kBytes[] = "abcd";
	for (uindex_t t_count : {UINDEX_MAX, UINDEX_MAX - 1, UINDEX_MAX - 8})
	{
		EXPECT_FALSE(OXTDataReplaceBytes(*t_data, OXTRangeMake(1, 1), kBytes, t_count)) << t_count;
		EXPECT_TRUE(OXTErrorIsPending());
		OXTErrorReset();
	}
	EXPECT_EQ(10u, OXTDataGetLength(*t_data));
	EXPECT_EQ(0, memcmp(OXTDataGetBytePtr(*t_data), "0123456789", 10));

	// longer, shorter, as long, and nothing
	ASSERT_TRUE(OXTDataReplaceBytes(*t_data, OXTRangeMake(1, 1), kBytes, 3));
	ASSERT_TRUE(OXTDataReplaceBytes(*t_data, OXTRangeMake(6, 4), kBytes, 2));
	ASSERT_TRUE(OXTDataReplaceBytes(*t_data, OXTRangeMake(9, 1), kBytes, 1));
	ASSERT_TRUE(OXTDataReplaceBytes(*t_data, OXTRangeMake(0, 1), kBytes, 0));
	EXPECT_EQ(std::string("abc23ab8a"), std::string((const char *)OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data)));
}
