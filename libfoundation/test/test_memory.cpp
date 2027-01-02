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

#if defined(__linux__)
#include <signal.h>
#include <sys/resource.h>
#include <unistd.h>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#endif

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

/* OXT-Beyond: the Mac's input methods say "nothing any more" with a text without letters. To a
 * field that is another thing than nil. */
TEST(memory, an_array_of_no_elements_has_an_address)
{
    OXTAutoArray<unichar_t> t_array;
    ASSERT_TRUE(t_array.New(0));
    EXPECT_NE(t_array.Ptr(), nullptr);
    EXPECT_EQ(t_array.Size(), 0u);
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

// OXT-Beyond: what there is when there is no memory left. (docs/development/memory-and-failures.md)

TEST(memory, a_large_block_that_there_is_no_memory_for)
{
    OXTErrorReset();
    ASSERT_TRUE(OXTMemoryRecover());
    EXPECT_FALSE(OXTMemoryHasFailed());

    char *t_block = nullptr;
    EXPECT_FALSE(OXTMemoryAllocate(SIZE_MAX / 2, t_block));
    EXPECT_EQ(t_block, nullptr);
    EXPECT_TRUE(OXTMemoryHasFailed());
    EXPECT_TRUE(OXTErrorIsPending());
    OXTErrorReset();

    // The old block is as it was
    ASSERT_TRUE(OXTMemoryAllocate(100, t_block));
    memset(t_block, 'x', 100);
    char *t_larger = nullptr;
    EXPECT_FALSE(OXTMemoryReallocate(t_block, SIZE_MAX / 2, t_larger));
    EXPECT_EQ(t_larger, nullptr);
    EXPECT_EQ(t_block[0], 'x');
    EXPECT_EQ(t_block[99], 'x');
    OXTMemoryDeallocate(t_block);

    // That was not for want of a reserve, so all is well
    EXPECT_TRUE(OXTMemoryRecover());
    EXPECT_FALSE(OXTMemoryHasFailed());
    OXTErrorReset();
}

TEST(memory, an_array_of_more_bytes_than_there_are)
{
    // (UINDEX_MAX elements are SIZE_MAX bytes or more where a pointer has 32 bits, and they
    // came out as a few)
    void *t_array = nullptr;
    uindex_t t_count = 7;
    size_t t_size = SIZE_MAX / UINDEX_MAX + 1;
    EXPECT_FALSE(OXTMemoryNewArray(UINDEX_MAX, t_size, t_array));
    EXPECT_FALSE(OXTMemoryNewArray(UINDEX_MAX, t_size, t_array, t_count));
    EXPECT_FALSE(OXTMemoryResizeArray(UINDEX_MAX, t_size, t_array, t_count));
    EXPECT_EQ(t_array, nullptr);
    EXPECT_EQ(t_count, 7u);
    EXPECT_TRUE(OXTMemoryRecover());
    OXTErrorReset();
}

#if GTEST_HAS_DEATH_TEST
TEST(memory, the_program_ends_with_a_message)
{
    OXTMust(true);
    EXPECT_DEATH(OXTMust(false), "There is no memory left");
}
#endif

#if defined(__linux__) && !defined(__SANITIZE_ADDRESS__)
// A list of blocks, which itself needs no memory
struct Blocks
{
    struct Block { Block *next; } *first = nullptr;
    int count = 0;

    bool Add(size_t p_size)
    {
        Block *t_block;
        if (!OXTMemoryAllocate(p_size, t_block))
            return false;
        t_block -> next = first;
        first = t_block;
        count++;
        return true;
    }

    void Clear(void)
    {
        while (first != nullptr)
        {
            Block *t_block = first;
            first = t_block -> next;
            OXTMemoryDeallocate(t_block);
        }
        count = 0;
    }
};

// From here on this process gets only a little more memory than it has
static bool limit_memory(size_t p_more = 32 * 1024 * 1024)
{
    unsigned long t_pages = 0;
    FILE *t_file = fopen("/proc/self/statm", "r");
    if (t_file == nullptr)
        return false;
    bool t_is_read = fscanf(t_file, "%lu", &t_pages) == 1;
    fclose(t_file);

    struct rlimit t_limit;
    t_limit . rlim_cur = t_limit . rlim_max = t_pages * sysconf(_SC_PAGESIZE) + p_more;
    return t_is_read && OXTMemoryRecover() && setrlimit(RLIMIT_AS, &t_limit) == 0;
}

// In such a process. Returns 0 if small blocks still get some, from the reserve, and large ones
// get none.
static int use_reserve(void)
{
    if (!limit_memory())
        return 1;

    // A large one doesn't touch it
    Blocks t_blocks;
    while (t_blocks . Add(kOXTMemorySmallBlock + 1))
        ;
    OXTErrorReset();
    if (!OXTMemoryHasFailed() || !OXTMemoryRecover() || OXTMemoryHasFailed())
        return 2;

    // All that there is without it
    while (!OXTMemoryHasFailed())
        if (!t_blocks . Add(kOXTMemorySmallBlock))
            return 3;
    if (OXTErrorIsPending())
        return 4;

    // and with it: this one is the first of many
    Blocks t_more;
    while (t_more . Add(kOXTMemorySmallBlock))
        ;
    if (t_more . count < 50 || !OXTErrorIsPending())
        return 5;
    OXTErrorReset();

    // A reserve needs memory, too
    if (OXTMemoryRecover() || !OXTMemoryHasFailed())
        return 6;
    t_more . Clear();
    t_blocks . Clear();
    if (!OXTMemoryRecover() || OXTMemoryHasFailed())
        return 7;
    return 0;
}

// (Where nothing uses the block, a compiler may leave the "new" out and take it that it gives one. Clang does)
static char *volatile s_new_block;

static bool new_gives(size_t p_size)
{
    s_new_block = new (nothrow) char[p_size];
    return s_new_block != nullptr;
}

// The same for what C++ makes with "new"
static int use_reserve_for_new(void)
{
    if (!limit_memory())
        return 1;

    // Who asks for a large one finds out that there is none, each time
    for (int i = 0; i < 3; i++)
    {
        if (new_gives(256 * 1024 * 1024))
            return 2;
        // (and so does who asks later why a step failed)
        if (!OXTErrorIsOutOfMemoryPending())
            return 7;
        if (i != 1 && !OXTMemoryRecover())
            return 3;
    }

    // A small one is there
    Blocks t_blocks;
    while (!OXTMemoryHasFailed())
    {
        Blocks::Block *t_block = reinterpret_cast<Blocks::Block *>(new (nothrow) char[4096]);
        if (t_block == nullptr)
            return 4;
        t_block -> next = t_blocks . first;
        t_blocks . first = t_block;
    }
    for (int i = 0; i < 500; i++)
        if (!new_gives(4096))
            return 5;

    // and when nothing is left the program ends, instead of giving nil
    while (new_gives(4096))
        ;
    return 6;
}

TEST(memory, small_blocks_have_a_reserve)
{
    EXPECT_EXIT(_exit(use_reserve()), ::testing::ExitedWithCode(0), "");
    EXPECT_EXIT(_exit(use_reserve_for_new()), ::testing::KilledBySignal(SIGABRT), "There is no memory left");
}

// A loop that makes small things goes on as long as there is room for cleaning up
static int stop_while_there_is_room(void)
{
    if (!limit_memory())
        return 1;
    if (!OXTMemoryHasRoom() || !OXTMemoryHasRoomFor(0) || !OXTMemoryHasRoomFor(8 * 1024 * 1024))
        return 2;

    // More than there is. This needs none of the reserve
    if (OXTMemoryHasRoomFor(64 * 1024 * 1024) || !OXTErrorIsOutOfMemoryPending())
        return 3;
    OXTErrorReset();
    if (OXTMemoryHasFailed() && !OXTMemoryRecover())
        return 4;

    Blocks t_blocks;
    while (OXTMemoryHasRoom())
        if (!t_blocks . Add(200))
            return 5;
    if (!OXTErrorIsOutOfMemoryPending() || !OXTMemoryHasFailed())
        return 6;
    OXTErrorReset();
    if (OXTMemoryHasRoomFor(1) || OXTMemoryHasRoomFor(1024 * 1024))
        return 7;
    OXTErrorReset();

    // (a quarter of the reserve, less what can be in pieces too small)
    Blocks t_more;
    while (t_more . count < 3000)
        if (!t_more . Add(200))
            return 8;

    t_blocks . Clear();
    t_more . Clear();
    if (!OXTMemoryHasRoom() || !OXTMemoryHasRoomFor(8 * 1024 * 1024))
        return 9;
    return OXTMemoryRecover() && !OXTMemoryHasFailed() ? 0 : 10;
}

TEST(memory, a_loop_stops_while_there_is_room)
{
    EXPECT_EXIT(_exit(stop_while_there_is_room()), ::testing::ExitedWithCode(0), "");
}

// Many thousand small blocks were freed, and after them the ones that make a large one together.
// (The malloc of glibc looks at some of them for each request, and then says that there is none)
enum class Request { kNew, kLarger, kRoom, kOperatorNew };
static int find_what_was_freed(Request p_request)
{
    void *t_block;
    Blocks t_kept, t_small, t_large;
    if (!OXTMemoryAllocate(100, t_block))
        return 1;
    for (int i = 0; i < 60000; i++)
        if (!t_kept . Add(256) || !t_small . Add(256))
            return 2;
    for (int i = 0; i < 64; i++)
        if (!t_large . Add(16384))
            return 3;
    if (!t_kept . Add(256))
        return 4;

    // and nothing more is to be had from the system
    if (!limit_memory(0))
        return 5;
    Blocks t_rest;
    while (t_rest . Add(kOXTMemorySmallBlock + 1))
        ;
    OXTErrorReset();
    if (!OXTMemoryRecover())
        return 6;

    t_small . Clear();
    t_large . Clear();
    static const size_t kSize = 900000;
    bool t_is_had = false;
    switch (p_request)
    {
        case Request::kNew:
            t_is_had = OXTMemoryAllocate(kSize, t_block);
            break;
        case Request::kLarger:
            t_is_had = OXTMemoryReallocate(t_block, kSize, t_block);
            break;
        case Request::kRoom:
            t_is_had = OXTMemoryHasRoomFor(kSize);
            break;
        case Request::kOperatorNew:
            // (This one takes the reserve too)
            return new (nothrow) char[kSize] != nullptr ? 0 : 7;
    }
    return !t_is_had ? 8 : OXTMemoryHasFailed() ? 9 : 0;
}

TEST(memory, a_large_block_where_many_small_ones_were_freed)
{
    for (Request t_request : { Request::kNew, Request::kLarger, Request::kRoom, Request::kOperatorNew })
        EXPECT_EXIT(_exit(find_what_was_freed(t_request)), ::testing::ExitedWithCode(0), "") << int(t_request);
}

#if defined(__GLIBC__)
// There is memory for many small things, but none of its pieces is large
static int find_a_large_one_among_many(void)
{
    // (A large block can have a place of its own, which the system gets back)
    static const size_t kPieceSize = 1200 * 1024;
    if (mallopt(M_MMAP_THRESHOLD, 16 * 1024 * 1024) == 0)
        return 1;
    // (Each of those that are kept is between two others, as they are made one after the other)
    Blocks t_kept, t_pieces;
    for (int i = 0; i < 12; i++)
        if (!t_pieces . Add(kPieceSize) || !t_kept . Add(kPieceSize))
            return 2;

    if (!limit_memory(0))
        return 3;
    Blocks t_rest;
    while (t_rest . Add(kOXTMemorySmallBlock + 1))
        ;
    OXTErrorReset();
    if (!OXTMemoryRecover())
        return 4;
    t_pieces . Clear();

    static const size_t kSize = 8 * 1024 * 1024;
    if (!OXTMemoryHasRoomFor(kSize) || !OXTMemoryHasRoomFor(kSize, 4096) || !OXTMemoryHasRoomFor(kSize, kPieceSize))
        return 5;
    if (OXTMemoryHasRoomFor(kSize, 3 * kPieceSize) || !OXTErrorIsOutOfMemoryPending())
        return 6;
    return 0;
}

TEST(memory, a_large_block_among_many_small_ones)
{
    EXPECT_EXIT(_exit(find_a_large_one_among_many()), ::testing::ExitedWithCode(0), "");
}

// All the memory that is free is between what is in use, and none of its pieces is large
static int use_what_is_in_between(void)
{
    static const size_t kPieceSize = 96 * 1024;
    if (mallopt(M_MMAP_THRESHOLD, 16 * 1024 * 1024) == 0)
        return 1;
    Blocks t_kept, t_pieces;
    for (int i = 0; i < 100; i++)
        if (!t_pieces . Add(kPieceSize) || !t_kept . Add(kPieceSize))
            return 2;

    // (with what the reserve had)
    if (!limit_memory(0))
        return 3;
    Blocks t_rest;
    while (t_rest . Add(4096))
        ;
    if (OXTMemoryHasRoom() || OXTMemoryRecover())
        return 4;
    OXTErrorReset();

    t_pieces . Clear();
    void *t_large;
    if (OXTMemoryAllocate(1024 * 1024, t_large))
        return 5;
    OXTErrorReset();
    if (!OXTMemoryHasRoom() || !OXTMemoryHasRoomFor(5 * 1024 * 1024))
        return 6;

    // There is enough for a reserve, and it is one
    if (!OXTMemoryRecover() || OXTMemoryHasFailed())
        return 7;
    while (!OXTMemoryHasFailed())
        if (!t_rest . Add(4096))
            return 8;
    for (int i = 0; i < 800; i++)
        if (!t_rest . Add(4096))
            return 9;
    return 0;
}

TEST(memory, a_reserve_in_small_pieces)
{
    EXPECT_EXIT(_exit(use_what_is_in_between()), ::testing::ExitedWithCode(0), "");
}

// An array that gets longer one element at a time, where there is no memory for half as many more,
// and where many thousand blocks were freed: to ask for too much takes its time then
static int extend_array_to_the_end(void)
{
    static const size_t kLength = 24 * 1024 * 1024;
    if (mallopt(M_MMAP_THRESHOLD, 32 * 1024 * 1024) == 0)
        return 1;
    Blocks t_kept, t_freed;
    for (int i = 0; i < 200000; i++)
        if (!t_freed . Add(100) || !t_kept . Add(24))
            return 2;
    if (!limit_memory(kLength))
        return 3;
    t_freed . Clear();

    void *t_array = nil;
    uindex_t t_count = 0, t_room = 0;
    int t_lengths = 0;
    while (OXTMemoryExtendArray(t_count + 1, sizeof(uint64_t), t_array, t_count, t_room))
    {
        static_cast<uint64_t *>(t_array)[t_count - 1] = t_count;
        static uindex_t s_room = 0;
        t_lengths += s_room != t_room;
        s_room = t_room;
    }
    OXTErrorReset();

    // (nearly all that there was, in few steps)
    if (t_count < kLength / 2 / sizeof(uint64_t))
        return 4;
    for (uindex_t i = 0; i < t_count; i++)
        if (static_cast<uint64_t *>(t_array)[i] != i + 1)
            return 5;
    OXTMemoryDeleteArray(t_array);
    return t_lengths < 1000 ? 0 : 6;
}

TEST(memory, an_array_gets_longer_to_the_end)
{
    EXPECT_EXIT(_exit(extend_array_to_the_end()), ::testing::ExitedWithCode(0), "");
}
#endif
#endif
