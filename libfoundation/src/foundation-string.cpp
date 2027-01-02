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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#include <foundation.h>
#include <foundation-auto.h>
#include <foundation-unicode.h>

#include "foundation-private.h"
#include "foundation-bidi.h"
#include "foundation-chunk.h"
#include "foundation-unicode-private.h"

#ifdef __WINDOWS__
#include <Windows.h>
#include <oleauto.h>
#endif

////////////////////////////////////////////////////////////////////////////////

// This method ensures there is 'count' chars of empty space starting at 'at'
// in 'string'. It returns false if allocation fails.
static bool __OXTStringExpandAt(OXTStringRef string, uindex_t at, uindex_t count);

// This method removes 'count' chars from string starting at 'at'.
static void __OXTStringShrinkAt(OXTStringRef string, uindex_t at, uindex_t count);

// This method clamps the given range to the valid limits for the string.
static void __OXTStringClampRange(OXTStringRef string, OXTRange& x_range);

// This method forces a nativization of a string even if there is already a native char ptr.
static bool __OXTStringNativize(OXTStringRef string, uindex_t &r_char_count);
static bool __OXTStringNativize(OXTStringRef string);

// This method ensures there is a unichar ptr.
static bool __OXTStringUnnativize(OXTStringRef self);

// This method marks the string as changed.
static void __OXTStringChanged(OXTStringRef string, uindex_t simple = kOXTStringFlagNoChange, uindex_t combined = kOXTStringFlagNoChange, uindex_t native = kOXTStringFlagNoChange);

// The same for a string of unichar_t whose units from 'at' on, 'count' of them, are
// new ones, while those around them are what they were.
static void __OXTStringChangedAt(OXTStringRef string, uindex_t at, uindex_t count, bool can_be_native);

// Says of the string's characters what the three arguments say.
static void __OXTStringSetFlags(OXTStringRef string, uindex_t basic, uindex_t trivial, uindex_t native);

// Creates an indirect mutable string with contents.
static bool __OXTStringCreateIndirect(__OXTString *contents, __OXTString*& r_string);

// Returns true if the string is indirect.
static bool __OXTStringIsIndirect(__OXTString *self);

static bool __OXTStringMakeImmutable(__OXTString *self);

// Makes the characters of this string ready to be those of an immutable one,
// whose capacity is r_capacity: as __OXTStringMakeImmutable, but a long text
// that is being added to keeps the room its block has (__OXTMemoryKeepsRoom).
static bool __OXTStringPassOnBlock(__OXTString *self, uindex_t& r_capacity);

// Creates an immutable string from this one, changing 'self' to indirect.
static bool __OXTStringMakeIndirect(__OXTString *self);

// Ensures the given mutable but indirect string is direct.
static bool __OXTStringResolveIndirect(__OXTString *self);

// Keeps the characters of 'other' where they are while 'self' is changed, if
// 'self' is an indirect string that references 'other'.
static void __OXTStringHoldIfShared(__OXTString *self, __OXTString *other, OXTAutoStringRef& x_held);

// Counts the occurrences of 'needle' in 'range' of 'self'.
static uindex_t __OXTStringCount(OXTStringRef self, OXTRange range, OXTStringRef needle, OXTStringOptions options, OXTRange *r_last);

// Makes direct mutable string indirect, referencing r_new_string.
static bool __OXTStringCopyMutable(__OXTString *self, __OXTString*& r_new_string);

// Copy the given unicode chars into the target unicode buffer and return true
// if all the chars being copied in could be native.
static bool __OXTStringCopyChars(unichar_t *target, const unichar_t *source, uindex_t count, bool target_can_be_native);

static bool OXTStringSplitByDelimiterNative(OXTStringRef self, OXTStringRef p_elem_del, OXTStringOptions p_options, OXTProperListRef& r_list);

////////////////////////////////////////////////////////////////////////////////

// AL-2015-02-06: [[ Bug 14504 ]] Add wrappers for string flag and length checking,
// for internal use when a string is known to be direct.
static bool __OXTStringIsNative(OXTStringRef self)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
    return (self -> flags & kOXTStringFlagIsNotNative) == 0;
}

// Whether the string is known to have native characters only. If this is false
// it may still have: characters can be taken out of a string, and the flag stays
// as it was. OXTStringCanBeNative() finds out.
static bool __OXTStringCanBeNative(OXTStringRef self)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
    return (self -> flags & kOXTStringFlagIsNotNative) == 0 || (self -> flags & kOXTStringFlagCanBeNative) != 0;
}

// OXT-Beyond: whether a character is one that no native text has, and that
//   does not become one either when case is folded and combining sequences are
//   composed. For a character of the blocks named here that is not known (the
//   Kelvin sign is a k, and an accent may belong to the letter in front of it);
//   test_string.cpp checks that it is right for all others.
static bool __OXTStringIsNeverNativeChar(unichar_t p_char)
{
    // Latin, Greek and the combining marks
    if (p_char < 0x0400 ||
        // Latin Extended Additional and Greek Extended
        (p_char >= 0x1E00 && p_char <= 0x1FFF) ||
        // Letterlike Symbols
        (p_char >= 0x2100 && p_char <= 0x214F))
        return false;
    
    char_t t_native;
    return !OXTUnicodeCharMapToNative(p_char, t_native);
}

// Whether the string has native characters only. That is found out once.
static bool __OXTStringHasNativeCharsOnly(OXTStringRef self)
{
    if (__OXTStringCanBeNative(self))
        return true;
    if ((self -> flags & kOXTStringFlagCantBeNative) != 0)
        return false;
    
    for (uindex_t i = 0; i < self -> char_count; i++)
        if ((OXTUnicodeGetUnitInfo(self -> chars[i]) & kOXTUnicodeUnitIsNative) == 0)
        {
            self -> flags |= kOXTStringFlagCantBeNative;
            return false;
        }
    
    // (None of them joins another one.)
    __OXTStringSetFlags(self, true, true, true);
    return true;
}

// Whether the string is equal to no native one, and need not be looked for in
// one. That is quick to find out for a short string, so it is asked of the one
// that is looked for.
//
// OXT-Beyond: it was decided from the string's flags alone, which say less than
//   was read from them. A text was not equal to the same text any more once a
//   character that is not native had been taken out of it, and an accented
//   letter in two parts not to the same letter in one part once something had
//   counted its characters.
static bool __OXTStringCantBeEqualToNative(OXTStringRef self, OXTStringOptions p_options)
{
    if (__OXTStringCanBeNative(self))
        return false;
    
    switch(p_options)
    {
        case kOXTStringOptionCompareExact:
        case kOXTStringOptionCompareFolded:
            // Nothing is composed, so it takes only one character that isn't
            // native. (Not even the Kelvin sign is taken for a k here.)
            return !OXTStringCanBeNative(self);
            
        case kOXTStringOptionCompareNonliteral:
        case kOXTStringOptionCompareCaseless:
            for (uindex_t i = 0; i < self -> char_count; i++)
                if (__OXTStringIsNeverNativeChar(self -> chars[i]))
                    return true;
            return false;
        
        default:
            OXTUnreachableReturn(false);
    }
}

static bool __OXTStringCopyChars(unichar_t *p_dst, const unichar_t *p_src, uindex_t p_count, bool p_dst_can_be_native)
{
    // If the dst cannot be native, then there's no point checking if the src can be.
    if (!p_dst_can_be_native)
    {
        OXTMemoryCopy(p_dst, p_src, p_count * sizeof(unichar_t));
        return false;
    }
    
    // Copy the unicode chars to our dst checking if we can nativize as we go.
    for(uindex_t i = 0; i < p_count; i++)
    {
        // If we fail to convert the char to native, then we can't be native so
        // finish up with a direct copy.
        char_t t_nchar;
        if (!OXTUnicodeCharMapToNative(p_src[i], t_nchar))
        {
            OXTMemoryCopy(p_dst + i, p_src + i, (p_count - i) * sizeof(unichar_t));
            return false;
        }

        // We still copy across unicode char.
        p_dst[i] = p_src[i];
    }
    
    // If we get here, then both src and dst can be native.
    return true;
}

static uindex_t __OXTStringGetLength(OXTStringRef self)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
    return self -> char_count;
}

static bool __OXTStringIsEmpty(OXTStringRef string)
{
    return string == nil || __OXTStringGetLength(string) == 0;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: The chars of a string
//
// In most texts each unit is a char, so the place of a char is its number. But to
// know that takes a look at every unit. What was found out by it was lost with each
// change, and of a Greek text or one with a Euro sign it wasn't even kept: the way to
// a char went past all those before it, each time.
//
// Now it stays. The units of a string have places between them (three units have
// two), and at most of these a char ends. The string knows of how many it is true from
// the first place on, and from the last one back (known_at_start and known_at_end).
// So the first known_at_start chars are one unit each, and the next char begins behind
// them. When the two meet, all chars are one unit each, and kOXTStringFlagIsTrivial
// says so.
//
// A change takes away what is known of the places at the new units, and no more. A
// question about a char looks at the places up to that one, and at each of them once.
// A loop that takes the first char away until none is left, or the last one, or that
// puts one behind the others, has nothing else to look at than what it changes.
//
// (A native string has one byte for each char, and nothing to find out.)

// Whether each char is known to be one unit
static inline bool __OXTStringIsKnownToBeTrivial(OXTStringRef self)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
    return (self -> flags & kOXTStringFlagIsNotNative) == 0 || (self -> flags & kOXTStringFlagIsTrivial) != 0;
}

// The same for each codepoint
static inline bool __OXTStringIsKnownToBeBasic(OXTStringRef self)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
    return (self -> flags & kOXTStringFlagIsNotNative) == 0 || (self -> flags & kOXTStringFlagIsBasic) != 0;
}

// Whether there is room for what is known. If the string is a number, that has taken
// it; such a string is short, and is looked at again.
static inline bool __OXTStringHasRoomForPlaces(OXTStringRef self)
{
    return (self -> flags & kOXTStringFlagHasNumber) == 0;
}

// The number of places between two units
static inline uindex_t __OXTStringGetPlaceCount(OXTStringRef self)
{
    return self -> char_count == 0 ? 0 : self -> char_count - 1;
}

// At how many places, from the first one on, a char is known to end
static inline uindex_t __OXTStringGetKnownStart(OXTStringRef self)
{
    if (__OXTStringIsKnownToBeTrivial(self))
        return __OXTStringGetPlaceCount(self);
    return __OXTStringHasRoomForPlaces(self) ? self -> knowledge . known_at_start : 0;
}

// The same from the last one back
static inline uindex_t __OXTStringGetKnownEnd(OXTStringRef self)
{
    if (__OXTStringIsKnownToBeTrivial(self))
        return __OXTStringGetPlaceCount(self);
    return __OXTStringHasRoomForPlaces(self) ? self -> knowledge . known_at_end : 0;
}

// Whether the unit at p_index is the first half of a surrogate pair
static inline bool __OXTStringHasPairAt(OXTStringRef self, uindex_t p_index)
{
    return p_index < __OXTStringGetPlaceCount(self) &&
           (self -> chars[p_index] & 0xFC00) == 0xD800 &&
           (self -> chars[p_index + 1] & 0xFC00) == 0xDC00;
}

// Whether a char surely ends behind the unit at p_index, and another one follows.
// That is quick to see, and so it is at nearly every place.
static inline bool __OXTStringIsPlainBoundaryBehind(OXTStringRef self, uindex_t p_index)
{
    return p_index < __OXTStringGetPlaceCount(self) &&
           OXTUnicodeIsPlainBoundary(self -> chars[p_index], self -> chars[p_index + 1]);
}

// Whether a char ends behind the unit at p_index, which isn't the last one, and none
// of the two units there is half of a pair. The answer is true by the old rules and by
// the current ones, as the legacyCharBreaks can change.
static bool __OXTStringIsBoundaryBehind(OXTStringRef self, uindex_t p_index)
{
    unichar_t t_left, t_right;
    t_left = self -> chars[p_index];
    t_right = self -> chars[p_index + 1];
    if (OXTUnicodeIsPlainBoundary(t_left, t_right))
        return true;
    if ((t_left & 0xF800) == 0xD800 || (t_right & 0xF800) == 0xD800)
        return false;
    return OXTUnicodeIsGraphemeClusterBoundaryUnderAllRules(t_left, t_right);
}

// Finds out how many chars from the first one on are one unit each and have another
// one behind them, and returns that number, or p_wanted if there are more. It looks at
// no place behind these.
static uindex_t __OXTStringFindSimpleStart(OXTStringRef self, uindex_t p_wanted)
{
    uindex_t t_start;
    t_start = __OXTStringGetKnownStart(self);
    if (t_start < p_wanted &&
        !__OXTStringIsKnownToBeTrivial(self) &&
        (self -> flags & kOXTStringFlagHasLongChar) == 0)
    {
        uindex_t t_place_count, t_unknown_end;
        t_place_count = __OXTStringGetPlaceCount(self);
        t_unknown_end = t_place_count - __OXTStringGetKnownEnd(self);
        
        while (t_start < p_wanted &&
               t_start < t_unknown_end &&
               __OXTStringIsBoundaryBehind(self, t_start))
            t_start++;
        
        if (__OXTStringHasRoomForPlaces(self))
            self -> knowledge . known_at_start = t_start;
        
        if (t_start >= t_unknown_end)
        {
            __OXTStringSetFlags(self, true, true, kOXTStringFlagNoChange);
            t_start = t_place_count;
        }
        else if (t_start < p_wanted)
            self -> flags |= kOXTStringFlagHasLongChar;
    }
    return OXTMin(t_start, p_wanted);
}

// Whether each char is one unit. If nobody knows, this looks at all of them.
static bool __OXTStringIsTrivial(OXTStringRef self)
{
    __OXTStringFindSimpleStart(self, UINDEX_MAX);
    return __OXTStringIsKnownToBeTrivial(self);
}

// Whether each codepoint is one unit, in the same way
static bool __OXTStringIsBasic(OXTStringRef self)
{
    if (__OXTStringIsKnownToBeBasic(self))
        return true;
    
    for (uindex_t i = __OXTStringGetKnownStart(self); i < self -> char_count; i++)
        if (__OXTStringHasPairAt(self, i))
            return false;
    
    __OXTStringSetFlags(self, true, kOXTStringFlagNoChange, kOXTStringFlagNoChange);
    return true;
}

// Tells a new string that has the units in p_range of self what is known of these.
static void __OXTStringPassOnPlaces(OXTStringRef self, OXTRange p_range, OXTStringRef p_substring)
{
    if (!__OXTStringIsKnownToBeTrivial(p_substring) &&
        p_range . offset + p_range . length - 1 <= __OXTStringGetKnownStart(self))
        __OXTStringSetFlags(p_substring, true, true, kOXTStringFlagNoChange);
}

// Where the char with the number p_char begins, or the end of the string if it has no
// more than that many. The char with the number p_from, which is not greater, begins at
// p_at.
static uindex_t __OXTStringFindChar(OXTStringRef self, uindex_t p_char, uindex_t p_from = 0, uindex_t p_at = 0)
{
    uindex_t t_simple;
    t_simple = __OXTStringFindSimpleStart(self, p_char);
    if (t_simple == p_char)
        return p_char;
    if (__OXTStringIsKnownToBeTrivial(self))
        return self -> char_count;
    
    if (p_from < t_simple)
        p_from = p_at = t_simple;
    for (; p_from < p_char; p_from++)
        if (__OXTStringIsPlainBoundaryBehind(self, p_at))
            p_at++;
        else
        {
            p_at = OXTStringGraphemeBreakIteratorAdvance(self, p_at);
            if (p_at == kOXTLocaleBreakIteratorDone)
                return self -> char_count;
        }
    return p_at;
}

// If the string is known to be simple up to p_from, this goes on as far as it is, or to
// p_to, and returns how many chars it went past.
static uindex_t __OXTStringSkipSimpleChars(OXTStringRef self, uindex_t& x_from, uindex_t p_to)
{
    if (x_from > __OXTStringGetKnownStart(self))
        return 0;
    
    uindex_t t_simple;
    t_simple = __OXTStringFindSimpleStart(self, p_to);
    if (t_simple <= x_from)
        return 0;
    
    uindex_t t_count;
    t_count = t_simple - x_from;
    x_from = t_simple;
    return t_count;
}

// How many chars there are from p_from, where one begins, up to p_to
static uindex_t __OXTStringCountCharsBetween(OXTStringRef self, uindex_t p_from, uindex_t p_to)
{
    if (p_from >= p_to)
        return 0;
    
    uindex_t t_count;
    t_count = __OXTStringSkipSimpleChars(self, p_from, p_to);
    for (; p_from < p_to; t_count++)
        if (__OXTStringIsPlainBoundaryBehind(self, p_from))
            p_from++;
        else
            p_from = OXTStringGraphemeBreakIteratorAdvance(self, p_from);
    return t_count;
}

// The same for codepoints
static uindex_t __OXTStringCountCodepointsBetween(OXTStringRef self, uindex_t p_from, uindex_t p_to)
{
    if (p_from >= p_to)
        return 0;
    
    uindex_t t_count;
    t_count = __OXTStringSkipSimpleChars(self, p_from, p_to);
    if (__OXTStringIsKnownToBeBasic(self))
        return t_count + (p_to - p_from);
    
    for (; p_from < p_to; t_count++)
        p_from += __OXTStringHasPairAt(self, p_from) ? 2 : 1;
    return t_count;
}

////////////////////////////////////////////////////////////////////////////////

#include "foundation-string-native.cpp.h"

////////////////////////////////////////////////////////////////////////////////

// This method creates a 'constant' OXTStringRef from the given c-string. At some
// point we'll make it work 'magically' at compile/build time. For now, uniquing
// and returning that has a similar effect (if slightly slower).
OXT_DLLEXPORT_DEF
OXTStringRef OXTSTR(const char *p_cstring)
{
	OXTAssert(nil != p_cstring);

	OXTStringRef t_string = nullptr;
	OXTMust(OXTStringCreateWithNativeChars((const char_t *)p_cstring, (uindex_t)strlen(p_cstring), t_string));
	
	OXTValueRef t_unique_string = nullptr;
	OXTMust(OXTValueInter(t_string, t_unique_string));
	
	OXTValueRelease(t_string);
	
	return (OXTStringRef)t_unique_string;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithCString(const char* p_cstring, OXTStringRef& r_string)
{
	return OXTStringCreateWithNativeChars((const char_t*)p_cstring, p_cstring == nil ? 0 : (uindex_t)strlen(p_cstring), r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithCStringAndRelease(char* p_cstring, OXTStringRef& r_string)
{
	OXTAssert(nil != p_cstring);

	if (OXTStringCreateWithNativeChars((const char_t *)p_cstring, p_cstring == nil ? 0 : (uindex_t)strlen((const char*)p_cstring), r_string))
    {
        delete[] p_cstring;
        return true;
    }
    
    return false;
}

OXT_DLLEXPORT_DEF
const char *OXTStringGetCString(OXTStringRef p_string)
{
    if (p_string == nil)
        return nil;

    __OXTAssertIsString(p_string);
    
    OXTStringNativize(p_string);
    
	const char *t_cstring;
	t_cstring = (const char *)OXTStringGetNativeCharPtr(p_string);
	
	OXTAssert(t_cstring != nil);
    
	return t_cstring;
}

OXT_DLLEXPORT_DEF
bool OXTStringIsEqualToCString(OXTStringRef p_string, const char *p_cstring, OXTStringOptions p_options)
{
	__OXTAssertIsString(p_string);

	return OXTStringIsEqualToNativeChars(p_string, (const char_t *)p_cstring, (uindex_t)strlen(p_cstring), p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringSubstringIsEqualToCString(OXTStringRef p_string, OXTRange p_range, const char *p_cstring, OXTStringOptions p_options)
{
    __OXTAssertIsString(p_string);
    
    return OXTStringSubstringIsEqualToNativeChars(p_string, p_range, (const char_t *)p_cstring, (uindex_t)strlen(p_cstring), p_options);
}

// The unit of UTF-32 at p_offset. If there are not enough bytes for it, those that it
// lacks are zero.
static codepoint_t __OXTStringGetUTF32Unit(const byte_t *p_bytes, uindex_t p_byte_count, uindex_t p_offset)
{
	if (p_byte_count - p_offset < sizeof(codepoint_t))
	{
		codepoint_t t_last = 0;
		OXTMemoryCopy(&t_last, p_bytes + p_offset, p_byte_count - p_offset);
		return t_last;
	}
	
	codepoint_t t_unit;
	OXTMemoryCopy(&t_unit, p_bytes + p_offset, sizeof(t_unit));
	return t_unit;
}

// Whether all the bytes are ASCII, eight of them at a time. These are the same
// letters in UTF-8 and in the native encoding, whichever that is.
static bool __OXTStringHasOnlyASCII(const byte_t *p_bytes, uindex_t p_count)
{
	for (; p_count >= sizeof(uint64_t); p_bytes += sizeof(uint64_t), p_count -= sizeof(uint64_t))
	{
		uint64_t t_bytes;
		memcpy(&t_bytes, p_bytes, sizeof(t_bytes));
		if ((t_bytes & UINT64_C(0x8080808080808080)) != 0)
			return false;
	}
	for (; p_count > 0; p_bytes++, p_count--)
		if (*p_bytes >= 0x80)
			return false;
	return true;
}

// Create an immutable string from the given bytes, interpreting them using
// the specified encoding.
OXT_DLLEXPORT_DEF
bool OXTStringCreateWithBytes(const byte_t *p_bytes, uindex_t p_byte_count, OXTStringEncoding p_encoding, bool p_is_external_rep, OXTStringRef& r_string)
{
	if (0 == p_byte_count)
	{
		if (nil != kOXTEmptyString)
		{
			r_string = OXTValueRetain(kOXTEmptyString);
			return true;
		}
	}
	else
	{
		OXTAssert(nil != p_bytes);
	}

    OXTAssert(!p_is_external_rep);
    
    switch (p_encoding)
    {
        case kOXTStringEncodingASCII:
        case kOXTStringEncodingNative:
            return OXTStringCreateWithNativeChars(p_bytes, p_byte_count, r_string);
        case kOXTStringEncodingUTF16:
            return OXTStringCreateWithChars((unichar_t *)p_bytes, p_byte_count / 2, r_string);
        // AL-2014-31-03: [[ Bug 12067 ]] Fix conversion from little endian bytes.    
        case kOXTStringEncodingUTF16LE:
        case kOXTStringEncodingUTF16BE:
        {
            OXTAutoArray<unichar_t> t_buffer;
            uindex_t t_length = p_byte_count / 2;
			if (!t_buffer.New(t_length))
				return false;

            for (uindex_t i = 0; i < t_length; i++)
            {
                if (p_encoding == kOXTStringEncodingUTF16BE)
                    t_buffer[i] = (unichar_t)OXTSwapInt16BigToHost(((unichar_t *)p_bytes)[i]);
                else
                    t_buffer[i] = (unichar_t)OXTSwapInt16LittleToHost(((unichar_t *)p_bytes)[i]);
            }
            return OXTStringCreateWithChars(t_buffer.Ptr(), t_length, r_string);
        }
            
        case kOXTStringEncodingUTF8:
        {
            // (Most text is ASCII: names of fonts and objects, scripts, data)
            if (__OXTStringHasOnlyASCII(p_bytes, p_byte_count))
                return OXTStringCreateWithNativeChars(p_bytes, p_byte_count, r_string);

            // (There are never more characters than bytes)
            OXTAutoArray<unichar_t> t_chars;
            uindex_t t_char_count;
            t_char_count = uindex_t(OXTUnicodeCharsMapFromUTF8(p_bytes, p_byte_count, nil, 0));
            if (!t_chars.New(t_char_count))
                return false;
            OXTUnicodeCharsMapFromUTF8(p_bytes, p_byte_count, t_chars.Ptr(), t_char_count);
            return OXTStringCreateWithChars(t_chars.Ptr(), t_char_count, r_string);
        }
        case kOXTStringEncodingUTF32:
        case kOXTStringEncodingUTF32LE:
        case kOXTStringEncodingUTF32BE:
		{
			// One to three bytes at the end count as a unit too
			uindex_t t_unit_count;
			t_unit_count = p_byte_count / sizeof(uint32_t) +
			               (p_byte_count % sizeof(uint32_t) != 0 ? 1 : 0);
			
            // Convert the string to UTF-16 first.
			OXTAutoArray<unichar_t> t_buffer;
			if (!t_buffer.Extend(t_unit_count))
                return false;
            
			uindex_t t_out_offset = 0;
			for (uindex_t t_unit = 0; t_unit < t_unit_count; t_unit++)
			{
				// BMP characters are output unchanged, non-BMP requires surrogate pairs
				codepoint_t t_codepoint;
				t_codepoint = __OXTStringGetUTF32Unit(p_bytes, p_byte_count, t_unit * sizeof(uint32_t));
                
                if (p_encoding == kOXTStringEncodingUTF32BE)
                    t_codepoint = OXTSwapInt32BigToHost(t_codepoint);
                else if (p_encoding == kOXTStringEncodingUTF32LE)
                    t_codepoint = OXTSwapInt32LittleToHost(t_codepoint);
                
				if (t_codepoint < 0x10000)
				{
					t_buffer[t_out_offset] = unichar_t(t_codepoint);
					t_out_offset += 1;
				}
				else
				{
                    // Split to surrogate pairs
                    // SN-2015-07-03: [[ Bug 15571 ]] Creating a surrogate pair
                    //  makes the UTF-16 string longer.
                    if (!t_buffer . Extend(t_buffer . Size() + 1))
                        return false;
					unichar_t t_lead, t_trail;
					t_lead =  unichar_t((t_codepoint - 0x10000) >> 10) + 0xD800;
					t_trail = unichar_t((t_codepoint - 0x10000) & 0x3FF) + 0xDC00;
					t_buffer[t_out_offset] = t_lead;
					t_buffer[t_out_offset + 1] = t_trail;
					t_out_offset += 2;
				}
			}
			
			return OXTStringCreateWithChars(t_buffer.Ptr(), t_out_offset, r_string);
		}
#if !defined(__ISO_8859_1__)
        case kOXTStringEncodingISO8859_1:
            break;
#endif
#ifndef __WINDOWS__
        case kOXTStringEncodingWindows1252:
            break;
#endif
#if !defined(__MAC__)
        case kOXTStringEncodingMacRoman:
            break;
#endif
    }
    
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithBytesAndRelease(byte_t *p_bytes, uindex_t p_byte_count, OXTStringEncoding p_encoding, bool p_is_external_rep, OXTStringRef& r_string)
{
	if (p_byte_count == 0)
	{
		if (kOXTEmptyString != nil)
		{
			r_string = OXTValueRetain(kOXTEmptyString);
			free(p_bytes);
			return true;
		}
	}
	else
	{
		OXTAssert(nil != p_bytes);
	}

    OXTStringRef t_string;
    t_string = nil;
    
    switch (p_encoding)
    {
        case kOXTStringEncodingASCII:
        case kOXTStringEncodingNative:
            break;
        default:
            if (!OXTStringCreateWithBytes(p_bytes, p_byte_count, p_encoding, p_is_external_rep, t_string))
                return false;
            
            r_string = t_string;
            free(p_bytes);
            return true;
    }
    
    bool t_success;
    t_success = true;
    
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeString, t_string);
    
    // (A text has one character less than an uindex_t can say: __OXTStringNewChars)
    if (t_success && p_byte_count == UINDEX_MAX)
        t_success = OXTErrorThrowOutOfMemory();
    
    if (t_success)
        t_success = OXTMemoryReallocate(p_bytes, p_byte_count + 1, p_bytes);
    
    if (t_success)
    {
        p_bytes[p_byte_count] = '\0';
        t_string -> native_chars = p_bytes;
        t_string -> char_count = p_byte_count;
        r_string = t_string;
    }
    else
        OXTMemoryDelete(t_string);
    
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithChars(const unichar_t *p_chars, uindex_t p_char_count, OXTStringRef& r_string)
{
	if (p_char_count == 0)
	{
		if (kOXTEmptyString != nil)
		{
			r_string = OXTValueRetain(kOXTEmptyString);
			return true;
		}
	}
	else
	{
		OXTAssert(nil != p_chars);
	}
    
	bool t_success;
	t_success = true;

	__OXTString *self;
	self = nil;
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);

    bool t_not_native;
    t_not_native = false;
    
    if (t_success)
        t_success = __OXTStringNewChars(p_char_count, self -> native_chars);
    
    if (t_success)
    {
        uindex_t i;
        for(i = 0; i < p_char_count; i++)
            if (!OXTUnicodeCharMapToNative(p_chars[i], self -> native_chars[i]))
            {
                t_not_native = true;
                break;
            }
        
        if (t_not_native)
        {
            // (The two are one member: if there are no chars it is not to be
            // released again)
            OXTMemoryDeleteArray(self -> native_chars);
            self -> native_chars = nil;
            t_success = __OXTStringNewChars(p_char_count, self -> chars);
        }
    }

	if (t_success)
    {
        if (t_not_native)
        {
            OXTStrCharsMapFromUnicode(p_chars, p_char_count, self -> chars, self -> char_count);
            self -> flags |= kOXTStringFlagIsNotNative;
        }
        else
            self -> char_count = p_char_count;

        r_string = self;
	}
	else
	{
		if (self != nil)
            OXTMemoryDeleteArray(self -> chars);

		OXTMemoryDelete(self);
	}

	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithCharsAndRelease(unichar_t *p_chars, uindex_t p_char_count, OXTStringRef& r_string)
{
	OXTAssert(nil != p_chars);

    if (OXTStringCreateWithChars(p_chars, p_char_count, r_string))
    {
        free(p_chars);
        return true;
    }
    
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateUnicodeWithChars(const unichar_t *p_chars, uindex_t p_char_count, OXTStringRef& r_string)
{
    if (p_char_count == 0)
    {
        if (kOXTEmptyString != nil)
        {
            r_string = OXTValueRetain(kOXTEmptyString);
            return true;
        }
    }
    else
    {
        OXTAssert(nil != p_chars);
    }
    
    bool t_success;
    t_success = true;
    
    __OXTString *self;
    self = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);
    
    if (t_success)
        t_success = __OXTStringNewChars(p_char_count, self -> chars);
    
    if (t_success)
    {
        OXTStrCharsMapFromUnicode(p_chars, p_char_count, self -> chars, self -> char_count);
        self -> flags |= kOXTStringFlagIsNotNative;
        r_string = self;
    }
    else
    {
        if (self != nil)
            OXTMemoryDeleteArray(self -> chars);
        
        OXTMemoryDelete(self);
    }
    
    return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithWString(const unichar_t *p_wstring, OXTStringRef& r_string)
{
	OXTAssert(nil != p_wstring);

	uindex_t t_length;
	for(t_length = 0; p_wstring[t_length] != 0; t_length++)
		;

	return OXTStringCreateWithChars(p_wstring, t_length, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithWStringAndRelease(unichar_t* p_wstring, OXTStringRef& r_string)
{
	OXTAssert(nil != p_wstring);

	if (OXTStringCreateWithWString(p_wstring, r_string))
	{
		free(p_wstring);
		return true;
	}

	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithNativeChars(const char_t *p_chars, uindex_t p_char_count, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;

	if ((p_chars == nil || p_char_count == 0) && kOXTEmptyString != nil)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	OXTAssert(nil != p_chars);

	__OXTString *self;
	self = nil;
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);

	if (t_success)
		t_success = __OXTStringNewChars(p_char_count, self -> native_chars);

	if (t_success)
        OXTMemoryCopy(self -> native_chars, p_chars, p_char_count);
	else
	{
		if (self != nil)
			OXTMemoryDeleteArray(self -> native_chars);
		OXTMemoryDelete(self);
	}

    if (t_success)
    {
		self -> char_count = p_char_count;
        r_string = self;
    }
    
	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithNativeCharsAndRelease(char_t *p_chars, uindex_t p_char_count, OXTStringRef& r_string)
{
    return OXTStringCreateWithNativeCharBufferAndRelease(p_chars, p_char_count, p_char_count, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateWithNativeCharBufferAndRelease(char_t* p_chars, uindex_t p_char_count, uindex_t p_buffer_length, OXTStringRef& r_string)
{
	OXTAssert(nil != p_chars);

    bool t_success;
    t_success = true;
    
    if (p_char_count == 0 && kOXTEmptyString != nil)
    {
        r_string = OXTValueRetain(kOXTEmptyString);
        OXTMemoryDeallocate(p_chars);
        return true;
    }
    
    __OXTString *self;
    self = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);
    
    // (A text has one character less than an uindex_t can say: __OXTStringNewChars)
    if (t_success && p_char_count == UINDEX_MAX)
        t_success = OXTErrorThrowOutOfMemory();
    
    uindex_t t_capacity = p_buffer_length;
    if (t_success && t_capacity < p_char_count + 1)
    {
        t_capacity = p_char_count + 1;
        t_success = OXTMemoryReallocate(p_chars, t_capacity, p_chars);
    }

    if (t_success)
    {
        p_chars[p_char_count] = '\0';
        self -> native_chars = p_chars;
        self -> char_count = p_char_count;
        // OXT-Beyond: the capacity does not count the NUL's place. It was
        // counted here, so the NUL of a text that something was put after
        // could land behind the block.
        self -> capacity = t_capacity - 1;
        r_string = self;
    }
    else
        OXTMemoryDelete(self);
    
    return t_success;
}

static bool OXTStringCreateMutableUnicode(uindex_t p_initial_capacity, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;
    
	__OXTString *self;
	self = nil;
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);
    
	if (t_success)
    {
        self -> flags |= kOXTStringFlagIsNotNative;
		t_success = __OXTStringExpandAt(self, 0, p_initial_capacity);
    }
    
	if (t_success)
	{
		self -> flags |= kOXTStringFlagIsMutable;
		self->char_count = 0;
		r_string = self;
	}
	else
	{
		OXTValueRelease (self);
	}
    
	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTStringCreateMutable(uindex_t p_initial_capacity, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;

	__OXTString *self;
	self = nil;
	if (t_success)
		t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);

	if (t_success)
		t_success = __OXTStringExpandAt(self, 0, p_initial_capacity);

	if (t_success)
	{
		self -> flags |= kOXTStringFlagIsMutable;
		self->char_count = 0;
		r_string = self;
	}
	else
	{
		OXTValueRelease (self);
	}

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringEncode(OXTStringRef p_string, OXTStringEncoding p_encoding, bool p_is_external_rep, OXTDataRef& r_data)
{
	__OXTAssertIsString(p_string);

    byte_t *t_bytes;
    uindex_t t_byte_count;
    if (!OXTStringConvertToBytes(p_string, p_encoding, p_is_external_rep, t_bytes, t_byte_count))
        return false;
    
    if (!OXTDataCreateWithBytesAndRelease(t_bytes, t_byte_count, r_data))
    {
        free(t_bytes);
        return false;
    }

    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringEncodeAndRelease(OXTStringRef p_string, OXTStringEncoding p_encoding, bool p_is_external_rep, OXTDataRef& r_data)
{    
	__OXTAssertIsString(p_string);

    OXTDataRef t_data;
    
    if (!OXTStringEncode(p_string, p_encoding, p_is_external_rep, t_data))
        return false;
    
    OXTValueRelease(p_string);
    r_data = t_data;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringDecode(OXTDataRef p_data, OXTStringEncoding p_encoding, bool p_is_external_rep, OXTStringRef& r_string)
{
    return OXTStringCreateWithBytes(OXTDataGetBytePtr(p_data), OXTDataGetLength(p_data), p_encoding, p_is_external_rep, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringDecodeAndRelease(OXTDataRef p_data, OXTStringEncoding p_encoding, bool p_is_external_rep, OXTStringRef& r_string)
{
	__OXTAssertIsData(p_data);

    OXTStringRef t_string;
    
    if (!OXTStringDecode(p_data, p_encoding, p_is_external_rep, t_string))
        return false;
    
    OXTValueRelease(p_data);
    r_string = t_string;
    
    return true;
}

// SN-2015-07-27: [[ Bug 15379 ]] This function is only used for internal
//  purposes, when a LiveCode function parameter can be data - in which case
//  no char translation must occur between the bytes in the DataRef and the
//  Unicode string that the engine function takes (in OXTR_exec for instance)
bool OXTStringCreateUnicodeStringFromData(OXTDataRef p_data, bool p_is_external_rep, OXTStringRef& r_string)
{
	__OXTAssertIsData(p_data);
    OXTAssert(!p_is_external_rep);
    
    if (OXTDataIsEmpty(p_data))
    {
        r_string = OXTValueRetain(kOXTEmptyString);
        return true;
    }
    
    bool t_success;
    t_success = true;
    
    __OXTString *self;
    self = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);
    
    uint32_t t_byte_count;
    t_byte_count = OXTDataGetLength(p_data);
    
    const byte_t* t_bytes = OXTDataGetBytePtr(p_data);
    
    if (t_success)
        t_success = __OXTStringNewChars(t_byte_count, self -> chars);
    
    if (t_success)
    {
        uindex_t i;
        for(i = 0; i < t_byte_count; i++)
            self -> chars[i] = t_bytes[i];
    }
    
    if (t_success)
    {
        self -> flags |= kOXTStringFlagIsNotNative;
        self -> char_count = t_byte_count;
        
        r_string = self;
    }
    else
    {
        if (self != nil)
            OXTMemoryDeleteArray(self -> chars);
        
        OXTMemoryDelete(self);
    }
    
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringFormatV(OXTStringRef& r_string, const char *p_format, va_list p_args)
{
	OXTAssert(nil != p_format);

	OXTStringRef t_buffer;
	if (!OXTStringCreateMutable(0, t_buffer))
		return false;
	
	bool t_success;
	t_success = true;
	
	const char *t_format_ptr;
	t_format_ptr = p_format;
	while (t_success && *t_format_ptr != '\0')
	{
        const char *t_format_start_ptr, *t_format_end_ptr;
		t_format_start_ptr = t_format_end_ptr = t_format_ptr;
		
		bool t_has_range;
		t_has_range = false;
		
        // We need to track integer, floating-point and 'long double' argument
        // counts separately. The last group needs to be tracked individually as
        // it is passed in different registers on x86_64 to other floating-point
        // values.
        //
        // The integer types are themselves broken down by type, to ensure we
        // always use the correct type in the call to va_arg. We don't need to
        // track anything smaller than an int as the rules for '...' params say
        // that parameters are promoted to int/double.
        size_t t_int_arg_count = 0;
        size_t t_long_arg_count = 0;
        size_t t_llong_arg_count = 0;
        size_t t_ptr_arg_count = 0;
        size_t t_float_arg_count = 0;
        size_t t_ldouble_arg_count = 0;
        
        // Whether we are dealing with an OXTValueRef or not
        bool t_is_valueref = false;
        
        // Loop until we encounter something that can't be handled by the C
        // library (i.e a ValueRef formatting command) or reach the end of the
        // formatting string.
        while (!t_is_valueref && *t_format_ptr != '\0')
        {
            // Is this a formatting command?
            if (*t_format_ptr != '%')
            {
                // Not a formatting command; continue
                t_format_ptr++;
                t_format_end_ptr = t_format_ptr;
            }
            else
            {
                // Move past the '%' and begin processing the formatting command
                t_format_ptr++;
                
                // Skip any flag characters at the beginning of the format
                while (*t_format_ptr == '-'
                    || *t_format_ptr == '+'
                    || *t_format_ptr == ' '
                    || *t_format_ptr == '#'
                    || *t_format_ptr == '0')
                {
                    t_format_ptr++;
                }
                
                // Skip any width specifier that is present
                bool t_indirect_width = false;
                if (*t_format_ptr == '*')
                {
                    // Width will be specified via an argument of type int
                    t_int_arg_count++;
                    t_format_ptr++;
                    t_indirect_width = true;
                }
                else
                {
                    // Skip any digits specifying the width
                    while (isdigit(*t_format_ptr))
                        t_format_ptr++;
                }
                
                // Skip any precision specifier that is present
                bool t_indirect_precision = false;
                if (*t_format_ptr == '.')
                {
                    t_format_ptr++;
                    if (*t_format_ptr == '*')
                    {
                        // Precision will be specified via an argument of type int
                        t_int_arg_count++;
                        t_format_ptr++;
                        t_indirect_precision = true;
                    }
                    else
                    {
                        // Skip any digits specifying the precision
                        while (isdigit(*t_format_ptr))
                            t_format_ptr++;
                    }
                }
                
                // Process any size specifiers that are present
                size_t* t_type_count = NULL;
                switch (*t_format_ptr)
                {
                    case 'h':
                        // Char or short, depending on the number of 'h' chars
                        t_format_ptr++;
                        if (*t_format_ptr == 'h')
                            t_format_ptr++;
                        t_type_count = &t_int_arg_count;
                        break;
                    
                    case 'l':
                        // Long or long-long, depending on the number of 'l' chars
                        t_format_ptr++;
                        if (*t_format_ptr == 'l')
                        {
                            // Type is long-long
                            t_format_ptr++;
                            t_type_count = &t_llong_arg_count;
                        }
                        else
                        {
                            // Type is long
                            t_type_count = &t_long_arg_count;
                        }
                        break;
                        
                    case 'j':
                        // intmax_t or uintmax_t - these are aliases for long
                        // long on all of our suppoerted platforms.
                        t_format_ptr++;
                        t_type_count = &t_llong_arg_count;
                        break;
                        
                    case 'z':
                    case 't':
                        // size_t/ptrdiff_t - what's the underlying type?
                        t_format_ptr++;
                        if (sizeof(size_t) == sizeof(long long))
                            t_type_count = &t_llong_arg_count;
                        else if (sizeof(size_t) == sizeof(long))
                            t_type_count = &t_long_arg_count;
                        else /* if (sizeof(size_t) == sizeof(int)) */
                            t_type_count = &t_int_arg_count;
                        break;

                    case 'L':
                        // Long double
                        t_format_ptr++;
                        t_type_count = &t_ldouble_arg_count;
                        break;
                        
    #ifdef _WIN32
                    case 'I':
                        // MSVC-specific integer size specifiers
                        if (strncmp(t_format_ptr, "I64", 3))
                        {
                            t_type_count = &t_llong_arg_count;
                            t_format_ptr += 3;
                        }
                        else if (strncmp(t_format_ptr, "I32", 3))
                        {
                            t_type_count = &t_long_arg_count;
                            t_format_ptr += 3;
                        }
                        else
                        {
                            t_type_count = &t_int_arg_count;
                            t_format_ptr += 1;
                        }
    #endif
                        
                    default:
                        // Not a recognised size specifier. We'll resolve the
                        // type_count pointer depending on the formatting type.
                        t_type_count = NULL;
                        break;
                }
                
                // Process the formatting specifier
                switch (*t_format_ptr)
                {
                        case 'd':
                        case 'i':
                        case 'u':
                        case 'o':
                        case 'x':
                        case 'X':
                        case 'c':
                            // Integer type - default to int if not specified
                            if (t_type_count == NULL)
                                t_type_count = &t_int_arg_count;
                            break;
                        
                        case 'f':
                        case 'F':
                        case 'e':
                        case 'E':
                        case 'g':
                        case 'G':
                        case 'a':
                        case 'A':
                            // Floating-point type - default to double if not specified
                            if (t_type_count == NULL)
                                t_type_count = &t_float_arg_count;
                            break;
                        
                        case 's':
                        case 'p':
                            // Pointer types. The size is ignored.
                            t_type_count = &t_ptr_arg_count;
                            break;
                        
                        case '@':
                            // OXTValueRef formatting. The parameter is a pointer
                            // but we're not going to skip it - we'll actually
                            // consume it directly, so don't increase the arg
                            // count.
                            t_type_count = NULL;
                            t_is_valueref = true;
                        
                            // Same applies to any indirect width or precision
                            if (t_indirect_width)
                            {
                                t_int_arg_count--;
                                t_has_range = true;
                            }
                            if (t_indirect_precision)
                                t_int_arg_count--;
                            break;
                        
                        case '%':
                            // A literal '%' character
                            t_type_count = NULL;
                            break;
                        
                    // We explicitly don't support 'n' as a format
                    case 'n':
                    default:
                        // Oh dear. Something we didn't recognise!
                        OXTAssert(false);
                        t_success = false;
                        break;
                }
                
                // Skip the formatting specifier
                t_format_ptr++;
                
                // If this wasn't a valueref format, we can pass this formatting
                // command to the platforms string formatter.
                if (!t_is_valueref)
                    t_format_end_ptr = t_format_ptr;
                
                // Update the count
                if (t_success && t_type_count != NULL)
                    (*t_type_count)++;
            }
        }
		
        if (t_format_start_ptr != t_format_end_ptr)
        {
            char *t_format;
            size_t t_format_size;

            t_format_size = t_format_end_ptr - t_format_start_ptr;

            t_format = nil;
            t_success = OXTMemoryAllocate(t_format_size + 1, t_format);

            char_t *t_string;
            uindex_t t_size;
            t_string = nil;
			if (t_success)
            {
                memcpy(t_format, t_format_start_ptr, t_format_size);
				t_format[t_format_size] = '\0';
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
				t_success = OXTNativeCharsFormatV(t_string, t_size, t_format, p_args);
#else
                va_list t_args;
                va_copy(t_args, p_args);
				t_success = OXTNativeCharsFormatV(t_string, t_size, t_format, t_args);
                va_end(t_args);
#endif
			}
			
			if (t_success)
				t_success = OXTStringAppendNativeChars(t_buffer, t_string, t_size);

			if (t_success)
            {
                // We now need to skip the arguments in the var args list that
                // were consumed by the native formatting function.
                
                while (t_int_arg_count > 0)
				{
                    // Consume an integer argument
                    (void)va_arg(p_args, int);
                    t_int_arg_count--;
				}
                
                while (t_long_arg_count > 0)
                {
                    // Consume a long integer argument
                    (void)va_arg(p_args, long);
                    t_long_arg_count--;
                }
                
                while (t_llong_arg_count > 0)
                {
                    // Consume a long-long integer argument
                    (void)va_arg(p_args, long long);
                    t_llong_arg_count--;
                }
                
                while (t_ptr_arg_count > 0)
                {
                    // Consume a pointer argument
                    (void)va_arg(p_args, void*);
                    t_ptr_arg_count--;
                }
                
                while (t_float_arg_count > 0)
                {
                    // Consume a floating-point argument
                    (void)va_arg(p_args, double);
                    t_float_arg_count--;
                }
                
                while (t_ldouble_arg_count > 0)
                {
                    // Consome a long-double argument
                    (void)va_arg(p_args, long double);
                    t_ldouble_arg_count--;
                }
            }
					
            OXTMemoryDeallocate(t_string);
			OXTMemoryDeallocate(t_format);
		}
		
		if (t_success && t_is_valueref)
		{
			const OXTRange *t_range;
			if (t_has_range)
				t_range = va_arg(p_args, const OXTRange *);
			else
				t_range = nil;
				
			OXTValueRef t_value;
			t_value = va_arg(p_args, OXTValueRef);
			
			OXTAutoStringRef t_string;
			if (t_value == nullptr)
                t_string = OXTSTR("(null)");
            else if (OXTValueGetTypeCode(t_value) == kOXTValueTypeCodeString)
				t_string = (OXTStringRef)t_value;
            else
				t_success = OXTValueCopyDescription (t_value, &t_string);

			if (!t_success)
				break;

			if (t_range == nil)
				t_success = OXTStringAppend(t_buffer, *t_string);
			else
				t_success = OXTStringAppendSubstring(t_buffer, *t_string, *t_range);
		}
	}

	if (t_success)
		t_success = OXTStringCopyAndRelease(t_buffer, r_string);
    
    if (!t_success)
		OXTValueRelease (t_buffer);
	
	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTStringFormat(OXTStringRef& r_string, const char *p_format, ...)
{
	bool t_success;

	va_list t_args;
	va_start(t_args, p_format);
	t_success = OXTStringFormatV(r_string, p_format, t_args);
	va_end(t_args);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTStringCloneBuffer(OXTStringRef self, unichar_t*& chars, uindex_t& char_count)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
	// (OXT-Beyond: not OXTMemoryNewArray, which clears what the copy is about to
	// fill: with a long text that was half of the time)
	if (OXTMemoryAllocate((size_t(self -> char_count) + 1) * sizeof(unichar_t), chars))
	{
		OXTStrCharsMapFromUnicode(self -> chars, self -> char_count, chars, char_count);
		chars[char_count] = '\0';
        return true;
    }
    
    return false;
}

static bool __OXTStringCloneNativeBuffer(OXTStringRef self, char_t*& chars, uindex_t& char_count)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
	if (OXTMemoryAllocate(size_t(self -> char_count) + 1, chars))
	{
		OXTMemoryCopy(chars, self -> native_chars, self -> char_count);
        char_count = self -> char_count;
		chars[char_count] = '\0';
        return true;
    }
    
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringCopy(OXTStringRef self, OXTStringRef& r_new_string)
{
	__OXTAssertIsString(self);

	// If the string is immutable we can just bump the reference count.
	if (!OXTStringIsMutable(self))
	{
		r_new_string = self;
		OXTValueRetain(self);
		return true;
	}
    
    // If it is mutable and indirect then retain the referenced string
    if (__OXTStringIsIndirect(self))
    {
        r_new_string = OXTValueRetain(self -> string);
        return true;
    }

    // Otherwise make the mutable direct string immutable,
    // assign the new string as that, and make self indirect
    // referencing it.
    return __OXTStringCopyMutable(self, r_new_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringCopyAndRelease(OXTStringRef self, OXTStringRef& r_new_string)
{
	__OXTAssertIsString(self);

	// If the string is immutable we just pass it through (as we are releasing the string).
	if (!OXTStringIsMutable(self))
	{
		r_new_string = self;
		return true;
	}

    // If the string is indirect then retain its reference, and release
    if (__OXTStringIsIndirect(self))
    {
        r_new_string = OXTValueRetain(self -> string);
        OXTValueRelease(self);
        return true;
    }
    
	// If the reference count is one, then shrink the buffer and mark as immutable.
	if (self -> references == 1)
	{
        __OXTStringMakeImmutable(self);
        self -> flags &= ~kOXTStringFlagIsMutable;
        self -> capacity = 0;
		r_new_string = self;
		return true;
	}

	// Otherwise, make a new indirect string
    if (!__OXTStringMakeIndirect(self))
        return false;
    
    // Reduce reference count
    self -> references -= 1;
    
    // And return a copy of the string
    r_new_string = OXTValueRetain(self -> string);
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringMutableCopy(OXTStringRef self, OXTStringRef& r_new_string)
{
	__OXTAssertIsString(self);

	// If self is immutable, then the new mutable string will be indirect
	// referencing it.
    if (!OXTStringIsMutable(self))
        return __OXTStringCreateIndirect(self, r_new_string);

    // If the string is already indirect, we just create a new reference to its string
	if (__OXTStringIsIndirect(self))
		return __OXTStringCreateIndirect(self -> string, r_new_string);
    
    // If the string is mutable, we make it indirect and share
	// the indirect copy.
    if (!__OXTStringMakeIndirect(self))
        return false;
    
    return __OXTStringCreateIndirect(self -> string, r_new_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringMutableCopyAndRelease(OXTStringRef self, OXTStringRef& r_new_string)
{
	__OXTAssertIsString(self);

	// (A unique string is one that others may get at any time, so it can't be the
	// one that changes.)
	if (self -> references == 1 && !OXTValueIsUnique(self))
	{
		if (!OXTStringIsMutable(self))
        {
			self -> flags |= kOXTStringFlagIsMutable;
            //self -> capacity = self -> char_count;
        }
        
		r_new_string = self;
		return true;
	}
    
	if (!OXTStringMutableCopy(self, r_new_string))
		return false;
    
	self -> references -= 1;
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringCopySubstring(OXTStringRef self, OXTRange p_range, OXTStringRef& r_substring)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // Avoid copying in case the substring is actually the whole string
    if (p_range . offset == 0 && self -> char_count < p_range . length)
        return OXTStringCopy(self, r_substring);

	__OXTStringClampRange(self, p_range);
	
    if (__OXTStringIsNative(self))
        return OXTStringCreateWithNativeChars(self -> native_chars + p_range . offset, p_range . length, r_substring);
    
	OXTStringRef t_substring;
	if (!OXTStringCreateWithChars(self -> chars + p_range . offset, p_range . length, t_substring))
		return false;
	__OXTStringPassOnPlaces(self, p_range, t_substring);
	
	r_substring = t_substring;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringCopySubstringAndRelease(OXTStringRef self, OXTRange p_range, OXTStringRef& r_substring)
{
	if (OXTStringCopySubstring(self, p_range, r_substring))
	{
		OXTValueRelease(self);
		return true;
	}

	return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringMutableCopySubstring(OXTStringRef self, OXTRange p_range, OXTStringRef& r_new_string)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    __OXTStringClampRange(self, p_range);
    
	// Simply create a mutable string with enough initial capacity and then copy
	// in the other strings chars.
	// Notice the slight amount of anal-retentiveness here in the use of a
	// temporary - any 'r_' (out) parameter should never be updated until the end
	// of the method and then only if the method is succeeding.
	OXTStringRef t_new_string;
    
    if (__OXTStringIsNative(self))
    {
        if (!OXTStringCreateMutable(p_range . length + 1, t_new_string))
            return false;
        
        // Now copy across the chars (note we set the implicit NUL too, just to be
        // on the safe-side!).
        OXTMemoryCopy(t_new_string -> native_chars, self -> native_chars + p_range . offset, p_range . length);
        t_new_string -> native_chars[p_range . length] = '\0';
    }
    else
    {
        if (!OXTStringCreateMutableUnicode(p_range . length + 1, t_new_string))
            return false;
        
        OXTMemoryCopy(t_new_string -> chars, self -> chars + p_range . offset, p_range . length * sizeof(strchar_t));
        t_new_string -> chars[p_range . length] = '\0';
    }

	t_new_string -> char_count = p_range . length;
	__OXTStringPassOnPlaces(self, p_range, t_new_string);
    
	// Return the new string and success.
	r_new_string = t_new_string;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringMutableCopySubstringAndRelease(OXTStringRef self, OXTRange p_range, OXTStringRef& r_new_string)
{
	if (OXTStringMutableCopySubstring(self, p_range, r_new_string))
	{
		OXTValueRelease(self);
		return true;
	}
    
	return false;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringCopyReversed(OXTStringRef self, OXTStringRef& r_new_string)
{
    __OXTAssertIsString(self);

    if (OXTStringGetLength(self) < 2)
        return OXTStringCopy(self, r_new_string);

    /* Make a deep copy of the input string. */
    /* TODO[2017-03-29] This could be optimised by _not_ copying the
     * actual string buffer contents during the deep copy, but
     * reversing directly from the input string's internal buffer to
     * the result string's buffer. */
    OXTAutoStringRef t_result;
    if (!OXTStringMutableCopy(self, &t_result))
        return false;
    if (__OXTStringIsIndirect(*t_result))
        if (!__OXTStringResolveIndirect(*t_result))
            return false;

    if (__OXTStringIsNative(*t_result))
    {
        /* Native strings have one char_t per grapheme, so they can be
         * reversed in-place. */
        OXTInplaceReverse(t_result->native_chars, t_result->char_count);
    }
    else if (__OXTStringIsTrivial(*t_result))
    {
        /* Trivial strings have one unichar_t per grapheme, so they
         * can be reversed in-place. */
        OXTInplaceReverse(t_result->chars, t_result->char_count);
    }
    else
    {
        /* These strings have some potentially-unbounded number of
         * unichar_t codeunits items per grapheme.  In this case, we
         * reverse by iterating over the contents of the original
         * string, copying the graphemes into the new string. */
        OXTStringRef t_original = self;
        if (__OXTStringIsIndirect(t_original))
        {
            t_original = t_original->string;    
        }

        /* Start of the next grapheme to copy, in the input string */
        uindex_t t_from = 0;
        uindex_t t_length = t_original->char_count;

        while (t_from < t_length)
        {
            /* Find the end of the current grapheme */
            uindex_t t_grapheme_end =
                OXTStringGraphemeBreakIteratorAdvance(t_original, t_from);

            if (t_grapheme_end == kOXTLocaleBreakIteratorDone)
                t_grapheme_end = t_length;

            OXTAssert(t_grapheme_end <= t_length);

            OXTMemoryCopy(t_result->chars + t_length - t_grapheme_end,
                         t_original->chars + t_from,
                         (t_grapheme_end - t_from) * sizeof(*t_result->chars));

            t_from = t_grapheme_end;
        }
    }

    // OXT-Beyond: in the other order they may join, or be another number.
    __OXTStringChanged(*t_result, false, false, __OXTStringCanBeNative(*t_result));

    r_new_string = t_result.Take();
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringIsMutable(const OXTStringRef self)
{
	__OXTAssertIsString(self);

	return (self -> flags & kOXTStringFlagIsMutable) != 0;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
uindex_t OXTStringGetLength(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return __OXTStringGetLength(self);
}

OXT_DLLEXPORT_DEF
const unichar_t *OXTStringGetCharPtr(OXTStringRef self)
{
	__OXTAssertIsString(self);

	// OXT-Beyond: the empty string that everybody has stays as it is. From
	//   here on it was held as Unicode, and then bytes that a script put
	//   behind an empty variable were a text. (The text of a field is empty at
	//   first too, but its own: "the encoding" of the field says how it is held.)
	static const unichar_t kNoChars[1] = { 0 };
	if (self == kOXTEmptyString)
		return kNoChars;

    if (__OXTStringIsIndirect(self))
		if (!__OXTStringResolveIndirect(self))
			return nil;
    
	if (!__OXTStringUnnativize(self))
	{
		return nil;
	}

	return self -> chars;
}

OXT_DLLEXPORT_DEF
const char_t *OXTStringGetNativeCharPtr(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (OXTStringIsNative(self))
    {
        // AL-2014-07-25: [[ Bug 12672 ]] Ensure possibly indirect string is resolved before returning char ptr
        if (__OXTStringIsIndirect(self))
			if (!__OXTStringResolveIndirect(self))
				return nil;
        
        return self -> native_chars;
    }
    
    return nil;
}

OXT_DLLEXPORT_DEF
const char_t *OXTStringGetNativeCharPtrAndLength(OXTStringRef self, uindex_t& r_char_count)
{
	__OXTAssertIsString(self);

	if (__OXTStringNativize(self, r_char_count))
	{
		return self->native_chars;
	}
	else
	{
		return nil;
	}
}

OXT_DLLEXPORT_DEF
unichar_t OXTStringGetCharAtIndex(OXTStringRef self, uindex_t p_index)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;

    /* Allow trailing null character */
    OXTAssert(p_index <= OXTStringGetLength(self));

    if (__OXTStringIsNative(self))
        return OXTUnicodeCharMapFromNative(self -> native_chars[p_index]);
    
	return self -> chars[p_index];
}

OXT_DLLEXPORT_DEF
char_t OXTStringGetNativeCharAtIndex(OXTStringRef self, uindex_t p_index)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;

    /* Allow trailing null character */
    OXTAssert(p_index <= __OXTStringGetLength(self));

    if (__OXTStringIsNative(self))
        return self -> native_chars[p_index];
    
	char_t t_native_char;
	if (OXTUnicodeCharMapToNative(self -> chars[p_index], t_native_char))
		return t_native_char;
	return '?';
}

OXT_DLLEXPORT_DEF
codepoint_t OXTStringGetCodepointAtIndex(OXTStringRef self, uindex_t p_index)
{
	__OXTAssertIsString(self);
 
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    /* Allow trailing null character */
    OXTAssert(p_index <= OXTStringGetLength(self));
	
	// If the string is native, map the native encoded char to unicode and
	// return.
    if (__OXTStringIsNative(self))
    {
        char_t native_char = self -> native_chars[p_index];
        return OXTUnicodeCharMapFromNative(native_char);
    }
	
	// If the codeunit at the given index is a leading surrogate, and the next
	// one is a trailing surrogate then build the pair into a codepoint.
	if (OXTUnicodeCodepointIsLeadingSurrogate(self->chars[p_index]) &&
		OXTUnicodeCodepointIsTrailingSurrogate(self->chars[p_index+1]))
	{
		return OXTUnicodeSurrogatesToCodepoint(self->chars[p_index], self->chars[p_index+1]);
	}
	
	// The codeunit at the given index is not part of a (valid) surrogate pair.
	return self->chars[p_index];
}

OXT_DLLEXPORT_DEF
uindex_t OXTStringGetChars(OXTStringRef self, OXTRange p_range, unichar_t *p_chars)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
	uindex_t t_finish;
	t_finish = OXTMin(p_range . offset + p_range . length, self -> char_count);
	if (p_range . offset >= t_finish)
		return 0;
	
	uindex_t t_count;
	t_count = t_finish - p_range . offset;
	if (__OXTStringIsNative(self))
		OXTUnicodeCharsMapFromNative(self -> native_chars + p_range . offset, t_count, p_chars);
	else
		OXTMemoryCopy(p_chars, self -> chars + p_range . offset, t_count * sizeof(unichar_t));

	return t_count;
}

OXT_DLLEXPORT_DEF
uindex_t OXTStringGetNativeChars(OXTStringRef self, OXTRange p_range, char_t *p_chars)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
	uindex_t t_finish;
	t_finish = OXTMin(p_range . offset + p_range . length, self -> char_count);
	if (p_range . offset >= t_finish)
		return 0;
	
	uindex_t t_count;
	t_count = t_finish - p_range . offset;
	if (__OXTStringIsNative(self))
		OXTMemoryCopy(p_chars, self -> native_chars + p_range . offset, t_count);
	else
		OXTUnicodeCharsMapToNative(self -> chars + p_range . offset, t_count, p_chars, t_count, '?');

	return t_count;
}

OXT_DLLEXPORT_DEF
void OXTStringNativize(OXTStringRef self)
{
	__OXTAssertIsString(self);

	(void)__OXTStringNativize(self);
}

static bool __OXTStringConvertCopy(OXTStringRef p_string, bool p_to_unicode,
                                  OXTStringRef& r_copy)
{
	__OXTAssertIsString(p_string);

	if (OXTStringIsNative(p_string) ^ p_to_unicode)
		return OXTStringCopy(p_string, r_copy);

	OXTAutoStringRef t_string;
	if (!OXTStringMutableCopy(p_string, &t_string))
		return false;

	if (p_to_unicode)
	{
		if (!__OXTStringUnnativize(*t_string))
			return false;
	}
	else
	{
		if (!__OXTStringNativize(*t_string))
			return false;
	}

    __OXTStringMakeImmutable(*t_string);
    (*t_string) -> flags &= ~kOXTStringFlagIsMutable;

    return OXTStringCopy(*t_string, r_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringNativeCopy(OXTStringRef p_string, OXTStringRef& r_copy)
{
	return __OXTStringConvertCopy(p_string, false, r_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringUnicodeCopy(OXTStringRef p_string, OXTStringRef& r_copy)
{
	return __OXTStringConvertCopy(p_string, true, r_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringIsNative(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return __OXTStringIsNative(self);
}

OXT_DLLEXPORT_DEF
bool OXTStringCantBeEqualToNative(OXTStringRef self, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return __OXTStringCantBeEqualToNative(self, p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringCanBeNative(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // OXT-Beyond: looks at the string if it was changed since that was done
    return __OXTStringHasNativeCharsOnly(self);
}

// AL-2015-02-06: [[ Bug 14504 ]] Ensure 'basic' flag is checked against the direct string.
OXT_DLLEXPORT_DEF
bool OXTStringIsBasic(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return __OXTStringIsBasic(self);
}

// AL-2015-02-06: [[ Bug 14504 ]] Ensure 'trivial' flag is checked against the direct string.
OXT_DLLEXPORT_DEF
bool OXTStringIsTrivial(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return __OXTStringIsTrivial(self);
}

OXT_DLLEXPORT_DEF
bool OXTStringMapCodepointIndices(OXTStringRef self, OXTRange p_in_range, OXTRange &r_out_range)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    OXTAssert(self != nil);
    
    // OXT-Beyond: how many of the first chars are one unit each stays known, so that
    // the next question doesn't look at these again.
    uindex_t t_cp_counter = 0;
    if (!__OXTStringIsKnownToBeBasic(self))
        t_cp_counter = __OXTStringFindSimpleStart(self, p_in_range . offset);
    
    // Shortcut for strings containing only BMP characters
    if (__OXTStringIsKnownToBeBasic(self))
    {
        __OXTStringClampRange(self, p_in_range);
        r_out_range = p_in_range;
        return true;
    }
    
    uindex_t char_count = __OXTStringGetLength(self);
    // Scan through the string, counting the number of codepoints
    uindex_t t_codeunit_pos = t_cp_counter;
    OXTRange t_units = OXTRangeMake(t_codeunit_pos, 0);
    // OXT-Beyond: the range is in codepoints, so the walk counts codepoints
    // (t_cp_counter) to find where it starts and ends. It used to compare
    // the code unit position with the codepoint range, so once a surrogate
    // pair had gone by it stopped early: codepoint 3 of "a", an emoji and
    // "b" was empty, and a codepoint after a second emoji came out as half
    // of one. Up to the first surrogate pair the two counts are the same,
    // so a range that ends before one maps as it always did.
    while (t_codeunit_pos < char_count)
    {
        if (t_cp_counter >= p_in_range . offset &&
            t_cp_counter - p_in_range . offset >= p_in_range . length)
            break;

        // Is this a single code unit or a valid surrogate pair?
        uindex_t t_length;
        if (__OXTStringHasPairAt(self, t_codeunit_pos))
            t_length = 2;
        else
            t_length = 1;

        // Update the appropriate field of the output
        if (t_cp_counter < p_in_range . offset)
            t_units.offset += t_length;
        else
            t_units.length += t_length;

        ++t_cp_counter;
        t_codeunit_pos += t_length;
    }
    // A range that starts past the last codepoint is the empty range at the
    // end of the string (the walk has added every code unit to the offset).
    
    // All done
    r_out_range = t_units;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringUnmapCodepointIndices(OXTStringRef self, OXTRange p_in_range, OXTRange &r_out_range)
{    
	__OXTAssertIsString(self);
    
    // AL-2015-02-06: [[ Bug 14504 ]] Use direct string for checks here, as the flags are not set on the indirect string.
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // Check that the input indices are valid. (OXT-Beyond: a string with native
    // characters only takes any, and always has.)
    if (uint64_t(p_in_range . offset) + p_in_range . length > self -> char_count)
    {
        if (!__OXTStringHasNativeCharsOnly(self))
            return false;
        __OXTStringClampRange(self, p_in_range);
    }
    
    uindex_t t_end;
    t_end = p_in_range . offset + p_in_range . length;
    r_out_range = OXTRangeMake(__OXTStringCountCodepointsBetween(self, 0, p_in_range . offset),
                              __OXTStringCountCodepointsBetween(self, p_in_range . offset, t_end));
    return true;
}

bool OXTStringMapIndices(OXTStringRef self, OXTBreakIteratorType p_type, OXTLocaleRef p_locale, OXTRange p_in_range, OXTRange &r_out_range)
{
	__OXTAssertIsString(self);
	__OXTAssertIsLocale(p_locale);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // Create the appropriate break iterator
    OXTAutoCustomPointer<__OXTBreakIterator,OXTLocaleBreakIteratorRelease> t_iter;
    if (!OXTLocaleBreakIteratorCreate(p_locale, p_type, &t_iter))
        return false;
    
    // Set the iterator's text
    if (!OXTLocaleBreakIteratorSetText(*t_iter, self))
    {
        return false;
    }
    
    // Advance to the beginning of the specified range
    uindex_t t_start;
    t_start = OXTLocaleBreakIteratorNext(*t_iter, p_in_range.offset);
    
    if (t_start == kOXTLocaleBreakIteratorDone)
    {
        r_out_range = OXTRangeMake(OXTStringGetLength(self), 0);
        return true;
    }
    
    // Advance to the end of the specified range
    uindex_t t_end;
    t_end = OXTLocaleBreakIteratorNext(*t_iter, p_in_range.length);
    if (t_end == kOXTLocaleBreakIteratorDone)
        t_end = OXTStringGetLength(self);
    
    OXTRange t_units;
    t_units = OXTRangeMakeMinMax(t_start, t_end);
    
    // All done
    r_out_range = t_units;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringMapGraphemeIndices(OXTStringRef self, OXTRange p_grapheme_range, OXTRange &r_cu_range)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsKnownToBeTrivial(self))
    {
        __OXTStringClampRange(self, p_grapheme_range);
        r_cu_range = p_grapheme_range;
        return true;
    }
    
    // If there weren't enough graphemes, this is the 'empty' range at the end
    uindex_t t_end_char;
    t_end_char = p_grapheme_range . length > UINDEX_MAX - p_grapheme_range . offset ? UINDEX_MAX : p_grapheme_range . offset + p_grapheme_range . length;
    
    uindex_t t_start, t_end;
    t_start = __OXTStringFindChar(self, p_grapheme_range . offset);
    t_end = __OXTStringFindChar(self, t_end_char, p_grapheme_range . offset, t_start);
    
    r_cu_range = OXTRangeMakeMinMax(t_start, t_end);
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringCodepointIsWordPart(codepoint_t p_codepoint)
{
    return OXTUnicodeIsAlphabetic(p_codepoint) || OXTUnicodeIsDigit(p_codepoint);
}

OXT_DLLEXPORT_DEF
bool OXTStringMapTrueWordIndices(OXTStringRef self, OXTLocaleRef p_locale, OXTRange p_in_range, OXTRange &r_out_range)
{
	__OXTAssertIsString(self);
	__OXTAssertIsLocale(p_locale);
    
    // Create the appropriate break iterator
    OXTBreakIteratorRef t_iter;
    if (!OXTLocaleBreakIteratorCreate(p_locale, kOXTBreakIteratorTypeWord, t_iter))
        return false;
    
    // Set the iterator's text
    if (!OXTLocaleBreakIteratorSetText(t_iter, self))
    {
        OXTLocaleBreakIteratorRelease(t_iter);
        return false;
    }

    p_in_range . offset++;
    
    OXTRange t_word_range = OXTRangeMake(0, 0);
    bool t_found = false;
    // Advance to the beginning of the specified range
    while (p_in_range . offset-- && (t_found = OXTLocaleWordBreakIteratorAdvance(self, t_iter, t_word_range)))
        ;

    if (!t_found)
    {
        r_out_range = OXTRangeMake(OXTStringGetLength(self), 0);
		OXTLocaleBreakIteratorRelease (t_iter);
        return true;
    }
    
    // Advance to the end of the current word
    uindex_t t_start = t_word_range . offset;
    p_in_range . length--;
    
    // While more words are requested, find the end of the next word.
    while (p_in_range . length-- && OXTLocaleWordBreakIteratorAdvance(self, t_iter, t_word_range))
        ;
    
    OXTRange t_units;
    t_units = OXTRangeMakeMinMax(t_start, t_word_range . offset + t_word_range . length);
    
    // All done
    OXTLocaleBreakIteratorRelease(t_iter);
    r_out_range = t_units;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringMapSentenceIndices(OXTStringRef self, OXTLocaleRef p_locale, OXTRange p_in_range, OXTRange &r_out_range)
{
    return OXTStringMapIndices(self, kOXTBreakIteratorTypeSentence, p_locale, p_in_range, r_out_range);
}

bool OXTStringUnmapIndices(OXTStringRef self, OXTBreakIteratorType p_type, OXTLocaleRef p_locale, OXTRange p_in_range, OXTRange &r_out_range)
{
	__OXTAssertIsString(self);
	__OXTAssertIsLocale(p_locale);
    
    // Check that the input range is valid
    if (p_in_range.offset + p_in_range.length > OXTStringGetLength(self))
        return false;
    
    // Create a break iterator of the appropriate type
    OXTAutoCustomPointer<__OXTBreakIterator, OXTLocaleBreakIteratorRelease> t_iter;
    if (!OXTLocaleBreakIteratorCreate(p_locale, p_type, &t_iter))
        return false;
    
    // Set the iterator's text
    if (!OXTLocaleBreakIteratorSetText(*t_iter, self))
    {
        return false;
    }
    
    // Count how many of the given unit it takes to reach or exceed the offset
    uindex_t t_start, t_offset;
    t_start = 0;
    t_offset = 0;
    while (t_offset < p_in_range.offset)
    {
        if (OXTLocaleBreakIteratorIsBoundary(*t_iter, t_offset++))
            t_start++;
        
        if (t_offset >= OXTStringGetLength(self))
        {
            r_out_range = OXTRangeMake(t_offset, 0);
            return true;
        }
    }
    
    // Count how many more it takes to accomodate all the code units
    uindex_t t_end;
    t_end = 0;
    while (t_offset < p_in_range.offset + p_in_range.length)
    {
        if (OXTLocaleBreakIteratorIsBoundary(*t_iter, t_offset++))
            t_end++;
        
        if (t_offset >= OXTStringGetLength(self))
            break;
    }
    
    OXTRange t_units;
    t_units = OXTRangeMake(t_start, t_end);
    
    // All done
    r_out_range = t_units;
    return true;
}

static bool __OXTStringFetchCodepointBefore(OXTStringRef self, uindex_t& x_index, codepoint_t& r_cp)
{
    __OXTAssertIsString(self);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (x_index > self -> char_count)
        return false;
    
    if (x_index == 0)
        return false;
    
    if (x_index > 1 && __OXTStringHasPairAt(self, x_index - 2))
    {
        r_cp = OXTStringSurrogatesToCodepoint(self -> chars[x_index - 2],
                                             self -> chars[x_index - 1]);
        x_index -= 2;
        return true;
    }
    
    r_cp = self -> chars[--x_index];
    return true;
}

static bool __OXTStringFetchCodepointAfter(OXTStringRef self, uindex_t& x_index, codepoint_t& r_cp)
{
    __OXTAssertIsString(self);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
        
    if (x_index >= self -> char_count)
        return false;
    
    if (__OXTStringHasPairAt(self, x_index))
    {
        r_cp = OXTStringSurrogatesToCodepoint(self -> chars[x_index],
                                             self -> chars[x_index + 1]);
        x_index += 2;
        return true;
    }
    
    r_cp = self -> chars[x_index++];
    return true;
}

// OXT-Beyond: whether there is a char boundary between p_left (the codepoint
// that ends at it) and p_right (the one that starts there). The pair rule
// (OXTUnicodeIsGraphemeClusterBoundary) is all of the old rules; the current
// ones (foundation-unicode.cpp says which, and why) also need what comes
// before p_left: p_ri_run, the regional indicators that end with p_left
// (an odd number of them before a regional indicator joins it to a flag,
// an even number is a boundary; LiveCode joined any number into one char),
// and p_pictograph_before, whether a pictograph and its extenders come
// just before p_left when p_left is a joiner (the joiner then joins the
// pictograph after it to them: a ZWJ sequence is one char).
static bool __OXTStringIsGraphemeBoundaryGiven(codepoint_t p_left, codepoint_t p_right, uindex_t p_ri_run, bool p_pictograph_before)
{
    if (OXTUnicodeGetLegacyGraphemeBreaks())
        return OXTUnicodeIsGraphemeClusterBoundary(p_left, p_right);

    // GB12, GB13: regional indicators pair up
    if (OXTUnicodeIsRegionalIndicator(p_left) && OXTUnicodeIsRegionalIndicator(p_right))
        return (p_ri_run % 2) == 0;

    // GB11: ExtPict Extend* ZWJ x ExtPict
    if (p_pictograph_before && OXTUnicodeIsZeroWidthJoiner(p_left) &&
        OXTUnicodeIsExtendedPictographic(p_right))
        return false;

    return OXTUnicodeIsGraphemeClusterBoundary(p_left, p_right);
}

// The same at p_index of self, with what comes before found by looking back
// from it: for a boundary asked about on its own (the cursor going back, a
// boundary test). Going forward keeps it as it goes instead.
static bool __OXTStringIsGraphemeBoundaryInContext(OXTStringRef self, uindex_t p_index, codepoint_t p_left, codepoint_t p_right)
{
    if (OXTUnicodeGetLegacyGraphemeBreaks())
        return OXTUnicodeIsGraphemeClusterBoundary(p_left, p_right);

    uindex_t t_ri_run = 0;
    bool t_pictograph_before = false;
    codepoint_t t_codepoint;

    if (OXTUnicodeIsRegionalIndicator(p_left) && OXTUnicodeIsRegionalIndicator(p_right))
    {
        uindex_t t_at = p_index;
        while (__OXTStringFetchCodepointBefore(self, t_at, t_codepoint) &&
               OXTUnicodeIsRegionalIndicator(t_codepoint))
            t_ri_run++;
    }
    else if (OXTUnicodeIsZeroWidthJoiner(p_left) && OXTUnicodeIsExtendedPictographic(p_right))
    {
        uindex_t t_at = p_index;
        // the joiner itself, then what is before it
        if (__OXTStringFetchCodepointBefore(self, t_at, t_codepoint))
        {
            while (__OXTStringFetchCodepointBefore(self, t_at, t_codepoint))
            {
                if (OXTUnicodeIsGraphemeExtend(t_codepoint))
                    continue;
                t_pictograph_before = OXTUnicodeIsExtendedPictographic(t_codepoint);
                break;
            }
        }
    }

    return __OXTStringIsGraphemeBoundaryGiven(p_left, p_right, t_ri_run, t_pictograph_before);
}

uindex_t OXTStringGraphemeBreakIteratorAdvance(OXTStringRef self, uindex_t p_from)
{
    __OXTAssertIsString(self);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsKnownToBeTrivial(self))
    {
        if (p_from + 1 < self -> char_count)
            return p_from + 1;
        else
            return kOXTLocaleBreakIteratorDone;
    }
    
    // OXT-Beyond: (what is found out from the start on is kept)
    uindex_t t_known_start;
    t_known_start = __OXTStringGetKnownStart(self);
    if (p_from < t_known_start ||
        (p_from == t_known_start && __OXTStringFindSimpleStart(self, p_from + 1) > p_from) ||
        __OXTStringIsPlainBoundaryBehind(self, p_from))
        return p_from + 1;
    
    codepoint_t t_left_codepoint, t_right_codepoint;
    
    uindex_t t_next;
    t_next = p_from;
    
    // OXT-Beyond: what the current rules need from before the pair, kept
    // going forward from p_from, which is the start of a char: no flag or
    // ZWJ sequence runs across a boundary. (Looking back from each pair
    // instead made a long run of flags take time growing with its square.)
    uindex_t t_ri_run = 0;
    bool t_pictograph = false;

    uindex_t t_dummy;
    for (;;)
    {
        // Resolve the next two codepoints
        if (!__OXTStringFetchCodepointAfter(self, t_next, t_left_codepoint))
            return kOXTLocaleBreakIteratorDone;
        
        t_dummy = t_next;
        if (!__OXTStringFetchCodepointAfter(self, t_dummy, t_right_codepoint))
            return kOXTLocaleBreakIteratorDone;

        // the regional indicators that end with the left codepoint, and
        // whether a pictograph and its extenders come before a joiner
        bool t_pictograph_before = false;
        if (OXTUnicodeIsRegionalIndicator(t_left_codepoint))
            t_ri_run++;
        else
            t_ri_run = 0;
        if (OXTUnicodeIsExtendedPictographic(t_left_codepoint))
            t_pictograph = true;
        else if (OXTUnicodeIsZeroWidthJoiner(t_left_codepoint))
        {
            t_pictograph_before = t_pictograph;
            t_pictograph = false;
        }
        else if (!OXTUnicodeIsGraphemeExtend(t_left_codepoint))
            t_pictograph = false;

        if (__OXTStringIsGraphemeBoundaryGiven(t_left_codepoint, t_right_codepoint, t_ri_run, t_pictograph_before))
            break;
    }
    
    if (t_next >= self -> char_count)
        return kOXTLocaleBreakIteratorDone;
    
    // This was a grapheme boundary, so t_next is the offset of the next
    // grapheme
    return t_next;
}

uindex_t OXTStringGraphemeBreakIteratorRetreat(OXTStringRef self, uindex_t p_from)
{
    __OXTAssertIsString(self);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;

    if (__OXTStringIsKnownToBeTrivial(self))
    {
        if (p_from > 0)
            return p_from - 1;
        else
            return kOXTLocaleBreakIteratorDone;
    }
    
    if (p_from > 1 &&
        (p_from - 1 <= __OXTStringGetKnownStart(self) ||
         __OXTStringIsPlainBoundaryBehind(self, p_from - 2)))
        return p_from - 1;
    
    codepoint_t t_left_codepoint, t_right_codepoint;
    
    uindex_t t_previous;
    t_previous = p_from;
    
    uindex_t t_dummy;
    for (;;)
    {
        // Resolve the next two codepoints
        if (!__OXTStringFetchCodepointBefore(self, t_previous, t_right_codepoint))
            return kOXTLocaleBreakIteratorDone;
        
        t_dummy = t_previous;
        if (!__OXTStringFetchCodepointBefore(self, t_dummy, t_left_codepoint))
            return kOXTLocaleBreakIteratorDone;

        if (__OXTStringIsGraphemeBoundaryInContext(self, t_previous, t_left_codepoint, t_right_codepoint))
            break;
    }
    
    if (t_previous == 0)
        return kOXTLocaleBreakIteratorDone;
    
    // This was a grapheme boundary, so t_next is the offset of the next
    // grapheme
    return t_previous;
}


OXT_DLLEXPORT_DEF
bool OXTStringUnmapGraphemeIndices(OXTStringRef self, OXTRange p_cu_range, OXTRange &r_char_range)
{    
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    __OXTStringClampRange(self, p_cu_range);
    
    if (__OXTStringIsKnownToBeTrivial(self))
    {
        r_char_range = p_cu_range;
        return true;
    }
    
    uindex_t t_end;
    t_end = p_cu_range . offset + p_cu_range . length;
    r_char_range = OXTRangeMake(__OXTStringCountCharsBetween(self, 0, p_cu_range . offset),
                               __OXTStringCountCharsBetween(self, p_cu_range . offset, t_end));
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringUnmapTrueWordIndices(OXTStringRef self, OXTLocaleRef p_locale, OXTRange p_in_range, OXTRange &r_out_range)
{
	__OXTAssertIsString(self);
	__OXTAssertIsLocale(p_locale);

	if (__OXTStringIsIndirect(self))
		self = self->string;
    
    // Check that the input range is valid
	if (p_in_range.offset + p_in_range.length > __OXTStringGetLength(self))
        return false;
    
    // Create a break iterator of the appropriate type
    OXTBreakIteratorRef t_iter;
    if (!OXTLocaleBreakIteratorCreate(p_locale, kOXTBreakIteratorTypeWord, t_iter))
        return false;
    
    // Set the iterator's text
    if (!OXTLocaleBreakIteratorSetText(t_iter, self))
    {
        OXTLocaleBreakIteratorRelease(t_iter);
        return false;
    }
    
    // Count how many words it takes to reach or exceed the offset
    uindex_t t_start, t_left_break, t_right_break;
    t_start = 0;
    t_right_break = 0;
    t_left_break = 0;
    while (t_right_break < p_in_range.offset)
    {
        t_right_break++;
        if (OXTLocaleBreakIteratorIsBoundary(t_iter, t_right_break))
        {
            // if the intervening chars contain a letter or number then it was a valid 'word'
			while (t_left_break < t_right_break)
			{
				codepoint_t t_cp =
					OXTStringGetCodepointAtIndex(self, t_left_break);
				
				if (OXTStringCodepointIsWordPart(t_cp))
					break;
				
				t_left_break++;
				if (t_cp > UNICHAR_MAX)
					t_left_break++;
			}
            
            if (t_left_break < t_right_break)
                t_start++;
            t_left_break = t_right_break;
        }

        if (t_right_break >= __OXTStringGetLength(self))
        {
            r_out_range = OXTRangeMake(t_right_break, 0);
			OXTLocaleBreakIteratorRelease (t_iter);
            return true;
        }
    }
    
    // Count how many more it takes to accomodate all the code units
    uindex_t t_end;
    t_end = 0;
    while (t_right_break < p_in_range.offset + p_in_range.length)
    {
        t_right_break++;
        if (OXTLocaleBreakIteratorIsBoundary(t_iter, t_right_break))
        {
            // if the intervening chars contain a letter or number then it was a valid 'word'
            while (t_left_break < t_right_break)
            {
				// NB: GetCodepointAtIndex takes a code-unit index
				codepoint_t t_cp =
					OXTStringGetCodepointAtIndex(self, t_left_break);
                if (OXTStringCodepointIsWordPart(t_cp))
                    break;
				
				// If the char is in the SMP, it is two codeunits long.
				t_left_break += OXTUnicodeCodepointGetCodeunitLength(t_cp);
            }
            
            if (t_left_break < t_right_break)
                t_end++;
            t_left_break = t_right_break;
        }
        
        if (t_right_break >= __OXTStringGetLength(self))
            break;
    }
    
    OXTRange t_units;
    t_units = OXTRangeMake(t_start, t_end);
    
    // All done
    OXTLocaleBreakIteratorRelease(t_iter);
    r_out_range = t_units;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringUnmapSentenceIndices(OXTStringRef self, OXTLocaleRef p_locale, OXTRange p_in_range, OXTRange &r_out_range)
{
    return OXTStringUnmapIndices(self, kOXTBreakIteratorTypeSentence, p_locale, p_in_range, r_out_range);
}

// OXT-Beyond: a range that goes past the end of the string stays what it is if the
// string has native characters only, and ends with the string if not. So it always was,
// and field.cpp counts the end of a paragraph with it.
static bool __OXTStringTakesAnyRange(OXTStringRef self, OXTRange p_range)
{
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return uint64_t(p_range . offset) + p_range . length > self -> char_count &&
           __OXTStringHasNativeCharsOnly(self);
}

extern OXTLocaleRef kOXTLocaleBasic;
OXT_DLLEXPORT_DEF
bool OXTStringMapIndices(OXTStringRef self, OXTCharChunkType p_type, OXTRange p_char_range, OXTRange &r_cu_range)
{
	__OXTAssertIsString(self);

    if (p_type == kOXTCharChunkTypeCodeunit || __OXTStringTakesAnyRange(self, p_char_range))
    {
        r_cu_range = p_char_range;
        return true;
    }
    
    if (p_type == kOXTCharChunkTypeCodepoint)
        return OXTStringMapCodepointIndices(self, p_char_range, r_cu_range);
    
    return OXTStringMapGraphemeIndices(self, p_char_range, r_cu_range);
}

OXT_DLLEXPORT_DEF
bool OXTStringUnmapIndices(OXTStringRef self, OXTCharChunkType p_type, OXTRange p_cu_range, OXTRange &r_char_range)
{
	__OXTAssertIsString(self);

    if (p_type == kOXTCharChunkTypeCodeunit || __OXTStringTakesAnyRange(self, p_cu_range))
    {
        r_char_range = p_cu_range;
        return true;
    }
    
    if (p_type == kOXTCharChunkTypeCodepoint)
        return OXTStringUnmapCodepointIndices(self, p_cu_range, r_char_range);
    
    return OXTStringUnmapGraphemeIndices(self, p_cu_range, r_char_range);
}

OXT_DLLEXPORT_DEF
uindex_t OXTStringCountChars(OXTStringRef self, OXTCharChunkType p_type, OXTRange p_cu_range)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    __OXTStringClampRange(self, p_cu_range);
    if (p_type == kOXTCharChunkTypeCodeunit || __OXTStringIsKnownToBeTrivial(self))
        return p_cu_range . length;
    
    uindex_t t_end;
    t_end = p_cu_range . offset + p_cu_range . length;
    if (p_type == kOXTCharChunkTypeCodepoint)
        return __OXTStringCountCodepointsBetween(self, p_cu_range . offset, t_end);
    
    return __OXTStringCountCharsBetween(self, p_cu_range . offset, t_end);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringConvertToBytes(OXTStringRef self, OXTStringEncoding p_encoding, bool p_is_external_rep, byte_t*& r_bytes, uindex_t& r_byte_count)
{
	__OXTAssertIsString(self);
    OXTAssert(!p_is_external_rep);
    
    // OXT-Beyond: more bytes than an uindex_t can say can't be given. The count of
    // them came out as a small number, and the rest of the text was left out.
    uindex_t t_unit_size;
    t_unit_size = p_encoding == kOXTStringEncodingUTF16 ||
                  p_encoding == kOXTStringEncodingUTF16LE ||
                  p_encoding == kOXTStringEncodingUTF16BE ? sizeof(unichar_t) :
                  p_encoding == kOXTStringEncodingUTF32 ||
                  p_encoding == kOXTStringEncodingUTF32LE ||
                  p_encoding == kOXTStringEncodingUTF32BE ? sizeof(uint32_t) : sizeof(char_t);
    if (OXTStringGetLength(self) > UINDEX_MAX / t_unit_size)
        return OXTErrorThrowOutOfMemory();
    
    switch(p_encoding)
    {
    // [[ Bug 12204 ]] textEncode ASCII support is actually native
    case kOXTStringEncodingASCII:
        return OXTStringConvertToAscii(self, (char_t*&)r_bytes, r_byte_count);
    case kOXTStringEncodingNative:
        return OXTStringConvertToNative(self, (char_t*&)r_bytes, r_byte_count);
    case kOXTStringEncodingUTF16:
        {
            uindex_t t_char_count;
            if (OXTStringConvertToUnicode(self, (unichar_t*&)r_bytes, t_char_count))
            {
                r_byte_count = t_char_count * sizeof(unichar_t);
                return true;
            }
            return false;
        }
    // AL-2014-31-03: [[ Bug 12067 ]] Implement conversion to big endian bytes.
    case kOXTStringEncodingUTF16LE:
    case kOXTStringEncodingUTF16BE:
        {
            uindex_t t_char_count;
            unichar_t * t_bytes;
            if (!OXTStringConvertToUnicode(self, t_bytes, t_char_count))
                return false;

            if ((p_encoding == kOXTStringEncodingUTF16BE &&
                 kOXTByteOrderHost != kOXTByteOrderBigEndian) ||
                (p_encoding == kOXTStringEncodingUTF16LE &&
                 kOXTByteOrderHost != kOXTByteOrderLittleEndian))
            {
                for (uindex_t i = 0; i < t_char_count; ++i)
                {
                    t_bytes[i] = OXTSwapInt(t_bytes[i]);
                }
            }

            r_bytes = reinterpret_cast<byte_t*>(t_bytes);
            r_byte_count = t_char_count * sizeof(*t_bytes);
            return true;
        }
    case kOXTStringEncodingUTF8:
        return OXTStringConvertToUTF8(self, (char*&)r_bytes, r_byte_count);
    case kOXTStringEncodingUTF32:
        {
            uindex_t t_char_count;
            uint32_t *t_codepoints;
            if (OXTStringConvertToUTF32(self, t_codepoints, t_char_count))
            {
                r_bytes = (byte_t*) t_codepoints;
                r_byte_count = t_char_count * sizeof(uint32_t);
                return true;
            }
        }
        break;            
    case kOXTStringEncodingUTF32BE:
    case kOXTStringEncodingUTF32LE:
        {
            uindex_t t_char_count;
            uint32_t* t_codepoints;
            
            if (OXTStringConvertToUTF32(self, t_codepoints, t_char_count))
            {
                for (uinteger_t i = 0 ; i < t_char_count ; ++i)
                {
                    if (p_encoding == kOXTStringEncodingUTF32BE)
                        t_codepoints[i] = OXTSwapInt32HostToBig(t_codepoints[i]);
                    else
                        t_codepoints[i] = OXTSwapInt32HostToLittle(t_codepoints[i]);
                }
                
                r_bytes = (byte_t*)t_codepoints;
                r_byte_count = t_char_count * sizeof(uint32_t);
                return true;
            }
        }
        break;
#if !defined(__ISO_8859_1__)
    case kOXTStringEncodingISO8859_1:
        break;
#endif
#ifndef __WINDOWS__
    case kOXTStringEncodingWindows1252:
        break;
#endif
#if !defined(__MAC__)
    case kOXTStringEncodingMacRoman:
        break;
#endif
    }
    
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToAscii(OXTStringRef self, char_t *&r_chars, uindex_t& r_char_count)
{
	__OXTAssertIsString(self);

    // Get the native chars, but excludes any char belonging to the extended part of the ASCII -
    char_t *t_chars;
    uindex_t t_char_count = OXTStringGetLength(self);
    if (!OXTMemoryNewArray(t_char_count + 1, t_chars))
        return false;
    
    t_char_count = OXTStringGetNativeChars(self, OXTRangeMake(0, t_char_count), t_chars);
    
    for (uindex_t i = 0; i < t_char_count; ++i)
    {
        if (t_chars[i] > 127)
            t_chars[i] = '?';
    }
    
    r_chars = t_chars;
    r_char_count = t_char_count;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToUnicode(OXTStringRef self, unichar_t*& r_chars, uindex_t& r_char_count)
{
	__OXTAssertIsString(self);

	// Allocate an array of chars one bigger than needed. As the allocated array
	// is filled with zeros, this will naturally NUL terminate the string.
	unichar_t *t_chars;
	if (!OXTMemoryNewArray(OXTStringGetLength(self) + 1, t_chars))
		return false;

	r_char_count = OXTStringGetChars(self, OXTRangeMake(0, OXTStringGetLength(self)), t_chars);
	r_chars = t_chars;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringNormalizeAndConvertToNative(OXTStringRef string, char_t*& r_chars, uindex_t& r_char_count)
{
	__OXTAssertIsString(string);

    OXTAutoStringRef t_normalized;
    if (!OXTStringNormalizedCopyNFC(string, &t_normalized))
        return false;
    
    return OXTStringConvertToNative(*t_normalized, r_chars, r_char_count);
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToNative(OXTStringRef self, char_t*& r_chars, uindex_t& r_char_count)
{
	__OXTAssertIsString(self);

	// Allocate an array of chars one byte bigger than needed. As the allocated array
	// is filled with zeros, this will naturally NUL terminate the string.
	char_t *t_chars;
	if (!OXTMemoryNewArray(OXTStringGetLength(self) + 1, t_chars))
		return false;

	r_char_count = OXTStringGetNativeChars(self, OXTRangeMake(0, OXTStringGetLength(self)), t_chars);
	r_chars = t_chars;
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringNormalizeAndConvertToCString(OXTStringRef string, char*& r_cstring)
{
	__OXTAssertIsString(string);

    OXTAutoStringRef t_normalized;
    if (!OXTStringNormalizedCopyNFC(string, &t_normalized))
        return false;
    
    return OXTStringConvertToCString(*t_normalized, r_cstring);
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToCString(OXTStringRef p_string, char*& r_cstring)
{
	__OXTAssertIsString(p_string);

    uindex_t t_length;
    t_length = OXTStringGetLength(p_string);
    if (!OXTMemoryNewArray(t_length + 1, r_cstring))
        return false;
    
    OXTStringGetNativeChars(p_string, OXTRangeMake(0, t_length), (char_t*)r_cstring);
    r_cstring[t_length] = '\0';
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToWString(OXTStringRef p_string, unichar_t*& r_wstring)
{
	__OXTAssertIsString(p_string);

    uindex_t t_length;
    t_length = OXTStringGetLength(p_string);
    if (!OXTMemoryNewArray(t_length + 1, r_wstring))
        return false;
    
    OXTStringGetChars(p_string, OXTRangeMake(0, t_length), r_wstring);
    r_wstring[t_length] = '\0';
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToUTF8String(OXTStringRef p_string, char*& r_utf8string)
{
	__OXTAssertIsString(p_string);

	uindex_t length_is_ignored;
	return OXTStringConvertToUTF8(p_string, r_utf8string, length_is_ignored);
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToUTF8(OXTStringRef p_string, char*& r_utf8string, uindex_t& r_utf8_chars)
{
	__OXTAssertIsString(p_string);

	__OXTString *t_self;
	t_self = __OXTStringIsIndirect(p_string) ? p_string -> string : p_string;
	if (__OXTStringIsNative(t_self) && __OXTStringHasOnlyASCII(t_self -> native_chars, t_self -> char_count))
	{
		char *t_copy;
		t_copy = nil;
		if (!__OXTStringNewChars(t_self -> char_count, t_copy))
			return false;
		OXTMemoryCopy(t_copy, t_self -> native_chars, t_self -> char_count);
		r_utf8string = t_copy;
		r_utf8_chars = t_self -> char_count;
		return true;
	}

	// Allocate an array of chars one byte bigger than needed. As the allocated array
	// is filled with zeros, this will naturally NUL terminate the string.
    uindex_t t_length;
    size_t t_byte_count;
    unichar_t* t_unichars;
	t_length = OXTStringGetLength(p_string);
    
    if (!OXTMemoryNewArray(t_length + 1, t_unichars))
        return false;
    
    uindex_t t_char_count = OXTStringGetChars(p_string, OXTRangeMake(0, t_length), t_unichars);
    
    t_byte_count = OXTUnicodeCharsMapToUTF8(t_unichars, t_char_count, nil, 0);
    
    // (A character can be three bytes)
    if (!(t_byte_count < UINDEX_MAX ? __OXTStringNewChars(uindex_t(t_byte_count), r_utf8string) :
                                      OXTErrorThrowOutOfMemory()))
	{
		OXTMemoryDeleteArray (t_unichars);
        return false;
	}
    
    OXTUnicodeCharsMapToUTF8(t_unichars, t_char_count, (byte_t*)r_utf8string, t_byte_count);
	r_utf8_chars = uindex_t(t_byte_count);
    
    // Delete temporary unichar_t array
    OXTMemoryDeleteArray(t_unichars);
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringConvertToUTF32(OXTStringRef self, uint32_t *&r_codepoints, uinteger_t &r_char_count)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // There are never more codepoints than codeunits. (One more is for the zero
    // after the last one.)
    OXTAutoArray<uint32_t> t_codepoints;
    if (!t_codepoints . New(self -> char_count + 1))
        return false;
    
    uindex_t t_codepoint_count;
    t_codepoint_count = 0;
    if (__OXTStringIsNative(self))
    {
        // A native character is always one codepoint.
        for (uindex_t i = 0; i < self -> char_count; ++i)
        {
            char_t t_char;
            t_char = self -> native_chars[i];
            t_codepoints[i] = t_char < 0x80 ? t_char : OXTUnicodeCharMapFromNative(t_char);
        }
        t_codepoint_count = self -> char_count;
    }
    else
    {
        for (uindex_t i = 0; i < self -> char_count; ++i)
        {
            codepoint_t t_codepoint;
            t_codepoint = self -> chars[i];
            
            // The two halves of a surrogate pair are one codepoint. A first half
            // that another character follows is an error, as a pair may have been
            // broken; as the last character of the text it stays as it is.
            if (t_codepoint >= 0xD800 && t_codepoint < 0xDC00 &&
                i + 1 < self -> char_count)
            {
                if (self -> chars[i + 1] < 0xDC00 || self -> chars[i + 1] >= 0xE000)
                    return false;
                
                t_codepoint = OXTUnicodeSurrogatesToCodepoint(self -> chars[i], self -> chars[i + 1]);
                ++i;
            }
            
            t_codepoints[t_codepoint_count++] = t_codepoint;
        }
    }
    
    // SN-2015-07-03: [[ Bug 15571 ]] The NULL codepoint is not amongst the
    //  char count.
    t_codepoints . Shrink(t_codepoint_count + 1);
    t_codepoints . Take(r_codepoints, r_char_count);
    r_char_count = t_codepoint_count;
    return true;
}

#ifdef __WINDOWS__
OXT_DLLEXPORT_DEF
bool OXTStringConvertToBSTR(OXTStringRef p_string, BSTR& r_bstr)
{
    uindex_t t_length;
    unichar_t* t_chars;
    t_length = OXTStringGetLength(p_string);
    if (!OXTMemoryNewArray(t_length + 1, t_chars))
        return false;
    
    OXTStringGetChars(p_string, OXTRangeMake(0, t_length), t_chars);
    
    r_bstr = SysAllocString((OLECHAR*)t_chars);
    
    OXTMemoryDeleteArray(t_chars);
    
    if (r_bstr == nil)
        return false;
    
    return true;
}
#endif

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
hash_t OXTStringHash(OXTStringRef self, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsNative(self))
        return __OXTNativeOp_Hash(self -> native_chars,
                                 self -> char_count,
                                 p_options);
    
    // OXT-Beyond: a string that has native characters only has the hash of a
    // native one, however it is held. The case folding of Unicode makes a Greek
    // letter of the micro sign, and that of the native characters does not, so
    // an array didn't find a key with a micro sign when the text that asked for
    // it had had a special character before.
    if (__OXTNativeOp_IsFolded(p_options) && __OXTStringHasNativeCharsOnly(self))
        return __OXTNativeOp_HashWide(self -> chars,
                                     self -> char_count,
                                     p_options);
    
	return OXTUnicodeHash(self -> chars, self -> char_count, (OXTUnicodeCompareOption)p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringIsEqualTo(OXTStringRef self, OXTStringRef p_other, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_other);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_other))
        p_other = p_other -> string;
    
	if (self == p_other)
        return true;
    
    if (__OXTStringIsEmpty(self) != __OXTStringIsEmpty(p_other))
        return false;

    bool self_native, other_native;
    self_native = __OXTStringIsNative(self);
    other_native = __OXTStringIsNative(p_other);
    
    if (self_native && other_native)
    {
        return __OXTNativeOp_IsEqualTo(self -> native_chars,
                                      self -> char_count,
                                      p_other -> native_chars,
                                      p_other -> char_count,
                                      p_options);
    }
    
    if (OXTUnicodeCompare(self -> chars, self -> char_count, self_native, p_other -> chars, p_other -> char_count, other_native, (OXTUnicodeCompareOption)p_options) != 0)
        return false;
    
    // OXT-Beyond: comparing them stops at the first difference, so this comes
    //   last. It makes a difference to few characters, such as the Kelvin sign.
    return !(self_native && __OXTStringCantBeEqualToNative(p_other, p_options)) &&
            !(other_native && __OXTStringCantBeEqualToNative(self, p_options));
}

OXT_DLLEXPORT_DEF
bool OXTStringIsEmpty(OXTStringRef string)
{
	return string == nil || OXTStringGetLength(string) == 0;
}

template<typename T>
static inline bool __OXTStringIsInteger(const T *p_chars, uindex_t p_length)
{ 
    uindex_t i = 0;
    
    if (p_chars[i] == '-')
        i++;
    
    if (i == p_length)
        return false;
    
    if (p_chars[i] == '0')
    {
        return i + 1 == p_length;
    }
    
    for(; i < p_length; i++)
    {
        if (!isdigit(p_chars[i]))
        {
            return false;
        }
    }
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringIsInteger(OXTStringRef self)
{
    __OXTAssertIsString(self);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsNative(self))
        return __OXTStringIsInteger(self->native_chars, self->char_count);
    
    return __OXTStringIsInteger(self->chars, self->char_count);
}

OXT_DLLEXPORT_DEF
bool OXTStringSubstringIsEqualTo(OXTStringRef self, OXTRange p_sub, OXTStringRef p_other, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_other);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_other))
        p_other = p_other -> string;
    
	__OXTStringClampRange(self, p_sub);
    
    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_other))
            return __OXTNativeOp_IsEqualTo(self -> native_chars + p_sub . offset,
                                          p_sub . length,
                                          p_other -> native_chars,
                                          p_other -> char_count,
                                          p_options);
        
        if (__OXTStringCantBeEqualToNative(p_other, p_options))
            return false;
    }
    const void *self_chars;
    if (self_native)
        self_chars = self -> native_chars + p_sub . offset;
    else
        self_chars = self -> chars + p_sub . offset;
    return OXTUnicodeCompare(self_chars, p_sub . length, self_native, p_other -> chars, p_other -> char_count, __OXTStringIsNative(p_other), (OXTUnicodeCompareOption)p_options) == 0;
}

OXT_DLLEXPORT_DEF
bool OXTStringSubstringIsEqualToSubstring(OXTStringRef self, OXTRange p_sub, OXTStringRef p_other, OXTRange p_other_sub, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_other);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_other))
        p_other = p_other -> string;
    
	__OXTStringClampRange(self, p_sub);
    __OXTStringClampRange(p_other, p_other_sub);
    
    bool self_native = __OXTStringIsNative(self);
    bool other_native = __OXTStringIsNative(p_other);
    if (self_native && other_native)
    {
        return __OXTNativeOp_IsEqualTo(self -> native_chars + p_sub . offset,
                                      p_sub . length,
                                      p_other -> native_chars + p_other_sub . offset,
                                      p_other_sub . length,
                                      p_options);
    }
    
    const void *self_chars, *other_chars;
    if (self_native)
        self_chars = self -> native_chars + p_sub . offset;
    else
        self_chars = self -> chars + p_sub . offset;
    
    if (other_native)
        other_chars = p_other-> native_chars + p_other_sub . offset;
    else
        other_chars = p_other -> chars + p_other_sub . offset;
    
    return OXTUnicodeCompare(self_chars, p_sub . length, self_native, other_chars, p_other_sub . length, other_native, (OXTUnicodeCompareOption)p_options) == 0;
}

OXT_DLLEXPORT_DEF
bool OXTStringIsEqualToNativeChars(OXTStringRef self, const char_t *p_chars, uindex_t p_char_count, OXTStringOptions p_options)
{
    if (OXTStringCantBeEqualToNative(self, p_options))
        return false;
    
    return OXTStringSubstringIsEqualToNativeChars(self,
                                                 OXTRangeMake(0, UINDEX_MAX),
                                                 p_chars,
                                                 p_char_count,
                                                 p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringSubstringIsEqualToNativeChars(OXTStringRef self, OXTRange p_range, const char_t *p_chars, uindex_t p_char_count, OXTStringOptions p_options)
{
    __OXTAssertIsString(self);
    OXTAssert(nil != p_chars);
    
    if (OXTStringIsNative(self))
    {
        if (__OXTStringIsIndirect(self))
            self = self -> string;
        
        __OXTStringClampRange(self, p_range);
        
        return __OXTNativeOp_IsEqualTo(self -> native_chars + p_range . offset,
                                      p_range . length,
                                      p_chars,
                                      p_char_count,
                                      p_options);
    }
    
    // (That the whole text can't be equal to a native one says nothing about a
    // part of it.)
    OXTAutoStringRef t_string;
    if (!OXTStringCreateWithNativeChars(p_chars, p_char_count, &t_string))
        return false;
    return OXTStringSubstringIsEqualTo(self, p_range, *t_string, p_options);
}

OXT_DLLEXPORT_DEF
compare_t OXTStringCompareTo(OXTStringRef self, OXTStringRef p_other, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_other);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_other))
        p_other = p_other -> string;
    
    if (__OXTStringIsNative(self) &&
        __OXTStringIsNative(p_other))
    {
        return __OXTNativeOp_CompareTo(self -> native_chars,
                                      self -> char_count,
                                      p_other -> native_chars,
                                      p_other -> char_count,
                                      p_options);
    }

    // OXT-Beyond: two strings that have native characters only are in the order
    // of native ones, however they are held. (See OXTStringHash; without case
    // folding the order is the same.)
    if (__OXTNativeOp_IsFolded(p_options) &&
        __OXTStringHasNativeCharsOnly(self) &&
        __OXTStringHasNativeCharsOnly(p_other))
    {
        for (uindex_t i = 0; i < self -> char_count && i < p_other -> char_count; i++)
        {
            ssize_t t_diff;
            t_diff = __OXTNativeChar_Compare_Folded(OXTStringGetNativeCharAtIndex(self, i),
                                                   OXTStringGetNativeCharAtIndex(p_other, i));
            if (t_diff != 0)
                return t_diff;
        }
        return (signed)self -> char_count - (signed)p_other -> char_count;
    }
    
    return OXTUnicodeCompare(self -> chars, self -> char_count, __OXTStringIsNative(self), p_other -> chars, p_other -> char_count, __OXTStringIsNative(p_other), (OXTUnicodeCompareOption)p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringBeginsWith(OXTStringRef self, OXTStringRef p_prefix, OXTStringOptions p_options, uindex_t *r_self_match_length)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_prefix);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_prefix))
        p_prefix = p_prefix -> string;
    
    if (__OXTStringIsNative(self))
    {
        if (__OXTStringIsNative(p_prefix))
        {
            if (!__OXTNativeOp_BeginsWith(self -> native_chars,
                                         self -> char_count,
                                         p_prefix -> native_chars,
                                         p_prefix -> char_count,
                                         p_options))
                return false;
            
            if (r_self_match_length != nil)
                *r_self_match_length = p_prefix -> char_count;
            return true;
        }
        
        if (__OXTStringCantBeEqualToNative(p_prefix, p_options))
            return false;
    }

    return OXTUnicodeBeginsWith(self -> chars, self -> char_count, __OXTStringIsNative(self), p_prefix -> chars, p_prefix -> char_count, __OXTStringIsNative(p_prefix), (OXTUnicodeCompareOption)p_options, r_self_match_length);
}

OXT_DLLEXPORT_DEF
bool OXTStringSharedPrefix(OXTStringRef self, OXTRange p_range, OXTStringRef p_prefix, OXTStringOptions p_options, uindex_t& r_self_match_length)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_prefix);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_prefix))
        p_prefix = p_prefix -> string;
    
    __OXTStringClampRange(self, p_range);
    
    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_prefix))
        {
            r_self_match_length = (uindex_t)__OXTNativeOp_SharedPrefix(self -> native_chars + p_range . offset,
                                                            p_range . length,
                                                            p_prefix -> native_chars,
                                                            p_prefix -> char_count,
                                                            p_options);

            return r_self_match_length == p_prefix -> char_count;
        }
        
        if (__OXTStringCantBeEqualToNative(p_prefix, p_options))
            return false;
    }

    const void *self_chars;
    if (self_native)
        self_chars = self -> native_chars + p_range . offset;
    else
        self_chars = self -> chars + p_range . offset;

    return OXTUnicodeBeginsWith(self_chars, p_range . length, self_native, p_prefix -> chars, p_prefix -> char_count, OXTStringIsNative(p_prefix), (OXTUnicodeCompareOption)p_options, &r_self_match_length);
}

OXT_DLLEXPORT_DEF
bool OXTStringBeginsWithCString(OXTStringRef self, const char_t *p_prefix_cstring, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	OXTAssert(nil != p_prefix_cstring);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsNative(self))
    {
        return __OXTNativeOp_BeginsWith(self -> native_chars,
                                       self -> char_count,
                                       p_prefix_cstring,
                                       strlen((const char *)p_prefix_cstring),
                                       p_options);
    }
    
	OXTAutoStringRef t_string;
	OXTMust(OXTStringCreateWithNativeChars(p_prefix_cstring, (uindex_t)strlen((const char *)p_prefix_cstring), &t_string));
	return OXTStringBeginsWith(self, *t_string, p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringEndsWith(OXTStringRef self, OXTStringRef p_suffix, OXTStringOptions p_options, uindex_t *r_self_match_length)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_suffix);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_suffix))
        p_suffix = p_suffix -> string;
    
    if (__OXTStringIsNative(self))
    {
        if (__OXTStringIsNative(p_suffix))
        {
            if (!__OXTNativeOp_EndsWith(self -> native_chars,
                                       self -> char_count,
                                       p_suffix -> native_chars,
                                       p_suffix -> char_count,
                                       p_options))
                return false;

            if (r_self_match_length != nil)
                *r_self_match_length = p_suffix -> char_count;
            
            return true;
        }
        
        if (__OXTStringCantBeEqualToNative(p_suffix, p_options))
            return false;
    }

    return OXTUnicodeEndsWith(self -> chars, self -> char_count, __OXTStringIsNative(self), p_suffix -> chars, p_suffix -> char_count, __OXTStringIsNative(p_suffix), (OXTUnicodeCompareOption)p_options, r_self_match_length);
}

OXT_DLLEXPORT_DEF
bool OXTStringSharedSuffix(OXTStringRef self, OXTRange p_range, OXTStringRef p_suffix, OXTStringOptions p_options, uindex_t& r_self_match_length)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_suffix);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_suffix))
        p_suffix = p_suffix -> string;
    
    __OXTStringClampRange(self, p_range);
    
    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_suffix))
        {
            r_self_match_length = (uindex_t)__OXTNativeOp_SharedSuffix(self -> native_chars + p_range . offset,
                                                            p_range . length,
                                                            p_suffix -> native_chars,
                                                            p_suffix -> char_count,
                                                            p_options);
            
            return r_self_match_length == p_suffix -> char_count;
        }
        
        if (__OXTStringCantBeEqualToNative(p_suffix, p_options))
            return false;
    }

    const void *self_chars;
    if (self_native)
        self_chars = self -> native_chars + p_range . offset;
    else
        self_chars = self -> chars + p_range . offset;

    return OXTUnicodeEndsWith(self_chars, p_range . length, self_native, p_suffix -> chars, p_suffix -> char_count, __OXTStringIsNative(p_suffix), (OXTUnicodeCompareOption)p_options, &r_self_match_length);
}

OXT_DLLEXPORT_DEF
bool OXTStringEndsWithCString(OXTStringRef self, const char_t *p_suffix_cstring, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	OXTAssert(nil != p_suffix_cstring);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsNative(self))
    {
        return __OXTNativeOp_EndsWith(self -> native_chars,
                                     self -> char_count,
                                     p_suffix_cstring,
                                     strlen((const char *)p_suffix_cstring),
                                     p_options);
    }
    
	OXTAutoStringRef t_string;
	OXTMust(OXTStringCreateWithNativeChars(p_suffix_cstring, (uindex_t)strlen((const char *)p_suffix_cstring), &t_string));
	return OXTStringEndsWith(self, *t_string, p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringContains(OXTStringRef self, OXTStringRef p_needle, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);

    if (OXTStringIsEmpty(p_needle))
        return false;
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;

    if (__OXTStringIsNative(self))
    {
        if (__OXTStringIsNative(p_needle))
        {
            return __OXTNativeOp_Contains(self -> native_chars,
                                         self -> char_count,
                                         p_needle -> native_chars,
                                         p_needle -> char_count,
                                         p_options);
        }
        
        if (__OXTStringCantBeEqualToNative(p_needle, p_options))
            return false;
    }

    return OXTUnicodeContains(self -> chars, self -> char_count, __OXTStringIsNative(self), p_needle -> chars, p_needle -> char_count, __OXTStringIsNative(p_needle), (OXTUnicodeCompareOption)p_options);
}

OXT_DLLEXPORT_DEF
bool OXTStringSubstringContains(OXTStringRef self, OXTRange p_range, OXTStringRef p_needle, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);

    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;
    
    // SN-2014-09-05: [[ Bug 13346 ]] Empty is *never* contained in a string. In the loop, a commong string of length 0
    // will be found, which unfortunaly matches the length of the empty needle.
    if (__OXTStringIsEmpty(p_needle))
        return false;
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
	__OXTStringClampRange(self, p_range);

    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_needle))
        {
            return __OXTNativeOp_Contains(self -> native_chars + p_range . offset,
                                         p_range . length,
                                         p_needle -> native_chars,
                                         p_needle -> char_count,
                                         p_options);
        }

        if (__OXTStringCantBeEqualToNative(p_needle, p_options))
            return false;
    }
    
    const void *self_chars;
    if (self_native)
        self_chars = self -> native_chars + p_range . offset;
    else
        self_chars = self -> chars + p_range . offset;
    return OXTUnicodeContains(self_chars, p_range . length, self_native, p_needle -> chars, p_needle -> char_count, __OXTStringIsNative(p_needle), (OXTUnicodeCompareOption)p_options);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringFirstIndexOf(OXTStringRef self, OXTStringRef p_needle, uindex_t p_after, OXTStringOptions p_options, uindex_t& r_offset)
{
    return OXTStringFirstIndexOfStringInRange(self, p_needle, OXTRangeMake(p_after, UINDEX_MAX), p_options, r_offset);
}

OXT_DLLEXPORT_DEF
bool OXTStringFirstIndexOfStringInRange(OXTStringRef self, OXTStringRef p_needle, OXTRange p_range, OXTStringOptions p_options, uindex_t& r_offset)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;
    
    __OXTStringClampRange(self, p_range);
    
    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_needle))
        {
            size_t t_relative_offset;
            if (!__OXTNativeOp_FirstIndexOf(self -> native_chars + p_range . offset,
                                           p_range . length,
                                           p_needle -> native_chars,
                                           p_needle -> char_count,
                                           p_options,
                                           t_relative_offset))
                return false;
            
            r_offset = p_range . offset + (uindex_t)t_relative_offset;
            return true;
        }
        
        if (__OXTStringCantBeEqualToNative(p_needle, p_options))
            return false;
    }
    
    bool t_result;
    const void *self_chars;
    if (self_native)
        self_chars = self -> native_chars + p_range . offset;
    else
        self_chars = self -> chars + p_range . offset;
    
    // AL-2014-09-05: [[ Bug 13352 ]] Crash due to not taking into account p_after by adjusting length of string.
    t_result = OXTUnicodeFirstIndexOf(self_chars, p_range . length, self_native, p_needle -> chars, p_needle -> char_count, __OXTStringIsNative(p_needle), (OXTUnicodeCompareOption)p_options, r_offset);
    
    // Correct the output index
    if (t_result == true)
        r_offset += p_range . offset;
    
    return t_result;
}

OXT_DLLEXPORT_DEF
bool OXTStringFirstIndexOfChar(OXTStringRef self, codepoint_t p_needle, uindex_t p_after, OXTStringOptions p_options, uindex_t& r_offset)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;

    return OXTStringFirstIndexOfCharInRange(self, p_needle, OXTRangeMakeMinMax(p_after, OXTMax(p_after, __OXTStringGetLength(self))), p_options, r_offset);
}

OXT_DLLEXPORT_DEF
bool OXTStringFirstIndexOfCharInRange(OXTStringRef self, codepoint_t p_needle, OXTRange p_range, OXTStringOptions p_options, uindex_t& r_offset)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    __OXTStringClampRange(self, p_range);
    
    if (__OXTStringIsNative(self))
    {
        char_t t_mapped_needle;
        if (p_needle > UNICHAR_MAX ||
            !OXTUnicodeCharMapToNative(p_needle, t_mapped_needle))
            return false;

        size_t t_relative_offset;
        if (!__OXTNativeOp_FirstIndexOf(self -> native_chars + p_range . offset,
                                       p_range . length,
                                       &t_mapped_needle,
                                       1,
                                       p_options,
                                       t_relative_offset))
            return false;
        
        r_offset = p_range . offset + (uindex_t)t_relative_offset;
        return true;
    }

    bool t_result;
    t_result = OXTUnicodeFirstIndexOfChar(self -> chars + p_range . offset, p_range . length, p_needle, (OXTUnicodeCompareOption)p_options, r_offset);
    
    // Correct the output index
    if (t_result == true)
        r_offset += p_range . offset;
    
    return t_result;
}

OXT_DLLEXPORT_DEF
bool OXTStringLastIndexOf(OXTStringRef self, OXTStringRef p_needle, uindex_t p_before, OXTStringOptions p_options, uindex_t& r_offset)
{
    return OXTStringLastIndexOfStringInRange(self, p_needle, OXTRangeMake(0, p_before), p_options, r_offset);
}

OXT_DLLEXPORT_DEF
bool OXTStringLastIndexOfStringInRange(OXTStringRef self, OXTStringRef p_needle, OXTRange p_range, OXTStringOptions p_options, uindex_t& r_offset)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;
    
    __OXTStringClampRange(self, p_range);
    
    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_needle))
        {
            size_t t_relative_offset;
            if (!__OXTNativeOp_LastIndexOf(self -> native_chars + p_range . offset,
                                          p_range . length,
                                          p_needle -> native_chars,
                                          p_needle -> char_count,
                                          p_options,
                                          t_relative_offset))
                return false;
            
            r_offset = p_range . offset + (uindex_t)t_relative_offset;
            return true;
		}
        
        if (__OXTStringCantBeEqualToNative(p_needle, p_options))
            return false;
    }

    const void *self_chars;
    if (__OXTStringIsNative(self))
        self_chars = self -> native_chars + p_range . offset;
    else
        self_chars = self -> chars + p_range . offset;
    
    if (!OXTUnicodeLastIndexOf(self_chars, p_range . length, __OXTStringIsNative(self), p_needle -> chars, p_needle -> char_count, __OXTStringIsNative(p_needle), (OXTUnicodeCompareOption)p_options, r_offset))
        return false;
    
    // OXT-Beyond: Correct the output index, as OXTStringFirstIndexOfStringInRange
    //   does
    r_offset += p_range . offset;
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringLastIndexOfChar(OXTStringRef self, codepoint_t p_needle, uindex_t p_before, OXTStringOptions p_options, uindex_t& r_offset)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
	// Make sure the after index is in range.
	p_before = OXTMin(p_before, self -> char_count);
    
    if (__OXTStringIsNative(self))
    {
        char_t t_mapped_needle;
        if (p_needle > UNICHAR_MAX ||
            !OXTUnicodeCharMapToNative((unichar_t)p_needle, t_mapped_needle))
            return false;
        
        size_t t_relative_offset;
        if (!__OXTNativeOp_LastIndexOf(self -> native_chars,
                                      p_before,
                                      &t_mapped_needle,
                                      1,
                                      p_options,
                                      t_relative_offset))
            return false;
        
        r_offset = (uindex_t)t_relative_offset;
        return true;
    }
    
    return OXTUnicodeLastIndexOfChar(self -> chars, p_before, p_needle, (OXTUnicodeCompareOption)p_options, r_offset);
}

static bool __OXTStringFind(OXTStringRef self, OXTRange p_range, OXTStringRef p_needle, OXTStringOptions p_options, OXTRange *r_result)
{
    bool self_native = __OXTStringIsNative(self);
    if (self_native)
    {
        if (__OXTStringIsNative(p_needle))
        {
            size_t t_relative_offset;
            if (!__OXTNativeOp_FirstIndexOf(self -> native_chars + p_range . offset,
                                           p_range . length,
                                           p_needle -> native_chars,
                                           p_needle -> char_count,
                                           p_options,
                                           t_relative_offset))
                return false;
            
            if (r_result != nil)
            {
                r_result -> offset = p_range . offset + (uindex_t)t_relative_offset;
                r_result -> length = p_needle -> char_count;
            }
            
            return true;
        }
        
        if (OXTStringCantBeEqualToNative(p_needle, p_options))
            return false;
    }
    
    // Circumvent performance hit due to possibility of case / form sensitivity affecting delimiter search.
    // TODO: Implement properly, based on properties of the needle string.
    if (__OXTStringGetLength(p_needle) == 0)
    {
        return false;
    }
    else if (__OXTStringGetLength(p_needle) == 1)
    {
        codepoint_t t_codepoint =  OXTStringGetCodepointAtIndex(p_needle, 0);
        // if codepoint is among first 64 ASCII characters then do case and form sensitive comparison.
        if (t_codepoint < 0x41)
        {
            p_options = kOXTStringOptionCompareExact;

            // From HyperXTalk (Emily-Elizabeth Howard, pull request #645):
            // the exact search for one ASCII character in a UTF-16 string,
            // which is the line, item and column delimiter case (return,
            // tab, comma, ...), scans the code units. OXTUnicodeFind tries a
            // match at every position through OXTUnicodeSharedPrefix, which
            // makes two text filters on the heap at each one, so "line N
            // of", "the number of lines", lineOffset, split and "repeat for
            // each line" were many times slower on text with any character
            // outside the native set than on native text.
            //
            // The answer is the one OXTUnicodeFind gives: an exact compare
            // neither folds case nor normalises, and a code unit below 0x41
            // is never half of a surrogate pair, so the first code unit
            // equal to it is the first match, one code unit long.
            if (!self_native)
            {
                const unichar_t *t_chars = self -> chars + p_range . offset;
                const unichar_t t_needle_unit = (unichar_t)t_codepoint;
                for (uindex_t i = 0; i < p_range . length; i++)
                {
                    if (t_chars[i] == t_needle_unit)
                    {
                        if (r_result != nil)
                            *r_result = OXTRangeMake(p_range . offset + i, 1);
                        return true;
                    }
                }
                return false;
            }
        }
    }
    
    // Similar to contains, this searches for needle but only with range of self.
	// It also returns the the range in self that needle occupies (but only if
	// r_result is non-nil).
    
    OXTRange t_range;
    if (!OXTUnicodeFind(self->native_chars + (self_native ? p_range . offset : 2 * p_range . offset), p_range . length, __OXTStringIsNative(self), p_needle -> chars, p_needle -> char_count, __OXTStringIsNative(p_needle), (OXTUnicodeCompareOption)p_options, t_range))
        return false;
    
    if (r_result != nil)
    {
        // Correct the range
        t_range.offset += p_range.offset;
        *r_result = t_range;
    }
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringFind(OXTStringRef self, OXTRange p_range, OXTStringRef p_needle, OXTStringOptions p_options, OXTRange *r_result)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;
    
    __OXTStringClampRange(self, p_range);
    
    return __OXTStringFind(self, p_range, p_needle, p_options, r_result);
}

OXT_DLLEXPORT_DEF
uindex_t OXTStringCount(OXTStringRef self, OXTRange p_range, OXTStringRef p_needle, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;
    
    // Empty is in no text.
    if (__OXTStringIsEmpty(p_needle))
        return 0;
    
    __OXTStringClampRange(self, p_range);
    
    return __OXTStringCount(self, p_range, p_needle, p_options, nil);
}

OXT_DLLEXPORT_DEF
uindex_t OXTStringCountChar(OXTStringRef self, OXTRange p_range, codepoint_t p_needle, OXTStringOptions p_options)
{
	__OXTAssertIsString(self);

    unichar_t t_units[2];
    uindex_t t_unit_count;
    t_unit_count = OXTStringCodepointToSurrogates(p_needle, t_units);
    
    OXTAutoStringRef t_needle;
    if (!OXTStringCreateWithChars(t_units, t_unit_count, &t_needle))
        return 0;
    
    return OXTStringCount(self, p_range, *t_needle, p_options);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringDivideAtChar(OXTStringRef self, codepoint_t p_separator, OXTStringOptions p_options, OXTStringRef& r_head, OXTStringRef& r_tail)
{
	__OXTAssertIsString(self);

	uindex_t t_offset;
	if (!OXTStringFirstIndexOfChar(self, p_separator, 0, p_options, t_offset))
	{
		if (!OXTStringCopy(self, r_head))
			return false;
		
		r_tail = OXTValueRetain(kOXTEmptyString);
		
		return true;
	}
	
	return OXTStringDivideAtIndex(self, t_offset, r_head, r_tail);
}

OXT_DLLEXPORT_DEF
bool OXTStringDivideAtIndex(OXTStringRef self, uindex_t p_offset, OXTStringRef& r_head, OXTStringRef& r_tail)
{
	__OXTAssertIsString(self);

	OXTStringRef t_head;
	if (!OXTStringCopySubstring(self, OXTRangeMake(0, p_offset), t_head))
		return false;
	
	OXTStringRef t_tail;
	if (!OXTStringCopySubstring(self, OXTRangeMakeMinMax(p_offset + 1, OXTStringGetLength(self)), t_tail))
	{
		OXTValueRelease(t_head);
		return false;
	}
	
	r_head = t_head;
	r_tail = t_tail;
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringBreakIntoChunks(OXTStringRef self, codepoint_t p_separator, OXTStringOptions p_options, OXTRange*& r_ranges, uindex_t& r_range_count)
{
	__OXTAssertIsString(self);
	OXTAssert(p_separator < 128);
	
	uindex_t t_length;
	t_length = OXTStringGetLength(self);
	
	// There is always at least one chunk, and none after a separator that is the
	// last character.
	OXTAutoArray<OXTRange> t_ranges;
	uindex_t t_start;
	t_start = 0;
	do
	{
		uindex_t t_finish;
		if (!OXTStringFirstIndexOfChar(self, p_separator, t_start, p_options, t_finish))
			t_finish = t_length;
		
		if (!t_ranges . Push(OXTRangeMakeMinMax(t_start, t_finish)))
			return false;
		
		t_start = t_finish + 1;
	}
	while(t_start < t_length);
	
	t_ranges . Take(r_ranges, r_range_count);
	
	return true;
}

////////////////////////////////////////////////////////////////////////////////

// Skip 'count' occurrences of 'needle' in 'range' of 'self' according to 'options'.
// If 'needle' is not found, false is returned and r_last is untouched.
static bool __OXTStringSkip(OXTStringRef self,
                           OXTRange p_range,
                           OXTStringRef p_needle,
                           uindex_t p_count,
                           OXTStringOptions p_options,
                           OXTRange& r_last)
{
    OXTAssert(p_count > 0);
    
    // Optimize the case of both needle and self native.
    if (__OXTStringIsNative(self) &&
        __OXTStringIsNative(p_needle))
    {
        size_t t_last_offset;
        if (!__OXTNativeOp_Skip(self -> native_chars + p_range . offset,
                               p_range . length,
                               p_needle -> native_chars,
                               p_needle -> char_count,
                               p_count,
                               p_options,
                               &t_last_offset))
            return false;
        
        r_last . offset = p_range . offset + (uindex_t)t_last_offset;
        r_last . length = p_needle -> char_count;
        return true;
    }
    
    uindex_t t_start, t_finish;
    t_start = p_range . offset;
    t_finish = p_range . offset + p_range . length;
    
    OXTRange t_last;
    while(p_count > 0)
    {
        if (!__OXTStringFind(self,
                            OXTRangeMakeMinMax(t_start, t_finish),
                            p_needle,
                            p_options,
                            &t_last))
            return false;
        
        // Decrement the number of needles to skip.
        p_count -= 1;
        
        // Move the considered range to start at the end of the previous
        // needle.
        t_start = t_last . offset + t_last . length;
    }
    
    r_last = t_last;
    
    return true;
}

// Count occurrences of 'needle' in 'range' of 'self' according to 'options'.
// If no occurrences are found 0 is returned and r_last is untouched.
static uindex_t __OXTStringCount(OXTStringRef self,
                                OXTRange p_range,
                                OXTStringRef p_needle,
                                OXTStringOptions p_options,
                                OXTRange *r_last)
{
    // Optimize the case of both needle and self native.
    if (__OXTStringIsNative(self) &&
        __OXTStringIsNative(p_needle))
    {
        size_t t_last_offset;
        size_t t_count;
        t_count = __OXTNativeOp_Count(self -> native_chars + p_range . offset,
                                     p_range . length,
                                     p_needle -> native_chars,
                                     p_needle -> char_count,
                                     p_options,
                                     &t_last_offset);
        if (t_count > 0 &&
            r_last != nil)
        {
            r_last -> offset = p_range . offset + (uindex_t)t_last_offset;
            r_last -> length = p_needle -> char_count;
        }
        
        return (uindex_t)t_count;
    }
    
    uindex_t t_count;
    t_count = 0;
    
    uindex_t t_start, t_finish;
    t_start = p_range . offset;
    t_finish = p_range . offset + p_range . length;
    
    OXTRange t_last;
    t_last = OXTRangeMake(t_start, 0);
    while(__OXTStringFind(self,
                         OXTRangeMakeMinMax(t_start, t_finish),
                         p_needle,
                         p_options,
                         &t_last))
    {
        // Increment the number of needles found.
        t_count += 1;
        
        // Move the considered range to start at the end of the previous
        // needle.
        t_start = t_last . offset + t_last . length;
    }

    if (t_count > 0 && r_last != nil)
        *r_last = t_last;
    
    return t_count;
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTStringDelimitedOffset(OXTStringRef self,
                                      OXTRange p_range,
                                      OXTStringRef p_needle,
                                      OXTStringRef p_delimiter,
                                      uindex_t p_skip,
                                      OXTStringOptions p_options,
                                      uindex_t& r_index,
                                      OXTRange *r_found,
                                      OXTRange *r_before,
                                      OXTRange *r_after)
{
    // Compute the absolute start and finish points of the considered range.
    // This is much easier to work with than offset / length.
    // We gradually move 'start' forward past delimiters (and finally the
    // found string) as the algorithm progresses.
    uindex_t t_start, t_finish;
    t_start = p_range . offset;
    t_finish = p_range . offset + p_range . length;
    
    // Skip 'skip' delimiters, if this is not possible then we are done. This
    // computes the initial 'previous delimiter'.
    OXTRange t_prev_delimiter;
    t_prev_delimiter = OXTRangeMake(t_start, 0);
    if (p_skip > 0 &&
        !__OXTStringSkip(self,
                        p_range,
                        p_delimiter,
                        p_skip,
                        p_options,
                        t_prev_delimiter))
        return false;
    
    // The initial number of delimiters is the number we skip.
    uindex_t t_delimiter_count;
    t_delimiter_count = p_skip;
    
    // Make sure we start from the end of the last delimiter skipped.
    t_start = t_prev_delimiter . offset + t_prev_delimiter . length;
    
    // Now search for 'needle' in the remaining range. If nothing is found, then
    // we are done.
    OXTRange t_found_range;
    if (!__OXTStringFind(self,
                        OXTRangeMakeMinMax(t_start, t_finish),
                        p_needle,
                        p_options,
                        &t_found_range))
        return false;
    
    // We must now search for delimiters in the substring between the end of the
    // previous delimiter and the start of the found range.
    t_delimiter_count += __OXTStringCount(self,
                                         OXTRangeMakeMinMax(t_start, t_found_range . offset),
                                         p_delimiter,
                                         p_options,
                                         &t_prev_delimiter);
    
    // Return the (absolute) number of delimiters encountered.
    r_index = t_delimiter_count;
    
    // Return the range of the found string (if required).
    if (r_found != nil)
        *r_found = t_found_range;
    
    // Return the range of the delimiter before the found string (if required).
    if (r_before != nil)
        *r_before = t_prev_delimiter;
    
    // Finally, if 'r_after' is required, we must find the first delimiter
    // after the found string.
    if (r_after != nil)
    {
        // Update start to be after the found range.
        t_start = t_found_range . offset + t_found_range . length;
        
        OXTRange t_next_delimiter;
        if (!__OXTStringFind(self,
                            OXTRangeMake(t_start,
                                        t_finish - t_start),
                            p_delimiter,
                            p_options,
                            &t_next_delimiter))
            t_next_delimiter = OXTRangeMake(t_finish, 0);
        
        *r_after = t_next_delimiter;
    }
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringDelimitedOffset(OXTStringRef self,
                             OXTRange p_range,
                             OXTStringRef p_needle,
                             OXTStringRef p_delimiter,
                             uindex_t p_skip,
                             OXTStringOptions p_options,
                             uindex_t& r_index,
                             OXTRange *r_found,
                             OXTRange *r_before,
                             OXTRange *r_after)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_needle);
	__OXTAssertIsString(p_delimiter);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_needle))
        p_needle = p_needle -> string;
    
    if (__OXTStringIsIndirect(p_delimiter))
        p_delimiter = p_delimiter -> string;
    
    __OXTStringClampRange(self, p_range);
    
    if (__OXTStringIsEmpty(p_needle))
        return false;
    
    if (__OXTStringIsNative(self) &&
        __OXTStringIsNative(p_needle) &&
        __OXTStringIsNative(p_delimiter) &&
        __OXTStringGetLength(p_delimiter) == 1)
    {
        size_t t_index, t_found, t_before, t_after;
        if (!__OXTNativeOp_ForwardCharDelimitedOffset(self -> native_chars + p_range . offset,
                                                     p_range . length,
                                                     p_needle -> native_chars,
                                                     p_needle -> char_count,
                                                     p_delimiter -> native_chars[0],
                                                     p_skip,
                                                     p_options,
                                                     t_index,
                                                     r_found != nil ? &t_found : nil,
                                                     r_before != nil ? &t_before : nil,
                                                     r_after != nil ? &t_after : nil))
            return false;
        
        r_index = (uindex_t)t_index;
        if (r_found != nil)
        {
            r_found -> offset = p_range . offset + (uindex_t)t_found;
            r_found -> length = p_needle -> char_count;
        }
        
        if (r_before != nil)
        {
            // (A delimiter that was skipped is one before the needle too: with
            // the wholeMatches, itemOffset("c", "a,b,c", 2) was 0.)
            if (t_index > 0)
            {
                r_before -> offset = p_range . offset + (uindex_t)t_before;
                r_before -> length = 1;
            }
            else
            {
                r_before -> offset = p_range . offset;
                r_before -> length = 0;
            }
        }
        
        if (r_after != nil)
        {
            if (t_after < p_range . length)
            {
                r_after -> offset = p_range . offset + (uindex_t)t_after;
                r_after -> length = 1;
            }
            else
            {
                r_after -> offset = p_range . offset + p_range . length;
                r_after -> length = 0;
            }
        }
        
        return true;
    }
    
    return __OXTStringDelimitedOffset(self,
                                     p_range,
                                     p_needle,
                                     p_delimiter,
                                     p_skip,
                                     p_options,
                                     r_index,
                                     r_found,
                                     r_before,
                                     r_after);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringForwardDelimitedRegion(OXTStringRef self,
                                    OXTRange p_range,
                                    OXTStringRef p_delimiter,
                                    OXTRange p_region,
                                    OXTStringOptions p_options,
                                    OXTRange& r_range)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_delimiter);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_delimiter))
        p_delimiter = p_delimiter -> string;
    
    __OXTStringClampRange(self, p_range);
    
    uindex_t t_start, t_finish;
    t_start = p_range . offset;
    t_finish = p_range . offset + p_range . length;
    
    OXTRange t_first_del;
    t_first_del = OXTRangeMake(t_start, 0);
    if (p_region . offset > 0 &&
        !__OXTStringSkip(self,
                        OXTRangeMakeMinMax(t_start, t_finish),
                        p_delimiter,
                        p_region . offset,
                        p_options,
                        t_first_del))
    {
        r_range = OXTRangeMake(t_finish,
                              0);
        return true;
    }
    
    t_start = t_first_del . offset + t_first_del . length;
    
    if (p_region . length == 0)
    {
        r_range = OXTRangeMakeMinMax(t_start, 0);
        return true;
    }
    
    OXTRange t_last_del;
    if (!__OXTStringSkip(self,
                        OXTRangeMakeMinMax(t_start, t_finish),
                        p_delimiter,
                        p_region . length,
                        p_options,
                        t_last_del))
    {
        r_range = OXTRangeMakeMinMax(t_start, t_finish);
        return true;
    }
    
    r_range = OXTRangeMakeMinMax(t_start, t_last_del . offset);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringFold(OXTStringRef self, OXTStringOptions p_options)
{
	OXTAssert(OXTStringIsMutable(self));

	// If we are looking for exact comparison then folding has no effect.
	if (p_options == kOXTStringOptionCompareExact || p_options == kOXTStringOptionCompareNonliteral)
		return true;

    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    // OXT-Beyond: a string with native characters only is folded as a native
    // one, however it is held. Unicode makes a Greek letter of the micro sign,
    // and a native string keeps it, so the same text had two places in a sorted
    // list.
    uindex_t t_char_count;
    if (!__OXTStringIsNative(self) && __OXTStringHasNativeCharsOnly(self) &&
        !__OXTStringNativize(self, t_char_count))
        return false;
    
    if (__OXTStringIsNative(self))
    {
        OXTNativeCharsLowercase(self -> native_chars, self -> char_count);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
    // Case-fold the string
    unichar_t *t_folded;
    uindex_t t_folded_length;
    if (!OXTUnicodeCaseFold(self -> chars, self -> char_count, t_folded, t_folded_length))
        return false;
    
    // Update the string
    OXTMemoryDeleteArray(self -> chars);
    self -> chars = t_folded;
    self -> char_count = t_folded_length;
    // (OXT-Beyond: the new block has no room for more; the old one's
    // capacity stayed, and what was put after the text went behind it)
    self -> capacity = 0;

	__OXTStringChanged(self, false, false, false);
	
	// We always succeed (at the moment)
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringLowercase(OXTStringRef self, OXTLocaleRef p_locale)
{
	OXTAssert(OXTStringIsMutable(self));

    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    if (__OXTStringIsNative(self))
    {
        OXTNativeCharsLowercase(self -> native_chars, self -> char_count);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
	// Case transformations can change string lengths
    unichar_t *t_lowered;
    uindex_t t_lowered_length;
    if (!OXTUnicodeLowercase(p_locale, self -> chars, self -> char_count, t_lowered, t_lowered_length))
        return false;
    
    OXTMemoryDeleteArray(self -> chars);
    self -> chars = t_lowered;
    self -> char_count = t_lowered_length;
    self -> capacity = 0;
	
	// (OXT-Beyond: a letter of the other case may have no native character, or be
	// a letter and an accent.)
	__OXTStringChanged(self, false, false, false);
	
	// We always succeed (at the moment)
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringUppercase(OXTStringRef self, OXTLocaleRef p_locale)
{
	OXTAssert(OXTStringIsMutable(self));
    
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    // OXT-Beyond: how the string is held decides here, and that stays. The
    // capital of a sharp s, of the micro sign and (in ISO 8859-1) of a y with a
    // diaeresis is not a native character. With one byte for each character the
    // first two remain what they are, and the y gets the byte that its capital
    // has in Windows 1252, which is right for the text of a Windows file that
    // goes back into one. With two bytes each, the string gets what Unicode says.
    if (__OXTStringIsNative(self))
    {
        OXTNativeCharsUppercase(self -> native_chars, self -> char_count);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
	// Case transformations can change string lengths
    unichar_t *t_lowered;
    uindex_t t_lowered_length;
    if (!OXTUnicodeUppercase(p_locale, self -> chars, self -> char_count, t_lowered, t_lowered_length))
        return false;
    
    OXTMemoryDeleteArray(self -> chars);
    self -> chars = t_lowered;
    self -> char_count = t_lowered_length;
    self -> capacity = 0;
	
	// (OXT-Beyond: a letter of the other case may have no native character, or be
	// a letter and an accent.)
	__OXTStringChanged(self, false, false, false);
	
	// We always succeed (at the moment)
	return true;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringAppend(OXTStringRef self, OXTStringRef p_suffix)
{
	OXTAssert(OXTStringIsMutable(self));

    if (__OXTStringIsIndirect(p_suffix))
        p_suffix = p_suffix -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_suffix, t_held);
    
    // Only do the append now if self != suffix.
	if (self != p_suffix)
	{
        if (__OXTStringIsNative(p_suffix))
            return OXTStringAppendNativeChars(self, p_suffix -> native_chars, p_suffix -> char_count);
    
        return OXTStringAppendChars(self, p_suffix -> chars, p_suffix -> char_count);
    }
    
    // Otherwise copy and recurse.
	OXTAutoStringRef t_suffix_copy;
	if (!OXTStringCopy(p_suffix, &t_suffix_copy))
		return false;
	return OXTStringAppend(self, *t_suffix_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringAppendSubstring(OXTStringRef self, OXTStringRef p_suffix, OXTRange p_range)
{
	OXTAssert(OXTStringIsMutable(self));
  
    if (__OXTStringIsIndirect(p_suffix))
        p_suffix = p_suffix -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_suffix, t_held);

	// Only do the append now if self != suffix.
	if (self != p_suffix)
	{
        __OXTStringClampRange(p_suffix, p_range);
        
        if (__OXTStringIsNative(p_suffix))
            return OXTStringAppendNativeChars(self, p_suffix -> native_chars + p_range . offset, p_range . length);
        
        return OXTStringAppendChars(self, p_suffix -> chars + p_range . offset, p_range . length);
    }
    
    // Otherwise copy substring and append.
	OXTAutoStringRef t_suffix_substring;
	return OXTStringCopySubstring(p_suffix, p_range, &t_suffix_substring) &&
    OXTStringAppend(self, *t_suffix_substring);
}

OXT_DLLEXPORT_DEF
bool OXTStringAppendNativeChars(OXTStringRef self, const char_t *p_chars, uindex_t p_char_count)
{
	OXTAssert(OXTStringIsMutable(self));
	
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	// Ensure we have enough room in self - with the gap at the end.
	if (!__OXTStringExpandAt(self, self -> char_count, p_char_count))
		return false;

	if (__OXTStringIsNative(self))
    {
        OXTMemoryCopy(self -> native_chars + self -> char_count - p_char_count, p_chars, p_char_count);
        self -> native_chars[self -> char_count] = '\0';
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
	// Now copy the chars across.
	for(uindex_t i = 0; i < p_char_count; i++)
        self -> chars[i + self -> char_count - p_char_count] = OXTUnicodeCharMapFromNative(p_chars[i]);

	// Set the NULL
    self -> chars[self -> char_count] = '\0';
	
	__OXTStringChangedAt(self, self -> char_count - p_char_count, p_char_count, __OXTStringCanBeNative(self));
    
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringAppendChars(OXTStringRef self, const unichar_t *p_chars, uindex_t p_char_count)
{
	OXTAssert(OXTStringIsMutable(self));
    
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
	
    // Ensure we have enough room in self - with the gap at the end.
    if (!__OXTStringExpandAt(self, self -> char_count, p_char_count))
        return false;
    
    // If we are native, attempt a native copy of the input chars.
    if (__OXTStringIsNative(self))
    {
        bool t_not_native;
        t_not_native = false;
        for(uindex_t i = 0; i < p_char_count; i++)
            if (!OXTUnicodeCharMapToNative(p_chars[i], self -> native_chars[i + self -> char_count - p_char_count]))
            {
                t_not_native = true;
                break;
            }
        
        if (!t_not_native)
        {
            self -> native_chars[self -> char_count] = '\0';
            __OXTStringChanged(self, true, true, true);
            return true;
        }
        
        // At least one of the additional chars was not native.
        __OXTStringShrinkAt(self, self -> char_count - p_char_count, p_char_count);
		if (!__OXTStringUnnativize(self))
		{
			return false;
		}
        return OXTStringAppendChars(self, p_chars, p_char_count);
    }
    
    // Copy the chars across recomputing whether the string can be native at
    // the same time.
    bool t_can_be_native;
    t_can_be_native = __OXTStringCopyChars(self -> chars + self -> char_count - p_char_count, p_chars, p_char_count, __OXTStringCanBeNative(self));
	
	// Set the NULL
	self -> chars[self -> char_count] = '\0';
	
	__OXTStringChangedAt(self, self -> char_count - p_char_count, p_char_count, t_can_be_native);
	
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringAppendNativeChar(OXTStringRef self, char_t p_char)
{
	return OXTStringAppendNativeChars(self, &p_char, 1);
}

OXT_DLLEXPORT_DEF
bool OXTStringAppendChar(OXTStringRef self, unichar_t p_char)
{
	return OXTStringAppendChars(self, &p_char, 1);
}

OXT_DLLEXPORT_DEF bool
OXTStringAppendCodepoint (OXTStringRef self, codepoint_t p_codepoint)
{
	uindex_t t_num_units;
	unichar_t t_units[2];
	t_num_units = OXTStringCodepointToSurrogates (p_codepoint, t_units);
	return OXTStringAppendChars (self, t_units, t_num_units);
}

OXT_DLLEXPORT_DEF
bool OXTStringPrepend(OXTStringRef self, OXTStringRef p_prefix)
{
	OXTAssert(OXTStringIsMutable(self));
    
    if (__OXTStringIsIndirect(p_prefix))
        p_prefix = p_prefix -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_prefix, t_held);
    
 	// Only do the prepend now if self != prefix.
	if (self != p_prefix)
	{
        if (__OXTStringIsNative(p_prefix))
            return OXTStringPrependNativeChars(self, p_prefix -> native_chars, p_prefix -> char_count);
        
        return OXTStringPrependChars(self, p_prefix -> chars, p_prefix -> char_count);
    }
    
    // Otherwise copy and recurse.
	OXTAutoStringRef t_prefix_copy;
	if (!OXTStringCopy(p_prefix, &t_prefix_copy))
		return false;
	return OXTStringPrepend(self, *t_prefix_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringPrependSubstring(OXTStringRef self, OXTStringRef p_prefix, OXTRange p_range)
{
	OXTAssert(OXTStringIsMutable(self));

    if (__OXTStringIsIndirect(p_prefix))
        p_prefix = p_prefix -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_prefix, t_held);
    
    // Only do the prepend now if self != prefix.
	if (self != p_prefix)
	{
        __OXTStringClampRange(p_prefix, p_range);
        
        if (__OXTStringIsNative(p_prefix))
            return OXTStringPrependNativeChars(self, p_prefix -> native_chars + p_range . offset, p_range . length);
        
        return OXTStringPrependChars(self, p_prefix -> chars + p_range . offset, p_range . length);
    }
    
    // Otherwise copy substring and prepend.
	OXTAutoStringRef t_prefix_substring;
	return OXTStringCopySubstring(p_prefix, p_range, &t_prefix_substring) &&
    OXTStringPrepend(self, *t_prefix_substring);
}

OXT_DLLEXPORT_DEF
bool OXTStringPrependNativeChars(OXTStringRef self, const char_t *p_chars, uindex_t p_char_count)
{
	OXTAssert(OXTStringIsMutable(self));
	
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	// Ensure we have enough room in self - with the gap at the beginning.
	if (!__OXTStringExpandAt(self, 0, p_char_count))
		return false;
	
    if (__OXTStringIsNative(self))
    {
        OXTMemoryCopy(self -> native_chars, p_chars, p_char_count);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
	// Now copy the chars across.
	for(uindex_t i = 0; i < p_char_count; i++)
		self -> chars[i] = OXTUnicodeCharMapFromNative(p_chars[i]);
	
	__OXTStringChangedAt(self, 0, p_char_count, __OXTStringCanBeNative(self));
	
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringPrependChars(OXTStringRef self, const unichar_t *p_chars, uindex_t p_char_count)
{
	OXTAssert(OXTStringIsMutable(self));
	
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
	
    // Ensure we have enough room in self - with the gap at the end.
    if (!__OXTStringExpandAt(self, 0, p_char_count))
        return false;
    
    // If we are native, attempt a native copy of the input chars.
    if (__OXTStringIsNative(self))
    {
        bool t_not_native;
        t_not_native = false;
        for(uindex_t i = 0; i < p_char_count; i++)
            // SN-2014-05-20 [[ Bug 12344 ]] [[ Bug 12345 ]]
            // Prepending chars was appending them
            if (!OXTUnicodeCharMapToNative(p_chars[i], self -> native_chars[i]))
            {
                t_not_native = true;
                break;
            }
        
        if (!t_not_native)
        {
            self -> native_chars[self -> char_count] = '\0';
            __OXTStringChanged(self, true, true, true);
            return true;
        }
        
        // At least one of the additional chars was not native.
        __OXTStringShrinkAt(self, 0, p_char_count);
		if (!__OXTStringUnnativize(self))
		{
			return false;
		}
        return OXTStringPrependChars(self, p_chars, p_char_count);
    }
    
    // Copy the chars across recomputing whether the string can be native at
    // the same time.
    bool t_can_be_native;
    t_can_be_native = __OXTStringCopyChars(self -> chars, p_chars, p_char_count, __OXTStringCanBeNative(self));
	
	__OXTStringChangedAt(self, 0, p_char_count, t_can_be_native);
	
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringPrependNativeChar(OXTStringRef self, char_t p_char)
{
	return OXTStringPrependNativeChars(self, &p_char, 1);
}

OXT_DLLEXPORT_DEF
bool OXTStringPrependChar(OXTStringRef self, unichar_t p_char)
{
	return OXTStringPrependChars(self, &p_char, 1);
}

OXT_DLLEXPORT_DEF bool
OXTStringPrependCodepoint (OXTStringRef self, codepoint_t p_codepoint)
{
	uindex_t t_num_units;
	unichar_t t_units[2];
	t_num_units = OXTStringCodepointToSurrogates (p_codepoint, t_units);
	return OXTStringPrependChars (self, t_units, t_num_units);
}

OXT_DLLEXPORT_DEF
bool OXTStringInsert(OXTStringRef self, uindex_t p_at, OXTStringRef p_substring)
{
	OXTAssert(OXTStringIsMutable(self));

    if (__OXTStringIsIndirect(p_substring))
        p_substring = p_substring -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_substring, t_held);
    
	// Only do the insert now if self != substring.
	if (self != p_substring)
	{
        if (__OXTStringIsNative(p_substring))
            return OXTStringInsertNativeChars(self, p_at, p_substring -> native_chars, p_substring -> char_count);
        
        return OXTStringInsertChars(self, p_at, p_substring -> chars, p_substring -> char_count);
    }
    
    // Otherwise copy and recurse.
	OXTAutoStringRef t_substring_copy;
	if (!OXTStringCopy(p_substring, &t_substring_copy))
		return false;
	return OXTStringInsert(self, p_at, *t_substring_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringInsertSubstring(OXTStringRef self, uindex_t p_at, OXTStringRef p_substring, OXTRange p_range)
{
	OXTAssert(OXTStringIsMutable(self));

    if (__OXTStringIsIndirect(p_substring))
        p_substring = p_substring -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_substring, t_held);
    
	// Only do the insert now if self != substring.
	if (self != p_substring)
	{
        __OXTStringClampRange(p_substring, p_range);
        
        if (__OXTStringIsNative(p_substring))
            return OXTStringInsertNativeChars(self, p_at, p_substring -> native_chars + p_range . offset, p_range . length);
        
        return OXTStringInsertChars(self, p_at, p_substring -> chars + p_range . offset, p_range . length);
    }
    
	// Otherwise copy substring and insert.
	OXTAutoStringRef t_substring_substring;
	return OXTStringCopySubstring(p_substring, p_range, &t_substring_substring) &&
    OXTStringInsert(self, p_at, *t_substring_substring);
}

OXT_DLLEXPORT_DEF
bool OXTStringInsertNativeChars(OXTStringRef self, uindex_t p_at, const char_t *p_chars, uindex_t p_char_count)
{
	OXTAssert(OXTStringIsMutable(self));
	
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	p_at = OXTMin(p_at, self -> char_count);

	// Ensure we have enough room in self - with the gap at p_at.
	if (!__OXTStringExpandAt(self, p_at, p_char_count))
		return false;
	
    if (__OXTStringIsNative(self))
    {
        OXTMemoryCopy(self -> native_chars + p_at, p_chars, p_char_count);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
	// Now copy the chars across.
	for(uindex_t i = 0; i < p_char_count; i++)
		self -> chars[p_at + i] = OXTUnicodeCharMapFromNative(p_chars[i]);
	
	__OXTStringChangedAt(self, p_at, p_char_count, __OXTStringCanBeNative(self));
	
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringInsertChars(OXTStringRef self, uindex_t p_at, const unichar_t *p_chars, uindex_t p_char_count)
{
	OXTAssert(OXTStringIsMutable(self));

    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	p_at = OXTMin(p_at, self -> char_count);
	
	// Ensure we have enough room in self - with the gap at the p_at.
	if (!__OXTStringExpandAt(self, p_at, p_char_count))
		return false;
	
    if (__OXTStringIsNative(self))
    {
        bool t_not_native;
        t_not_native = false;
        for(uindex_t i = 0; i < p_char_count; i++)
            if (!OXTUnicodeCharMapToNative(p_chars[i], self -> native_chars[i + p_at]))
            {
                t_not_native = true;
                break;
            }
        
        if (!t_not_native)
        {
            self -> native_chars[self -> char_count] = '\0';
            __OXTStringChanged(self, true, true, true);
            return true;
        }
        
        __OXTStringShrinkAt(self, p_at, p_char_count);
		if (!__OXTStringUnnativize(self))
		{
			return false;
		}
        return OXTStringInsertChars(self, p_at, p_chars, p_char_count);
    }
    
    // Need to clamp p_at again in case number of codeunits has decreased.
    p_at = OXTMin(p_at, self -> char_count);
    
    // Copy the chars across recomputing whether the string can be native at
    // the same time.
	bool t_can_be_native;
    t_can_be_native = __OXTStringCopyChars(self -> chars + p_at, p_chars, p_char_count, __OXTStringCanBeNative(self));
	
	__OXTStringChangedAt(self, p_at, p_char_count, t_can_be_native);
	
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringInsertNativeChar(OXTStringRef self, uindex_t p_at, char_t p_char)
{
	return OXTStringInsertNativeChars(self, p_at, &p_char, 1);
}

OXT_DLLEXPORT_DEF
bool OXTStringInsertChar(OXTStringRef self, uindex_t p_at, unichar_t p_char)
{
	return OXTStringInsertChars(self, p_at, &p_char, 1);
}

OXT_DLLEXPORT_DEF bool
OXTStringInsertCodepoint (OXTStringRef self, uindex_t p_at, codepoint_t p_codepoint)
{
	uindex_t t_num_units;
	unichar_t t_units[2];
	t_num_units = OXTStringCodepointToSurrogates (p_codepoint, t_units);
	return OXTStringInsertChars (self, p_at, t_units, t_num_units);
}

OXT_DLLEXPORT_DEF
bool OXTStringRemove(OXTStringRef self, OXTRange p_range)
{
	OXTAssert(OXTStringIsMutable(self));

    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	__OXTStringClampRange(self, p_range);

	// Copy down the chars above the string taking into account the implicit
	// NUL.
	__OXTStringShrinkAt(self, p_range . offset, p_range . length);
	
    if (!__OXTStringIsNative(self))
        __OXTStringChangedAt(self, p_range . offset, 0, __OXTStringCanBeNative(self));
    else
        __OXTStringChanged(self, true, true, true);
	
	// We succeeded.
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringSubstring(OXTStringRef self, OXTRange p_range)
{
	OXTAssert(OXTStringIsMutable(self));

    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	__OXTStringClampRange(self, p_range);
    
	// Remove the surrounding chars.
    // On the left if necessary
    if (p_range . offset != 0)
    {
        __OXTStringShrinkAt(self, 0, p_range . offset);
        p_range . offset = 0;
    }
    
    // And on the right if necessary
    if (p_range . offset + p_range . length != self -> char_count)
        __OXTStringShrinkAt(self, p_range . length, self -> char_count - p_range . length);
    
    // What is true of all the characters is true of these, the rest has to be
    // looked at again.
    __OXTStringChanged(self);
    
	// We succeeded.
	return true;
}

// Makes p_range of the text (which has it) p_char_count characters long
static bool __OXTStringMakeRoomInRange(OXTStringRef self, OXTRange p_range, uindex_t p_char_count)
{
    // (The length of the whole text with the new characters isn't worked out here: it can be
    // more than an uindex_t can say. It was, and the text was taken to be shorter then.)
    if (p_char_count > p_range . length)
        return __OXTStringExpandAt(self, p_range . offset + p_range . length, p_char_count - p_range . length);
    
    if (p_char_count < p_range . length)
        __OXTStringShrinkAt(self, p_range . offset + p_char_count, p_range . length - p_char_count);
    return true;
}

bool OXTStringReplaceNativeChars(OXTStringRef self, OXTRange p_range, const char_t *p_chars, uindex_t p_char_count)
{
    OXTAssert(OXTStringIsMutable(self));
    
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    __OXTStringClampRange(self, p_range);
    
    if (!__OXTStringMakeRoomInRange(self, p_range, p_char_count))
        return false;
    
    if (__OXTStringIsNative(self))
    {
        // Copy across the replacement chars.
        OXTMemoryCopy(self -> native_chars + p_range . offset, p_chars, p_char_count);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
	// Now copy the chars across.
	for(uindex_t i = 0; i < p_char_count; i++)
		self -> chars[i + p_range . offset] = OXTUnicodeCharMapFromNative(p_chars[i]);
    
    __OXTStringChangedAt(self, p_range . offset, p_char_count, __OXTStringCanBeNative(self));
    
    // We succeeded.
    return true;
}

bool OXTStringReplaceChars(OXTStringRef self, OXTRange p_range, const unichar_t *p_chars, uindex_t p_char_count)
{
    OXTAssert(OXTStringIsMutable(self));
    
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    __OXTStringClampRange(self, p_range);
    
    if (!__OXTStringMakeRoomInRange(self, p_range, p_char_count))
        return false;
    
    if (__OXTStringIsNative(self))
    {
        bool t_not_native;
        t_not_native = false;
        for(uindex_t i = 0; i < p_char_count; i++)
            if (!OXTUnicodeCharMapToNative(p_chars[i], self -> native_chars[i + p_range . offset]))
            {
                t_not_native = true;
                break;
            }
        
        if (!t_not_native)
        {
            self -> native_chars[self -> char_count] = '\0';
            __OXTStringChanged(self, true, true, true);
            return true;
        }
        
        // (As it was before)
        if (!__OXTStringMakeRoomInRange(self, OXTRangeMake(p_range . offset, p_char_count), p_range . length))
            return false;
        
		if (!__OXTStringUnnativize(self))
		{
			return false;
		}
        return OXTStringReplaceChars(self, p_range, p_chars, p_char_count);
    }
    
    // Need to clamp range again in case the number of codeunits has decreased.
    __OXTStringClampRange(self, p_range);
    
    // Copy the chars across recomputing whether the string can be native at
    // the same time.
    bool t_can_be_native;
    t_can_be_native = __OXTStringCopyChars(self -> chars + p_range . offset, p_chars, p_char_count, __OXTStringCanBeNative(self));
    
    __OXTStringChangedAt(self, p_range . offset, p_char_count, t_can_be_native);
    
    // We succeeded.
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringReplace(OXTStringRef self, OXTRange p_range, OXTStringRef p_replacement)
{
	__OXTAssertIsMutableString(self);

    if (__OXTStringIsIndirect(p_replacement))
        p_replacement = p_replacement -> string;
    
    OXTAutoStringRef t_held;
    __OXTStringHoldIfShared(self, p_replacement, t_held);
    
	// Only do the replace now if self != substring.
	if (self != p_replacement)
	{
        if (__OXTStringIsNative(p_replacement))
            return OXTStringReplaceNativeChars(self, p_range, p_replacement -> native_chars, p_replacement -> char_count);
        
        return OXTStringReplaceChars(self, p_range, p_replacement -> chars, p_replacement -> char_count);
    }
    
    // Otherwise copy and recurse.
	OXTAutoStringRef t_replacement_copy;
	if (!OXTStringCopy(p_replacement, &t_replacement_copy))
		return false;
	return OXTStringReplace(self, p_range, *t_replacement_copy);
}

OXT_DLLEXPORT_DEF
bool OXTStringPad(OXTStringRef self, uindex_t p_at, uindex_t p_count, OXTStringRef p_value)
{
	__OXTAssertIsMutableString(self);

    if (p_value != nil && __OXTStringIsIndirect(p_value))
        p_value = p_value -> string;
    
    // A text that is padded with itself changes while it is copied from.
    OXTAutoStringRef t_value_copy;
    if (self == p_value)
    {
        if (!OXTStringCopy(p_value, &t_value_copy))
            return false;
        p_value = *t_value_copy;
    }
    
    OXTAutoStringRef t_held;
    if (p_value != nil)
        __OXTStringHoldIfShared(self, p_value, t_held);
    
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    p_at = OXTMin(p_at, self -> char_count);
    
    uindex_t t_value_length;
    t_value_length = p_value != nil ? p_value -> char_count : 1;
    if (p_count == 0 || t_value_length == 0)
        return true;
    if (p_count > INDEX_MAX / t_value_length)
        return OXTErrorThrowOutOfMemory();
    
    // A native text stays native if the other one has native characters only,
    // however that is held. (So it does when the characters are inserted.)
    OXTAutoStringRef t_native_value;
    if (__OXTStringIsNative(self) && p_value != nil && !__OXTStringIsNative(p_value))
    {
        if (__OXTStringHasNativeCharsOnly(p_value))
        {
            if (!OXTStringNativeCopy(p_value, &t_native_value))
                return false;
            p_value = *t_native_value;
        }
        else if (!__OXTStringUnnativize(self))
            return false;
    }
    
    if (!__OXTStringExpandAt(self, p_at, p_count * t_value_length))
        return false;
    
    if (p_value == nil)
    {
        __OXTStringChanged(self, false, false, __OXTStringIsNative(self));
        return true;
    }
    
    if (__OXTStringIsNative(self))
    {
        for(uindex_t i = 0; i < p_count; i++)
            OXTMemoryCopy(self -> native_chars + p_at + i * t_value_length, p_value -> native_chars, t_value_length);
        __OXTStringChanged(self, true, true, true);
        return true;
    }
    
    bool t_can_be_native;
    t_can_be_native = __OXTStringCanBeNative(self) && __OXTStringCanBeNative(p_value);
    for(uindex_t i = 0; i < p_count; i++)
    {
        unichar_t *t_target;
        t_target = self -> chars + p_at + i * t_value_length;
        if (__OXTStringIsNative(p_value))
            OXTUnicodeCharsMapFromNative(p_value -> native_chars, t_value_length, t_target);
        else
            OXTMemoryCopy(t_target, p_value -> chars, t_value_length * sizeof(unichar_t));
    }
    __OXTStringChanged(self, false, false, t_can_be_native);
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringResolvesLeftToRight(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (OXTStringIsNative(self) || OXTStringCanBeNative(self))
        return true;
    
    return OXTBidiFirstStrongIsolate(self, 0) == 0;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTStringAppendFormat(OXTStringRef self, const char *p_format, ...)
{
	bool t_success;
	va_list t_args;
	va_start(t_args, p_format);
	t_success = OXTStringAppendFormatV(self, p_format, t_args);
	va_end(t_args);
	return t_success;
}

OXT_DLLEXPORT_DEF
bool OXTStringAppendFormatV(OXTStringRef self, const char *p_format, va_list p_args)
{
	__OXTAssertIsMutableString(self);

	OXTAutoStringRef t_formatted_string;
	if (!OXTStringFormatV(&t_formatted_string, p_format, p_args))
		return false;

	return OXTStringAppend(self, *t_formatted_string);
}

////////////////////////////////////////////////////////////////////////////////

static void split_find_end_of_element_native(const char_t *sptr, const char_t *eptr, const char_t *del, uindex_t p_del_length, const char_t*& r_end_ptr, OXTStringOptions p_options)
{
	/* Empty delimiters are never found */
	if (0 == p_del_length)
	{
		r_end_ptr = eptr;
		return;
	}

	while(sptr < eptr - p_del_length + 1)
	{
        // Compute the length of the shared prefix at the current offset.
		size_t t_prefix_length;
        t_prefix_length = __OXTNativeOp_SharedPrefix(sptr,
                                                  (size_t)(eptr - sptr),
                                                  del,
                                                  p_del_length,
                                                  p_options);
		if (t_prefix_length == p_del_length)
		{
			r_end_ptr = sptr;
			return;
		}
        
		sptr += 1;
	}
	r_end_ptr = eptr;
}

static bool split_is_at_native(const char_t *sptr, const char_t *eptr, const char_t *del, uindex_t p_del_length, OXTStringOptions p_options)
{
	/* Empty delimiters are never found */
	return p_del_length != 0 &&
	       (size_t)(eptr - sptr) >= p_del_length &&
	       __OXTNativeOp_SharedPrefix(sptr, (size_t)(eptr - sptr), del, p_del_length, p_options) == p_del_length;
}

static void split_find_end_of_element_and_key_native(const char_t *sptr, const char_t *eptr, const char_t *del, uindex_t p_del_length, const char_t *key, uindex_t p_key_length, const char_t*& r_key_ptr, const char_t *& r_end_ptr, OXTStringOptions p_options)
{
	for(; sptr < eptr; sptr++)
	{
		if (split_is_at_native(sptr, eptr, key, p_key_length, p_options))
		{
			r_key_ptr = sptr;
			split_find_end_of_element_native(sptr, eptr, del, p_del_length, r_end_ptr, p_options);
			return;
		}
		
		if (split_is_at_native(sptr, eptr, del, p_del_length, p_options))
			break;
	}
	
	/* An element without the key's delimiter is a key */
	r_key_ptr = sptr;
	r_end_ptr = sptr;
}

bool OXTStringSplitNative(OXTStringRef self, OXTStringRef p_elem_del, OXTStringRef p_key_del, OXTStringOptions p_options, OXTArrayRef& r_array)
{
	OXTAutoArrayRef t_array;
	if (!OXTArrayCreateMutable(&t_array))
		return false;

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_elem_del))
        p_elem_del = p_elem_del -> string;
    
    
    const char_t *t_sptr;
    const char_t *t_eptr;
    t_sptr = self -> native_chars;
    t_eptr = self -> native_chars + self -> char_count;
    
	if (p_key_del == nil)
	{
        uindex_t t_index;
		t_index = 1;
        
        for(;;)
        {
            const char_t *t_element_end = NULL;
            split_find_end_of_element_native(t_sptr, t_eptr, p_elem_del -> native_chars, p_elem_del -> char_count, t_element_end, p_options);
            
            OXTAutoStringRef t_string;
            if (!OXTStringCreateWithNativeChars(t_sptr, t_element_end - t_sptr, &t_string))
                return false;
            
            if (!OXTArrayStoreValueAtIndex(*t_array, t_index, *t_string))
                return false;
            
            if (t_element_end + p_elem_del -> char_count >= t_eptr)
                break;
            
            t_index += 1;
            
            t_sptr = t_element_end + p_elem_del -> char_count;
        }
	}
	else
	{
        if (__OXTStringIsIndirect(p_key_del))
            p_key_del = p_key_del -> string;
        
		for(;;)
		{
			const char_t *t_element_end = NULL;
			const char_t *t_key_end = NULL;

            split_find_end_of_element_and_key_native(t_sptr, t_eptr, p_elem_del -> native_chars, p_elem_del -> char_count, p_key_del -> native_chars, p_key_del -> char_count, t_key_end, t_element_end, p_options);
            
			OXTNewAutoNameRef t_name;
			if (!OXTNameCreateWithNativeChars(t_sptr, t_key_end - t_sptr, &t_name))
				return false;
            
			if ((size_t)(t_element_end - t_key_end) >= p_key_del -> char_count)
				t_key_end += p_key_del -> char_count;

			OXTAutoStringRef t_string;
			if (!OXTStringCreateWithNativeChars(t_key_end, t_element_end - t_key_end, &t_string))
				return false;
            
			if (!OXTArrayStoreValue(*t_array, true, *t_name, *t_string))
				return false;
            
			if (t_element_end + p_elem_del -> char_count >= t_eptr)
				break;
            
			t_sptr = t_element_end + p_elem_del -> char_count;
		}
	}
    
	if (!OXTArrayCopy(*t_array, r_array))
		return false;
    
	return true;
}

bool OXTStringFindAndReplaceChar(OXTStringRef self, char_t p_pattern, char_t p_replacement, OXTStringOptions p_options)
{
	__OXTAssertIsMutableString(self);

	// Ensure the string is not indirect
	if (__OXTStringIsIndirect(self))
		if (!__OXTStringResolveIndirect(self))
			return false;
	
	if (p_options == kOXTStringOptionCompareExact || p_options == kOXTStringOptionCompareNonliteral)
	{
		// Simplest case, just substitute pattern for replacement.
		for(uindex_t i = 0; i < self -> char_count; i++)
			if (self -> native_chars[i] == p_pattern)
				self -> native_chars[i] = p_replacement;
	}
	else
	{
		char_t t_from;
		t_from = __OXTNativeChar_Fold(p_pattern);
        
		// Now substitute pattern for replacement, taking making sure its a caseless compare.
		for(uindex_t i = 0; i < self -> char_count; i++)
			if (__OXTNativeChar_Fold(self -> native_chars[i]) == t_from)
				self -> native_chars[i] = p_replacement;
	}
    
	// Whatever was known about the string as a number no longer holds.
	self -> flags &= ~(kOXTStringFlagHasNumber | kOXTStringFlagIsNotNumber | kOXTStringFlagIsRounded);
    
	return true;
}

// Makes the buffer that a replacement puts its result together in larger, if
// p_space_needed more characters and a NUL do not fit in it.
template<typename CharType>
static bool __OXTStringExpandOutput(CharType*& x_output, uindex_t p_output_length, uindex_t p_space_needed, uindex_t& x_capacity)
{
	// OXT-Beyond: a string's length must fit into an index_t (see
	// __OXTStringExpandAt). For a longer one, the capacity became 0 and was
	// doubled for ever.
	if (p_space_needed > INDEX_MAX - 1 - p_output_length)
		return OXTErrorThrowOutOfMemory();
	
	uindex_t t_needed;
	t_needed = p_output_length + p_space_needed + 1;
	if (t_needed <= x_capacity)
		return true;
	
	// MW-2015-05-26: [[ Bug 15352 ]] Allocate more memory
	uindex_t t_capacity;
	t_capacity = x_capacity != 0 ? x_capacity : 4096;
	while(t_needed > t_capacity)
		t_capacity *= 2;
	
	if (!OXTMemoryReallocate(x_output, size_t(t_capacity) * sizeof(CharType), x_output))
		return false;
	
	x_capacity = t_capacity;
	return true;
}

bool OXTStringFindAndReplaceNative(OXTStringRef self, OXTStringRef p_pattern, OXTStringRef p_replacement, OXTStringOptions p_options)
{
	__OXTAssertIsMutableString(self);
	
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    if (__OXTStringIsIndirect(p_replacement))
        p_replacement = p_replacement -> string;
    
    if (__OXTStringIsIndirect(p_pattern))
        p_pattern = p_pattern -> string;
    
	if (p_pattern -> char_count == 1 && p_replacement -> char_count == 1)
		return OXTStringFindAndReplaceChar(self, p_pattern -> native_chars[0], p_replacement -> native_chars[0], p_options);
    
	if (self -> char_count != 0)
	{
		char_t *t_output;
		uindex_t t_output_length;
		uindex_t t_output_capacity;
		uindex_t t_offset;
        
		t_output = nil;
		t_output_length = 0;
		t_output_capacity = 0;
		t_offset = 0;
        
		for(;;)
		{
			// Search for the next occurence of from in whole.
			uindex_t t_next_offset;
			bool t_found;
            // AL-2014-05-23: [[ Bug 12482 ]] Pass through string options themselves, rather than a bool.
			t_found = OXTStringFirstIndexOf(self, p_pattern, t_offset, p_options, t_next_offset);
            
			// If we found an instance of from, then we need space for to; otherwise,
			// we update the offset, and need just room up to it.
			uindex_t t_space_needed;
			if (t_found)
				t_space_needed = (t_next_offset - t_offset) + p_replacement -> char_count;
			else
			{
				t_next_offset = self -> char_count;
				t_space_needed = t_next_offset - t_offset;
			}
            
			// Expand the buffer as necessary.
			if (!__OXTStringExpandOutput(t_output, t_output_length, t_space_needed, t_output_capacity))
			{
				OXTMemoryDeallocate(t_output);
				return false;
			}
			// Copy in self, up to the offset.
			memcpy(t_output + t_output_length, self -> native_chars + t_offset, t_next_offset - t_offset);
			t_output_length += t_next_offset - t_offset;
            
			// No more occurences were found, so we are done.
			if (!t_found)
				break;
            
			// Now copy in replacement.
			memcpy(t_output + t_output_length, p_replacement -> native_chars, p_replacement -> char_count);
			t_output_length += p_replacement -> char_count;
            
			// Update offset
			t_offset = t_next_offset + p_pattern -> char_count;	
		}
        
		// Add the implicit NUL
		t_output[t_output_length] = '\0';
        
		OXTMemoryDeleteArray(self -> native_chars);
        
		self -> native_chars = t_output;
		self -> char_count = t_output_length;
		// OXT-Beyond: less the NUL's place, or a text that grew to exactly
		// the size of the block had its NUL behind it
		self -> capacity = t_output_capacity - 1;
	}
    
    __OXTStringChanged(self, true, true, true);
	return true;
}

////////////////////////////////////////////////////////////////////////////////

static void split_find_end_of_element(const void *sptr, uindex_t length, bool native, const void* p_del, uindex_t p_del_length, bool p_del_native, OXTStringOptions p_options, uindex_t& r_end_offset, uindex_t& r_found_length)
{
	bool t_found;
    OXTRange t_found_range;
    t_found = OXTUnicodeFind(sptr, length, native, p_del, p_del_length, p_del_native, (OXTUnicodeCompareOption)p_options, t_found_range);

    if (!t_found)
    {
        r_end_offset = length;
        r_found_length = 0;
        return;
    }
    
    r_end_offset = t_found_range . offset;
    r_found_length = t_found_range . length;
}

// OXT-Beyond: where the key's delimiter comes next, in what is left of the text.
//   It is kept from one element to the next.
struct split_next_key_t
{
    bool known;
    bool found;
    OXTRange range;
};

static void split_find_end_of_element_and_key(const void *sptr, uindex_t length, bool native, const void *p_del, uindex_t p_del_length, bool p_del_native, const void *p_key, uindex_t p_key_length, bool p_key_native, OXTStringOptions p_options, split_next_key_t& x_next_key, uindex_t& r_key_end, uindex_t& r_element_end, uindex_t& r_del_found_length, uindex_t& r_key_found_length)
{
	bool t_del_found;
    OXTRange t_del_found_range;
    
    t_del_found = OXTUnicodeFind(sptr, length, native, p_del, p_del_length, p_del_native, (OXTUnicodeCompareOption)p_options, t_del_found_range);
    // SN-2014-07-29: [[ Bug 13018 ]] Use t_key_found_range for the key, not t_del_found_range
    if (!x_next_key.known)
    {
        x_next_key.found = OXTUnicodeFind(sptr, length, native, p_key, p_key_length, p_key_native, (OXTUnicodeCompareOption)p_options, x_next_key.range);
        x_next_key.known = true;
    }

	if (!t_del_found)
	{
		r_element_end = length;
		r_del_found_length = 0;
	}
	else
	{
		r_element_end = t_del_found_range.offset;
		r_del_found_length = t_del_found_range.length;
	}

	/* Deal with the possibility that the delimiter was found before the key */
	if (!x_next_key.found ||
	    r_element_end < x_next_key.range.offset)
	{
		r_key_end = r_element_end;
		r_key_found_length = 0;
	}
	else
	{
		r_key_end = x_next_key.range.offset;
		r_key_found_length = x_next_key.range.length;
	}
	
	// What is left of the text begins behind this element. A key's delimiter
	// that comes later is still the next one there; if there is none at all,
	// none comes later. To look for it at each element would read the rest of
	// the text each time that it is far away.
	uindex_t t_taken;
	t_taken = r_element_end + r_del_found_length;
	if (x_next_key.found)
	{
		if (x_next_key.range.offset < t_taken)
			x_next_key.known = false;
		else
			x_next_key.range.offset -= t_taken;
	}
}

OXT_DLLEXPORT_DEF
bool OXTStringSplit(OXTStringRef self, OXTStringRef p_elem_del, OXTStringRef p_key_del, OXTStringOptions p_options, OXTArrayRef& r_array)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_elem_del);
	if (nil != p_key_del)
		__OXTAssertIsString(p_key_del);


    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // SN-2014-03-24: [[ SplitWithStrings ]] No longer checks whether the delimiter is actually 1-char long.
	if (self -> char_count == 0)
	{
		r_array = OXTValueRetain(kOXTEmptyArray);
		return true;
	}
    
    if (__OXTStringIsNative(self))
    {
        if (OXTStringIsNative(p_elem_del) && (p_key_del == nil || OXTStringIsNative(p_key_del)))
            return OXTStringSplitNative(self, p_elem_del, p_key_del, p_options, r_array);
    }

    OXTAutoArrayRef t_array;
	if (!OXTArrayCreateMutable(&t_array))
		return false;
    
    if (__OXTStringIsIndirect(p_elem_del))
        p_elem_del = p_elem_del -> string;
    
	const void *t_echar, *t_kchar;
    bool del_native, key_native;
    del_native = __OXTStringIsNative(p_elem_del);
	t_echar = p_elem_del -> chars;

	if (p_key_del != nil)
    {
        if (__OXTStringIsIndirect(p_key_del))
            p_key_del = p_key_del -> string;
        
        key_native = __OXTStringIsNative(p_key_del);
		t_kchar = p_key_del -> chars;
    }

	const void *t_sptr;
    bool self_native = __OXTStringIsNative(self);

    uindex_t t_del_length = __OXTStringGetLength(p_elem_del);
    
    if (self_native)
        t_sptr = self -> native_chars;
    else
        t_sptr = self -> chars;
    
    uindex_t t_offset, t_to_end;
    t_to_end = self -> char_count;
    t_offset = 0;
	if (p_key_del == nil)
	{
		uindex_t t_index;
		t_index = 1;
		for(;;)
		{
            uindex_t t_found_del_length, t_end_offset;
            
            split_find_end_of_element(t_sptr, t_to_end, self_native, t_echar, t_del_length, del_native, p_options, t_end_offset, t_found_del_length);
			
			OXTAutoStringRef t_string;
			if (!OXTStringCopySubstring(self, OXTRangeMake(t_offset, t_end_offset), &t_string))
				return false;

			if (!OXTArrayStoreValueAtIndex(*t_array, t_index, *t_string))
				return false; 

			if (t_end_offset + t_found_del_length >= t_to_end)
				break;

			t_index += 1;
            
            t_offset += t_end_offset + t_found_del_length;
			t_sptr = (const char *)t_sptr + (self_native ? t_end_offset + t_found_del_length : 2 * (t_end_offset + t_found_del_length));
            t_to_end -= (t_end_offset + t_found_del_length);
		}
	}
	else
	{
        uindex_t t_key_length = __OXTStringGetLength(p_key_del);
        split_next_key_t t_next_key;
        t_next_key.known = false;
		for(;;)
		{
            uindex_t t_found_del_length, t_found_key_length, t_key_end, t_element_end;

            split_find_end_of_element_and_key(t_sptr, t_to_end, self_native, t_echar, t_del_length, del_native, t_kchar, t_key_length, key_native, p_options, t_next_key, t_key_end, t_element_end, t_found_del_length, t_found_key_length);
			
			OXTAutoStringRef t_key_string;
			if (!OXTStringCopySubstring(self, OXTRangeMake(t_offset, t_key_end), &t_key_string))
				return false;
            
            OXTNewAutoNameRef t_key_name;
            if (!OXTNameCreate(*t_key_string, &t_key_name))
                return false;

			if (t_element_end - t_key_end >= t_found_key_length)
				t_key_end += t_found_key_length;

			OXTAutoStringRef t_string;
			if (!OXTStringCopySubstring(self, OXTRangeMake(t_offset + t_key_end, t_element_end - t_key_end), &t_string))
				return false;

			if (!OXTArrayStoreValue(*t_array, true, *t_key_name, *t_string))
				return false;

			if (t_element_end + t_found_del_length >= t_to_end)
				break;

            t_offset += t_element_end + t_found_del_length;
			t_sptr = (const char *)t_sptr + (self_native ? t_element_end + t_found_del_length : 2 * (t_element_end + t_found_del_length));
            t_to_end -= (t_element_end + t_found_del_length);
		}
	}

	if (!OXTArrayCopy(*t_array, r_array))
		return false;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringSplitByDelimiter(OXTStringRef self, OXTStringRef p_elem_del, OXTStringOptions p_options, OXTProperListRef& r_list)
{
	__OXTAssertIsString(self);
	__OXTAssertIsString(p_elem_del);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    // SN-2014-03-24: [[ SplitWithStrings ]] No longer checks whether the delimiter is actually 1-char long.
	if (self -> char_count == 0)
	{
		r_list = OXTValueRetain(kOXTEmptyProperList);
		return true;
	}
    
    if (OXTStringIsNative(self))
    {
        if (OXTStringIsNative(p_elem_del))
            return OXTStringSplitByDelimiterNative(self, p_elem_del, p_options, r_list);
    }
    
    if (__OXTStringIsIndirect(p_elem_del))
        p_elem_del = p_elem_del -> string;
    
	const void *t_echar;
    bool del_native;
    del_native = OXTStringIsNative(p_elem_del);
	t_echar = p_elem_del -> chars;
    
    
	const void *t_sptr;
    bool self_native = OXTStringIsNative(self);
    
    uindex_t t_del_length = OXTStringGetLength(p_elem_del);
    
    if (self_native)
        t_sptr = self -> native_chars;
    else
        t_sptr = self -> chars;
    
    uindex_t t_offset, t_to_end;
    t_to_end = self -> char_count;
    t_offset = 0;

    OXTAutoStringRefArray t_strings;
    for(;;)
    {
        uindex_t t_found_del_length, t_end_offset;
        
        split_find_end_of_element(t_sptr, t_to_end, self_native, t_echar, t_del_length, del_native, p_options, t_end_offset, t_found_del_length);
        
        OXTAutoStringRef t_string;
        if (!OXTStringCopySubstring(self, OXTRangeMake(t_offset, t_end_offset), &t_string))
        {
            return false;
        }
        
        if (!t_strings.Push(*t_string))
        {
            return false;
        }
                
        if (t_end_offset + t_found_del_length >= t_to_end)
            break;
        
        t_offset += t_end_offset + t_found_del_length;
        t_sptr = (const char *)t_sptr + (self_native ? t_end_offset + t_found_del_length : 2 * (t_end_offset + t_found_del_length));
        t_to_end -= (t_end_offset + t_found_del_length);
    }
    
    return t_strings.TakeAsProperList(r_list);
}

static bool
OXTStringSplitByDelimiterNative(OXTStringRef self, OXTStringRef p_elem_del, OXTStringOptions p_options, OXTProperListRef& r_list)
{
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsIndirect(p_elem_del))
        p_elem_del = p_elem_del -> string;
    
    const char_t *t_sptr;
    const char_t *t_eptr;
    t_sptr = self -> native_chars;
    t_eptr = self -> native_chars + self -> char_count;
    
    bool t_success;
    t_success = true;
    
    OXTAutoStringRefArray t_strings;
    for(;;)
    {
        const char_t *t_element_end = NULL;
        split_find_end_of_element_native(t_sptr, t_eptr, p_elem_del -> native_chars, p_elem_del -> char_count, t_element_end, p_options);
        
        OXTAutoStringRef t_string;
        if (!OXTStringCreateWithNativeChars(t_sptr, t_element_end - t_sptr, &t_string))
        {
            return false;
        }
        
        if (!t_strings.Push(*t_string))
        {
            return false;
        }
        
        if (t_element_end + p_elem_del -> char_count >= t_eptr)
            break;
        
        if (!t_success)
            break;
        
        t_sptr = t_element_end + p_elem_del -> char_count;
    }
    
    return t_strings.TakeAsProperList(r_list);
}

OXT_DLLEXPORT_DEF
bool OXTStringFindAndReplaceChar(OXTStringRef self, codepoint_t p_pattern, codepoint_t p_replacement, OXTStringOptions p_options)
{
	__OXTAssertIsMutableString(self);

    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
	// Can the replacement be done in-place? Reasons it might not be possible:
    //
    //  (x) The UTF-16 encoding of the codepoints are different lengths
    //  (x) Normalisation is required and one or both codepoints are composed
    //  (x) Case folding is required and the case mapping is not simple
    //
    if
    (
        // Either character is outside the BMP
        (p_pattern > UNICHAR_MAX || p_replacement > UNICHAR_MAX)
     
        // Normalisation or case-folding has been requested
        || (p_options != kOXTStringOptionCompareExact)
    )
    {
        // Do it via the slow-path full string replacement
        OXTAutoStringRef t_pattern, t_replacement;
        unichar_t t_buffer[2];
        OXTMust(OXTStringCreateWithChars(t_buffer, OXTStringCodepointToSurrogates(p_pattern, t_buffer), &t_pattern));
        OXTMust(OXTStringCreateWithChars(t_buffer, OXTStringCodepointToSurrogates(p_replacement, t_buffer), &t_replacement));
        return OXTStringFindAndReplace(self, *t_pattern, *t_replacement, p_options);
    }
    
    // The options must be kOXTStringOptionCompareExact
    char_t t_native_replacement;
    bool t_replacement_is_native;
    t_replacement_is_native = OXTUnicodeCharMapToNative(p_replacement, t_native_replacement);
    
    if (__OXTStringIsNative(self))
    {
        // A character that has no native one is not in a native text.
        char_t t_native_pattern;
        if (!OXTUnicodeCharMapToNative(p_pattern, t_native_pattern))
            return true;
        
        if (t_replacement_is_native)
        {
            for (uindex_t i = 0; i < self -> char_count; i++)
                if (self -> native_chars[i] == t_native_pattern)
                    self -> native_chars[i] = t_native_replacement;
            
            __OXTStringChanged(self, true, true, true);
            return true;
        }
        
        if (!__OXTStringUnnativize(self))
            return false;
    }
    
    for (uindex_t i = 0; i < self -> char_count; i++)
        if (self -> chars[i] == p_pattern)
            self -> chars[i] = p_replacement;
    
    __OXTStringChanged(self, false, false, __OXTStringCanBeNative(self) && t_replacement_is_native);
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringFindAndReplace(OXTStringRef self, OXTStringRef p_pattern, OXTStringRef p_replacement, OXTStringOptions p_options)
{
	__OXTAssertIsMutableString(self);
	__OXTAssertIsString(p_pattern);
	__OXTAssertIsString(p_replacement);

    if (__OXTStringIsIndirect(p_pattern))
        p_pattern = p_pattern -> string;
    
    if (__OXTStringIsIndirect(p_replacement))
        p_replacement = p_replacement -> string;
    
    // Empty is in no text.
    if (__OXTStringIsEmpty(p_pattern))
        return true;
    
    OXTAutoStringRef t_held_pattern, t_held_replacement;
    __OXTStringHoldIfShared(self, p_pattern, t_held_pattern);
    __OXTStringHoldIfShared(self, p_replacement, t_held_replacement);
    
    // Ensure the string is not indirect.
    if (__OXTStringIsIndirect(self))
        if (!__OXTStringResolveIndirect(self))
            return false;
    
    if (__OXTStringIsNative(self))
    {
        if (__OXTStringIsNative(p_pattern))
        {
            if (__OXTStringIsNative(p_replacement))
                return OXTStringFindAndReplaceNative(self, p_pattern, p_replacement, p_options);
        }
        else if (__OXTStringCantBeEqualToNative(p_pattern, p_options))
            return true;
    }

	if (!__OXTStringUnnativize(self))
	{
		return false;
	}

	if (self -> char_count != 0)
	{
		strchar_t *t_output;
		uindex_t t_output_length;
		uindex_t t_output_capacity;
		t_output = nil;
		t_output_length = 0;
		t_output_capacity = 0;
		
		OXTRange t_range;
		t_range . offset = 0;
		t_range . length = self -> char_count;

		for(;;)
		{
			OXTRange t_found_range;
			
			// Search for the next occurence of from in whole.
			bool t_found;
			t_found = OXTStringFind(self, t_range, p_pattern, p_options, &t_found_range);
			
			// If we found an instance of from, then we need space for to; otherwise,
			// we update the offset, and need just room up to it.
			uindex_t t_space_needed;
			if (t_found)
				t_space_needed = (t_found_range.offset - t_range.offset) + p_replacement -> char_count;
			else
			{
				t_found_range.offset = self -> char_count;
				t_space_needed = t_found_range.offset - t_range.offset;
			}

			// Expand the buffer as necessary.
			if (!__OXTStringExpandOutput(t_output, t_output_length, t_space_needed, t_output_capacity))
			{
				OXTMemoryDeallocate(t_output);
				return false;
			}
			// Copy in self, up to the offset.
			memcpy(t_output + t_output_length, self -> chars + t_range.offset, (t_found_range.offset - t_range.offset) * sizeof(strchar_t));
			t_output_length += t_found_range.offset - t_range.offset;

			// No more occurences were found, so we are done.
			if (!t_found)
				break;
				
			// Now copy in replacement.
            if (__OXTStringIsNative(p_replacement))
                OXTUnicodeCharsMapFromNative(p_replacement -> native_chars, p_replacement -> char_count, t_output + t_output_length);
            else
                memcpy(t_output + t_output_length, p_replacement -> chars, p_replacement -> char_count * sizeof(strchar_t));
			t_output_length += p_replacement -> char_count;

			// Update offset
			t_range.offset = t_found_range.offset + t_found_range.length;
            if (t_range.offset >= self -> char_count)
                break;
		}
	
		// Add the implicit NUL
		t_output[t_output_length] = '\0';

		OXTMemoryDeleteArray(self -> chars);

		self -> chars = t_output;
		self -> char_count = t_output_length;
		self -> capacity = t_output_capacity - 1;
		
		__OXTStringChanged(self, false, false, __OXTStringCanBeNative(self) && __OXTStringCanBeNative(p_replacement));
	}
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringWildcardMatch(OXTStringRef source, OXTRange source_range, OXTStringRef pattern, OXTStringOptions p_options)
{
	__OXTAssertIsString(source);
	__OXTAssertIsString(pattern);

    if (__OXTStringIsIndirect(source))
        source = source -> string;
    
    if (__OXTStringIsIndirect(pattern))
        pattern = pattern -> string;
    
    __OXTStringClampRange(source, source_range);
    
    bool source_native = __OXTStringIsNative(source);
    
    const void *source_chars;
    if (source_native)
        source_chars = source -> native_chars + source_range . offset;
    else
        source_chars = source -> chars + source_range . offset;

    return OXTUnicodeWildcardMatch(source_chars, source_range . length, source_native, pattern -> chars, pattern -> char_count, __OXTStringIsNative(pattern), (OXTUnicodeCompareOption)p_options);

}

////////////////////////////////////////////////////////////////////////////////

void __OXTStringDestroy(__OXTString *self)
{
    if (__OXTStringIsIndirect(self))
    {
        OXTValueRelease(self -> string);
    }
    else
    {
        if (__OXTStringIsNative(self))
            OXTMemoryDeleteArray(self -> native_chars);
        else
            OXTMemoryDeleteArray(self -> chars);
    }
}

bool __OXTStringCopyDescription(__OXTString *self, OXTStringRef& r_desc)
{
	return OXTStringFormat(r_desc, "\"%@\"", self);
}

hash_t __OXTStringHash(__OXTString *self)
{
	return OXTStringHash(self, kOXTStringOptionCompareExact);
}

bool __OXTStringIsEqualTo(__OXTString *self, __OXTString *p_other_self)
{
	return OXTStringIsEqualTo(self, p_other_self, kOXTStringOptionCompareExact);
}

bool __OXTStringImmutableCopy(__OXTString* self, bool p_release, __OXTString*& r_immutable_value)
{
	if (!p_release)
		return OXTStringCopy(self, r_immutable_value);

	return OXTStringCopyAndRelease(self, r_immutable_value);
}

////////////////////////////////////////////////////////////////////////////////

static void __OXTStringClampRange(OXTStringRef self, OXTRange& x_range)
{
	uindex_t t_left, t_right;
	t_left = OXTMin(x_range . offset, self -> char_count);
	t_right = OXTMin(x_range . offset + OXTMin(x_range . length, UINDEX_MAX - x_range . offset), self -> char_count);
	x_range . offset = t_left;
	x_range . length = t_right - t_left;
}

/*static uindex_t *__OXTStringGetCapacityPtr(OXTStringRef self)
{
	// In mutable strings, the capacity is stored after the chars at the
	// first aligned location.
	uindex_t *t_capacity_ptr;
	t_capacity_ptr = (uindex_t *)(self -> chars + ((self -> char_count + sizeof(uindex_t) - 1) & ~(sizeof(uindex_t) - 1)));
	return t_capacity_ptr;
}*/

static uindex_t __OXTStringGetCapacity(OXTStringRef self)
{
	return self -> capacity;

	/*if (self -> chars != nil)
		return *(__OXTStringGetCapacityPtr(self));

	// An uninitialized string (or one that has had its buffer deleted) will
	// have no chars ptr, so just return 0.
	return 0;*/
}

static bool __OXTStringExpandAt(OXTStringRef self, uindex_t p_at, uindex_t p_count)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
	// Fetch the capacity.
	uindex_t t_capacity;
	t_capacity = __OXTStringGetCapacity(self);

	/* Overflow check.  A string's length needs to fit into an
	 * index_t, because sometimes negative indices are used.  Ensure that the
	 * length of the expanded string (including a null byte) fits. */
	if (INDEX_MAX == p_count || INDEX_MAX - p_count - 1 < self->char_count)
	{
		return OXTErrorThrowOutOfMemory();
	}
	
	// (OXT-Beyond: the one above lets more than INDEX_MAX characters at once through, for a text
	// with few or none before them. That works as long as an uindex_t can say how many they are
	// together with the NUL. With more, the block was made as large as what was over.)
	if (p_count >= UINDEX_MAX - self->char_count)
		return OXTErrorThrowOutOfMemory();

	/* Overflow check.  A string's total storage size must fit into a
	 * size_t.  The maximum capacity (i.e. number of chars) depends on whether it's a
	 * Unicode (multibyte) or native (unibyte) string representation. */
	size_t t_capacity_limit =
		SIZE_MAX / (__OXTStringIsNative(self) ? sizeof(char_t) : sizeof(unichar_t));
	if (t_capacity_limit == p_count || t_capacity_limit - p_count - 1 < self->char_count)
	{
		return OXTErrorThrowOutOfMemory();
	}

	// (OXT-Beyond: nothing to add needs no room)
	if (p_count == 0 && self -> chars != nil)
		return true;

	// The capacity field stores the total number of chars that could fit not
	// including the implicit NUL, so if we fit, we can fast-track.
	if (t_capacity != 0 && self -> char_count + p_count <= t_capacity)
	{
		// (a capacity is that of a block)
		OXTAssert(self -> chars != nil);

		// Shift up the chars above - including the implicit NUL.
        if (__OXTStringIsNative(self))
            OXTMemoryMove(self -> native_chars + p_at + p_count, self -> native_chars + p_at, ((self -> char_count + 1) - p_at));
        else
            OXTMemoryMove(self -> chars + p_at + p_count, self -> chars + p_at, ((self -> char_count + 1) - p_at) * sizeof(unichar_t));

		// Increase the char_count.
		self -> char_count += p_count;
		
		// Rewrite the capacity.
		//*(__OXTStringGetCapacityPtr(self)) = t_capacity;

		// We succeeded.
		return true;
	}

	// If we get here then we need to reallocate first.

	// The new block's size - at least current length + inserted length +
	// implicit NUL. (OXT-Beyond: how much more is __OXTMemoryGrow's decision.)
	uindex_t t_new_capacity;
	bool t_is_growing;
	t_is_growing = t_capacity != 0 && (self -> flags & kOXTStringFlagIsGrowing) != 0;

	// Reallocate and shift up the chars above - including the implicit NUL.
    if (__OXTStringIsNative(self))
    {
        if (!__OXTMemoryGrow(self -> native_chars, self -> char_count + p_count + 1, p_count, t_is_growing, t_new_capacity))
            return false;
        
    	OXTMemoryMove(self -> native_chars + p_at + p_count, self -> native_chars + p_at, ((self -> char_count + 1) - p_at));
    }
    else
    {
        if (!__OXTMemoryGrow(self -> chars, self -> char_count + p_count + 1, p_count, t_is_growing, t_new_capacity))
            return false;
        
        OXTMemoryMove(self -> chars + p_at + p_count, self -> chars + p_at, ((self -> char_count + 1) - p_at) * sizeof(unichar_t));
    }

	// Increase the char_count.
	self -> char_count += p_count;

	// Update the capacity - notice that we shave off the capacity field itself
	// since it represents the char capacity rather than the size of the alloc'd
	// block. We also shave off room for the implicit NUL.
	self -> capacity = t_new_capacity - 1;
	//*(__OXTStringGetCapacityPtr(self)) = t_new_capacity - 1 - sizeof(uindex_t);

	// The second time that a block has become too small is remembered.
	if (t_capacity != 0)
		self -> flags |= kOXTStringFlagIsGrowing;
	else
		self -> flags &= ~kOXTStringFlagIsGrowing;

	// We succeeded.
	return true;
}

static void __OXTStringShrinkAt(OXTStringRef self, uindex_t p_at, uindex_t p_count)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
	// Shift the chars above 'at' down to remove 'count', remembering to include
	// the implicit NUL.
    if (__OXTStringIsNative(self))
        OXTMemoryMove(self -> native_chars + p_at, self -> native_chars + (p_at + p_count), (self -> char_count - (p_at + p_count) + 1));
    else
        OXTMemoryMove(self -> chars + p_at, self -> chars + (p_at + p_count), (self -> char_count - (p_at + p_count) + 1) * sizeof(strchar_t));

	// Now adjust the length of the string.
	self -> char_count -= p_count;

	// TODO: Shrink the buffer if its too big.
}

static bool
__OXTStringNativize(OXTStringRef self)
{
	uindex_t t_char_count;
	return __OXTStringNativize(self, t_char_count);
}

static bool __OXTStringNativize(OXTStringRef self, uindex_t & r_char_count)
{
	if (__OXTStringIsIndirect(self) &&
	    !__OXTStringResolveIndirect(self))
	{
		return false;
	}
    
    if (__OXTStringIsNative(self))
	{
		r_char_count = self -> char_count;
		return true;
	}
    
    bool t_not_native;
    t_not_native = false;
    
	OXTAutoArray<char_t> chars;
	if (!chars.New(self -> char_count + 1))
	{
		return false;
	}
    
    for(uindex_t i = 0; i < self -> char_count; i++)
        if (!OXTUnicodeCharMapToNative(self -> chars[i], chars[i]))
        {
            t_not_native = true;
            break;
        }
    
    if (!t_not_native)
    {
		uindex_t t_ignored;
        OXTMemoryDeleteArray(self -> chars);
		chars.Take(self -> native_chars, t_ignored);
        // (OXT-Beyond: the new block has just the size of the text; the old
        // one's capacity stayed, and what was put after it went behind it)
        self -> capacity = 0;
        __OXTStringChanged(self, true, true, true);
        self -> flags &= ~kOXTStringFlagIsNotNative;
        self -> native_chars[self -> char_count] = '\0';
		r_char_count = self -> char_count;
		return true;
    }
    
    // The string needs to be normalised before conversion to native characters.
    // All the native character sets we support use pre-composed characters.
    OXTAutoStringRef t_norm;
	if (!OXTStringNormalizedCopyNFC(self, &t_norm))
	{
		return false;
	}

    // OXT-Beyond: the normalised copy is NATIVE when every character of it
    // maps to a native one (OXTStringCreateWithChars nativises what it
    // makes): "e" and a combining acute compose to a native "é". Its
    // characters are then the result. The loop below used to read such a
    // copy's bytes as 16-bit characters, past its end, and step through
    // the breaks of self rather than the copy's, so textEncode, binary
    // data made from the text and a native field's text came out as
    // garbage and stray bytes, different from run to run.
    if (OXTStringIsNative(*t_norm))
    {
        uindex_t t_norm_length;
        t_norm_length = (*t_norm) -> char_count;
        if (t_norm_length + 1 > chars . Size() &&
            !chars . Resize(t_norm_length + 1))
            return false;
        OXTMemoryCopy(chars . Ptr(), (*t_norm) -> native_chars, t_norm_length);

        uindex_t t_ignored;
        OXTMemoryDeleteArray(self -> chars);
        chars.Take(self -> native_chars, t_ignored);
        self -> capacity = 0;
        self -> native_chars[t_norm_length] = '\0';

        __OXTStringChanged(self, true, true, true);
        self -> flags &= ~kOXTStringFlagIsNotNative;
        self -> char_count = t_norm_length;

        r_char_count = t_norm_length;
        return true;
    }

    // Nativisation is done on a char (grapheme) basis so we need to know the
    // number of graphemes in the string
    OXTRange t_cu_range, t_char_range;
    t_cu_range = OXTRangeMake(0, (*t_norm) -> char_count);
	if (!OXTStringUnmapIndices(*t_norm, kOXTCharChunkTypeGrapheme,
	                          t_cu_range, t_char_range))
	{
		return false;
	}
    // (normalising can lengthen a string, so the result may need more room
    // than self had)
    if (t_char_range . length + 1 > chars . Size() &&
        !chars . Resize(t_char_range . length + 1))
        return false;

    t_cu_range = OXTRangeMake(0, (*t_norm) -> char_count);
    // Go through the graphemes of the normalised string: its indices, not
    // self's, are the ones its characters are read at.
    uindex_t t_current = 0, t_next;
    for (uindex_t i = 0; i < t_char_range . length; i++)
    {
        // If we've reached the end, set the next boundary manually
        t_next = OXTStringGraphemeBreakIteratorAdvance(*t_norm, t_current);
        if (t_next == kOXTLocaleBreakIteratorDone)
            t_next = (*t_norm) -> char_count;

        // All nativisable characters are 1 codeunit in length.
        if (t_next != t_current + 1
            || !OXTUnicodeCharMapToNative((*t_norm) -> chars[t_current], chars[i]))
        {
            chars[i] = '?';
        }

        // Advance
        t_current = t_next;
    }
    
    uindex_t t_ignored;
    OXTMemoryDeleteArray(self -> chars);
	chars.Take(self -> native_chars, t_ignored);
	self -> capacity = 0;
	self -> native_chars[t_char_range.length] = '\0';
    
    __OXTStringChanged(self, true, true, true);
    self -> flags &= ~kOXTStringFlagIsNotNative;
    self -> char_count = t_char_range . length;

	r_char_count = t_char_range . length;
	return true;
}

static bool __OXTStringUnnativize(OXTStringRef self)
{    
	if (__OXTStringIsIndirect(self) &&
	    !__OXTStringResolveIndirect(self))
	{
		return false;
	}
    
    if (!__OXTStringIsNative(self))
		return true;
    
    uindex_t t_capacity = self -> capacity != 0 ? self -> capacity : self -> char_count;
    uindex_t t_char_count = self -> char_count;

    unichar_t *chars;
    
	if (!OXTMemoryNewArray(t_capacity + 1, chars))
	{
		return false;
	}
    
	OXTStrCharsMapFromNative(chars, self -> native_chars, t_char_count);
	OXTMemoryDeleteArray(self -> native_chars);
	self -> chars = chars;
	self -> char_count = t_char_count;
	// Set the NUL char.
	self -> chars[t_char_count] = '\0';

    __OXTStringChanged(self, true, true, true);
    self -> flags |= kOXTStringFlagIsNotNative;

	return true;
}

static void __OXTStringSetFlags(OXTStringRef self, uindex_t basic, uindex_t trivial, uindex_t native)
{
    OXTAssert(!__OXTStringIsIndirect(self));
    
    if (native == kOXTStringFlagSetTrue)
    {
        self -> flags |= kOXTStringFlagCanBeNative;
        self -> flags |= kOXTStringFlagIsTrivial;
        self -> flags |= kOXTStringFlagIsBasic;
        return;
    }
    else if (native == kOXTStringFlagSetFalse)
    {
        self -> flags &= ~kOXTStringFlagCanBeNative;
    }
    
    if (trivial == kOXTStringFlagSetTrue)
    {
        self -> flags |= kOXTStringFlagIsTrivial;
        self -> flags |= kOXTStringFlagIsBasic;
        return;
    }
    else if (trivial == kOXTStringFlagSetFalse)
    {
        self -> flags &= ~kOXTStringFlagIsTrivial;
        self -> flags &= ~kOXTStringFlagCanBeNative;
    }

    if (basic == kOXTStringFlagSetTrue)
    {
        self -> flags |=  kOXTStringFlagIsBasic;
    }
    else if (basic == kOXTStringFlagSetFalse)
    {
        self -> flags &= ~kOXTStringFlagIsBasic;
        self -> flags &= ~kOXTStringFlagIsTrivial;
        self -> flags &= ~kOXTStringFlagCanBeNative;
    }
}

static void __OXTStringChanged(OXTStringRef self, uindex_t basic, uindex_t trivial, uindex_t native)
{
    OXTAssert(!__OXTStringIsIndirect(self));

    self -> flags &= ~(kOXTStringFlagHasLongChar | kOXTStringFlagCantBeNative | kOXTStringFlagHasNumber | kOXTStringFlagIsNotNumber | kOXTStringFlagIsRounded);
    self -> knowledge . known_at_start = 0;
    self -> knowledge . known_at_end = 0;
    
    __OXTStringSetFlags(self, basic, trivial, native);
}

static void __OXTStringChangedAt(OXTStringRef self, uindex_t p_at, uindex_t p_count, bool p_can_be_native)
{
    OXTAssert(!__OXTStringIsIndirect(self) && !__OXTStringIsNative(self));
    OXTAssert(p_at <= self -> char_count && p_count <= self -> char_count - p_at);
    
    // Among the units before the new ones and among those behind them nothing is
    // different. (Three of these have two places between them.)
    uindex_t t_before, t_behind;
    t_before = p_at;
    t_behind = self -> char_count - p_at - p_count;
    
    // (If the string is known to be trivial, all places are, however many there were.)
    bool t_was_trivial;
    t_was_trivial = __OXTStringIsKnownToBeTrivial(self);
    
    uindex_t t_start, t_end;
    t_start = OXTMin(t_was_trivial ? UINDEX_MAX : __OXTStringGetKnownStart(self), t_before == 0 ? 0 : t_before - 1);
    t_end = OXTMin(t_was_trivial ? UINDEX_MAX : __OXTStringGetKnownEnd(self), t_behind == 0 ? 0 : t_behind - 1);
    
    __OXTStringChanged(self, false, false, p_can_be_native);
    self -> knowledge . known_at_start = t_start;
    self -> knowledge . known_at_end = t_end;
}

OXT_DLLEXPORT_DEF
codepoint_t OXTStringSurrogatesToCodepoint(unichar_t p_lead, unichar_t p_trail)
{
    return 0x10000 + ((p_lead & 0x3FF) << 10) + (p_trail & 0x3FF);
}

OXT_DLLEXPORT_DEF
unsigned int OXTStringCodepointToSurrogates(codepoint_t p_codepoint, unichar_t (&r_units)[2])
{
    if (p_codepoint > UNICHAR_MAX)
    {
        p_codepoint -= 0x10000;
        r_units[0] = 0xD800 + (p_codepoint >> 10);
        r_units[1] = 0xDC00 + (p_codepoint & 0x3FF);
        return 2;
    }
    else
    {
        r_units[0] = p_codepoint;
        return 1;
    }
}

OXT_DLLEXPORT_DEF
bool OXTStringIsValidSurrogatePair(OXTStringRef self, uindex_t p_index)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (__OXTStringIsNative(self))
        return false;
    
    // Check that the string is long enough
    // (Double-checking here is due to possible unsigned wrapping)
    if (p_index >= self -> char_count || (p_index + 1) >= self -> char_count)
        return false;
    
    // Check for a valid leading surrogate
    unichar_t t_char;
    t_char = self -> chars[p_index];
    if (t_char < 0xD800 || t_char > 0xDBFF)
        return false;
    
    // Check for a valid trailFing surrogate
    t_char = self -> chars[p_index + 1];
    if (t_char < 0xDC00 || t_char > 0xDFFF)
        return false;
    
    // All the checks passed
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringIsGraphemeClusterBoundary(OXTStringRef self, uindex_t p_index)
{
    __OXTAssertIsString(self);
    
    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (p_index == 0 || p_index >= self -> char_count)
        return true;
    
    if (p_index <= __OXTStringGetKnownStart(self) ||
        __OXTStringIsPlainBoundaryBehind(self, p_index - 1))
        return true;
    
    // There is not a cluster boundary between the lead and trail of a surrogate
    if (OXTStringIsValidSurrogatePair(self, p_index - 1))
        return false;
        
    
    // Resolve the codepoints either side of the index
    codepoint_t t_left_codepoint, t_right_codepoint;
    
    uindex_t t_dummy;
    t_dummy = p_index;
    if (!__OXTStringFetchCodepointBefore(self, t_dummy, t_left_codepoint))
        return true;
    
    t_dummy = p_index;
    if (!__OXTStringFetchCodepointAfter(self, t_dummy, t_right_codepoint))
        return true;
    
    return __OXTStringIsGraphemeBoundaryInContext(self, p_index, t_left_codepoint, t_right_codepoint);
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTStringRef kOXTEmptyString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTTrueString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTFalseString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTMixedString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTCommaString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTLineEndString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTTabString;
OXT_DLLEXPORT_DEF OXTStringRef kOXTNulString;

bool __OXTStringInitialize(void)
{
    if (!__OXTSystemStringInitialize())
        return false;

	if (!OXTStringCreateWithNativeChars((const char_t *)"", 0, kOXTEmptyString))
		return false;
    
	if (!OXTStringCreateWithNativeChars((const char_t *)"true", 4, kOXTTrueString))
		return false;

	if (!OXTStringCreateWithNativeChars((const char_t *)"false", 5, kOXTFalseString))
		return false;
    
    if (!OXTStringCreateWithNativeChars((const char_t *)"mixed", 5, kOXTMixedString))
		return false;
    
    if (!OXTStringCreateWithNativeChars((const char_t *)",", 1, kOXTCommaString))
		return false;
    
	if (!OXTStringCreateWithNativeChars((const char_t *)"\n", 1, kOXTLineEndString))
		return false;
    
    if (!OXTStringCreateWithNativeChars((const char_t *)"\t", 1, kOXTTabString))
		return false;
        
    if (!OXTStringCreateWithNativeChars((const char_t *)"\0", 1, kOXTNulString))
		return false;

	return true;
}

void __OXTStringFinalize(void)
{
	OXTValueRelease(kOXTFalseString);
	kOXTFalseString = nil;
	OXTValueRelease(kOXTTrueString);
	kOXTTrueString = nil;
	OXTValueRelease(kOXTEmptyString);
	kOXTEmptyString = nil;
    OXTValueRelease(kOXTMixedString);
    kOXTMixedString = nil;
    
    OXTValueRelease(kOXTCommaString);
    kOXTCommaString = nil;
    OXTValueRelease(kOXTLineEndString);
    kOXTLineEndString = nil;
    OXTValueRelease(kOXTTabString);
    kOXTTabString = nil;
    OXTValueRelease(kOXTNulString);
    kOXTNulString = nil;

    __OXTSystemStringFinalize();
}

////////////////////////////////////////////////////////////////////////////////

bool
OXTStringCreateWithPascalString(const unsigned char* p_pascal_string, OXTStringRef& r_string)
{
    // The first byte of the string gives the length
    return OXTStringCreateWithBytes(p_pascal_string+1, *p_pascal_string, kOXTStringEncodingMacRoman, false, r_string);
}

static bool
__OXTStringCreateWithStrings(OXTStringRef& r_string, bool p_has_separator, unichar_t p_separator, OXTStringRef p_one, OXTStringRef p_two)
{
    bool t_success;
    t_success = true;
    
    // Create a new StringRef object
    __OXTString *self;
    self = nil;
    if (t_success)
        t_success = __OXTValueCreate(kOXTValueTypeCodeString, self);
    
    // Resolve indirection
    if (__OXTStringIsIndirect(p_one))
        p_one = p_one->string;
    if (__OXTStringIsIndirect(p_two))
        p_two = p_two->string;
    
    // Calculate the required length and is-native status of the result string
    uindex_t t_one_length, t_two_length;
    t_one_length = __OXTStringGetLength(p_one);
    t_two_length = __OXTStringGetLength(p_two);
    bool t_native, t_can_be_native;
    t_native = __OXTStringIsNative(p_one) && __OXTStringIsNative(p_two);
    t_can_be_native = __OXTStringCanBeNative(p_one) && __OXTStringCanBeNative(p_two);
    
    // OXT-Beyond: more than an uindex_t can say is too much, with a separator
    // and the NUL. It came out as a small number, and the characters were
    // copied behind the block of that size.
    if (t_success && uint64_t(t_one_length) + t_two_length > UINDEX_MAX - 2)
        t_success = OXTErrorThrowOutOfMemory();
    
    uindex_t t_length = t_one_length + t_two_length;
    
    // Take the separator into account
    char_t t_native_separator;
    if (p_has_separator)
    {
        bool t_separator_native;
        t_separator_native = OXTUnicodeCharMapToNative(p_separator, t_native_separator);
        t_native = t_native && t_separator_native;
        t_can_be_native = t_can_be_native && t_separator_native;
        t_length++;
    }
    
    // Increase the length so we always have a NUL terminator
    t_length++;
    
    // Are we doing a native or a Unicode concatenation?
    if (t_native)
    {
        // Allocate the output buffer
        if (t_success)
            t_success = OXTMemoryAllocate(t_length, self->native_chars);
        
        if (t_success)
        {
            // Both sides are already native so the copy is simple
            OXTMemoryCopy(self->native_chars, p_one->native_chars, t_one_length);
            if (p_has_separator)
            {
                // Add the separator character
                self->native_chars[t_one_length] = t_native_separator;
                t_one_length++;
            }
            OXTMemoryCopy(self->native_chars + t_one_length, p_two->native_chars, t_two_length);
            
            // Terminate the string
            self->char_count = t_length-1;
            self->native_chars[self->char_count] = '\0';
        }
    }
    else
    {
        // Allocate the output buffer
        if (t_success)
            t_success = OXTMemoryAllocate(t_length * sizeof(unichar_t), self->chars);
        
        if (t_success)
        {
            // Copy the first string
            if (!__OXTStringIsNative(p_one))
                OXTMemoryCopy(self->chars, p_one->chars, t_one_length*sizeof(unichar_t));
            else
            {
                // Copy and map each character
                const char_t* t_one_ptr = p_one->native_chars;
                for (uindex_t i = 0; i < t_one_length; i++)
                    self->chars[i] = OXTUnicodeCharMapFromNative(t_one_ptr[i]);
            }
            
            if (p_has_separator)
            {
                // Add the separator character
                self->chars[t_one_length] = p_separator;
                t_one_length++;
            }
            
            // Copy the second string
            if (!__OXTStringIsNative(p_two))
                OXTMemoryCopy(self->chars + t_one_length, p_two->chars, t_two_length*sizeof(unichar_t));
            else
            {
                // Copy and map each character
                const char_t* t_two_ptr = p_two->native_chars;
                for (uindex_t i = 0; i < t_two_length; i++)
                    self->chars[t_one_length + i] = OXTUnicodeCharMapFromNative(t_two_ptr[i]);
            }
            
            // Terminate the string
            self->char_count = t_length-1;
            self->chars[self->char_count] = '\0';
            
            // Set the flags
            self->flags |= kOXTStringFlagIsNotNative;
        }
    }
    
    // (OXT-Beyond: without memory, there can be no string to set a flag of)
    if (!t_success)
    {
        if (self != nil)
            OXTValueRelease(self);
        return false;
    }
    
    // If both sides and the separator can be native, set the flag. (OXT-Beyond: and
    // if not, what is known of the two is known of their characters here.)
    if (t_can_be_native)
        __OXTStringSetFlags(self, true, true, true);
    else
    {
        self->knowledge.known_at_start = __OXTStringGetKnownStart(p_one);
        self->knowledge.known_at_end = __OXTStringGetKnownEnd(p_two);
    }
    
    // Set the output value
    r_string = self;
    
    return true;
}

////////////////////////////////////////////////////////////////////////

#if defined(__WINDOWS__)

OXT_DLLEXPORT_DEF bool
OXTStringCreateWithBSTR(const BSTR p_bstr,
                       OXTStringRef& r_string)
{
    return OXTStringCreateWithChars(p_bstr,
                                   SysStringLen(p_bstr),
                                   r_string);
}

#endif /*__WINDOWS__*/

////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool
OXTStringCreateWithStrings(OXTStringRef& r_string, OXTStringRef p_one, OXTStringRef p_two)
{
	__OXTAssertIsString(p_one);
	__OXTAssertIsString(p_two);

    return __OXTStringCreateWithStrings(r_string, false, 0, p_one, p_two);
}

OXT_DLLEXPORT_DEF
bool
OXTStringCreateWithStringsAndSeparator(OXTStringRef& r_string, unichar_t p_separator, OXTStringRef p_one, OXTStringRef p_two)
{
	__OXTAssertIsString(p_one);
	__OXTAssertIsString(p_two);

    return __OXTStringCreateWithStrings(r_string, true, p_separator, p_one, p_two);
}

typedef bool (*OXTUnicodeNormaliser)(const unichar_t *p_in, uindex_t p_in_length,
                                    unichar_t *&r_out, uindex_t &r_out_length);

static bool __OXTStringNormalizedCopy(OXTStringRef self, OXTUnicodeNormaliser p_normalise, OXTStringRef &r_string)
{
    uindex_t t_length;
    t_length = OXTStringGetLength(self);
    
    // (A native string is held as Unicode from here on. That shows where a
    // text gives another answer when it is held so, as filter with brackets
    // does. It has always been so, and scripts may count on it.)
    const unichar_t *t_chars;
    if (OXTStringIsNative(self))
        t_chars = OXTStringGetCharPtr(self);
    else
        t_chars = (__OXTStringIsIndirect(self) ? self -> string : self) -> chars;
    if (t_chars == nil)
        return false;
    
    // Normalise
    unichar_t *t_norm = nil;
    uindex_t t_norm_length;
    if (p_normalise(t_chars, t_length, t_norm, t_norm_length)
        && OXTStringCreateWithCharsAndRelease(t_norm, t_norm_length, r_string))
        return true;
    OXTMemoryDelete(t_norm);
    return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringNormalizedCopyNFC(OXTStringRef self, OXTStringRef &r_string)
{
	__OXTAssertIsString(self);

    // Native characters are composed ones already.
    if (OXTStringIsNative(self))
        return OXTStringCopy(self, r_string);
    
    return __OXTStringNormalizedCopy(self, OXTUnicodeNormaliseNFC, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringNormalizedCopyNFD(OXTStringRef self, OXTStringRef &r_string)
{
	__OXTAssertIsString(self);

    // AL-2014-06-24: [[ Bug 12656 ]] Native strings can be decomposed into non-native ones.
    return __OXTStringNormalizedCopy(self, OXTUnicodeNormaliseNFD, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringNormalizedCopyNFKC(OXTStringRef self, OXTStringRef &r_string)
{
	__OXTAssertIsString(self);

    // OXT-Beyond: this form does change some native characters, such as a half,
    // a superscript two and the micro sign. A native string has always kept
    // them, and does so still: what they become has characters that are not
    // native, and a script that writes a file of plain text would lose them.
    if (OXTStringIsNative(self))
        return OXTStringCopy(self, r_string);
    
    return __OXTStringNormalizedCopy(self, OXTUnicodeNormaliseNFKC, r_string);
}

OXT_DLLEXPORT_DEF
bool OXTStringNormalizedCopyNFKD(OXTStringRef self, OXTStringRef &r_string)
{
	__OXTAssertIsString(self);

    // AL-2014-06-24: [[ Bug 12656 ]] Native strings can be decomposed into non-native ones.
    return __OXTStringNormalizedCopy(self, OXTUnicodeNormaliseNFKD, r_string);
}

/////////

OXT_DLLEXPORT_DEF
bool OXTStringSetNumericValue(OXTStringRef self, double p_value)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (OXTStringIsMutable(self))
        return false;
    
    self -> knowledge . number = p_value;
    self -> flags |= kOXTStringFlagHasNumber;
    self -> flags &= ~kOXTStringFlagIsRounded;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringGetNumericValue(OXTStringRef self, double &r_value)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if ((self -> flags & kOXTStringFlagHasNumber) != 0)
    {
        r_value = self -> knowledge . number;
        return true;
    }
    else
        return false;
}

OXT_DLLEXPORT_DEF
bool OXTStringSetIsNotNumeric(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (OXTStringIsMutable(self))
        return false;
    
    self -> flags |= kOXTStringFlagIsNotNumber;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringIsNotNumeric(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return (self -> flags & kOXTStringFlagIsNotNumber) != 0;
}

OXT_DLLEXPORT_DEF
bool OXTStringSetIsRounded(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    if (OXTStringIsMutable(self))
        return false;
    
    self -> flags |= kOXTStringFlagIsRounded;
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTStringIsRounded(OXTStringRef self)
{
	__OXTAssertIsString(self);

    if (__OXTStringIsIndirect(self))
        self = self -> string;
    
    return (self -> flags & kOXTStringFlagIsRounded) != 0;
}

OXT_DLLEXPORT bool
OXTStringNormalizeLineEndings(OXTStringRef p_input, 
                             OXTStringLineEndingStyle p_to_style, 
                             OXTStringLineEndingOptions p_options,
                             OXTStringRef& r_output, 
                             OXTStringLineEndingStyle* r_original_style)
{
    OXTStringLineEndingStyle t_original_style = kOXTStringLineEndingStyleLF;
    uindex_t t_first_lf = 0;
    uindex_t t_first_cr = 0;
    
    if (OXTStringFirstIndexOfChar(p_input, '\r', 0, kOXTStringOptionCompareExact, t_first_cr))
    {
        if (OXTStringFirstIndexOfChar(p_input, '\n', 0, kOXTStringOptionCompareExact, t_first_lf))
        {
            if (t_first_cr + 1 == t_first_lf)
            {
                t_original_style = kOXTStringLineEndingStyleCRLF;
            }
            else if (t_first_cr < t_first_lf)
            {
                t_original_style = kOXTStringLineEndingStyleCR;
            }
        }
        else
        {
            t_original_style = kOXTStringLineEndingStyleCR;
        }
    }
    
    // normalize input to LF line endings first
    OXTAutoStringRef t_mutable_input;
    if (!OXTStringMutableCopy(p_input, &t_mutable_input))
    {
        return false;
    }
    if (!OXTStringFindAndReplace(*t_mutable_input, 
                                OXTSTR("\r\n"), 
                                OXTSTR("\n"), 
                                kOXTStringOptionCompareExact))
    {
        return false;
    }
    if (!OXTStringFindAndReplace(*t_mutable_input, 
                                OXTSTR("\r"), 
                                OXTSTR("\n"), 
                                kOXTStringOptionCompareExact))
    {
        return false;
    }
    
    // AL-2014-07-21: [[ Bug 12162 ]] Convert PS to LF, and LS to VT on text import.
    if (((p_options & kOXTStringLineEndingOptionNormalizeLSToVT) != 0) &&
        !OXTStringFindAndReplaceChar(*t_mutable_input, 
                                   (codepoint_t)0x2028, 
                                   (codepoint_t)0x0B, 
                                    kOXTStringOptionCompareExact))
    {
        return false;
    }
    if (((p_options & kOXTStringLineEndingOptionNormalizePSToLineEnding) != 0) &&
        !OXTStringFindAndReplaceChar(*t_mutable_input, 
                                   (codepoint_t)0x2029, 
                                   (codepoint_t)0x0A, 
                                    kOXTStringOptionCompareExact))
    {
        return false;
    }
    
    // now convert the line endings to the proper version
    if ((p_to_style == kOXTStringLineEndingStyleCR) &&
        !OXTStringFindAndReplace(*t_mutable_input, 
                                OXTSTR("\n"), 
                                OXTSTR("\r"), 
                                kOXTStringOptionCompareExact))
    {
        return false;
    }
    else if ((p_to_style == kOXTStringLineEndingStyleCRLF) &&
             !OXTStringFindAndReplace(*t_mutable_input, 
                                     OXTSTR("\n"), 
                                     OXTSTR("\r\n"), 
                                     kOXTStringOptionCompareExact))
    {
        return false;
    }
    
    if (!t_mutable_input.MakeImmutable())
    {
        return false;
    }
    
    r_output = t_mutable_input.Take();

    if (r_original_style != nullptr)
    {
        *r_original_style = t_original_style;
    }
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTStringCreateIndirect(__OXTString *string, __OXTString*& r_string)
{
    OXTStringRef self;
    if (!__OXTValueCreate(kOXTValueTypeCodeString, self))
        return false;
    
    self -> string = OXTValueRetain(string);
    self -> flags |= kOXTStringFlagIsIndirect | kOXTStringFlagIsMutable;
    
    r_string = self;
    return true;
}

// Returns true if the string is indirect.
static bool __OXTStringIsIndirect(__OXTString *self)
{
    return (self -> flags & kOXTStringFlagIsIndirect) != 0;
}

static bool __OXTStringMakeImmutable(__OXTString *self)
{
    // Shrink the char buffer to be just long enough for the characters plus
    // an implicit NUL.
    size_t t_size = size_t(self -> char_count) + 1;
    bool t_is_native = OXTStringIsNative(self);
    if (!(t_is_native ? OXTMemoryReallocate(self -> native_chars, t_size, self -> native_chars)
                      : OXTMemoryReallocate(self -> chars, t_size * sizeof(unichar_t), self -> chars)))
    {
        // (A block with room in it does as it is)
        if (self -> capacity == 0)
            return false;
        OXTErrorReset();
    }
    
    if (t_is_native)
        self -> native_chars[self -> char_count] = '\0';
    else
        self -> chars[self -> char_count] = '\0';
    // (OXT-Beyond: no room is left. A copy made native or Unicode kept the
    // number, and gave it to the text that took its block over)
    self -> capacity = 0;
    return true;
}

static bool __OXTStringPassOnBlock(__OXTString *self, uindex_t& r_capacity)
{
    r_capacity = 0;
    if (!__OXTMemoryKeepsRoom(self -> char_count, self -> capacity))
        return __OXTStringMakeImmutable(self);
    
    // The implicit NUL, which __OXTStringMakeImmutable gives
    if (__OXTStringIsNative(self))
        self -> native_chars[self -> char_count] = '\0';
    else
        self -> chars[self -> char_count] = '\0';
    
    r_capacity = self -> capacity;
    return true;
}

// 'self' has got the characters of 'other': what is known of them is true of it
// too. (And what its flags said before no longer is. An empty string shares the
// characters of the empty string that everybody uses, and that is a native one.)
// Whether it is added to again and again goes with the characters' block.
static void __OXTStringTakeFlags(__OXTString *self, __OXTString *other)
{
    self -> flags &= ~kOXTStringFlagsOfChars;
    self -> flags |= other -> flags & (kOXTStringFlagsOfChars | kOXTStringFlagIsGrowing);
    self -> knowledge = other -> knowledge;
}

// Creates an immutable string from this one, changing 'self' to indirect.
static bool __OXTStringMakeIndirect(__OXTString *self)
{
    // If we are already indirect, there's nothing to do.
	if (__OXTStringIsIndirect(self))
		return true;
    
    uindex_t t_capacity;
    if (!__OXTStringPassOnBlock(self, t_capacity))
        return false;
    
	// Create a new direct string for self to reference
	OXTStringRef t_string;
	if (!__OXTValueCreate(kOXTValueTypeCodeString, t_string))
		return false;
    
	// Share the buffer and assign flags & count
	t_string -> char_count = self -> char_count;
	t_string -> capacity = t_capacity;
    
    if (__OXTStringIsNative(self))
        t_string -> native_chars = self -> native_chars;
    else
        t_string -> chars = self -> chars;
    
    // AL-2015-02-05: [[ Bug 14504 ]] Ensure 'CanBeNative' flag is preserved when making a string indirect
    __OXTStringTakeFlags(t_string, self);

	// 'self' now becomes indirect with a reference to the new string.
	self -> flags |= kOXTStringFlagIsIndirect;
	self -> string = t_string;
	return true;
}

// Ensures the given mutable but indirect string is direct.
static bool __OXTStringResolveIndirect(__OXTString *self)
{
    // Make sure we are indirect.
	OXTAssert(__OXTStringIsIndirect(self));
    
	// Fetch the reference.
	OXTStringRef t_string;
	t_string = self -> string;
    
	// If the string only has a single reference, then re-absorb; otherwise
	// copy. (A unique string has to stay what it is while it is there.)
	if (self -> string -> references == 1 && !OXTValueIsUnique(t_string))
	{
        self -> char_count = t_string -> char_count;
        self -> capacity = t_string -> capacity;
        
        if (__OXTStringIsNative(t_string))
            self -> native_chars = t_string -> native_chars;
        else
            self -> chars = t_string -> chars;
        
        __OXTStringTakeFlags(self, t_string);

		t_string -> char_count = 0;
		t_string -> chars = nil;
        t_string -> native_chars = nil;
        OXTValueRelease(t_string);
	}
	else
	{
        // SN-2015-01-13: [[ Bug 14354 ]] We don't want to release the string we reference
        // before being sure that we can clone its buffer.
        unichar_t *t_chars;
        uint32_t t_char_count;
        
        if (__OXTStringIsNative(t_string))
        {
            char_t *t_native_chars;
            if (!__OXTStringCloneNativeBuffer(t_string, t_native_chars, t_char_count))
                return false;
            
            t_chars = (unichar_t*)t_native_chars;
        }
        else
        {
            if (!__OXTStringCloneBuffer(t_string, t_chars, t_char_count))
                return false;
        }
        
        self -> chars = t_chars;
        self -> char_count = t_char_count;
        // (OXT-Beyond: a block of its own, made for these characters)
        self -> capacity = 0;
        
        __OXTStringTakeFlags(self, t_string);
        
        // SN-2015-01-13: [[ Bug 14354 ]] We can release now release the string,
        // and then change the value of the string attributes
        OXTValueRelease(t_string);
	}
    
	self -> flags &= ~kOXTStringFlagIsIndirect;
    
	return true;
}

static void __OXTStringHoldIfShared(__OXTString *self, __OXTString *p_other, OXTAutoStringRef& x_held)
{
    // With a second reference __OXTStringResolveIndirect() copies the characters,
    // and doesn't take them for 'self'.
    if (__OXTStringIsIndirect(self) && self -> string == p_other)
        x_held . Reset(p_other);
}

static bool __OXTStringCopyMutable(__OXTString *self, __OXTString*& r_new_string)
{
    uindex_t t_capacity;
    if (!__OXTStringPassOnBlock(self, t_capacity))
        return false;
    
    __OXTString *t_string;
	t_string = nil;
	
    if (self -> char_count == 0)
    {
        t_string = OXTValueRetain(kOXTEmptyString);
        OXTMemoryDeleteArray(self -> native_chars);
    }
    else
    {
        if (!__OXTValueCreate(kOXTValueTypeCodeString, t_string))
            return false;
        
        t_string -> char_count = self -> char_count;
        if (__OXTStringIsNative(self))
            t_string -> native_chars = self -> native_chars;
        else
            t_string -> chars = self -> chars;
        t_string -> capacity = t_capacity;
        // OXT-Beyond: all that is known of them. (It was only that they could be
        //   native ones, and with that known nobody asked again how they join.)
        __OXTStringTakeFlags(t_string, self);
    }
    
    self -> char_count = 0;
    self -> chars = nil;
    self -> native_chars = nil;
    self -> string = OXTValueRetain(t_string);
    self -> flags |= kOXTStringFlagIsIndirect;
    
    r_new_string = t_string;
    return true;
}
