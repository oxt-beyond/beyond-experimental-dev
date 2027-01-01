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

// How many bytes of it are taken
uint32_t OXTCallStackGetTaken(void *p_here);

// Whether handlers call each other as deep as they may already: to the recursionLimit, or,
// when that is more than there is, until the stack is nearly full
bool OXTHandlersAreTooDeep(void *p_here);

#if defined(__EMSCRIPTEN__)
// (in a page, the browser's stack can be full before that: em-callstack.cpp)
bool OXTEmscriptenIsCallStackFull(uint32_t p_taken, bool p_in_a_handler);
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

// The lowest address that the stack can have, or nil when that is not known, and how
// many bytes of it there are to be left: for these functions alone
extern const char *OXTcallstackend;
extern uintptr_t OXTcallstackrest;

// Whether fewer than so many bytes are left. (What is on another stack, below this one or
// above it, is further away. And when the end is nil, everything is.)
inline bool OXTCallStackHasLess(void *p_here, uintptr_t p_bytes)
{
	return reinterpret_cast<uintptr_t>(p_here) - reinterpret_cast<uintptr_t>(OXTcallstackend) < p_bytes;
}

// Whether so little of the stack is left that a function which calls itself for each
// thing in a thing (an array in an array) has to stop there, whatever the recursionLimit
// is. It is false where the system does not say where the stack ends, and in another
// thread, which has a stack of its own.
// (It is here as each value is asked this that is worked out for another one.)
inline bool OXTCallStackIsNearlyFull(void *p_here)
{
#if defined(__EMSCRIPTEN__)
	return OXTEmscriptenIsCallStackFull(OXTCallStackGetTaken(p_here), true);
#else
	return OXTCallStackHasLess(p_here, OXTcallstackrest);
#endif
}

// What a function that asks this for its caller has as its variable. In a page it is in
// the frame of the caller, and has a size: what is taken of the browser's stack is
// estimated from what is taken of the C stack (em-callstack.cpp), and there are functions
// that keep hundreds of bytes on the one and next to nothing on the other.
#if defined(__EMSCRIPTEN__)
#define OXT_CALL_STACK_MARKED inline __attribute__((always_inline))
struct OXTCallStackMark { char bytes[64]; };
#else
#define OXT_CALL_STACK_MARKED inline ATTRIBUTE_NOINLINE
struct OXTCallStackMark { char bytes[1]; };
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
