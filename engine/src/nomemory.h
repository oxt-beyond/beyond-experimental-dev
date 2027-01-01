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

#ifndef __OXT_NO_MEMORY__
#define __OXT_NO_MEMORY__

#include "parsedef.h"

class OXTExecContext;

// What a script is told when there is no memory left. Error number 1 of the execution errors
// (EE_NO_MEMORY) is what it gets, as from everything that looks for itself whether there is
// memory. It can catch that, let go of what it can do without, and go on.
//
// docs/development/memory-and-failures.md says which of the ways to use where.

////////////////////////////////////////////////////////////////////////////////

// The statement that runs now has to leave something out of what it makes, because there is no
// memory for it. The script gets the error once the statement is over.
void OXTNoMemoryTellScript(void);

// The same from a thread that isn't the engine's. (The statement that runs at that time gets the
// error.)
void OXTNoMemoryTellScriptFromThread(void);

// How often something was left out since the program began. What is of no use unless it is whole,
// as a script that is compiled, looks at this before and after
uint32_t OXTNoMemoryGetCount(void);

// For a step that only makes what a script gets less if it fails, in a function that
// has no way to say so: a piece that goes after the others of a text. Everything that
// comes after it has to work without that step. It gives back whether the step is done.
inline bool OXTOrTellScript(bool p_is_done)
{
	if (!p_is_done)
		OXTNoMemoryTellScript();
	return p_is_done;
}

// Whether what failed last did so because there was no memory for it
inline bool OXTNoMemoryIsWhy(void)
{
	return OXTMemoryHasFailed() && OXTErrorIsOutOfMemoryPending();
}

// For a step that can fail for other reasons too, of which the script is not told here
inline void OXTOrTellIfNoMemory(bool p_is_done)
{
	if (!p_is_done && OXTNoMemoryIsWhy())
		OXTNoMemoryTellScript();
}

// For a statement that writes a value to where the one before can't be taken back from, and tells in
// the result how it went: whether nothing of the value is missing for want of memory. (A url that
// can't be read is empty, and only the result says so. That would be written over next.) If not, ctxt has
// an error, and it writes nothing. (exec.cpp)
bool OXTNoMemoryEnsureValueIsWhole(OXTExecContext& ctxt);

// What was left out before now is not the script's business that starts: nothing of it has run
void OXTNoMemoryForget(void);

// What a statement has said of why it failed
enum class OXTNoMemoryReason
{
	kNone,
	kNoMemory,
	kOther,
};

// For what follows: whether the script gets an error after a statement that ended with p_stat, and has
// said so much. This looks at what was noted, and forgets it
bool OXTNoMemoryIsToBeTold(Exec_stat p_stat, OXTNoMemoryReason p_said);

// (exec.cpp)
Exec_stat OXTNoMemoryDoTell(OXTExecContext& ctxt, Exec_stat p_stat);

// After each statement of a script, which ended with p_stat: how it ends if there was no memory
// for it. The script gets an error
//
// - if the statement failed, and has not said why. (Where the steps that failed after the first have
//   something to say, OXTError::add puts this before it, if it is why.)
// - if the statement left something out.
// - if there is so little left that small things can't be counted on any more. This is said once,
//   until there is some again. (A statement that failed for want of memory has said it.)
inline Exec_stat OXTNoMemoryAfterStatement(OXTExecContext& ctxt, Exec_stat p_stat)
{
	return OXTMemoryHasFailed() ? OXTNoMemoryDoTell(ctxt, p_stat) : p_stat;
}

#endif
