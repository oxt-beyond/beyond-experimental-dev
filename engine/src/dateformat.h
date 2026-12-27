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

#ifndef DATEFORMAT_H
#define DATEFORMAT_H

// How dates and times are written and read (dateformat.cpp).
//
// The form of a date or a time, such as the short date, is a text with codes in it:
//
//   %a  the weekday, abbreviated     %A  the weekday
//   %b  the month, abbreviated       %B  the month
//   %w  the number of the weekday, 1 for Sunday
//   %d  the day                      %m  the number of the month
//   %y  the last two digits of the year      %Y  the year in four digits
//   %H  the hour from 00 to 23
//   %I  the hour from 01 to 12       %J  the hour from 00 to 11
//   %M  the minutes                  %S  the seconds
//   %p  the word for before or after noon
//   %z  the time zone: +0100         %%  a percent sign
//
// A number after "%#" has no zeros in front. All else stands for itself.
//
// The first character may say how exact a text has to be, when it is read loosely: with
// "!" it has to be as the form is, and with "^" what separates the parts has to be. It
// is no part of what is written.

struct MCDateTime
{
	int4 year;
	int4 month;
	int4 day;
	int4 hour;
	int4 minute;
	int4 second;
	// The minutes that the local time is ahead of universal time
	int4 bias;
};

// The parts that a text had
#define DATETIME_ITEM_YEAR (1 << 0)
#define DATETIME_ITEM_MONTH (1 << 1)
#define DATETIME_ITEM_DAY (1 << 2)
#define DATETIME_ITEM_HOUR (1 << 3)
#define DATETIME_ITEM_MINUTE (1 << 4)
#define DATETIME_ITEM_SECOND (1 << 5)

#define DATETIME_ITEM_DATE (DATETIME_ITEM_YEAR | DATETIME_ITEM_MONTH | DATETIME_ITEM_DAY)

// The names that a language has for days and months, and its forms of dates and times. A
// text that was not set is empty
struct MCDateTimeLocale
{
	// (from Sunday)
	MCAutoStringRef weekday_names[7];
	MCAutoStringRef abbrev_weekday_names[7];
	MCAutoStringRef month_names[12];
	MCAutoStringRef abbrev_month_names[12];
	// Short, abbreviated and long
	MCAutoStringRef date_formats[3];
	// Short and long, with the words for before and after noon, and without them
	MCAutoStringRef time_formats[2];
	MCAutoStringRef time24_formats[2];
	MCAutoStringRef time_morning_suffix;
	MCAutoStringRef time_evening_suffix;
};

// Reads a date or a time that is written in the given form, from x_offset in the text on.
// Only when it can be read are x_offset (what follows is not looked at), the parts of
// x_datetime that the text has, its bias, and x_items changed.
//
// With p_loose a weekday and a year may be missing, a name may be abbreviated or not, and
// what separates the parts may be missing. A year in two digits before p_century_cutoff is
// one of the 21st century.
bool MCDateTimeRead(const MCDateTimeLocale& p_locale, MCStringRef p_format, int4 p_century_cutoff, bool p_loose,
					MCStringRef p_text, uindex_t& x_offset, MCDateTime& x_datetime, int& x_items);

// Writes a date and time in the given form
bool MCDateTimeWrite(const MCDateTimeLocale& p_locale, MCStringRef p_format, const MCDateTime& p_datetime, MCStringRef& r_text);

// Makes 31 April 1 May, and 24:00 the next day
void MCDateTimeNormalize(MCDateTime& x_datetime);

// Whether each part is one that a date and a time can have
bool MCDateTimeIsValid(const MCDateTime& p_datetime);

// The systems say how a language writes dates and times with a letter for each part, as
// many as it has digits: "dd.MM.yyyy". These give the form that says the same.
enum class MCDateTimePattern
{
	kWindowsDate,
	kWindowsTime,
	// macOS and iOS, dates and times
	kUnicode,
};

// p_exact is put in front: "!", "^", or nothing. False if there is no form for it
bool MCDateTimeFormatFromPattern(MCDateTimePattern p_kind, MCStringRef p_pattern, const char *p_exact, MCStringRef& r_format);

#endif
