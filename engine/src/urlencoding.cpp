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

#include "prefix.h"

#include "globdefs.h"

#include "foundation.h"
#include "foundation-auto.h"

#include "urlencoding.h"

////////////////////////////////////////////////////////////////////////////////

static const char * const url_table[256] =
    {
        "%00", "%01", "%02", "%03", "%04", "%05", "%06", "%07", "%08", "%09",
        "%0D%0A", "%0B", "%0C", "%0D", "%0E", "%0F", "%10", "%11", "%12",
        "%13", "%14", "%15", "%16", "%17", "%18", "%19", "%1A", "%1B", "%1C",
        "%1D", "%1E", "%1F", "+", "%21", "%22", "%23", "%24", "%25", "%26",
        "%27", "%28", "%29", "*", "%2B", "%2C", "-", ".", "%2F", "0", "1",
        "2", "3", "4", "5", "6", "7", "8", "9", "%3A", "%3B", "%3C", "%3D",
        "%3E", "%3F", "%40", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J",
        "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X",
        "Y", "Z", "%5B", "%5C", "%5D", "%5E", "_", "%60", "a", "b", "c", "d",
        "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r",
        "s", "t", "u", "v", "w", "x", "y", "z", "%7B", "%7C", "%7D", "%7E",
        "%7F", "%80", "%81", "%82", "%83", "%84", "%85", "%86", "%87", "%88",
        "%89", "%8A", "%8B", "%8C", "%8D", "%8E", "%8F", "%90", "%91", "%92",
        "%93", "%94", "%95", "%96", "%97", "%98", "%99", "%9A", "%9B", "%9C",
        "%9D", "%9E", "%9F", "%A0", "%A1", "%A2", "%A3", "%A4", "%A5", "%A6",
        "%A7", "%A8", "%A9", "%AA", "%AB", "%AC", "%AD", "%AE", "%AF", "%B0",
        "%B1", "%B2", "%B3", "%B4", "%B5", "%B6", "%B7", "%B8", "%B9", "%BA",
        "%BB", "%BC", "%BD", "%BE", "%BF", "%C0", "%C1", "%C2", "%C3", "%C4",
        "%C5", "%C6", "%C7", "%C8", "%C9", "%CA", "%CB", "%CC", "%CD", "%CE",
        "%CF", "%D0", "%D1", "%D2", "%D3", "%D4", "%D5", "%D6", "%D7", "%D8",
        "%D9", "%DA", "%DB", "%DC", "%DD", "%DE", "%DF", "%E0", "%E1", "%E2",
        "%E3", "%E4", "%E5", "%E6", "%E7", "%E8", "%E9", "%EA", "%EB", "%EC",
        "%ED", "%EE", "%EF", "%F0", "%F1", "%F2", "%F3", "%F4", "%F5", "%F6",
        "%F7", "%F8", "%F9", "%FA", "%FB", "%FC", "%FD", "%FE", "%FF"
    };

bool OXTFiltersUrlEncode(OXTStringRef p_source, bool p_use_utf8, OXTStringRef& r_result)
{
    char *t_chars;
    uint4 l;
    int4 size;

    // SN-2014-11-13: [[ Bug 14015 ]] If specified, we don't want to nativise the string,
    // but rather to encode it in UTF-8 and write the bytes (a '%' will be added).
    if (p_use_utf8)
    {
        if (!OXTStringConvertToUTF8(p_source, t_chars, l))
            return false;
    }
    else
    {
        if (!OXTStringConvertToNative(p_source, (char_t*&)t_chars, l))
            return false;
    }

    // AL-2015-02-13: [[ Bug 14602 ]] Use copy of t_chars ptr for iteration so it can be freed properly.
    const char *t_chars_iter = t_chars;
    size = l + 1;
    size += size / 4;

    bool t_success;
    
	OXTAutoNativeCharArray buffer;
    t_success = buffer . New(size);

    if (t_success)
    {
        char_t *dptr;
        dptr = buffer . Chars();
        while (l--)
        {
            if (dptr - buffer . Chars() + 7 > size)
            {
                uint4 newsize = size + size / 4 + 7;
                uint4 offset = dptr - buffer . Chars();
                if (!buffer . Extend(newsize))
                {
                    t_success = false;
                    break;
                }
                
                dptr = buffer . Chars() + offset;
                size = newsize;
            }
            const char_t *sptr = (const char_t *)url_table[(uint1)*t_chars_iter++];
            do
            {
                *dptr++ = *sptr++;
            }
            while (*sptr);
        }
        if (t_success)
            buffer . Shrink(dptr - buffer . Chars());
    }

    OXTMemoryDeleteArray(t_chars);
    if (!t_success)
        return false;
    
	return buffer . CreateStringAndRelease(r_result);
}

bool OXTFiltersUrlDecode(OXTStringRef p_source, bool p_use_utf8, OXTStringRef& r_result)
{
    // SN-2014-11-13: [[ Bug 14015 ]] If specified, we don't want to use a nativised string, but
    // bytes, as we can get UTF-8 characters (now usable in 7.0)
    OXTAutoByteArray t_buffer;
    char_t *t_srcptr;
    uindex_t t_srclen;

    if (!OXTStringConvertToNative(p_source, t_srcptr, t_srclen))
        return false;

    if (!t_buffer . New(t_srclen))
    {
        OXTMemoryDeleteArray(t_srcptr);
        return false;
    }

	const uint1 *sptr = (uint1 *)t_srcptr;
    const uint1 *eptr = sptr + t_srclen;
    uint1 *dptr = (uint1*)t_buffer . Bytes();
	while (sptr < eptr)
	{
		if (*sptr == '%')
		{
            // OXT-Beyond: a digit missing at the end ("5%", "5%4") reads
            // as 0, as the zero byte that ends the copy always gave for
            // the first of them. The second used to be read from one byte
            // past the copy, so "5%" gave "5" and a zero byte on 0.2.7,
            // "5" and a tab on 0.2.8-dp.4, and now and then anything.
            uint1 source = sptr + 1 < eptr ? OXTS_toupper(sptr[1]) : 0;
            sptr++;
			uint1 value = 0;
			if (isdigit(source))
				value = (source - '0') << 4;
			else
				if (source >= 'A' && source <= 'F')
					value = (source - 'A' + 10) << 4;
			source = sptr + 1 < eptr ? OXTS_toupper(sptr[1]) : 0;
			sptr++;
			if (isdigit(source))
				value += source - '0';
			else
				if (source >= 'A' && source <= 'F')
					value += source - 'A' + 10;
			if (value != 13)
				*dptr++ = value;
		}
		else
			if (*sptr == '+')
				*dptr++ = ' ';
			else
				if (*sptr == '\r')
				{
					if (*(sptr + 1) == '\n')
						sptr++;
					*dptr++ = '\n';
				}
				else
					*dptr++ = *sptr;
		sptr++;
	}
    t_buffer.Shrink(dptr - t_buffer.Bytes());

    OXTMemoryDeleteArray(t_srcptr);

    // SN-2014-11-13: [[ Bug 14015 ]] The string might be explicitely UTF-8 encoded.
    if (p_use_utf8)
        return OXTStringCreateWithBytes(t_buffer . Bytes(), t_buffer.ByteCount(), kOXTStringEncodingUTF8, false, r_result);
    else
        return OXTStringCreateWithBytes(t_buffer . Bytes(), t_buffer.ByteCount(), kOXTStringEncodingNative, false, r_result);
}

////////////////////////////////////////////////////////////////////////////////
