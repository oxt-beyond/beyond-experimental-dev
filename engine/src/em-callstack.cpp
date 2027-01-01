/*                                                                     -*-c++-*-

Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

/* Whether handlers can call each other any deeper in a page.
 *
 * The recursionLimit counts the bytes that the engine's C stack holds. In a
 * page that stack is a part of the engine's memory, and the browser has one
 * more, on which it keeps the variables of every WebAssembly function that
 * is running. Nothing says how large that one is (984 KB in Chrome) or how
 * much of it is left, and most handlers that called themselves without end
 * filled it long before they came to the recursionLimit. The browser then
 * throws an error that takes the engine's functions off its stack without
 * finishing them, and the engine is gone.
 *
 * So the engine tries how much is left before it needs it: a function that
 * takes a known part of the stack calls itself until it has taken as much as
 * is looked for, or until the browser throws that error, which the JavaScript
 * that called it catches (em-async.js). That takes 10 to 100 microseconds,
 * about a hundred times as long as the call of a handler, so it is not done at
 * each: what is found to be left lasts until the C stack has grown by so much
 * that the engine could have used it. */

#include "prefix.h"

#include "em-async.h"
#include "globdefs.h"
#include "callstack.h"

/* ================================================================
 * How much of the browser's stack is left
 * ================================================================ */

/* A call of fill_stack() keeps 480 numbers of 8 bytes for when the next call is
 * done, so whatever a browser makes of it takes 3840 bytes of the stack at
 * least. (Chrome takes 3950.) */
#define EACH_NUMBER(X) \
	HUNDRED(X, 10) HUNDRED(X, 11) HUNDRED(X, 12) HUNDRED(X, 13) \
	TEN(X, 140) TEN(X, 141) TEN(X, 142) TEN(X, 143) \
	TEN(X, 144) TEN(X, 145) TEN(X, 146) TEN(X, 147)
#define HUNDRED(X, N) \
	TEN(X, N##0) TEN(X, N##1) TEN(X, N##2) TEN(X, N##3) TEN(X, N##4) \
	TEN(X, N##5) TEN(X, N##6) TEN(X, N##7) TEN(X, N##8) TEN(X, N##9)
#define TEN(X, N) \
	X(N##0) X(N##1) X(N##2) X(N##3) X(N##4) X(N##5) X(N##6) X(N##7) X(N##8) X(N##9)

static const uint32_t kBytesForACall = 480 * sizeof(uint64_t);

/* How many calls there are. (It is read when the browser has thrown them
 * away, which the compiler does not know of.) */
static volatile uint32_t s_calls = 0;

/* Neither the compiler nor the browser can know what is in these, or do
 * without the numbers: they are used if a call gives s_never. (None does.) */
static volatile uint64_t s_numbers[480];
static volatile uint64_t s_never = UINT64_MAX;

static uint64_t __attribute__((noinline))
fill_stack(uint32_t p_calls, uint32_t p_most_calls)
{
#define READ(N) uint64_t t_##N = s_numbers[N - 1000];
#define USE(N) t_result = (t_result ^ t_##N) + N;

	EACH_NUMBER(READ)

	s_calls = p_calls;

	uint64_t t_result = 0;
	if (p_calls < p_most_calls)
		t_result = fill_stack(p_calls + 1, p_most_calls);

	if (t_result == s_never)
	{
		EACH_NUMBER(USE)
	}

	return t_result;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTEmscriptenAsyncFillStack(uint32_t p_calls)
{
	fill_stack(1, p_calls);
}

/* Returns how much of the stack is left, or p_most_bytes if it is more. */
static uint32_t
bytes_left(uint32_t p_most_bytes)
{
	s_calls = 0;
	OXTEmscriptenAsyncTryStack(p_most_bytes / kBytesForACall + 1);
	return OXTMin(s_calls * kBytesForACall, p_most_bytes);
}

/* ================================================================
 * Whether that is enough
 * ================================================================ */

/* The most that is looked for. (More would take longer, and in Chrome the
 * error would be thrown sooner, which takes the longest.) */
static const uint32_t kBytesEnough = 512 * 1024;

/* What has to be left for a handler to run, for all that the engine does
 * between two handlers: 64 KB, an eighth of what is looked for. (Of 30 commands
 * and functions in the last handler that could run in Chrome, opening a stack
 * took the most: three quarters.)
 *
 * An iPhone gives a page so little that this would be half of it, and scripts
 * that ran there to their end would be stopped, so where less was ever found it
 * is an eighth of that, but no less than what one handler takes to call the
 * next. */
static const uint32_t kLeastNeeded = 16 * 1024;

/* The most that was found to be left */
static uint32_t s_most_left = 0;

static uint32_t
bytes_needed(void)
{
	return OXTMax(s_most_left / 8, kLeastNeeded);
}

/* What has to be left to go on to one more thing in a thing (an expression in
 * an expression, a "try" in a "try"): seven eighths of that. It is less, so that
 * a handler which calls itself in a value() stops as others do, at the handler
 * that is one too many, and not because its value() cannot be read. */
static uint32_t
bytes_needed_in_a_handler(void)
{
	return bytes_needed() / 8 * 7;
}

/* The most that the engine's functions take of the browser's stack for each
 * byte that they take of the C stack. (Chrome came to 3 to 6 for most scripts,
 * and to 14 with all of the engine optimized. Functions that keep next to
 * nothing on the C stack would come to more: OXTCallStackIsNearlyFullHere.) */
static const uint32_t kMostForAByte = 16;

/* Where the C stack was at the handler at which it held the least since it was
 * last tried how much is left, and how much more than that it can hold before
 * it has to be tried again. */
uintptr_t g_call_stack_grows_from = 0;
uint32_t g_call_stack_can_grow = 0;

bool
OXTEmscriptenIsCallStackFull(const void *p_here, bool p_in_a_handler)
{
	// (It grows down.)
	uintptr_t t_here = reinterpret_cast<uintptr_t>(p_here);
	if (t_here > g_call_stack_grows_from)
		g_call_stack_grows_from = t_here;
	if (g_call_stack_grows_from - t_here < g_call_stack_can_grow)
		return false;

	uint32_t t_left = bytes_left(kBytesEnough);
	s_most_left = OXTMax(s_most_left, t_left);
	uint32_t t_needed = bytes_needed();
	g_call_stack_grows_from = t_here;
	g_call_stack_can_grow = t_left > t_needed ? (t_left - t_needed) / kMostForAByte : 0;
	return t_left < (p_in_a_handler ? bytes_needed_in_a_handler() : t_needed);
}

/* While the engine waits, its functions are off the browser's stack, and those
 * that come back on it can take more of it than they did: up to a quarter more
 * in Chrome, where most functions take more once the browser has optimized
 * them. So it is tried again at the next handler how much is left, unless there
 * are only the few functions that wait for the next event. */
void
OXTEmscriptenAsyncYielded(void)
{
	static const uint32_t kFewFunctions = 16 * 1024;
	char t_here;
	if (OXTCallStackGetTaken(&t_here) > kFewFunctions)
		g_call_stack_can_grow = 0;
}
