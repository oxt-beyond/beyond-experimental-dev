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

#include "prefix.h"

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <pthread.h>
#endif

#include "globdefs.h"
#include "oxtutility.h"

#include "callstack.h"

#if defined(__EMSCRIPTEN__)
// (what the linker calls the two ends of it)
extern "C"
{
	extern const char __stack_low;
	extern const char __stack_high;
}
#endif

////////////////////////////////////////////////////////////////////////////////

static const uint32_t kRecursionLimit = 400000;
static const uint32_t kStackSize = 8 * 1024 * 1024;

// MW-2010-10-14: This constant is the amount of 'extra' stack space ensured to be present
//   after a recursionlimit check has failed.
static const uint32_t kLeftByLimit = 65536;

// What there is to be on the stack for the functions that the one which stops calls,
//   and those that made it stop. On Windows a script can ask for a stack that is not much
//   larger than this. An eighth of it is left then, but never less than the second number:
//   Windows ends a program that comes to the last 16 KB of its stack.
static const size_t kLeftForTheRest = 131072;
static const size_t kLeftForTheRestAtLeast = 49152;

static const char *s_bottom = nil;
// (the lowest address it can have, or nil when that is not known)
static const char *s_end = nil;
// (and how large it is then, and the thread it is of)
static size_t s_known_size = 0;
static uintptr_t s_known_thread = 0;
static size_t s_left_for_the_rest = 0;
#if !defined(__EMSCRIPTEN__)
const char *g_call_stack_last_part = nil;
#endif
static uint32_t s_recursion_limit = kRecursionLimit;
static bool s_limited = true;

static uint32_t s_size = kStackSize;
static uint32_t s_next_size = kStackSize;

////////////////////////////////////////////////////////////////////////////////

// (A message that goes without the limit can take half of what is left for the rest, or a
// third of the least that is: the debugger has one when handlers went as deep as they may)
static size_t left_for_the_rest(void)
{
	return s_limited ? s_left_for_the_rest :
		OXTMax(s_left_for_the_rest / 2, kLeftForTheRestAtLeast / 3 * 2);
}

static void set_limited(bool p_limited)
{
	s_limited = p_limited;
#if !defined(__EMSCRIPTEN__)
	g_call_stack_last_part = s_end != nil ? s_end + left_for_the_rest() : nil;
#endif
}

// (When it is not known where the stack ends, there is more than that left. And what is on
// another stack, below this one or above it, is further away from the end.)
static bool has_less_than(size_t p_bytes, void *p_here)
{
	return s_end != nil && size_t(static_cast<const char *>(p_here) - s_end) < p_bytes;
}

void OXTCallStackInitialize(void)
{
	s_recursion_limit = kRecursionLimit;
	set_limited(true);
}

// Where the stack that p_here is on ends, as the system has it, and how large it is. (A
// stack that a program makes itself is not one that the system knows of.)
static const char *find_end(const char *p_here, size_t& r_size)
{
	const char *t_end = nil;
	size_t t_size = 0;

#if defined(_WIN32)
	// (each stack is reserved by itself, a fiber's too)
	MEMORY_BASIC_INFORMATION t_info;
	if (VirtualQuery(p_here, &t_info, sizeof(t_info)) != 0)
	{
		t_end = static_cast<const char *>(t_info . AllocationBase);
		t_size = static_cast<const char *>(t_info . BaseAddress) + t_info . RegionSize - t_end;
	}
#elif defined(__EMSCRIPTEN__)
	// (This one is in the page's memory. The browser's own is the one that is full first
	// in most browsers: OXTEmscriptenIsCallStackFull knows of that)
	t_end = &__stack_low;
	t_size = reinterpret_cast<uintptr_t>(&__stack_high) - reinterpret_cast<uintptr_t>(t_end);
#elif defined(__APPLE__)
	t_size = pthread_get_stacksize_np(pthread_self());
	t_end = static_cast<const char *>(pthread_get_stackaddr_np(pthread_self())) - t_size;
#else
	pthread_attr_t t_attributes;
	if (pthread_getattr_np(pthread_self(), &t_attributes) == 0)
	{
		void *t_lowest;
		if (pthread_attr_getstack(&t_attributes, &t_lowest, &t_size) == 0)
			t_end = static_cast<const char *>(t_lowest);
		pthread_attr_destroy(&t_attributes);
	}
#endif

	if (t_end == nil || p_here < t_end || size_t(p_here - t_end) >= t_size)
		t_end = nil, t_size = 0;
	r_size = t_size;
	return t_end;
}

// (only to see whether it is the same one)
static uintptr_t this_thread(void)
{
#if defined(_WIN32)
	return GetCurrentThreadId();
#elif defined(__EMSCRIPTEN__)
	return 0;
#else
	return (uintptr_t)pthread_self();
#endif
}

void OXTCallStackBegin(void *p_here)
{
	s_bottom = static_cast<const char *>(p_here);
	s_end = find_end(s_bottom, s_known_size);
	s_known_thread = this_thread();
	s_left_for_the_rest = OXTMin(kLeftForTheRest, OXTMax(kLeftForTheRestAtLeast, s_known_size / 8));
	set_limited(s_limited);
}

void OXTCallStackBeginAgain(void *p_here)
{
	// (when the end is not known, the size is 0)
	const char *t_here = static_cast<const char *>(p_here);
	if (t_here >= s_end && size_t(t_here - s_end) < s_known_size &&
		this_thread() == s_known_thread)
		s_bottom = t_here;
	else
		OXTCallStackBegin(p_here);
}

uint32_t OXTCallStackGetTaken(void *p_here)
{
	return OXTU_abs(int4(s_bottom - static_cast<const char *>(p_here)));
}

bool OXTHandlersAreTooDeep(void *p_here)
{
	if (s_limited && OXTCallStackGetTaken(p_here) > s_recursion_limit)
		return true;
#if defined(__EMSCRIPTEN__)
	if (s_limited && OXTEmscriptenIsCallStackFull(p_here, false))
		return true;
#endif
	// (An eighth sooner than what is in a handler, so that one which calls itself in a
	// value() stops as others do, and not because its value() cannot be read.)
	return has_less_than(left_for_the_rest() + left_for_the_rest() / 8, p_here);
}

bool OXTCallStackIsNearlyFull(void *p_here)
{
	if (has_less_than(left_for_the_rest(), p_here))
		return true;
#if defined(__EMSCRIPTEN__)
	return OXTEmscriptenIsCallStackFull(p_here, true);
#else
	return false;
#endif
}

uint32_t OXTCallStackGetRecursionLimit(void)
{
	return s_recursion_limit;
}

void OXTCallStackSetRecursionLimit(uint32_t p_limit, void *p_here)
{
	// (three times what is taken where a script sets it)
	uint32_t t_least = OXTCallStackGetTaken(p_here) * 3;
#ifdef _WINDOWS
	t_least = OXTMax(t_least, kLeftByLimit);
	s_recursion_limit = OXTMin(OXTMax(p_limit, t_least), s_size - kLeftByLimit);
#else
	s_recursion_limit = OXTMax(p_limit, t_least);
#endif
}

OXTNoRecursionLimit::OXTNoRecursionLimit(void)
	: m_was_limited(s_limited)
{
	set_limited(false);
}

OXTNoRecursionLimit::~OXTNoRecursionLimit(void)
{
	set_limited(m_was_limited);
}

////////////////////////////////////////////////////////////////////////////////

uint32_t OXTCallStackGetSize(void)
{
	return s_size;
}

uint32_t OXTCallStackGetNextSize(void)
{
	return s_next_size;
}

void OXTCallStackSetNextSize(uint32_t p_size)
{
	s_next_size = p_size;
}

void OXTCallStackSetSize(uint32_t p_size)
{
	s_size = s_next_size = p_size;
	s_recursion_limit = OXTMin(s_recursion_limit, s_size - kLeftByLimit);
}

////////////////////////////////////////////////////////////////////////////////
