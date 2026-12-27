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

#ifndef __MC_CALLSTACK__
#define __MC_CALLSTACK__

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
void MCCallStackInitialize(void);

// The stack begins here: a function from which scripts are run calls this first. (It
// is not always the same stack. On Windows the engine starts on one, and scripts then
// run on another, which is a new one when the stackLimit changes.)
void MCCallStackBegin(void *p_here);

// How many bytes of it are taken
uint32_t MCCallStackGetTaken(void *p_here);

// Whether handlers call each other as deep as they may already
bool MCHandlersAreTooDeep(void *p_here);

#if defined(__EMSCRIPTEN__)
// (in a page, the browser's stack can be full before that: em-callstack.cpp)
bool MCEmscriptenIsCallStackFull(uint32_t p_taken, bool p_in_a_handler);
#endif

// The recursionLimit, in bytes. It is never set to so little that no handler could
// be called where it is set, or, on Windows, to more than the stack has.
uint32_t MCCallStackGetRecursionLimit(void);
void MCCallStackSetRecursionLimit(uint32_t p_limit, void *p_here);

// While there is one of these, handlers can call each other as deep as they like: for
// a message of the debugger, or of an external
class MCNoRecursionLimit
{
public:
	MCNoRecursionLimit(void);
	~MCNoRecursionLimit(void);

private:
	MCNoRecursionLimit(const MCNoRecursionLimit&);
	MCNoRecursionLimit& operator = (const MCNoRecursionLimit&);

	bool m_was_limited;
};

////////////////////////////////////////////////////////////////////////////////

// Whether so little of the stack is left that a function which calls itself for each
// thing in a thing (an array in an array) has to stop there, whatever the recursionLimit
// is. It is false where the system does not say where the stack ends, and in another
// thread, which has a stack of its own.
bool MCCallStackIsNearlyFull(void *p_here);

// What a function that asks this for its caller has as its variable. In a page it is in
// the frame of the caller, and has a size: what is taken of the browser's stack is
// estimated from what is taken of the C stack (em-callstack.cpp), and there are functions
// that keep hundreds of bytes on the one and next to nothing on the other.
#if defined(__EMSCRIPTEN__)
#define MC_CALL_STACK_MARKED inline __attribute__((always_inline))
struct MCCallStackMark { char bytes[64]; };
#else
#define MC_CALL_STACK_MARKED inline ATTRIBUTE_NOINLINE
struct MCCallStackMark { char bytes[1]; };
#endif

////////////////////////////////////////////////////////////////////////////////

// How large the stack is, in bytes, and the stackLimit: how large a script asks for
// the next one to be. Only the engine for Windows makes a next one
// (dskw32main.cpp), and tells how large that is.
uint32_t MCCallStackGetSize(void);
uint32_t MCCallStackGetNextSize(void);
void MCCallStackSetNextSize(uint32_t p_size);
void MCCallStackSetSize(uint32_t p_size);

////////////////////////////////////////////////////////////////////////////////

#endif
