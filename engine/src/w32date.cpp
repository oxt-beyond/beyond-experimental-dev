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
#include "w32dsk-legacy.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "param.h"
#include "mcerror.h"

#include "util.h"
#include "date.h"
#include "calendardays.h"
#include "osspec.h"

#include "globals.h"

#include "foundation-locale.h"

#if !defined(LOCALE_SSHORTTIME)
#define LOCALE_SSHORTTIME             0x00000079   // Returns the preferred short time format (ie: no seconds, just h:mm)
#endif

////////////////////////////////////////////////////////////////////////////////

static void tm_to_datetime(bool p_local, const struct tm& p_tm, MCDateTime& r_datetime)
{
	r_datetime . year = 1900 + p_tm . tm_year;
	r_datetime . month = p_tm . tm_mon + 1;
	r_datetime . day = p_tm . tm_mday;
	r_datetime . hour = p_tm . tm_hour;
	r_datetime . minute = p_tm . tm_min;
	r_datetime . second = p_tm . tm_sec;
	if (p_local)
	{
		r_datetime . bias = -_timezone / 60;
		if (p_tm . tm_isdst)
			r_datetime . bias -= _dstbias / 60;
	}
	else
		r_datetime . bias = 0;
}

static void datetime_to_tm(bool p_local, const MCDateTime& p_datetime, struct tm& r_tm)
{
	r_tm . tm_year = p_datetime . year - 1900;
	r_tm . tm_mon = p_datetime . month - 1;
	r_tm . tm_mday = p_datetime . day;
	r_tm . tm_hour = p_datetime . hour;
	r_tm . tm_min = p_datetime . minute;
	r_tm . tm_sec = p_datetime . second;
	if (p_local)
		r_tm . tm_isdst = -1;
	else
		r_tm . tm_isdst = 0;
}

void MCS_getlocaldatetime(MCDateTime& r_datetime)
{
	__time64_t t_time;
	_time64(&t_time);

	struct tm t_tm;
	_localtime64_s(&t_tm, &t_time);

	tm_to_datetime(true, t_tm, r_datetime);
}

// OXT-Beyond: for "the microseconds" (osspec.h). The engine's clock
// (MCS_time) counts with timeGetTime, in milliseconds; this reads the
// system time instead. GetSystemTimePreciseAsFileTime (Windows 8 and later)
// has it to a fraction of a microsecond, GetSystemTimeAsFileTime only to
// the clock's tick. The first is looked up rather than linked: the build
// targets Windows 7 (config/win32.gypi), whose kernel32 lacks it.
typedef VOID (WINAPI *MCW32GetSystemTimeProc)(LPFILETIME);

real8 MCS_microseconds(void)
{
	static MCW32GetSystemTimeProc s_get_system_time = nullptr;
	if (s_get_system_time == nullptr)
	{
		HMODULE t_kernel = GetModuleHandleW(L"kernel32.dll");
		if (t_kernel != nullptr)
			s_get_system_time = (MCW32GetSystemTimeProc)GetProcAddress(t_kernel, "GetSystemTimePreciseAsFileTime");
		if (s_get_system_time == nullptr)
			s_get_system_time = GetSystemTimeAsFileTime;
	}

	FILETIME t_time;
	s_get_system_time(&t_time);

	// The intervals of 100 nanoseconds since January 1, 1601, of which
	// 116444736000000000 come before January 1, 1970
	uint64_t t_intervals = ((uint64_t)t_time.dwHighDateTime << 32) | t_time.dwLowDateTime;
	return (real8)(int64_t)(t_intervals - 116444736000000000ULL) / 10.0;
}

////////////////////////////////////////////////////////////////////////////////

// The C runtime's _mkgmtime64, _mktime64, _gmtime64_s and _localtime64_s only
// handle the years 1970 to 3000, so every date before 1970 failed to convert
// on Windows (convert "1/1/1960" to dateItems left it as it was) while the
// same script worked on Linux and macOS. The runtime is still used for the
// years it handles, so their results do not change; the other years are
// converted below: universal time with the proleptic Gregorian calendar, as
// timegm and gmtime do on other platforms, and local time with the rules of
// the time zone that Windows applies to the year (SystemTimeToTzSpecific-
// LocalTime), or before 1601, which SYSTEMTIME cannot hold, the zone's
// standard time.

// The seconds from 1970-01-01 00:00:00 to the date and time, with fields out
// of range carried over as timegm does (month 13 is January of the next year).
static int64_t datetime_to_epoch_seconds(const MCDateTime& p_datetime)
{
	int64_t t_months = (int64_t)p_datetime . year * 12 + (p_datetime . month - 1);
	int64_t t_year = MCCalendar::FloorDiv(t_months, 12);
	int64_t t_month = t_months - t_year * 12 + 1;
	int64_t t_days = MCCalendar::DaysFromCivil(t_year, t_month, p_datetime . day);
	return t_days * 86400 + (int64_t)p_datetime . hour * 3600 + (int64_t)p_datetime . minute * 60 + p_datetime . second;
}

static void epoch_seconds_to_datetime(int64_t p_seconds, MCDateTime& r_datetime)
{
	int64_t t_days = MCCalendar::FloorDiv(p_seconds, 86400);
	int64_t t_second_of_day = p_seconds - t_days * 86400;
	int64_t t_year;
	int t_month, t_day;
	MCCalendar::CivilFromDays(t_days, t_year, t_month, t_day);
	r_datetime . year = (int4)t_year;
	r_datetime . month = t_month;
	r_datetime . day = t_day;
	r_datetime . hour = (int4)(t_second_of_day / 3600);
	r_datetime . minute = (int4)((t_second_of_day / 60) % 60);
	r_datetime . second = (int4)(t_second_of_day % 60);
	r_datetime . bias = 0;
}

// A SYSTEMTIME holds the years 1601 to 30827.
static bool epoch_seconds_to_systemtime(int64_t p_seconds, SYSTEMTIME& r_time)
{
	MCDateTime t_datetime;
	epoch_seconds_to_datetime(p_seconds, t_datetime);
	if (t_datetime . year < 1601 || t_datetime . year > 30827)
		return false;
	r_time . wYear = (WORD)t_datetime . year;
	r_time . wMonth = (WORD)t_datetime . month;
	r_time . wDayOfWeek = 0;
	r_time . wDay = (WORD)t_datetime . day;
	r_time . wHour = (WORD)t_datetime . hour;
	r_time . wMinute = (WORD)t_datetime . minute;
	r_time . wSecond = (WORD)t_datetime . second;
	r_time . wMilliseconds = 0;
	return true;
}

static int64_t systemtime_to_epoch_seconds(const SYSTEMTIME& p_time)
{
	MCDateTime t_datetime;
	t_datetime . year = p_time . wYear;
	t_datetime . month = p_time . wMonth;
	t_datetime . day = p_time . wDay;
	t_datetime . hour = p_time . wHour;
	t_datetime . minute = p_time . wMinute;
	t_datetime . second = p_time . wSecond;
	t_datetime . bias = 0;
	return datetime_to_epoch_seconds(t_datetime);
}

// The offset of the time zone's standard time from universal time, in
// seconds (east is positive, as in MCDateTime's bias).
static int64_t standard_time_offset(void)
{
	TIME_ZONE_INFORMATION t_zone;
	if (GetTimeZoneInformation(&t_zone) == TIME_ZONE_ID_INVALID)
		return 0;
	return -(int64_t)(t_zone . Bias + t_zone . StandardBias) * 60;
}

static void universal_to_local_any_year(MCDateTime& x_datetime)
{
	int64_t t_universal, t_local;
	t_universal = datetime_to_epoch_seconds(x_datetime);

	SYSTEMTIME t_universal_time, t_local_time;
	if (epoch_seconds_to_systemtime(t_universal, t_universal_time) &&
		SystemTimeToTzSpecificLocalTime(NULL, &t_universal_time, &t_local_time))
		t_local = systemtime_to_epoch_seconds(t_local_time);
	else
		t_local = t_universal + standard_time_offset();

	epoch_seconds_to_datetime(t_local, x_datetime);
	x_datetime . bias = (int4)((t_local - t_universal) / 60);
}

static void local_to_universal_any_year(MCDateTime& x_datetime)
{
	int64_t t_local, t_universal;
	t_local = datetime_to_epoch_seconds(x_datetime);

	SYSTEMTIME t_local_time, t_universal_time;
	if (epoch_seconds_to_systemtime(t_local, t_local_time) &&
		TzSpecificLocalTimeToSystemTime(NULL, &t_local_time, &t_universal_time))
		t_universal = systemtime_to_epoch_seconds(t_universal_time);
	else
		t_universal = t_local - standard_time_offset();

	epoch_seconds_to_datetime(t_universal, x_datetime);
}

bool MCS_datetimetolocal(MCDateTime& x_datetime)
{
	struct tm t_universal_datetime;
	datetime_to_tm(false, x_datetime, t_universal_datetime);

	__time64_t t_time;
	t_time = _mkgmtime64(&t_universal_datetime);

	struct tm t_local_tm;
	if (t_time == -1 || _localtime64_s(&t_local_tm, &t_time) != 0)
	{
		universal_to_local_any_year(x_datetime);
		return true;
	}

	tm_to_datetime(true, t_local_tm, x_datetime);

	return true;
}

bool MCS_datetimetouniversal(MCDateTime& x_datetime)
{
	struct tm t_local_datetime;
	datetime_to_tm(true, x_datetime, t_local_datetime);

	__time64_t t_universal_time;
	t_universal_time = _mktime64(&t_local_datetime);

	struct tm t_universal_tm;
	if (t_universal_time == -1 || _gmtime64_s(&t_universal_tm, &t_universal_time) != 0)
	{
		local_to_universal_any_year(x_datetime);
		return true;
	}

	tm_to_datetime(false, t_universal_tm, x_datetime);

	return true;
}

bool MCS_datetimetoseconds(const MCDateTime& p_datetime, double& r_seconds)
{
	struct tm t_universal_tm;
	datetime_to_tm(false, p_datetime, t_universal_tm);

	__time64_t t_universal_time;
	t_universal_time = _mkgmtime64(&t_universal_tm);
	if (t_universal_time == -1)
		t_universal_time = datetime_to_epoch_seconds(p_datetime);

	r_seconds = (double)t_universal_time;

	return true;
}

bool MCS_secondstodatetime(double p_seconds, MCDateTime& r_datetime)
{
	// About 31 million years either way: further than any calendar date, and
	// within what the conversions below can hold.
	if (!(fabs(p_seconds) < 1e15))
		return false;

	__time64_t t_universal_time;
	t_universal_time = (__time64_t)floor(p_seconds + 0.5);

	struct tm t_universal_tm;
	if (_gmtime64_s(&t_universal_tm, &t_universal_time) != 0)
	{
		epoch_seconds_to_datetime(t_universal_time, r_datetime);
		return true;
	}

	tm_to_datetime(false, t_universal_tm, r_datetime);

	return true;
}

////////////////////////////////////////////////////////////////////////////////

static void windows_query_locale(LCTYPE p_type, MCAutoStringRef& r_text)
{
	// (the length has the null at the end in it)
	int t_length;
	t_length = GetLocaleInfoW(LOCALE_USER_DEFAULT, p_type, NULL, 0);

	MCAutoArray<unichar_t> t_chars;
	if (t_length > 1 && t_chars . New(t_length) &&
		GetLocaleInfoW(LOCALE_USER_DEFAULT, p_type, (LPWSTR)t_chars . Ptr(), t_length) != 0)
		/* UNCHECKED */ MCStringCreateWithChars(t_chars . Ptr(), t_length - 1, &r_text);
	else
		r_text = kMCEmptyString;
}

// The form that says what Windows' one does (dateformat.cpp)
static void windows_query_format(LCTYPE p_type, MCDateTimePattern p_kind, const char *p_exact, MCAutoStringRef& r_format)
{
	MCAutoStringRef t_pattern;
	windows_query_locale(p_type, t_pattern);
	/* UNCHECKED */ MCDateTimeFormatFromPattern(p_kind, *t_pattern, p_exact, &r_format);
}

static void windows_fetch_locale(MCDateTimeLocale& r_locale)
{
	// OK-2007-05-23: Fix for bug 5035. Adjusted to ensure that first element of weekday names is always Sunday.
	windows_query_locale(LOCALE_SDAYNAME7, r_locale . weekday_names[0]);
	windows_query_locale(LOCALE_SABBREVDAYNAME7, r_locale . abbrev_weekday_names[0]);

	for (uint4 t_index = 0; t_index < 6; ++t_index)
	{
		windows_query_locale(LOCALE_SDAYNAME1 + t_index, r_locale . weekday_names[t_index + 1]);
		windows_query_locale(LOCALE_SABBREVDAYNAME1 + t_index, r_locale . abbrev_weekday_names[t_index + 1]);
	}

	for(uint4 t_index = 0; t_index < 12; ++t_index)
	{
		windows_query_locale(LOCALE_SMONTHNAME1 + t_index, r_locale . month_names[t_index]);
		windows_query_locale(LOCALE_SABBREVMONTHNAME1 + t_index, r_locale . abbrev_month_names[t_index]);
	}

	windows_query_format(LOCALE_SSHORTDATE, MCDateTimePattern::kWindowsDate, "^", r_locale . date_formats[0]);
	windows_query_format(LOCALE_SLONGDATE, MCDateTimePattern::kWindowsDate, "", r_locale . date_formats[2]);

	// The abbreviated date is the long one with the abbreviated names
	MCAutoStringRef t_abbreviated;
	if (MCStringMutableCopy(*r_locale . date_formats[2], &t_abbreviated))
	{
		/* UNCHECKED */ MCStringFindAndReplaceChar(*t_abbreviated, 'A', 'a', kMCStringOptionCompareExact);
		/* UNCHECKED */ MCStringFindAndReplaceChar(*t_abbreviated, 'B', 'b', kMCStringOptionCompareExact);
		/* UNCHECKED */ MCStringCopy(*t_abbreviated, &r_locale . date_formats[1]);
	}

	// AL-2013-02-08: [[ Bug 9942 ]] Allow appropriate versions of Windows to retrieve the short time format.
	LCTYPE t_short_time;
	t_short_time = MCOSVersionGetCurrent() >= MCOSVersionMake(6,1,0) ? LOCALE_SSHORTTIME : LOCALE_STIMEFORMAT;
	windows_query_format(t_short_time, MCDateTimePattern::kWindowsTime, "!", r_locale . time_formats[0]);
	windows_query_format(LOCALE_STIMEFORMAT, MCDateTimePattern::kWindowsTime, "!", r_locale . time_formats[1]);

	r_locale . time24_formats[0] = *r_locale . time_formats[1];
	r_locale . time24_formats[1] = *r_locale . time_formats[1];

	// AL-2013-02-08: [[ Bug 9945 ]] Retrieve locale-specific AM & PM designators.
	windows_query_locale(LOCALE_S1159, r_locale . time_morning_suffix);
	windows_query_locale(LOCALE_S2359, r_locale . time_evening_suffix);
}

const MCDateTimeLocale *MCS_getdatetimelocale(void)
{
	static MCDateTimeLocale *s_locale = nil;
	if (s_locale == nil)
	{
		s_locale = new (nothrow) MCDateTimeLocale;
		windows_fetch_locale(*s_locale);
	}
	return s_locale;
}

MCLocaleRef MCS_getsystemlocale()
{
	// Get the identifier for the system locale
	LCID t_system_lcid;
	t_system_lcid = GetUserDefaultLCID();

	// Create a locale object
	MCLocaleRef t_locale;
	/* UNCHECKED */ MCLocaleCreateWithLCID(t_system_lcid, t_locale);
	return t_locale;
}

////////////////////////////////////////////////////////////////////////////////
