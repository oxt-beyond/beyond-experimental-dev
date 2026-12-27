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


#include "date.h"

#include <math.h>
#include <sys/time.h>
#include <time.h>

#if defined(_ANDROID_MOBILE) && !defined(__LP64__)
#include <time64.h>
#define sys_time_t time64_t
#define sys_localtime localtime64
#define sys_mktime mktime64
#define sys_gmtime gmtime64
#define sys_timegm timegm64
#elif defined(__EMSCRIPTEN__)
#include <time.h>
#define sys_time_t time_t
#define sys_localtime localtime
#define sys_mktime em_mktime
#define sys_gmtime gmtime
#define sys_timegm em_timegm
#elif (defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)) && defined(__TIMESIZE) && __TIMESIZE == 32
// OXT-Beyond: 32-bit x86 Linux, whose glibc (2.31, the i386 build's floor)
// has a 32-bit time_t: dates before 13 December 1901 and from 19 January
// 2038 failed to convert, and from 2038 the clock itself overflows. The
// conversions go through mctime64.h in 64 bits instead, which leaves every
// date inside that range to the C library as before, and the clock is read
// in 64 bits (MCS_unixnow). The 64-bit builds use the branch below.
#include <time.h>
#include "mctime64.h"
#define sys_time_t int64_t
#define kSysTime64Min ((int64_t)INT32_MIN)
#define kSysTime64Max ((int64_t)INT32_MAX)
#define SYS_TIME64 1
#elif defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)
// OXT-Beyond: 64-bit Linux. Only mktime is not the C library's: what glibc
// gives in the hour that comes twice, or not at all, when the clocks are
// changed depends on the dates that were converted before.
#include <time.h>
#include "mctime64.h"
#define sys_time_t time_t
#define kSysTime64Min INT64_MIN
#define kSysTime64Max INT64_MAX
#define sys_localtime localtime
#define sys_gmtime gmtime
#define sys_timegm timegm
#elif defined(_DARWIN_SERVER) || defined(_ANDROID_MOBILE)
#include <time.h>
#define sys_time_t time_t
#define sys_localtime localtime
#define sys_mktime mktime
#define sys_gmtime gmtime
#define sys_timegm timegm
#else
#error 'sysunxdate.cpp' not supported on this platform
#endif

#if defined(__EMSCRIPTEN__)
// Emscripten's mktime and timegm give tm_year + 1900 to JavaScript's Date
// (new Date() and Date.UTC()), which reads a year from 0 to 99 as 1900 to
// 1999, so the web engine converted the year 99 as 1999 where the desktop
// engines convert it as 99. The calendar repeats every 400 years, leap days
// and weekdays included (146097 days, which is 20871 weeks), so such a year
// is converted 400 years later and moved back. The years 400 to 499 come
// before every time zone's first rule, as the years 0 to 99 do, so their
// offset from UTC is the same. On failure the tm is left as it was.
static const int kEmYearShift = 400;
static const time_t kEmYearShiftSeconds = (time_t)146097 * 24 * 60 * 60;

static time_t em_convert_tm(time_t (*p_convert)(struct tm *), struct tm *x_tm)
{
	if (x_tm -> tm_year < 0 - 1900 || x_tm -> tm_year > 99 - 1900)
		return p_convert(x_tm);

	x_tm -> tm_year += kEmYearShift;
	time_t t = p_convert(x_tm);
	x_tm -> tm_year -= kEmYearShift;
	if (t == -1)
		return -1;
	return t - kEmYearShiftSeconds;
}

static time_t em_mktime(struct tm *x_tm)
{
	return em_convert_tm(mktime, x_tm);
}

static time_t em_timegm(struct tm *x_tm)
{
	return em_convert_tm(timegm, x_tm);
}
#endif

#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)
// As the C library's: a failed mktime returns -1 and leaves tm_wday as it was
// (the callers set it to -1)
static sys_time_t sys_mktime(struct tm *x_tm)
{
	int64_t t;
	struct tm t_tm = *x_tm;
	if (!MCTime64::MkTime(t_tm, t, kSysTime64Min, kSysTime64Max))
		return -1;
	*x_tm = t_tm;
	return t;
}
#endif

#if defined(SYS_TIME64)
// The calls below in 64 bits, as the C library makes them: a failed timegm
// returns -1 and leaves tm_wday as it was, and gmtime and localtime return a
// static tm, or NULL.
static sys_time_t sys_timegm(struct tm *x_tm)
{
	int64_t t;
	struct tm t_tm = *x_tm;
	if (!MCTime64::TimeGm(t_tm, t))
		return -1;
	*x_tm = t_tm;
	return t;
}

static struct tm *sys_gmtime(const sys_time_t *p_time)
{
	static struct tm s_tm;
	if (!MCTime64::GmTime(*p_time, s_tm))
		return NULL;
	return &s_tm;
}

static struct tm *sys_localtime(const sys_time_t *p_time)
{
	static struct tm s_tm;
	if (!MCTime64::LocalTime(*p_time, s_tm, kSysTime64Min, kSysTime64Max))
		return NULL;
	return &s_tm;
}

#include <sys/syscall.h>
#include <unistd.h>

// The clock in 64 bits: the kernel's clock_gettime64 (Linux 5.1 and later)
// where there is one, else gettimeofday, which is right until 2038.
static bool sys_now64(int64_t& r_seconds, int64_t& r_nanoseconds)
{
#if defined(SYS_clock_gettime64)
	struct { int64_t tv_sec; int64_t tv_nsec; } t_time;
	if (syscall(SYS_clock_gettime64, CLOCK_REALTIME, &t_time) == 0)
	{
		r_seconds = t_time.tv_sec;
		r_nanoseconds = t_time.tv_nsec;
		return true;
	}
#endif
	struct timeval t_tv;
	if (gettimeofday(&t_tv, NULL) != 0)
		return false;
	r_seconds = t_tv.tv_sec;
	r_nanoseconds = (int64_t)t_tv.tv_usec * 1000;
	return true;
}

real8 MCS_unixnow(void)
{
	int64_t t_seconds, t_nanoseconds;
	if (!sys_now64(t_seconds, t_nanoseconds))
		return 0;
	return (real8)t_seconds + (real8)t_nanoseconds / 1000000000.0;
}

bool MCS_unixlocaltime(struct tm& r_tm)
{
	int64_t t_seconds, t_nanoseconds;
	if (!sys_now64(t_seconds, t_nanoseconds))
		return false;
	return MCTime64::LocalTime(t_seconds, r_tm, kSysTime64Min, kSysTime64Max);
}

#define sys_now() ((sys_time_t)MCS_unixnow())
#elif defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)
real8 MCS_unixnow(void)
{
	struct timeval t_time;
	gettimeofday(&t_time, NULL);
	return t_time.tv_sec + (real8)t_time.tv_usec / 1000000.0;
}

bool MCS_unixlocaltime(struct tm& r_tm)
{
	time_t t_now = time(NULL);
	return localtime_r(&t_now, &r_tm) != NULL;
}

#define sys_now() time(NULL)
#else
#define sys_now() time(NULL)
#endif

////////////////////////////////////////////////////////////////////////////////

static void tm_to_datetime(bool p_local, const struct tm *p_tm, MCDateTime& r_datetime)
{
	r_datetime . year = 1900 + p_tm -> tm_year;
	r_datetime . month = p_tm -> tm_mon + 1;
	r_datetime . day = p_tm -> tm_mday;
	r_datetime . hour = p_tm -> tm_hour;
	r_datetime . minute = p_tm -> tm_min;
	r_datetime . second = p_tm -> tm_sec;
	
	// MW-2008-03-15: [[ Bug 6075 ]] The bias member is actually in minutes not hours, so this should
	//   be a division by 60.
	if (p_local)
		r_datetime . bias = p_tm -> tm_gmtoff / 60;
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

////////////////////////////////////////////////////////////////////////////////

void MCS_getlocaldatetime(MCDateTime& r_datetime)
{
	struct tm *tmp; 
	sys_time_t t;
	
	t = sys_now();
	tmp = sys_localtime(&t);
	if (tmp == NULL)
		return;
	tm_to_datetime(true, tmp, r_datetime);
}

// OXT-Beyond: for "the microseconds" (osspec.h). The clock the engine's own
// (MCS_time: dsklnx.cpp, mblandroidprocess.cpp, em-system.cpp) reads, so
// that "the microseconds" and "the milliseconds" agree
real8 MCS_microseconds(void)
{
#if defined(SYS_TIME64)
	int64_t t_seconds, t_nanoseconds;
	if (!sys_now64(t_seconds, t_nanoseconds))
		return 0;
	return t_seconds * 1000000.0 + t_nanoseconds / 1000;
#endif
	struct timeval t_time;
	gettimeofday(&t_time, NULL);
	return t_time.tv_sec * 1000000.0 + t_time.tv_usec;
}

bool MCS_datetimetouniversal(MCDateTime& x_datetime)
{
	struct tm tm_local ;
	datetime_to_tm( true, x_datetime, tm_local);
	
	// -1 is the error, but also 23:59:59 UTC on 31 December 1969, which
	// failed to convert: on success mktime and timegm set tm_wday.
	tm_local . tm_wday = -1;
	sys_time_t t;
	t = sys_mktime(&tm_local);
	
	if ( t == -1 && tm_local . tm_wday == -1 )
		return (false);
	
	struct tm *tm_uni ;
	tm_uni = sys_gmtime(&t);
	if (tm_uni == NULL)
		return false;
	
	tm_to_datetime(false, tm_uni, x_datetime) ;
	return (true);
}

bool MCS_datetimetolocal(MCDateTime& x_datetime)
{
	struct tm tmp;
	datetime_to_tm(false, x_datetime, tmp);		// Adjust the datetime to tm format
	
	// MW-2008-03-15: [[ Bug 6075 ]] 'mktime' converts local time to seconds, but we need to convert universal
	//   time to seconds. To do this we use the glibc function 'timegm'.
	tmp . tm_wday = -1;								// (see MCS_datetimetouniversal)
	sys_time_t t;
	t = sys_timegm(&tmp);							// Convert the tm struct to time_t (number of seconds);
	if (t == -1 && tmp . tm_wday == -1)
		return false;
	
	struct tm *ltm;
	ltm = sys_localtime(&t);						// Create a tm format structure from the time_t returned above
	if (ltm == NULL)
		return false;
	tm_to_datetime(true, ltm, x_datetime); 		// And convert back to the datetime that Rev wants.
	
	return ( true ); 
}

bool MCS_datetimetoseconds(const MCDateTime& x_datetime, double& r_seconds)
{
	struct tm tmp;
	datetime_to_tm(false, x_datetime, tmp);
	
	// MW-2008-03-15: [[ Bug 6075 ]] 'mktime' converts local time to seconds, but we need to convert universal
	//   time to seconds. To do this we use the glibc function 'timegm'.
	tmp . tm_wday = -1;		// (see MCS_datetimetouniversal)
	sys_time_t t ;
	t = sys_timegm(&tmp);
	if ( t == -1 && tmp . tm_wday == -1 )
		return False ;
	r_seconds = (double)t ;
	return True ;
}

bool MCS_secondstodatetime(double p_seconds, MCDateTime& r_datetime)
{
	// Beyond the years an int holds there is no date (and the cast would be
	// undefined)
	if (!(p_seconds > -67767976233532800.0 && p_seconds < 67767976233532800.0))
		return false;

	// To the nearest second. (A cast alone goes towards 1970, so that every date before it
	// came out one second late.)
	sys_time_t t;
	t = (sys_time_t)floor(p_seconds + 0.5);

	struct tm *tmp;
	
	tmp = sys_gmtime(&t);
	if (tmp == NULL)
		return false;
	tm_to_datetime(false, tmp, r_datetime);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////
