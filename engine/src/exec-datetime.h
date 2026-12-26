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

#ifndef __MC_EXEC_DATETIME__
#define __MC_EXEC_DATETIME__

// The date and the time.

#include "exec-context.h"

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeEvalMilliseconds(MCExecContext& ctxt, real64_t& r_real);
// OXT-Beyond: "the microseconds" (from HyperXTalk)
void MCDateTimeEvalMicroseconds(MCExecContext& ctxt, real64_t& r_real);
void MCDateTimeEvalSeconds(MCExecContext& ctxt, real64_t& r_seconds);
void MCDateTimeEvalTicks(MCExecContext& ctxt, real64_t& r_ticks);

void MCDateTimeEvalDate(MCExecContext& ctxt, MCStringRef& r_string);
void MCDateTimeEvalTime(MCExecContext& ctxt, MCStringRef& r_string);

void MCDateTimeEvalDateFormat(MCExecContext& ctxt, MCStringRef& r_string);
void MCDateTimeEvalMonthNames(MCExecContext& ctxt, MCStringRef& r_string);
void MCDateTimeEvalWeekDayNames(MCExecContext& ctxt, MCStringRef& r_string);

void MCDateTimeEvalIsADate(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);
void MCDateTimeEvalIsNotADate(MCExecContext& ctxt, MCValueRef p_value, bool& r_result);

void MCDateTimeExecConvert(MCExecContext &ctxt, MCStringRef p_input, int p_from_first, int p_from_second, int p_to_first, int p_to_second, MCStringRef &r_output);
void MCDateTimeExecConvertIntoIt(MCExecContext &ctxt, MCStringRef p_input, int p_from_first, int p_from_second, int p_to_first, int p_to_second);

void MCDateTimeInitializeSettings(void);
// The twelveHourTime
bool MCDateTimeUsesTwelveHourTime(void);

void MCDateTimeGetTwelveTime(MCExecContext &ctxt, bool& r_value);
void MCDateTimeSetTwelveTime(MCExecContext &ctxt, bool p_value);

void MCDateTimeGetDate(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value);
void MCDateTimeGetTime(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value);
void MCDateTimeGetMilliseconds(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetLongMilliseconds(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetMicroseconds(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetLongMicroseconds(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetSeconds(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetLongSeconds(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetTicks(MCExecContext &ctxt, double& r_value);
void MCDateTimeGetLongTicks(MCExecContext &ctxt, double& r_value);

void MCDateTimeGetMonthNames(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value);
void MCDateTimeGetWeekDayNames(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value);
void MCDateTimeGetDateFormat(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value);

////////////////////////////////////////////////////////////////////////////////

#endif // __MC_EXEC_DATETIME__
