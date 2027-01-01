/* Copyright (C) 2027 OXT-Beyond contributors.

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

// Dates and times in the Mac's time zones (syscfdate.cpp), against CFGregorianDate, which
// the engine had them from and which Apple has called old since macOS 10.10

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dateformat.h"

#if defined(TARGET_PLATFORM_MACOS_X)

#include <CoreFoundation/CoreFoundation.h>

#include <math.h>
#include <random>
#include <string>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace
{

OXTDateTime OldFromSeconds(CFTimeZoneRef p_zone, CFAbsoluteTime p_seconds)
{
	CFGregorianDate t_date = CFAbsoluteTimeGetGregorianDate(p_seconds, p_zone);
	int4 t_bias = p_zone != NULL ? (int4)CFTimeZoneGetSecondsFromGMT(p_zone, p_seconds) / 60 : 0;
	return { t_date.year, t_date.month, t_date.day, t_date.hour, t_date.minute, (int4)t_date.second, t_bias };
}

CFAbsoluteTime OldToSeconds(CFTimeZoneRef p_zone, const OXTDateTime& p_datetime)
{
	CFGregorianDate t_date;
	t_date.year = p_datetime.year;
	t_date.month = p_datetime.month;
	t_date.day = p_datetime.day;
	t_date.hour = p_datetime.hour;
	t_date.minute = p_datetime.minute;
	t_date.second = p_datetime.second;
	return CFGregorianDateGetAbsoluteTime(t_date, p_zone);
}

std::string TextOf(const OXTDateTime& p_datetime)
{
	char t_text[100];
	snprintf(t_text, sizeof(t_text), "%d-%d-%d %d:%d:%d, bias %d", p_datetime.year, p_datetime.month, p_datetime.day,
		p_datetime.hour, p_datetime.minute, p_datetime.second, p_datetime.bias);
	return t_text;
}

bool SameToSeconds(CFTimeZoneRef p_zone, const OXTDateTime& p_datetime)
{
	return OXTMacDateTimeToSeconds(p_zone, p_datetime) == OldToSeconds(p_zone, p_datetime);
}

// A time as a date, that date as a time, and the date that universal time has then as a time
// in the zone: it may be one that the clocks there left out
bool SameAsOld(CFTimeZoneRef p_zone, CFAbsoluteTime p_seconds)
{
	OXTDateTime t_new, t_old = OldFromSeconds(p_zone, p_seconds);
	OXTMacDateTimeFromSeconds(p_zone, p_seconds, t_new);
	return TextOf(t_new) == TextOf(t_old) && SameToSeconds(p_zone, t_old) && SameToSeconds(p_zone, OldFromSeconds(NULL, p_seconds));
}

std::string NameOf(CFTimeZoneRef p_zone)
{
	char t_name[100] = "universal time";
	if (p_zone != NULL)
		CFStringGetCString(CFTimeZoneGetName(p_zone), t_name, sizeof(t_name), kCFStringEncodingUTF8);
	return t_name;
}

}

TEST(MacDate, EveryTimeZone)
{
	std::mt19937_64 t_random(1);
	std::uniform_real_distribution<double> t_any(-5e9, 5e9);

	CFArrayRef t_names = CFTimeZoneCopyKnownNames();
	EXPECT_GT(CFArrayGetCount(t_names), 300);
	size_t t_changes = 0;
	for(CFIndex i = 0; i < CFArrayGetCount(t_names); i++)
	{
		CFTimeZoneRef t_zone = CFTimeZoneCreateWithName(NULL, (CFStringRef)CFArrayGetValueAtIndex(t_names, i), false);
		if (t_zone == NULL)
			continue;

		// (the first that is wrong says enough of a zone)
		CFAbsoluteTime t_wrong = NAN;
		for(int j = 0; j < 40 && isnan(t_wrong); j++)
		{
			CFAbsoluteTime t_time = floor(t_any(t_random));
			if (!SameAsOld(t_zone, t_time))
				t_wrong = t_time;
		}

		// Around each change of the clocks, from 1930 to 2040
		CFAbsoluteTime t_change = -71.0 * 365 * 86400;
		while(isnan(t_wrong))
		{
			CFAbsoluteTime t_next = CFTimeZoneGetNextDaylightSavingTimeTransition(t_zone, t_change);
			if (t_next <= t_change || t_next > 39.0 * 365 * 86400)
				break;
			t_change = t_next;
			t_changes++;
			for(double t_near : { -7200.0, -3600.0, -1800.0, -1.0, -0.25, 0.0, 1.0, 1800.0, 3599.0, 3600.0, 7200.0, 10800.0, 39600.0 })
				if (isnan(t_wrong) && !SameAsOld(t_zone, t_change + t_near))
					t_wrong = t_change + t_near;
		}

		if (!isnan(t_wrong))
		{
			OXTDateTime t_new;
			OXTMacDateTimeFromSeconds(t_zone, t_wrong, t_new);
			ADD_FAILURE() << NameOf(t_zone) << ", " << std::to_string(t_wrong) << ": " << TextOf(t_new) << " and not " << TextOf(OldFromSeconds(t_zone, t_wrong));
		}
		CFRelease(t_zone);
	}
	CFRelease(t_names);
	EXPECT_GT(t_changes, 1000u);
}

TEST(MacDate, UniversalTime)
{
	// (Further away a number does not hold every second, and the old call lost more of them
	// on an Intel Mac than on one of Apple's)
	std::mt19937_64 t_random(2);
	for(double t_far : { 1e3, 1e6, 1e9, 1e12, 1e15, 9e15 })
	{
		std::uniform_real_distribution<double> t_any(-t_far, t_far);
		for(int i = 0; i < 3000; i++)
		{
			// (with a part of a second, and without)
			CFAbsoluteTime t_time = i % 2 == 0 ? t_any(t_random) : floor(t_any(t_random));
			ASSERT_TRUE(SameAsOld(NULL, t_time)) << std::to_string(t_time) << ": " << TextOf(OldFromSeconds(NULL, t_time));
		}
	}

	// The days of the calendar, from before its beginning, and those at its ends
	for(int4 t_year : { INT32_MIN + 2001, -4713, -400, -101, -100, -4, -1, 0, 1, 4, 100, 400, 1582, 1600, 1700, 1899, 1900, 1904, 1970, 2000, 2001, 2026, 2100, 9999, 30828, INT32_MAX - 1, INT32_MAX })
		for(int4 t_month = 1; t_month <= 12; t_month++)
			for(int4 t_day : { 1, 15, 28, 29, 30, 31 })
			{
				OXTDateTime t_datetime = { t_year, t_month, t_day, 23, 59, 59, 0 };
				EXPECT_TRUE(SameToSeconds(NULL, t_datetime)) << TextOf(t_datetime);
			}

	// (The old call put the first 2001 years after the last ones: it counts from the year 2001,
	// and has no room for that many)
	EXPECT_EQ(-67768101546278400.0, OXTMacDateTimeToSeconds(NULL, { INT32_MIN, 1, 1, 0, 0, 0, 0 }));
	EXPECT_EQ(-67768038432374400.0, OXTMacDateTimeToSeconds(NULL, { INT32_MIN + 2000, 1, 1, 0, 0, 0, 0 }));

	OXTDateTime t_first;
	OXTMacDateTimeFromSeconds(NULL, 0, t_first);
	EXPECT_EQ("2001-1-1 0:0:0, bias 0", TextOf(t_first));
}

// "convert 1e300 from seconds to dateItems", whose answer says little. The days are the old
// call's. It lost seconds of the time of day in its sums, and even minutes
TEST(MacDate, WhatIsNoTime)
{
	struct { double seconds; const char *text; } const t_times[] = {
		{ 6.8e16, "2147483647-6-20 0:53:20, bias 0" }, { -6.8e16, "2140135078-7-15 23:6:40, bias 0" },
		{ 1e17, "2147483647-9-7 9:46:40, bias 0" }, { -1e17, "1126095446-4-27 14:13:20, bias 0" },
		{ 1e18, "2147483647-10-25 1:46:40, bias 0" }, { -1e18, "-1623965434-3-10 22:13:20, bias 0" },
		{ 8.9e18, "2147483647-8-17 6:13:20, bias 0" }, { -8.9e18, "1438070826-5-18 17:46:40, bias 0" },
	};
	for(auto& t_time : t_times)
	{
		OXTDateTime t_new, t_old = OldFromSeconds(NULL, t_time.seconds);
		OXTMacDateTimeFromSeconds(NULL, t_time.seconds, t_new);
		EXPECT_EQ(t_time.text, TextOf(t_new)) << t_time.seconds;
		EXPECT_TRUE(t_new.year == t_old.year && t_new.month == t_old.month && t_new.day == t_old.day) << t_time.seconds << ": " << TextOf(t_old);
	}
	for(double t_time : { 1e19, -1e19, 1e300, -1e300, (double)INFINITY, (double)-INFINITY, (double)NAN })
	{
		OXTDateTime t_new;
		OXTMacDateTimeFromSeconds(NULL, t_time, t_new);
		EXPECT_TRUE(t_new.month >= 1 && t_new.month <= 12 && t_new.day >= 1 && t_new.day <= 31 && t_new.hour >= 0 && t_new.hour < 24 &&
				t_new.minute >= 0 && t_new.minute < 60 && t_new.second >= 0 && t_new.second < 60 && t_new.bias == 0) << t_time << ": " << TextOf(t_new);
	}
}

#endif
