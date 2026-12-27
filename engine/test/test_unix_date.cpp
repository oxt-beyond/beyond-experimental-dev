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

// OXT-Beyond: Linux' own part of dates and times (sysunxdate.cpp): from the local time to
// universal time and back, and from seconds. The time zones are given by their rules, so
// that no file of a zone is needed.

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(__linux__) && !defined(__ANDROID__)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "date.h"
#include "osspec.h"

#include <math.h>
#include <stdlib.h>
#include <time.h>

#include <string>

namespace
{

class unix_date : public ::testing::Test
{
protected:
	void SetUp() override
	{
		const char *t_zone = getenv("TZ");
		m_had_zone = t_zone != nullptr;
		if (m_had_zone)
			m_zone = t_zone;
	}

	void TearDown() override
	{
		if (m_had_zone)
			SetZone(m_zone.c_str());
		else
		{
			unsetenv("TZ");
			tzset();
		}
	}

	static void SetZone(const char *p_zone)
	{
		setenv("TZ", p_zone, 1);
		tzset();
	}

	// The seconds of a local time
	static double Seconds(int p_year, int p_month, int p_day, int p_hour, int p_minute)
	{
		MCDateTime t_datetime = { p_year, p_month, p_day, p_hour, p_minute, 0, 0 };
		double t_seconds = 0;
		EXPECT_TRUE(MCS_datetimetouniversal(t_datetime));
		EXPECT_TRUE(MCS_datetimetoseconds(t_datetime, t_seconds));
		return t_seconds;
	}

	// The same after a date in summer and one in winter, which must not make a difference
	static double SecondsAfterOthers(int p_year, int p_month, int p_day, int p_hour, int p_minute)
	{
		double t_seconds = Seconds(p_year, p_month, p_day, p_hour, p_minute);
		for (int t_month = 1; t_month <= 12; t_month++)
		{
			Seconds(2020, t_month, 15, 12, 0);
			EXPECT_EQ(Seconds(p_year, p_month, p_day, p_hour, p_minute), t_seconds) << "after month " << t_month;
		}
		return t_seconds;
	}

	// The local time, with the minutes that it is ahead of universal time
	static std::string Local(double p_seconds)
	{
		MCDateTime t_datetime = {};
		EXPECT_TRUE(MCS_secondstodatetime(p_seconds, t_datetime));
		EXPECT_TRUE(MCS_datetimetolocal(t_datetime));
		char t_text[80];
		snprintf(t_text, sizeof(t_text), "%d-%d-%d %d:%02d:%02d %d", t_datetime.year, t_datetime.month, t_datetime.day,
				 t_datetime.hour, t_datetime.minute, t_datetime.second, t_datetime.bias);
		return t_text;
	}

private:
	bool m_had_zone;
	std::string m_zone;
};

// The east coast of the USA, middle Europe, and Lord Howe Island, whose clocks change by half
// an hour
const char *kNewYork = "EST5EDT,M3.2.0,M11.1.0";
const char *kBerlin = "CET-1CEST,M3.5.0,M10.5.0/3";
const char *kLordHowe = "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0";

}

TEST_F(unix_date, an_hour_that_comes_twice)
{
	SetZone(kNewYork);
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 11, 1, 0, 59)), "2026-11-1 0:59:00 -240");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 11, 1, 1, 0)), "2026-11-1 1:00:00 -240");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 11, 1, 1, 30)), "2026-11-1 1:30:00 -240");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 11, 1, 1, 59)), "2026-11-1 1:59:00 -240");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 11, 1, 2, 0)), "2026-11-1 2:00:00 -300");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 11, 2, 1, 30)), "2026-11-2 1:30:00 -300");

	SetZone(kBerlin);
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 10, 25, 2, 30)), "2026-10-25 2:30:00 120");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 10, 25, 3, 0)), "2026-10-25 3:00:00 60");

	SetZone(kLordHowe);
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 4, 5, 1, 29)), "2026-4-5 1:29:00 660");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 4, 5, 1, 30)), "2026-4-5 1:30:00 660");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 4, 5, 1, 59)), "2026-4-5 1:59:00 660");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 4, 5, 2, 0)), "2026-4-5 2:00:00 630");
}

TEST_F(unix_date, an_hour_that_does_not_come)
{
	SetZone(kNewYork);
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 3, 8, 1, 59)), "2026-3-8 1:59:00 -300");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 3, 8, 2, 0)), "2026-3-8 3:00:00 -240");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 3, 8, 2, 30)), "2026-3-8 3:30:00 -240");
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 3, 8, 3, 0)), "2026-3-8 3:00:00 -240");

	SetZone(kBerlin);
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 3, 29, 2, 30)), "2026-3-29 3:30:00 120");

	SetZone(kLordHowe);
	EXPECT_EQ(Local(SecondsAfterOthers(2026, 10, 4, 2, 15)), "2026-10-4 2:45:00 660");
}

TEST_F(unix_date, every_other_time_is_the_c_library_s)
{
	// Every 25 minutes of a year, there and back
	for (const char *t_zone : { "UTC0", kNewYork, kBerlin, kLordHowe, "<+0530>-5:30" })
	{
		SetZone(t_zone);
		int t_not_back = 0;
		for (time_t t = 1767225600; t < 1767225600 + 366 * 86400; t += 25 * 60)
		{
			struct tm t_tm;
			ASSERT_NE(localtime_r(&t, &t_tm), nullptr);
			double t_seconds = Seconds(t_tm.tm_year + 1900, t_tm.tm_mon + 1, t_tm.tm_mday, t_tm.tm_hour, t_tm.tm_min);
			if (t_seconds != (double)t)
			{
				// (the second time that an hour comes)
				EXPECT_EQ(t_tm.tm_isdst, 0) << t_zone << " " << t;
				t_not_back++;
			}
		}
		EXPECT_LE(t_not_back, 3) << t_zone;
	}
}

TEST_F(unix_date, seconds_before_1970)
{
	SetZone("UTC0");
	EXPECT_EQ(Local(0), "1970-1-1 0:00:00 0");
	EXPECT_EQ(Local(-1), "1969-12-31 23:59:59 0");
	EXPECT_EQ(Local(-2), "1969-12-31 23:59:58 0");
	EXPECT_EQ(Local(-86400), "1969-12-31 0:00:00 0");
	EXPECT_EQ(Local(-2208988800.0), "1900-1-1 0:00:00 0");

	// To the nearest second, as after 1970
	EXPECT_EQ(Local(1.4), "1970-1-1 0:00:01 0");
	EXPECT_EQ(Local(1.5), "1970-1-1 0:00:02 0");
	EXPECT_EQ(Local(-1.4), "1969-12-31 23:59:59 0");
	EXPECT_EQ(Local(-1.6), "1969-12-31 23:59:58 0");

	for (double t = -5e9; t < 5e9; t += 12345677)
	{
		MCDateTime t_datetime = {};
		double t_back = 0;
		ASSERT_TRUE(MCS_secondstodatetime(t, t_datetime));
		ASSERT_TRUE(MCS_datetimetoseconds(t_datetime, t_back));
		ASSERT_EQ(t_back, t);
	}
}

TEST_F(unix_date, seconds_that_are_no_date)
{
	MCDateTime t_datetime = {};
	for (double t_seconds : { 1e17, -1e17, 1e300, -1e300, (double)INFINITY, -(double)INFINITY, (double)NAN })
		EXPECT_FALSE(MCS_secondstodatetime(t_seconds, t_datetime)) << t_seconds;
}

#endif
