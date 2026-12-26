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
   Seth Morrow (2026), Tom Perry (2026), Mark Wieder (2026),
   Emily-Elizabeth Howard (2026) and Stam Kapetanakis (2026); its Git
   history and CHANGELOG.md say what changed. */

#ifndef __MC_EXEC_LOGIC__
#define __MC_EXEC_LOGIC__

// Comparing, and what is joined with and, or and not.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCLogicEvalIsEqualTo(MCExecContext& ctxt, MCValueRef p_left, MCValueRef p_right, bool& r_result);
void MCLogicEvalIsNotEqualTo(MCExecContext& ctxt, MCValueRef p_left, MCValueRef p_right, bool& r_result);
void MCLogicEvalIsGreaterThan(MCExecContext& ctxt, MCValueRef p_left, MCValueRef p_right, bool& r_result);
void MCLogicEvalIsGreaterThanOrEqualTo(MCExecContext& ctxt, MCValueRef p_left, MCValueRef p_right, bool& r_result);
void MCLogicEvalIsLessThan(MCExecContext& ctxt, MCValueRef p_left, MCValueRef p_right, bool& r_result);
void MCLogicEvalIsLessThanOrEqualTo(MCExecContext& ctxt, MCValueRef p_left, MCValueRef p_right, bool& r_result);

// The comparisons above as they apply when both sides are numbers.
bool MCLogicIsNumberEqualTo(real64_t p_left, real64_t p_right);
bool MCLogicIsNumberNotEqualTo(real64_t p_left, real64_t p_right);
bool MCLogicIsNumberGreaterThan(real64_t p_left, real64_t p_right);
bool MCLogicIsNumberGreaterThanOrEqualTo(real64_t p_left, real64_t p_right);
bool MCLogicIsNumberLessThan(real64_t p_left, real64_t p_right);
bool MCLogicIsNumberLessThanOrEqualTo(real64_t p_left, real64_t p_right);

void MCLogicEvalAnd(MCExecContext& ctxt, bool p_a, bool p_b, bool& r_result);
void MCLogicEvalOr(MCExecContext& ctxt, bool p_a, bool p_b, bool& r_result);
void MCLogicEvalNot(MCExecContext& ctxt, bool p_bool, bool& r_result);

void MCLogicEvalIsABoolean(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCLogicEvalIsNotABoolean(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_LOGIC__
