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

#ifndef __OXT_CALLSTACK__
#define __OXT_CALLSTACK__

#include "typedefs.h"

// The stack of the C functions that scripts run on: where it begins, how much of it
// handlers that call each other can take (the recursionLimit), and how large it is
// on Windows (the stackLimit). The thread that runs scripts is the only one that
// uses any of this.
//
// A function says where the stack is with the address of one of its variables, which
// has no value yet. (So what takes it is no pointer to const: some compilers refuse one
// to such a variable.)

////////////////////////////////////////////////////////////////////////////////

// The recursionLimit is what it was in a new process again, and holds
void OXTCallStackInitialize(void);

// The stack begins here: a function from which scripts are run calls this first. (It
// is not always the same stack. On Windows the engine starts on one, and scripts then
// run on another, which is a new one when the stackLimit changes.)
void OXTCallStackBegin(void *p_here);

// It begins here now, and is most often the one that it was: the main loop says this at
// each message. The system is asked where it ends only when it is another one. (That takes
// longer than all the rest of a message: on Linux the system reads a file of a few
// hundred lines for it.)
void OXTCallStackBeginAgain(void *p_here);

// How many bytes of it are taken
uint32_t OXTCallStackGetTaken(void *p_here);

// Whether handlers call each other as deep as they may already: to the recursionLimit, or,
// when that is more than there is, until the stack is nearly full
bool OXTHandlersAreTooDeep(void *p_here);

#if defined(__EMSCRIPTEN__)
// (in a page, the browser's stack can be full before that: em-callstack.cpp. What was found
// to be left of it lasts until the C stack has grown by g_call_stack_can_grow bytes from
// where it was, g_call_stack_grows_from)
bool OXTEmscriptenIsCallStackFull(const void *p_here, bool p_in_a_handler);
extern uintptr_t g_call_stack_grows_from;
extern uint32_t g_call_stack_can_grow;
#endif

// The recursionLimit, in bytes. It is never set to so little that no handler could
// be called where it is set, or, on Windows, to more than the stack has.
uint32_t OXTCallStackGetRecursionLimit(void);
void OXTCallStackSetRecursionLimit(uint32_t p_limit, void *p_here);

// While there is one of these, handlers can call each other as deep as there is room for:
// for a message of the debugger, or of an external
class OXTNoRecursionLimit
{
public:
	OXTNoRecursionLimit(void);
	~OXTNoRecursionLimit(void);

private:
	OXTNoRecursionLimit(const OXTNoRecursionLimit&);
	OXTNoRecursionLimit& operator = (const OXTNoRecursionLimit&);

	bool m_was_limited;
};

////////////////////////////////////////////////////////////////////////////////

// Whether so little of the stack is left that a function which calls itself for each
// thing in a thing (an array in an array) has to stop there, whatever the recursionLimit
// is. It is false where the system does not say where the stack ends, and in another
// thread, which has a stack of its own.
bool OXTCallStackIsNearlyFull(void *p_here);

// The same for the function that asks, where nothing but the thread that runs scripts
// comes. A running script asks it for each expression. So there is nothing to call for it
// while there is room, and it is one comparison.
//
// (What asks it for its own caller is OXT_ASKS_FOR_ITS_CALLER: in a page it has to be a
// part of that one.)
#if defined(__EMSCRIPTEN__)
#define OXT_ASKS_FOR_ITS_CALLER inline __attribute__((always_inline))

OXT_ASKS_FOR_ITS_CALLER bool OXTCallStackIsNearlyFullHere(void)
{
	// (This is in the frame of the function that asks, and it has a size: what is taken of
	// the browser's stack is estimated from what is taken of the C stack, and there are
	// functions that keep hundreds of bytes on the one and next to nothing on the other:
	// em-callstack.cpp)
	char t_here[64];
	// (When less is taken than there was, this is a very large number, and the function
	// below notes that)
	if (g_call_stack_grows_from - reinterpret_cast<uintptr_t>(t_here) < g_call_stack_can_grow)
		return false;
	return OXTCallStackIsNearlyFull(t_here);
}
#else
#define OXT_ASKS_FOR_ITS_CALLER inline

// (Where the last 128 KB of the stack begin, or less of a small one, or nil when it is not
// known where it ends)
#if defined(__GNUC__)
__attribute__((visibility("hidden")))
#endif
extern const char *g_call_stack_last_part;

OXT_ASKS_FOR_ITS_CALLER bool OXTCallStackIsNearlyFullHere(void)
{
	// (Not the address of a variable, if the compiler has something else: one that guards
	// the stack does so in each function that gives that away, and it takes longer than to
	// compare. And GCC needs a register of the caller's for its frame address, but none for
	// the place where the frame begins.)
#if defined(__GNUC__) && !defined(__clang__)
	const void *t_here = __builtin_dwarf_cfa();
#elif defined(__GNUC__)
	const void *t_here = __builtin_frame_address(0);
#else
	char t_variable;
	const void *t_here = &t_variable;
#endif
	return reinterpret_cast<uintptr_t>(t_here) < reinterpret_cast<uintptr_t>(g_call_stack_last_part);
}
#endif

////////////////////////////////////////////////////////////////////////////////

// How large the stack is, in bytes, and the stackLimit: how large a script asks for
// the next one to be. Only the engine for Windows makes a next one
// (dskw32main.cpp), and tells how large that is.
uint32_t OXTCallStackGetSize(void);
uint32_t OXTCallStackGetNextSize(void);
void OXTCallStackSetNextSize(uint32_t p_size);
void OXTCallStackSetSize(uint32_t p_size);

////////////////////////////////////////////////////////////////////////////////

#endif
