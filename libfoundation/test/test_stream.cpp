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


// Streams of bytes in memory (MCStreamRef), which a compiled extension is read
// from. What numbers look like in them is in test_byte-order.cpp.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

#include <stdint.h>
#include <string.h>

#include <string>

TEST(stream, reads_no_more_than_there_is)
{
    MCAutoValueRefBase<MCStreamRef> t_stream;
    ASSERT_TRUE(MCMemoryInputStreamCreate("abcdef", 6, &t_stream));
    EXPECT_TRUE(MCStreamIsReadable(*t_stream));
    EXPECT_FALSE(MCStreamIsWritable(*t_stream));

    char t_bytes[8] = {};
    size_t t_available;
    ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 2));
    EXPECT_EQ(0, memcmp(t_bytes, "ab", 2));
    ASSERT_TRUE(MCStreamGetAvailableForRead(*t_stream, t_available));
    EXPECT_EQ(4u, t_available);
    EXPECT_FALSE(MCStreamRead(*t_stream, t_bytes, 5));
    EXPECT_FALSE(MCStreamSkip(*t_stream, 5));
    ASSERT_TRUE(MCStreamMark(*t_stream, 10));
    ASSERT_TRUE(MCStreamSkip(*t_stream, 3));
    ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 1));
    EXPECT_EQ('f', t_bytes[0]);
    EXPECT_FALSE(MCStreamRead(*t_stream, t_bytes, 1));
    ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 0));
    ASSERT_TRUE(MCStreamReset(*t_stream));
    ASSERT_TRUE(MCStreamRead(*t_stream, t_bytes, 4));
    EXPECT_EQ(0, memcmp(t_bytes, "cdef", 4));
}

TEST(stream, goes_to_no_place_behind_the_end)
{
    MCAutoValueRefBase<MCStreamRef> t_stream;
    ASSERT_TRUE(MCMemoryInputStreamCreate("abcdef", 6, &t_stream));
    char t_byte = 0;
    filepos_t t_position;
    ASSERT_TRUE(MCStreamSeek(*t_stream, 4));
    for (filepos_t t_wrong : {filepos_t(7), filepos_t(1) << 40, filepos_t(INT64_MAX), filepos_t(-1), filepos_t(INT64_MIN)})
        EXPECT_FALSE(MCStreamSeek(*t_stream, t_wrong)) << t_wrong;
    ASSERT_TRUE(MCStreamTell(*t_stream, t_position));
    EXPECT_EQ(4, t_position);
    ASSERT_TRUE(MCStreamRead(*t_stream, &t_byte, 1));
    EXPECT_EQ('e', t_byte);

    ASSERT_TRUE(MCStreamSeek(*t_stream, 6));
    EXPECT_FALSE(MCStreamRead(*t_stream, &t_byte, 1));
    ASSERT_TRUE(MCStreamSeek(*t_stream, 0));
    ASSERT_TRUE(MCStreamRead(*t_stream, &t_byte, 1));
    EXPECT_EQ('a', t_byte);
}

TEST(stream, keeps_what_is_written)
{
    MCAutoValueRefBase<MCStreamRef> t_stream;
    ASSERT_TRUE(MCMemoryOutputStreamCreate(&t_stream));
    EXPECT_FALSE(MCStreamIsReadable(*t_stream));
    EXPECT_TRUE(MCStreamIsWritable(*t_stream));

    // (more than one block of it)
    std::string t_expected;
    for (int i = 0; i < 30000; i++)
    {
        std::string t_piece = std::to_string(i) + ";";
        ASSERT_TRUE(MCStreamWrite(*t_stream, t_piece.data(), t_piece.size()));
        t_expected += t_piece;
    }
    void *t_buffer = nullptr;
    size_t t_size = 0;
    ASSERT_TRUE(MCMemoryOutputStreamFinish(*t_stream, t_buffer, t_size));
    ASSERT_EQ(t_expected.size(), t_size);
    EXPECT_EQ(0, memcmp(t_buffer, t_expected.data(), t_size));
    free(t_buffer);
}

// A value begins with a number for its kind
static MCValueRef ReadValue(const char *p_bytes, size_t p_count)
{
    MCAutoValueRefBase<MCStreamRef> t_stream;
    MCValueRef t_value;
    if (!MCMemoryInputStreamCreate(p_bytes, p_count, &t_stream) ||
        !MCStreamReadValue(*t_stream, t_value))
        return nullptr;
    return t_value;
}

TEST(stream, values)
{
    MCAutoValueRef t_null, t_true, t_false, t_number, t_text, t_name, t_set;
    t_null.Give(ReadValue("\0", 1));
    EXPECT_EQ(kMCNull, *t_null);
    t_true.Give(ReadValue("\1", 1));
    EXPECT_EQ(kMCTrue, *t_true);
    t_false.Give(ReadValue("\2", 1));
    EXPECT_EQ(kMCFalse, *t_false);

    t_number.Give(ReadValue("\3\0\0\1\2", 5));
    ASSERT_TRUE(*t_number != nullptr);
    EXPECT_EQ(258, MCNumberFetchAsInteger((MCNumberRef)*t_number));
    t_text.Give(ReadValue("\4\0\0\0\3abc", 8));
    ASSERT_TRUE(*t_text != nullptr);
    EXPECT_TRUE(MCStringIsEqualToCString((MCStringRef)*t_text, "abc", kMCStringOptionCompareExact));
    t_name.Give(ReadValue("\5\0\0\0\3abc", 8));
    ASSERT_TRUE(*t_name != nullptr);
    EXPECT_TRUE(MCNameIsEqualToCaseless((MCNameRef)*t_name, MCNAME("abc")));

    // Numbers 0, 9 and 33
    t_set.Give(ReadValue("\6\0\0\0\2\0\0\2\1\0\0\0\2", 13));
    ASSERT_TRUE(*t_set != nullptr);
    for (uindex_t i = 0; i < 70; i++)
        EXPECT_EQ(i == 0 || i == 9 || i == 33, MCSetContainsIndex((MCSetRef)*t_set, i)) << i;

    // What stops in the middle, or is of no kind, is no value
    EXPECT_EQ(nullptr, ReadValue("", 0));
    EXPECT_EQ(nullptr, ReadValue("\3\0\0\1", 4));
    EXPECT_EQ(nullptr, ReadValue("\4\0\0\0\3ab", 7));
    EXPECT_EQ(nullptr, ReadValue("\5\0\0\0\3ab", 7));
    EXPECT_EQ(nullptr, ReadValue("\6\0\0\0\2\0\0\2\1\0\0\0", 12));
    EXPECT_EQ(nullptr, ReadValue("\7\0\0\0\0", 5));
}

TEST(stream, arrays)
{
    static const char kBytes[] = "\0\0\0\2" "\0\0\0\1a" "\3\0\0\0\7" "\0\0\0\2bc" "\4\0\0\0\1x";
    MCAutoValueRefBase<MCStreamRef> t_stream;
    ASSERT_TRUE(MCMemoryInputStreamCreate(kBytes, sizeof(kBytes) - 1, &t_stream));
    MCAutoArrayRef t_array;
    ASSERT_TRUE(MCStreamReadArray(*t_stream, &t_array));
    EXPECT_EQ(2u, MCArrayGetCount(*t_array));
    MCValueRef t_value;
    ASSERT_TRUE(MCArrayFetchValue(*t_array, false, MCNAME("a"), t_value));
    EXPECT_EQ(7, MCNumberFetchAsInteger((MCNumberRef)t_value));
    ASSERT_TRUE(MCArrayFetchValue(*t_array, false, MCNAME("bc"), t_value));
    EXPECT_TRUE(MCStringIsEqualToCString((MCStringRef)t_value, "x", kMCStringOptionCompareExact));

    // One that stops anywhere before its end is none
    for (size_t i = 0; i < sizeof(kBytes) - 1; i++)
    {
        MCAutoValueRefBase<MCStreamRef> t_part;
        ASSERT_TRUE(MCMemoryInputStreamCreate(kBytes, i, &t_part));
        MCAutoArrayRef t_none;
        EXPECT_FALSE(MCStreamReadArray(*t_part, &t_none)) << i;
    }
}
