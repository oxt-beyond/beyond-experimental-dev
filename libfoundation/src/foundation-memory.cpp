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

static std::atomic<void *> s_reserve(nullptr);

std::atomic<bool> __OXTMemoryHasFailed(false);

// Whether there was something to give up. (Any thread can be the one that does it.)
static bool give_up_reserve(void)
{
	void *t_reserve = s_reserve.exchange(nullptr);
	if (t_reserve == nullptr)
		return false;
	__OXTMemoryHasFailed = true;
	free(t_reserve);
	return true;
}

// There is no memory for this block, which is a new one if p_block is nil. A small one gets
// it from the reserve. As realloc, it leaves the old block alone when there is still none.
static void *reallocate_from_reserve(void *p_block, size_t p_size)
{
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
	if (give_up_reserve())
		return;

	// This doesn't know for how much there is no memory. Much of what is made with "new" is
	// small and nobody looks whether it is there. If not even a small block is to be had, it ends
	// here. If one is, a large one was asked for, and who did looks for nil.
	void *t_small = malloc(kOXTMemorySmallBlock);
	if (t_small == nullptr)
		OXTMemoryNoneLeft();
	free(t_small);
	OXTErrorThrowOutOfMemory();
	std::set_new_handler(nullptr);
}

bool OXTMemoryRecover(void)
{
	// (First, so that what another thread finds out after this is not lost)
	__OXTMemoryHasFailed = false;

	if (s_reserve.load() == nullptr)
	{
		void *t_reserve = malloc(kReserveSize);
		if (t_reserve == nullptr)
		{
			__OXTMemoryHasFailed = true;
			return false;
		}
		free(s_reserve.exchange(t_reserve));
	}

	std::set_new_handler(no_memory_for_new);
	return true;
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
	free(s_reserve.exchange(nullptr));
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
		uindex_t t_room;
		t_room = p_new_count;
		if (p_new_count > x_count && p_new_count - x_count < x_count / 2 &&
			x_count / 2 <= UINDEX_MAX - x_count &&
			x_count + x_count / 2 <= SIZE_MAX / p_size)
			t_room = x_count + x_count / 2;

		uindex_t t_count;
		t_count = x_count;
		if (!OXTMemoryResizeArray(t_room, p_size, x_array, t_count))
		{
			// What was asked for can still fit.
			if (t_room == p_new_count)
				return false;
			OXTErrorReset();
			t_room = p_new_count;
			if (!OXTMemoryResizeArray(t_room, p_size, x_array, t_count))
				return false;
		}
		x_room = t_room;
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
