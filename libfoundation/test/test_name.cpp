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

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

TEST(name, index_equal_string)
{
    static index_t s_test_indicies[] =
    {
        INT32_MIN + 32,
        INT16_MIN,
        INT8_MIN,
        0,
        INT8_MAX,
        INT16_MAX,
        INT32_MAX - 32,
    };
    for(size_t i = 0; i < sizeof(s_test_indicies) / sizeof(s_test_indicies[0]); i++)
    {
        for(int j = -32; j <= 32; j++)
        {
            int64_t t_full_index = s_test_indicies[i] + j;
            index_t t_index = (index_t)t_full_index;
            char_t t_index_str[32];
            snprintf((char *)t_index_str, sizeof(t_index_str), "%lld", (long long)t_full_index);
            
            // fprintf(stderr, "%lld, %d\n", t_full_index, t_index);
            
            OXTNewAutoNameRef t_index_name, t_string_name;
            ASSERT_TRUE(OXTNameCreateWithIndex(t_index, &t_index_name));
            ASSERT_TRUE(OXTNameCreateWithNativeChars(t_index_str, (uindex_t)strlen((char *)t_index_str), &t_string_name));
            // fprintf(stderr, "%s, %s\n", OXTStringGetCString(OXTNameGetString(*t_index_name)), OXTStringGetCString(OXTNameGetString(*t_string_name)));
            ASSERT_EQ(*t_index_name, *t_string_name);
        }
    }
}

// OXT-Beyond: the name of a number of every length, positive and negative,
// reads as the number does. __OXTNameIndexToNativeChars counts the digits,
// then writes them, from one magnitude, which is negated as an unsigned
// value (its old negation of INT32_MIN was undefined behaviour, 2026-12-05).
TEST(name, index_every_length)
{
    int64_t t_power = 1;
    for (int t_digits = 1; t_digits <= 10; t_digits++, t_power *= 10)
    {
        const int64_t t_values[] = { t_power - 1, t_power, t_power + 1 };
        for (int64_t t_value : t_values)
        {
            const int64_t t_signed_values[] = { t_value, -t_value };
            for (int64_t t_signed : t_signed_values)
            {
                if (t_signed > INT32_MAX || t_signed < INT32_MIN)
                    continue;
                char t_chars[32];
                snprintf(t_chars, sizeof(t_chars), "%lld", (long long)t_signed);

                OXTNewAutoNameRef t_name;
                ASSERT_TRUE(OXTNameCreateWithIndex(index_t(t_signed), &t_name));
                EXPECT_TRUE(OXTStringIsEqualToCString(OXTNameGetString(*t_name), t_chars, kOXTStringOptionCompareExact)) << t_chars;
                // and it is found again by the number
                EXPECT_EQ(OXTNameLookupIndex(index_t(t_signed)), *t_name) << t_chars;
            }
        }
    }

    const index_t t_ends[] = { INT32_MIN, INT32_MIN + 1, INT32_MAX };
    for (index_t t_end : t_ends)
    {
        char t_chars[32];
        snprintf(t_chars, sizeof(t_chars), "%d", int(t_end));

        OXTNewAutoNameRef t_name;
        ASSERT_TRUE(OXTNameCreateWithIndex(t_end, &t_name));
        EXPECT_TRUE(OXTStringIsEqualToCString(OXTNameGetString(*t_name), t_chars, kOXTStringOptionCompareExact)) << t_chars;
        EXPECT_EQ(OXTNameLookupIndex(t_end), *t_name) << t_chars;
    }
}

TEST(name, distinct_string)
{
    static constexpr const char *s_test_names[] =
    {
        "foo",
        "bar",
        "baz"
        "foobar",
        "foobaz",
        "foobarbaz",
    };
    static constexpr size_t s_test_name_count = sizeof(s_test_names) / sizeof(s_test_names[0]);
    
    OXTNewAutoNameRef t_names[s_test_name_count];
    for(size_t i = 0; i < s_test_name_count; i++)
    {
        ASSERT_TRUE(OXTNameCreateWithNativeChars((const char_t *)s_test_names[i], (uindex_t)strlen(s_test_names[i]), &t_names[i]));
        for(size_t j = 0; j < i; j++)
            ASSERT_NE(*t_names[i], *t_names[j]);
    }
}

TEST(name, equal_string)
{
    static constexpr const char *s_test_names[] =
    {
        "foo",
        "foo",
        "baz",
        "baz",
        "foobaz",
        "foobaz",
    };
    static constexpr size_t s_test_name_count = sizeof(s_test_names) / sizeof(s_test_names[0]);
    
    OXTNewAutoNameRef t_names[s_test_name_count];
    for(size_t i = 0; i < s_test_name_count; i++)
    {
        ASSERT_TRUE(OXTNameCreateWithNativeChars((const char_t *)s_test_names[i], (uindex_t)strlen(s_test_names[i]), &t_names[i]));
    }
    for(size_t i = 0; i < s_test_name_count / 2; i++)
    {
        ASSERT_EQ(*t_names[i * 2], *t_names[i * 2 + 1]);
    }
}

TEST(name, equiv_string)
{
    static constexpr const char *s_test_names[] =
    {
        "foo",
        "FoO",
        "baz",
        "baZ",
        "fooBaz",
        "Foobaz",
    };
    static constexpr size_t s_test_name_count = sizeof(s_test_names) / sizeof(s_test_names[0]);
    
    OXTNewAutoNameRef t_names[s_test_name_count];
    for(size_t i = 0; i < s_test_name_count; i++)
    {
        ASSERT_TRUE(OXTNameCreateWithNativeChars((const char_t *)s_test_names[i], (uindex_t)strlen(s_test_names[i]), &t_names[i]));
    }
    for(size_t i = 0; i < s_test_name_count / 2; i++)
    {
        fprintf(stderr, "%s, %s\n", OXTStringGetCString(OXTNameGetString(*t_names[i * 2])), OXTStringGetCString(OXTNameGetString(*t_names[i * 2 + 1])));
        ASSERT_TRUE(OXTNameIsEqualToCaseless(*t_names[i * 2], *t_names[i * 2 + 1]));
    }
}

TEST(name, index_kept_range)
//
// The names of 0 to 4095 are kept once made by index (HyperXTalk pull
// request #628): asking again gives the same name, which is the name of the
// number's text, and the edges of the kept range behave as the rest.
//
{
    static const index_t s_indices[] = { 0, 1, 9, 10, 4094, 4095, 4096, 4097, -1, 65536 };
    for (index_t t_index : s_indices)
    {
        OXTNewAutoNameRef t_first, t_second, t_text;
        ASSERT_TRUE(OXTNameCreateWithIndex(t_index, &t_first));
        ASSERT_TRUE(OXTNameCreateWithIndex(t_index, &t_second));
        char t_chars[16];
        snprintf(t_chars, sizeof(t_chars), "%d", (int)t_index);
        OXTAutoStringRef t_string;
        ASSERT_TRUE(OXTStringCreateWithCString(t_chars, &t_string));
        ASSERT_TRUE(OXTNameCreate(*t_string, &t_text));
        EXPECT_EQ(*t_first, *t_second) << t_index;
        EXPECT_EQ(*t_first, *t_text) << t_index;
        EXPECT_TRUE(OXTStringIsEqualToCString(OXTNameGetString(*t_first), t_chars, kOXTStringOptionCompareExact)) << t_index;
    }
}
