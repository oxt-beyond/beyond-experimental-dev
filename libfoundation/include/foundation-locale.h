/* Copyright (C) 2015 LiveCode Ltd.
 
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

#ifndef __OXT_FOUNDATION_LOCALE__
#define __OXT_FOUNDATION_LOCALE__

#include "foundation.h"


////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Locale text layouts
enum OXTLocaleTextLayout
{
    kOXTLocaleTextLayoutLTR = 0,     // Left to right
    kOXTLocaleTextLayoutRTL = 1,     // Right to left
    kOXTLocaleTextLayoutTTB = 2,     // Top to bottom
    kOXTLocaleTextLayoutBTT = 3,     // Bottom to top
};

////////////////////////////////////////////////////////////////////////////////

// Opaque pointer type to a locale
typedef struct __OXTLocale* OXTLocaleRef;

// Gets a reference to the named locale or returns false
bool    OXTLocaleCreateWithName(OXTStringRef p_locale_name, OXTLocaleRef &r_locale);

// Gets a reference to a locale using a Win32 LCID
bool    OXTLocaleCreateWithLCID(uint32_t LCID, OXTLocaleRef &r_locale);

// Releases a reference to a locale
void    OXTLocaleRelease(OXTLocaleRef p_locale);

////////////////////////////////////////////////////////////////////////////////

// Well-known locales. Do not change these directly!
extern OXTLocaleRef kOXTLocaleBasic;        // Compatible with older LiveCode versions

////////////////////////////////////////////////////////////////////////////////

// Changes the current locale to the given locale object and updates the rest of
// the engine global variables that depend on the locale (e.g number and date
// formatters).
//
// This releases the locale object held in OXTLcurrent and takes ownership of the
// given locale object.
bool OXTLocaleSetCurrentLocale(OXTLocaleRef);

////////////////////////////////////////////////////////////////////////////////

// For the non-localised variants, the technical, non-display name is returned.
// The stringref belongs to the locale and should not be released.
// For example, the British English locale would return "en" for the language
// and "GB" for the country, corresponding to locale ID "en_GB".
//
// The localised variants return a name suitable for display to the user and
// are in the specified language. The stringref belongs to the caller and needs
// to be released after use. For example, the locale ID "fr_FR" formatted for
// display in "en_GB" would return language "French" and country "France".

// Returns the identifying name of the given locale
OXTStringRef OXTLocaleGetName(OXTLocaleRef p_locale);

// Returns the language code of the locale
OXTStringRef OXTLocaleGetLanguage(OXTLocaleRef);

// Returns the country code of the locale
OXTStringRef OXTLocaleGetCountry(OXTLocaleRef);

// Returns the writing script used by the locale
OXTStringRef OXTLocaleGetScript(OXTLocaleRef);

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Number formatting styles
enum OXTNumberFormatStyle
{
    kOXTNumberFormatStyleDefault,
    
    kOXTNumberFormatStyleDecimalPattern,
    kOXTNumberFormatStyleDecimal,
    kOXTNumberFormatStyleCurrency,
    kOXTNumberFormatStylePercent,
    kOXTNumberFormatStyleScientific,
    kOXTNumberFormatStyleSpellout,
    kOXTNumberFormatStyleOrdinal,
    kOXTNumberFormatStyleDuration,
    kOXTNumberFormatStyleNumberingSystem,
    kOXTNumberFormatStylePatternRulebased,
    kOXTNumberFormatStylePatternISO,
    kOXTNumberFormatStyleCurrencyISO,
    kOXTNumberFormatStyleCurrencyPlural
};

////////////////////////////////////////////////////////////////////////////////

// TODO: explain the pattern syntax for number formatting

// Converts from an integer or floating-point value to text
bool    OXTLocaleFormatInteger(OXTLocaleRef, OXTNumberFormatStyle, int64_t, OXTStringRef&);
bool    OXTLocaleFormatReal(OXTLocaleRef, OXTNumberFormatStyle, real64_t, OXTStringRef&);
bool    OXTLocaleFormatIntegerWithPattern(OXTLocaleRef, OXTStringRef, int64_t, OXTStringRef&);
bool    OXTLocaleFormatRealWithPattern(OXTLocaleRef, OXTStringRef, real64_t, OXTStringRef&);

// Converts from text to an integer or floating-point value
bool    OXTLocaleParseInteger(OXTLocaleRef, OXTNumberFormatStyle, OXTStringRef, int64_t&);
bool    OXTLocaleParseReal(OXTLocaleRef, OXTNumberFormatStyle, OXTStringRef, real64_t&);
bool    OXTLocalePatternParseInteger(OXTLocaleRef, OXTStringRef, OXTStringRef, int64_t&);
bool    OXTLocalePatternParseReal(OXTLocaleRef, OXTStringRef, OXTStringRef, real64_t&);


////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Chooses between a locale's default calendar and the Gregorian calendar
enum OXTCalendarType
{
    kOXTCalendarTypeDefault,
    kOXTCalendarTypeGregorian
};

// Symbolic names for days of the week. LiveCode months are 1-based
enum OXTDay
{
    kOXTDaySunday = 1,
    kOXTDayMonday,
    kOXTDayTuesday,
    kOXTDayWednesday,
    kOXTDayThursday,
    kOXTDayFriday,
    kOXTDaySaturday
};

// Symbolic names for months of the year. LiveCode months are 1-based
enum OXTMonth
{
    kOXTMonthJanuary = 1,
    kOXTMonthFebruary,
    kOXTMonthMarch,
    kOXTMonthApril,
    kOXTMonthMay,
    kOXTMonthJune,
    kOXTMonthJuly,
    kOXTMonthAugust,
    kOXTMonthSeptember,
    kOXTMonthOctober,
    kOXTMonthNovember,
    kOXTMonthDecember,
    kOXTMonthUndecimber, // Thirteenth month; required for lunar calendars
};

// Time zone display name lengths
enum OXTTimeZoneDisplayType
{
    kOXTTimeZoneDisplayTypeShort = 1,
    kOXTTimeZoneDisplayTypeLong,
    kOXTTimeZoneDisplayTypeShortGeneric,
    kOXTTimeZoneDisplayTimeLongGeneric,
    kOXTTimeZoneDisplayTypeShortGMT,
    kOXTTimeZoneDisplayTypeLongGMT,
    kOXTTimeZoneDisplayTypeShortCommonlyUsed,
    kOXTTimeZoneDisplayTypeGenericLocation
};

////////////////////////////////////////////////////////////////////////////////

// Time representation. Count of milliseconds since 1970-01-01 00:00:00 UTC
typedef double OXTAbsoluteTime;

// Wall-clock time. Note that some fields are redundant
struct OXTShinyNewDate
{
    // For Gregorian calendars, the era value is always 0 and BC dates are
    // indicated with negative year values. For non-Gregorian calendars, the
    // era value indicates the era to which the year value is relative.
    //
    // The day_of_week_in_month field can be negative, this indicates "last"
    // e.g -1 is last <day> of <month> and -2 is 2nd last <day> of <month>
    
    // When considering redundant fields, libfoundation uses the following
    // preference order (use of combinations outside of this are undefined):
    //  {month, day}
    //  {month, day_of_week, day_of_week_in_month}
    //  {month, week_of_month, day_of_week}
    //  {week_of_year, day_of_week}
    //  {day_of_year}
    //
    // All of these fields are 1-based so to remove a combination from
    // contention, simply set one of the fields in that combination to 0.
    
    // Preferred fields
    int32_t     m_year;         // Year of era
    int8_t      m_era;          // Equivalent of AD/BC for non-Gregorian calendars
    uint8_t     m_month;        // Month of year
    uint8_t     m_day;          // Day of month
    uint8_t     m_hour;         // Hour of day
    uint8_t     m_minute;       // Minute of hour
    uint8_t     m_second;       // Second of minute
    uint16_t    m_milliseconds; // Milliseconds of second
    
    // Redundant fields
    uint16_t    m_day_of_year;     // Number of days into the year
    uint8_t     m_week_of_year;    // Number of weeks into the year
    uint8_t     m_day_of_week;     // Number of days into the week
    uint8_t     m_week_of_month;   // Number of weeks into the month
    int8_t      m_day_of_week_in_month;    // The "2nd" part in "2nd Monday in April"
};

////////////////////////////////////////////////////////////////////////////////

// NOTE ON TIME ZONES
//
//  A time zone is identified using its TzData name, e.g.
//      America/Los_Angeles
//      Europe/London
//

// Opaque type representing a time zone
typedef struct __OXTTimeZone* OXTTimeZoneRef;

// Creates a time zone with the given identifier
bool    OXTTimeZoneCreate(OXTStringRef p_name, OXTTimeZoneRef &r_tz);

// Destroys an existing time zone object
void    OXTTimeZoneRelease(OXTTimeZoneRef);

////////////////////////////////////////////////////////////////////////////////

extern OXTTimeZoneRef    kOXTTimeZoneSystem;  // The system time zone
extern OXTTimeZoneRef    kOXTTimeZoneUTC;     // The UTC time zone

////////////////////////////////////////////////////////////////////////////////

// Returns whether the given time zone implements daylight savings time
bool    OXTTimeZoneHasDaylightSavings(OXTTimeZoneRef);

// Returns whether the time zone was under DST at the given time
bool    OXTTimeZoneIsDateDST(OXTTimeZoneRef, OXTAbsoluteTime);

// Returns the offset between the time zone outwith DST (in milliseconds)
int32_t  OXTTimeZoneGetRawOffset(OXTTimeZoneRef);

// Returns the offset from GMT at the given time (in milliseconds)
int32_t  OXTTimeZoneGetOffsetAtTime(OXTTimeZoneRef, const OXTShinyNewDate&);

// Returns the name identifying the time zone (e.g. "Europe/London")
OXTStringRef OXTTimeZoneGetName(OXTTimeZoneRef);

// Returns the name used to describe the time zone in the given locale
bool    OXTTimeZoneCopyNameLocalised(OXTTimeZoneRef, OXTLocaleRef, OXTTimeZoneDisplayType, bool p_in_dst, OXTStringRef &r_name);

////////////////////////////////////////////////////////////////////////////////

// What is the first day of the week according to the given locale?
OXTDay OXTLocaleGetFirstDayOfWeel(OXTLocaleRef);

// Is the calendar Gregorian or something else?
bool OXTLocaleCalendarIsGregorian(OXTLocaleRef);

////////////////////////////////////////////////////////////////////////////////

// These functions take both a time zone and locale as a time zone does not
// necessarily contain enough information for conversion (e.g. for locales that
// use non-Gregorian calendars)

// Converts from an absolute time to a local time
bool    OXTDateCreateWithAbsoluteTime(OXTLocaleRef, OXTTimeZoneRef, OXTAbsoluteTime, OXTShinyNewDate&);

// Converts from a local time to an absolute time
bool    OXTDateConvertToAbsolute(OXTLocaleRef, OXTTimeZoneRef, const OXTShinyNewDate&, OXTAbsoluteTime&);


////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Date format styles
enum OXTDateStyle
{
    kOXTDateStyleDefault   = 0x00,
    kOXTDateStyleFull      = 0x01,
    kOXTDateStyleLong      = 0x02,
    kOXTDateStyleMedium    = 0x03,
    kOXTDateStyleShort     = 0x04,
    kOXTDateStyleNone      = 0x05,
    
    // When set with one of the above options, the date is relative to the
    // current time (e.g. "yesterday", "today" and "tomorrow"). If a relative
    // date is not appropriate, the other date style will be used.
    kOXTDateStyleRelative  = 0x80
};

////////////////////////////////////////////////////////////////////////////////

// Formats a date using a locale date/time style
bool    OXTLocaleFormatDate(OXTLocaleRef, OXTDateStyle p_date, OXTDateStyle p_time, OXTTimeZoneRef, const OXTShinyNewDate&, OXTStringRef&);

// Formats a date using a specified pattern
bool    OXTLocaleFormatDateWithPattern(OXTLocaleRef, OXTTimeZoneRef, OXTStringRef, const OXTShinyNewDate&, OXTStringRef&);

// Parses a date using a locale date/time style
bool    OXTLocaleParseDate(OXTLocaleRef, OXTDateStyle p_date, OXTDateStyle p_time, OXTStringRef, OXTShinyNewDate&);

// Parses a date using a specified pattern
bool    OXTLocaleParseDateWithPattern(OXTLocaleRef, OXTStringRef, OXTStringRef, OXTShinyNewDate&);

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


// Break iterator types
enum OXTBreakIteratorType
{
    kOXTBreakIteratorTypeCharacter,  // Grapheme boundaries
    kOXTBreakIteratorTypeWord,       // Word boundaries
    kOXTBreakIteratorTypeLine,       // Line boundaries
    kOXTBreakIteratorTypeSentence,   // Sentence boundaries
    kOXTBreakIteratorTypeTitle       // Title casing boundaries
};

////////////////////////////////////////////////////////////////////////////////

// Opaque handle to a break iterator
typedef struct __OXTBreakIterator* OXTBreakIteratorRef;

// Creates a break iterator for the specified locale and type
bool    OXTLocaleBreakIteratorCreate(OXTLocaleRef, OXTBreakIteratorType, OXTBreakIteratorRef&);

// Destroys an existing break iterator
void    OXTLocaleBreakIteratorRelease(OXTBreakIteratorRef);

////////////////////////////////////////////////////////////////////////////////

// Value returned to indicate that there is no more breakable text
#define kOXTLocaleBreakIteratorDone  ((uindex_t)-1)

// Sets the text associated with a break iterator
bool    OXTLocaleBreakIteratorSetText(OXTBreakIteratorRef, OXTStringRef);

// Returns the index of the next break point or zero if not possible
uindex_t OXTLocaleBreakIteratorAdvance(OXTBreakIteratorRef);

// Advances by n boundaries
uindex_t OXTLocaleBreakIteratorNext(OXTBreakIteratorRef, uindex_t p_count);

// Returns whether the given index into the iterator's text is a boundary
bool    OXTLocaleBreakIteratorIsBoundary(OXTBreakIteratorRef, uindex_t);

// Finds the first boundary before the given code unit index
uindex_t OXTLocaleBreakIteratorBefore(OXTBreakIteratorRef, uindex_t);

// Finds the first boundary after the given code unit index
uindex_t OXTLocaleBreakIteratorAfter(OXTBreakIteratorRef, uindex_t);

// Custom advance method for word break iterator.
bool OXTLocaleWordBreakIteratorAdvance(OXTStringRef self, OXTBreakIteratorRef p_iter, OXTRange& x_range);

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////


#endif  /* ifndef __OXT_FOUNDATION_LOCALE__ */
