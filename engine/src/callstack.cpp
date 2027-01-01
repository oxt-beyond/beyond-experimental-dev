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

////////////////////////////////////////////////////////////////////////////////

static const uint32_t kRecursionLimit = 400000;
static const uint32_t kStackSize = 8 * 1024 * 1024;

// MW-2010-10-14: This constant is the amount of 'extra' stack space ensured to be present
//   after a recursionlimit check has failed.
static const uint32_t kLeftByLimit = 65536;

// What there is to be on the stack for the functions that the one which stops calls,
//   and those that made it stop
static const uint32_t kLeftForTheRest = 131072;

static const char *s_bottom = nil;
// (the lowest address it can have, or nil when that is not known)
static const char *s_end = nil;
#if !defined(__EMSCRIPTEN__)
const char *g_call_stack_last_part = nil;
#endif
static uint32_t s_recursion_limit = kRecursionLimit;
static bool s_limited = true;

static uint32_t s_size = kStackSize;
static uint32_t s_next_size = kStackSize;

////////////////////////////////////////////////////////////////////////////////

void OXTCallStackInitialize(void)
{
	s_recursion_limit = kRecursionLimit;
	s_limited = true;
}

// Where the stack that p_here is on ends, as the system has it. (A stack that a
// program makes itself is not one that the system knows of.)
static const char *find_end(const char *p_here)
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
	// OXTEmscriptenIsCallStackFull knows more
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
		return nil;
	return t_end;
}

void OXTCallStackBegin(void *p_here)
{
	s_bottom = static_cast<const char *>(p_here);
	s_end = find_end(s_bottom);
#if !defined(__EMSCRIPTEN__)
	g_call_stack_last_part = s_end != nil ? s_end + kLeftForTheRest : nil;
#endif
}

uint32_t OXTCallStackGetTaken(void *p_here)
{
	return OXTU_abs(int4(s_bottom - static_cast<const char *>(p_here)));
}

bool OXTHandlersAreTooDeep(void *p_here)
{
	if (!s_limited)
		return false;

	uint32_t t_taken = OXTCallStackGetTaken(p_here);
	if (t_taken > s_recursion_limit)
		return true;
#if defined(__EMSCRIPTEN__)
	return OXTEmscriptenIsCallStackFull(t_taken, false);
#else
	return false;
#endif
}

bool OXTCallStackIsNearlyFull(void *p_here)
{
	// (What is on another stack, below this one or above it, is further away)
	if (s_end != nil && size_t(static_cast<const char *>(p_here) - s_end) < kLeftForTheRest)
		return true;
#if defined(__EMSCRIPTEN__)
	return OXTEmscriptenIsCallStackFull(OXTCallStackGetTaken(p_here), true);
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
	s_limited = false;
}

OXTNoRecursionLimit::~OXTNoRecursionLimit(void)
{
	s_limited = m_was_limited;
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
