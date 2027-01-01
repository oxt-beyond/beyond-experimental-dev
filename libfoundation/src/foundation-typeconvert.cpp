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

#include "foundation.h"
#include "foundation-private.h"
#include "foundation-auto.h"

#define R8L 384

static OXTSpan<const char>::const_iterator
skip_spaces(OXTSpan<const char>::const_iterator p_start,
            OXTSpan<const char>::const_iterator p_end)
{
    auto t_iter = p_start;
    while (t_iter != p_end && isspace(uint8_t(*t_iter)))
        ++t_iter;
    return t_iter;
}

static OXTSpan<const char>
skip_spaces(OXTSpan<const char> p_span)
{
    auto t_iter = skip_spaces(p_span.cbegin(), p_span.cend());
    return p_span.subspan(t_iter - p_span.cbegin());
}

static integer_t OXTU_strtol(OXTSpan<const char> p_char_span,
                            char c,
                            bool reals,
                            bool octals,
                            bool& done,
                            OXTSpan<const char>& r_remainder)
{
	done = false;
    OXTSpan<const char>::const_iterator t_start = p_char_span.cbegin(),
        t_end = p_char_span.cend(),
        t_chars = t_start;
    t_chars = skip_spaces(t_chars, t_end);
	if (t_chars == t_end)
		return 0;
	bool negative = false;
	// OXT-Beyond: without a sign while it is read. Nothing stops a number of more than
	// eight digits with 0x before it, which keeps its last 32 bits.
	uinteger_t value = 0;
	if (*t_chars == '-' || *t_chars == '+')
	{
		negative = *t_chars == '-';
		++t_chars;
	}
	if (t_chars == t_end)
		return 0;
	uinteger_t startlength = t_end - t_chars;
	uint16_t base = 10;
	if (t_chars != t_end && *t_chars == '0')
    {
	    if (t_end - t_chars > 2 && OXTNativeCharFold(*(t_chars + 1)) == 'x')
		{
			base = 16;
			t_chars += 2;
		}
		else
        {
			if (octals)
			{
				base = 8;
				t_chars += 1;
			}
        }
    }
	while (t_chars != t_end)
	{
		if (isdigit((uint8_t)*t_chars))
		{
			integer_t v = *t_chars - '0';
			if (base < 16 && (integer_t)value > INTEGER_MAX / base - v)  // prevent overflow
				return 0;
			value *= base;
			value += v;
		}
		else
			if (isspace((uint8_t)*t_chars))
			{
                t_chars = skip_spaces(t_chars, t_end);
				if (t_chars != t_end && *t_chars == c)
				{
					++t_chars;
				}
				break;
			}
			else
				if (t_chars != t_end && c && *t_chars == c)
				{
					++t_chars;
					break;
				}
				else
					if (*t_chars == '.')
					{
						if (startlength > 1)
						{
							if (reals)
							{
								// MDW-2013-06-09: [[ Bug 10964 ]] Round integral values to nearest
								//   (consistent with getuint4() and round()).
								if (*(t_chars+1) > '4')
								{
									value++;
								}
								do
								{
									++t_chars;
								}
								while (t_chars != t_end && isdigit((uint8_t)*t_chars));
							}
							else
								do
								{
									++t_chars;
								}
								while (t_chars != t_end && *t_chars == '0');
							if (t_chars == t_end)
								break;
							if (*t_chars == c || isspace((uint8_t)*t_chars))
							{
								++t_chars;
								break;
							}
						}
						return 0;
					}
					else
					{
						char t_char = OXTNativeCharFold(*t_chars);
						if (base == 16 && t_char >= 'a' && t_char <= 'f')
						{
							value *= base;
							value += t_char - 'a' + 10;
						}
						else
							return 0;
					}
		++t_chars;
	}
	if (negative)
		value = 0 - value;
	t_chars = skip_spaces(t_chars, t_end);
	done = true;
	r_remainder = p_char_span.subspan(t_chars - t_start);
	return (integer_t)value;
}

static real64_t OXTU_strtor8(OXTSpan<const char> p_chars,
                            bool convertoctals,
                            bool & r_done)
{
	/* Attempt to convert as an integer */
	{
		OXTSpan<const char> t_remainder;
		bool t_done = false;
		integer_t t_int_val = OXTU_strtol(p_chars, '\0', false, convertoctals,
		                                 t_done, t_remainder);
		if (t_done)
		{
			r_done = t_remainder.empty();
			return t_int_val;
		}
	}

	r_done = false;

	p_chars = skip_spaces(p_chars);
	if (p_chars.empty())
		return 0;

	if (p_chars.size() > 1)
	{
		if ((OXTNativeCharFold(p_chars[1]) == 'x' &&
		     (p_chars.size() == 2 || !isxdigit(p_chars[2]))) ||
		    (p_chars[1] == '+' || p_chars[1] == '-'))
		{
			return 0;
		}
	}

	/* We need a null-terminated buffer to pass to strtod().  Assume
	 * that all 64-bit real numbers can be represented unambiguously
	 * using at most R8L characters. */
	char t_buff[R8L + 1];
	if (p_chars.size() > R8L)
		return 0;
	memcpy(t_buff, p_chars.data(), p_chars.size());
	t_buff[p_chars.size()] = '\0';

	char *t_end = nil;
	real64_t t_value = strtod(t_buff, &t_end);
	if (t_end == t_buff)
		return 0;

	p_chars = skip_spaces(p_chars.subspan(t_end - t_buff));
	if (!p_chars.empty())
		return 0;

	r_done = true;
	return t_value;
}

// OXT-Beyond: whether a string may be a number, for one that is not held as
//   native characters: false if it has a character that is not native, begins
//   with one that no number begins with, or goes on after the end of the first
//   word. That comes soon in any other text, however long, so a text that is
//   changed again and again is not gone through each time it is compared.
static bool
can_be_number(OXTStringRef p_string)
{
    if (OXTStringIsNative(p_string))
        return true;
    
    const unichar_t *t_chars = OXTStringGetCharPtr(p_string);
    uindex_t t_length = OXTStringGetLength(p_string);
    bool t_begun = false, t_ended = false, t_in_brackets = false;
    for (uindex_t i = 0; i < t_length; i++)
    {
        char_t t_char;
        if (!OXTUnicodeCharMapToNative(t_chars[i], t_char))
            return false;
        
        // (OXTU_strtol lets a NUL end a number)
        if (t_char == '\0')
            continue;
        
        // (strtod knows "inf", "nan" and "nan(12)" too, on macOS and Android
        // with spaces in the brackets)
        if (t_in_brackets)
            t_in_brackets = t_char != ')';
        else if (isspace(t_char))
            t_ended = t_begun;
        else if (t_ended ||
                 (!t_begun && strchr("0123456789+-.iInN", t_char) == nullptr))
            return false;
        else
        {
            t_begun = true;
            t_in_brackets = t_char == '(';
        }
    }
    
    return true;
}

OXT_DLLEXPORT_DEF
bool OXTTypeConvertStringToLongInteger(OXTStringRef p_string, integer_t& r_converted)
{
    if (!can_be_number(p_string))
        return false;
    
    OXTAutoStringRefAsCString t_cstring;
	if (!t_cstring . Lock(p_string))
		return false;

	bool t_done = false;
	OXTSpan<const char> t_remainder;
	integer_t t_converted = OXTU_strtol(t_cstring.Span(), '\0', false, false,
	                                   t_done, t_remainder);
	if (t_done && t_remainder.empty())
	{
		r_converted = t_converted;
		return true;
	}
	else
	{
		return false;
	}
}

OXT_DLLEXPORT_DEF
bool OXTTypeConvertStringToReal(OXTStringRef p_string, real64_t& r_converted, bool p_convert_octals)
{
    if (!can_be_number(p_string))
        return false;
    
    OXTAutoStringRefAsCString t_cstring;
	if (!t_cstring . Lock(p_string))
		return false;

	bool t_done = false;
	real64_t t_value = OXTU_strtor8(t_cstring.Span(), p_convert_octals, t_done);
    
    if (t_done)
        r_converted = t_value;
    
    return t_done;
}


OXT_DLLEXPORT_DEF
bool OXTTypeConvertDataToReal(OXTDataRef p_data, real64_t& r_converted, bool p_convert_octals)
{
    bool t_done = false;
    real64_t t_value = OXTU_strtor8(OXTDataGetSpan<const char>(p_data),
                                   p_convert_octals, t_done);
    
    if (t_done)
        r_converted = t_value;
    
    return t_done;
}

OXT_DLLEXPORT_DEF
bool OXTTypeConvertStringToBool(OXTStringRef p_string, bool& r_converted)
{
    if (OXTStringIsEqualTo(p_string, kOXTTrueString, kOXTStringOptionCompareCaseless))
    {
        r_converted = true;
        return true;
    }
    
    if (OXTStringIsEqualTo(p_string, kOXTFalseString, kOXTStringOptionCompareCaseless))
    {
        r_converted = false;
        return true;
    }
    
    return false;
}
