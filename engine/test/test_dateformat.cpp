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

// OXT-Beyond: how dates and times are written and read (dateformat.h), and the forms that
// Windows and macOS have for them, which are translated on those platforms only. The
// patterns here are those that Windows 11 and macOS 15 have for these languages.

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dateformat.h"

#include <string>

namespace
{

void set_text(OXTAutoStringRef& r_text, const char *p_utf8)
{
	ASSERT_TRUE(OXTStringCreateWithBytes((const byte_t *)p_utf8, (uindex_t)strlen(p_utf8), kOXTStringEncodingUTF8, false, &r_text));
}

std::string text_of(OXTStringRef p_text)
{
	OXTAutoStringRefAsUTF8String t_utf8;
	if (p_text == nil || !t_utf8.Lock(p_text))
		return "(no text)";
	return *t_utf8;
}

class dateformat : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());

		static const char *kDays[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
		static const char *kMonths[] = { "January", "February", "March", "April", "May", "June", "July", "August",
										 "September", "October", "November", "December" };
		SetNames(english, kDays, kMonths);
		set_text(english.time_morning_suffix, "AM");
		set_text(english.time_evening_suffix, "PM");
	}

	// The abbreviated names are the first three characters
	static void SetNames(OXTDateTimeLocale& r_locale, const char * const p_days[7], const char * const p_months[12])
	{
		for (int i = 0; i < 7; i++)
		{
			set_text(r_locale.weekday_names[i], p_days[i]);
			ASSERT_TRUE(OXTStringCopySubstring(*r_locale.weekday_names[i], OXTRangeMake(0, 3), &r_locale.abbrev_weekday_names[i]));
		}
		for (int i = 0; i < 12; i++)
		{
			set_text(r_locale.month_names[i], p_months[i]);
			ASSERT_TRUE(OXTStringCopySubstring(*r_locale.month_names[i], OXTRangeMake(0, 3), &r_locale.abbrev_month_names[i]));
		}
	}

	// "year-month-day hour:minute:second bias", with "." for what was not read, and what is
	// left of the text; or "-"
	std::string Read(const char *p_format, const char *p_text, bool p_loose = true, const OXTDateTimeLocale *p_locale = nullptr)
	{
		OXTAutoStringRef t_format, t_text;
		set_text(t_format, p_format);
		set_text(t_text, p_text);

		OXTDateTime t_datetime = { -99, -99, -99, -99, -99, -99, -99 };
		uindex_t t_offset = 0;
		int t_items = 0;
		if (!OXTDateTimeRead(p_locale == nullptr ? english : *p_locale, *t_format, 35, p_loose, *t_text, t_offset, t_datetime, t_items))
		{
			EXPECT_EQ(t_offset, 0u);
			EXPECT_EQ(t_items, 0);
			EXPECT_EQ(t_datetime.bias, -99);
			return "-";
		}

		auto t_part = [&](int p_item, int4 p_value) {
			EXPECT_EQ((t_items & p_item) == 0, p_value == -99);
			return p_value == -99 ? std::string(".") : std::to_string(p_value);
		};
		std::string t_result = t_part(DATETIME_ITEM_YEAR, t_datetime.year) + "-" + t_part(DATETIME_ITEM_MONTH, t_datetime.month) +
				"-" + t_part(DATETIME_ITEM_DAY, t_datetime.day) + " " + t_part(DATETIME_ITEM_HOUR, t_datetime.hour) + ":" +
				t_part(DATETIME_ITEM_MINUTE, t_datetime.minute) + ":" + t_part(DATETIME_ITEM_SECOND, t_datetime.second);
		if (t_datetime.bias != 0)
			t_result += " " + std::to_string(t_datetime.bias);
		if (t_offset < OXTStringGetLength(*t_text))
		{
			OXTAutoStringRef t_rest;
			EXPECT_TRUE(OXTStringCopySubstring(*t_text, OXTRangeMakeMinMax(t_offset, OXTStringGetLength(*t_text)), &t_rest));
			t_result += "|" + text_of(*t_rest);
		}
		return t_result;
	}

	std::string Write(const char *p_format, const OXTDateTime& p_datetime, const OXTDateTimeLocale *p_locale = nullptr)
	{
		OXTAutoStringRef t_format, t_text;
		set_text(t_format, p_format);
		EXPECT_TRUE(OXTDateTimeWrite(p_locale == nullptr ? english : *p_locale, *t_format, p_datetime, &t_text));
		return text_of(*t_text);
	}

	std::string Pattern(OXTDateTimePattern p_kind, const char *p_pattern, const char *p_exact = "")
	{
		OXTAutoStringRef t_pattern, t_format;
		set_text(t_pattern, p_pattern);
		if (!OXTDateTimeFormatFromPattern(p_kind, *t_pattern, p_exact, &t_format))
			return "-";
		return text_of(*t_format);
	}

	std::string Date(const char *p_pattern) { return Pattern(OXTDateTimePattern::kWindowsDate, p_pattern); }
	std::string Time(const char *p_pattern) { return Pattern(OXTDateTimePattern::kWindowsTime, p_pattern); }
	std::string Unicode(const char *p_pattern) { return Pattern(OXTDateTimePattern::kUnicode, p_pattern); }

	OXTDateTimeLocale english;
};

const char *kItems = "!%#Y,%#m,%#d,%#H,%#M,%#S,%#w";
const char *kInternet = "!%a, %#d %b %Y %H:%M:%S %z";
const char *kShortDate = "^%#m/%#d/%y";
const char *kLongDate = "%A, %B %#d, %#Y";
const char *kLongTime = "!%#I:%M:%S %p";

}

TEST_F(dateformat, reading)
{
	EXPECT_EQ(Read(kShortDate, "12/25/2026"), "2026-12-25 .:.:.");
	EXPECT_EQ(Read(kLongDate, "Friday, December 25, 2026"), "2026-12-25 .:.:.");
	EXPECT_EQ(Read(kLongDate, "friday,  DECEMBER 25,2026 and more"), "2026-12-25 .:.:.| and more");
	EXPECT_EQ(Read(kLongTime, "2:07:09 PM"), ".-.-. 14:7:9");
	EXPECT_EQ(Read(kLongTime, "12:07:09 am"), ".-.-. 0:7:9");
	EXPECT_EQ(Read(kItems, "2026,12,25,14,7,9,6", false), "2026-12-25 14:7:9");
	EXPECT_EQ(Read(kItems, "2026,-3,400,99,-7,9,0", false), "2026--3-400 99:-7:9");
	EXPECT_EQ(Read(kInternet, "Fri, 25 Dec 2026 14:07:09 +0530", false), "2026-12-25 14:7:9 330");
	EXPECT_EQ(Read(kInternet, "Fri, 25 Dec 2026 14:07:09 -0330", false), "2026-12-25 14:7:9 -210");
}

TEST_F(dateformat, years_in_two_digits)
{
	EXPECT_EQ(Read(kShortDate, "12/25/34"), "2034-12-25 .:.:.");
	EXPECT_EQ(Read(kShortDate, "12/25/35"), "1935-12-25 .:.:.");
	EXPECT_EQ(Read(kShortDate, "12/25/5"), "2005-12-25 .:.:.");
	EXPECT_EQ(Read(kShortDate, "12/25/-5"), "1995-12-25 .:.:.");
	EXPECT_EQ(Read(kShortDate, "12/25/034"), "34-12-25 .:.:.");
	// (a space before it makes it one of three)
	EXPECT_EQ(Read(kShortDate, "12/25/ 34"), "34-12-25 .:.:.");
}

TEST_F(dateformat, what_may_be_missing)
{
	EXPECT_EQ(Read(kShortDate, "12/25"), ".-12-25 .:.:.");
	EXPECT_EQ(Read(kShortDate, "12-25-2026"), "-");
	EXPECT_EQ(Read(kShortDate, "12/25", false), "-");
	EXPECT_EQ(Read(kLongDate, "December 25"), ".-12-25 .:.:.");
	EXPECT_EQ(Read(kLongDate, "Dec 25, 2026"), "2026-12-25 .:.:.");
	EXPECT_EQ(Read(kLongDate, "Fri December 25"), ".-12-25 .:.:.");
	EXPECT_EQ(Read(kLongDate, "December 25, 2026", false), "-");
	EXPECT_EQ(Read(kLongDate, "Friday"), "-");
	EXPECT_EQ(Read(kLongTime, "2:07 PM"), "-");
	EXPECT_EQ(Read("!%H:%M", "14:07:09"), ".-.-. 14:7:.|:09");
	// The character after a year that is left out goes with it
	EXPECT_EQ(Read(kShortDate, "12/25/x3:00"), ".-12-25 .:.:.|3:00");
}

TEST_F(dateformat, what_is_no_date)
{
	const char *kTexts[] = { "", " ", "x", "12", "12/", "12/x", "/25", "-", "+", "Dec", "Decembre", ":07", "2:", "%", "\xE2\x82\xAC" };
	for (const char *t_text : kTexts)
		for (const char *t_format : { kItems, kInternet, kShortDate, kLongDate, kLongTime })
			EXPECT_EQ(Read(t_format, t_text), "-") << t_format << " " << t_text;
}

TEST_F(dateformat, numbers_that_an_int_does_not_hold)
{
	EXPECT_EQ(Read("%Y/%m/%d", "4294967297/1/2"), "1-1-2 .:.:.");
	EXPECT_EQ(Read("%Y/%m/%d", "2147483648/1/2"), "-2147483648-1-2 .:.:.");
	EXPECT_EQ(Read("%Y/%m/%d", "-2147483648/1/2"), "-2147483648-1-2 .:.:.");
}

TEST_F(dateformat, writing)
{
	const OXTDateTime kDate = { 2026, 3, 5, 14, 7, 9, 330 };
	EXPECT_EQ(Write(kItems, kDate), "2026,3,5,14,7,9,5");
	EXPECT_EQ(Write(kInternet, kDate), "Thu, 5 Mar 2026 14:07:09 +0530");
	EXPECT_EQ(Write(kShortDate, kDate), "3/5/26");
	EXPECT_EQ(Write(kLongDate, kDate), "Thursday, March 5, 2026");
	EXPECT_EQ(Write(kLongTime, kDate), "2:07:09 PM");
	EXPECT_EQ(Write("%d.%m.%Y %H %#H %I %#I %J %#J %M %#M %S %#S %% %w %x!", kDate), "05.03.2026 14 14 02 2 02 2 07 7 09 9 % 5 !");
	EXPECT_EQ(Write("%I %J %p", { 2026, 3, 5, 0, 0, 0, 0 }), "12 00 AM");
	EXPECT_EQ(Write("%I %J %p", { 2026, 3, 5, 12, 0, 0, 0 }), "12 00 PM");
	EXPECT_EQ(Write("%Y %y %#y %z", { 99, 3, 5, 12, 0, 0, -210 }), "0099 99 99 -0330");
	EXPECT_EQ(Write("%Y %y %#y %z", { 7, 3, 5, 12, 0, 0, 0 }), "0007 07 7 +0000");
	EXPECT_EQ(Write("%Y %#Y", { -44, 3, 15, 12, 0, 0, 0 }), "-044 -44");
	EXPECT_EQ(Write("%Y", { INT32_MIN, 3, 15, 12, 0, 0, 0 }), "-2147483648");
	EXPECT_EQ(Write("", kDate), "");
	EXPECT_EQ(Write("%", kDate), "");
	// longer than what is put together at once
	std::string t_long(100, '-');
	EXPECT_EQ(Write((t_long + "%d" + t_long).c_str(), kDate), t_long + "05" + t_long);
}

TEST_F(dateformat, other_languages)
{
	static const char *kDays[] = { "\xD8\xA7\xD9\x84\xD8\xA3\xD8\xAD\xD8\xAF", "Deutera", "Triti", "\xCE\xA4\xCE\xB5\xCF\x84\xCE\xAC\xCF\x81\xCF\x84\xCE\xB7",
								   "Donnerstag", "s\xC3\xA1" "bado", "\xE5\x9C\x9F\xE6\x9B\x9C\xE6\x97\xA5" };
	static const char *kMonths[] = { "J\xC3\xA4nner", "February", "M\xC3\xA4rz", "April", "Mai", "\xCE\x99\xCE\xBF\xCF\x8D\xCE\xBD\xCE\xB9\xCE\xBF\xCF\x82",
									 "July", "ao\xC3\xBBt", "September", "October", "November", "d\xC3\xA9" "cembre" };
	OXTDateTimeLocale t_locale;
	SetNames(t_locale, kDays, kMonths);
	// (Hindi)
	set_text(t_locale.time_morning_suffix, "\xE0\xA4\xAA\xE0\xA5\x82\xE0\xA4\xB0\xE0\xA5\x8D\xE0\xA4\xB5\xE0\xA4\xBE\xE0\xA4\xB9\xE0\xA5\x8D\xE0\xA4\xA8");
	set_text(t_locale.time_evening_suffix, "\xE0\xA4\x85\xE0\xA4\xAA\xE0\xA4\xB0\xE0\xA4\xBE\xE0\xA4\xB9\xE0\xA5\x8D\xE0\xA4\xA8");

	for (int t_month = 1; t_month <= 12; t_month++)
		for (int t_day = 1; t_day <= 7; t_day++)
			for (const char *t_format : { "%A, %#d. %B %Y %I:%M %p", "%a %b %#d %Y %p %I:%M", "%Y\xE5\xB9\xB4%m\xE6\x9C\x88%d\xE6\x97\xA5 %H:%M" })
			{
				std::string t_text = Write(t_format, { 2026, t_month, t_day, 15, 7, 0, 0 }, &t_locale);
				EXPECT_EQ(Read(t_format, t_text.c_str(), false, &t_locale),
						  "2026-" + std::to_string(t_month) + "-" + std::to_string(t_day) + " 15:7:.") << t_text;
			}

	// Capital letters, also those that are not of the system's own
	EXPECT_EQ(Read("%d. %B", "5. m\xC3\x84RZ", false, &t_locale), ".-3-5 .:.:.");
	EXPECT_EQ(Read("%B %d", "M\xC3\x84RZ 5", false, &t_locale), ".-3-5 .:.:.");
	EXPECT_EQ(Read("%B %d", "\xCE\x99\xCE\x9F\xCE\x8E\xCE\x9D\xCE\x99\xCE\x9F\xCE\xA3 5", false, &t_locale), ".-6-5 .:.:.");
	EXPECT_EQ(Read("%B %d", "D\xC3\x89" "CEMBRE 5", false, &t_locale), ".-12-5 .:.:.");
}

TEST_F(dateformat, a_language_without_names)
{
	// (what the system could not say)
	OXTDateTimeLocale t_locale;
	EXPECT_EQ(Write("%A %a %B %b %p.", { 2026, 3, 5, 14, 7, 9, 0 }, &t_locale), "    .");
	EXPECT_EQ(Read("%H:%M %p", "14:07", true, &t_locale), ".-.-. 14:7:.");
	EXPECT_EQ(Read("%A %B", "Friday March", true, &t_locale), "-");
	uindex_t t_offset = 0;
	int t_items = 0;
	OXTDateTime t_datetime = {};
	EXPECT_TRUE(OXTDateTimeRead(t_locale, *t_locale.date_formats[0], 35, true, kOXTEmptyString, t_offset, t_datetime, t_items));
	EXPECT_EQ(t_items, 0);
}

TEST_F(dateformat, days_that_follow_on)
{
	auto t_normal = [](OXTDateTime p_datetime) {
		OXTDateTimeNormalize(p_datetime);
		EXPECT_TRUE(OXTDateTimeIsValid(p_datetime));
		return std::to_string(p_datetime.year) + "-" + std::to_string(p_datetime.month) + "-" + std::to_string(p_datetime.day) + " " +
				std::to_string(p_datetime.hour) + ":" + std::to_string(p_datetime.minute) + ":" + std::to_string(p_datetime.second);
	};
	EXPECT_EQ(t_normal({ 2026, 4, 31, 0, 0, 0, 0 }), "2026-5-1 0:0:0");
	EXPECT_EQ(t_normal({ 2026, 2, 29, 0, 0, 0, 0 }), "2026-3-1 0:0:0");
	EXPECT_EQ(t_normal({ 2024, 2, 29, 0, 0, 0, 0 }), "2024-2-29 0:0:0");
	EXPECT_EQ(t_normal({ 2100, 2, 29, 0, 0, 0, 0 }), "2100-3-1 0:0:0");
	EXPECT_EQ(t_normal({ 2026, 3, 0, 0, 0, 0, 0 }), "2026-2-28 0:0:0");
	EXPECT_EQ(t_normal({ 2026, 0, 1, 0, 0, 0, 0 }), "2025-12-1 0:0:0");
	EXPECT_EQ(t_normal({ 2026, 25, 1, 0, 0, 0, 0 }), "2028-1-1 0:0:0");
	EXPECT_EQ(t_normal({ 2026, 12, 31, 23, 59, 60, 0 }), "2027-1-1 0:0:0");
	EXPECT_EQ(t_normal({ 2026, 1, 1, 0, 0, -1, 0 }), "2025-12-31 23:59:59");
	EXPECT_EQ(t_normal({ 1970, 1, 1, 0, 0, INT32_MAX, 0 }), "2038-1-19 3:14:7");
	EXPECT_EQ(t_normal({ 1970, 1, 1 + INT32_MAX / 2, 0, 0, 0, 0 }), "2941775-4-6 0:0:0");
	EXPECT_EQ(t_normal({ 0, 3, 0, 0, 0, 0, 0 }), "0-2-29 0:0:0");
	EXPECT_EQ(t_normal({ -4, 3, 0, 0, 0, 0, 0 }), "-4-2-29 0:0:0");

	// One day after the other, over 800 years
	OXTDateTime t_day = { 1599, 12, 31, 5, 6, 7, 0 };
	for (int i = 0; i < 292194; i++)
	{
		OXTDateTime t_next = t_day;
		t_next.day++;
		if (!OXTDateTimeIsValid(t_next))
		{
			t_next.day = 1;
			if (++t_next.month > 12)
				t_next.month = 1, t_next.year++;
		}
		t_day.day++;
		OXTDateTimeNormalize(t_day);
		ASSERT_EQ(memcmp(&t_day, &t_next, sizeof(t_day)), 0) << t_next.year << "-" << t_next.month << "-" << t_next.day;

		// (1 January 1600 was a Saturday)
		ASSERT_EQ(Write("%w", t_day), std::to_string((6 + i) % 7 + 1)) << t_day.year << "-" << t_day.month << "-" << t_day.day;
	}
	EXPECT_EQ(t_day.year, 2399);
	EXPECT_EQ(Write("%w %A", { 1600, 1, 1, 0, 0, 0, 0 }), "7 Saturday");

	// 400 years are 20,871 weeks, before the year 1, too
	EXPECT_EQ(Write("%A", { 0, 1, 1, 0, 0, 0, 0 }), "Saturday");
	EXPECT_EQ(Write("%A", { -400, 1, 1, 0, 0, 0, 0 }), "Saturday");
	EXPECT_EQ(Write("%A", { -1, 12, 31, 0, 0, 0, 0 }), "Friday");
	EXPECT_EQ(Write("%A", { -44, 3, 15, 0, 0, 0, 0 }), "Thursday");
}

TEST_F(dateformat, seconds)
{
	auto t_text = [](const OXTDateTime& p_datetime) {
		return std::to_string(p_datetime.year) + "-" + std::to_string(p_datetime.month) + "-" + std::to_string(p_datetime.day) + " " +
				std::to_string(p_datetime.hour) + ":" + std::to_string(p_datetime.minute) + ":" + std::to_string(p_datetime.second) + "," + std::to_string(p_datetime.bias);
	};
	auto t_date = [&](int64_t p_seconds) {
		OXTDateTime t_datetime = { 1, 1, 1, 1, 1, 1, 1 };
		OXTDateTimeFromSeconds(p_seconds, t_datetime);
		return t_text(t_datetime);
	};
	EXPECT_EQ(OXTDateTimeToSeconds({ 1970, 1, 1, 0, 0, 0, 0 }), 0);
	EXPECT_EQ(OXTDateTimeToSeconds({ 1969, 12, 31, 23, 59, 59, 0 }), -1);
	EXPECT_EQ(OXTDateTimeToSeconds({ 2001, 1, 1, 0, 0, 0, 0 }), 978307200);
	EXPECT_EQ(OXTDateTimeToSeconds({ 2038, 1, 19, 3, 14, 7, 0 }), INT32_MAX);
	EXPECT_EQ(OXTDateTimeToSeconds({ 1601, 1, 1, 0, 0, 0, 0 }), -11644473600);
	EXPECT_EQ(OXTDateTimeToSeconds({ 0, 3, 1, 0, 0, 0, 0 }), -62162035200);
	EXPECT_EQ(t_date(0), "1970-1-1 0:0:0,0");
	EXPECT_EQ(t_date(-1), "1969-12-31 23:59:59,0");
	EXPECT_EQ(t_date(978307200), "2001-1-1 0:0:0,0");
	EXPECT_EQ(t_date(INT32_MAX), "2038-1-19 3:14:7,0");
	EXPECT_EQ(t_date(-11644473600), "1601-1-1 0:0:0,0");
	EXPECT_EQ(t_date(-62162035200), "0-3-1 0:0:0,0");

	// The bias says where the date is from, and is none of its seconds
	EXPECT_EQ(OXTDateTimeToSeconds({ 2001, 1, 1, 0, 0, 0, 120 }), 978307200);

	// Parts past the end of their month, day, hour or minute, and before its start
	EXPECT_EQ(OXTDateTimeToSeconds({ 2000, 13, 1, 0, 0, 0, 0 }), 978307200);
	EXPECT_EQ(OXTDateTimeToSeconds({ 2003, -23, 1, 0, 0, 0, 0 }), 978307200);
	EXPECT_EQ(OXTDateTimeToSeconds({ 2000, 1, 367, 0, 0, 0, 0 }), 978307200);
	EXPECT_EQ(OXTDateTimeToSeconds({ 2001, 1, 0, 24, 0, 0, 0 }), 978307200);
	EXPECT_EQ(OXTDateTimeToSeconds({ 2001, 1, 1, -1, 59, 60, 0 }), 978307200);
	EXPECT_EQ(OXTDateTimeToSeconds({ 1970, 1, 1, 0, INT32_MIN, 0, 0 }), (int64_t)INT32_MIN * 60);
	EXPECT_EQ(OXTDateTimeToSeconds({ 1970, 1, 1, INT32_MAX, INT32_MAX, INT32_MAX, 0 }), (int64_t)INT32_MAX * 3661);

	// There and back again, in short steps and in long ones
	for (int64_t t_step : { (int64_t)86399, (int64_t)86400 * 29, (int64_t)86400 * 366 * 7 + 3601, (int64_t)INT32_MAX * 15551 })
		for (int64_t i = -2000; i < 2000; i++)
		{
			int64_t t_seconds = i * t_step;
			OXTDateTime t_datetime, t_normal;
			OXTDateTimeFromSeconds(t_seconds, t_datetime);
			ASSERT_TRUE(OXTDateTimeIsValid(t_datetime)) << t_seconds << ": " << t_text(t_datetime);
			ASSERT_EQ(OXTDateTimeToSeconds(t_datetime), t_seconds) << t_text(t_datetime);

			// (the same as the one that goes on from day to day)
			if (t_seconds >= INT32_MIN && t_seconds <= INT32_MAX)
			{
				t_normal = { 1970, 1, 1, 0, 0, (int4)t_seconds, 0 };
				OXTDateTimeNormalize(t_normal);
				ASSERT_EQ(t_text(t_normal), t_text(t_datetime));
			}
		}

	// The first year and the last that there are
	EXPECT_EQ(OXTDateTimeToSeconds({ INT32_MIN, 1, 1, 0, 0, 0, 0 }), -67768100567971200);
	EXPECT_EQ(OXTDateTimeToSeconds({ INT32_MAX, 12, 31, 23, 59, 59, 0 }), 67767976233532799);
	EXPECT_EQ(t_date(-67768100567971200), "-2147483648-1-1 0:0:0,0");
	EXPECT_EQ(t_date(67767976233532799), "2147483647-12-31 23:59:59,0");
}

TEST_F(dateformat, parts_that_no_date_has)
{
	for (OXTDateTime t_datetime : { OXTDateTime{ 2026, 0, 1, 0, 0, 0, 0 }, { 2026, 13, 1, 0, 0, 0, 0 }, { 2026, 1, 0, 0, 0, 0, 0 },
								   { 2026, 1, 32, 0, 0, 0, 0 }, { 2026, 2, 29, 0, 0, 0, 0 }, { 2026, 1, 1, -1, 0, 0, 0 },
								   { 2026, 1, 1, 24, 0, 0, 0 }, { 2026, 1, 1, 0, 60, 0, 0 }, { 2026, 1, 1, 0, 0, 60, 0 } })
		EXPECT_FALSE(OXTDateTimeIsValid(t_datetime));
}

TEST_F(dateformat, forms_of_windows)
{
	// English (United States), and then German, French, Dutch, Hungarian, Latvian, Spanish,
	// Portuguese, Japanese, Chinese, Bulgarian and Croatian
	EXPECT_EQ(Date("M/d/yyyy"), "%#m/%#d/%Y");
	EXPECT_EQ(Date("dddd, MMMM d, yyyy"), "%A, %B %#d, %Y");
	EXPECT_EQ(Date("dd.MM.yyyy"), "%d.%m.%Y");
	EXPECT_EQ(Date("dddd, d. MMMM yyyy"), "%A, %#d. %B %Y");
	EXPECT_EQ(Date("dddd d MMMM yyyy"), "%A %#d %B %Y");
	EXPECT_EQ(Date("d-M-yyyy"), "%#d-%#m-%Y");
	EXPECT_EQ(Date("yyyy. MM. dd."), "%Y. %m. %d.");
	EXPECT_EQ(Date("dddd, yyyy. 'gada' d. MMMM"), "%A, %Y. gada %#d. %B");
	EXPECT_EQ(Date("dddd, d' de 'MMMM' de 'yyyy"), "%A, %#d de %B de %Y");
	EXPECT_EQ(Date("yyyy'\xE5\xB9\xB4'M'\xE6\x9C\x88'd'\xE6\x97\xA5'"), "%Y\xE5\xB9\xB4%#m\xE6\x9C\x88%#d\xE6\x97\xA5");
	EXPECT_EQ(Date("d.M.yyyy '\xD0\xB3.'"), "%#d.%#m.%Y \xD0\xB3.");
	EXPECT_EQ(Date("dd MMM yy, ddd"), "%d %b %y, %a");
	EXPECT_EQ(Date("d.M.y"), "%#d.%#m.%#y");

	EXPECT_EQ(Time("h:mm:ss tt"), "%#I:%M:%S %p");
	EXPECT_EQ(Time("hh:mm t"), "%I:%M %p");
	EXPECT_EQ(Time("H:mm:ss"), "%#H:%M:%S");
	EXPECT_EQ(Time("HH.mm"), "%H.%M");
	EXPECT_EQ(Time("H 'h' m 'min' s 's'"), "%#H h %#M min %#S s");
	EXPECT_EQ(Time("tt h:mm"), "%p %#I:%M");

	// A letter that is not of this kind stands for itself, and as many of one as it has no
	// form for are left out
	EXPECT_EQ(Date("gg yyyy h"), "gg %Y h");
	EXPECT_EQ(Date("yyy|ddddd|MMMMM"), "||");
	EXPECT_EQ(Time("hhh:mmm d"), ": d");
	EXPECT_EQ(Date(""), "");

	// (before this, one that has no second quote was read on past its end)
	EXPECT_EQ(Date("d 'de"), "%#d de");
	EXPECT_EQ(Date("d'"), "%#d");
	EXPECT_EQ(Date("d''M"), "%#d%#m");
	EXPECT_EQ(Pattern(OXTDateTimePattern::kWindowsDate, "M/d", "^"), "^%#m/%#d");
}

TEST_F(dateformat, forms_of_macos)
{
	EXPECT_EQ(Unicode("M/d/yy"), "%#m/%#d/%y");
	EXPECT_EQ(Unicode("EEEE, MMMM d, y"), "%A, %B %#d, %Y");
	// (the narrow space of macOS 13 and later is a plain one here)
	EXPECT_EQ(Unicode("h:mm:ss\xE2\x80\xAF" "a"), "%#I:%M:%S %p");
	EXPECT_EQ(Unicode("dd.MM.yy"), "%d.%m.%y");
	EXPECT_EQ(Unicode("EEEE, d. MMMM y"), "%A, %#d. %B %Y");
	EXPECT_EQ(Unicode("EEEE, d 'de' MMMM 'de' y"), "%A, %#d de %B de %Y");
	EXPECT_EQ(Unicode("HH:mm:ss"), "%H:%M:%S");
	EXPECT_EQ(Unicode("H.mm"), "%#H.%M");
	EXPECT_EQ(Unicode("E dd MMM yyyy KK:m:s G Z"), "%a %d %b %Y %J:%#M:%#S  ");
	EXPECT_EQ(Unicode("K:mm"), "%#J:%M");
	EXPECT_EQ(Unicode("d 'at"), "%#d at");

	// Danish, Finnish, Chinese in Taiwan, Japanese, Hebrew and Thai
	EXPECT_EQ(Unicode("EEEE 'den' d. MMMM y"), "%A den %#d. %B %Y");
	EXPECT_EQ(Unicode("cccc d. MMMM y"), "%A %#d. %B %Y");
	EXPECT_EQ(Unicode("ccc d.M."), "%a %#d.%#m.");
	EXPECT_EQ(Unicode("Bh:mm"), "%p%#I:%M");
	EXPECT_EQ(Unicode("y\xE5\xB9\xB4M\xE6\x9C\x88" "d\xE6\x97\xA5" "EEEE"), "%Y\xE5\xB9\xB4%#m\xE6\x9C\x88%#d\xE6\x97\xA5%A");
	EXPECT_EQ(Unicode("EEEE, d \xD7\x91MMMM y"), "%A, %#d \xD7\x91%B %Y");
	EXPECT_EQ(Unicode("HH:mm \xE0\xB8\x99."), "%H:%M \xE0\xB8\x99.");

	EXPECT_EQ(Unicode("c d"), "-");
	EXPECT_EQ(Unicode("k:mm"), "-");
	EXPECT_EQ(Unicode("w y"), "-");
}
