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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "date.h"

#include "foundation-locale.h"

#include <CoreFoundation/CoreFoundation.h>

#include <sys/time.h>

////////////////////////////////////////////////////////////////////////////////

static void datetime_to_time(bool p_local, const OXTDateTime& p_datetime, CFAbsoluteTime& r_time);
static void time_to_datetime(bool p_local, CFAbsoluteTime p_time, OXTDateTime& r_datetime);
static const OXTDateTimeLocale *do_cache_locale(void);

void OXTS_getlocaldatetime(OXTDateTime& r_datetime)
{
	CFAbsoluteTime t_system_time;
	t_system_time = CFAbsoluteTimeGetCurrent();
	
	time_to_datetime(true, t_system_time, r_datetime);
}

// OXT-Beyond: for "the microseconds" (osspec.h). The clock the engine's own
// (OXTS_time, in dskmac.cpp) reads, so that "the microseconds" and "the
// milliseconds" agree
real8 OXTS_microseconds(void)
{
	struct timeval t_time;
	gettimeofday(&t_time, NULL);
	return t_time.tv_sec * 1000000.0 + t_time.tv_usec;
}

bool OXTS_datetimetouniversal(OXTDateTime& x_datetime)
{
	CFAbsoluteTime t_time;
	datetime_to_time(true, x_datetime, t_time);
	time_to_datetime(false, t_time, x_datetime);
	return true;
}

bool OXTS_datetimetolocal(OXTDateTime& x_datetime)
{
	CFAbsoluteTime t_time;
	datetime_to_time(false, x_datetime, t_time);
	time_to_datetime(true, t_time, x_datetime);
	return true;
}

bool OXTS_datetimetoseconds(const OXTDateTime& p_datetime, double& r_seconds)
{
	CFAbsoluteTime t_time;
	datetime_to_time(false, p_datetime, t_time); 
	r_seconds = t_time + kCFAbsoluteTimeIntervalSince1970;
	return true;
}

bool OXTS_secondstodatetime(double p_seconds, OXTDateTime& r_datetime)
{
	CFAbsoluteTime t_time;
	t_time = p_seconds - kCFAbsoluteTimeIntervalSince1970;
	time_to_datetime(false, t_time, r_datetime);	
	return true;
}

// REMOVE ME
const OXTDateTimeLocale *OXTS_getdatetimelocale(void)
{
	return do_cache_locale();
}

OXTLocaleRef OXTS_getsystemlocale()
{
    // Get the system locale
    CFLocaleRef t_cf_locale;
    t_cf_locale = CFLocaleCopyCurrent();
    
    // From this, extract the locale identifier
    CFStringRef t_cf_locale_id;
    t_cf_locale_id = CFLocaleGetIdentifier(t_cf_locale);
    
    // And turn this into a StringRef
    OXTAutoStringRef t_locale_id;
    bool t_success;
    t_success = OXTStringCreateWithCFStringRef(t_cf_locale_id, &t_locale_id);
    
    // (the identifier belongs to the locale)
    CFRelease(t_cf_locale);
    if (!t_success)
        return nil;
    
    // Finally, construct a Locale object using this name
    OXTLocaleRef t_locale;
    if (!OXTLocaleCreateWithName(*t_locale_id, t_locale))
        return nil;
    
    // Done
    return t_locale;
}
	
////////////////////////////////////////////////////////////////////////////////

static const OXTDateTimeLocale *s_locale_info = NULL;
static CFTimeZoneRef s_locale_timezone = NULL;

// SN-2014-12-22: [[ Bug 14278 ]] Parameter added to choose a UTF-8 string.
char *osx_cfstring_to_cstring(CFStringRef p_string, bool p_release = true, bool p_utf8_string = false)
{
	bool t_success;
	t_success = true;
	
	if (p_string == NULL)
		t_success = false;
	
	char *t_cstring;
	t_cstring = NULL;
	if (t_success)
	{
		CFIndex t_string_length;
		t_string_length = CFStringGetLength(p_string);
        
        // SN-2014-12-22: [[ Bug 14278 ]] Parameter added to choose a UTF-8 string.
        CFStringEncoding t_encoding;
        if (p_utf8_string)
            t_encoding = kCFStringEncodingUTF8;
        else
            t_encoding = kCFStringEncodingMacRoman;
		
		CFIndex t_buffer_size;
		t_buffer_size = CFStringGetMaximumSizeForEncoding(t_string_length, t_encoding) + 1;
		t_cstring = (char *)malloc(t_buffer_size);
		
		if (t_cstring != NULL)
		{
			// MW-2012-03-15: [[ Bug 9935 ]] Use CFStringGetBytes() so that '?' is substituted for any non-
			//   mappable chars.
			CFIndex t_used;
			CFStringGetBytes(p_string, CFRangeMake(0, CFStringGetLength(p_string)), t_encoding, '?', False, (UInt8*)t_cstring, t_buffer_size, &t_used);
			t_cstring[t_used] = '\0';
		}
		else
			t_success = false;
		
		if (t_success)
			t_cstring = (char *)realloc(t_cstring, strlen(t_cstring) + 1);
	}
	
	if (!t_success)
	{
		if (t_cstring != NULL)
			free(t_cstring);
		t_cstring = NULL;
	}
	
	if (p_string != NULL && p_release)
		CFRelease(p_string);
	
	return t_cstring;
}

static bool osx_cf_format_time(CFLocaleRef p_locale, CFStringRef p_format, CFAbsoluteTime p_time, OXTStringRef &r_string)
{
	bool t_success;
	t_success = true;
	
	CFDateFormatterRef t_formatter;
	t_formatter = NULL;
	if (t_success)
	{
		t_formatter = CFDateFormatterCreate(NULL, p_locale, kCFDateFormatterNoStyle, kCFDateFormatterNoStyle);
		if (t_formatter == NULL)
			t_success = false;
	}
	
	CFTimeZoneRef t_gmt_timezone;
	t_gmt_timezone = NULL;
	if (t_success)
	{
		t_gmt_timezone = CFTimeZoneCreateWithTimeIntervalFromGMT(NULL, 0);
		if (t_gmt_timezone == NULL)
			t_success = false;
	}
	
	if (t_success)
		CFDateFormatterSetProperty(t_formatter, kCFDateFormatterTimeZone, t_gmt_timezone);
	
	OXTStringRef t_formatted_time;
	if (t_success)
	{
		CFDateFormatterSetFormat(t_formatter, p_format);
		CFStringRef cfstr = CFDateFormatterCreateStringWithAbsoluteTime(NULL, t_formatter, p_time);
		t_success = cfstr != NULL && OXTStringCreateWithCFStringRef(cfstr, t_formatted_time);
		if (cfstr != NULL)
			CFRelease(cfstr);
	}
	
	if (t_gmt_timezone != NULL)
		CFRelease(t_gmt_timezone);
	
	if (t_formatter != NULL)
		CFRelease(t_formatter);
	
	return t_success && OXTStringCopyAndRelease(t_formatted_time, r_string);
}

// How the user's Mac writes a date or a time, by a letter for each part. NULL if that is in
// another calendar than ours
static CFStringRef osx_cf_copy_pattern(CFLocaleRef p_locale, CFDateFormatterStyle p_date_style, CFDateFormatterStyle p_time_style)
{
	CFDateFormatterRef t_formatter = CFDateFormatterCreate(NULL, p_locale, p_date_style, p_time_style);
	if (t_formatter == NULL)
		return NULL;

	// (the name is not the constant itself on macOS 15, but one that is equal to it. Every
	// date and time was in the English forms there, whatever the user's language)
	CFStringRef t_pattern = NULL;
	CFTypeRef t_calendar = CFDateFormatterCopyProperty(t_formatter, kCFDateFormatterCalendarName);
	if (t_calendar != NULL && CFEqual(t_calendar, kCFGregorianCalendar))
		t_pattern = CFStringCreateCopy(NULL, CFDateFormatterGetFormat(t_formatter));

	if (t_calendar != NULL)
		CFRelease(t_calendar);
	CFRelease(t_formatter);
	return t_pattern;
}

// The engine's form that says the same (dateformat.cpp)
static bool osx_cf_fetch_format(CFLocaleRef p_locale, CFDateFormatterStyle p_date_style, CFDateFormatterStyle p_time_style, OXTStringRef &r_string)
{
	CFStringRef t_pattern = osx_cf_copy_pattern(p_locale, p_date_style, p_time_style);
	if (t_pattern == NULL)
		return false;

	OXTAutoStringRef t_text;
	bool t_success = OXTStringCreateWithCFStringRef(t_pattern, &t_text);
	CFRelease(t_pattern);

	const char *t_exact = "";
	if (p_date_style == kCFDateFormatterShortStyle)
		t_exact = "^";
	else if (p_time_style != kCFDateFormatterNoStyle)
		t_exact = "!";
	return t_success && OXTDateTimeFormatFromPattern(OXTDateTimePattern::kUnicode, *t_text, t_exact, r_string);
}

static CFAbsoluteTime osx_cf_datetime_to_time(int p_year, int p_month, int p_day, int p_hour, int p_minute, int p_second)
{
	CFGregorianDate t_date;
	t_date . year = p_year;
	t_date . month = p_month;
	t_date . day = p_day;
	t_date . hour = p_hour;
	t_date . minute = p_minute;
	t_date . second = p_second;
	
	CFAbsoluteTime t_time;
	t_time = CFGregorianDateGetAbsoluteTime(t_date, NULL);
	
	return t_time;
}

// The names and the forms of a language. Without all of them it is not used: a date has to be
// read as it was written
static bool osx_cf_fetch_locale(CFLocaleRef p_locale, OXTDateTimeLocale& r_locale)
{
	if (!osx_cf_fetch_format(p_locale, kCFDateFormatterNoStyle, kCFDateFormatterShortStyle, &r_locale . time_formats[0]) ||
		!osx_cf_fetch_format(p_locale, kCFDateFormatterNoStyle, kCFDateFormatterMediumStyle, &r_locale . time_formats[1]) ||
		!osx_cf_fetch_format(p_locale, kCFDateFormatterShortStyle, kCFDateFormatterNoStyle, &r_locale . date_formats[0]) ||
		!osx_cf_fetch_format(p_locale, kCFDateFormatterFullStyle, kCFDateFormatterNoStyle, &r_locale . date_formats[2]))
		return false;

	for (int t_month = 1; t_month <= 12; ++t_month)
	{
		CFAbsoluteTime t_time;
		t_time = osx_cf_datetime_to_time(2001, t_month, 1, 12, 0, 0);
		if (!osx_cf_format_time(p_locale, CFSTR("MMMM"), t_time, &r_locale . month_names[t_month - 1]) ||
			!osx_cf_format_time(p_locale, CFSTR("MMM"), t_time, &r_locale . abbrev_month_names[t_month - 1]))
			return false;
	}

	// The names of the days are those in the long date. Finnish has others there than beside
	// a time ("cccc", and not "EEEE")
	bool t_alone = false;
	CFStringRef t_long_date = osx_cf_copy_pattern(p_locale, kCFDateFormatterFullStyle, kCFDateFormatterNoStyle);
	if (t_long_date != NULL)
	{
		t_alone = CFStringFind(t_long_date, CFSTR("cccc"), 0) . location != kCFNotFound;
		CFRelease(t_long_date);
	}

	// (8 April 2007 was a Sunday)
	for (int t_day = 1; t_day <= 7; ++t_day)
	{
		CFAbsoluteTime t_time;
		t_time = osx_cf_datetime_to_time(2007, 4, 7 + t_day, 12, 0, 0);
		if (!osx_cf_format_time(p_locale, t_alone ? CFSTR("cccc") : CFSTR("EEEE"), t_time, &r_locale . weekday_names[t_day - 1]) ||
			!osx_cf_format_time(p_locale, t_alone ? CFSTR("ccc") : CFSTR("EEE"), t_time, &r_locale . abbrev_weekday_names[t_day - 1]))
			return false;
	}

	// The abbreviated date is the long one with the abbreviated names
	OXTAutoStringRef t_abbreviated;
	if (!OXTStringMutableCopy(*r_locale . date_formats[2], &t_abbreviated) ||
		!OXTStringFindAndReplace(*t_abbreviated, OXTSTR("%A"), OXTSTR("%a"), kOXTStringOptionCompareExact) ||
		!OXTStringFindAndReplace(*t_abbreviated, OXTSTR("%B"), OXTSTR("%b"), kOXTStringOptionCompareExact) ||
		!OXTStringCopy(*t_abbreviated, &r_locale . date_formats[1]))
		return false;

	// Without the twelveHourTime a language that has AM and PM is written as Linux does it
	bool t_has_words = OXTStringContains(*r_locale . time_formats[0], OXTSTR("%p"), kOXTStringOptionCompareExact);
	r_locale . time24_formats[0] = t_has_words ? OXTSTR("!%H:%M") : *r_locale . time_formats[0];
	r_locale . time24_formats[1] = t_has_words ? OXTSTR("!%H:%M:%S") : *r_locale . time_formats[1];

	return osx_cf_format_time(p_locale, CFSTR("a"), osx_cf_datetime_to_time(2001, 1, 1, 6, 0, 0), &r_locale . time_morning_suffix) &&
		osx_cf_format_time(p_locale, CFSTR("a"), osx_cf_datetime_to_time(2001, 1, 1, 18, 0, 0), &r_locale . time_evening_suffix);
}

// The user's language and region where macOS says another language for this app: since macOS
// 10.14 CFLocaleCopyCurrent has the language of the app's own texts, so that a Mac in Polish,
// which they are not in, says "English in Poland". NULL if it says the user's own
static CFLocaleRef osx_cf_copy_locale_in_users_language(CFLocaleRef p_current)
{
	CFArrayRef t_languages = CFLocaleCopyPreferredLanguages();
	CFDictionaryRef t_parts = NULL;
	if (t_languages != NULL && CFArrayGetCount(t_languages) > 0)
		t_parts = CFLocaleCreateComponentsFromLocaleIdentifier(NULL, (CFStringRef)CFArrayGetValueAtIndex(t_languages, 0));
	if (t_languages != NULL)
		CFRelease(t_languages);
	if (t_parts == NULL)
		return NULL;

	CFLocaleRef t_locale = NULL;
	CFTypeRef t_language = CFDictionaryGetValue(t_parts, kCFLocaleLanguageCode);
	CFTypeRef t_current_language = CFLocaleGetValue(p_current, kCFLocaleLanguageCode);
	if (t_language != NULL && t_current_language != NULL && !CFEqual(t_language, t_current_language))
	{
		CFMutableDictionaryRef t_new_parts = CFDictionaryCreateMutableCopy(NULL, 0, t_parts);
		CFTypeRef t_region = CFLocaleGetValue(p_current, kCFLocaleCountryCode);
		if (t_new_parts != NULL && t_region != NULL)
			CFDictionarySetValue(t_new_parts, kCFLocaleCountryCode, t_region);
		CFStringRef t_identifier = t_new_parts == NULL ? NULL : CFLocaleCreateLocaleIdentifierFromComponents(NULL, t_new_parts);
		if (t_identifier != NULL)
		{
			t_locale = CFLocaleCreate(NULL, t_identifier);
			CFRelease(t_identifier);
		}
		if (t_new_parts != NULL)
			CFRelease(t_new_parts);
	}
	CFRelease(t_parts);
	return t_locale;
}

static const OXTDateTimeLocale *do_cache_locale(void)
{
	if (s_locale_info != nil)
		return s_locale_info;

	s_locale_timezone = CFTimeZoneCopySystem();

	// The user's language, or else what macOS has for this app, or else English
	CFLocaleRef t_current = CFLocaleCopyCurrent();
	CFLocaleRef t_users = t_current == NULL ? NULL : osx_cf_copy_locale_in_users_language(t_current);
	CFLocaleRef t_choices[] = { t_users, t_current };
	for (CFLocaleRef t_cf_locale : t_choices)
	{
		if (t_cf_locale == NULL || s_locale_info != nil)
			continue;
		OXTDateTimeLocale *t_locale = new (nothrow) OXTDateTimeLocale;
		if (t_locale != nil && osx_cf_fetch_locale(t_cf_locale, *t_locale))
			s_locale_info = t_locale;
		else
			delete t_locale;
	}

	// MM-2011-09-14: [[ BZ 9721 ]] Make sure a value is returned
	if (s_locale_info == nil)
		s_locale_info = OXTDateTimeGetEnglishLocale();

	if (t_users != NULL)
		CFRelease(t_users);
	if (t_current != NULL)
		CFRelease(t_current);

	return s_locale_info;
}

static void time_to_datetime(bool p_local, CFAbsoluteTime p_time, OXTDateTime& r_datetime)
{
	do_cache_locale();
	
	CFGregorianDate t_sys_datetime;
	t_sys_datetime = CFAbsoluteTimeGetGregorianDate(p_time, p_local ? s_locale_timezone : NULL);
	
	r_datetime . year = t_sys_datetime . year;
	r_datetime . month = t_sys_datetime . month;
	r_datetime . day = t_sys_datetime . day;
	r_datetime . hour = t_sys_datetime . hour;
	r_datetime . minute = t_sys_datetime . minute;
	r_datetime . second = (int)t_sys_datetime . second;
	
	if (p_local)
		r_datetime . bias = ((int)CFTimeZoneGetSecondsFromGMT(s_locale_timezone, p_time)) / 60;
	else
		r_datetime . bias = 0;
}

static void datetime_to_time(bool p_local, const OXTDateTime& p_datetime, CFAbsoluteTime& r_time)
{
	do_cache_locale();
	
	CFGregorianDate t_sys_datetime;
	t_sys_datetime . year = p_datetime . year;
	t_sys_datetime . month = p_datetime . month;
	t_sys_datetime . day = p_datetime . day;
	t_sys_datetime . hour = p_datetime . hour;
	t_sys_datetime . minute = p_datetime . minute;
	t_sys_datetime . second = p_datetime . second;
	
	r_time = CFGregorianDateGetAbsoluteTime(t_sys_datetime, p_local ? s_locale_timezone : NULL);
}

////////////////////////////////////////////////////////////////////////////////
