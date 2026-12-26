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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "osspec.h"
#include "date.h"

#include "exec-datetime.h"

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeEvalMilliseconds(MCExecContext& ctxt, real64_t& r_real)
{
	MCDateTimeGetMilliseconds(ctxt, r_real);
}

void MCDateTimeEvalMicroseconds(MCExecContext& ctxt, real64_t& r_real)
{
	MCDateTimeGetMicroseconds(ctxt, r_real);
}

void MCDateTimeEvalSeconds(MCExecContext& ctxt, real64_t& r_seconds)
{
	MCDateTimeGetSeconds(ctxt, r_seconds);
}

void MCDateTimeEvalTicks(MCExecContext& ctxt, real64_t& r_ticks)
{
	MCDateTimeGetTicks(ctxt, r_ticks);
}

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeEvalDate(MCExecContext& ctxt, MCStringRef& r_string)
{
	MCDateTimeGetDate(ctxt, P_UNDEFINED, r_string);
}

void MCDateTimeEvalTime(MCExecContext& ctxt, MCStringRef& r_string)
{
	MCDateTimeGetTime(ctxt, P_UNDEFINED, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeEvalDateFormat(MCExecContext& ctxt, MCStringRef& r_string)
{
	MCDateTimeGetDateFormat(ctxt, P_UNDEFINED, r_string);
}

void MCDateTimeEvalMonthNames(MCExecContext& ctxt, MCStringRef& r_string)
{
	MCDateTimeGetMonthNames(ctxt, P_UNDEFINED, r_string);
}

void MCDateTimeEvalWeekDayNames(MCExecContext& ctxt, MCStringRef& r_string)
{
	MCDateTimeGetWeekDayNames(ctxt, P_UNDEFINED, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeEvalIsADate(MCExecContext& ctxt, MCValueRef p_value, bool& r_result)
{
	MCAutoStringRef t_string, t_converted;
	r_result = ctxt.ConvertToString(p_value, &t_string) && MCD_convert(ctxt, *t_string, CF_UNDEFINED, CF_UNDEFINED,
					   CF_SECONDS, CF_UNDEFINED, &t_converted);
}

void MCDateTimeEvalIsNotADate(MCExecContext& ctxt, MCValueRef p_value, bool& r_result)
{
	MCDateTimeEvalIsADate(ctxt, p_value, r_result);
	r_result = !r_result;
}

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeExecConvert(MCExecContext &ctxt, MCStringRef p_input, int p_from_first, int p_from_second, int p_to_first, int p_to_second, MCStringRef &r_output)
{
	if (!MCD_convert(ctxt, p_input, (Convert_form)p_from_first, (Convert_form)p_from_second, (Convert_form)p_to_first, (Convert_form)p_to_second, r_output))
	{
		MCStringCopy(p_input, r_output);
		ctxt .SetTheResultToStaticCString("invalid date");
	}
    // PM-2014-12-01: [[ Bug 14123 ]] Make sure the result is empty if conversion is successful
    else
        ctxt . SetTheResultToEmpty();
}
void MCDateTimeExecConvertIntoIt(MCExecContext &ctxt, MCStringRef p_input, int p_from_first, int p_from_second, int p_to_first, int p_to_second)
{
	MCAutoStringRef t_output;
	MCDateTimeExecConvert(ctxt, p_input, p_from_first, p_from_second, p_to_first, p_to_second, &t_output);
	ctxt . SetItToValue(*t_output);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the twelveHourTime, which date.cpp reads: whether the time is
// written with AM and PM. It is true as the engine starts, and the thread that
// runs scripts is the only one that uses it.
static bool s_twelve_hour_time = true;

void MCDateTimeInitializeSettings(void)
{
	s_twelve_hour_time = true;
}

bool MCDateTimeUsesTwelveHourTime(void)
{
	return s_twelve_hour_time;
}

void MCDateTimeGetTwelveTime(MCExecContext &ctxt, bool& r_value)
{
	r_value = s_twelve_hour_time;
}

void MCDateTimeSetTwelveTime(MCExecContext &ctxt, bool p_value)
{
	s_twelve_hour_time = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCDateTimeGetDate(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value)
{
	MCD_date(ctxt, p_type, r_value);
}

void MCDateTimeGetTime(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value)
{
	MCD_time(ctxt, p_type, r_value);
}

void MCDateTimeGetMilliseconds(MCExecContext &ctxt, double& r_value)
{
	r_value = floor(MCS_time() * 1000.0);
}

void MCDateTimeGetLongMilliseconds(MCExecContext &ctxt, double& r_value)
{
	r_value = MCS_time() * 1000.0;
}

// OXT-Beyond: "the microseconds" and "the long microseconds" (from
// HyperXTalk), which read the clock with MCS_microseconds rather than scale
// MCS_time: on Windows that has only milliseconds (osspec.h)
void MCDateTimeGetMicroseconds(MCExecContext &ctxt, double& r_value)
{
	r_value = floor(MCS_microseconds());
}

void MCDateTimeGetLongMicroseconds(MCExecContext &ctxt, double& r_value)
{
	r_value = MCS_microseconds();
}

// OXT-Beyond: microseconds() of the HyperXTalk compatibility library
// (extensions/libraries/hxtcompat), which binds to this by name. Called so,
// with brackets, it is a call of a script's own function handler, and the
// library answers it only where there is none
extern "C" MC_DLLEXPORT_DEF void MCHyperXTalkMicroseconds(double& r_value)
{
	r_value = floor(MCS_microseconds());
}

void MCDateTimeGetSeconds(MCExecContext &ctxt, double& r_value)
{
	r_value = floor(MCS_time());

	// OXT-Beyond: in a stack whose hyperTalkCompatible is true, HyperCard's
	//   seconds, from 1904 in local time (date.cpp); the long seconds, which
	//   HyperCard did not have, are the engine's in every stack
	if (ctxt . IsHyperTalkCompatible())
		MCD_hypertalk_seconds(r_value, r_value);
}

void MCDateTimeGetLongSeconds(MCExecContext &ctxt, double& r_value)
{
	r_value = MCS_time();
}

void MCDateTimeGetTicks(MCExecContext &ctxt, double& r_value)
{
	r_value = floor(MCS_time() * 60.0);
}

void MCDateTimeGetLongTicks(MCExecContext &ctxt, double& r_value)
{
	r_value = MCS_time() * 60.0;
}

void MCDateTimeGetMonthNames(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value)
{
	MCAutoListRef t_list;
	if (MCD_monthnames(ctxt, p_type, &t_list) && MCListCopyAsString(*t_list, r_value))
		return;

	ctxt.Throw();
}

void MCDateTimeGetWeekDayNames(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value)
{
	MCAutoListRef t_list;
	if (MCD_weekdaynames(ctxt, p_type, &t_list) && MCListCopyAsString(*t_list, r_value))
		return;

	ctxt.Throw();
}

void MCDateTimeGetDateFormat(MCExecContext &ctxt, Properties p_type, MCStringRef& r_value)
{
	MCD_dateformat(ctxt, p_type, r_value);
}
