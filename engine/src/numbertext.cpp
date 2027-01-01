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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "numbertext.h"
#include "osspec.h"

#include <cmath>

////////////////////////////////////////////////////////////////////////////////

void OXTU_strip(char *sptr, uint2 trailing, uint2 force)
{
	if (trailing == 0)
		return;
	char *eptr = &sptr[strlen(sptr)];
	sptr = strchr(sptr, '.');
	uint2 count = force;
	while (count--)
		sptr++;
	while (--eptr > sptr)
		if (*eptr == '0')
		{
			*eptr = '\0';
			if (*(eptr - 1) == '.')
			{
				*(eptr - 1) = '\0';
				break;
			}
		}
		else
			break;
}

bool OXTU_r8tos(real8 n, uint2 fw, uint2 trailing, uint2 force, OXTStringRef &r_string)
{
	// An outsize number format is left to format into a buffer on the heap,
	// as every format used to.
	if (fw > 64 || trailing > 64)
	{
		char *t_heap_str = nil;
		uint4 t_heap_s = 0;
		if (OXTU_r8tos(t_heap_str, t_heap_s, n, fw, trailing, force) == 0)
		{
			delete[] t_heap_str;
			return false;
		}
		
		OXTAutoStringRef t_heap_string;
		if (!OXTStringCreateWithCStringAndRelease(t_heap_str, &t_heap_string))
		{
			delete[] t_heap_str;
			return false;
		}
		
		return OXTStringSetNumericValue(*t_heap_string, n) &&
				OXTStringCopy(*t_heap_string, r_string);
	}
	
	// Otherwise the text is formatted into a local buffer: as it is R8L bytes
	// long, the buffer-based OXTU_r8tos uses it as it stands rather than
	// allocating one. (The longest text a number can give with at most 64
	// trailing places is 309 digits, a sign, the point and the places.)
	char t_buffer[R8L];
	char *t_str = t_buffer;
	uint4 t_s = R8L;
	uint4 t_length = OXTU_r8tos(t_str, t_s, n, fw, trailing, force);
	if (t_length == 0)
		return false;
	
	OXTAutoStringRef t_string;
	if (!OXTStringCreateWithNativeChars((const char_t *)t_str, t_length, &t_string))
		return false;

	if (!OXTStringSetNumericValue(*t_string, n))
		return false;

	return OXTStringCopy(*t_string, r_string);
}

// Most of the numbers which get turned into text are whole numbers: counters,
// indices, lengths. This formats one directly, producing exactly the text
// that sprintf("%0*.*f") followed by OXTU_strip gives for the same number
// format, and returns false (leaving d untouched) if n is not a whole number
// it can handle.
static bool OXTU_r8tos_whole(char *d, real8 n, uint2 fw, uint2 trailing, uint2 force)
{
	// Every whole number up to 2^53 in magnitude is represented exactly.
	if (!(n >= -9007199254740992.0 && n <= 9007199254740992.0))
		return false;
	
	int64_t t_integer = (int64_t)n;
	if ((real8)t_integer != n)
		return false;
	
	// Anything but a modest number format is left to sprintf.
	if (fw > 64 || trailing > 64)
		return false;
	
	// Minus zero is formatted with its sign, as sprintf does; the caller
	// takes the sign off again.
	bool t_negative = std::signbit(n);
	uint64_t t_magnitude = t_negative ? (uint64_t)-t_integer : (uint64_t)t_integer;
	
	char t_digits[20];
	uint4 t_digit_count = 0;
	do
	{
		t_digits[t_digit_count++] = (char)('0' + t_magnitude % 10);
		t_magnitude /= 10;
	}
	while (t_magnitude != 0);
	
	// The field width applies to the full text - sign, digits, point and all
	// the trailing places - and is made up with zeros after the sign.
	uint4 t_full_length = (t_negative ? 1 : 0) + t_digit_count + (trailing != 0 ? 1 + trailing : 0);
	uint4 t_padding = fw > t_full_length ? fw - t_full_length : 0;
	
	// Every trailing place of a whole number is a zero, so stripping leaves
	// only the forced places, and no point if there are none of those.
	uint4 t_places = trailing == 0 ? 0 : (force < trailing ? force : trailing);
	
	if (t_negative)
		*d++ = '-';
	while (t_padding-- != 0)
		*d++ = '0';
	while (t_digit_count != 0)
		*d++ = t_digits[--t_digit_count];
	if (t_places != 0)
	{
		*d++ = '.';
		while (t_places-- != 0)
			*d++ = '0';
	}
	*d = '\0';
	
	return true;
}

uint4 OXTU_r8tos(char *&d, uint4 &s, real8 n,
                uint2 fw, uint2 trailing, uint2 force)
{
	// OXT-Beyond: as much room as the format asks for: its width, or the 309 digits
	//   that a number can have, a sign, the point and the places. It was R8L for
	//   every format, and a longer one ("set the numberFormat to tLongText") wrote
	//   on over whatever was in memory behind it.
	uint4 t_needed = OXTU_max((uint4)fw, 309U + 2U + trailing) + 1;
	if (t_needed < R8L)
		t_needed = R8L;
	
	if (d == NULL || s < t_needed)
	{
		delete[] d;
		d = new (nothrow) char[t_needed];
		if (d == NULL)
			return 0;
		s = t_needed;
	}
	if (n < 0.0 && n >= -OXT_EPSILON)
		n = 0.0;
    
    if (OXTS_isfinite(n))
    {
        if (!OXTU_r8tos_whole(d, n, fw, trailing, force))
        {
            snprintf(d, s, "%0*.*f", fw, trailing, n);
            OXTU_strip(d, trailing, force);
        }
    }
    else
    {
        snprintf(d, s, "%f", n);
    }
	
	// 2007-09-11: [[ Bug 5321 ]] If the first character is '-', we must check
	//   to see if the value is actually '0', and if it is remove the '-'.
	if (*d == '-')
	{
		bool t_is_zero;
		t_is_zero = true;
		for(char *dptr = d + 1; *dptr != '\0'; ++dptr)
			if (*dptr == 'e')
				break;
			else if (*dptr != '.' && *dptr != '0')
			{
				t_is_zero = false;
				break;
			}

		if (t_is_zero)
			memmove(d, d + 1, strlen(d));
	}

	return (uint4)strlen(d);
}

////////////////////////////////////////////////////////////////////////////////
