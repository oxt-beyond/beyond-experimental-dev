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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "nomemory.h"

#include <atomic>

////////////////////////////////////////////////////////////////////////////////

// Something is missing from what the running statement makes. (Any thread can be the one that says so)
static std::atomic<bool> s_is_something_left_out(false);
static uint32_t s_count = 0;

// The script knows that there is hardly any memory left
static bool s_has_been_told = false;

void OXTNoMemoryTellScript(void)
{
	s_is_something_left_out = true;
	s_count += 1;

	// (OXTNoMemoryAfterStatement is to have a look. If it was no want of memory that made the
	// step fail, nothing has said so yet.)
	OXTErrorThrowOutOfMemory();
}

void OXTNoMemoryTellScriptFromThread(void)
{
	// (In this order, so that OXTNoMemoryAfterStatement has a look when there is something to see.
	// libfoundation's own error is the engine's thread's alone.)
	s_is_something_left_out = true;
	__OXTMemoryHasFailed = true;
}

uint32_t OXTNoMemoryGetCount(void)
{
	return s_count;
}

void OXTNoMemoryForget(void)
{
	s_is_something_left_out = false;
	if (OXTNoMemoryIsWhy())
		OXTErrorReset();
}

bool OXTNoMemoryIsToBeTold(Exec_stat p_stat, OXTNoMemoryReason p_said)
{
	// libfoundation has noted an error of its own. Who wanted it has taken it by now, and the next
	// one who looks for an error there would believe that it is theirs.
	OXTErrorReset();

	bool t_is_short = !OXTMemoryRecover();
	bool t_is_left_out = s_is_something_left_out.exchange(false);
	if (!t_is_short)
		s_has_been_told = false;

	// What failed has often no more to say than that it did (OXTExecContext::Throw), and this is
	// why. An error that is there already is the script's own.
	bool t_is_error = p_stat == ES_ERROR;
	if (t_is_error && p_said != OXTNoMemoryReason::kNone)
	{
		// (If this is what it says, the script knows. What it does about that, after its "catch",
		// isn't to end with the same error.)
		if (p_said == OXTNoMemoryReason::kNoMemory)
			s_has_been_told = t_is_short;
		return false;
	}

	// (That there is little left can wait for the next statement when this one ends the handler or
	// leaves a loop.)
	if (!t_is_error && !t_is_left_out && (!t_is_short || s_has_been_told || p_stat != ES_NORMAL))
		return false;

	s_has_been_told = t_is_short;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
