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

#include <foundation.h>
#include <foundation-stdlib.h>
#include <foundation-auto.h>

#include <errno.h>

#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

// Forward declarations of internal utility functions

static bool __OXTNumberParseNativeString(const char *p_string, uindex_t p_length, bool p_full_string, bool p_integer_only, uindex_t &r_length_used, OXTNumberRef &r_number);
static bool __OXTNumberParseOffset(OXTStringRef p_string, uindex_t offset, uindex_t char_count, bool p_integer_only, OXTNumberRef &r_number);
static bool __OXTNumberParseUnicodeChars(const unichar_t *p_chars, uindex_t p_char_count, bool p_integer_only, OXTNumberRef& r_number);

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTNumberCreateWithInteger(integer_t p_value, OXTNumberRef& r_number)
{
	__OXTNumber *self;
	if (!__OXTValueCreate(kOXTValueTypeCodeNumber, self))
		return false;

	self -> integer = p_value;

	r_number = self;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTNumberCreateWithReal(real64_t p_value, OXTNumberRef& r_number)
{
	__OXTNumber *self;
	if (!__OXTValueCreate(kOXTValueTypeCodeNumber, self))
		return false;

	self -> real = p_value;
	self -> flags |= (1 << 0);

	r_number = self;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTNumberCreateWithUnsignedInteger(uinteger_t p_value, OXTNumberRef& r_number)
{
    if (p_value <= INTEGER_MAX)
        return OXTNumberCreateWithInteger((integer_t)p_value, r_number);
    
    return OXTNumberCreateWithReal((real64_t)p_value, r_number);
}

OXT_DLLEXPORT_DEF
bool OXTNumberIsInteger(OXTNumberRef self)
{
	__OXTAssertIsNumber(self);
	return (self -> flags & kOXTNumberFlagIsReal) == 0;
}

OXT_DLLEXPORT_DEF
bool OXTNumberIsReal(OXTNumberRef self)
{
	__OXTAssertIsNumber(self);
	return (self -> flags & kOXTNumberFlagIsReal) != 0;
}

OXT_DLLEXPORT_DEF
real64_t OXTNumberFetchAsReal(OXTNumberRef self)
{
	if (OXTNumberIsReal(self))
		return self -> real;
	return (real64_t)self -> integer;
}

OXT_DLLEXPORT_DEF
integer_t OXTNumberFetchAsInteger(OXTNumberRef self)
{
	if (OXTNumberIsInteger(self))
		return self -> integer;
	return OXTRealToInteger<integer_t>(self -> real < 0.0 ? self -> real - 0.5 : self -> real + 0.5);
}

OXT_DLLEXPORT_DEF
uinteger_t OXTNumberFetchAsUnsignedInteger(OXTNumberRef self)
{
	if (OXTNumberIsInteger(self))
		return self -> integer >= 0 ? self -> integer : 0;
	return self -> real >= 0.0 ? OXTRealToInteger<uinteger_t>(self -> real + 0.5) : 0;
}

OXT_DLLEXPORT_DEF
bool OXTNumberStrictFetchAsIndex(OXTNumberRef self,
                                index_t& r_index)
{
    static_assert(sizeof(index_t) == sizeof(integer_t), "index_t is not the same size as integer_t");
    
    if (OXTNumberIsInteger(self))
    {
        r_index = self->integer;
        return true;
    }

    // OXT-Beyond: a real outside index_t's range (or NaN) is not an index.
    // Casting it anyway is undefined behaviour: x86 gives INT_MIN, so the
    // test below failed and the caller fell back to the number's text, but
    // the web engine saturated it to INT32_MAX and passed the test, so
    // every number above that (the milliseconds, the Geometry Manager's
    // revUniqueIDs) became the array key "2147483647". Refusing it here
    // gives every platform the text, as x86 always had.
    if (!(self -> real >= (real64_t)INDEX_MIN && self -> real <= (real64_t)INDEX_MAX))
    {
        return false;
    }

    index_t t_as_int = (index_t)(self -> real);
    if (self->real - t_as_int != 0.0)
    {
        return false;
    }
    
    r_index = t_as_int;

    return true;
}

compare_t OXTNumberCompareTo(OXTNumberRef self, OXTNumberRef p_other_self)
{
	// First determine the storage types of both numbers.
	bool t_self_is_integer, t_other_self_is_integer;
	t_self_is_integer = OXTNumberIsInteger(self);
	t_other_self_is_integer = OXTNumberIsInteger(p_other_self);
	
	// If both are stored as integers then compare.
	// (Not by subtracting them, which overflows for numbers far apart.)
	if (t_self_is_integer && t_other_self_is_integer)
	{
		if (self -> integer < p_other_self -> integer)
			return -1;
		if (self -> integer > p_other_self -> integer)
			return 1;
		return 0;
	}

	// Otherwise fetch both as reals.
	double x, y;
	x = t_self_is_integer ? (double)self -> integer : self -> real;
	y = t_other_self_is_integer ? (double)p_other_self -> integer : p_other_self -> real;

	// A NaN is equal only to a NaN, and comes after every other number, so
	// that ordering stays consistent. Infinities compare as they should.
	// (A NaN is the only value not equal to itself.)
	bool t_x_is_nan = x != x;
	bool t_y_is_nan = y != y;
	if (t_x_is_nan || t_y_is_nan)
	{
		if (t_x_is_nan && t_y_is_nan)
			return 0;
		return t_x_is_nan ? 1 : -1;
	}

	if (x < y)
		return -1;
		
	if (x > y)
		return 1;
		
	return 0;
}

/////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF
bool OXTNumberParseOffset(OXTStringRef p_string, uindex_t offset, uindex_t char_count, OXTNumberRef &r_number)
{
    return __OXTNumberParseOffset(p_string, offset, char_count, false, r_number);
}

OXT_DLLEXPORT_DEF
bool OXTNumberParse(OXTStringRef p_string, OXTNumberRef &r_number)
{
    return __OXTNumberParseOffset(p_string, 0, OXTStringGetLength(p_string), false, r_number);
}

OXT_DLLEXPORT_DEF
bool OXTNumberParseInteger(OXTStringRef p_string, OXTNumberRef &r_number)
{
    return __OXTNumberParseOffset(p_string, 0, OXTStringGetLength(p_string), true, r_number);
}

OXT_DLLEXPORT_DEF
bool OXTNumberParseUnicodeChars(const unichar_t *p_chars, uindex_t p_char_count, OXTNumberRef& r_number)
{
    return __OXTNumberParseUnicodeChars(p_chars, p_char_count, false, r_number);
}

OXT_DLLEXPORT_DEF
bool OXTNumberParseOffsetPartial(OXTStringRef p_string, uindex_t offset, uindex_t &r_chars_used, OXTNumberRef &r_number)
{
	bool t_success;
	t_success = true;
	
	char *t_buffer;
	t_buffer = nil;
	
	const char *t_native_string;
	t_native_string = nil;
	
	uindex_t t_length;
	t_length = OXTStringGetLength(p_string);
	
	if (offset > t_length)
		offset = t_length;
	
	if (OXTStringIsNative(p_string))
		t_native_string = (const char*)OXTStringGetNativeCharPtr(p_string) + offset;
	else
	{
		t_success = OXTMemoryNewArray(t_length - offset + 1, t_buffer);
		
		uindex_t t_native_char_count;
		if (t_success)
			t_success = OXTUnicodeCharsMapToNative(OXTStringGetCharPtr(p_string) + offset, t_length - offset, (char_t*)t_buffer, t_native_char_count, '?');

		t_native_string = t_buffer;
	}
	
	if (t_success)
		t_success = __OXTNumberParseNativeString(t_native_string, t_length - offset, false, false, r_chars_used, r_number);
	
	OXTMemoryDeleteArray(t_buffer);
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

static bool __OXTNumberParseNativeString(const char *p_string, uindex_t p_length, bool p_full_string, bool p_integer_only, uindex_t &r_length_used, OXTNumberRef &r_number)
{
    bool t_success;
    
    OXTNumberRef t_number;
    t_number = nil;
    
    uinteger_t t_base;
    t_base = 10;
    
    const char *t_string;
    t_string = p_string;
    
    if (!p_integer_only)
    {
        if (p_length > 2 &&
            p_string[0] == '0' &&
            (p_string[1] == 'x' || p_string[1] == 'X'))
        {
            // If the string begins with 0x then parse as hex, and discard first two chars
            t_base = 16;
            t_string += 2;
        }
    }
    
    errno = 0;
    
    char *t_end;
    t_end  = nil;
    
    integer_t t_integer;
#if defined(__LP64__)
    long t_long;
    t_long = strtol(t_string, &t_end, t_base);
    if (t_long > UINTEGER_MAX)
        errno = ERANGE;
    t_integer = (integer_t)t_long;
#elif defined(__LP32__) || defined(__LLP64__)
    t_integer = strtol(t_string, &t_end, t_base);
#endif
    
    t_success = (errno != ERANGE) && (p_full_string ? (t_end - p_string == (ptrdiff_t)p_length) : (t_end != t_string));
    
    if (!t_success && p_integer_only)
        return false;
    
    if (t_success)
        t_success = OXTNumberCreateWithInteger(t_integer, t_number);
    // If parsing as base 10 unsigned integer failed, try to parse as real.
    else if (t_base == 10)
    {
        errno = 0;
        
        real64_t t_real;
        t_real = strtod(p_string, &t_end);
        
        // SN-2014-10-06: [[ Bug 13594 ]] check that no error was encountered
        t_success = (errno != ERANGE) && (p_full_string ? (t_end - p_string == (ptrdiff_t)p_length) : (t_end != t_string));
        if (t_success)
            t_success = OXTNumberCreateWithReal(t_real, t_number);
    }
    
    if (t_success)
    {
        r_number = t_number;
        r_length_used = t_end - p_string;
    }
    
    return t_success;
}

static bool __OXTNumberParseOffset(OXTStringRef p_string, uindex_t offset, uindex_t char_count, bool p_integer_only, OXTNumberRef &r_number)
{
    uindex_t length = OXTStringGetLength(p_string);
    if (offset > length)
        offset = length;
    
    if (char_count > length - offset)
        char_count = length - offset;
    
    if (!OXTStringIsNative(p_string))
        return __OXTNumberParseUnicodeChars(OXTStringGetCharPtr(p_string) + offset, char_count, p_integer_only, r_number);
    
    const char *t_chars;
    t_chars = (const char*)OXTStringGetNativeCharPtr(p_string) + offset;
    
    // OXT-Beyond: the C library's functions read on for as long as there is
    // something of a number, so what comes after the range must not be there
    // for them: the first two characters of "123" were no number.
    OXTAutoArray<char> t_range;
    if (char_count < length - offset)
    {
        if (!t_range . New(char_count + 1))
            return false;
        OXTMemoryCopy(t_range . Ptr(), t_chars, char_count);
        t_chars = t_range . Ptr();
    }
    
    uindex_t t_length_used;
    t_length_used = 0;
    
    return __OXTNumberParseNativeString(t_chars, char_count, true, p_integer_only, t_length_used, r_number);
}

static bool __OXTNumberParseUnicodeChars(const unichar_t *p_chars, uindex_t p_char_count, bool p_integer_only, OXTNumberRef& r_number)
{
    char *t_native_chars;
    if (!OXTMemoryNewArray(p_char_count + 1, t_native_chars))
        return false;
    
    uindex_t t_native_char_count;
    OXTUnicodeCharsMapToNative(p_chars, p_char_count, (char_t *)t_native_chars, t_native_char_count, '?');
    
    bool t_success;
    
    uindex_t t_length_used;
    t_length_used = 0;
    
    t_success = __OXTNumberParseNativeString(t_native_chars, p_char_count, true, p_integer_only, t_length_used, r_number);
    
    OXTMemoryDeleteArray(t_native_chars);
    
    return t_success;
}

////////////////////////////////////////////////////////////////////////////////////////////////

bool __OXTNumberCopyDescription(__OXTNumber *self, OXTStringRef& r_string)
{
	if (OXTNumberIsInteger(self))
		return OXTStringFormat(r_string, "%d", self -> integer);
	return OXTStringFormat(r_string, "%lf", self -> real);
}

hash_t __OXTNumberHash(__OXTNumber *self)
{
	if (OXTNumberIsInteger(self))
		return OXTHashInteger(self -> integer);
	return OXTHashDouble(self -> real);
}

bool __OXTNumberIsEqualTo(__OXTNumber *self, __OXTNumber *p_other_self)
{
	return OXTNumberCompareTo(self, p_other_self) == 0;
}

////////////////////////////////////////////////////////////////////////////////

OXT_DLLEXPORT_DEF OXTNumberRef kOXTZero;
OXT_DLLEXPORT_DEF OXTNumberRef kOXTOne;
OXT_DLLEXPORT_DEF OXTNumberRef kOXTMinusOne;

bool __OXTNumberInitialize(void)
{
    if (!OXTNumberCreateWithInteger(0, kOXTZero))
        return false;
    
    if (!OXTNumberCreateWithInteger(1, kOXTOne))
        return false;
		
    if (!OXTNumberCreateWithInteger(-1, kOXTMinusOne))
        return false;
		
    return true;
}

void __OXTNumberFinalize(void)
{
    OXTValueRelease(kOXTZero);
    OXTValueRelease(kOXTOne);
    OXTValueRelease(kOXTMinusOne);
}

////////////////////////////////////////////////////////////////////////////////
