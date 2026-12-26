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

#ifndef __MC_FOUNDATION_UNICODE_PRIVATE__
#define __MC_FOUNDATION_UNICODE_PRIVATE__

#include "foundation-locale.h"
#include "foundation-unicode.h"

#include "unicode/uloc.h"

#include <atomic>

// The ICU classes the functions below take. (ICU 58's headers declared
// them for any includer of uloc.h; ICU 59 and later do not.)
U_NAMESPACE_BEGIN
class Locale;
class UnicodeString;
U_NAMESPACE_END

////////////////////////////////////////////////////////////////////////////////

// Given a LocaleRef, returns the underlying ICU locale object
const icu::Locale& MCLocaleGetICULocale(MCLocaleRef);

// Converts from an ICU string to a StringRef
bool MCStringCreateWithICUString(icu::UnicodeString&, MCStringRef &r_string);

// Converts from a StringRef to an ICU string
bool MCStringConvertToICUString(MCStringRef p_string, icu::UnicodeString&);

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: what is known about a unit of UTF-16, for what has to be asked of
//   each one of a text.
enum
{
    kMCUnicodeUnitIsKnown = 1 << 0,
    
    // It may belong to one char with the unit behind it, or with the one before it.
    // If this is said of neither of two units side by side, a char ends between
    // them, by the old rules and by the current ones.
    kMCUnicodeUnitJoinsNext = 1 << 1,
    kMCUnicodeUnitJoinsPrevious = 1 << 2,
    
    // There is a native character for it.
    kMCUnicodeUnitIsNative = 1 << 3,
};

extern std::atomic<uint8_t> g_unicode_unit_infos[0x10000];

uint8_t MCUnicodeFindUnitInfo(unichar_t p_unit);

inline uint8_t MCUnicodeGetUnitInfo(unichar_t p_unit)
{
    uint8_t t_info;
    t_info = g_unicode_unit_infos[p_unit] . load(std::memory_order_relaxed);
    return t_info != 0 ? t_info : MCUnicodeFindUnitInfo(p_unit);
}

// Whether a char surely ends between two units. (If not, it takes a closer look.)
inline bool MCUnicodeIsPlainBoundary(unichar_t p_left, unichar_t p_right)
{
    return ((MCUnicodeGetUnitInfo(p_left) & kMCUnicodeUnitJoinsNext) |
            (MCUnicodeGetUnitInfo(p_right) & kMCUnicodeUnitJoinsPrevious)) == 0;
}

////////////////////////////////////////////////////////////////////////////////

#endif  // ifndef __MC_FOUNDATION_UNICODE_PRIVATE__
