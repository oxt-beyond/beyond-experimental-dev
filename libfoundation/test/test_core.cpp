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

// The number is read from memory and its integer written there, so that it is the processor
// that makes it while this runs, and not the compiler before
template <typename Integer, typename Real> static Integer Made(Real p_number)
{
    volatile Real t_number = p_number;
    volatile Integer t_integer = OXTRealToInteger<Integer>(t_number);
    return t_integer;
}

// The same by a cast. C++ leaves open what this gives when the number does not fit, and here
// that is what is asked
#if defined(__GNUC__)
#define CAST_IS_MEANT __attribute__((no_sanitize("undefined"), no_sanitize("float-cast-overflow")))
#else
#define CAST_IS_MEANT
#endif
template <typename Integer, typename Real> CAST_IS_MEANT static Integer Cast(Real p_number)
{
    volatile Real t_number = p_number;
    volatile Integer t_integer = (Integer)t_number;
    return t_integer;
}

// A number that does not fit gives what it always gave on this system
TEST(core, real_numbers_made_integers)
{
    // Whatever fits is what the cast gives
    EXPECT_EQ(Made<int32_t>(2147483647.9), INT32_MAX);
    EXPECT_EQ(Made<int32_t>(-2147483648.0), INT32_MIN);
    EXPECT_EQ(Made<int32_t>(-1.9), -1);
    EXPECT_EQ(Made<int32_t>(-0.0), 0);
    EXPECT_EQ(Made<uint32_t>(4294967295.5), UINT32_MAX);
    EXPECT_EQ(Made<uint32_t>(-0.9), 0u);
    EXPECT_EQ(Made<int64_t>(-9223372036854775808.0), INT64_MIN);
    EXPECT_EQ(Made<int64_t>(9007199254740993.0), 9007199254740992);
    EXPECT_EQ(Made<uint64_t>(9223372036854775808.0), 9223372036854775808u);
    EXPECT_EQ(Made<int32_t>(7.9f), 7);

#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
    const bool t_intel = true;
#else
    const bool t_intel = false;
#endif
    // 32-bit Linux uses an older part of the processor for these, which knows integers of 16
    // bits with a sign, too
#if defined(__i386__) && defined(__GNUC__) && !defined(__SSE2_MATH__)
    const bool t_old = true;
#else
    const bool t_old = false;
#endif

    // A smaller integer gets the last bits of one that the processor knows
    EXPECT_EQ(Made<int16_t>(-32768.9), INT16_MIN);
    EXPECT_EQ(Made<int16_t>(32767.9), INT16_MAX);
    EXPECT_EQ(Made<int16_t>(40000.0), t_old ? INT16_MIN : -25536);
    EXPECT_EQ(Made<int16_t>(-40000.0), t_old ? INT16_MIN : 25536);
    EXPECT_EQ(Made<uint16_t>(65536.5), 0u);
    EXPECT_EQ(Made<uint16_t>(70000.0), 4464u);
    EXPECT_EQ(Made<uint16_t>(2147483647.0), 65535u);
    EXPECT_EQ(Made<int8_t>(200.0), -56);
    EXPECT_EQ(Made<uint8_t>(300.0), 44u);
    EXPECT_EQ(Made<uint8_t>(70000.0), t_old ? 0u : 112u);

    // What is further away is the smallest integer on an Intel processor, and the nearest on
    // the others
    const double t_endless = std::numeric_limits<double>::infinity();
    for (double t_far : {2147483648.0, 1e300, t_endless})
    {
        EXPECT_EQ(Made<int32_t>(t_far), t_intel ? INT32_MIN : INT32_MAX) << t_far;
        EXPECT_EQ(Made<int16_t>(t_far), t_old ? INT16_MIN : t_intel ? 0 : -1) << t_far;
        EXPECT_EQ(Made<int32_t>(-1.0 - t_far), INT32_MIN) << t_far;
        EXPECT_EQ(Made<int16_t>(-1.0 - t_far), t_old ? INT16_MIN : 0) << t_far;
    }

    const double t_none = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(Made<int32_t>(t_none), t_intel ? INT32_MIN : 0);
    EXPECT_EQ(Made<int16_t>(t_none), t_old ? INT16_MIN : 0);
}

template <typename Integer, typename Real> static void ExpectAsCast(const char *p_what, Real p_number)
{
    EXPECT_EQ(Made<Integer>(p_number), Cast<Integer>(p_number)) << p_what << " of " << p_number;
}

template <typename Real> static void ExpectAllAsCast()
{
    const Real t_endless = std::numeric_limits<Real>::infinity();
    for (double t_start : {0.0, 127.0, 255.0, 32767.0, 65535.0, 2147483647.0, 4294967295.0, 9.2233720368547748e18, 1.8446744073709552e19, 1e25})
        for (double t_step : {0.0, 0.4, 0.5, 1.0, 1.7, 300.0, 70000.0, 3e9, 4294967296.0, 1e19, 1e22, 1e38})
            for (double t_sign : {1.0, -1.0})
                for (Real t_number : {(Real)(t_sign * (t_start + t_step)), (Real)(t_sign * t_endless), std::numeric_limits<Real>::quiet_NaN()})
                {
                    ExpectAsCast<int8_t>("int8_t", t_number);
                    ExpectAsCast<uint8_t>("uint8_t", t_number);
                    ExpectAsCast<int16_t>("int16_t", t_number);
                    ExpectAsCast<uint16_t>("uint16_t", t_number);
                    ExpectAsCast<int32_t>("int32_t", t_number);
                    ExpectAsCast<uint32_t>("uint32_t", t_number);
                    ExpectAsCast<int64_t>("int64_t", t_number);
                    ExpectAsCast<uint64_t>("uint64_t", t_number);
                }
}

// The engine cast these numbers up to 0.2.10, so this is what scripts got. (Should a new
// compiler make something else of them one day, it is this test that has to go, and not
// what OXTRealToInteger gives.)
TEST(core, real_numbers_made_integers_as_the_cast_does)
{
    ExpectAllAsCast<double>();
    ExpectAllAsCast<float>();
}
