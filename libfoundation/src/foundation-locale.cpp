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

#include "foundation-locale.h"
#include "foundation-unicode-private.h"

#include "unicode/brkiter.h"
#include "unicode/calendar.h"
#include "unicode/datefmt.h"
#include "unicode/gregocal.h"
#include "unicode/locid.h"
#include "unicode/numfmt.h"
#include "unicode/rbnf.h"
#include "unicode/timezone.h"
#include "unicode/uclean.h"

#include "foundation.h"
#include "foundation-auto.h"


////////////////////////////////////////////////////////////////////////////////

struct __OXTTimeZone
{
    // The associated ICU timezone object
    icu::TimeZone& m_icu_timezone;
    
    // Cached unique time zone name
    OXTStringRef m_name;
    
public:
    
    __OXTTimeZone(icu::TimeZone& p_icu_timezone)
    : m_icu_timezone(p_icu_timezone)
    {
        m_name = OXTValueRetain(kOXTEmptyString);
    }
    
    ~__OXTTimeZone()
    {
        delete &m_icu_timezone;
        OXTValueRelease(m_name);
    }
};


struct __OXTBreakIterator
{
    // The ICU break iterator object
    icu::BreakIterator& m_icu_iter;
    
    // String currently being used by the break iterator
    icu::UnicodeString* m_icu_string;
    
public:
    
    __OXTBreakIterator(icu::BreakIterator& p_icu_iter)
    : m_icu_iter(p_icu_iter), m_icu_string(nil)
    {
        ;
    }
    
    ~__OXTBreakIterator()
    {
        // No longer deletes the ICU:BreakIterator, but needs to cleanup the
        // ICU:UnicodeString stored
//        delete &m_icu_iter;
        delete m_icu_string;
    }
};


struct __OXTLocale
{
    // Reference count
    uindex_t m_refcount;
    
    // The associated ICU locale object
    icu::Locale& m_icu_locale;
    
    // Cached values of the locale's properties
    OXTStringRef m_name;
    OXTStringRef m_language;
    OXTStringRef m_country;
    OXTStringRef m_script;
    
    // Cached number formatter objects
    icu::NumberFormat *m_nf_default;
    icu::NumberFormat *m_nf_decimal;
    icu::NumberFormat *m_nf_currency;
    icu::NumberFormat *m_nf_percent;
    icu::NumberFormat *m_nf_scientific;
    icu::NumberFormat *m_nf_spellout;
    icu::NumberFormat *m_nf_ordinal;
    icu::NumberFormat *m_nf_duration;
    icu::NumberFormat *m_nf_numbering_system;
    icu::NumberFormat *m_nf_currency_iso;
    icu::NumberFormat *m_nf_currency_plural;
    
    // Time zone and calendar objects
    // TODO: ability to cache multiple if it turns out these change frequently
    __OXTTimeZone        *m_tz;
    icu::Calendar       *m_cal;
    
    // TODO: maybe a smarter way of caching pattern-based formatters to allow
    // the use of more than one of each simultaneously?
    icu::NumberFormat   *m_nf_pattern;
    icu::DateFormat     *m_df_pattern;
    
    // Date formatter object (gets updated to use the specified date/time
    // formats whenever a format call is made)
    icu::DateFormat     *m_df;
    
    // Cached break iterators
    icu::BreakIterator  *m_character;
    icu::BreakIterator  *m_word;
    icu::BreakIterator  *m_line;
    icu::BreakIterator  *m_sentence;
    icu::BreakIterator  *m_title;

    
public:
    
    __OXTLocale(icu::Locale& p_icu_locale)
    : m_refcount(1), m_icu_locale(p_icu_locale), m_nf_default(nil),
        m_nf_decimal(nil), m_nf_currency(nil), m_nf_percent(nil),
        m_nf_scientific(nil), m_nf_spellout(nil), m_nf_ordinal(nil),
        m_nf_duration(nil), m_nf_numbering_system(nil), m_nf_currency_iso(nil),
        m_nf_currency_plural(nil), m_tz(nil), m_cal(nil), m_nf_pattern(nil),
        m_df_pattern(nil), m_df(nil), m_character(nil), m_word(nil), m_line(nil),
        m_sentence(nil), m_title(nil)
    {
        m_name = OXTValueRetain(kOXTEmptyString);
        m_language = OXTValueRetain(kOXTEmptyString);
        m_country = OXTValueRetain(kOXTEmptyString);
        m_script = OXTValueRetain(kOXTEmptyString);
    }
    
    ~__OXTLocale()
    {
        delete &m_icu_locale;
        OXTValueRelease(m_name);
        OXTValueRelease(m_language);
        OXTValueRelease(m_country);
        OXTValueRelease(m_script);
        
        /*delete m_nf_default;
        delete m_nf_decimal;
        delete m_nf_currency;
        delete m_nf_percent;
        delete m_nf_scientific;
        delete m_nf_spellout;
        delete m_nf_ordinal;
        delete m_nf_duration;
        delete m_nf_numbering_system;
        delete m_nf_currency_iso;
        delete m_nf_currency_plural;
        delete m_tz;
        delete m_cal;
        delete m_nf_pattern;
        delete m_df_pattern;
        delete m_df;*/
        delete m_character;
        delete m_word;
        delete m_sentence;
        delete m_line;
        delete m_title;
    }
};

////////////////////////////////////////////////////////////////////////////////

OXTLocaleRef kOXTLocaleBasic;
OXTLocaleRef OXTLdefault;
OXTLocaleRef OXTLcurrent;

OXTTimeZoneRef kOXTTimeZoneSystem;
OXTTimeZoneRef kOXTTimeZoneUTC;

////////////////////////////////////////////////////////////////////////////////

bool __OXTLocaleInitialize()
{
    bool t_success;
    t_success = true;
    
    // Create the well-known locales
    // The default locale to be used needs to be determined using setlocale
    if (t_success)
        t_success = OXTLocaleCreateWithName(OXTSTR("en_US"), kOXTLocaleBasic);
    
    // Create the well-known time zones
    //if (t_success)
    //    t_success = OXTTimeZoneCreate(kOXTEmptyString, kOXTTimeZoneSystem);
    //if (t_success)
    //    t_success = OXTTimeZoneCreate(OXTSTR("UTC"), kOXTTimeZoneUTC);
    
    return t_success;
}

void __OXTLocaleFinalize()
{
    // Destroy the well-known time zones
    OXTValueRelease(kOXTTimeZoneUTC);
    OXTValueRelease(kOXTTimeZoneSystem);

    // Destroy the well-known locales
    OXTLocaleRelease(kOXTLocaleBasic);
}

////////////////////////////////////////////////////////////////////////////////

const icu::Locale& OXTLocaleGetICULocale(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    return p_locale->m_icu_locale;
}

bool OXTStringConvertToICUString(OXTStringRef p_string, icu::UnicodeString &r_string)
{
    // (A native string is held as Unicode from here on, but for the empty one that
    // everybody has. __OXTStringNormalizedCopy() says why that stays so.)
    // (There are none if there is no memory for them, and then no text may come of it)
    const unichar_t *t_chars = OXTStringGetCharPtr(p_string);
    if (t_chars == nil)
        return false;
    r_string.setTo(reinterpret_cast<const char16_t *>(t_chars), OXTStringGetLength(p_string));
    return !r_string.isBogus() || OXTErrorThrowOutOfMemory();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTLocaleCreateWithName(OXTStringRef p_name, OXTLocaleRef &r_locale)
{
    // This is a really nasty hack used to work around the fact that nativising
    // a string requires a locale in the first place...
    const char *t_name;
    if (OXTStringIsEqualToCString(p_name, "en_US", kOXTStringOptionCompareExact))
        t_name = "en_US";
    else
        t_name = (const char *)OXTStringGetNativeCharPtr(p_name);
    
    // Create a new ICU locale
    // (ICU has an operator new of its own, which gives nil if there is no memory)
    OXTAutoPointer<icu::Locale> t_icu_locale = new icu::Locale(t_name, NULL, NULL, NULL);
    if (!t_icu_locale)
        return OXTErrorThrowOutOfMemory();
    
    // Convert it into an engine locale
    __OXTLocale *t_locale;
    t_locale = new (nothrow) __OXTLocale(**t_icu_locale);
    if (t_locale == nil)
        return OXTErrorThrowOutOfMemory();
    
    // (that has it now)
    t_icu_locale.Release();
    
    // All done
    r_locale = t_locale;
    return true;
}

bool OXTLocaleCreateWithLCID(uint32_t LCID, OXTLocaleRef &r_locale)
{
    // Convert the LCID to an ICU locale ID. First get the size of the ICU ID
    UErrorCode t_error = U_ZERO_ERROR;
    uindex_t t_length = uloc_getLocaleForLCID(LCID, NULL, 0, &t_error);
    if (U_FAILURE(t_error) && t_error != U_BUFFER_OVERFLOW_ERROR)
        return false;
    
    // Then allocate some memory for the ID
    t_error = U_ZERO_ERROR;
    OXTAutoArray<char> t_buffer;
    if (!t_buffer.New(t_length + 1))
        return false;
    
    // Get the locale ID and create a locale with it
    uloc_getLocaleForLCID(LCID, t_buffer.Ptr(), t_buffer.Size(), &t_error);
    if (U_FAILURE(t_error))
        return false;
    
    OXTAutoStringRef t_name;
    if (!OXTStringCreateWithNativeChars((const char_t*)t_buffer.Ptr(), t_buffer.Size(), &t_name))
        return false;
    
    return OXTLocaleCreateWithName(*t_name, r_locale);
}

void OXTLocaleRelease(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    if (--p_locale->m_refcount == 0)
        delete p_locale;
}

////////////////////////////////////////////////////////////////////////////////

OXTStringRef OXTLocaleGetName(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    
    // Get the data if it has not been cached
    if (OXTStringIsEmpty(p_locale->m_name))
    {
        OXTAutoStringRef t_name;
        OXTMust(OXTStringCreateWithCString(p_locale->m_icu_locale.getName(), &t_name));
        OXTValueAssign(p_locale->m_name, *t_name);
    }
    
    return p_locale->m_name;
}

OXTStringRef OXTLocaleGetLanguage(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    
    // Get the data if it has not been cached
    if (OXTStringIsEmpty(p_locale->m_language))
    {
        OXTAutoStringRef t_language;
        OXTMust(OXTStringCreateWithCString(p_locale->m_icu_locale.getLanguage(), &t_language));
        OXTValueAssign(p_locale->m_language, *t_language);
    }
    
    return p_locale->m_language;
}

OXTStringRef OXTLocaleGetCountry(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    
    // Get the data if it has not been cached
    if (OXTStringIsEmpty(p_locale->m_country))
    {
        OXTAutoStringRef t_country;
        OXTMust(OXTStringCreateWithCString(p_locale->m_icu_locale.getCountry(), &t_country));
        OXTValueAssign(p_locale->m_country, *t_country);
    }
    
    return p_locale->m_country;
}

OXTStringRef OXTLocaleGetScript(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    
    // Get the data if it has not been cached
    if (OXTStringIsEmpty(p_locale->m_script))
    {
        OXTAutoStringRef t_script;
        OXTMust(OXTStringCreateWithCString(p_locale->m_icu_locale.getScript(), &t_script));
        OXTValueAssign(p_locale->m_script, *t_script);
    }
    
    return p_locale->m_script;
}

////////////////////////////////////////////////////////////////////////////////

// INTERNAL FUNCTION
// Gets the number formatter for the given options, creating it if required
/*
static icu::NumberFormat* OXTNumberFormatterGet(OXTLocaleRef p_locale, OXTNumberFormatStyle p_style)
{
    OXTAssert(p_locale != nil);
    
    // Which number formatter are we looking for?
    UNumberFormatStyle t_style;
    icu::NumberFormat **t_formatter;
    UErrorCode t_error = U_ZERO_ERROR;
    bool t_rule_based = false;
    switch (p_style)
    {
        case kOXTNumberFormatStyleDecimal:
            t_formatter = &p_locale->m_nf_decimal;
            t_style = UNUM_DECIMAL;
            break;
            
        case kOXTNumberFormatStyleCurrency:
            t_formatter = &p_locale->m_nf_currency;
            t_style = UNUM_CURRENCY;
            break;
            
        case kOXTNumberFormatStylePercent:
            t_formatter = &p_locale->m_nf_percent;
            t_style = UNUM_PERCENT;
            break;
        
        case kOXTNumberFormatStyleScientific:
            t_formatter = &p_locale->m_nf_scientific;
            t_style = UNUM_SCIENTIFIC;
            break;
            
        case kOXTNumberFormatStyleSpellout:
            t_formatter = &p_locale->m_nf_spellout;
            t_style = UNUM_SPELLOUT;
            t_rule_based = true;
            break;
            
        case kOXTNumberFormatStyleOrdinal:
            t_formatter = &p_locale->m_nf_ordinal;
            t_style = UNUM_ORDINAL;
            t_rule_based = true;
            break;
            
        case kOXTNumberFormatStyleDuration:
            t_formatter = &p_locale->m_nf_duration;
            t_style = UNUM_DURATION;
            t_rule_based = true;
            break;
            
        case kOXTNumberFormatStyleNumberingSystem:
            t_formatter = &p_locale->m_nf_numbering_system;
            t_style = UNUM_NUMBERING_SYSTEM;
            break;
            
        case kOXTNumberFormatStyleCurrencyISO:
            t_formatter = &p_locale->m_nf_currency_iso;
            t_style = UNUM_CURRENCY_ISO;
            break;
            
        case kOXTNumberFormatStyleCurrencyPlural:
            t_formatter = &p_locale->m_nf_currency_plural;
            t_style = UNUM_CURRENCY_PLURAL;
            break;
            
        case kOXTNumberFormatStyleDefault:
            t_formatter = &p_locale->m_nf_default;
            t_style = UNUM_DEFAULT;
            break;
            
        default:
            // Others are not (yet) supported
            OXTAssert(false);
    }
    
    // Has the requested number formatter been created yet?
    if (*t_formatter == nil)
    {
        // Create the requested formatter
        if (!t_rule_based)
            *t_formatter = icu::NumberFormat::createInstance(p_locale->m_icu_locale, t_style, t_error);
        else
            *t_formatter = icu::RuleBasedNumberFormat::createInstance(p_locale->m_icu_locale, t_style, t_error);
    }
    
    // If the creation failed, this will return a nil pointer
    return *t_formatter;
}

// INTERNAL FUNCTION
// Gets a number formatter using a pattern
static icu::NumberFormat* OXTNumberFormatterGetWithPattern(OXTLocaleRef p_locale, OXTStringRef p_pattern)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_pattern != nil);
    
    // TODO: implement
    return nil;
}
*/
////////////////////////////////////////////////////////////////////////////////
/*
bool OXTLocaleFormatInteger(OXTLocaleRef p_locale, OXTNumberFormatStyle p_style, int64_t p_int, OXTStringRef &r_string)
{
    OXTAssert(p_locale != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGet(p_locale, p_style);
    if (t_formatter == nil)
        return false;
    
    icu::UnicodeString t_string;
    t_formatter->format(p_int, t_string);
    return !t_string.isEmpty() && OXTStringCreateWithICUString(t_string, r_string);
}

bool OXTLocaleFormatReal(OXTLocaleRef p_locale, OXTNumberFormatStyle p_style, real64_t p_real, OXTStringRef &r_string)
{
    OXTAssert(p_locale != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGet(p_locale, p_style);
    if (t_formatter == nil)
        return false;
    
    icu::UnicodeString t_string;
    t_formatter->format(p_real, t_string);
    return !t_string.isEmpty() && OXTStringCreateWithICUString(t_string, r_string);
}

bool OXTLocaleFormatIntegerWithPattern(OXTLocaleRef p_locale, OXTStringRef p_pattern, int64_t p_int, OXTStringRef &r_string)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_pattern != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGetWithPattern(p_locale, p_pattern);
    if (t_formatter == nil)
        return false;
    
    icu::UnicodeString t_string;
    t_formatter->format(p_int, t_string);
    return !t_string.isEmpty() && OXTStringCreateWithICUString(t_string, r_string);
}

bool OXTLocaleFormatRealWithPattern(OXTLocaleRef p_locale, OXTStringRef p_pattern, real64_t p_real, OXTStringRef &r_string)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_pattern != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGetWithPattern(p_locale, p_pattern);
    if (t_formatter == nil)
        return false;
    
    icu::UnicodeString t_string;
    t_formatter->format(p_real, t_string);
    return !t_string.isEmpty() && OXTStringCreateWithICUString(t_string, r_string);
}

bool OXTLocaleParseInteger(OXTLocaleRef p_locale, OXTNumberFormatStyle p_style, OXTStringRef p_string, int64_t &r_int)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_string != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGet(p_locale, p_style);
    if (t_formatter == nil)
        return false;
    
    UErrorCode t_error = U_ZERO_ERROR;
    icu::UnicodeString t_string;
    if (!OXTStringConvertToICUString(p_string, t_string))
        return false;
    
    icu::Formattable t_formattable;
    t_formatter->parse(t_string, t_formattable, t_error);
    if (U_FAILURE(t_error))
        return false;
    
    r_int = t_formattable.getInt64();
    return true;
}

bool OXTLocaleParseReal(OXTLocaleRef p_locale, OXTNumberFormatStyle p_style, OXTStringRef p_string, real64_t &r_real)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_string != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGet(p_locale, p_style);
    if (t_formatter == nil)
        return false;
    
    UErrorCode t_error = U_ZERO_ERROR;
    icu::UnicodeString t_string;
    if (!OXTStringConvertToICUString(p_string, t_string))
        return false;
    
    icu::Formattable t_formattable;
    t_formatter->parse(t_string, t_formattable, t_error);
    if (U_FAILURE(t_error))
        return false;
    
    r_real = t_formattable.getDouble();
    return true;
}

bool OXTLocaleParseIntegerWithPattern(OXTLocaleRef p_locale, OXTStringRef p_pattern, OXTStringRef p_string, int64_t &r_int)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_pattern != nil);
    OXTAssert(p_string != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGetWithPattern(p_locale, p_pattern);
    if (t_formatter == nil)
        return false;
    
    UErrorCode t_error = U_ZERO_ERROR;
    icu::UnicodeString t_string;
    if (!OXTStringConvertToICUString(p_string, t_string))
        return false;
    
    icu::Formattable t_formattable;
    t_formatter->parse(t_string, t_formattable, t_error);
    if (U_FAILURE(t_error))
        return false;
    
    r_int = t_formattable.getInt64();
    return true;
}

bool OXTLocaleParseIntegerWithDouble(OXTLocaleRef p_locale, OXTStringRef p_pattern, OXTStringRef p_string, real64_t &r_real)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_pattern != nil);
    OXTAssert(p_string != nil);
    
    icu::NumberFormat *t_formatter;
    t_formatter = OXTNumberFormatterGetWithPattern(p_locale, p_pattern);
    if (t_formatter == nil)
        return false;
    
    UErrorCode t_error = U_ZERO_ERROR;
    icu::UnicodeString t_string;
    if (!OXTStringConvertToICUString(p_string, t_string))
        return false;
    
    icu::Formattable t_formattable;
    t_formatter->parse(t_string, t_formattable, t_error);
    if (U_FAILURE(t_error))
        return false;
    
    r_real = t_formattable.getDouble();
    return true;
}
*/
////////////////////////////////////////////////////////////////////////////////
/*
bool OXTTimeZoneCreate(OXTStringRef p_name, OXTTimeZoneRef &r_tz)
{
    OXTAssert(p_name != nil);
    
    // Create the ICU time zone object
    icu::TimeZone *t_tz;
    if (OXTStringIsEmpty(p_name))
        t_tz = icu::TimeZone::createDefault();
    else
    {
        icu::UnicodeString t_string;
        if (!OXTStringConvertToICUString(p_name, t_string))
            return false;
    
        t_tz = icu::TimeZone::createTimeZone(t_string);
    }
    
    if (t_tz == nil)
        return false;
    
    // Create the LiveCode time zone object
    r_tz = new (nothrow) __OXTTimeZone(*t_tz);
    return true;
}

void OXTTimeZoneRelease(OXTTimeZoneRef p_tz)
{
    OXTAssert(p_tz != nil);
    delete p_tz;
}
*/
////////////////////////////////////////////////////////////////////////////////
/*
// INTERNAL FUNCTION
// Gets the appropriate calendar object for the given locale/time-zone pair
static icu::Calendar* OXTCalendarGet(OXTLocaleRef p_locale, OXTTimeZoneRef p_tz)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_tz != nil);
    
    // Create a calendar object if it has not already been done
    UErrorCode t_error = U_ZERO_ERROR;
    if (p_locale->m_cal == nil)
    {
        p_locale->m_cal = icu::Calendar::createInstance(t_error);
        if (U_FAILURE(t_error))
            return nil;
    }
    
    // Set up the calendar object with the appropriate settings
    p_locale->m_cal->setTimeZone(p_tz->m_icu_timezone);
    
    // All done
    return p_locale->m_cal;
}
*/
////////////////////////////////////////////////////////////////////////////////
/*
bool OXTTimeZoneHasDaylightSavings(OXTTimeZoneRef p_tz)
{
    OXTAssert(p_tz != nil);
    
    return p_tz->m_icu_timezone.useDaylightTime();
}

bool OXTTimeZoneIsDateDST(OXTTimeZoneRef p_tz, OXTAbsoluteTime p_abs)
{
    OXTAssert(p_tz != nil);
    
    // The date needs to be converted to an absolute time for the TimeZone API
    UErrorCode t_error = U_ZERO_ERROR;
    return p_tz->m_icu_timezone.inDaylightTime(p_abs, t_error);
}

int32_t OXTTimeZoneGetRawOffset(OXTTimeZoneRef p_tz)
{
    OXTAssert(p_tz != nil);
    
    return p_tz->m_icu_timezone.getRawOffset();
}

int32_t OXTTimeZoneGetOffsetAtTime(OXTTimeZoneRef p_tz, OXTAbsoluteTime p_abs)
{
    OXTAssert(p_tz != nil);
    
    // Get the offset at the specified time
    UErrorCode t_error = U_ZERO_ERROR;
    int32_t t_dst, t_raw;
    p_tz->m_icu_timezone.getOffset(p_abs, false, t_raw, t_dst, t_error);
    return t_dst;
}
*/
//OXTStringRef OXTTimeZoneGetName(OXTTimeZoneRef p_tz)
//{
//    OXTAssert(p_tz != nil);
//
//    // Create the cached name if not already done
//    if (OXTStringIsEmpty(p_tz->m_name))
//    {
//        OXTAutoStringRef t_name;
//        icu::UnicodeString t_icu_name;
//        p_tz->m_icu_timezone.getID(t_icu_name);
//        OXTMust(OXTStringCreateWithICUString(t_icu_name, &t_name));
//        OXTValueAssign(p_tz->m_name, *t_name);
//    }
//
//    return p_tz->m_name;
//}
/*
bool OXTTimeZoneCopyNameLocalised(OXTTimeZoneRef p_tz, OXTLocaleRef p_locale, OXTTimeZoneDisplayType p_style, bool p_in_dst, OXTStringRef &r_name)
{
    OXTAssert(p_tz != nil);
    OXTAssert(p_locale != nil);
    
    // Query ICU for the localised name
    icu::UnicodeString t_name;
    p_tz->m_icu_timezone.getDisplayName(p_in_dst, icu::TimeZone::EDisplayType(p_style), p_locale->m_icu_locale, t_name);
    return OXTStringCreateWithICUString(t_name, r_name);
}
*/
////////////////////////////////////////////////////////////////////////////////
/*
OXTDay OXTLocaleGetFirstDayOfWeek(OXTLocaleRef p_locale)
{
    OXTAssert(p_locale != nil);
    
    // Grab the calendar object. If possible, don't update the time zone
    icu::Calendar *t_cal = p_locale->m_cal;
    if (t_cal == nil)
        t_cal = OXTCalendarGet(p_locale, kOXTTimeZoneSystem);
    
    // Query for the first day of the week, remembering that ICU days start at 0
    return OXTDay(t_cal->getFirstDayOfWeek() - 1);
}

bool OXTLocaleCalendarIsGregorian(OXTLocaleRef p_locale)
{
    // Check by seeing if a calendar instance is a Gregorian calendar object
    // Grab the calendar object. If possible, don't update the time zone
    icu::Calendar *t_cal = p_locale->m_cal;
    if (t_cal == nil)
        t_cal = OXTCalendarGet(p_locale, kOXTTimeZoneSystem);
    
    return t_cal->getDynamicClassID() == icu::GregorianCalendar::getStaticClassID();
}
*/
////////////////////////////////////////////////////////////////////////////////
/*
bool OXTDateCreateWithAbsoluteTime(OXTLocaleRef p_locale, OXTTimeZoneRef p_tz, OXTAbsoluteTime p_abs, OXTShinyNewDate& r_date)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_tz != nil);
    
    // Get the calendar object appropriate for this conversion
    icu::Calendar *t_cal;
    t_cal = OXTCalendarGet(p_locale, p_tz);
    if (t_cal == nil)
        return false;
    
    // Tell the calendar object the absolute time and ask it for the various
    // fields of the local time. All get filled in because we don't know which
    // of the fields are desired.
    UErrorCode t_error = U_ZERO_ERROR;
    t_cal->setTime(p_abs, t_error);
    if (U_FAILURE(t_error))
        return false;
    
    // Get the raw values. These will be corrected later, if required
    r_date.m_year = t_cal->get(UCAL_YEAR, t_error);
    r_date.m_era = t_cal->get(UCAL_ERA, t_error);
    r_date.m_month = t_cal->get(UCAL_MONTH, t_error);
    r_date.m_day = t_cal->get(UCAL_DAY_OF_MONTH, t_error);
    r_date.m_hour = t_cal->get(UCAL_HOUR_OF_DAY, t_error);
    r_date.m_minute = t_cal->get(UCAL_MINUTE, t_error);
    r_date.m_second = t_cal->get(UCAL_SECOND, t_error);
    r_date.m_milliseconds = t_cal->get(UCAL_MILLISECOND, t_error);
    r_date.m_day_of_year = t_cal->get(UCAL_DAY_OF_YEAR, t_error);
    r_date.m_week_of_year = t_cal->get(UCAL_WEEK_OF_YEAR, t_error);
    r_date.m_day_of_week = t_cal->get(UCAL_DAY_OF_WEEK, t_error);
    r_date.m_week_of_month = t_cal->get(UCAL_WEEK_OF_MONTH, t_error);
    r_date.m_day_of_week_in_month = t_cal->get(UCAL_DAY_OF_WEEK_IN_MONTH, t_error);
    
    // If any of the above failed, abort
    if (U_FAILURE(t_error))
        return false;
    
    // Correct the date values that were written. Some of the ICU fields are
    // zero-based while the LiveCode fields are more "natural" and 1-based
    r_date.m_month++;
    r_date.m_day_of_week++;
    
    // AD/BC handling for Gregorian calendars
    if (t_cal->getDynamicClassID() == icu::GregorianCalendar::getStaticClassID())
    {
        if (r_date.m_era == icu::GregorianCalendar::BC)
        {
            r_date.m_year = -r_date.m_year;
        }
    }
    
    // All done
    return true;
}

bool OXTDateTimeConvertToAbsoluteTime(OXTLocaleRef p_locale, OXTTimeZoneRef p_tz, const OXTShinyNewDate& p_date, OXTAbsoluteTime &r_abs)
{
    OXTAssert(p_locale != nil);
    OXTAssert(p_tz != nil);
    
    // Get the calendar object appropriate for the conversion
    icu::Calendar *t_cal;
    t_cal = OXTCalendarGet(p_locale, p_tz);
    if (t_cal == nil)
        return false;
    
    // AD/BC handing for Gregorian calendars
    if (t_cal->getDynamicClassID() == icu::GregorianCalendar::getStaticClassID()
        && p_date.m_year < 0)
    {
        if (p_date.m_year > 0)
        {
            t_cal->set(UCAL_ERA, icu::GregorianCalendar::AD);
            t_cal->set(UCAL_YEAR, p_date.m_year);
        }
        else if (p_date.m_year < 0)
        {
            t_cal->set(UCAL_ERA, icu::GregorianCalendar::BC);
            t_cal->set(UCAL_YEAR, -p_date.m_year);
        }
        else
        {
            // The year 0 is not present in either AD or BC
            return false;
        }

    }
    else
    {
        t_cal->set(UCAL_ERA, p_date.m_era);
        t_cal->set(UCAL_YEAR, p_date.m_year);
    }
    
    // Some of the fields are always used
    t_cal->set(UCAL_HOUR_OF_DAY, p_date.m_hour);
    t_cal->set(UCAL_MINUTE, p_date.m_minute);
    t_cal->set(UCAL_SECOND, p_date.m_second);
    t_cal->set(UCAL_MILLISECOND, p_date.m_milliseconds);
    
    // Which fields to set in the calendar object depends on which are valid
    // NOTE: month and day_of_week are 1-based in LiveCode and 0-based in ICU
    if (p_date.m_month != 0 && p_date.m_day != 0)
    {
        t_cal->set(UCAL_MONTH, p_date.m_month - 1);
        t_cal->set(UCAL_DAY_OF_MONTH, p_date.m_day);
    }
    else if (p_date.m_month != 0 && p_date.m_day_of_week != 0 && p_date.m_day_of_week_in_month != 0)
    {
        t_cal->set(UCAL_MONTH, p_date.m_month - 1);
        t_cal->set(UCAL_DAY_OF_WEEK, p_date.m_day_of_week - 1);
        t_cal->set(UCAL_DAY_OF_WEEK_IN_MONTH, p_date.m_day_of_week_in_month);
    }
    else if (p_date.m_month != 0 && p_date.m_week_of_month != 0 && p_date.m_day_of_week != 0)
    {
        t_cal->set(UCAL_MONTH, p_date.m_month - 1);
        t_cal->set(UCAL_WEEK_OF_MONTH, p_date.m_week_of_month);
        t_cal->set(UCAL_DAY_OF_WEEK, p_date.m_day_of_week - 1);
    }
    else if (p_date.m_week_of_year != 0 && p_date.m_day_of_week != 0)
    {
        t_cal->set(UCAL_WEEK_OF_YEAR, p_date.m_week_of_year);
        t_cal->set(UCAL_DAY_OF_WEEK, p_date.m_day_of_week - 1);
    }
    else if (p_date.m_day_of_year != 0)
    {
        t_cal->set(UCAL_DAY_OF_YEAR, p_date.m_day_of_year);
    }
    else
    {
        // No valid combination of parameters was found
        return false;
    }
    
    // All the fields have been set. Extract the absolute time
    UErrorCode t_error = U_ZERO_ERROR;
    r_abs = t_cal->getTime(t_error);
    return U_SUCCESS(t_error);
}
*/
////////////////////////////////////////////////////////////////////////////////

bool OXTLocaleBreakIteratorCreate(OXTLocaleRef p_locale, OXTBreakIteratorType p_type, OXTBreakIteratorRef &r_iter)
{
    OXTAssert(p_locale != nil);
    
    // Create the iterator with the requested type
    icu::BreakIterator *t_iter = nullptr;
    UErrorCode t_error = U_ZERO_ERROR;
    switch (p_type)
    {
        case kOXTBreakIteratorTypeCharacter:
            if (p_locale->m_character == nil)
                p_locale->m_character = icu::BreakIterator::createCharacterInstance(p_locale->m_icu_locale, t_error);
            t_iter = p_locale->m_character;
            break;
            
        case kOXTBreakIteratorTypeWord:
            if (p_locale->m_word == nil)
                p_locale->m_word = icu::BreakIterator::createWordInstance(p_locale->m_icu_locale, t_error);
            t_iter = p_locale->m_word;
            break;
            
        case kOXTBreakIteratorTypeLine:
            if (p_locale->m_line == nil)
                p_locale->m_line = icu::BreakIterator::createLineInstance(p_locale->m_icu_locale, t_error);
            t_iter = p_locale->m_line;
            break;
            
        case kOXTBreakIteratorTypeSentence:
            if (p_locale->m_sentence == nil)
                p_locale->m_sentence = icu::BreakIterator::createSentenceInstance(p_locale->m_icu_locale, t_error);
            t_iter = p_locale->m_sentence;
            break;
            
        case kOXTBreakIteratorTypeTitle:
            if (p_locale->m_title == nil)
                p_locale->m_title = icu::BreakIterator::createTitleInstance(p_locale->m_icu_locale, t_error);
            t_iter = p_locale->m_title;
            break;
            
        default:
            // Shouldn't get here
            OXTAssert(false);
    }
    
    if (U_FAILURE(t_error))
        return false;
    
    // Use the ICU break iterator object to create the engine object
    r_iter = new (nothrow) __OXTBreakIterator(*t_iter);
    return r_iter != nil || OXTErrorThrowOutOfMemory();
}

void OXTLocaleBreakIteratorRelease(OXTBreakIteratorRef p_iter)
{
    OXTAssert(p_iter != nil);
    
    // No longer does anything to the break iterators, which are cached by the locale
    delete p_iter;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTLocaleBreakIteratorSetText(OXTBreakIteratorRef p_iter, OXTStringRef p_string)
{
    OXTAssert(p_iter != nil);
    OXTAssert(p_string != nil);
    
    // (ICU has an operator new of its own, which gives nil if there is no memory)
    OXTAutoPointer<icu::UnicodeString> t_string = new icu::UnicodeString;
    if (!t_string || !OXTStringConvertToICUString(p_string, **t_string))
        return false;

    delete p_iter->m_icu_string;
    p_iter->m_icu_string = t_string.Release();

    p_iter->m_icu_iter.setText(*p_iter->m_icu_string);
    return true;
}

uindex_t OXTLocaleBreakIteratorAdvance(OXTBreakIteratorRef p_iter)
{
    OXTAssert(p_iter != nil);
    
    // Advance the iterator and check to see whether it has finished
    int32_t t_result;
    t_result = p_iter->m_icu_iter.next();
    return (t_result == icu::BreakIterator::DONE) ? kOXTLocaleBreakIteratorDone : t_result;
}

uindex_t OXTLocaleBreakIteratorNext(OXTBreakIteratorRef p_iter, uindex_t p_count)
{
    OXTAssert(p_iter != nil);
    
    // (A count without a sign that is made one with a sign would go backwards)
    int32_t t_result;
    t_result = p_iter->m_icu_iter.next((int32_t)OXTMin(p_count, (uindex_t)INT32_MAX));
    return (t_result == icu::BreakIterator::DONE) ? kOXTLocaleBreakIteratorDone : t_result;
}

bool OXTLocaleBreakIteratorIsBoundary(OXTBreakIteratorRef p_iter, uindex_t p_index)
{
    OXTAssert(p_iter != nil);

    bool t_result;
    t_result = !!p_iter->m_icu_iter.isBoundary(p_index);
    
    return t_result;
}

uindex_t OXTLocaleBreakIteratorBefore(OXTBreakIteratorRef p_iter, uindex_t p_index)
{
    OXTAssert(p_iter != nil);
    
    int32_t t_result;
    t_result = p_iter->m_icu_iter.preceding(p_index);
    return (t_result == icu::BreakIterator::DONE) ? kOXTLocaleBreakIteratorDone : t_result;
}

uindex_t OXTLocaleBreakIteratorAfter(OXTBreakIteratorRef p_iter, uindex_t p_index)
{
    OXTAssert(p_iter != nil);
    
    int32_t t_result;
    t_result = p_iter->m_icu_iter.following(p_index);
    return (t_result == icu::BreakIterator::DONE) ? kOXTLocaleBreakIteratorDone : t_result;
}

bool OXTLocaleWordBreakIteratorAdvance(OXTStringRef self, OXTBreakIteratorRef p_iter, OXTRange& x_range)
{
    uindex_t t_start, t_left_break, t_right_break;
    t_right_break = x_range . offset + x_range . length;
    t_start = t_right_break;
    bool found = false;
    
    // Advance to the beginning of the specified range
    while (!found)
    {
        t_left_break = t_right_break;
        t_start = t_left_break;
        
        t_right_break = OXTLocaleBreakIteratorAdvance(p_iter);
        if (t_right_break == kOXTLocaleBreakIteratorDone)
            return false;
        
        // if the intervening chars contain a letter or number then it was a valid 'word'
        while (t_left_break < t_right_break)
        {
			codepoint_t t_cp =
				OXTStringGetCodepointAtIndex(self, t_left_break);
			
			if (OXTStringCodepointIsWordPart(t_cp))
				break;
			
			t_left_break += OXTUnicodeCodepointGetCodeunitLength(t_cp);
        }
        
        if (t_left_break < t_right_break)
            found = true;
    }
    if (t_start == kOXTLocaleBreakIteratorDone)
        return false;
    
    x_range .  offset = t_start;
    x_range . length = t_right_break - t_start;
    return true;
}
