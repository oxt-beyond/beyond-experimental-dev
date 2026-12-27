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

#ifndef __MC_TIME64__
#define __MC_TIME64__

// OXT-Beyond: dates in 64 bits where the C library's time_t has 32.
//
// 32-bit x86 Linux (glibc 2.31, the i386 build's floor) has a 32-bit time_t,
// so its mktime, timegm, gmtime and localtime reach only from 13 December
// 1901 to 19 January 2038, and from 2038 time() and gettimeofday() overflow.
// These functions give the 64-bit builds' answers there:
//
// - universal time is pure arithmetic (calendardays.h, as glibc's own), so
//   it holds for every year an int holds;
// - local time inside the native range is the C library's, byte for byte as
//   before. After it, the zone's rule is read off the last whole year the C
//   library knows (2037): its changes to and from daylight saving time, as
//   "the n-th or last such weekday of that month at that time", checked
//   against the years before it, are carried on, which is what a 64-bit
//   glibc does with the rule at the end of the zone's file; a zone with no
//   change that year keeps its offset. A zone whose changes follow no such
//   rule (Gaza's and Hebron's, set by Ramadan) keeps the offset it has at the end of
//   2037. Before the native range the zone keeps the offset it has at the
//   range's start (December 1901), where a 64-bit glibc may have the zone's
//   earlier entries (local mean time, or a first standard time), so local
//   times there can differ by that difference. Universal time never differs.
//
// The functions compile on every Linux, so that engine/test/test_time64.cpp
// can hold them to the host's 64-bit C library; only an engine whose time_t
// has 32 bits (sysunxdate.cpp, dsklnx.cpp) uses them.

#include <stdint.h>
#include <time.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "calendardays.h"

namespace MCTime64
{
	using MCCalendar::CivilFromDays;
	using MCCalendar::DaysFromCivil;
	using MCCalendar::DaysInMonth;
	using MCCalendar::FloorDiv;
	using MCCalendar::WeekdayFromDays;

	// gmtime: the universal time of t, into r_tm (tm_gmtoff 0, tm_isdst 0,
	// tm_zone "GMT", as glibc's). False where the year does not fit an int.
	inline bool GmTime(int64_t t, struct tm& r_tm)
	{
		int64_t t_days = FloorDiv(t, 86400);
		int64_t t_secs = t - t_days * 86400;
		int64_t t_year;
		int t_month, t_day;
		CivilFromDays(t_days, t_year, t_month, t_day);
		if (t_year - 1900 < INT_MIN || t_year - 1900 > INT_MAX)
			return false;
		r_tm.tm_year = (int)(t_year - 1900);
		r_tm.tm_mon = t_month - 1;
		r_tm.tm_mday = t_day;
		r_tm.tm_hour = (int)(t_secs / 3600);
		r_tm.tm_min = (int)(t_secs / 60 % 60);
		r_tm.tm_sec = (int)(t_secs % 60);
		r_tm.tm_wday = WeekdayFromDays(t_days);
		r_tm.tm_yday = (int)(t_days - DaysFromCivil(t_year, 1, 1));
		r_tm.tm_isdst = 0;
		r_tm.tm_gmtoff = 0;
		r_tm.tm_zone = "GMT";
		return true;
	}

	// timegm: the seconds of the universal time x_tm holds, whose fields may
	// be out of their ranges (month 13, day 0, second 60) as timegm allows;
	// x_tm is then normalised, as timegm does. False where the result's year
	// does not fit an int.
	inline bool TimeGm(struct tm& x_tm, int64_t& r_t)
	{
		int64_t t_year = (int64_t)x_tm.tm_year + 1900;
		int64_t t_month = x_tm.tm_mon;
		t_year += FloorDiv(t_month, 12);
		t_month -= FloorDiv(t_month, 12) * 12;
		int64_t t_days = DaysFromCivil(t_year, t_month + 1, 1) + (int64_t)x_tm.tm_mday - 1;
		int64_t t = t_days * 86400 + (int64_t)x_tm.tm_hour * 3600 + (int64_t)x_tm.tm_min * 60 + (int64_t)x_tm.tm_sec;
		struct tm t_tm;
		if (!GmTime(t, t_tm))
			return false;
		x_tm = t_tm;
		r_t = t;
		return true;
	}

	// A zone's state at a moment: its offset from universal time, whether
	// that is daylight saving time, and its abbreviation
	struct Regime
	{
		long offset;
		int isdst;
		const char *zone;
	};

	inline bool SameRegime(const Regime& a, const Regime& b)
	{
		return a.offset == b.offset && a.isdst == b.isdst;
	}

	// The C library's regime at t, which its time_t must hold
	inline bool NativeRegime(int64_t t, Regime& r_regime)
	{
		time_t t_native = (time_t)t;
		struct tm t_tm;
		if (localtime_r(&t_native, &t_tm) == NULL)
			return false;
		r_regime.offset = t_tm.tm_gmtoff;
		r_regime.isdst = t_tm.tm_isdst;
		r_regime.zone = t_tm.tm_zone;
		return true;
	}

	// A yearly change of regime: in wall-clock time of the regime before it,
	// at "seconds" into the "week"-th (5: the last) "wday" of "month"
	struct Change
	{
		int month, week, wday;
		int64_t seconds;
		Regime before, after;
		int64_t at;		// where it was read: its first second in that year
	};

	// The rule a zone follows after the native range: no change (count 0,
	// "fixed" for good), or two changes a year
	struct Rule
	{
		int count;
		Regime fixed;
		Change change[2];
	};

	// The first second of the regime after p_change in the year p_year
	inline int64_t ChangeInYear(const Change& p_change, int64_t p_year)
	{
		int64_t t_first = DaysFromCivil(p_year, p_change.month, 1);
		int t_day = 1 + (p_change.wday - WeekdayFromDays(t_first) + 7) % 7 + 7 * (p_change.week - 1);
		while (t_day > DaysInMonth(p_year, p_change.month))
			t_day -= 7;
		return (t_first + t_day - 1) * 86400 + p_change.seconds - p_change.before.offset;
	}

	// The year's last native second, or p_max
	inline int64_t EndOfYear(int64_t p_year, int64_t p_max)
	{
		int64_t t_end = DaysFromCivil(p_year + 1, 1, 1) * 86400 - 1;
		return t_end < p_max ? t_end : p_max;
	}

	// Reads the zone's rule off the last whole native year. Always gives a
	// rule: one it cannot read as two yearly changes is the offset at that
	// year's end, for good.
	inline bool ReadFutureRule(int64_t p_min, int64_t p_max, Rule& r_rule)
	{
		struct tm t_tm;
		if (!GmTime(p_max - 86400, t_tm))
			return false;
		int64_t t_year = (int64_t)t_tm.tm_year + 1900 - 1;
		int64_t t_start = DaysFromCivil(t_year, 1, 1) * 86400;
		int64_t t_end = EndOfYear(t_year, p_max);

		r_rule.count = 0;
		if (!NativeRegime(t_end, r_rule.fixed))
			return false;
		if (t_start - 3 * 366 * 86400 < p_min)
			return true;

		Change t_changes[2];
		int t_count = 0;
		Regime t_before;
		if (!NativeRegime(t_start, t_before))
			return false;
		for (int64_t t = t_start; t < t_end; t += 86400)
		{
			int64_t t_next = t + 86400 < t_end ? t + 86400 : t_end;
			Regime t_after;
			if (!NativeRegime(t_next, t_after))
				return false;
			if (SameRegime(t_before, t_after))
				continue;
			if (t_count == 2)
				return true;

			// the first second of the new regime, between t and t_next
			int64_t t_low = t, t_high = t_next;
			while (t_high - t_low > 1)
			{
				int64_t t_mid = t_low + (t_high - t_low) / 2;
				Regime t_at;
				if (!NativeRegime(t_mid, t_at))
					return false;
				if (SameRegime(t_at, t_before))
					t_low = t_mid;
				else
					t_high = t_mid;
			}
			Regime t_new;
			if (!NativeRegime(t_high, t_new))
				return false;
			// two changes within a day follow no yearly rule
			if (!SameRegime(t_new, t_after))
				return true;

			Change& t_change = t_changes[t_count++];
			t_change.at = t_high;
			t_change.before = t_before;
			t_change.after = t_new;
			t_before = t_new;
		}
		if (t_count != 2 || !SameRegime(t_changes[1].after, t_changes[0].before))
			return true;

		// A change is read as "the n-th (or last) such weekday of the month,
		// so many seconds in", and a zone may count those seconds from a day
		// before or after the one the change falls on ("the last Thursday at
		// 24:00", "an hour before the last Sunday"). Each such reading is
		// tried against the years before, back to 28 of them, and the one
		// that holds furthest back is the zone's rule; one that does not hold
		// for the two years before is no rule.
		int64_t t_back = 28;
		while (t_back > 0 && DaysFromCivil(t_year - t_back, 1, 1) * 86400 - 86400 * 3 < p_min)
			t_back--;
		for (int i = 0; i < 2; i++)
		{
			static const int kShifts[] = { 0, 1, -1, 2 };
			Change t_best;
			int64_t t_best_run = 0;
			for (int k = 0; k < 4; k++)
			{
				struct tm t_wall;
				if (!GmTime(t_changes[i].at + t_changes[i].before.offset - kShifts[k] * 86400, t_wall))
					return false;
				Change t_reading = t_changes[i];
				t_reading.month = t_wall.tm_mon + 1;
				t_reading.wday = t_wall.tm_wday;
				t_reading.seconds = t_wall.tm_hour * 3600 + t_wall.tm_min * 60 + t_wall.tm_sec + kShifts[k] * 86400;
				int t_week = (t_wall.tm_mday - 1) / 7 + 1;
				bool t_is_last = t_wall.tm_mday + 7 > DaysInMonth(t_year, t_reading.month);
				for (int t_try = 0; t_try < 2; t_try++)
				{
					if (t_try == 0 && t_week == 5)
						continue;
					if (t_try == 1 && !t_is_last)
						continue;
					t_reading.week = t_try == 0 ? t_week : 5;
					int64_t t_run = 0;
					for (int64_t y = t_year - 1; y >= t_year - t_back; y--)
					{
						int64_t t_at = ChangeInYear(t_reading, y);
						Regime t_b, t_a;
						if (!NativeRegime(t_at - 1, t_b) || !NativeRegime(t_at, t_a))
							return false;
						if (!SameRegime(t_b, t_reading.before) || !SameRegime(t_a, t_reading.after))
							break;
						t_run++;
					}
					if (t_run > t_best_run)
					{
						t_best_run = t_run;
						t_best = t_reading;
					}
				}
			}
			if (t_best_run < 2)
				return true;
			t_changes[i] = t_best;
		}

		r_rule.count = 2;
		r_rule.change[0] = t_changes[0];
		r_rule.change[1] = t_changes[1];
		return true;
	}

	// The rule, read once for each TZ the process has: reading it asks the C
	// library some four hundred times. The abbreviations are copied, since
	// the C library frees its own when TZ changes. (Like the C library's
	// localtime, not for two threads at once.)
	inline bool FutureRule(int64_t p_min, int64_t p_max, Rule& r_rule)
	{
		static bool s_valid = false;
		static char s_tz[256];
		static int64_t s_min, s_max;
		static Rule s_rule;
		static char s_zones[5][16];

		const char *t_tz = getenv("TZ");
		if (t_tz == NULL)
			t_tz = "\x01";
		if (!s_valid || s_min != p_min || s_max != p_max || strncmp(s_tz, t_tz, sizeof(s_tz)) != 0 ||
			strlen(t_tz) >= sizeof(s_tz))
		{
			s_valid = false;
			if (!ReadFutureRule(p_min, p_max, s_rule))
				return false;
			Regime *t_regimes[5] = { &s_rule.fixed, &s_rule.change[0].before, &s_rule.change[0].after,
									 &s_rule.change[1].before, &s_rule.change[1].after };
			for (int i = 0; i < (s_rule.count == 0 ? 1 : 5); i++)
			{
				strncpy(s_zones[i], t_regimes[i]->zone != NULL ? t_regimes[i]->zone : "", sizeof(s_zones[i]) - 1);
				s_zones[i][sizeof(s_zones[i]) - 1] = '\0';
				t_regimes[i]->zone = s_zones[i];
			}
			strncpy(s_tz, t_tz, sizeof(s_tz) - 1);
			s_tz[sizeof(s_tz) - 1] = '\0';
			s_min = p_min;
			s_max = p_max;
			s_valid = strlen(t_tz) < sizeof(s_tz);
		}
		r_rule = s_rule;
		return true;
	}

	// The regime the rule gives at t
	inline bool RuleRegime(const Rule& p_rule, int64_t t, Regime& r_regime)
	{
		if (p_rule.count == 0)
		{
			r_regime = p_rule.fixed;
			return true;
		}
		struct tm t_utc;
		if (!GmTime(t, t_utc))
			return false;
		int64_t t_year = (int64_t)t_utc.tm_year + 1900;
		if (t < ChangeInYear(p_rule.change[0], t_year))
			r_regime = p_rule.change[0].before;
		else if (t < ChangeInYear(p_rule.change[1], t_year))
			r_regime = p_rule.change[0].after;
		else
			r_regime = p_rule.change[1].after;
		return true;
	}

	// The regime at any t: the C library's inside [p_min, p_max], the rule's
	// after it, and before it the one at p_min
	inline bool RegimeAt(int64_t t, int64_t p_min, int64_t p_max, Regime& r_regime)
	{
		if (t >= p_min && t <= p_max)
			return NativeRegime(t, r_regime);
		if (t < p_min)
			return NativeRegime(p_min, r_regime);
		Rule t_rule;
		return FutureRule(p_min, p_max, t_rule) && RuleRegime(t_rule, t, r_regime);
	}

	// localtime: the local time of t, into r_tm. The C library's
	// localtime_r answers for every t in [p_min, p_max] (the range its time_t
	// holds).
	inline bool LocalTime(int64_t t, struct tm& r_tm, int64_t p_min, int64_t p_max)
	{
		if (t >= p_min && t <= p_max)
		{
			time_t t_native = (time_t)t;
			return localtime_r(&t_native, &r_tm) != NULL;
		}

		Regime t_regime;
		if (!RegimeAt(t, p_min, p_max, t_regime))
			return false;
		if (!GmTime(t + t_regime.offset, r_tm))
			return false;
		r_tm.tm_gmtoff = t_regime.offset;
		r_tm.tm_isdst = t_regime.isdst;
		r_tm.tm_zone = t_regime.zone;
		return true;
	}

	// mktime: the seconds of the local time x_tm holds (fields may be out of
	// range, tm_isdst -1 to let the zone decide), with x_tm normalised, as
	// mktime does. A time whose wall clock is well inside the native range
	// goes to the C library's mktime unchanged, so it gives what it always
	// gave, failure included. Outside it, the wall clock is read in each
	// regime the zone has there, and the reading that the zone agrees with
	// is taken: where two do (the hour a clock is put back through), the one
	// tm_isdst names, else the earlier (glibc's own choice there depends on
	// the calls made before it); where none does (the hour a clock skips),
	// the one tm_isdst names, else the regime before the skip, as glibc.
	inline bool MkTime(struct tm& x_tm, int64_t& r_t, int64_t p_min, int64_t p_max)
	{
		struct tm t_wall = x_tm;
		int64_t t_wall_seconds;
		if (!TimeGm(t_wall, t_wall_seconds))
			return false;

		if (t_wall_seconds >= p_min + 2 * 86400 && t_wall_seconds <= p_max - 2 * 86400)
		{
			x_tm.tm_wday = -1;
			time_t t_native = mktime(&x_tm);
			if (t_native == (time_t)-1 && x_tm.tm_wday == -1)
				return false;
			r_t = (int64_t)t_native;
			return true;
		}

		Regime t_regimes[2];
		int t_count = 1;
		if (t_wall_seconds < p_min + 2 * 86400)
		{
			if (!NativeRegime(p_min, t_regimes[0]))
				return false;
		}
		else
		{
			Rule t_rule;
			if (!FutureRule(p_min, p_max, t_rule))
				return false;
			if (t_rule.count == 0)
				t_regimes[0] = t_rule.fixed;
			else
			{
				t_regimes[0] = t_rule.change[0].before;
				t_regimes[1] = t_rule.change[0].after;
				t_count = 2;
			}
		}

		int64_t t_valid[2];
		Regime t_valid_regime[2];
		int t_valid_count = 0;
		for (int i = 0; i < t_count; i++)
		{
			int64_t t = t_wall_seconds - t_regimes[i].offset;
			Regime t_at;
			if (!RegimeAt(t, p_min, p_max, t_at))
				return false;
			if (SameRegime(t_at, t_regimes[i]))
			{
				t_valid[t_valid_count] = t;
				t_valid_regime[t_valid_count++] = t_regimes[i];
			}
		}

		int64_t t;
		if (t_valid_count == 1)
			t = t_valid[0];
		else if (t_valid_count == 2)
		{
			if (x_tm.tm_isdst >= 0 && (t_valid_regime[1].isdst != 0) == (x_tm.tm_isdst != 0) &&
				(t_valid_regime[0].isdst != 0) != (x_tm.tm_isdst != 0))
				t = t_valid[1];
			else if (x_tm.tm_isdst >= 0 && (t_valid_regime[0].isdst != 0) == (x_tm.tm_isdst != 0))
				t = t_valid[0];
			else
				t = t_valid[0] < t_valid[1] ? t_valid[0] : t_valid[1];
		}
		else if (t_count == 1)
			t = t_wall_seconds - t_regimes[0].offset;
		else
		{
			// the skipped hour: read in the regime tm_isdst names, else in
			// the one before a clock goes forward, which has the smaller
			// offset
			int t_pick = t_regimes[0].offset < t_regimes[1].offset ? 0 : 1;
			if (x_tm.tm_isdst >= 0 && (t_regimes[0].isdst != 0) != (t_regimes[1].isdst != 0))
				t_pick = (t_regimes[0].isdst != 0) == (x_tm.tm_isdst != 0) ? 0 : 1;
			t = t_wall_seconds - t_regimes[t_pick].offset;
		}

		struct tm t_result;
		if (!LocalTime(t, t_result, p_min, p_max))
			return false;
		x_tm = t_result;
		r_t = t;
		return true;
	}
}

#endif
