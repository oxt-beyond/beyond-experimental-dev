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

#include <foundation.h>
#include <foundation-stdlib.h>

#include "foundation-private.h"

#include <atomic>
#include <new>

#if defined(__WINDOWS__)
#   include <Windows.h>
#elif defined(__ANDROID__)
#   include <android/log.h>
#elif defined(__GLIBC__)
#   include <malloc.h>
#endif

// What a program of ours does when there is no memory left is written down in
// docs/development/memory-and-failures.md.

////////////////////////////////////////////////////////////////////////////////

bool OXTMemoryIsWatched(void)
{
#if defined(__SANITIZE_ADDRESS__) || __has_feature(address_sanitizer)
	return true;
#elif defined(__linux__)
	// memcheck has the program load a library with its own malloc and free
	const char *t_preload = getenv("LD_PRELOAD");
	return t_preload != nil && strstr(t_preload, "vgpreload_memcheck") != nil;
#else
	return false;
#endif
}

////////////////////////////////////////////////////////////////////////////////

// The reserve: memory that nothing uses, kept for when there is none left.
//
// A large block that there is no memory for is an everyday failure: a script asks for
// more than there is, and is told so. Without memory for a small one, next to nothing
// works any more, telling the script neither. So the small ones get what is kept here.
// It lasts for some ten thousand of them, which is plenty for the statement of a script to
// come to its end, and for the script to hear of it and to let go of what it can.

#if defined(__EMSCRIPTEN__)
static const size_t kReserveSize = 1024 * 1024;
#else
static const size_t kReserveSize = 4 * 1024 * 1024;
#endif

// It is one block, or several of which each has the place of the one before it. After a failure there
// is often enough for a reserve again, but not in one piece: it is between what is in use.
static std::atomic<void **> s_reserve(nullptr);

std::atomic<bool> __OXTMemoryHasFailed(false);

static void give_back_pieces(void **p_pieces)
{
	while (p_pieces != nullptr)
	{
		void **t_before = (void **)*p_pieces;
		free(p_pieces);
		p_pieces = t_before;
	}
}

// Whether there was something to give up. (Any thread can be the one that does it.)
static bool give_up_reserve(void)
{
	void **t_reserve = s_reserve.exchange(nullptr);
	if (t_reserve == nullptr)
		return false;
	__OXTMemoryHasFailed = true;
	give_back_pieces(t_reserve);
	return true;
}

// Whether a block of this size is to be had now. (A compiler leaves out a malloc that only a free
// comes after, and takes it that it worked, unless something else can look at the block)
static bool is_to_be_had(size_t p_size)
{
	void *volatile t_block = malloc(p_size);
	void *t_had = t_block;
	free(t_had);
	return t_had != nullptr;
}

// Whether it is worth to ask once more for a block that there was no memory for.
//
// The malloc of glibc looks at 10,000 of the blocks that were freed before a request at most, and
// puts those where the next one finds them. So when many thousand small ones were freed together,
// those of a long text, it can say that there is no memory for a larger one while most of it is
// free. Each request gets further. This makes as many as it takes to get to the end, for what
// nobody can have
//
// To count the blocks takes time for each of them, and something that gets larger bit by bit can
// ask for too much each time. So when this was of no use it is done again after some more
// failures, or when all was well in between.
static std::atomic<int32_t> s_failures_to_ignore(0);

static bool look_at_all_freed_blocks(void)
{
#if defined(__GLIBC__)
	if (s_failures_to_ignore.fetch_sub(1, std::memory_order_relaxed) > 0)
		return false;

	static const size_t kBlocksForARequest = 10000;
#   if __GLIBC_PREREQ(2, 33)
	size_t t_blocks = mallinfo2() . ordblks;
#   else
	size_t t_blocks = size_t(mallinfo() . ordblks);
#   endif
	s_failures_to_ignore = int32_t(OXTMin(t_blocks / 64, size_t(INT32_MAX)));
	for (size_t i = 0; i < t_blocks / kBlocksForARequest; i++)
		is_to_be_had(SIZE_MAX / 4);
	return t_blocks >= kBlocksForARequest;
#else
	return false;
#endif
}

// The same request once more, if it is worth it
static void *reallocate_after_look(void *p_block, size_t p_size)
{
	if (!look_at_all_freed_blocks())
		return nullptr;
	void *t_block = realloc(p_block, p_size);
	if (t_block != nullptr)
		s_failures_to_ignore = 0;
	return t_block;
}

// So much memory in blocks that are just small ones, or nil if there is not so much. The first one
// can be larger.
static void **take_pieces(size_t p_size, size_t p_first_piece = kOXTMemorySmallBlock)
{
	void **t_pieces = nullptr;
	size_t t_piece_size = p_first_piece;
	for (size_t t_size = 0; t_size < p_size; t_piece_size = kOXTMemorySmallBlock)
	{
		void **t_piece = (void **)malloc(t_piece_size);
		if (t_piece == nullptr)
			t_piece = (void **)reallocate_after_look(nullptr, t_piece_size);
		if (t_piece == nullptr)
		{
			give_back_pieces(t_pieces);
			return nullptr;
		}
		*t_piece = t_pieces;
		t_pieces = t_piece;
		t_size += t_piece_size;
	}
	return t_pieces;
}

// Whether that is to be had now
static bool are_pieces_to_be_had(size_t p_size, size_t p_first_piece = kOXTMemorySmallBlock)
{
	void **t_pieces = take_pieces(p_size, p_first_piece);
	if (t_pieces == nullptr)
		return OXTErrorThrowOutOfMemory();
	give_back_pieces(t_pieces);
	return true;
}

// There is no memory for this block, which is a new one if p_block is nil. A small one gets
// it from the reserve. As realloc, it leaves the old block alone when there is still none.
static void *reallocate_from_reserve(void *p_block, size_t p_size)
{
	void *t_found = reallocate_after_look(p_block, p_size);
	if (t_found != nullptr)
		return t_found;

	if (p_size > kOXTMemorySmallBlock)
		return nullptr;

	// (It is tried once more when the reserve is gone: another thread can have given it up
	// a moment ago.)
	bool t_had_reserve;
	do
	{
		t_had_reserve = give_up_reserve();
		void *t_block = realloc(p_block, p_size);
		if (t_block != nullptr)
			return t_block;
	}
	while (t_had_reserve);
	return nullptr;
}

// What C++ calls when its operator new has no memory. It tries again after this, as long as
// there is a handler
static void no_memory_for_new(void)
{
	// (There can be enough without the reserve. But whether this was for the same block the last
	// time isn't known here, and with the reserve it goes on for sure.)
	look_at_all_freed_blocks();
	if (give_up_reserve())
		return;

	// This doesn't know for how much there is no memory. Much of what is made with "new" is
	// small and nobody looks whether it is there. If not even a small block is to be had, it ends
	// here. If one is, a large one was asked for, and who did looks for nil.
	if (!is_to_be_had(kOXTMemorySmallBlock))
		OXTMemoryNoneLeft();
	OXTErrorThrowOutOfMemory();
	std::set_new_handler(nullptr);
}

bool OXTMemoryRecover(void)
{
	// (First, so that what another thread finds out after this is not lost)
	__OXTMemoryHasFailed = false;

	if (s_reserve.load() == nullptr)
	{
		void **t_reserve = take_pieces(kReserveSize, kReserveSize);
		if (t_reserve == nullptr)
			t_reserve = take_pieces(kReserveSize);
		if (t_reserve == nullptr)
		{
			__OXTMemoryHasFailed = true;
			return false;
		}
		give_back_pieces(s_reserve.exchange(t_reserve));
	}

	s_failures_to_ignore = 0;
	std::set_new_handler(no_memory_for_new);
	return true;
}

OXT_DLLEXPORT_DEF
bool __OXTMemoryHasRoom(void)
{
	// (When only a large block could not be had, the reserve is still there)
	return s_reserve.load() != nullptr || are_pieces_to_be_had(kReserveSize / 4);
}

OXT_DLLEXPORT_DEF
bool OXTMemoryHasRoomFor(size_t p_size, size_t p_largest)
{
	// (So few have the reserve)
	if (p_size <= kOXTMemorySmallBlock)
		return OXTMemoryHasRoom();

	return are_pieces_to_be_had(p_size, OXTMax(kOXTMemorySmallBlock, p_largest));
}

OXT_DLLEXPORT_DEF
void OXTMemoryNoneLeft(void)
{
	// (Nothing here may need memory.)
	static const char kMessage[] =
			"There is no memory left, and the program cannot go on without it.";
#if defined(__WINDOWS__)
	OutputDebugStringA(kMessage);
#elif defined(__ANDROID__)
	__android_log_write(ANDROID_LOG_FATAL, "revandroid", kMessage);
#endif
	fputs(kMessage, stderr);
	fputc('\n', stderr);
	fflush(stderr);
	abort();
}

bool __OXTMemoryInitialize(void)
{
	return OXTMemoryRecover();
}

void __OXTMemoryFinalize(void)
{
	std::set_new_handler(nullptr);
	give_back_pieces(s_reserve.exchange(nullptr));
	__OXTMemoryHasFailed = false;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTMemoryAllocate(size_t p_size, void*& r_block)
{
	void *t_block;
	t_block = malloc(p_size != 0 ? p_size : 4);
	if (t_block == nil)
		t_block = reallocate_from_reserve(nil, p_size != 0 ? p_size : 4);
	if (t_block != nil)
	{
		r_block = t_block;
		return true;
	}
	return OXTErrorThrowOutOfMemory();
}

OXT_DLLEXPORT_DEF
bool OXTMemoryAllocateCopy(const void *p_block, size_t p_block_size, void*& r_block)
{
	if (OXTMemoryAllocate(p_block_size, r_block))
	{
		OXTMemoryCopy(r_block, p_block, p_block_size);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
bool OXTMemoryReallocate(void *p_block, size_t p_new_size, void*& r_new_block)
{
	void *t_new_block;
	t_new_block = realloc(p_block, p_new_size != 0 ? p_new_size : 4);
	if (t_new_block == nil)
		t_new_block = reallocate_from_reserve(p_block, p_new_size != 0 ? p_new_size : 4);
	if (t_new_block != nil)
	{
		r_new_block = t_new_block;
		return true;
	}
	return OXTErrorThrowOutOfMemory();
}

OXT_DLLEXPORT_DEF
void OXTMemoryDeallocate(void *p_block)
{
	free(p_block);
}

//////////

bool __OXTMemoryGrow(void*& x_block, size_t p_size, uindex_t p_needed, uindex_t p_added, bool p_is_growing, uindex_t& r_count)
{
	// The number of elements goes into an uindex_t, and their size in bytes
	// into a size_t.
	uint64_t t_limit;
	t_limit = OXTMin(uint64_t(UINDEX_MAX), uint64_t(SIZE_MAX / p_size));
	if (p_needed > t_limit)
		return OXTErrorThrowOutOfMemory();

	uint64_t t_count;
	if (p_is_growing && p_added <= p_needed / 8)
	{
		t_count = (uint64_t(p_needed) + p_needed / 8 + 63) & ~uint64_t(63);
		if (t_count <= t_limit)
		{
			void *t_block;
			t_block = realloc(x_block, size_t(t_count * p_size));
			if (t_block != nil)
			{
				x_block = t_block;
				r_count = uindex_t(t_count);
				return true;
			}
			// No memory for the share: there can still be some for what is
			// needed now.
		}
	}

	t_count = OXTMin((uint64_t(p_needed) + 63) & ~uint64_t(63), t_limit);
	if (!OXTMemoryReallocate(x_block, size_t(t_count * p_size), x_block))
		return false;
	r_count = uindex_t(t_count);
	return true;
}

bool __OXTMemoryKeepsRoom(uindex_t p_count, uindex_t p_capacity)
{
	return p_count >= 16384 &&
	       p_capacity >= p_count &&
	       p_capacity - p_count <= p_count / 8 + 64;
}

//////////

OXT_DLLEXPORT_DEF
bool OXTMemoryNew(size_t p_size, void*& r_record)
{
	if (OXTMemoryAllocate(p_size, r_record))
	{
		OXTMemoryClear(r_record, p_size);
		return true;
	}
	return false;
}

OXT_DLLEXPORT_DEF
void OXTMemoryDelete(void *p_record)
{
	OXTMemoryDeallocate(p_record);
}

//////////

// How many bytes these are goes into a size_t. (On a 32-bit system it can be too many.)
static bool is_size_of_array(uindex_t p_count, size_t p_size)
{
	return p_size == 0 || p_count <= SIZE_MAX / p_size;
}

bool OXTMemoryNewArray(uindex_t p_count, size_t p_size, void*& r_array)
{
	if (!is_size_of_array(p_count, p_size))
		return OXTErrorThrowOutOfMemory();
	if (OXTMemoryAllocate(p_count * p_size, r_array))
	{
		OXTMemoryClear(r_array, p_count * p_size);
		return true;
	}
	return false;
}

bool OXTMemoryNewArray(uindex_t p_count, size_t p_size, void*& r_array, uindex_t& r_count)
{
	if (!is_size_of_array(p_count, p_size))
		return OXTErrorThrowOutOfMemory();
	if (OXTMemoryAllocate(p_count * p_size, r_array))
	{
		OXTMemoryClear(r_array, p_count * p_size);
		r_count = p_count;
		return true;
	}
	return false;
}

bool OXTMemoryResizeArray(uindex_t p_new_count, size_t p_size, void*& x_array, uindex_t& x_count)
{
	if (!is_size_of_array(p_new_count, p_size))
		return OXTErrorThrowOutOfMemory();
	if (OXTMemoryReallocate(x_array, p_new_count * p_size, x_array))
	{
		if (p_new_count > x_count)
			OXTMemoryClear(static_cast<char *>(x_array) + x_count * p_size, (p_new_count - x_count) * p_size);
		x_count = p_new_count;
		return true;
	}
	// (A block that is to be smaller does as it is)
	if (x_array != nil && p_new_count <= x_count)
	{
		OXTErrorReset();
		x_count = p_new_count;
		return true;
	}
	return false;
}

bool OXTMemoryExtendArray(uindex_t p_new_count, size_t p_size, void*& x_array, uindex_t& x_count, uindex_t& x_room)
{
	// (An array of no elements is one too, and has a pointer.)
	if (x_array == nil || p_new_count > x_room)
	{
		// Room for half as many more. Where there is no memory for that it is less: who adds one
		// element at a time would ask for too much with each of them otherwise.
		void *t_array = nil;
		uindex_t t_more = p_new_count > x_count ? x_count / 2 : 0;
		for (; t_more > p_new_count - x_count; t_more /= 8)
		{
			if (t_more <= UINDEX_MAX - x_count && x_count + t_more <= SIZE_MAX / p_size)
				t_array = realloc(x_array, (x_count + t_more) * p_size);
			if (t_array != nil)
				break;
		}

		if (t_array != nil)
		{
			OXTMemoryClear(static_cast<char *>(t_array) + x_count * p_size, t_more * p_size);
			x_array = t_array;
			x_room = x_count + t_more;
		}
		else
		{
			// What was asked for can still fit.
			uindex_t t_count;
			t_count = x_count;
			if (!OXTMemoryResizeArray(p_new_count, p_size, x_array, t_count))
				return false;
			x_room = p_new_count;
		}
	}
	x_count = p_new_count;
	return true;
}

void OXTMemoryDeleteArray(void *p_array)
{
	OXTMemoryDeallocate(p_array);
}

////////////////////////////////////////////////////////////////////////////////

/* Securely clear the memory located at dst, using volatile to try to
 * ensure that the compiler doesn't optimise it out. */
OXT_DLLEXPORT
void OXTMemoryClearSecure(byte_t* dst,
                         size_t size)
{
#if defined(__WINDOWS__)
    SecureZeroMemory(dst, size);
#else
    OXTMemoryClear(dst, size);
    /* Add a barrier to prevent the compiler from optimizing the above
     * OXTMemoryClear() call away.  Without this, both clang and GCC
     * will optimise out the memory clear.*/
    __asm__ __volatile__ ( "" : : "r"(dst) : "memory" );
#endif
}

////////////////////////////////////////////////////////////////////////////////
