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
#include "foundation-system.h"

#include <limits>
#if defined(__x86_64__) || defined(_M_X64)
#include <emmintrin.h>
#endif

// libFoundation finalized and initialized again in one process, as the
// engine's C++ tests do around each of their tests (engine/test: path,
// numbertext). OXTFinalize released the empty array, set, data and proper
// list and the pending error but kept pointing at them, and OXTArrayCreate,
// OXTSetCreateWithIndices and OXTDataCreateWithBytes hand out the kept empty
// value while it is not nil: the second OXTInitialize retained a freed
// array (AddressSanitizer: heap-use-after-free in __OXTArrayInitialize,
// 2026-12-05). The tests after this one run on the library as it is made
// again here, which tests the rest of it the same way.
TEST(core, initialize_again)
{
    OXTSFinalize();
    OXTFinalize();
    ASSERT_TRUE(OXTInitialize());
    ASSERT_TRUE(OXTSInitialize());

    EXPECT_FALSE(OXTErrorIsPending());

    OXTArrayRef t_array = nil;
    ASSERT_TRUE(OXTArrayCreate(false, nil, nil, 0, t_array));
    EXPECT_TRUE(OXTArrayIsEmpty(t_array));
    EXPECT_EQ(t_array, kOXTEmptyArray);
    OXTValueRelease(t_array);

    OXTSetRef t_set = nil;
    ASSERT_TRUE(OXTSetCreateWithIndices(nil, 0, t_set));
    EXPECT_TRUE(OXTSetIsEmpty(t_set));
    EXPECT_EQ(t_set, kOXTEmptySet);
    OXTValueRelease(t_set);

    OXTDataRef t_data = nil;
    ASSERT_TRUE(OXTDataCreateWithBytes(nil, 0, t_data));
    EXPECT_EQ(OXTDataGetLength(t_data), 0u);
    EXPECT_EQ(t_data, kOXTEmptyData);
    OXTValueRelease(t_data);

    const byte_t t_byte = 'x';
    ASSERT_TRUE(OXTDataCreateWithBytes(&t_byte, 1, t_data));
    ASSERT_EQ(OXTDataGetLength(t_data), 1u);
    EXPECT_EQ(OXTDataGetByteAtIndex(t_data, 0), t_byte);
    OXTValueRelease(t_data);

    OXTProperListRef t_list = nil;
    ASSERT_TRUE(OXTProperListCreate(nil, 0, t_list));
    EXPECT_TRUE(OXTProperListIsEmpty(t_list));
    OXTValueRelease(t_list);

    OXTStringRef t_string = nil;
    ASSERT_TRUE(OXTStringCreateWithCString("again", t_string));
    EXPECT_TRUE(OXTStringIsEqualToCString(t_string, "again", kOXTStringOptionCompareExact));
    OXTValueRelease(t_string);
}

// The lowest number has no positive one in its own type
TEST(core, absolute_values)
{
    EXPECT_EQ(OXTAbs(int32_t(5)), 5u);
    EXPECT_EQ(OXTAbs(int32_t(-5)), 5u);
    EXPECT_EQ(OXTAbs(int32_t(0)), 0u);
    EXPECT_EQ(OXTAbs(INT32_MAX), 2147483647u);
    EXPECT_EQ(OXTAbs(INT32_MIN), 2147483648u);
    EXPECT_EQ(OXTAbs(int64_t(-5)), 5u);
    EXPECT_EQ(OXTAbs(INT64_MIN), 9223372036854775808u);
}

// A number that does not fit gives what it always gave on this processor
TEST(core, real_numbers_made_integers)
{
    // Whatever fits is what the cast gives
    EXPECT_EQ(OXTRealToInteger<int32_t>(2147483647.9), INT32_MAX);
    EXPECT_EQ(OXTRealToInteger<int32_t>(-2147483648.0), INT32_MIN);
    EXPECT_EQ(OXTRealToInteger<int32_t>(-1.9), -1);
    EXPECT_EQ(OXTRealToInteger<int32_t>(-0.0), 0);
    EXPECT_EQ(OXTRealToInteger<uint32_t>(4294967295.5), UINT32_MAX);
    EXPECT_EQ(OXTRealToInteger<uint32_t>(-0.9), 0u);
    EXPECT_EQ(OXTRealToInteger<int64_t>(-9223372036854775808.0), INT64_MIN);
    EXPECT_EQ(OXTRealToInteger<int64_t>(9007199254740993.0), 9007199254740992);
    EXPECT_EQ(OXTRealToInteger<uint64_t>(9223372036854775808.0), 9223372036854775808u);

    // A smaller integer gets the last bits of one of 32, which has a sign
    EXPECT_EQ(OXTRealToInteger<int16_t>(40000.0), -25536);
    EXPECT_EQ(OXTRealToInteger<int16_t>(-40000.0), 25536);
    EXPECT_EQ(OXTRealToInteger<uint16_t>(-1.0), 65535u);
    EXPECT_EQ(OXTRealToInteger<uint16_t>(65536.5), 0u);
    EXPECT_EQ(OXTRealToInteger<int8_t>(200.0), -56);
    EXPECT_EQ(OXTRealToInteger<uint8_t>(-1.0), 255u);
    EXPECT_EQ(OXTRealToInteger<uint16_t>(2147483647.0), 65535u);

    // What is further away is the smallest integer on an Intel processor, and the nearest on
    // the others
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
    const bool t_intel = true;
#else
    const bool t_intel = false;
#endif
    const double t_endless = std::numeric_limits<double>::infinity();
    for (double t_far : {2147483648.0, 1e300, t_endless})
    {
        EXPECT_EQ(OXTRealToInteger<int32_t>(t_far), t_intel ? INT32_MIN : INT32_MAX) << t_far;
        EXPECT_EQ(OXTRealToInteger<int16_t>(t_far), t_intel ? 0 : -1) << t_far;
        EXPECT_EQ(OXTRealToInteger<int32_t>(-1.0 - t_far), INT32_MIN) << t_far;
        EXPECT_EQ(OXTRealToInteger<int16_t>(-1.0 - t_far), 0) << t_far;
    }
    for (double t_far : {9223372036854775808.0, 1e300, t_endless})
    {
        EXPECT_EQ(OXTRealToInteger<int64_t>(t_far), t_intel ? INT64_MIN : INT64_MAX) << t_far;
        EXPECT_EQ(OXTRealToInteger<int64_t>(-t_far), INT64_MIN) << t_far;
        EXPECT_EQ(OXTRealToInteger<uint32_t>(t_far), t_intel ? 0 : UINT32_MAX) << t_far;
        EXPECT_EQ(OXTRealToInteger<uint32_t>(-t_far), 0u) << t_far;
    }

    // Without a sign it is the last 32 bits of 64 there, and none or all of them here
    EXPECT_EQ(OXTRealToInteger<uint32_t>(-1.0), t_intel ? UINT32_MAX : 0);
    EXPECT_EQ(OXTRealToInteger<uint32_t>(4294967297.0), t_intel ? 1 : UINT32_MAX);

    const double t_none = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(OXTRealToInteger<int32_t>(t_none), t_intel ? INT32_MIN : 0);
    EXPECT_EQ(OXTRealToInteger<int64_t>(t_none), t_intel ? INT64_MIN : 0);
    EXPECT_EQ(OXTRealToInteger<uint32_t>(t_none), 0u);
    EXPECT_EQ(OXTRealToInteger<int16_t>(t_none), 0);
}

#if defined(__x86_64__) || defined(_M_X64) || defined(__aarch64__)
// The processor's own words for it, for which the compiler is not asked
#if defined(__aarch64__)
static int32_t in_32_bits(double p_number)
{
    int32_t t_integer;
    asm("fcvtzs %w0, %d1" : "=r" (t_integer) : "w" (p_number));
    return t_integer;
}
static uint32_t in_32_bits_without_a_sign(double p_number)
{
    uint32_t t_integer;
    asm("fcvtzu %w0, %d1" : "=r" (t_integer) : "w" (p_number));
    return t_integer;
}
static int64_t in_64_bits(double p_number)
{
    int64_t t_integer;
    asm("fcvtzs %x0, %d1" : "=r" (t_integer) : "w" (p_number));
    return t_integer;
}
#else
static int32_t in_32_bits(double p_number)
{
    return _mm_cvttsd_si32(_mm_set_sd(p_number));
}
static int64_t in_64_bits(double p_number)
{
    return _mm_cvttsd_si64(_mm_set_sd(p_number));
}
static uint32_t in_32_bits_without_a_sign(double p_number)
{
    return (uint32_t)in_64_bits(p_number);
}
#endif

TEST(core, real_numbers_made_integers_as_this_processor_does)
{
    const double t_endless = std::numeric_limits<double>::infinity();
    for (double t_start : {0.0, 127.0, 32767.0, 65535.0, 2147483647.0, 4294967295.0, 9.2233720368547748e18, 1e25, t_endless})
        for (double t_step : {0.0, 0.4, 0.5, 1.0, 1.7, 300.0, 4294967296.0, 1e22, -t_endless})
            for (double t_sign : {1.0, -1.0})
            {
                // (Without an end less without an end is no number)
                const double t_number = t_sign * (t_start + t_step);
                EXPECT_EQ(OXTRealToInteger<int8_t>(t_number), (int8_t)in_32_bits(t_number)) << t_number;
                EXPECT_EQ(OXTRealToInteger<uint8_t>(t_number), (uint8_t)in_32_bits(t_number)) << t_number;
                EXPECT_EQ(OXTRealToInteger<int16_t>(t_number), (int16_t)in_32_bits(t_number)) << t_number;
                EXPECT_EQ(OXTRealToInteger<uint16_t>(t_number), (uint16_t)in_32_bits(t_number)) << t_number;
                EXPECT_EQ(OXTRealToInteger<int32_t>(t_number), in_32_bits(t_number)) << t_number;
                EXPECT_EQ(OXTRealToInteger<uint32_t>(t_number), in_32_bits_without_a_sign(t_number)) << t_number;
                EXPECT_EQ(OXTRealToInteger<int64_t>(t_number), in_64_bits(t_number)) << t_number;
            }
}
#endif
