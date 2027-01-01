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
#include "oxtstring.h"

#include "util.h"
#include "urlencoding.h"

#include "exec-filters.h"
#include "exec-strings.h"

#include "foundation-filters.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTFiltersIsoToMac(OXTDataRef p_source, OXTDataRef &r_result)
{
	OXTAutoByteArray t_buffer;
	const char_t *t_srcptr;
	uindex_t t_srclen;
	t_srcptr = OXTDataGetBytePtr(p_source);
	t_srclen = OXTDataGetLength(p_source);

	if (!t_buffer.New(t_srclen))
		return false;

	uint1 *sptr = (uint1 *)t_buffer.Bytes();
	uindex_t len = t_srclen;
	while (len--)
		*sptr++ = OXTisotranslations[*t_srcptr++];

	return t_buffer.CreateDataAndRelease(r_result);
}

bool OXTFiltersMacToIso(OXTDataRef p_source, OXTDataRef &r_result)
{
	OXTAutoByteArray t_buffer;
	const char_t *t_srcptr;
	uindex_t t_srclen;
	t_srcptr = OXTDataGetBytePtr(p_source);
	t_srclen = OXTDataGetLength(p_source);

	if (!t_buffer.New(t_srclen))
		return false;

	uint1 *sptr = (uint1 *)t_buffer.Bytes();
	uindex_t len = t_srclen;
	while (len--)
		*sptr++ = OXTmactranslations[*t_srcptr++];

	return t_buffer.CreateDataAndRelease(r_result);
}

////////////////////////////////////////////////////////////////////////////////

void OXTFiltersEvalCompress(OXTExecContext& ctxt, OXTDataRef p_source, OXTDataRef& r_result)
{
	if (!OXTFiltersCompress(p_source, r_result))
		ctxt.LegacyThrow(EE_COMPRESS_ERROR);
}

void OXTFiltersEvalDecompress(OXTExecContext& ctxt, OXTDataRef p_source, OXTDataRef& r_result)
{
	if (!OXTFiltersIsCompressed(p_source))
		ctxt.LegacyThrow(EE_DECOMPRESS_NOTCOMPRESSED);
	else if (!OXTFiltersDecompress(p_source, r_result))
		ctxt.LegacyThrow(EE_DECOMPRESS_ERROR);
}

//////////

void OXTFiltersEvalBase64Decode(OXTExecContext& ctxt, OXTStringRef p_source, OXTDataRef& r_result)
{
	if (!OXTFiltersBase64Decode(p_source, r_result))
		ctxt.Throw();
}

void OXTFiltersEvalBase64Encode(OXTExecContext& ctxt, OXTDataRef p_source, OXTStringRef& r_result)
{
	if (!OXTFiltersBase64Encode(p_source, r_result))
		ctxt.Throw();
}

//////////

// OXT-Beyond: HyperXTalk's quotedPrintableEncode and quotedPrintableDecode
// are handlers of the HyperXTalk compatibility library
// (extensions/libraries/hxtcompat), which binds to these by name, not
// functions of the engine: a script's own handlers of those names then come
// first, as they did before
extern "C" OXT_DLLEXPORT_DEF bool OXTHyperXTalkQuotedPrintableEncode(OXTDataRef p_data, OXTStringRef& r_string)
{
	return OXTFiltersQuotedPrintableEncode(p_data, r_string);
}

extern "C" OXT_DLLEXPORT_DEF bool OXTHyperXTalkQuotedPrintableDecode(OXTStringRef p_string, OXTDataRef& r_data)
{
	return OXTFiltersQuotedPrintableDecode(p_string, r_data);
}

//////////

void OXTFiltersEvalIsoToMac(OXTExecContext& ctxt, OXTDataRef p_source, OXTDataRef& r_result)
{
	if (!OXTFiltersIsoToMac(p_source, r_result))
		ctxt.Throw();
}

void OXTFiltersEvalMacToIso(OXTExecContext& ctxt, OXTDataRef p_source, OXTDataRef& r_result)
{
	if (!OXTFiltersMacToIso(p_source, r_result))
		ctxt.Throw();
}

//////////

void OXTFiltersEvalUrlEncode(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef& r_result)
{
    // SN-2014-12-02: [[ Bug 14015 ]] Need a further checking for allowing the UTF-8 encoding for URLs
    //  at the script level
	if (!OXTFiltersUrlEncode(p_source, false, r_result))
		ctxt.Throw();
}

void OXTFiltersEvalUrlDecode(OXTExecContext& ctxt, OXTStringRef p_source, OXTStringRef& r_result)
{
    // SN-2014-12-02: [[ Bug 14015 ]] Need a further checking for allowing the UTF-8 encoding for URLs
    //  at the script level
	if (!OXTFiltersUrlDecode(p_source, false, r_result))
		ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

#define BINARY_NOCOUNT (UINDEX_MAX - 1)
#define BINARY_ALL (UINDEX_MAX)

// From exec-strings.cpp
extern bool OXTStringsEvalTextEncoding(OXTStringRef p_encoding, OXTStringEncoding &r_encoding);

// OXT-Beyond: isdigit is not for characters above 255.
static bool OXTU_istemplatedigit(unichar_t p_char)
{
	return p_char >= '0' && p_char <= '9';
}

static bool OXTU_gettemplate(OXTStringRef format, uindex_t &x_offset, unichar_t &cmd, uindex_t &count, OXTStringEncoding &r_encoding)
{
	cmd = OXTStringGetCharAtIndex(format, x_offset++);    
    
    // Check the encoding specified by the user
    if (OXTStringGetCharAtIndex(format, x_offset) == '{')
    {
        uindex_t t_brace_end;
        OXTAutoStringRef t_encoding_string;
        if (!OXTStringFirstIndexOfChar(format, '}', x_offset, kOXTStringOptionCompareExact, t_brace_end))
            // No ending curly brace: error
            return false;
        
        if (!OXTStringCopySubstring(format, OXTRangeMakeMinMax(x_offset, t_brace_end), &t_encoding_string))
            return false;
        
        x_offset = t_brace_end + 1;
        
        if (!OXTStringsEvalTextEncoding(*t_encoding_string, r_encoding))
            // Encoding not recognised
            return false;    
    }
	if (OXTU_istemplatedigit(OXTStringGetCharAtIndex(format, x_offset)))
    {
        OXTAutoNumberRef t_number;
        uindex_t t_number_size;
        t_number_size = 1;

        while (OXTU_istemplatedigit(OXTStringGetCharAtIndex(format, x_offset + t_number_size)))
            t_number_size++;

        if (OXTNumberParseOffset(format, x_offset, t_number_size, &t_number))
        {        
            count = OXTNumberFetchAsUnsignedInteger(*t_number);
            x_offset += t_number_size;
        }
        else
            count = 0;
    }
	else
    {
		if (OXTStringGetCharAtIndex(format, x_offset) == '*')
		{
			count = BINARY_ALL;
			x_offset++;
		}
		else
			count = 1;
    }
    
    return true;
}

// OXT-Beyond: what a letter of binaryDecode's format reads, x_offset bytes into the data. Each
//   function below reads for the letters it names, moves x_offset, and says in r_done whether there
//   was enough data for that; if not, it has read nothing, and the variable stays as it is. They
//   return false when the memory runs out.

// "a" and "A": characters. "A" leaves out the spaces and nulls at the end
static bool OXTU_decode_chars(const byte_t *p_data, uindex_t p_length, uindex_t& x_offset, uindex_t p_count, bool p_trim, OXTValueRef& r_result, bool& r_done)
{
	uindex_t count = p_count;
	if (count == BINARY_ALL)
		count = p_length - x_offset;
	else if (count == BINARY_NOCOUNT)
		count = 1;
	if (count > p_length - x_offset)
		return true;

	const byte_t *src = p_data + x_offset;
	uint4 size = count;
	while (p_trim && size > 0 && (src[size - 1] == '\0' || src[size - 1] == ' '))
		size--;

	r_done = true;
	x_offset += count;
	return OXTStringCreateWithBytes(src, size, kOXTStringEncodingNative, false, (OXTStringRef&)r_result);
}

// "b" and "B": bits, as the characters 0 and 1. "B" starts with the highest of a byte
static bool OXTU_decode_bits(const byte_t *p_data, uindex_t p_length, uindex_t& x_offset, uindex_t p_count, bool p_highest_first, OXTValueRef& r_result, bool& r_done)
{
	uindex_t count = p_count;
	uint64_t t_most = uint64_t(p_length - x_offset) * 8;
	if (count == BINARY_ALL)
	{
		// (a string has no room for more)
		if (t_most > UINDEX_MAX)
			return OXTErrorThrowOutOfMemory();
		count = (uindex_t)t_most;
	}
	else if (count == BINARY_NOCOUNT)
		count = 1;
	if (count > t_most)
		return true;

	OXTAutoNativeCharArray t_buffer;
	if (!t_buffer.New(count))
		return false;

	const uint1 *src = (const uint1 *)p_data + x_offset;
	char_t *dest = t_buffer.Chars();
	uint1 value = 0;
	for (uindex_t i = 0 ; i < count ; i++)
	{
		if (i % 8 == 0)
			value = *src++;
		else if (p_highest_first)
			value <<= 1;
		else
			value >>= 1;
		*dest++ = (value & (p_highest_first ? 0x80 : 1)) ? '1' : '0';
	}

	r_done = true;
	x_offset += (count + 7) / 8;
	return t_buffer.CreateStringAndRelease((OXTStringRef&)r_result);
}

// "h" and "H": hexadecimal digits. "H" starts with the higher one of a byte
static bool OXTU_decode_hex(const byte_t *p_data, uindex_t p_length, uindex_t& x_offset, uindex_t p_count, bool p_highest_first, OXTValueRef& r_result, bool& r_done)
{
	uindex_t count = p_count;
	uint64_t t_most = uint64_t(p_length - x_offset) * 2;
	if (count == BINARY_ALL)
	{
		// (a string has no room for more)
		if (t_most > UINDEX_MAX)
			return OXTErrorThrowOutOfMemory();
		count = (uindex_t)t_most;
	}
	else if (count == BINARY_NOCOUNT)
		count = 1;
	if (count > t_most)
		return true;

	OXTAutoNativeCharArray t_buffer;
	if (!t_buffer.New(count))
		return false;

	static const char hexdigit[] = "0123456789abcdef";
	const uint1 *src = (const uint1 *)p_data + x_offset;
	char_t *dest = t_buffer.Chars();
	uint1 value = 0;
	for (uindex_t i = 0 ; i < count ; i++)
	{
		if (i % 2 == 0)
			value = *src++;
		else if (p_highest_first)
			value <<= 4;
		else
			value >>= 4;
		*dest++ = hexdigit[p_highest_first ? (value >> 4) & 0xf : value & 0xf];
	}

	r_done = true;
	x_offset += (count + 1) / 2;
	return t_buffer.CreateStringAndRelease((OXTStringRef&)r_result);
}

// The next bytes as a number of that type. False if there are not enough
template <typename T>
static bool OXTU_decode_number_as(const byte_t *p_data, uindex_t p_length, uindex_t& x_offset, T& r_value)
{
	if (x_offset + sizeof(T) > p_length)
		return false;
	memcpy(&r_value, p_data + x_offset, sizeof(T));
	x_offset += sizeof(T);
	return true;
}

template <typename T>
static bool OXTU_decode_number_as_it_is(const byte_t *p_data, uindex_t p_length, uindex_t& x_offset, real64_t& r_number)
{
	T t_value;
	if (!OXTU_decode_number_as(p_data, p_length, x_offset, t_value))
		return false;
	r_number = t_value;
	return true;
}

// The letters that are numbers: "m", "M", "n" and "N" have the highest byte first, and the others
// the order of the processor
static bool OXTU_decode_number(unichar_t p_cmd, const byte_t *p_data, uindex_t p_length, uindex_t& x_offset, real64_t& r_number)
{
	uint2 t_short;
	uint4 t_long;
	switch (p_cmd)
	{
	case 'c':
		return OXTU_decode_number_as_it_is<int1>(p_data, p_length, x_offset, r_number);
	case 'C':
		return OXTU_decode_number_as_it_is<uint1>(p_data, p_length, x_offset, r_number);
	case 's':
		return OXTU_decode_number_as_it_is<int2>(p_data, p_length, x_offset, r_number);
	case 'S':
		return OXTU_decode_number_as_it_is<uint2>(p_data, p_length, x_offset, r_number);
	case 'i':
		return OXTU_decode_number_as_it_is<int4>(p_data, p_length, x_offset, r_number);
	case 'I':
		return OXTU_decode_number_as_it_is<uint4>(p_data, p_length, x_offset, r_number);
	case 'f':
		return OXTU_decode_number_as_it_is<float>(p_data, p_length, x_offset, r_number);
	case 'd':
		return OXTU_decode_number_as_it_is<double>(p_data, p_length, x_offset, r_number);

	// MW-2007-09-11: [[ Bug 5315 ]] Make sure we coerce to signed integers
	//   before we convert to doubles - failing to do this results in getting
	//   unsigned results on little endian machines.
	case 'm':
	case 'n':
		if (!OXTU_decode_number_as(p_data, p_length, x_offset, t_short))
			return false;
		t_short = OXTSwapInt16HostToNetwork(t_short);
		r_number = p_cmd == 'm' ? (real64_t)t_short : (real64_t)(int2)t_short;
		return true;
	case 'M':
	case 'N':
		if (!OXTU_decode_number_as(p_data, p_length, x_offset, t_long))
			return false;
		t_long = OXTSwapInt32HostToNetwork(t_long);
		r_number = p_cmd == 'M' ? (real64_t)t_long : (real64_t)(int4)t_long;
		return true;
	default:
		return false;
	}
}

// How many of these bytes are left without the spaces at the end, for "U"
static uindex_t OXTU_decode_size_without_spaces(const byte_t *p_data, uindex_t p_size, OXTStringEncoding p_encoding)
{
	OXTAutoDataRef t_encoded_space;
	// OXT-Beyond: there is no space to look for in an encoding
	//   that this platform does not have ("CP1252" is only on
	//   Windows), and no text below, as with "u".
	if (!OXTStringEncode(OXTSTR(" "), p_encoding, false, &t_encoded_space))
		return p_size;

	const byte_t *t_space_ptr = OXTDataGetBytePtr(*t_encoded_space);
	uindex_t t_space_length = OXTDataGetLength(*t_encoded_space);
	if (t_space_length == 0)
		return p_size;

	uindex_t t_size = p_size;
	uindex_t t_temp_size = p_size;
	// stop looking for spaces when an encoded space char won't fit within the remaining data
	while (t_space_length <= t_temp_size)
	{
		if (memcmp(p_data + t_temp_size - t_space_length, t_space_ptr, t_space_length) == 0)
		{
			t_size = t_temp_size - t_space_length;
			t_temp_size = t_size;
		}
		// The byte might be offset, we need to try to offset at most the size of the encoded space
		else if (t_size - t_temp_size == t_space_length)
			break;
		else
			--t_temp_size;
	}
	return t_size;
}

void OXTFiltersEvalBinaryDecode(OXTExecContext& ctxt, OXTStringRef p_format, OXTDataRef p_data, OXTValueRef *r_results, uindex_t p_result_count, integer_t& r_done)
{
	if (p_data == nil)
	{
		ctxt . LegacyThrow(EE_BINARYD_BADPARAM);
		return;
	}

    uindex_t t_format_length;
    uindex_t t_format_index;
    t_format_length = OXTStringGetLength(p_format);
    t_format_index = 0;

	const byte_t *t_data_ptr = OXTDataGetBytePtr(p_data);
	uindex_t length = OXTDataGetLength(p_data);

	uindex_t t_index = 0;
	uindex_t offset = 0;
	uindex_t done = 0;

	bool t_success = true;

	while (t_success && t_format_index < t_format_length && offset < length)
	{
		unichar_t cmd;
		uindex_t count;
        OXTStringEncoding t_encoding = kOXTStringEncodingNative;

		if (!OXTU_gettemplate(p_format, t_format_index, cmd, count, t_encoding))
        {
            // Invalid format specified
            ctxt . Throw();
            return;
        }
            
		if (count == 0 && cmd != '@')
			continue;

		if (cmd != 'x' && t_index >= p_result_count)
		{
			ctxt.LegacyThrow(EE_BINARYD_BADDEST);
			return;
		}

		bool t_done = false;
		switch (cmd)
		{
		case 'a':
		case 'A':
			t_success = OXTU_decode_chars(t_data_ptr, length, offset, count, cmd == 'A', r_results[t_index], t_done);
			break;
		case 'b':
		case 'B':
			t_success = OXTU_decode_bits(t_data_ptr, length, offset, count, cmd == 'B', r_results[t_index], t_done);
			break;
		case 'h':
		case 'H':
			t_success = OXTU_decode_hex(t_data_ptr, length, offset, count, cmd == 'H', r_results[t_index], t_done);
			break;
		case 'c':
		case 'C':
		case 's':
		case 'S':
		case 'i':
		case 'I':
		case 'm':
		case 'M':
		case 'n':
		case 'N':
		case 'f':
		case 'd':
			if (count == BINARY_ALL || count == BINARY_NOCOUNT)
				count = 1;
			while (t_success && count--)
			{
				real64_t t_number = 0;
				if (!OXTU_decode_number(cmd, t_data_ptr, length, offset, t_number))
				{
					offset = length;
					break;
				}
				t_success = OXTNumberCreateWithReal(t_number, (OXTNumberRef&)r_results[t_index]);
				if (!t_success)
					break;

				done++;
				if (count)
				{
					t_index++;
					if (t_index >= p_result_count)
					{
						ctxt.LegacyThrow(EE_BINARYD_BADPARAM);
						return;
					}
				}
			}
			break;
        case 'u':
        case 'U':
			// OXT-Beyond: no more bytes than there are. With a count that
			//   was too large, those after the data in memory came along.
			if (count == BINARY_ALL || count > length - offset)
				count = length - offset;

			// (An encoding that the system doesn't have leaves the variable as it is)
			if (!OXTStringCreateWithBytes(t_data_ptr + offset,
					cmd == 'U' ? OXTU_decode_size_without_spaces(t_data_ptr + offset, count, t_encoding) : count,
					t_encoding, false, (OXTStringRef&)r_results[t_index]) &&
				OXTNoMemoryIsWhy())
			{
				ctxt . Throw();
				return;
			}

			t_done = true;
			offset += count;
			break;
		case 'x':
			if (count == BINARY_NOCOUNT)
				count = 1;
			if (count == BINARY_ALL || (count > (length - offset)))
				offset = length;
			else
				offset += count;
                
            // OXT-Beyond: an "x" may come after the last variable, where there
            //   is no result to set.
            if (t_index < p_result_count)
                r_results[t_index] = nil;
            t_done = true;
            break;
		default:
			ctxt.LegacyThrow(EE_BINARYD_BADFORMAT);
			return;
		}
		if (t_done)
			done++;
		t_index++;
	}

	if (t_success)
	{
		r_done = done;
		return;
	}

	ctxt.Throw();
}

// OXT-Beyond: room for that many bytes more. A format can ask for any number of them. If the array had
//   more than a text can have then (which has a null after its last one), it is the same as when there
//   is no memory for them.
static bool extend_array(OXTAutoByteArray& p_chars, size_t p_byte_count)
{
	if (p_byte_count >= UINDEX_MAX - p_chars.ByteCount())
		return OXTErrorThrowOutOfMemory();
	return p_chars.Extend((uindex_t)(p_chars.ByteCount() + p_byte_count));
}

bool append_to_array(OXTAutoByteArray& p_chars, const void* p_bytes, size_t p_byte_count)
{
	size_t t_size = p_chars.ByteCount();
	if (!extend_array(p_chars, p_byte_count))
		return false;

	OXTMemoryCopy(p_chars.Bytes() + t_size, p_bytes, p_byte_count);
	return true;
}

bool pad_array(OXTAutoByteArray& p_chars, char_t p_pad, size_t p_count)
{
	size_t t_size = p_chars.ByteCount();
	if (!extend_array(p_chars, p_count))
		return false;

	for (uinteger_t i = 0; i < p_count; i++)
		p_chars.Bytes()[t_size + i] = p_pad;

	return true;
}

// OXT-Beyond: what a letter of binaryEncode's format writes at the end of the bytes so far. Each
//   function below returns false when the memory runs out, and says in r_valid whether the value
//   is one for that letter.

// How many of the characters of a value a letter takes
static uindex_t OXTU_encode_count(uindex_t p_count, uindex_t p_length)
{
	if (p_count == BINARY_ALL)
		return p_length;
	if (p_count == BINARY_NOCOUNT)
		return 1;
	return p_count;
}

// "a" and "A": characters, and after them nulls or spaces
static bool OXTU_encode_chars(OXTAutoByteArray& x_buffer, const char_t *p_chars, uindex_t p_length, uindex_t p_count, char_t p_pad)
{
	if (p_length >= p_count)
		return append_to_array(x_buffer, p_chars, p_count);
	return append_to_array(x_buffer, p_chars, p_length) &&
		pad_array(x_buffer, p_pad, p_count - p_length);
}

// "b" and "B": bits, from the characters 0 and 1. "B" starts with the highest of a byte
static bool OXTU_encode_bits(OXTAutoByteArray& x_buffer, const char_t *p_chars, uindex_t p_length, uindex_t p_count, bool p_bigendian, bool& r_valid)
{
	size_t t_char_count = x_buffer.ByteCount();
	size_t t_output_count = p_count / 8 + (p_count % 8 != 0 ? 1 : 0);
	if (!extend_array(x_buffer, t_output_count))
		return false;

	char_t *cursor = x_buffer.Bytes() + t_char_count;
	char_t *buffer_end = cursor + t_output_count;
	uint1 value = 0;
	uindex_t count = OXTU_min(p_count, p_length);
	uindex_t offset;
	for (offset = 0 ; offset < count ; offset++)
	{
		value = p_bigendian ? (value << 1) : (value >> 1);
		if (p_chars[offset] == '1')
			value |= p_bigendian ? 1 : 0x80;
		else if (p_chars[offset] != '0')
		{
			r_valid = false;
			return true;
		}
		if ((offset + 1) % 8 == 0)
		{
			*cursor++ = value;
			value = 0;
		}
	}
	if ((offset % 8) != 0)
	{
		if (p_bigendian)
			value <<= 8 - (offset % 8);
		else
			value >>= 8 - (offset % 8);
		*cursor++ = value;
	}
	while (cursor < buffer_end)
		*cursor++ = '\0';
	return true;
}

// "h" and "H": hexadecimal digits. "H" starts with the higher one of a byte
static bool OXTU_encode_hex(OXTAutoByteArray& x_buffer, const char_t *p_chars, uindex_t p_length, uindex_t p_count, bool p_bigendian, bool& r_valid)
{
	size_t t_char_count = x_buffer.ByteCount();
	size_t t_output_count = p_count / 2 + p_count % 2;
	if (!extend_array(x_buffer, t_output_count))
		return false;

	char_t *cursor = x_buffer.Bytes() + t_char_count;
	char_t *buffer_end = cursor + t_output_count;
	uint1 value = 0;
	uindex_t count = OXTU_min(p_count, p_length);
	uindex_t offset;
	for (offset = 0 ; offset < count ; offset++)
	{
		value = p_bigendian ? (value << 4) : (value >> 4);
		if (!isxdigit(p_chars[offset]))
		{
			r_valid = false;
			return true;
		}
		int c = p_chars[offset] - '0';
		if (c > 9)
			c += ('0' - 'A') + 10;
		if (c > 16)
			c += ('A' - 'a');
		value |= p_bigendian ? (c & 0xf) : ((c << 4) & 0xf0);
		if (offset % 2)
		{
			*cursor++ = value;
			value = 0;
		}
	}
	if (offset % 2)
	{
		if (p_bigendian)
			value <<= 4;
		else
			value >>= 4;
		*cursor++ = (unsigned char) value;
	}
	while (cursor < buffer_end)
		*cursor++ = '\0';
	return true;
}

// The letters that take the characters of a value
static bool OXTU_encode_string(OXTExecContext& ctxt, OXTAutoByteArray& x_buffer, unichar_t p_cmd, uindex_t p_count, OXTValueRef p_value, bool& r_valid)
{
	OXTAutoStringRef t_string;
	if (!ctxt.ForceToString(p_value, &t_string))
		return false;

	OXTAutoStringRefAsNativeChars t_auto_native;
	const char_t* t_native;
	uindex_t t_length;
	if (!t_auto_native . Lock(*t_string, t_native, t_length))
		return false;

	uindex_t count = OXTU_encode_count(p_count, t_length);
	switch (p_cmd)
	{
	case 'a':
	case 'A':
		return OXTU_encode_chars(x_buffer, t_native, t_length, count, p_cmd == 'a' ? '\0' : ' ');
	case 'b':
	case 'B':
		return OXTU_encode_bits(x_buffer, t_native, t_length, count, p_cmd == 'B', r_valid);
	case 'h':
	case 'H':
		return OXTU_encode_hex(x_buffer, t_native, t_length, count, p_cmd == 'H', r_valid);
	default:
		// "x": nulls
		return pad_array(x_buffer, '\0', count);
	}
}

template <typename T>
static bool OXTU_encode_number_as(OXTAutoByteArray& x_buffer, T p_value)
{
	return append_to_array(x_buffer, &p_value, sizeof(T));
}

// The letters that are numbers: "m", "M", "n" and "N" have the highest byte first, and the others
// the order of the processor
static bool OXTU_encode_number(OXTAutoByteArray& x_buffer, unichar_t p_cmd, real64_t p_number)
{
	// OXT-Beyond: a number that is too large for the bytes that it is
	//   written in is cut to its last ones, by way of an int4. What
	//   comes of it at once is up to the processor: the 32-bit Linux
	//   engine's made the bytes 80 00 of every n over 32,767.
	switch (p_cmd)
	{
	case 'c':
		return OXTU_encode_number_as(x_buffer, (int1)OXTRealToInteger<int4>(p_number));
	case 'C':
		return OXTU_encode_number_as(x_buffer, (uint1)OXTRealToInteger<int4>(p_number));
	case 's':
		return OXTU_encode_number_as(x_buffer, (int2)OXTRealToInteger<int4>(p_number));
	case 'S':
		return OXTU_encode_number_as(x_buffer, OXTRealToInteger<uint2>(p_number));
	case 'i':
		return OXTU_encode_number_as(x_buffer, OXTRealToInteger<int4>(p_number));
	case 'I':
		return OXTU_encode_number_as(x_buffer, OXTRealToInteger<uint4>(p_number));
	case 'm':
		return OXTU_encode_number_as(x_buffer, (int2)OXTSwapInt16HostToNetwork(OXTRealToInteger<uint2>(p_number)));
	case 'M':
		return OXTU_encode_number_as(x_buffer, (uint4)OXTSwapInt32HostToNetwork(OXTRealToInteger<uint4>(p_number)));
	case 'n':
		return OXTU_encode_number_as(x_buffer, (int2)OXTSwapInt16HostToNetwork((int2)OXTRealToInteger<int4>(p_number)));
	case 'N':
		return OXTU_encode_number_as(x_buffer, (int4)OXTSwapInt32HostToNetwork(OXTRealToInteger<int4>(p_number)));
	case 'f':
		return OXTU_encode_number_as(x_buffer, (float)p_number);
	default:
		// "d"
		return OXTU_encode_number_as(x_buffer, (double)p_number);
	}
}

// "u" and "U" with a count: as many whole characters as fit into that many bytes, and after them
// nulls or spaces
static bool OXTU_encode_text(OXTAutoByteArray& x_buffer, OXTStringRef p_text, OXTStringEncoding p_encoding, uindex_t p_count, bool p_with_spaces, bool& r_valid)
{
	uindex_t t_byte_pos = 0;
	uindex_t t_cu_pos = 0;
	uindex_t t_char_pos = 0;

	// (It is known from the start that so many do not fit)
	if (p_count >= UINDEX_MAX - x_buffer . ByteCount())
		return OXTErrorThrowOutOfMemory();

	// Loop until we have reached either the output byte-amount specified by the user
	// or the length of the string given
	while (t_byte_pos < p_count && t_cu_pos < OXTStringGetLength(p_text))
	{
		OXTAutoStringRef t_char_substring;
		OXTAutoDataRef t_encoded_char;
		OXTRange t_cu_range;
		if (!OXTStringMapIndices(p_text, kOXTCharChunkTypeGrapheme, OXTRangeMake(t_char_pos, 1), t_cu_range) ||
			!OXTStringCopySubstring(p_text, t_cu_range, &t_char_substring))
			return false;

		if (!OXTStringEncode(*t_char_substring, p_encoding, false, &t_encoded_char))
		{
			r_valid = false;
			return true;
		}

		// Tests whether the encoded char fits in the amount given
		if (t_byte_pos + OXTDataGetLength(*t_encoded_char) > p_count)
			break;

		if (!append_to_array(x_buffer, OXTDataGetBytePtr(*t_encoded_char), OXTDataGetLength(*t_encoded_char)))
			return false;
		t_byte_pos += OXTDataGetLength(*t_encoded_char);
		t_cu_pos += t_cu_range . length;
		++t_char_pos;
	}

	// Check whether padding is needed
	if (t_byte_pos == p_count)
		return true;

	if (p_with_spaces)
	{
		// We pad with as many spaces as possible
		OXTAutoDataRef t_encoded_space;
		if (!OXTStringEncode(OXTSTR(" "), p_encoding, false, &t_encoded_space))
		{
			r_valid = false;
			return true;
		}

		const byte_t *t_space_bytes = OXTDataGetBytePtr(*t_encoded_space);
		uindex_t t_space_length = OXTDataGetLength(*t_encoded_space);

		while (t_byte_pos + t_space_length <= p_count)
		{
			if (!append_to_array(x_buffer, t_space_bytes, t_space_length))
				return false;
			t_byte_pos += t_space_length;
		}

		// In case the last space would have overfitted the byte amount
		if (t_byte_pos == p_count)
			return true;
	}

	// Pad the remaining bytes needed with NULL
	return extend_array(x_buffer, p_count);
}

void OXTFiltersEvalBinaryEncode(OXTExecContext& ctxt, OXTStringRef p_format, OXTValueRef *p_params, uindex_t p_param_count, OXTDataRef& r_string)
{
	OXTAutoByteArray t_buffer;
	uindex_t t_index = 0;
    
    uindex_t t_format_index;
    uindex_t t_format_length;
    t_format_length = OXTStringGetLength(p_format);
    t_format_index = 0;

	bool t_success = true;

	// OXT-Beyond: a "u" that names no encoding has that of the "u{...}" before
	//   it, else ASCII, as in every build until now. It was never set, so it
	//   was what was in memory: as Visual Studio 2022 lays out the 64-bit
	//   engine, and in LiveCode 9.6.3 on Windows, that ended the engine.
	OXTStringEncoding t_encoding = kOXTStringEncodingASCII;

	while (t_success && t_format_index < t_format_length)
	{
		unichar_t cmd;
		uindex_t count;
        
		if (!OXTU_gettemplate(p_format, t_format_index, cmd, count, t_encoding))
        {
            ctxt . Throw();
            return;
        }
        
		if (count == 0 && cmd != '@')
		{
			t_index++;
			continue;
		}
		if (t_index >= p_param_count)
		{
			ctxt.LegacyThrow(EE_BINARYE_BADPARAM);
			return;
		}

		OXTValueRef t_value = p_params[t_index++];

		bool t_valid = true;
		switch (cmd)
		{
		case 'a':
		case 'A':
		case 'b':
		case 'B':
		case 'h':
		case 'H':
		case 'x':
			t_success = OXTU_encode_string(ctxt, t_buffer, cmd, count, t_value, t_valid);
			break;
		case 'c':
		case 'C':
		case 's':
		case 'S':
		case 'i':
		case 'I':
		case 'm':
		case 'M':
		case 'n':
		case 'N':
		case 'f':
		case 'd':
			if (count == BINARY_ALL || count == BINARY_NOCOUNT)
				count = 1;
			while (t_success && count--)
			{
				real64_t t_number;
				if (!ctxt.ConvertToReal(t_value, t_number))
				{
					t_valid = false;
					break;
				}
				t_success = OXTU_encode_number(t_buffer, cmd, t_number);
				if (count)
				{
					if (t_index >= p_param_count)
					{
						ctxt.LegacyThrow(EE_BINARYE_BADPARAM);
						return;
					}
					t_value = p_params[t_index++];
				}
			}
			break;
        case 'u':
        case 'U':
            {
                OXTAutoStringRef t_param;
                
                if (!ctxt . ForceToString(t_value, &t_param))
                {
                    ctxt . Throw();
                    return;
                }
                
                if (count == BINARY_ALL)
                {
                    // Get all the bytes of the encoded string
                    OXTAutoDataRef t_encoded_string;
                    // OXT-Beyond: not every platform has every encoding, and
                    //   the engine ended when it was not there, here and below.
                    if (OXTStringEncode(*t_param, t_encoding, false, &t_encoded_string))
                        t_success = append_to_array(t_buffer, OXTDataGetBytePtr(*t_encoded_string), OXTDataGetLength(*t_encoded_string));
                    else
                        t_valid = false;
                }
                else
                    t_success = OXTU_encode_text(t_buffer, *t_param, t_encoding, count, cmd == 'U', t_valid);
                break;
            }
		default:
			ctxt.LegacyThrow(EE_BINARYE_BADFORMAT);
			return;
		}

		if (!t_valid)
		{
			ctxt.LegacyThrow(EE_BINARYE_BADFORMAT, t_value);
			return;
		}
	}

	if (t_success && t_buffer.CreateDataAndRelease(r_string))
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTFiltersEvalUniDecodeToEncoding(OXTExecContext& ctxt, OXTDataRef p_src, OXTNameRef p_lang, OXTDataRef& r_dest)
{
	uinteger_t t_dest_charset = OXTU_languagetocharset(OXTNameGetString(p_lang));

	if (OXTU_unicodetomultibyte(p_src, t_dest_charset, r_dest))
		return;

	ctxt.Throw();
}

void OXTFiltersEvalUniDecodeToNative(OXTExecContext& ctxt, OXTDataRef p_input, OXTStringRef &r_output)
{
	if (OXTStringDecode(p_input, kOXTStringEncodingUTF16, false, r_output))
		return;
	
	ctxt.Throw();
}

void OXTFiltersEvalUniEncodeFromEncoding(OXTExecContext& ctxt, OXTDataRef p_src, OXTNameRef p_lang, OXTDataRef& r_dest)
{
	uinteger_t t_dest_charset = OXTU_languagetocharset(OXTNameGetString(p_lang));

	if (OXTU_multibytetounicode(p_src, t_dest_charset, r_dest))
		return;

	ctxt.Throw();
}

void OXTFiltersEvalUniEncodeFromNative(OXTExecContext& ctxt, OXTStringRef p_input, OXTDataRef &r_output)
{
	if (OXTStringEncode(p_input, kOXTStringEncodingUTF16, false, r_output))
		return;
	
	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////
