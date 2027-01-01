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
#include "foundation-unicode.h"
#include "foundation-auto.h"

#include "foundation-private.h"

#define GTEST_COUT std::cerr << "[          ] [ INFO ]"

template<typename T>
void _memory_value_size(const char *p_name)
{
    GTEST_COUT << " sizeof(" << p_name << ") = " << sizeof(T) << std::endl;
}

void _memory_malloc_size(int p_size)
{
    char *t_blocks[16];
    for(int i = 0; i < 16; i++)
        t_blocks[i] = (char *)malloc(p_size);
    GTEST_COUT << " malloc deltas for " << p_size << " =";
    for(int i = 1; i < 16; i++)
        std::cerr << " " << (t_blocks[i] - t_blocks[i - 1]);
    std::cerr << std::endl;
    for(int i = 0; i < 16; i++)
        free(t_blocks[i]);
}

TEST(memory, information)
{
    /* Dump out the struct sizes of the core value types */
    _memory_value_size<__OXTNull>("MCNull");
    _memory_value_size<__OXTBoolean>("MCBoolean");
    _memory_value_size<__OXTNumber>("MCNumber");
    _memory_value_size<__OXTName>("MCName");
    _memory_value_size<__OXTString>("MCString");
    _memory_value_size<__OXTData>("MCData");
    _memory_value_size<__OXTArray>("MCArray");
    _memory_value_size<__OXTList>("MCList");
    _memory_value_size<__OXTSet>("MCSet");
    _memory_value_size<__OXTProperList>("MCProperList");
    
    /* Check the veracity of the malloc implementation with regards small objects */
    _memory_malloc_size(8);
    _memory_malloc_size(16);
    _memory_malloc_size(24);
    _memory_malloc_size(32);
    _memory_malloc_size(48);
    _memory_malloc_size(64);
}

TEST(memory, sizes)
{
#ifdef __32_BIT__
    EXPECT_EQ(sizeof(__OXTNull), 8);
    EXPECT_EQ(sizeof(__OXTBoolean), 8);
    EXPECT_EQ(sizeof(__OXTNumber), 16);
    EXPECT_EQ(sizeof(__OXTName), 24);
    EXPECT_EQ(sizeof(__OXTString), 32);
    EXPECT_EQ(sizeof(__OXTData), 20);
    // (16, before arrays knew how far a key can be from its place)
    EXPECT_EQ(sizeof(__OXTArray), 20);
    EXPECT_EQ(sizeof(__OXTList), 16);
    EXPECT_EQ(sizeof(__OXTSet), 16);
    EXPECT_EQ(sizeof(__OXTProperList), 16);
#else
    EXPECT_EQ(sizeof(__OXTNull), 8);
    EXPECT_EQ(sizeof(__OXTBoolean), 8);
    EXPECT_EQ(sizeof(__OXTNumber), 16);
    EXPECT_EQ(sizeof(__OXTName), 32);
    EXPECT_EQ(sizeof(__OXTString), 32);
    EXPECT_EQ(sizeof(__OXTData), 24);
    EXPECT_EQ(sizeof(__OXTArray), 24);
    EXPECT_EQ(sizeof(__OXTList), 24);
    EXPECT_EQ(sizeof(__OXTSet), 24);
    EXPECT_EQ(sizeof(__OXTProperList), 24);
#endif
}

/* OXT-Beyond: an empty value may have no memory, and no bytes of it are copied or
 * compared. The functions of the C library may not be given a null pointer even for none:
 * with UndefinedBehaviorSanitizer, this fails (tools/ci/foundation_tests.py). */
TEST(memory, no_bytes_need_no_address)
{
    char t_bytes[] = "abc";
    OXTMemoryClear(nil, 0);
    OXTMemoryCopy(nil, nil, 0);
    OXTMemoryCopy(t_bytes, nil, 0);
    OXTMemoryMove(nil, t_bytes, 0);
    OXTMemoryMove(t_bytes, nil, 0);
    EXPECT_STREQ(t_bytes, "abc");
    EXPECT_TRUE(OXTMemoryEqual(nil, nil, 0));
    EXPECT_TRUE(OXTMemoryEqual(t_bytes, nil, 0));
    EXPECT_EQ(OXTMemoryCompare(nil, t_bytes, 0), 0);

    // And with bytes they do what they did
    OXTMemoryCopy(t_bytes, "xy", 2);
    EXPECT_STREQ(t_bytes, "xyc");
    OXTMemoryMove(t_bytes + 1, t_bytes, 2);
    EXPECT_STREQ(t_bytes, "xxy");
    EXPECT_TRUE(OXTMemoryEqual(t_bytes, "xxz", 2));
    EXPECT_FALSE(OXTMemoryEqual(t_bytes, "xxz", 3));
    EXPECT_LT(OXTMemoryCompare(t_bytes, "xxz", 3), 0);
    OXTMemoryClear(t_bytes, 3);
    EXPECT_STREQ(t_bytes, "");
}

/* OXT-Beyond: OXTAutoMallocPointer owns memory from the C heap, as
 * OXTMemoryNew, OXTMemoryNewArray and the string converters give it, and
 * frees it with OXTMemoryDeallocate. OXTAutoPointer<T> frees with delete,
 * which is undefined for that memory; the ASan lane runs with ASan's
 * alloc_dealloc_mismatch check on, so a mismatch fails it. */

TEST(memory, auto_malloc_pointer_starts_empty)
{
    OXTAutoMallocPointer<char> t_none;
    EXPECT_TRUE(*t_none == nullptr);
    EXPECT_FALSE(t_none);
    EXPECT_TRUE(t_none.Get() == nullptr);
    EXPECT_TRUE(t_none.Release() == nullptr);

    /* Freeing nothing is fine */
    t_none.Reset();
    EXPECT_TRUE(*t_none == nullptr);
}

TEST(memory, auto_malloc_pointer_holds_a_converted_string)
{
    OXTAutoMallocPointer<char> t_cstring;
    ASSERT_TRUE(OXTStringConvertToCString(OXTSTR("legacy"), &t_cstring));
    ASSERT_TRUE(t_cstring);
    EXPECT_STREQ(*t_cstring, "legacy");

    /* Reset frees the string and takes the block it is given */
    char *t_block = nullptr;
    ASSERT_TRUE(OXTMemoryNewArray(4, t_block));
    t_cstring.Reset(t_block);
    EXPECT_TRUE(*t_cstring == t_block);

    OXTAutoMallocPointer<char> t_utf8;
    uindex_t t_length = 0;
    ASSERT_TRUE(OXTStringConvertToUTF8(OXTSTR("abc"), &t_utf8, t_length));
    EXPECT_EQ(t_length, 3u);
    EXPECT_STREQ(*t_utf8, "abc");
}

TEST(memory, auto_malloc_pointer_moves_and_gives_up_its_block)
{
    OXTAutoMallocPointer<byte_t> t_first;
    ASSERT_TRUE(OXTMemoryNewArray(16, &t_first));
    byte_t *t_block = *t_first;

    OXTAutoMallocPointer<byte_t> t_second(std::move(t_first));
    EXPECT_TRUE(*t_first == nullptr);
    EXPECT_TRUE(*t_second == t_block);

    OXTAutoMallocPointer<byte_t> t_third;
    t_third = std::move(t_second);
    EXPECT_TRUE(*t_second == nullptr);
    EXPECT_TRUE(*t_third == t_block);

    byte_t *t_taken = nullptr;
    t_third.Take(t_taken);
    EXPECT_TRUE(t_taken == t_block);
    EXPECT_FALSE(t_third);
    OXTMemoryDeleteArray(t_taken);

    byte_t *t_released = nullptr;
    ASSERT_TRUE(OXTMemoryNewArray(8, t_released));
    OXTAutoMallocPointer<byte_t> t_fourth(t_released);
    EXPECT_TRUE(t_fourth.Release() == t_released);
    EXPECT_TRUE(*t_fourth == nullptr);
    OXTMemoryDeleteArray(t_released);
}

struct auto_malloc_pointer_record_t
{
    int count;
    double value;
};

TEST(memory, auto_malloc_pointer_holds_a_record)
{
    OXTAutoMallocPointer<auto_malloc_pointer_record_t> t_record;
    ASSERT_TRUE(OXTMemoryNew(&t_record));

    /* OXTMemoryNew clears what it gives */
    EXPECT_EQ(t_record->count, 0);
    t_record->value = 2.5;
    EXPECT_EQ((*t_record)->value, 2.5);
}

// OXT-Beyond: a freed value waits in a pool for the next one of its type, and
// while it waits its memory is still the program's. So a tool that looks for
// uses of freed memory could see none of a value: with one, no pool takes any.
TEST(memory, freed_values_are_kept_unless_the_memory_is_watched)
{
    OXTNumberRef t_number;
    ASSERT_TRUE(OXTNumberCreateWithReal(1.5, t_number));
    const void *t_freed = t_number;
    OXTValueRelease(t_number);

    ASSERT_TRUE(OXTNumberCreateWithReal(2.5, t_number));
    EXPECT_EQ(t_number == t_freed, !OXTMemoryIsWatched());
    OXTValueRelease(t_number);
}

#ifdef __SANITIZE_ADDRESS__
TEST(memory, a_use_of_a_freed_value_is_seen)
{
    OXTNumberRef t_number;
    ASSERT_TRUE(OXTNumberCreateWithReal(1.5, t_number));
    OXTValueRelease(t_number);
    EXPECT_DEATH(OXTNumberFetchAsReal(t_number), "heap-use-after-free");
}
#endif
