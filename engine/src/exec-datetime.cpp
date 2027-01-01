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

void OXTDateTimeEvalMilliseconds(OXTExecContext& ctxt, real64_t& r_real)
{
	OXTDateTimeGetMilliseconds(ctxt, r_real);
}

void OXTDateTimeEvalMicroseconds(OXTExecContext& ctxt, real64_t& r_real)
{
	OXTDateTimeGetMicroseconds(ctxt, r_real);
}

void OXTDateTimeEvalSeconds(OXTExecContext& ctxt, real64_t& r_seconds)
{
	OXTDateTimeGetSeconds(ctxt, r_seconds);
}

void OXTDateTimeEvalTicks(OXTExecContext& ctxt, real64_t& r_ticks)
{
	OXTDateTimeGetTicks(ctxt, r_ticks);
}

////////////////////////////////////////////////////////////////////////////////

void OXTDateTimeEvalDate(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTDateTimeGetDate(ctxt, P_UNDEFINED, r_string);
}

void OXTDateTimeEvalTime(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTDateTimeGetTime(ctxt, P_UNDEFINED, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTDateTimeEvalDateFormat(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTDateTimeGetDateFormat(ctxt, P_UNDEFINED, r_string);
}

void OXTDateTimeEvalMonthNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTDateTimeGetMonthNames(ctxt, P_UNDEFINED, r_string);
}

void OXTDateTimeEvalWeekDayNames(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	OXTDateTimeGetWeekDayNames(ctxt, P_UNDEFINED, r_string);
}

////////////////////////////////////////////////////////////////////////////////

void OXTDateTimeEvalIsADate(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
	OXTAutoStringRef t_string, t_converted;
	r_result = ctxt.ConvertToString(p_value, &t_string) && OXTD_convert(ctxt, *t_string, CF_UNDEFINED, CF_UNDEFINED,
					   CF_SECONDS, CF_UNDEFINED, &t_converted);
}

void OXTDateTimeEvalIsNotADate(OXTExecContext& ctxt, OXTValueRef p_value, bool& r_result)
{
	OXTDateTimeEvalIsADate(ctxt, p_value, r_result);
	r_result = !r_result;
}

////////////////////////////////////////////////////////////////////////////////

void OXTDateTimeExecConvert(OXTExecContext &ctxt, OXTStringRef p_input, int p_from_first, int p_from_second, int p_to_first, int p_to_second, OXTStringRef &r_output)
{
	if (!OXTD_convert(ctxt, p_input, (Convert_form)p_from_first, (Convert_form)p_from_second, (Convert_form)p_to_first, (Convert_form)p_to_second, r_output))
	{
		if (!OXTStringCopy(p_input, r_output))
		{
			ctxt . Throw();
			return;
		}
		ctxt .SetTheResultToStaticCString("invalid date");
	}
    // PM-2014-12-01: [[ Bug 14123 ]] Make sure the result is empty if conversion is successful
    else
        ctxt . SetTheResultToEmpty();
}
void OXTDateTimeExecConvertIntoIt(OXTExecContext &ctxt, OXTStringRef p_input, int p_from_first, int p_from_second, int p_to_first, int p_to_second)
{
	OXTAutoStringRef t_output;
	OXTDateTimeExecConvert(ctxt, p_input, p_from_first, p_from_second, p_to_first, p_to_second, &t_output);
	ctxt . SetItToValue(*t_output);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the twelveHourTime, which date.cpp reads: whether the time is
// written with AM and PM. It is true as the engine starts, and the thread that
// runs scripts is the only one that uses it.
static bool s_twelve_hour_time = true;

void OXTDateTimeInitializeSettings(void)
{
	s_twelve_hour_time = true;
}

bool OXTDateTimeUsesTwelveHourTime(void)
{
	return s_twelve_hour_time;
}

void OXTDateTimeGetTwelveTime(OXTExecContext &ctxt, bool& r_value)
{
	r_value = s_twelve_hour_time;
}

void OXTDateTimeSetTwelveTime(OXTExecContext &ctxt, bool p_value)
{
	s_twelve_hour_time = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void OXTDateTimeGetDate(OXTExecContext &ctxt, Properties p_type, OXTStringRef& r_value)
{
	OXTD_date(ctxt, p_type, r_value);
}

void OXTDateTimeGetTime(OXTExecContext &ctxt, Properties p_type, OXTStringRef& r_value)
{
	OXTD_time(ctxt, p_type, r_value);
}

void OXTDateTimeGetMilliseconds(OXTExecContext &ctxt, double& r_value)
{
	r_value = floor(OXTS_time() * 1000.0);
}

void OXTDateTimeGetLongMilliseconds(OXTExecContext &ctxt, double& r_value)
{
	r_value = OXTS_time() * 1000.0;
}

// OXT-Beyond: "the microseconds" and "the long microseconds" (from
// HyperXTalk), which read the clock with OXTS_microseconds rather than scale
// OXTS_time: on Windows that has only milliseconds (osspec.h)
void OXTDateTimeGetMicroseconds(OXTExecContext &ctxt, double& r_value)
{
	r_value = floor(OXTS_microseconds());
}

void OXTDateTimeGetLongMicroseconds(OXTExecContext &ctxt, double& r_value)
{
	r_value = OXTS_microseconds();
}

// OXT-Beyond: microseconds() of the HyperXTalk compatibility library
// (extensions/libraries/hxtcompat), which binds to this by name. Called so,
// with brackets, it is a call of a script's own function handler, and the
// library answers it only where there is none
extern "C" OXT_DLLEXPORT_DEF void OXTHyperXTalkMicroseconds(double& r_value)
{
	r_value = floor(OXTS_microseconds());
}

void OXTDateTimeGetSeconds(OXTExecContext &ctxt, double& r_value)
{
	r_value = floor(OXTS_time());

	// OXT-Beyond: in a stack whose hyperTalkCompatible is true, HyperCard's
	//   seconds, from 1904 in local time (date.cpp); the long seconds, which
	//   HyperCard did not have, are the engine's in every stack
	if (ctxt . IsHyperTalkCompatible())
		OXTD_hypertalk_seconds(r_value, r_value);
}

void OXTDateTimeGetLongSeconds(OXTExecContext &ctxt, double& r_value)
{
	r_value = OXTS_time();
}

void OXTDateTimeGetTicks(OXTExecContext &ctxt, double& r_value)
{
	r_value = floor(OXTS_time() * 60.0);
}

void OXTDateTimeGetLongTicks(OXTExecContext &ctxt, double& r_value)
{
	r_value = OXTS_time() * 60.0;
}

void OXTDateTimeGetMonthNames(OXTExecContext &ctxt, Properties p_type, OXTStringRef& r_value)
{
	OXTAutoListRef t_list;
	if (OXTD_monthnames(ctxt, p_type, &t_list) && OXTListCopyAsString(*t_list, r_value))
		return;

	ctxt.Throw();
}

void OXTDateTimeGetWeekDayNames(OXTExecContext &ctxt, Properties p_type, OXTStringRef& r_value)
{
	OXTAutoListRef t_list;
	if (OXTD_weekdaynames(ctxt, p_type, &t_list) && OXTListCopyAsString(*t_list, r_value))
		return;

	ctxt.Throw();
}

void OXTDateTimeGetDateFormat(OXTExecContext &ctxt, Properties p_type, OXTStringRef& r_value)
{
	OXTD_dateformat(ctxt, p_type, r_value);
}
