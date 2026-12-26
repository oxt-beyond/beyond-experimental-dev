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
   Seth Morrow (2026), Mark Wieder (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

// How the user's language writes dates and times. (This was in sysunxdate.cpp.)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "date.h"

////////////////////////////////////////////////////////////////////////////////

#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER) || defined(__EMSCRIPTEN__)

#include "sysunxdatelocale.h"

#include <locale.h>
#include <string.h>

#include <string>

// The C library has its formats in strftime()'s notation. The engine's (date.cpp)
// has the same letters, but fewer of them.
static std::string engine_format(const char *p_format)
{
	std::string t_format;
	const char *t_next = p_format;
	while (*t_next != '\0')
	{
		if (*t_next != '%')
		{
			t_format += *t_next++;
			continue;
		}
		t_next++;

		// "%-d" is a day without a zero before it: "%#d" here
		bool t_zero = true;
		for (; *t_next != '\0' && strchr("-_0^#", *t_next) != nil; t_next++)
			if (*t_next == '-' || *t_next == '_')
				t_zero = false;

		// "%Ey" is the year of an era, and "%Oy" one in digits of the language's
		// own. Here there are only the plain ones
		bool t_era = false;
		for (; *t_next == 'E' || *t_next == 'O'; t_next++)
			if (*t_next == 'E')
				t_era = true;
		if (*t_next == '\0')
			break;

		char t_letter = *t_next++;
		if (t_letter == 'y' && t_era)
			t_letter = 'Y';
		switch (t_letter)
		{
		case 'd': case 'm': case 'y': case 'Y':
		case 'H': case 'I': case 'M': case 'S':
			t_format += t_zero ? "%" : "%#";
			t_format += t_letter;
			break;

		case 'a': case 'A': case 'b': case 'B': case 'p': case '%':
			t_format += '%';
			t_format += t_letter;
			break;

		case 'e': t_format += "%#d"; break;
		case 'h': t_format += "%b"; break;
		case 'k': t_format += "%H"; break;
		case 'l': t_format += "%I"; break;
		case 'P': t_format += "%p"; break;

		case 'D': t_format += "%m/%d/%y"; break;
		case 'F': t_format += "%Y-%m-%d"; break;
		case 'R': t_format += "%H:%M"; break;
		case 'T': t_format += "%H:%M:%S"; break;

		case 'n': case 't': t_format += ' '; break;

		case 'C':
			// The century, and after it the rest of the year
			if (strncmp(t_next, "%y", 2) == 0)
				t_format += "%Y", t_next += 2;
			else if (strncmp(t_next, "%Oy", 3) == 0 || strncmp(t_next, "%Ey", 3) == 0)
				t_format += "%Y", t_next += 3;
			break;

		// The time zone, which no other platform has in its times, and what else
		// there may be
		default:
			break;
		}
	}

	// (of what was left out there may be a space at the end)
	while (!t_format.empty() && t_format.front() == ' ')
		t_format.erase(0, 1);
	while (!t_format.empty() && t_format.back() == ' ')
		t_format.erase(t_format.size() - 1);
	return t_format;
}

// PM-2015-09-07: [[ Bug 9942 ]] On Linux, the short/abbr system time should
//  not return the seconds
static std::string without_seconds(std::string p_format)
{
	size_t t_from = p_format.find("%S");
	if (t_from == std::string::npos)
		return p_format;
	size_t t_to = t_from + 2;

	// What separates them goes with them, or else the word that the language has
	// for them. Where neither is to be seen they stay
	if (t_from > 0 && (p_format[t_from - 1] == ':' || p_format[t_from - 1] == '.'))
		t_from--;
	else
	{
		size_t t_word = t_to;
		while (t_to < p_format.size() && p_format[t_to] != '%' && p_format[t_to] != ' ')
			t_to++;
		if (t_to == t_word)
			return p_format;
		while (t_from > 0 && p_format[t_from - 1] == ' ')
			t_from--;
	}
	return p_format.erase(t_from, t_to - t_from);
}

static void set_text(MCStringRef& x_field, const std::string& p_text)
{
	// SN-2015-04-07: [[ Bug 15161 ]] We get a system string, not a C-string.
	MCAutoStringRef t_text;
#if defined(__LINUX__)
	bool t_success = MCStringCreateWithSysStringLossy(p_text.c_str(), &t_text);
#else
	// (the web's C library has English alone)
	bool t_success = MCStringCreateWithSysString(p_text.c_str(), &t_text);
#endif
	if (t_success)
		MCValueAssign(x_field, *t_text);
}

void MCUnixFetchDateTimeLocale(MCUnixLanguageInfo p_language, MCDateTimeLocale& r_locale)
{
	// OK-2007-05-23: Fix for bug 5035. Adjusted to ensure that first element of weekday names is always Sunday.
	for (int i = 0; i < 7; i++)
	{
		set_text(r_locale . weekday_names[i], p_language(DAY_1 + i));
		set_text(r_locale . abbrev_weekday_names[i], p_language(ABDAY_1 + i));
	}
	for (int i = 0; i < 12; i++)
	{
		set_text(r_locale . month_names[i], p_language(MON_1 + i));
		set_text(r_locale . abbrev_month_names[i], p_language(ABMON_1 + i));
	}

	set_text(r_locale . date_formats[0], "^" + engine_format(p_language(D_FMT)));
	set_text(r_locale . date_formats[1], "%a, %b %#d, %#Y");
	set_text(r_locale . date_formats[2], "%A, %B %#d, %#Y");

	std::string t_morning = p_language(AM_STR);
	std::string t_evening = p_language(PM_STR);
	bool t_has_words = t_morning.find_first_not_of(' ') != std::string::npos &&
			t_evening.find_first_not_of(' ') != std::string::npos;

	// AL-2014-01-16: [[ Bug 11672 ]] If the locale doesn't use AM/PM, then always use 24-hour time.
	std::string t_time = engine_format(p_language(T_FMT_AMPM));
	if (t_time.empty() ||
		(t_time.find("%I") != std::string::npos && (!t_has_words || t_time.find("%p") == std::string::npos)))
		t_time = "%H:%M:%S";
	set_text(r_locale . time_formats[0], "!" + without_seconds(t_time));
	set_text(r_locale . time_formats[1], "!" + t_time);

	set_text(r_locale . time24_formats[0], "!%H:%M");
	set_text(r_locale . time24_formats[1], "!%H:%M:%S");

	set_text(r_locale . time_morning_suffix, t_has_words ? t_morning : "AM");
	set_text(r_locale . time_evening_suffix, t_has_words ? t_evening : "PM");
}

const MCDateTimeLocale *MCS_getdatetimelocale(void)
{
	static MCDateTimeLocale *s_locale = nil;
	if (s_locale == nil)
	{
		char *old_locale, *stored_locale;
		old_locale = setlocale(LC_TIME, NULL);		// Query the current locale
		stored_locale = strdup(old_locale);

		setlocale(LC_TIME, "");						// Set the locale using the LANG environment
		s_locale = new (nothrow) MCDateTimeLocale;
		MCUnixFetchDateTimeLocale(nl_langinfo, *s_locale);
		setlocale(LC_TIME, stored_locale);			// Restore the locale
		free(stored_locale);
	}

	return s_locale;
}

#elif defined(_ANDROID_MOBILE) || defined(_DARWIN_SERVER)

const MCDateTimeLocale *MCS_getdatetimelocale(void)
{
	extern MCDateTimeLocale *g_basic_locale;
	return g_basic_locale;
}

#endif

////////////////////////////////////////////////////////////////////////////////
