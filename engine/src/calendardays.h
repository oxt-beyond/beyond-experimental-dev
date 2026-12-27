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

#ifndef CALENDARDAYS_H
#define CALENDARDAYS_H

#include <stdint.h>

// The calendar as numbers: which day a date is, counted from 1 January 1970, and which
// date a day is. It is the Gregorian calendar for all years, also for those before it was
// introduced, and it has a year 0, as the C libraries of all platforms have it. The
// functions hold for every year that an int holds.
//
// (DaysFromCivil and CivilFromDays are Howard Hinnant's days_from_civil and
// civil_from_days.)

namespace MCCalendar
{
	// The quotient that is rounded down, also below zero
	inline int64_t FloorDiv(int64_t a, int64_t b)
	{
		int64_t q = a / b;
		if ((a % b != 0) && ((a < 0) != (b < 0)))
			q -= 1;
		return q;
	}

	// The days from 1 January 1970 to y-m-d. m is from 1 to 12, and d may be any number:
	// the days before and after the month's follow on
	inline int64_t DaysFromCivil(int64_t y, int64_t m, int64_t d)
	{
		y -= m <= 2 ? 1 : 0;
		int64_t era = FloorDiv(y, 400);
		int64_t yoe = y - era * 400;
		int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
		int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
		return era * 146097 + doe - 719468;
	}

	inline void CivilFromDays(int64_t z, int64_t& r_y, int& r_m, int& r_d)
	{
		z += 719468;
		int64_t era = FloorDiv(z, 146097);
		int64_t doe = z - era * 146097;
		int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
		int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
		int64_t mp = (5 * doy + 2) / 153;
		r_d = (int)(doy - (153 * mp + 2) / 5 + 1);
		r_m = (int)(mp < 10 ? mp + 3 : mp - 9);
		r_y = yoe + era * 400 + (r_m <= 2 ? 1 : 0);
	}

	inline bool IsLeap(int64_t y)
	{
		return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
	}

	// m is from 1 to 12
	inline int DaysInMonth(int64_t y, int m)
	{
		static const int kDays[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
		return m == 2 && IsLeap(y) ? 29 : kDays[m - 1];
	}

	// 0 is Sunday, as tm_wday
	inline int WeekdayFromDays(int64_t z)
	{
		return (int)(z + 4 - FloorDiv(z + 4, 7) * 7);
	}
}

#endif
