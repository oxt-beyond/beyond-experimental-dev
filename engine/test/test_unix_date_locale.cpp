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

// OXT-Beyond: how a language writes dates and times, from what the C library says
// of it on Linux (sysunxdatelocale.h). The formats here are those of glibc 2.35,
// with "h", "m" and "s" for the words that some languages have for the units.

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(__linux__) && !defined(__ANDROID__)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "sysunxdatelocale.h"

#include <string>

namespace
{

struct Language
{
	const char *date;
	const char *time;
	const char *morning;
	const char *evening;
};

Language s_language;

char *said_of_language(nl_item p_item)
{
	switch (p_item)
	{
	case D_FMT: return const_cast<char *>(s_language.date);
	case T_FMT_AMPM: return const_cast<char *>(s_language.time);
	case AM_STR: return const_cast<char *>(s_language.morning);
	case PM_STR: return const_cast<char *>(s_language.evening);
	case DAY_1: return const_cast<char *>("Sontag");
	case DAY_7: return const_cast<char *>("Samstag");
	case ABDAY_1: return const_cast<char *>("So");
	case MON_1: return const_cast<char *>("Januar");
	case MON_12: return const_cast<char *>("Dezember");
	case ABMON_12: return const_cast<char *>("Dez");
	default: return const_cast<char *>("?");
	}
}

std::string text_of(MCStringRef p_string)
{
	MCAutoStringRefAsCString t_text;
	if (!t_text.Lock(p_string))
		return "(no text)";
	return *t_text;
}

class unix_date_locale : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
	}

	// The short time, the long one, and the words for AM and PM
	std::string TimesOf(const char *p_time, const char *p_morning, const char *p_evening)
	{
		s_language = { "%x", p_time, p_morning, p_evening };
		MCDateTimeLocale t_locale;
		MCUnixFetchDateTimeLocale(said_of_language, t_locale);
		EXPECT_EQ(text_of(*t_locale.time24_formats[0]), "!%H:%M");
		EXPECT_EQ(text_of(*t_locale.time24_formats[1]), "!%H:%M:%S");
		return text_of(*t_locale.time_formats[0]) + "|" + text_of(*t_locale.time_formats[1]) + "|" +
				text_of(*t_locale.time_morning_suffix) + "|" + text_of(*t_locale.time_evening_suffix);
	}

	std::string DateOf(const char *p_date)
	{
		s_language = { p_date, "", "", "" };
		MCDateTimeLocale t_locale;
		MCUnixFetchDateTimeLocale(said_of_language, t_locale);
		return text_of(*t_locale.date_formats[0]);
	}
};

TEST_F(unix_date_locale, names)
{
	s_language = { "%d.%m.%Y", "", "", "" };
	MCDateTimeLocale t_locale;
	MCUnixFetchDateTimeLocale(said_of_language, t_locale);
	EXPECT_EQ(text_of(*t_locale.weekday_names[0]), "Sontag");
	EXPECT_EQ(text_of(*t_locale.weekday_names[6]), "Samstag");
	EXPECT_EQ(text_of(*t_locale.abbrev_weekday_names[0]), "So");
	EXPECT_EQ(text_of(*t_locale.month_names[0]), "Januar");
	EXPECT_EQ(text_of(*t_locale.month_names[11]), "Dezember");
	EXPECT_EQ(text_of(*t_locale.abbrev_month_names[11]), "Dez");
	EXPECT_EQ(text_of(*t_locale.date_formats[1]), "%a, %b %#d, %#Y");
	EXPECT_EQ(text_of(*t_locale.date_formats[2]), "%A, %B %#d, %#Y");
}

TEST_F(unix_date_locale, times_with_am_and_pm)
{
	// English of the United States, and the "C" that every system has
	EXPECT_EQ(TimesOf("%I:%M:%S %p", "AM", "PM"), "!%I:%M %p|!%I:%M:%S %p|AM|PM");
	// Great Britain
	EXPECT_EQ(TimesOf("%l:%M:%S %P %Z", "am", "pm"), "!%I:%M %p|!%I:%M:%S %p|am|pm");
	// Egypt
	EXPECT_EQ(TimesOf("%Z %I:%M:%S %p", "S", "M"), "!%I:%M %p|!%I:%M:%S %p|S|M");
	// Pakistan
	EXPECT_EQ(TimesOf("%P %I:%M:%S", "S", "M"), "!%p %I:%M|!%p %I:%M:%S|S|M");
	// Assam
	EXPECT_EQ(TimesOf("%I.%M.%S %p", "P", "A"), "!%I.%M %p|!%I.%M.%S %p|P|A");
	// Vietnam
	EXPECT_EQ(TimesOf("%I:%M %p", "SA", "CH"), "!%I:%M %p|!%I:%M %p|SA|CH");
	// Burma: digits of its own, which the engine does not have
	EXPECT_EQ(TimesOf("%OI:%OM:%OS %p", "N", "D"), "!%I:%M %p|!%I:%M:%S %p|N|D");
}

TEST_F(unix_date_locale, times_with_words_for_the_units)
{
	// Japan
	EXPECT_EQ(TimesOf("%p%Ih%Mm%Ss", "zen", "go"), "!%p%Ih%Mm|!%p%Ih%Mm%Ss|zen|go");
	// Korea
	EXPECT_EQ(TimesOf("%p %Ih %Mm %Ss", "zen", "go"), "!%p %Ih %Mm|!%p %Ih %Mm %Ss|zen|go");
	// Tibet: the word is before the number
	EXPECT_EQ(TimesOf("h%Im%Ms%S %p", "zen", "go"), "!h%Im%Ms%S %p|!h%Im%Ms%S %p|zen|go");
}

TEST_F(unix_date_locale, times_without_am_and_pm)
{
	static const char kTimes[] = "!%H:%M|!%H:%M:%S|AM|PM";
	// Most of Europe
	EXPECT_EQ(TimesOf("", "", ""), kTimes);
	// Serbia
	EXPECT_EQ(TimesOf("%T", "", ""), kTimes);
	// Saudi Arabia
	EXPECT_EQ(TimesOf("%k:%M:%S", "", ""), kTimes);
	// A time that has 12 hours but no word, or only a space, for the half of the day
	EXPECT_EQ(TimesOf("%I:%M:%S %p", "", ""), kTimes);
	EXPECT_EQ(TimesOf("%Ie%M:%S %p", " ", " "), kTimes);
	EXPECT_EQ(TimesOf("%I:%M:%S", "AM", "PM"), "!%H:%M|!%H:%M:%S|AM|PM");
}

TEST_F(unix_date_locale, dates)
{
	EXPECT_EQ(DateOf("%m/%d/%Y"), "^%m/%d/%Y");
	EXPECT_EQ(DateOf("%d. %b %Y"), "^%d. %b %Y");
	EXPECT_EQ(DateOf("%A, %d %B, %Y"), "^%A, %d %B, %Y");
	// The Czech Republic
	EXPECT_EQ(DateOf("%-d.%-m.%Y"), "^%#d.%#m.%Y");
	// India
	EXPECT_EQ(DateOf("%-d/%-m/%y"), "^%#d/%#m/%y");
	// Bulgaria
	EXPECT_EQ(DateOf("%e.%m.%Y"), "^%#d.%m.%Y");
	// Thailand: the year of the Buddhist era
	EXPECT_EQ(DateOf("%d/%m/%Ey"), "^%d/%m/%Y");
	// Burma, Iran and Orissa
	EXPECT_EQ(DateOf("%OC%Oy %b %Od %A"), "^%Y %b %d %A");
	EXPECT_EQ(DateOf("%Oy/%Om/%Od"), "^%y/%m/%d");
	EXPECT_EQ(DateOf("%C%y"), "^%Y");
	// What stands for several
	EXPECT_EQ(DateOf("%F"), "^%Y-%m-%d");
	EXPECT_EQ(DateOf("%D"), "^%m/%d/%y");
	EXPECT_EQ(DateOf("%h%n%e%t%R"), "^%b %#d %H:%M");
}

TEST_F(unix_date_locale, formats_that_are_no_good)
{
	EXPECT_EQ(DateOf(""), "^");
	EXPECT_EQ(DateOf("%"), "^");
	EXPECT_EQ(DateOf("%-"), "^");
	EXPECT_EQ(DateOf("%E"), "^");
	EXPECT_EQ(DateOf("%d%"), "^%d");
	EXPECT_EQ(DateOf("100%% %d"), "^100%% %d");
	EXPECT_EQ(DateOf("%C%"), "^");
	EXPECT_EQ(DateOf("%q%d"), "^%d");
}

}

#endif
