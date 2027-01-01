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

#include <foundation.h>

#include "foundation-auto.h"
#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

inline uint8_t isvalid(uint8_t x)
{
	return ((x >= 'A' && x <= 'Z') || (x >= 'a' && x <= 'z') ||
	        (x >= '0' && x <= '9') || x == '+' || x == '/');
}

inline uint8_t val(uint8_t x)
{
	return (x >= 'A' && x <= 'Z' ? x - 'A' :
	        (x >= 'a' && x <= 'z' ? x - 'a' + 26 :
	         (x >= '0' && x <= '9' ? x - '0' + 52 :
	          (x == '+' ? 62 : (x == '/' ? 63 : 0)))));
}

bool OXTFiltersBase64Decode(OXTStringRef p_src, OXTDataRef& r_dst)
{
	OXTAutoByteArray buffer;
    
    uint32_t l;
    OXTAutoStringRefAsNativeChars t_native;
    const char_t *s = nil;
    byte_t *p = nil;
    
    if (!t_native . Lock(p_src, s, l))
        return false;
    
	if (!buffer . New(l))
		return false;
    
	p = buffer . Bytes();
    
	uint8_t c[5];
	c[4] = '\0';
    
	while (l)
	{
		uint16_t i = 0;
		int16_t pad = -1;
		uint32_t d;
        
		while (i < 4)
		{
			if (l--)
				c[i] = *s++;
			else
				c[i] = '=';
			if (c[i] && isvalid(c[i]))
			{
				i++;
				continue;
			}
			if (c[i] && c[i] != '=')
				continue;
			while ((!c[i] || c[i] == '=') && i < 4)
			{
				pad++;
				c[i++] = 0;
				c[i] = '=';
			}
		}
        
		d = (val(c[0]) << 18) | (val(c[1]) << 12) | (val(c[2]) << 6) | val(c[3]);
        
		if (pad < 2)
			*p++ = (d & 0xff0000) >> 16;
		if (pad < 1)
			*p++ = (d & 0xff00) >> 8;
		if (pad < 0)
			*p++ = d & 0xff;
        
		if (c[4] == '=')
		{
			*p = 0;
			break;
		}
	}
    
    
	buffer . Shrink(p - buffer . Bytes());
    
	return buffer . CreateDataAndRelease(r_dst);
}

//////////

inline uint8_t lav(uint8_t x)
{
	return (x <= 25 ? x + 'A' : (x >= 26 && x <= 51 ? x + 'a' - 26 :
	                             (x >= 52 && x <= 61 ? x + '0' - 52 :
	                              (x == 62 ? '+' : (x == 63 ? '/' : '?')))));
}

bool OXTFiltersBase64Encode(OXTDataRef p_src, OXTStringRef& r_dst)
{
	OXTAutoNativeCharArray buffer;
	uint32_t size;
    
	const char_t *s = nil;
	char_t *p = nil;
    
	size = OXTDataGetLength(p_src);
	s = (char_t *)OXTDataGetBytePtr(p_src);
    
	// OXT-Beyond: this was worked out in 32 bits, and was too little for a
	//   gigabyte or more, which was then written behind the memory taken.
	uint64_t newsize = uint64_t(size) * 4 / 3 + size / 54 + 5;
	if (newsize > UINDEX_MAX)
		return OXTErrorThrowOutOfMemory();
	if (!buffer.New(uindex_t(newsize)))
		return false;
    
	p = buffer.Chars();
	char_t *linestart = p;
    
	while (size)
	{
		uint8_t c[3];
		uint8_t d;
		int16_t i = 0;
		int16_t pad = -1;
        
		while (i < 3)
		{
			if (size)
			{
				c[i++] = *s++;
				size--;
			}
			else
			{
				c[i++] = 0;
				pad++;
			}
		}
        
		d = c[0] >> 2;
		*p++ = lav(d);
        
		if (pad < 2)
		{
			d = ((c[0] & 0x3) << 4) | (c[1] >> 4);
			*p++ = lav(d);
		}
		else
			*p++ = '=';
        
		if (pad < 1)
		{
			d = ((c[1] & 0xf) << 2) | (c[2] >> 6);
			*p++ = lav(d);
		}
		else
			*p++ = '=';
        
		if (pad < 0)
		{
			d = c[2] & 0x3f;
			*p++ = lav(d);
		}
		else
			*p++ = '=';
		if (p - linestart == 72)
		{
			*p++ = '\n';
			linestart = p;
		}
	}
    
	buffer.Shrink(p - buffer.Chars());
	return buffer.CreateStringAndRelease(r_dst);
}

//////////

// OXT-Beyond: quoted-printable (RFC 2045, section 6.7), from HyperXTalk's
// libfoundation/src/foundation-filters.cpp, for the quotedPrintableEncode
// and quotedPrintableDecode of the HyperXTalk compatibility library
// (extensions/libraries/hxtcompat, through engine/src/exec-filters.cpp).
//
// Encoding: bytes 33 to 126 stay as they are, but "="; space and tab do too,
// unless a line break or the end comes next; CR and LF stay as they are and
// start a new line; every other byte becomes "=XX" in upper-case hex. A
// longer line is broken with soft line breaks ("=" and CR LF), so that no
// line is longer than 76 characters, a soft line break's "=" included, as
// the RFC asks. (HyperXTalk's lines could be 77 characters, and its buffer
// was too small for data that is mostly bytes to encode.)
bool OXTFiltersQuotedPrintableEncode(OXTDataRef p_src, OXTStringRef& r_dst)
{
	const uint8_t *s = OXTDataGetBytePtr(p_src);
	uindex_t size = OXTDataGetLength(p_src);

	// A byte is at most 3 characters, and at least 73 come before each soft
	// line break (3 more)
	uint64_t t_capacity = uint64_t(size) * 3 + (uint64_t(size) / 24 + 1) * 3;
	if (t_capacity > UINDEX_MAX)
		return false;

	OXTAutoNativeCharArray buffer;
	if (!buffer.New(uindex_t(t_capacity)))
		return false;

	static const char_t hex[] = "0123456789ABCDEF";

	char_t *p = buffer.Chars();
	uindex_t col = 0;
	for (uindex_t i = 0; i < size; i++)
	{
		uint8_t c = s[i];
		if (c == '\r' || c == '\n')
		{
			*p++ = c;
			col = 0;
			continue;
		}

		// Whether this is the last byte of its line
		bool at_end = i + 1 == size || s[i + 1] == '\r' || s[i + 1] == '\n';
		bool is_ws = c == ' ' || c == '\t';
		bool must_encode = c == '=' || (is_ws && at_end) ||
		                   (c < 0x20 && !is_ws) || c > 0x7e;
		uindex_t needed = must_encode ? 3 : 1;

		// The last characters of a line need no room for a soft line
		// break's "="
		if (col + needed > (at_end ? 76u : 75u))
		{
			*p++ = '=';
			*p++ = '\r';
			*p++ = '\n';
			col = 0;
		}

		if (must_encode)
		{
			*p++ = '=';
			*p++ = hex[c >> 4];
			*p++ = hex[c & 0xf];
		}
		else
			*p++ = c;
		col += needed;
	}

	buffer.Shrink(p - buffer.Chars());
	return buffer.CreateStringAndRelease(r_dst);
}

static int __OXTFiltersQuotedPrintableHexValue(char_t p_char)
{
	if (p_char >= '0' && p_char <= '9')
		return p_char - '0';
	if (p_char >= 'A' && p_char <= 'F')
		return p_char - 'A' + 10;
	if (p_char >= 'a' && p_char <= 'f')
		return p_char - 'a' + 10;
	return -1;
}

// Decoding: "=XX" (hex in either case) becomes its byte, a soft line break
// ("=" and CR LF, or "=" and LF) is left out, and everything else stays as
// it is, an "=" that starts neither included. The string is read as native
// text (as its bytes, when it holds data).
bool OXTFiltersQuotedPrintableDecode(OXTStringRef p_src, OXTDataRef& r_dst)
{
	OXTAutoStringRefAsNativeChars t_native;
	const char_t *s = nil;
	uindex_t l = 0;
	if (!t_native.Lock(p_src, s, l))
		return false;

	OXTAutoByteArray buffer;
	if (!buffer.New(l))
		return false;

	byte_t *p = buffer.Bytes();
	uindex_t i = 0;
	while (i < l)
	{
		if (s[i] == '=' && i + 1 < l)
		{
			if (s[i + 1] == '\r' && i + 2 < l && s[i + 2] == '\n')
			{
				i += 3;
				continue;
			}
			if (s[i + 1] == '\n')
			{
				i += 2;
				continue;
			}
			if (i + 2 < l)
			{
				int hi = __OXTFiltersQuotedPrintableHexValue(s[i + 1]);
				int lo = __OXTFiltersQuotedPrintableHexValue(s[i + 2]);
				if (hi >= 0 && lo >= 0)
				{
					*p++ = byte_t((hi << 4) | lo);
					i += 3;
					continue;
				}
			}
		}
		*p++ = byte_t(s[i++]);
	}

	buffer.Shrink(p - buffer.Bytes());
	return buffer.CreateDataAndRelease(r_dst);
}

////////////////////////////////////////////////////////////////////////////////

#include "zlib.h"

#define GZIP_HEAD_CRC     0x02 /* bit 1 set: header CRC present */
#define GZIP_EXTRA_FIELD  0x04 /* bit 2 set: extra field present */
#define GZIP_ORIG_NAME    0x08 /* bit 3 set: original file name present */
#define GZIP_COMMENT      0x10 /* bit 4 set: file comment present */
#define GZIP_RESERVED     0xE0
#define GZIP_HEADER_SIZE 10
static char_t gzip_header[GZIP_HEADER_SIZE] = { (char_t)0x1f, (char_t)0x8b,
    Z_DEFLATED, 0, 0, 0, 0, 0, 0, 3 };

// OXT-Beyond: zlib gets its own memory here as well. So a small block comes from the engine's
// reserve when there is no other, and where there is none at all that is known to be the reason.
static voidpf __OXTFiltersAllocateForZlib(voidpf, uInt p_count, uInt p_size)
{
	void *t_block;
	return OXTMemoryAllocate(size_t(p_count) * p_size, t_block) ? t_block : Z_NULL;
}

static void __OXTFiltersFreeForZlib(voidpf, voidpf p_block)
{
	OXTMemoryDeallocate(p_block);
}

static void __OXTFiltersClearZlibStream(z_stream& r_stream)
{
	memset(&r_stream, 0, sizeof(z_stream));
	r_stream.zalloc = __OXTFiltersAllocateForZlib;
	r_stream.zfree = __OXTFiltersFreeForZlib;
}

bool OXTFiltersCompress(OXTDataRef p_source, OXTDataRef& r_result)
{
	const byte_t *t_src_ptr = OXTDataGetBytePtr(p_source);
	uindex_t t_src_len = OXTDataGetLength(p_source);

	z_stream zstrm;
	__OXTFiltersClearZlibStream(zstrm);
	if (deflateInit2(&zstrm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, 0) != Z_OK)
		return false;

	// The compressed bytes have a header in front of them, and behind them four
	// bytes for a checksum and four for the number of bytes that there were
	uint64_t size = uint64_t(deflateBound(&zstrm, t_src_len)) + GZIP_HEADER_SIZE + 8;
	OXTAutoByteArray t_buffer;
	if (size > UINDEX_MAX || !t_buffer.New(uindex_t(size)))
	{
		deflateEnd(&zstrm);
		return false;
	}

	memcpy(t_buffer.Bytes(), gzip_header, GZIP_HEADER_SIZE);
	zstrm.next_in = (unsigned char *)t_src_ptr;
	zstrm.avail_in = t_src_len;
	zstrm.next_out = (unsigned char *)t_buffer.Bytes() + GZIP_HEADER_SIZE;
	zstrm.avail_out = uindex_t(size) - GZIP_HEADER_SIZE - 8;
	bool t_success = deflate(&zstrm, Z_FINISH) == Z_STREAM_END;
	uint32_t osize = zstrm.total_out + GZIP_HEADER_SIZE;
	deflateEnd(&zstrm);
	if (!t_success)
		return false;

	uint32_t check = crc32(0L, Z_NULL, 0);
	check = crc32(check, (unsigned char *)t_src_ptr, t_src_len);
    check = OXTSwapInt32HostToLittle(check);
	memcpy(t_buffer.Bytes() + osize, &check, 4);
	check = t_src_len;
    check = OXTSwapInt32HostToLittle(check);
	memcpy(t_buffer.Bytes() + osize + 4, &check, 4);
    
	t_buffer.Shrink(osize + 8);
	return t_buffer.CreateDataAndRelease(r_result);
}

static bool __OXTFiltersIsGzipHeader(const byte_t *p_bytes, size_t p_length)
{
	return p_length >= GZIP_HEADER_SIZE &&
			p_bytes[0] == gzip_header[0] &&
			p_bytes[1] == gzip_header[1] &&
			p_bytes[2] == gzip_header[2] &&
			(p_bytes[3] & GZIP_RESERVED) == 0;
}

bool OXTFiltersIsCompressed(OXTDataRef p_source)
{
	return __OXTFiltersIsGzipHeader(OXTDataGetBytePtr(p_source), OXTDataGetLength(p_source));
}

// Moves the position from the start of a gzip header to the compressed bytes that
// come behind it. The header has parts that can be there or not (RFC 1952).
static bool __OXTFiltersSkipGzipHeader(const byte_t *p_bytes, size_t p_length, size_t& x_position)
{
	size_t t_at = x_position;
	if (p_length - t_at < GZIP_HEADER_SIZE)
		return false;

	uint8_t t_flags = p_bytes[t_at + 3];
	t_at += GZIP_HEADER_SIZE;

	// OXT-Beyond: the two bytes that say how long the extra field is come on top
	//   of it. They were not skipped, so no such file could be decompressed.
	if ((t_flags & GZIP_EXTRA_FIELD) != 0)
	{
		if (p_length - t_at < 2)
			return false;
		t_at += 2 + (p_bytes[t_at] | (p_bytes[t_at + 1] << 8));
	}

	if ((t_flags & GZIP_ORIG_NAME) != 0)
		while (t_at < p_length && p_bytes[t_at++] != 0)
			;
	if ((t_flags & GZIP_COMMENT) != 0)
		while (t_at < p_length && p_bytes[t_at++] != 0)
			;
	if ((t_flags & GZIP_HEAD_CRC) != 0)
		t_at += 2;

	if (t_at > p_length)
		return false;

	x_position = t_at;
	return true;
}

// OXT-Beyond: the last four bytes say how much there is, in a file that has one
//   part, and nothing behind it. That was believed. A file that was cut off, or
//   that has anything behind it, could ask for up to 4 gigabytes, and gave zeros
//   behind what there was, or only the beginning of it. A gzip file can also have
//   several parts, one behind the other (RFC 1952, section 2.2): only the first
//   of them was looked at. The number is where to start from now, and how much
//   there is, is what comes out.
//
//   What was accepted still is: a file that was cut off gives what is there, and
//   the checksum is not looked at.
bool OXTFiltersDecompress(OXTDataRef p_source, OXTDataRef& r_result)
{
	const byte_t *t_bytes = OXTDataGetBytePtr(p_source);
	size_t t_length = OXTDataGetLength(p_source);

	size_t t_position = 0;
	if (!__OXTFiltersSkipGzipHeader(t_bytes, t_length, t_position))
		return false;

	uint32_t t_claimed;
	memcpy(&t_claimed, t_bytes + t_length - 4, 4);
	t_claimed = OXTSwapInt32LittleToHost(t_claimed);

	if (t_length < t_position + 8)
	{
		if (t_claimed != 0)
			return false;
		r_result = OXTValueRetain(kOXTEmptyData);
		return true;
	}

	z_stream zstrm;
	__OXTFiltersClearZlibStream(zstrm);
	if (inflateInit2(&zstrm, -MAX_WBITS) != Z_OK)
		return false;

	// (Two bits can be 258 bytes, at the most)
	uint64_t t_most = OXTMin(uint64_t(t_length) * 1032 + 1, uint64_t(UINDEX_MAX));
	uint64_t t_capacity = t_claimed != 0 && t_claimed <= t_most ? t_claimed : OXTMin(uint64_t(t_length) * 4, t_most);

	// How much is there from all parts, and from those that are complete
	uindex_t t_count = 0, t_complete = 0;
	byte_t *t_buffer = nil;
	bool t_success = OXTMemoryAllocate(size_t(t_capacity), t_buffer);
	bool t_is_first = true;
	while(t_success)
	{
		zstrm.next_in = const_cast<byte_t *>(t_bytes + t_position);
		zstrm.avail_in = uInt(t_length - t_position);
		zstrm.next_out = t_buffer + t_count;
		zstrm.avail_out = uInt(t_capacity - t_count);

		int t_error = inflate(&zstrm, Z_FINISH);
		t_position = t_length - zstrm.avail_in;
		t_count = uindex_t(t_capacity - zstrm.avail_out);

		if (t_error == Z_STREAM_END)
		{
			t_complete = t_count;
			t_is_first = false;

			// The checksum and the number of bytes, and then there may be
			// another part
			t_position += 8;
			if (t_position >= t_length ||
				!__OXTFiltersIsGzipHeader(t_bytes + t_position, t_length - t_position) ||
				!__OXTFiltersSkipGzipHeader(t_bytes, t_length, t_position))
				break;
			t_success = inflateReset(&zstrm) == Z_OK;
		}
		else if (t_error == Z_MEM_ERROR)
			t_success = false;
		else if (t_error != Z_OK && t_error != Z_BUF_ERROR)
		{
			// (What is behind the first part may be none, after all)
			t_count = t_complete;
			t_success = !t_is_first;
			break;
		}
		else if (zstrm.avail_out == 0)
		{
			// There is more than there is room for
			t_success = t_capacity < UINDEX_MAX;
			if (t_success)
			{
				t_capacity = OXTMin(t_capacity * 2 + 1024, uint64_t(UINDEX_MAX));
				t_success = OXTMemoryReallocate(t_buffer, size_t(t_capacity), t_buffer);
			}
		}
		else
			// It was cut off
			break;
	}
	inflateEnd(&zstrm);

	if (t_success && t_count == 0)
	{
		OXTMemoryDeallocate(t_buffer);
		r_result = OXTValueRetain(kOXTEmptyData);
		return true;
	}

	if (t_success && t_count < t_capacity)
		t_success = OXTMemoryReallocate(t_buffer, t_count, t_buffer);
	if (t_success)
		t_success = OXTDataCreateWithBytesAndRelease(t_buffer, t_count, r_result);
	if (!t_success)
		OXTMemoryDeallocate(t_buffer);
	return t_success;
}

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

bool OXTFiltersUrlEncode(OXTStringRef p_source, OXTStringRef& r_result)
{
	OXTAutoStringRefAsUTF8String t_utf8_string;
	const char *s;
	uindex_t l;
	uindex_t size;
    
    // SN-2014-11-13: [[ Bug 14015 ]] We don't want to nativise the string,
    // but rather to encode it in UTF-8 and write the bytes (a '%' will be added).
	if (!t_utf8_string.Lock (p_source))
        return false;
    
	s = *t_utf8_string;
	l = t_utf8_string.Size();
	size = l + 1;
	size += size / 4;
    
    OXTAutoNativeCharArray buffer;
    if (!buffer . New(size))
        return false;
    
    char_t *dptr = buffer . Chars();
    while (l--)
    {
        if ((uindex_t)(dptr - buffer . Chars()) + 7 > size)
        {
            uint32_t newsize = size + size / 4 + 7;
            uint32_t offset = dptr - buffer . Chars();
            if (!buffer . Extend(newsize))
                return false;
            dptr = buffer . Chars() + offset;
            size = newsize;
        }
        const char_t *sptr = (const char_t *)url_table[(uint8_t)*s++];
        do
        {
            *dptr++ = *sptr++;
        }
        while (*sptr);
    }
    
    buffer . Shrink(dptr - buffer . Chars());
    
    return buffer . CreateStringAndRelease(r_result);
}

bool OXTFiltersUrlDecode(OXTStringRef p_source, OXTStringRef& r_result)
{
    // SN-2014-11-13: [[ Bug 14015 ]] We don't want to use a nativised string, but
    // bytes, as we can get UTF-8 characters (now usable in 7.0)
    OXTAutoByteArray t_buffer;
    char_t *t_srcptr;
    uindex_t t_srclen;
    
    if (!OXTStringConvertToNative(p_source, t_srcptr, t_srclen))
        return false;
    
    if (!t_buffer . New(t_srclen))
	{
		OXTMemoryDeleteArray (t_srcptr);
        return false;
	}
    
    const uint8_t *sptr = (uint8_t *)t_srcptr;
    const uint8_t *eptr = sptr + t_srclen;
    uint8_t *dptr = (uint8_t*)t_buffer . Bytes();
    while (sptr < eptr)
    {
        if (*sptr == '%')
        {
            // OXT-Beyond: a digit missing at the end ("5%", "5%4") reads as 0,
            //   as in the engine's urlDecode. What came behind the end was read.
            uint8_t source = sptr + 1 < eptr ? OXTNativeCharUppercase(sptr[1]) : 0;
            sptr++;
            uint8_t value = 0;
            if (isdigit(source))
                value = (source - '0') << 4;
            else
                if (source >= 'A' && source <= 'F')
                    value = (source - 'A' + 10) << 4;
            source = sptr + 1 < eptr ? OXTNativeCharUppercase(sptr[1]) : 0;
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
    
    // SN-2014-11-13: [[ Bug 14015 ]] The string is UTF-8 encoded, not native.
    return OXTStringCreateWithBytes(t_buffer . Bytes(), t_buffer.ByteCount(), kOXTStringEncodingUTF8, false, r_result);
}

////////////////////////////////////////////////////////////////////////////////

