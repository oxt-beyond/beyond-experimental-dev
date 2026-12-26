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

#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

// The bytes of numbers turned round, for every type that MCSwapInt is asked
// for. A type that has no form of its own gets the one that C++ promotes it to:
// a unichar_t, which is a wchar_t on Windows, got the one for 32 bits, and all
// text in UTF-16BE was zeros there.
static_assert(MCSwapInt(uint8_t(0x12)) == 0x12, "8 bits");
static_assert(MCSwapInt(uint16_t(0x1234)) == 0x3412, "16 bits");
static_assert(MCSwapInt(uint32_t(0x12345678)) == 0x78563412, "32 bits");
static_assert(MCSwapInt(uint64_t(0x123456789ABCDEF0)) == 0xF0DEBC9A78563412, "64 bits");
static_assert(MCSwapInt(int8_t(-2)) == -2, "8 bits with a sign");
static_assert(MCSwapInt(int16_t(-2)) == int16_t(0xFEFF), "16 bits with a sign");
static_assert(MCSwapInt(int32_t(-2)) == int32_t(0xFEFFFFFF), "32 bits with a sign");
static_assert(MCSwapInt(int64_t(-2)) == int64_t(0xFEFFFFFFFFFFFFFF), "64 bits with a sign");
static_assert(sizeof(MCSwapInt(unichar_t(0x1234))) == sizeof(unichar_t) &&
              MCSwapInt(unichar_t(0x1234)) == unichar_t(0x3412), "a unichar_t");

namespace {

std::string InHex(const void *p_bytes, size_t p_count)
{
    std::string t_hex;
    for (size_t i = 0; i < p_count; i++)
    {
        static const char kDigits[] = "0123456789ABCDEF";
        byte_t t_byte = static_cast<const byte_t *>(p_bytes)[i];
        if (i > 0)
            t_hex += ' ';
        t_hex += kDigits[t_byte >> 4];
        t_hex += kDigits[t_byte & 15];
    }
    return t_hex;
}

} // anonymous namespace

TEST(byte_order, text_in_every_encoding)
{
    // An "a", an omega, and a smiling face, which is two unichar_t
    static const unichar_t kChars[] = {0x61, 0x3A9, 0xD83D, 0xDE00};
    static const struct { MCStringEncoding encoding; const char *name; const char *bytes; } kEncodings[] =
    {
        {kMCStringEncodingUTF8, "UTF-8", "61 CE A9 F0 9F 98 80"},
        {kMCStringEncodingUTF16LE, "UTF-16LE", "61 00 A9 03 3D D8 00 DE"},
        {kMCStringEncodingUTF16BE, "UTF-16BE", "00 61 03 A9 D8 3D DE 00"},
        {kMCStringEncodingUTF32LE, "UTF-32LE", "61 00 00 00 A9 03 00 00 00 F6 01 00"},
        {kMCStringEncodingUTF32BE, "UTF-32BE", "00 00 00 61 00 00 03 A9 00 01 F6 00"},
    };

    MCAutoStringRef t_text;
    ASSERT_TRUE(MCStringCreateWithChars(kChars, 4, &t_text));
    for (const auto& t_encoding : kEncodings)
    {
        SCOPED_TRACE(t_encoding.name);
        MCAutoDataRef t_data;
        ASSERT_TRUE(MCStringEncode(*t_text, t_encoding.encoding, false, &t_data));
        EXPECT_EQ(InHex(MCDataGetBytePtr(*t_data), MCDataGetLength(*t_data)), t_encoding.bytes);

        MCAutoStringRef t_again;
        ASSERT_TRUE(MCStringDecode(*t_data, t_encoding.encoding, false, &t_again));
        EXPECT_TRUE(MCStringIsEqualTo(*t_text, *t_again, kMCStringOptionCompareExact));
    }

    // Native text, whose chars are bytes in memory, goes the same way
    MCAutoStringRef t_native;
    MCAutoDataRef t_native_data;
    ASSERT_TRUE(MCStringCreateWithNativeChars((const char_t *)"ab", 2, &t_native));
    ASSERT_TRUE(MCStringEncode(*t_native, kMCStringEncodingUTF16BE, false, &t_native_data));
    EXPECT_EQ(InHex(MCDataGetBytePtr(*t_native_data), MCDataGetLength(*t_native_data)), "00 61 00 62");
}

// A stream has its numbers with the high byte first. Those with a sign and more
// than 16 bits were written with their last 16 bits turned round, and the rest
// gone: they came back as other numbers.
template <typename T>
static void TestStreamNumbers(bool (*p_write)(MCStreamRef, T), bool (*p_read)(MCStreamRef, T&),
                              const std::vector<T>& p_numbers)
{
    MCAutoValueRefBase<MCStreamRef> t_output;
    ASSERT_TRUE(MCMemoryOutputStreamCreate(&t_output));
    std::string t_expected;
    for (T t_number : p_numbers)
    {
        ASSERT_TRUE(p_write(*t_output, t_number));
        byte_t t_bytes[sizeof(T)];
        for (size_t i = 0; i < sizeof(T); i++)
            t_bytes[i] = byte_t(uint64_t(t_number) >> (8 * (sizeof(T) - 1 - i)));
        t_expected += (t_expected.empty() ? "" : " ") + InHex(t_bytes, sizeof(T));
    }

    void *t_buffer = nullptr;
    size_t t_size = 0;
    ASSERT_TRUE(MCMemoryOutputStreamFinish(*t_output, t_buffer, t_size));
    EXPECT_EQ(InHex(t_buffer, t_size), t_expected);

    MCAutoValueRefBase<MCStreamRef> t_input;
    ASSERT_TRUE(MCMemoryInputStreamCreate(t_buffer, t_size, &t_input));
    for (T t_number : p_numbers)
    {
        T t_again = 0;
        EXPECT_TRUE(p_read(*t_input, t_again));
        EXPECT_EQ(t_again, t_number);
    }
    free(t_buffer);
}

template <typename T>
static std::vector<T> SomeNumbers(void)
{
    return {T(0), T(1), T(-2), T(0x1234), std::numeric_limits<T>::min(), std::numeric_limits<T>::max(),
            T(std::numeric_limits<T>::max() / 3)};
}

TEST(byte_order, numbers_in_a_stream)
{
    TestStreamNumbers<uint8_t>(MCStreamWriteUInt8, MCStreamReadUInt8, SomeNumbers<uint8_t>());
    TestStreamNumbers<uint16_t>(MCStreamWriteUInt16, MCStreamReadUInt16, SomeNumbers<uint16_t>());
    TestStreamNumbers<uint32_t>(MCStreamWriteUInt32, MCStreamReadUInt32, SomeNumbers<uint32_t>());
    TestStreamNumbers<uint64_t>(MCStreamWriteUInt64, MCStreamReadUInt64, SomeNumbers<uint64_t>());
    TestStreamNumbers<int8_t>(MCStreamWriteInt8, MCStreamReadInt8, SomeNumbers<int8_t>());
    TestStreamNumbers<int16_t>(MCStreamWriteInt16, MCStreamReadInt16, SomeNumbers<int16_t>());
    TestStreamNumbers<int32_t>(MCStreamWriteInt32, MCStreamReadInt32, SomeNumbers<int32_t>());
    TestStreamNumbers<int64_t>(MCStreamWriteInt64, MCStreamReadInt64, SomeNumbers<int64_t>());
}
