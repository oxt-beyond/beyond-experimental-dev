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

// How dates and times are written and read (dateformat.h). (This was in date.cpp, and the
// forms of Windows and macOS were in w32date.cpp and syscfdate.cpp.) Nothing here asks
// the system, so that engine/test/test_dateformat.cpp can try it on every platform.

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dateformat.h"
#include "calendardays.h"

#include <ctype.h>

////////////////////////////////////////////////////////////////////////////////

namespace
{

// The C library's isspace() is for the characters up to 0xFF. On Linux it read past the end
// of its table for any other, and took what it found there for an answer: the second letter
// of the Hindi word for PM was a space, and a time with it could not be read again. (That of
// macOS knows all characters.)
bool is_space(unichar_t p_char)
{
#if !defined(__APPLE__)
	if (p_char > 0xFF)
		return false;
#endif
	return isspace(p_char) != 0;
}

// Whether it stands for a part of a date in a pattern of macOS. Those of other alphabets
// are words, which need no quotes there
bool is_pattern_letter(unichar_t p_char)
{
	return (p_char >= 'a' && p_char <= 'z') || (p_char >= 'A' && p_char <= 'Z');
}

bool is_digit(unichar_t p_char)
{
	return p_char >= '0' && p_char <= '9';
}

char_t ascii_lowercase(char_t p_char)
{
	return p_char >= 'A' && p_char <= 'Z' ? p_char + ('a' - 'A') : p_char;
}

// A text, and a place in it
class Scanner
{
public:
	Scanner(OXTStringRef p_text, uindex_t p_offset)
		: m_text(p_text != nil ? p_text : kOXTEmptyString), m_native(OXTStringGetNativeCharPtr(m_text)),
		  m_length(OXTStringGetLength(m_text)), offset(p_offset)
	{
	}

	bool IsAtEnd() const
	{
		return offset >= m_length;
	}

	uindex_t GetLength() const
	{
		return m_length;
	}

	// The end, and every place after it, has a null: after a number that is not there
	// (a year left out, a sign at the end) the place is one or two after the end
	unichar_t CharAt(uindex_t p_offset) const
	{
		if (p_offset >= m_length)
			return '\0';
		if (m_native != nil && m_native[p_offset] < 0x80)
			return m_native[p_offset];
		return OXTStringGetCharAtIndex(m_text, p_offset);
	}

	unichar_t Char() const
	{
		return CharAt(offset);
	}

	unichar_t Next()
	{
		return CharAt(offset++);
	}

	void SkipSpaces()
	{
		while (offset < m_length && is_space(Char()))
			offset++;
	}

	void SkipTo(unichar_t p_char)
	{
		while (offset < m_length && Char() != p_char)
			offset++;
	}

	// Whether the word is next, in capital or small letters. If it is, it is passed
	bool SkipWord(OXTStringRef p_word)
	{
		if (OXTStringIsEmpty(p_word))
			return false;

		uindex_t t_length = OXTStringGetLength(p_word);
		const char_t *t_word = m_native != nil ? OXTStringGetNativeCharPtr(p_word) : nil;
		if (t_word != nil && offset < m_length)
		{
			// Most words are not it from the first letter on
			char_t t_first = m_native[offset];
			if (t_first < 0x80 && t_word[0] < 0x80 && ascii_lowercase(t_first) != ascii_lowercase(t_word[0]))
				return false;
		}

		if (!OXTStringSubstringContains(m_text, OXTRangeMake(offset, t_length), p_word, kOXTStringOptionCompareCaseless))
			return false;
		offset += t_length;
		return true;
	}

	bool SkipOneOf(const OXTAutoStringRef *p_words, int4 p_count, int4& r_number)
	{
		for (int4 i = 0; i < p_count; i++)
			if (SkipWord(*p_words[i]))
			{
				r_number = i + 1;
				return true;
			}
		return false;
	}

	// The number that is next, which may have a sign. Where there is none, the place is
	// after what was looked at all the same: a year that is left out takes the space after
	// it along, and texts with one are read because of it.
	bool SkipNumber(int4& r_number)
	{
		unichar_t t_char = Next();
		bool t_negative = t_char == '-';
		if (t_char == '-' || t_char == '+')
			t_char = Next();
		if (!is_digit(t_char))
			return false;

		// (what is more than an int holds begins at its other end again)
		uint4 t_number = 0;
		for (; is_digit(t_char); t_char = Next())
			t_number = t_number * 10 + (t_char - '0');
		offset--;

		r_number = (int4)(t_negative ? 0 - t_number : t_number);
		return true;
	}

private:
	OXTStringRef m_text;
	// The characters of a text that has none but the system's
	const char_t *m_native;
	uindex_t m_length;

public:
	uindex_t offset;
};

// Reads a text in a form, part by part
class Reader
{
public:
	Reader(const OXTDateTimeLocale& p_locale, OXTStringRef p_format, int4 p_century_cutoff, bool p_loose, OXTStringRef p_text, uindex_t p_offset)
		: m_locale(p_locale), m_format(p_format, 0), m_text(p_text, p_offset), m_century_cutoff(p_century_cutoff),
		  m_loose_parts(p_loose), m_loose_separators(p_loose)
	{
	}

	bool Read()
	{
		if (m_format . Char() == '!')
		{
			m_loose_parts = m_loose_separators = false;
			m_format . offset++;
		}
		else if (m_format . Char() == '^' && m_loose_parts)
		{
			m_loose_separators = false;
			m_format . offset++;
		}

		while (!m_format . IsAtEnd())
		{
			unichar_t t_char = m_format . Next();
			Part t_part = t_char == '%' ? ReadPart() : ReadSeparator(t_char);
			if (t_part == Part::kWrong)
				return false;
			if (t_part == Part::kMissing)
			{
				m_format . SkipTo('%');
				m_text . SkipSpaces();
			}
		}
		return IsWhole();
	}

	// What was read. Everything else stays as it is
	void Give(uindex_t& r_offset, OXTDateTime& x_datetime, int& x_items) const
	{
		x_datetime . bias = m_datetime . bias;
		if (Has(DATETIME_ITEM_YEAR))
			x_datetime . year = m_datetime . year;
		if (Has(DATETIME_ITEM_MONTH))
			x_datetime . month = m_datetime . month;
		if (Has(DATETIME_ITEM_DAY))
			x_datetime . day = m_datetime . day;
		if (Has(DATETIME_ITEM_HOUR))
			x_datetime . hour = (int4)((uint4)m_datetime . hour + (m_is_afternoon ? 12 : 0));
		if (Has(DATETIME_ITEM_MINUTE))
			x_datetime . minute = m_datetime . minute;
		if (Has(DATETIME_ITEM_SECOND))
			x_datetime . second = m_datetime . second;

		r_offset = m_text . offset;
		x_items |= m_items;
	}

private:
	enum class Part
	{
		kRead,
		// It is not in the text, and need not be
		kMissing,
		kWrong,
	};

	bool Has(int p_items) const
	{
		return (m_items & p_items) == p_items;
	}

	// There is no year without a month, and no month without a day; and no seconds without
	// minutes, and no minutes without an hour
	bool IsWhole() const
	{
		const int kDate = DATETIME_ITEM_YEAR | DATETIME_ITEM_MONTH | DATETIME_ITEM_DAY;
		const int kTime = DATETIME_ITEM_HOUR | DATETIME_ITEM_MINUTE | DATETIME_ITEM_SECOND;
		return ((m_items & kDate) == 0 || Has(DATETIME_ITEM_MONTH | DATETIME_ITEM_DAY)) &&
			   ((m_items & kTime) == 0 || Has(DATETIME_ITEM_HOUR | DATETIME_ITEM_MINUTE));
	}

	Part ReadNumber(int4& r_number, int p_item)
	{
		if (!m_text . SkipNumber(r_number))
			return Part::kWrong;
		m_items |= p_item;
		return Part::kRead;
	}

	// MW-2007-09-11: [[ Bug 5293 ]] Fix the problem where you can't mix abbrev/long forms
	//   of month names and weekday names.
	bool SkipName(const OXTAutoStringRef *p_names, const OXTAutoStringRef *p_others, int4 p_count, int4& r_number)
	{
		return m_text . SkipOneOf(p_names, p_count, r_number) ||
			   (m_loose_parts && m_text . SkipOneOf(p_others, p_count, r_number));
	}

	Part ReadWeekday(const OXTAutoStringRef *p_names, const OXTAutoStringRef *p_others)
	{
		int4 t_weekday;
		if (SkipName(p_names, p_others, 7, t_weekday))
			return Part::kRead;
		return m_loose_parts ? Part::kMissing : Part::kWrong;
	}

	Part ReadMonth(const OXTAutoStringRef *p_names, const OXTAutoStringRef *p_others)
	{
		if (!SkipName(p_names, p_others, 12, m_datetime . month))
			return Part::kWrong;
		m_items |= DATETIME_ITEM_MONTH;
		return Part::kRead;
	}

	Part ReadYear(uindex_t p_start)
	{
		if (ReadNumber(m_datetime . year, DATETIME_ITEM_YEAR) == Part::kWrong)
			return m_loose_parts ? Part::kMissing : Part::kWrong;

		// A year in two digits, or in one
		if (m_datetime . year < 100 && m_text . offset - p_start <= 2)
			m_datetime . year += m_datetime . year < m_century_cutoff ? 2000 : 1900;
		return Part::kRead;
	}

	Part ReadHalfOfDay()
	{
		if (m_text . SkipWord(*m_locale . time_evening_suffix))
			m_is_afternoon = true;
		else if (!OXTStringIsEmpty(*m_locale . time_morning_suffix) && !m_text . SkipWord(*m_locale . time_morning_suffix))
			return Part::kWrong;
		return Part::kRead;
	}

	// What follows a "%" in the form
	Part ReadPart()
	{
		uindex_t t_start = m_text . offset;
		unichar_t t_char = m_format . Next();
		if (t_char == '#')
			t_char = m_format . Next();

		while (m_text . Char() == ' ')
			m_text . offset++;

		int4 t_number;
		Part t_part;
		switch (t_char)
		{
		case 'a':
			return ReadWeekday(m_locale . abbrev_weekday_names, m_locale . weekday_names);
		case 'A':
			return ReadWeekday(m_locale . weekday_names, m_locale . abbrev_weekday_names);
		case 'b':
			return ReadMonth(m_locale . abbrev_month_names, m_locale . month_names);
		case 'B':
			return ReadMonth(m_locale . month_names, m_locale . abbrev_month_names);
		case 'w':
			return ReadNumber(t_number, 0);
		case 'd':
			return ReadNumber(m_datetime . day, DATETIME_ITEM_DAY);
		case 'm':
			return ReadNumber(m_datetime . month, DATETIME_ITEM_MONTH);
		case 'y':
		case 'Y':
			return ReadYear(t_start);
		case 'H':
		case 'J':
			return ReadNumber(m_datetime . hour, DATETIME_ITEM_HOUR);
		case 'I':
			t_part = ReadNumber(m_datetime . hour, DATETIME_ITEM_HOUR);
			if (t_part == Part::kRead && m_datetime . hour == 12)
				m_datetime . hour = 0;
			return t_part;
		case 'M':
			return ReadNumber(m_datetime . minute, DATETIME_ITEM_MINUTE);
		case 'S':
			return ReadNumber(m_datetime . second, DATETIME_ITEM_SECOND);
		case 'p':
			return ReadHalfOfDay();
		case 'z':
			t_part = ReadNumber(t_number, 0);
			if (t_part == Part::kRead)
				m_datetime . bias = (t_number / 100) * 60 + (t_number % 100);
			return t_part;
		default:
			return Part::kWrong;
		}
	}

	// Anything else in the form
	Part ReadSeparator(unichar_t p_char)
	{
		// FG-2013-09-10 [[ Bug 11162 ]]
		// One or more spaces in the format string should accept any number of input spaces
		if (is_space(p_char))
		{
			m_text . SkipSpaces();

			// (a letter that stands between two spaces is passed over here, too)
			while (is_space(m_format . CharAt(m_format . offset + 1)))
				m_format . offset++;
			return Part::kRead;
		}

		if (p_char == m_text . Char())
		{
			m_text . offset++;
			return Part::kRead;
		}

		if (m_loose_separators)
			return Part::kMissing;
		if (!m_loose_parts)
			return Part::kWrong;

		// What separates the parts may be missing before the last one, and at the end:
		// "12/25" is a short date
		m_format . SkipTo('%');
		uindex_t t_rest = m_format . GetLength() - m_format . offset;
		return t_rest == 0 || t_rest == 2 || t_rest == 3 ? Part::kMissing : Part::kWrong;
	}

	const OXTDateTimeLocale& m_locale;
	Scanner m_format;
	Scanner m_text;
	int4 m_century_cutoff;

	// What may be missing, or be another: the names and the year, and what separates them
	bool m_loose_parts;
	bool m_loose_separators;

	OXTDateTime m_datetime = {};
	int m_items = 0;
	bool m_is_afternoon = false;
};

// Puts a text together
class Writer
{
public:
	void Char(unichar_t p_char)
	{
		if (p_char >= 0x80)
		{
			Flush();
			m_success = m_success && OXTStringAppendChar(*m_text, p_char);
			return;
		}
		if (m_count == kSize)
			Flush();
		m_chars[m_count++] = (char_t)p_char;
	}

	void Text(OXTStringRef p_text)
	{
		if (OXTStringIsEmpty(p_text))
			return;

		uindex_t t_length = OXTStringGetLength(p_text);
		const char_t *t_chars = OXTStringGetNativeCharPtr(p_text);
		if (t_chars == nil || t_length > kSize - m_count)
			Flush();
		if (t_chars == nil || t_length > kSize)
		{
			m_success = m_success && OXTStringAppend(*m_text, p_text);
			return;
		}
		OXTMemoryCopy(m_chars + m_count, t_chars, t_length);
		m_count += t_length;
	}

	// As printf() writes it with "%0" and the width: the sign is a part of the width
	void Number(int4 p_number, uindex_t p_width, bool p_with_sign = false)
	{
		char_t t_digits[10];
		uindex_t t_count = 0;
		uint4 t_rest = p_number < 0 ? 0 - (uint4)p_number : (uint4)p_number;
		do
		{
			t_digits[t_count++] = '0' + t_rest % 10;
			t_rest /= 10;
		}
		while (t_rest != 0);

		uindex_t t_width = t_count;
		if (p_number < 0 || p_with_sign)
		{
			Char(p_number < 0 ? '-' : '+');
			t_width++;
		}
		for (; t_width < p_width; t_width++)
			Char('0');
		while (t_count > 0)
			Char(t_digits[--t_count]);
	}

	bool Take(OXTStringRef& r_text)
	{
		// (most texts are not longer than the array, and are made at once)
		if (!m_text.IsSet() && m_success)
			return OXTStringCreateWithNativeChars(m_chars, m_count, r_text);
		Flush();
		return m_success && OXTStringCopy(*m_text, r_text);
	}

private:
	void Flush()
	{
		if (!m_text.IsSet())
			m_success = m_success && OXTStringCreateMutable(0, &m_text);
		m_success = m_success && OXTStringAppendNativeChars(*m_text, m_chars, m_count);
		m_count = 0;
	}

	static const uindex_t kSize = 64;
	char_t m_chars[kSize];
	uindex_t m_count = 0;
	OXTAutoStringRef m_text;
	bool m_success = true;
};

// The number of the weekday, 1 for Sunday
int4 weekday_of(const OXTDateTime& p_datetime)
{
	return 1 + OXTCalendar::WeekdayFromDays(OXTCalendar::DaysFromCivil(p_datetime . year, p_datetime . month, p_datetime . day));
}

}

////////////////////////////////////////////////////////////////////////////////

bool OXTDateTimeRead(const OXTDateTimeLocale& p_locale, OXTStringRef p_format, int4 p_century_cutoff, bool p_loose,
					OXTStringRef p_text, uindex_t& x_offset, OXTDateTime& x_datetime, int& x_items)
{
	Reader t_reader(p_locale, p_format, p_century_cutoff, p_loose, p_text, x_offset);
	if (!t_reader . Read())
		return false;
	t_reader . Give(x_offset, x_datetime, x_items);
	return true;
}

bool OXTDateTimeWrite(const OXTDateTimeLocale& p_locale, OXTStringRef p_format, const OXTDateTime& p_datetime, OXTStringRef& r_text)
{
	Scanner t_format(p_format, 0);
	if (t_format . Char() == '!' || t_format . Char() == '^')
		t_format . offset++;

	Writer t_text;
	while (!t_format . IsAtEnd())
	{
		unichar_t t_char = t_format . Next();
		if (t_char != '%')
		{
			t_text . Char(t_char);
			continue;
		}

		t_char = t_format . Next();
		bool t_zeros = t_char != '#';
		if (!t_zeros)
			t_char = t_format . Next();

		const uindex_t t_two = t_zeros ? 2 : 0;
		const bool t_has_month = p_datetime . month >= 1 && p_datetime . month <= 12;
		switch (t_char)
		{
		case 'a': t_text . Text(*p_locale . abbrev_weekday_names[weekday_of(p_datetime) - 1]); break;
		case 'A': t_text . Text(*p_locale . weekday_names[weekday_of(p_datetime) - 1]); break;
		case 'b': t_text . Text(t_has_month ? *p_locale . abbrev_month_names[p_datetime . month - 1] : nil); break;
		case 'B': t_text . Text(t_has_month ? *p_locale . month_names[p_datetime . month - 1] : nil); break;
		case 'w': t_text . Number(weekday_of(p_datetime), 0); break;
		case 'd': t_text . Number(p_datetime . day, t_two); break;
		case 'm': t_text . Number(p_datetime . month, t_two); break;
		case 'y': t_text . Number(p_datetime . year % 100, t_two); break;
		case 'Y': t_text . Number(p_datetime . year, t_zeros ? 4 : 0); break;
		case 'H': t_text . Number(p_datetime . hour, t_two); break;
		case 'I': t_text . Number(p_datetime . hour % 12 == 0 ? 12 : p_datetime . hour % 12, t_two); break;
		case 'J': t_text . Number(p_datetime . hour % 12, t_two); break;
		case 'M': t_text . Number(p_datetime . minute, t_two); break;
		case 'S': t_text . Number(p_datetime . second, t_two); break;
		case 'p': t_text . Text(p_datetime . hour < 12 ? *p_locale . time_morning_suffix : *p_locale . time_evening_suffix); break;
		case 'z': t_text . Number((p_datetime . bias / 60) * 100 + p_datetime . bias % 60, 5, true); break;
		case '%': t_text . Char('%'); break;
		default: break;
		}
	}
	return t_text . Take(r_text);
}

////////////////////////////////////////////////////////////////////////////////

// Makes x_value one from 0 to p_range - 1, and gives the rest to the next larger unit
static void carry_over(int4& x_value, int4 p_range, int4& x_next)
{
	int64_t t_carry = OXTCalendar::FloorDiv(x_value, p_range);
	x_value = (int4)(x_value - t_carry * p_range);
	x_next = (int4)(x_next + t_carry);
}

void OXTDateTimeNormalize(OXTDateTime& x_datetime)
{
	carry_over(x_datetime . second, 60, x_datetime . minute);
	carry_over(x_datetime . minute, 60, x_datetime . hour);
	carry_over(x_datetime . hour, 24, x_datetime . day);

	int4 t_month = (int4)((int64_t)x_datetime . month - 1);
	carry_over(t_month, 12, x_datetime . year);

	int64_t t_year;
	int t_civil_month, t_civil_day;
	OXTCalendar::CivilFromDays(OXTCalendar::DaysFromCivil(x_datetime . year, t_month + 1, x_datetime . day),
							  t_year, t_civil_month, t_civil_day);
	x_datetime . year = (int4)t_year;
	x_datetime . month = t_civil_month;
	x_datetime . day = t_civil_day;
}

bool OXTDateTimeIsValid(const OXTDateTime& p_datetime)
{
	return p_datetime . month >= 1 && p_datetime . month <= 12 &&
			p_datetime . day >= 1 && p_datetime . day <= OXTCalendar::DaysInMonth(p_datetime . year, p_datetime . month) &&
			p_datetime . hour >= 0 && p_datetime . hour <= 23 &&
			p_datetime . minute >= 0 && p_datetime . minute <= 59 &&
			p_datetime . second >= 0 && p_datetime . second <= 59;
}

int64_t OXTDateTimeToSeconds(const OXTDateTime& p_datetime)
{
	int64_t t_months = (int64_t)p_datetime . year * 12 + ((int64_t)p_datetime . month - 1);
	int64_t t_year = OXTCalendar::FloorDiv(t_months, 12);
	int64_t t_month = t_months - t_year * 12 + 1;
	int64_t t_days = OXTCalendar::DaysFromCivil(t_year, t_month, p_datetime . day);
	return t_days * 86400 + (int64_t)p_datetime . hour * 3600 + (int64_t)p_datetime . minute * 60 + p_datetime . second;
}

void OXTDateTimeFromSeconds(int64_t p_seconds, OXTDateTime& r_datetime)
{
	int64_t t_days = OXTCalendar::FloorDiv(p_seconds, 86400);
	int4 t_time = (int4)(p_seconds - t_days * 86400);
	int64_t t_year;
	int t_month, t_day;
	OXTCalendar::CivilFromDays(t_days, t_year, t_month, t_day);

	r_datetime . year = (int4)t_year;
	r_datetime . month = t_month;
	r_datetime . day = t_day;
	r_datetime . hour = t_time / 3600;
	r_datetime . minute = t_time / 60 % 60;
	r_datetime . second = t_time % 60;
	r_datetime . bias = 0;
}

////////////////////////////////////////////////////////////////////////////////

// The code for so many of a letter: "" if there is none, and nil if the letter stands for
// itself
static const char *code_for_letters(OXTDateTimePattern p_kind, unichar_t p_letter, uindex_t p_count)
{
	// Windows has no more than two digits of an hour, and leaves out what it does not know;
	// macOS has no letter that it does not know
	const bool t_is_unicode = p_kind == OXTDateTimePattern::kUnicode;
	const bool t_one = p_count == 1;
	const bool t_two = p_count == 2 || (t_is_unicode && p_count > 2);

	if (p_kind != OXTDateTimePattern::kWindowsTime)
	{
		switch (p_letter)
		{
		case 'd':
			if (!t_is_unicode && p_count > 2)
				return p_count == 3 ? "%a" : p_count == 4 ? "%A" : "";
			return t_one ? "%#d" : "%d";
		case 'M':
			if (p_count > 2)
				return p_count == 3 ? "%b" : t_is_unicode || p_count == 4 ? "%B" : "";
			return t_one ? "%#m" : "%m";
		case 'y':
			if (t_is_unicode)
				return p_count == 2 ? "%y" : "%Y";
			return t_one ? "%#y" : p_count == 2 ? "%y" : p_count == 4 ? "%Y" : "";
		default:
			break;
		}
	}

	if (p_kind != OXTDateTimePattern::kWindowsDate)
	{
		switch (p_letter)
		{
		case 'h': return t_one ? "%#I" : t_two ? "%I" : "";
		case 'H': return t_one ? "%#H" : t_two ? "%H" : "";
		case 'm': return t_one ? "%#M" : t_two ? "%M" : "";
		case 's': return t_one ? "%#S" : t_two ? "%S" : "";
		default:
			break;
		}
	}

	if (p_kind == OXTDateTimePattern::kWindowsTime && p_letter == 't')
		return "%p";

	if (t_is_unicode)
	{
		switch (p_letter)
		{
		case 'E': return p_count < 4 ? "%a" : "%A";
		// The weekday where it stands alone, as Finnish has it. (One or two are its number)
		case 'c': return p_count < 3 ? nil : p_count == 3 ? "%a" : "%A";
		case 'K': return t_one ? "%#J" : "%J";
		// Chinese in Taiwan has words for more times of the day ("B"). Its two for before and
		// after noon are used in their place
		case 'a':
		case 'B': return "%p";
		// The era and the time zone, which no date or time has here
		case 'G':
		case 'Z': return "";
		default:
			break;
		}
	}
	return nil;
}

bool OXTDateTimeFormatFromPattern(OXTDateTimePattern p_kind, OXTStringRef p_pattern, const char *p_exact, OXTStringRef& r_format)
{
	Writer t_format;
	for (; *p_exact != '\0'; p_exact++)
		t_format . Char(*p_exact);

	Scanner t_pattern(p_pattern, 0);
	while (!t_pattern . IsAtEnd())
	{
		unichar_t t_char = t_pattern . Next();

		// What is in quotes stands for itself, up to the end if the second one is not there
		if (t_char == '\'')
		{
			while (!t_pattern . IsAtEnd() && (t_char = t_pattern . Next()) != '\'')
				t_format . Char(t_char);
			continue;
		}

		uindex_t t_count = 1;
		while (t_pattern . Char() == t_char && !t_pattern . IsAtEnd())
		{
			t_count++;
			t_pattern . offset++;
		}

		const char *t_code = code_for_letters(p_kind, t_char, t_count);
		if (t_code != nil)
		{
			for (; *t_code != '\0'; t_code++)
				t_format . Char(*t_code);
			continue;
		}

		// The narrow space that macOS 13 and later have before AM and PM is the plain one that
		// scripts look for, and that was there before
		if (p_kind == OXTDateTimePattern::kUnicode && t_char == 0x202F)
			t_char = ' ';

		// A part that dates and times do not have here, such as the week
		if (p_kind == OXTDateTimePattern::kUnicode && is_pattern_letter(t_char))
			return false;

		for (; t_count > 0; t_count--)
			t_format . Char(t_char);
	}
	return t_format . Take(r_format);
}

////////////////////////////////////////////////////////////////////////////////
