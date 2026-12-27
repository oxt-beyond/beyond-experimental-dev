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

#include "gtest/gtest.h"

// mctime64.h gives 32-bit Linux (time_t of 32 bits) the dates of the 64-bit
// builds. Where the host's time_t has 64 bits, the host's C library is the
// answer it must give: its universal time for every second, and its local
// time from 1902 on, with the native range narrowed to what a 32-bit time_t
// holds, so that the code a 32-bit engine runs outside that range runs here.
// Before 1902 the zone keeps its offset of December 1901, which differs from
// a 64-bit C library where the zone's earlier entries (local mean time)
// apply; that is documented in mctime64.h and not compared.

#if defined(__linux__)

// (The header is written for the C library of Linux: Windows' struct tm has
// no tm_gmtoff)
#include "mctime64.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const int64_t kMin32 = (int64_t)INT32_MIN;
static const int64_t kMax32 = (int64_t)INT32_MAX;

static bool HostHas64BitTime()
{
	return sizeof(time_t) >= 8;
}

static void ExpectSameTm(const struct tm& p_a, const struct tm& p_b, int64_t t)
{
	EXPECT_EQ(p_a.tm_year, p_b.tm_year) << "t = " << t;
	EXPECT_EQ(p_a.tm_mon, p_b.tm_mon) << "t = " << t;
	EXPECT_EQ(p_a.tm_mday, p_b.tm_mday) << "t = " << t;
	EXPECT_EQ(p_a.tm_hour, p_b.tm_hour) << "t = " << t;
	EXPECT_EQ(p_a.tm_min, p_b.tm_min) << "t = " << t;
	EXPECT_EQ(p_a.tm_sec, p_b.tm_sec) << "t = " << t;
	EXPECT_EQ(p_a.tm_wday, p_b.tm_wday) << "t = " << t;
	EXPECT_EQ(p_a.tm_yday, p_b.tm_yday) << "t = " << t;
	EXPECT_EQ(p_a.tm_isdst, p_b.tm_isdst) << "t = " << t;
	EXPECT_EQ(p_a.tm_gmtoff, p_b.tm_gmtoff) << "t = " << t;
	EXPECT_STREQ(p_a.tm_zone, p_b.tm_zone) << "t = " << t;
}

// A fixed sequence of seconds, so that a failure can be run again
static int64_t NextSeconds(uint64_t& x_state, int64_t p_from, int64_t p_to)
{
	x_state = x_state * 6364136223846793005ULL + 1442695040888963407ULL;
	return p_from + (int64_t)((x_state >> 11) % (uint64_t)(p_to - p_from));
}

static int64_t SecondsOf(int p_year, int p_month, int p_day)
{
	return MCTime64::DaysFromCivil(p_year, p_month, p_day) * 86400;
}

class SetZone
{
public:
	SetZone(const char *p_zone)
	{
		const char *t_old = getenv("TZ");
		m_had = t_old != NULL;
		if (m_had)
			strncpy(m_old, t_old, sizeof(m_old) - 1);
		m_old[sizeof(m_old) - 1] = '\0';
		setenv("TZ", p_zone, 1);
		tzset();
	}
	~SetZone()
	{
		if (m_had)
			setenv("TZ", m_old, 1);
		else
			unsetenv("TZ");
		tzset();
	}
private:
	bool m_had;
	char m_old[256];
};

static bool ZoneInstalled(const char *p_zone)
{
	char t_path[512];
	snprintf(t_path, sizeof(t_path), "/usr/share/zoneinfo/%s", p_zone);
	return access(t_path, R_OK) == 0;
}

// Zones of both hemispheres, with half-hour offsets and half-hour daylight
// saving, with none, with rules that count from another day (Cairo, Nuuk,
// Jerusalem, Santiago), with daylight saving in winter (Dublin), and ones
// that gave daylight saving up not long ago (Moscow, Istanbul, Sao Paulo),
// where the rule must be the zone's last and not an earlier year's.
static const char *kZones[] =
{
	"UTC", "America/New_York", "America/Los_Angeles", "Europe/London",
	"Europe/Berlin", "Asia/Kolkata", "Australia/Lord_Howe", "Pacific/Auckland",
	"Europe/Moscow", "Europe/Istanbul", "America/Sao_Paulo", "Africa/Cairo",
	"America/Nuuk", "Asia/Jerusalem", "America/Santiago", "Europe/Dublin",
	"America/Havana", "Australia/Sydney", "Asia/Tehran", "Pacific/Chatham",
};

TEST(time64, days_and_weekdays)
{
	EXPECT_EQ(MCTime64::DaysFromCivil(1970, 1, 1), 0);
	EXPECT_EQ(MCTime64::DaysFromCivil(2000, 3, 1), 11017);
	EXPECT_EQ(MCTime64::DaysFromCivil(1776, 7, 4), -70672);
	EXPECT_EQ(MCTime64::WeekdayFromDays(0), 4);                                   // Thursday
	EXPECT_EQ(MCTime64::WeekdayFromDays(MCTime64::DaysFromCivil(1776, 7, 4)), 4);  // Thursday
	EXPECT_EQ(MCTime64::WeekdayFromDays(MCTime64::DaysFromCivil(2038, 1, 19)), 2); // Tuesday
	for (int64_t z = -800000; z <= 800000; z += 997)
	{
		int64_t y;
		int m, d;
		MCTime64::CivilFromDays(z, y, m, d);
		EXPECT_EQ(MCTime64::DaysFromCivil(y, m, d), z);
	}
}

TEST(time64, gmtime_is_the_host_s)
{
	if (!HostHas64BitTime())
		return;
	uint64_t t_state = 1;
	for (int i = 0; i < 200000; i++)
	{
		int64_t t = NextSeconds(t_state, -(1LL << 40), 1LL << 40);
		time_t t_native = (time_t)t;
		struct tm t_host, t_ours;
		ASSERT_TRUE(gmtime_r(&t_native, &t_host) != NULL);
		ASSERT_TRUE(MCTime64::GmTime(t, t_ours));
		ExpectSameTm(t_host, t_ours, t);
	}
}

TEST(time64, timegm_is_the_host_s)
{
	if (!HostHas64BitTime())
		return;
	// Fields out of their ranges too, as the engine's conversions make them
	static const int kCases[][6] =
	{
		{ 1776, 6, 4, 12, 0, 0 }, { 1901, 11, 13, 20, 45, 51 }, { 1901, 11, 13, 20, 45, 52 },
		{ 2038, 0, 19, 3, 14, 7 }, { 2038, 0, 19, 3, 14, 8 }, { 2100, 1, 29, 0, 0, 0 },
		{ 2400, 1, 29, 23, 59, 60 }, { 99, 9, 24, 14, 30, 5 }, { 2026, 12, 0, 0, 0, 0 },
		{ 2026, -1, 1, 0, 0, 0 }, { 2026, 0, 0, 0, 0, 0 }, { 2026, 0, 1, 24, 60, 60 },
		{ 2026, 0, 1, -1, -1, -1 }, { 1, 0, 1, 0, 0, 0 }, { 9999, 11, 31, 23, 59, 59 },
	};
	for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); i++)
	{
		struct tm t_host;
		memset(&t_host, 0, sizeof(t_host));
		t_host.tm_year = kCases[i][0] - 1900;
		t_host.tm_mon = kCases[i][1];
		t_host.tm_mday = kCases[i][2];
		t_host.tm_hour = kCases[i][3];
		t_host.tm_min = kCases[i][4];
		t_host.tm_sec = kCases[i][5];
		struct tm t_ours = t_host;
		time_t t_expected = timegm(&t_host);
		int64_t t;
		ASSERT_TRUE(MCTime64::TimeGm(t_ours, t)) << "case " << i;
		EXPECT_EQ((int64_t)t_expected, t) << "case " << i;
		ExpectSameTm(t_host, t_ours, t);
	}
}

// Inside the native range LocalTime is the C library's, untouched
TEST(time64, inside_the_range_the_c_library_answers)
{
	for (size_t z = 0; z < sizeof(kZones) / sizeof(kZones[0]); z++)
	{
		if (!ZoneInstalled(kZones[z]))
			continue;
		SetZone t_zone(kZones[z]);
		uint64_t t_state = 7 + z;
		for (int i = 0; i < 20000; i++)
		{
			int64_t t = NextSeconds(t_state, kMin32, kMax32);
			time_t t_native = (time_t)t;
			struct tm t_host, t_ours;
			ASSERT_TRUE(localtime_r(&t_native, &t_host) != NULL);
			ASSERT_TRUE(MCTime64::LocalTime(t, t_ours, kMin32, kMax32));
			ExpectSameTm(t_host, t_ours, t);
		}
	}
}

// From 2038 on: what a 64-bit C library gives, in every zone, to the year 2400
TEST(time64, after_2038_local_time_is_the_64_bit_one)
{
	if (!HostHas64BitTime())
		return;
	for (size_t z = 0; z < sizeof(kZones) / sizeof(kZones[0]); z++)
	{
		if (!ZoneInstalled(kZones[z]))
			continue;
		SetZone t_zone(kZones[z]);
		uint64_t t_state = 100 + z;
		for (int i = 0; i < 50000; i++)
		{
			int64_t t = NextSeconds(t_state, kMax32 - 86400 * 3, SecondsOf(2401, 1, 1));
			time_t t_native = (time_t)t;
			struct tm t_host, t_ours;
			ASSERT_TRUE(localtime_r(&t_native, &t_host) != NULL);
			ASSERT_TRUE(MCTime64::LocalTime(t, t_ours, kMin32, kMax32));
			ExpectSameTm(t_host, t_ours, t);
			if (HasFailure())
				return;
		}
	}
}

static void ExpectMkTimeIsTheHosts(int64_t p_from, int64_t p_to)
{
	for (size_t z = 0; z < sizeof(kZones) / sizeof(kZones[0]); z++)
	{
		if (!ZoneInstalled(kZones[z]))
			continue;
		SetZone t_zone(kZones[z]);
		uint64_t t_state = 200 + z;
		for (int i = 0; i < 20000; i++)
		{
			// a wall clock time, as a date and time a script converts
			struct tm t_wall;
			int64_t t_seconds = NextSeconds(t_state, p_from, p_to);
			ASSERT_TRUE(MCTime64::GmTime(t_seconds, t_wall));
			t_wall.tm_isdst = -1;

			struct tm t_host = t_wall, t_ours = t_wall;
			t_host.tm_wday = -1;
			time_t t_expected = mktime(&t_host);
			ASSERT_FALSE(t_expected == (time_t)-1 && t_host.tm_wday == -1);
			int64_t t;
			ASSERT_TRUE(MCTime64::MkTime(t_ours, t, kMin32, kMax32));
			if ((int64_t)t_expected != t)
			{
				// The hour a clock is put back through comes twice, and
				// which of the two glibc takes depends on the calls made
				// before. Ours is always the first.
				EXPECT_LT(t, (int64_t)t_expected);
				time_t t_native = (time_t)t;
				struct tm t_other;
				ASSERT_TRUE(localtime_r(&t_native, &t_other) != NULL);
				EXPECT_TRUE(t_other.tm_hour == t_host.tm_hour && t_other.tm_min == t_host.tm_min &&
							t_other.tm_mday == t_host.tm_mday && t_other.tm_gmtoff > t_host.tm_gmtoff)
						<< kZones[z] << " " << t_seconds << ": " << t_expected << " and " << t;
				ExpectSameTm(t_other, t_ours, t);
			}
			else
				ExpectSameTm(t_host, t_ours, t);
			if (testing::Test::HasFailure())
				return;
		}
	}
}

TEST(time64, inside_the_range_mktime_is_the_c_library_s)
{
	ExpectMkTimeIsTheHosts(SecondsOf(1902, 1, 1), SecondsOf(2038, 1, 1));
}

TEST(time64, after_2038_mktime_is_the_64_bit_one)
{
	if (HostHas64BitTime())
		ExpectMkTimeIsTheHosts(SecondsOf(2038, 1, 1), SecondsOf(2401, 1, 1));
}

// Before 1902 universal time is exact, and a local time and its mktime go
// round to the same second
TEST(time64, before_1902_local_time_goes_round)
{
	for (size_t z = 0; z < sizeof(kZones) / sizeof(kZones[0]); z++)
	{
		if (!ZoneInstalled(kZones[z]))
			continue;
		SetZone t_zone(kZones[z]);
		uint64_t t_state = 300 + z;
		for (int i = 0; i < 20000; i++)
		{
			int64_t t = NextSeconds(t_state, SecondsOf(1, 1, 1), kMin32 + 86400 * 3);
			struct tm t_local;
			ASSERT_TRUE(MCTime64::LocalTime(t, t_local, kMin32, kMax32));
			struct tm t_again = t_local;
			int64_t t_back;
			ASSERT_TRUE(MCTime64::MkTime(t_again, t_back, kMin32, kMax32));
			EXPECT_EQ(t, t_back) << kZones[z];
			if (HasFailure())
				return;
		}
	}
}

TEST(time64, utc_local_time_is_universal_time_everywhere)
{
	SetZone t_zone("UTC");
	uint64_t t_state = 400;
	for (int i = 0; i < 50000; i++)
	{
		int64_t t = NextSeconds(t_state, SecondsOf(1, 1, 1), SecondsOf(9999, 12, 31));
		struct tm t_local, t_utc;
		ASSERT_TRUE(MCTime64::LocalTime(t, t_local, kMin32, kMax32));
		ASSERT_TRUE(MCTime64::GmTime(t, t_utc));
		t_utc.tm_zone = t_local.tm_zone;	// "UTC" for the zone, "GMT" for gmtime
		ExpectSameTm(t_utc, t_local, t);
		if (HasFailure())
			return;
	}
}

// The hour that comes twice and the one that does not come are read as if the
// clocks had not been changed yet, whatever was asked before. With tm_isdst
// given, glibc answers the same way every time
TEST(time64, an_hour_that_comes_twice_or_not_at_all)
{
	static const struct { const char *zone; int y, mo, d, h, mi; bool twice; } kCases[] =
	{
		{ "America/New_York", 2026, 11, 1, 1, 30, true }, { "America/New_York", 2026, 3, 8, 2, 30, false },
		{ "Europe/London", 2026, 10, 25, 1, 30, true }, { "Europe/London", 2026, 3, 29, 1, 30, false },
		{ "Australia/Sydney", 2026, 4, 5, 2, 30, true }, { "Australia/Sydney", 2026, 10, 4, 2, 30, false },
		{ "America/Havana", 2026, 11, 1, 0, 2, true }, { "America/Havana", 2026, 3, 8, 0, 30, false },
		{ "Australia/Lord_Howe", 2026, 4, 5, 1, 45, true }, { "Australia/Lord_Howe", 2026, 10, 4, 2, 15, false },
		{ "America/New_York", 2040, 11, 4, 1, 30, true }, { "America/New_York", 2040, 3, 11, 2, 30, false },
		{ "Europe/London", 2040, 10, 28, 1, 30, true }, { "Europe/London", 2040, 3, 25, 1, 30, false },
		{ "Australia/Sydney", 2040, 4, 1, 2, 30, true }, { "Australia/Sydney", 2040, 10, 7, 2, 30, false },
		{ "America/Havana", 2040, 11, 4, 0, 2, true }, { "America/Havana", 2040, 3, 11, 0, 30, false },
		{ "Australia/Lord_Howe", 2040, 4, 1, 1, 45, true }, { "Australia/Lord_Howe", 2040, 10, 7, 2, 15, false },
	};
	for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); i++)
	{
		if (!ZoneInstalled(kCases[i].zone) || (kCases[i].y > 2037 && !HostHas64BitTime()))
			continue;
		SetZone t_zone(kCases[i].zone);
		struct tm t_wall;
		memset(&t_wall, 0, sizeof(t_wall));
		t_wall.tm_year = kCases[i].y - 1900;
		t_wall.tm_mon = kCases[i].mo - 1;
		t_wall.tm_mday = kCases[i].d;
		t_wall.tm_hour = kCases[i].h;
		t_wall.tm_min = kCases[i].mi;

		struct tm t_host = t_wall;
		t_host.tm_isdst = kCases[i].twice ? 1 : 0;
		int64_t t_expected = (int64_t)mktime(&t_host);
		for (int t_month = 0; t_month < 12; t_month++)
		{
			struct tm t_before;
			memset(&t_before, 0, sizeof(t_before));
			t_before.tm_year = 2020 - 1900;
			t_before.tm_mon = t_month;
			t_before.tm_mday = 15;
			t_before.tm_isdst = -1;
			mktime(&t_before);

			// as on 32-bit Linux, and as on 64-bit Linux
			for (int t_bits = 32; t_bits <= (HostHas64BitTime() ? 64 : 32); t_bits += 32)
			{
				struct tm t_ours = t_wall;
				t_ours.tm_isdst = -1;
				int64_t t;
				ASSERT_TRUE(MCTime64::MkTime(t_ours, t, t_bits == 32 ? kMin32 : INT64_MIN, t_bits == 32 ? kMax32 : INT64_MAX));
				EXPECT_EQ(t_expected, t) << "case " << i << " after month " << t_month << ", " << t_bits << " bits";
				ExpectSameTm(t_host, t_ours, t);
			}
		}
	}
}

// Answers a 64-bit glibc gives (2026-12-06, tzdata 2025b), pinned so that
// a 32-bit build, which has no 64-bit C library to ask, is held to them too.
// 2077-03-14 02:30 in New York is in the hour the clocks skip.
TEST(time64, pinned_answers_of_a_64_bit_c_library)
{
	static const struct { const char *zone; int y, mo, d, h, mi; int64_t t; int hour, isdst; long gmtoff; } kPins[] =
	{
		{"America/New_York", 2100,7,4,12,0, 4118400000LL, 12,1, -14400},
		{"America/New_York", 2038,1,19,3,14, 2147501640LL, 3,0, -18000},
		{"America/New_York", 2400,12,25,9,30, 13600535400LL, 9,0, -18000},
		{"America/New_York", 2077,3,14,2,30, 3382932600LL, 3,1, -14400},
		{"Europe/London", 2100,7,4,12,0, 4118382000LL, 12,1, 3600},
		{"Europe/London", 2038,1,19,3,14, 2147483640LL, 3,0, 0},
		{"Europe/London", 2400,12,25,9,30, 13600517400LL, 9,0, 0},
		{"Europe/London", 2077,3,14,2,30, 3382914600LL, 2,0, 0},
		{"Australia/Lord_Howe", 2100,7,4,12,0, 4118347800LL, 12,0, 37800},
		{"Australia/Lord_Howe", 2038,1,19,3,14, 2147444040LL, 3,1, 39600},
		{"Australia/Lord_Howe", 2400,12,25,9,30, 13600477800LL, 9,1, 39600},
		{"Australia/Lord_Howe", 2077,3,14,2,30, 3382875000LL, 2,1, 39600},
		{"Europe/Moscow", 2100,7,4,12,0, 4118374800LL, 12,0, 10800},
		{"Europe/Moscow", 2038,1,19,3,14, 2147472840LL, 3,0, 10800},
		{"Europe/Moscow", 2400,12,25,9,30, 13600506600LL, 9,0, 10800},
		{"America/Sao_Paulo", 2100,7,4,12,0, 4118396400LL, 12,0, -10800},
		{"America/Sao_Paulo", 2400,12,25,9,30, 13600528200LL, 9,0, -10800},
		{"Africa/Cairo", 2100,7,4,12,0, 4118374800LL, 12,1, 10800},
		{"Africa/Cairo", 2038,1,19,3,14, 2147476440LL, 3,0, 7200},
		{"Africa/Cairo", 2400,12,25,9,30, 13600510200LL, 9,0, 7200},
	};
	for (size_t i = 0; i < sizeof(kPins) / sizeof(kPins[0]); i++)
	{
		if (!ZoneInstalled(kPins[i].zone))
			continue;
		SetZone t_zone(kPins[i].zone);
		struct tm t_tm;
		memset(&t_tm, 0, sizeof(t_tm));
		t_tm.tm_year = kPins[i].y - 1900;
		t_tm.tm_mon = kPins[i].mo - 1;
		t_tm.tm_mday = kPins[i].d;
		t_tm.tm_hour = kPins[i].h;
		t_tm.tm_min = kPins[i].mi;
		t_tm.tm_isdst = -1;
		int64_t t;
		ASSERT_TRUE(MCTime64::MkTime(t_tm, t, kMin32, kMax32)) << i;
		EXPECT_EQ(t, kPins[i].t) << i;
		EXPECT_EQ(t_tm.tm_hour, kPins[i].hour) << i;
		EXPECT_EQ(t_tm.tm_isdst, kPins[i].isdst) << i;
		EXPECT_EQ(t_tm.tm_gmtoff, kPins[i].gmtoff) << i;

		struct tm t_local;
		ASSERT_TRUE(MCTime64::LocalTime(kPins[i].t, t_local, kMin32, kMax32)) << i;
		EXPECT_EQ(t_local.tm_gmtoff, kPins[i].gmtoff) << i;
		EXPECT_EQ(t_local.tm_hour, kPins[i].hour) << i;
	}
}

#endif
