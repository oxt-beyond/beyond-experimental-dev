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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "util.h"

#include "date.h"
#include "osspec.h"

#include "exec-datetime.h"
#include "calendardays.h"

// What "convert", "is a date", the date and the time do. How a text is read and written is
// in dateformat.cpp, and what the system knows (its time zone, its language) in
// sysunxdate.cpp, sysunxdatelocale.cpp, syscfdate.cpp and w32date.cpp.

// The forms that are the same in every language: that of dates in the internet's messages;
// the dateItems; and HyperXTalk's sql date, local time, and its date alone (which "from sql
// date" also takes, as an SQL DATE column holds). The year of that one has four digits, as SQL
// writes it: HyperXTalk's %#Y writes the year 99 as 99, which reads back as 1999.
struct OXTDateTimeCommonForms
{
	OXTAutoStringRef internet_date;
	OXTAutoStringRef items;
	OXTAutoStringRef sql_date;
	OXTAutoStringRef sql_day;
};

// (No owner: where a program ends without OXTDateTimeFinalize, the texts are gone before what would let go
// of them)
static OXTDateTimeCommonForms *s_common_forms = nil;
static OXTDateTimeLocale *s_english = nil;

const OXTDateTimeLocale *OXTDateTimeGetEnglishLocale(void)
{
	return s_english;
}

template<size_t N> static bool set_texts(OXTAutoStringRef (&x_texts)[N], const char * const (&p_texts)[N])
{
	for (size_t i = 0; i < N; i++)
		if (!OXTStringCreateWithCString(p_texts[i], &x_texts[i]))
			return false;
	return true;
}

bool OXTDateTimeInitialize()
{
	s_common_forms = new (nothrow) OXTDateTimeCommonForms;
	s_english = new (nothrow) OXTDateTimeLocale;
	if (s_common_forms == nil || s_english == nil)
		return false;

	return OXTStringCreateWithCString("!%a, %#d %b %Y %H:%M:%S %z", &s_common_forms -> internet_date) &&
		OXTStringCreateWithCString("!%#Y,%#m,%#d,%#H,%#M,%#S,%#w", &s_common_forms -> items) &&
		OXTStringCreateWithCString("!%Y-%m-%d %H:%M:%S", &s_common_forms -> sql_date) &&
		OXTStringCreateWithCString("!%Y-%m-%d", &s_common_forms -> sql_day) &&

		set_texts(s_english -> weekday_names,
			{ "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" }) &&
		set_texts(s_english -> abbrev_weekday_names,
			{ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" }) &&
		set_texts(s_english -> month_names,
			{ "January", "February", "March", "April", "May", "June",
			  "July", "August", "September", "October", "November", "December" }) &&
		set_texts(s_english -> abbrev_month_names,
			{ "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" }) &&

		// SN-2014-09-17: [[ Bug 13460 ]] No hashtag for the year
		set_texts(s_english -> date_formats, { "^%#m/%#d/%y", "%a, %b %#d, %#Y", "%A, %B %#d, %#Y" }) &&
		set_texts(s_english -> time_formats, { "!%#I:%M %p", "!%#I:%M:%S %p" }) &&
		set_texts(s_english -> time24_formats, { "!%H:%M", "!%H:%M:%S" }) &&
		OXTStringCreateWithCString("AM", &s_english -> time_morning_suffix) &&
		OXTStringCreateWithCString("PM", &s_english -> time_evening_suffix);
}

bool OXTDateTimeFinalize()
{
	delete s_common_forms;
	s_common_forms = nil;
	delete s_english;
	s_english = nil;
	return true;
}

///////////////////////////////////////////////////////////////////////////////

// "the short date" and its like come as the number of the word (P_SHORT), with CF_SYSTEM
// or CF_ENGLISH added when one of these words is there too
static void decompose_length(OXTExecContext &ctxt, uint4 p_format, uint4& r_length, const OXTDateTimeLocale*& r_locale)
{
	bool t_use_system;
	if (p_format > CF_SYSTEM)
	{
		t_use_system = true;
		p_format -= CF_SYSTEM;
	}
	else if (p_format > CF_ENGLISH)
	{
		t_use_system = false;
		p_format -= CF_ENGLISH;
	}
	else
		t_use_system = ctxt.GetUseSystemDate() == True;

	r_length = p_format;
	r_locale = t_use_system ? OXTS_getdatetimelocale() : s_english;
}

void OXTD_date(OXTExecContext &ctxt, Properties p_format, OXTStringRef &r_date)
{
	OXTDateTime t_datetime;
	OXTS_getlocaldatetime(t_datetime);

	const OXTDateTimeLocale *t_locale;
	uint4 t_length;
	decompose_length(ctxt, p_format, t_length, t_locale);

	// OXT-Beyond: "the sql date" (HyperXTalk's), the local date and time
	bool t_success;
	if (t_length == P_SQL)
		t_success = OXTDateTimeWrite(*s_english, *s_common_forms -> sql_date, t_datetime, r_date);
	else if (t_length == P_INTERNET)
		t_success = OXTDateTimeWrite(*s_english, *s_common_forms -> internet_date, t_datetime, r_date);
	else
	{
		if (t_length != P_ABBREVIATE && t_length != P_LONG)
			t_length = P_SHORT;
		t_success = OXTDateTimeWrite(*t_locale, *t_locale -> date_formats[t_length - P_SHORT], t_datetime, r_date);
	}

	if (!t_success)
		ctxt . Throw();
}

void OXTD_time(OXTExecContext &ctxt, Properties p_format, OXTStringRef &r_time)
{
	OXTDateTime t_datetime;
	OXTS_getlocaldatetime(t_datetime);

	const OXTDateTimeLocale *t_locale;
	uint4 t_length;
	decompose_length(ctxt, p_format, t_length, t_locale);

	const OXTAutoStringRef *t_formats = OXTDateTimeUsesTwelveHourTime() ? t_locale -> time_formats : t_locale -> time24_formats;
	if (t_length == P_INTERNET ? !OXTDateTimeWrite(*s_english, *s_common_forms -> internet_date, t_datetime, r_time)
							   : !OXTDateTimeWrite(*t_locale, *t_formats[t_length == P_LONG ? 1 : 0], t_datetime, r_time))
		ctxt . Throw();
}

// The numbers of the months or of the weekdays, or their names
static bool list_names(uint4 p_length, const OXTAutoStringRef *p_names, const OXTAutoStringRef *p_abbreviated, int4 p_count, OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable('\n', &t_list))
		return false;

	for (int4 i = 0; i < p_count; i++)
	{
		bool t_success;
		OXTStringRef t_name = p_length == P_ABBREVIATE ? *p_abbreviated[i] : *p_names[i];
		if (p_length == P_SHORT)
			t_success = OXTListAppendInteger(*t_list, i + 1);
		else
			t_success = OXTListAppend(*t_list, t_name != nil ? t_name : kOXTEmptyString);
		if (!t_success)
			return false;
	}

	return OXTListCopy(*t_list, r_list);
}

bool OXTD_monthnames(OXTExecContext& ctxt, Properties p_format, OXTListRef& r_list)
{
	const OXTDateTimeLocale *t_locale;
	uint4 t_length;
	decompose_length(ctxt, p_format, t_length, t_locale);
	return list_names(t_length, t_locale -> month_names, t_locale -> abbrev_month_names, 12, r_list);
}

bool OXTD_weekdaynames(OXTExecContext& ctxt, Properties p_format, OXTListRef& r_list)
{
	const OXTDateTimeLocale *t_locale;
	uint4 t_length;
	decompose_length(ctxt, p_format, t_length, t_locale);
	return list_names(t_length, t_locale -> weekday_names, t_locale -> abbrev_weekday_names, 7, r_list);
}

void OXTD_dateformat(OXTExecContext &ctxt, Properties p_length, OXTStringRef& r_dateformat)
{
	int t_length;
	t_length = p_length;

	if (t_length >= CF_SYSTEM)
		t_length -= CF_SYSTEM;

	const OXTDateTimeLocale *t_locale;
	if (t_length >= CF_ENGLISH)
	{
		t_length -= CF_ENGLISH;
		t_locale = s_english;
	}
	else
		t_locale = OXTS_getdatetimelocale();

	if (t_length != P_SHORT && t_length != P_ABBREVIATE && t_length != P_LONG)
		t_length = P_SHORT;

	// (without the character that says how exactly it is read)
	OXTStringRef t_format = *t_locale -> date_formats[t_length - P_SHORT];
	uindex_t t_start = 0;
	if (!OXTStringIsEmpty(t_format))
	{
		unichar_t t_char = OXTStringGetCharAtIndex(t_format, 0);
		if (t_char == '!' || t_char == '^')
			t_start = 1;
	}
	else
		t_format = kOXTEmptyString;
	if (!OXTStringCopySubstring(t_format, OXTRangeMakeMinMax(t_start, OXTStringGetLength(t_format)), r_dateformat))
		ctxt . Throw();
}

///////////////////////////////////////////////////////////////////////////////

// A form that "convert" can have: of which language, how it is written (nil where only half
// of the words of a form are there), and whether it is a time
struct ConvertForm
{
	const OXTDateTimeLocale *locale;
	OXTStringRef format;
	bool is_time;
};

static ConvertForm decompose_form(OXTExecContext &ctxt, int p_form)
{
	bool t_use_system;
	if (p_form >= CF_SYSTEM)
	{
		t_use_system = true;
		p_form -= CF_SYSTEM;
	}
	else if (p_form >= CF_ENGLISH)
	{
		t_use_system = false;
		p_form -= CF_ENGLISH;
	}
	else
		t_use_system = ctxt.GetUseSystemDate() == True;

	const OXTDateTimeLocale *t_locale = t_use_system ? OXTS_getdatetimelocale() : s_english;
	const OXTAutoStringRef *t_times = OXTDateTimeUsesTwelveHourTime() ? t_locale -> time_formats : t_locale -> time24_formats;
	switch (p_form)
	{
	case CF_INTERNET:
	case CF_INTERNET_DATE:
		return { t_locale, *s_common_forms -> internet_date, false };

	case CF_DATEITEMS:
		return { t_locale, *s_common_forms -> items, false };

	case CF_SQL_DATE:
		return { t_locale, *s_common_forms -> sql_date, false };

	case CF_TIME:
	case CF_SHORT_TIME:
	case CF_ABBREV_TIME:
		return { t_locale, *t_times[0], true };

	case CF_LONG_TIME:
		return { t_locale, *t_times[1], true };

	case CF_DATE:
	case CF_SHORT_DATE:
		return { t_locale, *t_locale -> date_formats[0], false };

	case CF_ABBREV_DATE:
		return { t_locale, *t_locale -> date_formats[1], false };

	case CF_LONG_DATE:
		return { t_locale, *t_locale -> date_formats[2], false };

	default:
		return { t_locale, nil, false };
	}
}

// Function:
//   OXTD_convert
// Semantics:
//   Convert a date/time in format (p_primary_from && p_secondary_from) to a date/time 
//   in format (p_primary_to && p_secondary_to).
//
//   If no from format is specified, the convert command will attempt to parse as follows:
//     1) dateitems - STRICT
//     2) internet date - STRICT
//     3) a date then an optional time - LOOSE
//     4) a time then an optional date - LOOSE
//
//   If the 'useSystemDate' context property is set, the system date/time formats will be used,
//   otherwise the english date/time formats will be used.
//
//   When parsing a date (loosely) the following rules are observed:
//     1) for non-short dates, separating characters are ignored (except in localized strings)
//     2) weekday is optional
//     3) year is optional
//     4) a year can be any size, a 2-digit year is interpreted using centuryCutOff
//     5) a month name can be abbreviated or full
//
//   When specifying a from form strict parsing will be used with the following
//   relaxations:
//     1) weekdays are optional (they are skipped up to the next token)
//     2) years are optional (current year is used)
//
//   In the case only a date is specified, the time will be taken to be midnight *local-time*.
//   In the case only a time is specified, the date will be taken to be today's date.
//
//   All times are considered local except seconds which is universal.
//
//   The GMT bias is correctly taken into account for the internet date.
//

static bool read_form(OXTExecContext &ctxt, const OXTDateTimeLocale *p_locale, OXTStringRef p_format, bool p_loose, OXTStringRef p_text, uindex_t& x_offset, OXTDateTime& x_datetime, int& x_items)
{
	return OXTDateTimeRead(*p_locale, p_format, ctxt.GetCutOff(), p_loose, p_text, x_offset, x_datetime, x_items);
}

static bool read_time_of(OXTExecContext &ctxt, const OXTDateTimeLocale *p_locale, OXTStringRef p_text, uindex_t &x_offset, OXTDateTime& x_datetime, int& x_items)
{
	OXTStringRef t_formats[] = { *p_locale -> time_formats[1], *p_locale -> time_formats[0],
								*p_locale -> time24_formats[1], *p_locale -> time24_formats[0] };
	for (OXTStringRef t_format : t_formats)
		if (read_form(ctxt, p_locale, t_format, true, p_text, x_offset, x_datetime, x_items))
			return true;

	return false;
}

// We have to make time parsing more permissive. This is because of the introduction of system
// times when nobody's scripts are ready for it.
//
static bool read_time(OXTExecContext &ctxt, const OXTDateTimeLocale *p_locale, OXTStringRef p_text, uindex_t &x_offset, OXTDateTime& x_datetime, int& x_items)
{
	// OXT-Beyond: the user's language gets its turn, too, when an English format
	// took only the beginning: "02:07" of "02:07 p. m.". (It could not be read
	// then.) The one that takes more is the right one.
	uindex_t t_offset = x_offset;
	OXTDateTime t_datetime = x_datetime;
	int t_items = x_items;

	bool t_is_english;
	t_is_english = read_time_of(ctxt, s_english, p_text, x_offset, x_datetime, x_items);
	if (p_locale == s_english || (t_is_english && x_offset >= OXTStringGetLength(p_text)))
		return t_is_english;

	if (!read_time_of(ctxt, p_locale, p_text, t_offset, t_datetime, t_items) ||
		(t_is_english && t_offset <= x_offset))
		return t_is_english;

	x_offset = t_offset;
	x_datetime = t_datetime;
	x_items = t_items;
	return true;
}

// OXT-Beyond: HyperCard's seconds. In a stack whose hyperTalkCompatible is
//   true (OXTExecContext::IsHyperTalkCompatible), the seconds, and a date
//   converted to or from seconds, count from midnight on 1 January 1904 in
//   local time, as HyperCard's did (it read the Macintosh's clock, which
//   kept local time), where the engine's count from 1970 in universal time.
//   A day is 86400 of them whatever the time zone, so a date's seconds and
//   86400 more are the next day's, across a change to or from daylight
//   saving time too, and the seconds mod 86400 are the time of day. They
//   are counted here, where the system's own conversions would be limited
//   to the years its time_t holds.

// The days from 1 January 1904 to 1 January 1970
#define kOXTDateHyperTalkEpochDays 24107

// The date and time, in universal time as the conversions keep it, of
// HyperCard's seconds p_seconds, to the nearest second; false where the
// system cannot convert it
static bool hypertalk_seconds_to_datetime(double p_seconds, OXTDateTime& r_datetime)
{
	// About 31 million years either way, as on Windows (w32date.cpp)
	if (!(fabs(p_seconds) < 1e15))
		return false;

	int64_t t_seconds = (int64_t)floor(p_seconds + 0.5);
	int64_t t_days = OXTCalendar::FloorDiv(t_seconds, 86400);
	int64_t t_time = t_seconds - t_days * 86400;

	int64_t t_year;
	int t_month, t_day;
	OXTCalendar::CivilFromDays(t_days - kOXTDateHyperTalkEpochDays, t_year, t_month, t_day);

	OXTDateTime t_datetime;
	t_datetime . year = (int4)t_year;
	t_datetime . month = t_month;
	t_datetime . day = t_day;
	t_datetime . hour = (int4)(t_time / 3600);
	t_datetime . minute = (int4)(t_time / 60 % 60);
	t_datetime . second = (int4)(t_time % 60);
	t_datetime . bias = 0;

	if (!OXTS_datetimetouniversal(t_datetime))
		return false;

	r_datetime = t_datetime;
	return true;
}

// HyperCard's seconds of a date and time in universal time
static bool hypertalk_seconds_from_datetime(OXTDateTime p_datetime, double& r_seconds)
{
	if (!OXTS_datetimetolocal(p_datetime))
		return false;

	int64_t t_days = OXTCalendar::DaysFromCivil(p_datetime . year, p_datetime . month, p_datetime . day) + kOXTDateHyperTalkEpochDays;
	r_seconds = (double)t_days * 86400.0 + p_datetime . hour * 3600 + p_datetime . minute * 60 + p_datetime . second;
	return true;
}

bool OXTD_hypertalk_seconds(double p_seconds, double& r_seconds)
{
	OXTDateTime t_datetime;
	if (!OXTS_secondstodatetime(p_seconds, t_datetime))
		return false;
	return hypertalk_seconds_from_datetime(t_datetime, r_seconds);
}

static bool seconds_to_datetime(OXTExecContext &ctxt, double p_seconds, OXTDateTime& r_datetime)
{
	// OXT-Beyond: HyperCard's seconds in a HyperCard stack
	if (ctxt.IsHyperTalkCompatible())
		return hypertalk_seconds_to_datetime(p_seconds, r_datetime);
	return OXTS_secondstodatetime(p_seconds, r_datetime);
}

// The dateItems, whose parts may be past the end of their month, day or hour. (What comes
// after them is not looked at.)
static bool read_items(OXTExecContext &ctxt, OXTStringRef p_text, OXTDateTime& x_datetime)
{
	uindex_t t_offset = 0;
	int t_items = 0;
	if (!read_form(ctxt, s_english, *s_common_forms -> items, false, p_text, t_offset, x_datetime, t_items))
		return false;
	OXTDateTimeNormalize(x_datetime);
	return true;
}

// From the date that an internet date says, with its zone, to universal time
static bool internet_date_to_universal(OXTDateTime& x_datetime)
{
	if (!OXTDateTimeIsValid(x_datetime))
		return false;

	x_datetime . minute -= x_datetime . bias;
	x_datetime . bias = 0;
	OXTDateTimeNormalize(x_datetime);
	return true;
}

// OXT-Beyond: the sql date, which is the date and time, or the date alone (midnight), and
// nothing after it; local time, as "the sql date" gives it
static bool read_sql_date(OXTExecContext &ctxt, OXTStringRef p_text, OXTDateTime& x_datetime)
{
	// (only the parts that are read are set, so a date alone leaves the time as this)
	x_datetime = {};
	for (OXTStringRef t_format : { *s_common_forms -> sql_date, *s_common_forms -> sql_day })
	{
		uindex_t t_offset = 0;
		int t_items = 0;
		if (read_form(ctxt, s_english, t_format, false, p_text, t_offset, x_datetime, t_items) &&
			t_offset == OXTStringGetLength(p_text))
			return OXTDateTimeIsValid(x_datetime);
	}
	return false;
}

// What a text had no part for: the date is today's, or of this year, and the time midnight
static bool complete_datetime(int p_items, OXTDateTime& x_datetime)
{
	if ((p_items & DATETIME_ITEM_DATE) != DATETIME_ITEM_DATE)
	{
		OXTDateTime t_today;
		OXTS_getlocaldatetime(t_today);
		if ((p_items & DATETIME_ITEM_DAY) == 0)
			x_datetime . day = t_today . day;
		if ((p_items & DATETIME_ITEM_MONTH) == 0)
			x_datetime . month = t_today . month;
		if ((p_items & DATETIME_ITEM_YEAR) == 0)
			x_datetime . year = t_today . year;
	}

	if ((p_items & DATETIME_ITEM_HOUR) == 0)
	{
		x_datetime . hour = 0;
		x_datetime . minute = 0;
		x_datetime . second = 0;
		x_datetime . bias = 0;
	}
	else if ((p_items & DATETIME_ITEM_SECOND) == 0)
		x_datetime . second = 0;

	return OXTDateTimeIsValid(x_datetime);
}

// A date, a time, or both, in the forms that the script names
static bool read_named_forms(OXTExecContext &ctxt, OXTStringRef p_text, Convert_form p_first, Convert_form p_second, OXTDateTime& x_datetime)
{
	uindex_t t_offset = 0;
	int t_items = 0;

	ConvertForm t_form = decompose_form(ctxt, p_first);
	for (;;)
	{
		if (t_form . is_time ? !read_time(ctxt, t_form . locale, p_text, t_offset, x_datetime, t_items)
							 : !read_form(ctxt, t_form . locale, t_form . format, true, p_text, t_offset, x_datetime, t_items))
			return false;
		if (p_second == CF_UNDEFINED)
			break;

		// (after half of the words of a form it is the first form again)
		ConvertForm t_second = decompose_form(ctxt, p_second);
		if (t_second . format == nil)
			t_second . format = t_form . format;
		t_form = t_second;
		p_second = CF_UNDEFINED;
	}

	// AL-2014-03-04: [[ Bug 12104 ]] If we have more to parse here, then parsing failed.
	if (OXTStringGetLength(p_text) > t_offset)
		return false;

	return complete_datetime(t_items, x_datetime);
}

// A date, a time, or both, each in whichever form can read it, from p_offset on
static bool read_any_form(OXTExecContext &ctxt, OXTStringRef p_text, uindex_t p_offset, int p_items, OXTDateTime& x_datetime)
{
	const OXTDateTimeLocale *t_locale = ctxt.GetUseSystemDate() ? OXTS_getdatetimelocale() : s_english;

	// Order for dates:
	//   long date
	//   abbrev date
	//   short date
	//
	// Order for times:
	//   long time
	//   short time
	//   long time 24
	//   short time 24
	bool t_has_date = false;
	bool t_has_time = false;
	uindex_t t_length = OXTStringGetLength(p_text);
	while (p_offset < t_length && !(t_has_date && t_has_time))
	{
		bool t_changed = false;
		for (int i = 2; i >= 0 && !t_has_date; i--)
			if (read_form(ctxt, t_locale, *t_locale -> date_formats[i], true, p_text, p_offset, x_datetime, p_items))
				t_has_date = t_changed = true;

		if (!t_has_time && read_time(ctxt, t_locale, p_text, p_offset, x_datetime, p_items))
			t_has_time = t_changed = true;

		if (!t_changed)
			break;
	}

	return p_offset >= t_length && complete_datetime(p_items, x_datetime);
}

// A text in a form that is not named
static bool read_datetime(OXTExecContext &ctxt, OXTStringRef p_text, OXTDateTime& r_datetime)
{
	if (read_items(ctxt, p_text, r_datetime))
		return OXTS_datetimetouniversal(r_datetime);

	// OXT-Beyond: an internet date is read as one, with its zone, when
	//   the whole input is one. LiveCode 7.0 turned the old test (the
	//   parser had moved its pointer to the end of the input) into
	//   "the input is empty", which is never true here, so from 2014 a
	//   date such as "Mon, 16 Nov 2026 12:00:00 +0000" fell through to
	//   the branch below: the internet date parse had already filled
	//   in the date and moved the offset to the end, and that branch
	//   took its time as local time, dropping the "+0000". Only
	//   "convert ... from internet date" applied the zone. A date in
	//   the local zone converts as before; one in another zone now
	//   converts to the moment it names.
	uindex_t t_offset = 0;
	int t_items = 0;
	if (read_form(ctxt, s_english, *s_common_forms -> internet_date, false, p_text, t_offset, r_datetime, t_items) &&
		t_offset == OXTStringGetLength(p_text))
		return internet_date_to_universal(r_datetime);

	return read_any_form(ctxt, p_text, t_offset, t_items, r_datetime) && OXTS_datetimetouniversal(r_datetime);
}

bool OXTD_convert_to_datetime(OXTExecContext &ctxt, OXTValueRef p_input, Convert_form p_primary_from, Convert_form p_secondary_from, OXTDateTime &r_datetime)
{
	// Make sure 'empty' is not a date
	if (OXTValueIsEmpty(p_input))
		return false;

	OXTDateTime t_datetime = {};

	real64_t t_seconds;
	if (p_primary_from == CF_SECONDS)
	{
		if (!ctxt.ConvertToReal(p_input, t_seconds) || !seconds_to_datetime(ctxt, t_seconds, t_datetime))
			return false;
		r_datetime = t_datetime;
		return true;
	}

	if (p_primary_from == CF_UNDEFINED && ctxt.ConvertToReal(p_input, t_seconds))
	{
		if (t_seconds < SECONDS_MIN || t_seconds > SECONDS_MAX || !seconds_to_datetime(ctxt, t_seconds, t_datetime))
			return false;
		r_datetime = t_datetime;
		return true;
	}

	OXTAutoStringRef t_string;
	if (!ctxt.ConvertToString(p_input, &t_string) || OXTStringIsEmpty(*t_string))
		return false;

	bool t_success;
	switch (p_primary_from)
	{
	case CF_UNDEFINED:
		t_success = read_datetime(ctxt, *t_string, t_datetime);
		break;

	case CF_DATEITEMS:
		t_success = read_items(ctxt, *t_string, t_datetime) && OXTS_datetimetouniversal(t_datetime);
		break;

	case CF_SQL_DATE:
		t_success = read_sql_date(ctxt, *t_string, t_datetime) && OXTS_datetimetouniversal(t_datetime);
		break;

	case CF_INTERNET_DATE:
	{
		// (what comes after it is not looked at)
		uindex_t t_offset = 0;
		int t_items = 0;
		t_success = read_form(ctxt, s_english, *s_common_forms -> internet_date, false, *t_string, t_offset, t_datetime, t_items) &&
			internet_date_to_universal(t_datetime);
		break;
	}

	default:
		t_success = read_named_forms(ctxt, *t_string, p_primary_from, p_secondary_from, t_datetime) &&
			OXTS_datetimetouniversal(t_datetime);
		break;
	}

	if (t_success)
		r_datetime = t_datetime;
	return t_success;
}

bool OXTD_convert_from_datetime(OXTExecContext &ctxt, OXTDateTime p_datetime, Convert_form p_primary_to, Convert_form p_secondary_to, OXTValueRef &r_output)
{
	if (p_primary_to == CF_SECONDS)
	{
		// OXT-Beyond: HyperCard's seconds in a HyperCard stack
		double t_seconds;
		if (ctxt.IsHyperTalkCompatible() ? !hypertalk_seconds_from_datetime(p_datetime, t_seconds)
										 : !OXTS_datetimetoseconds(p_datetime, t_seconds))
			return false;

		ctxt.SetTheResultToNumber(t_seconds);
		OXTNumberRef t_number;
		if (!OXTNumberCreateWithReal(t_seconds, t_number))
			return false;
		r_output = t_number;
		return true;
	}

	if (!OXTS_datetimetolocal(p_datetime))
		return false;

	OXTAutoStringRef t_text;
	ConvertForm t_form = decompose_form(ctxt, p_primary_to);
	if (t_form . format == nil || !OXTDateTimeWrite(*t_form . locale, t_form . format, p_datetime, &t_text))
		return false;

	if (p_primary_to != CF_INTERNET_DATE && p_primary_to != CF_SQL_DATE &&
		p_secondary_to != CF_UNDEFINED && p_secondary_to != CF_DATEITEMS)
	{
		// Of a second form there may be half of the words: "convert tDate to long long date".
		// That is the one form then. (It ended the engine.)
		ConvertForm t_second = decompose_form(ctxt, p_secondary_to);
		if (t_second . format != nil)
		{
			OXTAutoStringRef t_second_text, t_both;
			if (!OXTDateTimeWrite(*t_second . locale, t_second . format, p_datetime, &t_second_text) ||
				!OXTStringFormat(&t_both, "%@ %@", *t_text, *t_second_text))
				return false;
			r_output = t_both . Take();
			return true;
		}
	}

	r_output = t_text . Take();
	return true;
}

bool OXTD_convert(OXTExecContext &ctxt, OXTValueRef p_input, Convert_form p_primary_from, Convert_form p_secondary_from, Convert_form p_primary_to, Convert_form p_secondary_to, OXTStringRef &r_converted)
{
	bool t_success;

	// MM-2012-03-01: [[ BUG 10006]] Primaries and secondaries mixed up
	OXTDateTime t_datetime;

	t_success = OXTD_convert_to_datetime(ctxt, p_input, p_primary_from, p_secondary_from, t_datetime);

	OXTAutoValueRef t_output;
    if (t_success)
        t_success = OXTD_convert_from_datetime(ctxt, t_datetime, p_primary_to, p_secondary_to, &t_output);
	
	OXTAutoStringRef t_string;
	if (t_success)
		t_success = ctxt.ConvertToString(*t_output, &t_string);
	
	if (t_success)
		r_converted = OXTValueRetain(*t_string);
    
	return t_success;
}

///////////////////////////////////////////////////////////////////////////////
