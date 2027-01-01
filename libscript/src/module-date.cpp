/*                                                                     -*-c++-*-
Copyright (C) 2015 LiveCode Ltd.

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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include <foundation.h>
#include <foundation-auto.h>

#include <time.h>

#ifndef _WINDOWS
#  include <sys/time.h>
#else
#  include <windows.h>
#endif

#if defined(__WINDOWS__)
static bool
OXTDateGetTimeInfo(bool t_is_local,
                  struct tm & r_timeinfo,
                  long & r_timezone)
{
	time_t t_now;
	time(&t_now);

	/* Windows doesn't have localtime_r(), but it does have an equivalent
	 * function with the arguments in the opposite order! */
	if (0 != (t_is_local
	          ? localtime_s(&r_timeinfo, &t_now)
	          : gmtime_s(&r_timeinfo, &t_now)))
	{
		return false;
	}

	if (t_is_local)
	{
		/* The offset east of UTC now, summer time included, as tm_gmtoff
		 * gives it elsewhere: the local time read as if it were UTC, less
		 * the actual time. (_get_timezone() gives the standard-time
		 * offset, west of UTC.) */
		struct tm t_local = r_timeinfo;
		time_t t_local_as_utc = _mkgmtime(&t_local);
		if (t_local_as_utc == (time_t)-1)
		{
			return false;
		}
		r_timezone = (long)(t_local_as_utc - t_now);
	}
	else
	{
		r_timezone = 0;
	}

	return true;
}

#else
static bool
OXTDateGetTimeInfo(bool t_is_local,
                  struct tm & r_timeinfo,
                  long & r_timezone)
{
	time_t t_now;
	time (&t_now);

	if (NULL == (t_is_local
	             ? localtime_r(&t_now, &r_timeinfo)
	             : gmtime_r(&t_now, &r_timeinfo)))
	{
		return false;
	}

	/* The offset east of UTC, summer time included, which is 0 for UTC itself.
	 * (The global 'timezone' is the standard-time offset, west of UTC.) */
	r_timezone = r_timeinfo.tm_gmtoff;

	return true;
}

#endif

static void
OXTDateExecGetDate(bool t_is_local,
                  OXTProperListRef & r_datetime)
{
	struct tm t_timeinfo;
	long t_timezone;

	if (!OXTDateGetTimeInfo(t_is_local, t_timeinfo, t_timezone))
	{
		return;
	}

    // tm_mon is number of months since January
    t_timeinfo . tm_mon++;
    
    // tm_year is number of years since 1900
    t_timeinfo . tm_year += 1900;
    
	OXTAutoNumberRef t_year, t_month, t_day, t_hour, t_minute, t_second,
		t_gmtoff;
	if (!(OXTNumberCreateWithInteger (t_timeinfo.tm_year, &t_year) &&
	      OXTNumberCreateWithInteger (t_timeinfo.tm_mon, &t_month) &&
	      OXTNumberCreateWithInteger (t_timeinfo.tm_mday, &t_day) &&
	      OXTNumberCreateWithInteger (t_timeinfo.tm_hour, &t_hour) &&
	      OXTNumberCreateWithInteger (t_timeinfo.tm_min, &t_minute) &&
	      OXTNumberCreateWithInteger (t_timeinfo.tm_sec, &t_second) &&
	      OXTNumberCreateWithInteger (t_timezone, &t_gmtoff)))
		return;

	const OXTValueRef t_elements[] = {*t_year, *t_month, *t_day,
	                                 *t_hour, *t_minute, *t_second,
	                                 *t_gmtoff};

	if (!OXTProperListCreate (t_elements, 7, r_datetime))
        return;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTDateExecGetLocalDate (OXTProperListRef & r_datetime)
{
	OXTDateExecGetDate(true, r_datetime);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTDateExecGetUniversalDate(OXTProperListRef & r_datetime)
{
	OXTDateExecGetDate(false, r_datetime);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTDateExecGetUniversalTime (double& r_time)
{
#ifndef _WINDOWS
    struct timeval tv;
    
    gettimeofday(&tv, NULL);
    r_time = tv.tv_sec + (double)tv.tv_usec / 1000000.0;
#else
	SYSTEMTIME t_localtime;
	FILETIME t_filetime;
	GetLocalTime(&t_localtime);
	SystemTimeToFileTime(&t_localtime, &t_filetime);

	// The Win32 filetime counts 100ns intervals since 1st Jan 1601
	uint64_t t_time_win32;
	double t_time_unix;
	t_time_win32 = (uint64_t(t_filetime.dwHighDateTime) << 32) | t_filetime.dwLowDateTime;
	t_time_unix = (double(t_time_win32) / 10000000.0) - 11644473600.0;

	r_time = t_time_unix;
#endif
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_date_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_date_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
