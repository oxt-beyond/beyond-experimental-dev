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
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "oxtio.h"

#include "oxterror.h"

#include "exec.h"
#include "osspec.h"
#include "globals.h"
#include "util.h"

#include "stacksecurity.h"
#include "callstack.h"

IO_stat IO_read(void *ptr, uint4 byte_size, IO_handle stream)
{
	return OXTS_readfixed(ptr, byte_size, stream);
}

IO_stat IO_write(const void *ptr, uint4 size, uint4 n, IO_handle stream)
{
	return OXTS_write(ptr, size, n, stream);
}

IO_stat IO_read_to_eof(IO_handle stream, OXTDataRef& r_data)
{
	uint4 nread;
    // SN-2014-05-02 [[ Bug 12351 ]] Ensure we read the right size from a device.
    // With some of them - like mouse pointer - no error is triggered, but writing on it moves the file pointer
    // without increasing the size; that results in nread being 0 - OXTS_tell, so a really large unsigned number
	nread = OXTMin((uint4)OXTS_fsize(stream), (uint4)OXTS_fsize(stream) - (uint4)OXTS_tell(stream));
	OXTAutoByteArray t_bytes;
	if (!t_bytes.New(nread))
		return IO_ERROR;
	// (When reading stops early, this is what came before)
	OXTS_readall(t_bytes.Bytes(), nread, stream, nread);
	t_bytes.Shrink(nread);
	return t_bytes.CreateDataAndRelease(r_data) ? IO_NORMAL : IO_ERROR;
}

IO_stat IO_fgets(char *ptr, uint4 length, IO_handle stream)
{
	uint4 bytes = length;
	if (OXTS_readall(ptr, bytes, stream, bytes) == IO_ERROR)
		return IO_ERROR;
	// OXT-Beyond: at the end of the stream nothing was read, and the line
	// was ended at ptr[bytes - 1], 4 GiB past the buffer (one byte before
	// it in a 32-bit engine): an XBM or XPM picture that ended before its
	// reader was done crashed the engine. That is an empty line and the
	// end of the stream now, which the readers take as a picture that
	// cannot be read.
	if (bytes == 0)
	{
		ptr[0] = '\0';
		return IO_EOF;
	}
	ptr[bytes - 1] = '\0';
	// Up to the end of the first line that has something in it
	char *t_line = ptr + strspn(ptr, "\n");
	t_line[strcspn(t_line, "\n")] = '\0';
	length = OXTCStringLength(ptr) + 1;
	if (length != bytes)
		// IM-2014-07-31: [[ ImageLoader ]] Fix unsigned math resulting in huge positive offsets
		if (OXTS_seek_cur(stream, (int64_t)length - (int64_t)bytes) != IO_NORMAL)
			return IO_ERROR;
	return IO_NORMAL;
}

IO_stat IO_read_real8(real8 *dest, IO_handle stream)
{
	return OXTS_readfixed(dest, sizeof(real8), stream);
}

IO_stat IO_read_uint4(uint4 *dest, IO_handle stream)
{
	IO_stat stat = OXTS_readfixed(dest, sizeof(uint4), stream);
	if (stat != IO_ERROR)
		swap_uint4(dest);
	return stat;
}

IO_stat IO_read_int4(int4 *dest, IO_handle stream)
{
	IO_stat stat = OXTS_readfixed(dest, sizeof(uint4), stream);
	if (stat != IO_ERROR)
		swap_int4(dest);
	return stat;
}

IO_stat IO_read_uint2(uint2 *dest, IO_handle stream)
{
	IO_stat stat = OXTS_readfixed(dest, sizeof(uint2), stream);
	if (stat != IO_ERROR)
		swap_uint2(dest);
	return stat;
}

IO_stat IO_read_int2(int2 *dest, IO_handle stream)
{
	IO_stat stat = OXTS_readfixed(dest, sizeof(int2), stream);
	if (stat != IO_ERROR)
		swap_int2(dest);
	return stat;
}

IO_stat IO_read_uint1(uint1 *dest, IO_handle stream)
{
	return OXTS_readfixed(dest, sizeof(uint1), stream);
}

IO_stat IO_read_int1(int1 *dest, IO_handle stream)
{
	return OXTS_readfixed(dest, sizeof(int1), stream);
}

IO_stat IO_write_real8(real8 dest, IO_handle stream)
{
	return OXTS_write(&dest, sizeof(real8), 1, stream);
}

IO_stat IO_write_real4(real4 dest, IO_handle stream)
{
	return OXTS_write(&dest, sizeof(real4), 1, stream);
}

IO_stat IO_write_uint4(uint4 dest, IO_handle stream)
{
	swap_uint4(&dest);
	return OXTS_write(&dest, sizeof(uint4), 1, stream);
}

IO_stat IO_write_int4(int4 dest, IO_handle stream)
{
	swap_int4(&dest);
	return OXTS_write(&dest, sizeof(int4), 1, stream);
}

IO_stat IO_write_uint2(uint2 dest, IO_handle stream)
{
	swap_uint2(&dest);
	return OXTS_write(&dest, sizeof(uint2), 1, stream);
}

IO_stat IO_write_int2(int2 dest, IO_handle stream)
{
	swap_int2(&dest);
	return OXTS_write(&dest, sizeof(int2), 1, stream);
}

IO_stat IO_write_uint1(uint1 dest, IO_handle stream)
{
	return OXTS_write(&dest, sizeof(uint1), 1, stream);
}

IO_stat IO_write_int1(int1 dest, IO_handle stream)
{
	return OXTS_write(&dest, sizeof(int1), 1, stream);
}

static bool s_is_other_charset = false;

void IO_set_charset(uint1 p_charset)
{
	s_is_other_charset = p_charset != CHARSET;
}

bool IO_is_other_charset(void)
{
	return s_is_other_charset;
}

void IO_translate_text(char *x_text, uint32_t p_length)
{
	if (!s_is_other_charset)
		return;

#ifdef __MACROMAN__
	const uint1 *t_translations = OXTisotranslations;
#else
	const uint1 *t_translations = OXTmactranslations;
#endif
	uint1 *t_text = (uint1 *)x_text;
	for (uint32_t i = 0; i < p_length; i++)
		t_text[i] = t_translations[t_text[i]];
}

IO_stat IO_read_string_legacy_full(char *&r_string, uint32_t &r_length, IO_handle p_stream, uint8_t p_size, bool p_includes_null, bool p_translate)
{
	IO_stat stat;
	
	uint32_t t_length = 0;
	uint32_t t_bytes = 0;
	
	switch (p_size)
	{
		case 1:
		{
			uint8_t t_len;
			if ((stat = IO_read_uint1(&t_len, p_stream)) != IO_NORMAL)
				return stat;
			t_bytes = t_len;
			break;
		}
		case 2:
		{
			uint16_t t_len;
			if ((stat = IO_read_uint2(&t_len, p_stream)) != IO_NORMAL)
				return stat;
			t_bytes = t_len;
			break;
		}
		case 4:
		{
			uint32_t t_len;
			if ((stat = IO_read_uint4(&t_len, p_stream)) != IO_NORMAL)
				return stat;
			t_bytes = t_len;
			break;
		}
	}
	
	OXTAutoCustomPointer<char,OXTMemoryDeallocate> t_string;
	if (t_bytes != 0)
	{
		// OXT-Beyond: Damage, if it is longer than what is left of the file
		//   (IO_too_long_to_read): refused before it is made.
		if (IO_too_long_to_read(t_bytes, p_stream))
			return IO_ERROR;

		t_length = p_includes_null ? t_bytes - 1 : t_bytes;
		if (!OXTMemoryAllocate(t_bytes, &t_string))
			return IO_ERROR;
		stat = OXTStackSecurityRead(*t_string, t_length, p_stream);
		if (stat == IO_NORMAL && p_includes_null)
			stat = IO_read_uint1(reinterpret_cast<uint1*>(*t_string) + t_length,
                                 p_stream);
		if (stat != IO_NORMAL)
			return stat;

		// OXT-Beyond: That byte is the string's nul in a file the engine
		//   wrote. A damaged file can make it something else, and a reader
		//   that goes to the nul (strlen, strtok) then ran on past the end.
		if (p_includes_null)
			(*t_string)[t_length] = '\0';

		if (p_translate)
			IO_translate_text(*t_string, t_length);
	}
	
	r_string = t_string.Release();
	r_length = t_length;
	
	return IO_NORMAL;
}

IO_stat IO_read_cstring_legacy(char *&r_string, IO_handle stream, uint1 size)
{
	uint32_t t_length = 0;
	return IO_read_string_legacy_full(r_string, t_length, stream, size, true, true);
}

IO_stat IO_discard_cstring_legacy(IO_handle stream, uint1 size)
{
    /* TODO[2017-02-06] Refactor so that this doesn't allocate any
     * memory, rather than inefficiently allocating a buffer and then
     * immediately freeing it. */
	OXTAutoCustomPointer<char,OXTMemoryDeallocate> t_discarded;
	return IO_read_cstring_legacy(&t_discarded, stream, size);
}

IO_stat IO_write_string_legacy_full(const OXTString &p_string, IO_handle p_stream, uint8_t p_size, bool p_write_null)
{
	IO_stat stat = IO_NORMAL;
	uint32_t t_strlen = p_string.getlength();
	uint4 length = 0;
	uint32_t t_inc = p_write_null ? 1 : 0;
	switch (p_size)
	{
		case 1:
		{
			uint1 len = t_strlen == 0 ? 0 : OXTU_min(t_strlen + t_inc, MAXUINT1);
			if ((stat = IO_write_uint1(len, p_stream)) != IO_NORMAL)
				return stat;
			length = len;
			break;
		}
		case 2:
		{
			uint2 len = t_strlen == 0 ? 0 : OXTU_min(t_strlen + t_inc, MAXUINT2);
			if ((stat = IO_write_uint2(len, p_stream)) != IO_NORMAL)
				return stat;
			length = len;
			break;
		}
		case 4:
			length = t_strlen == 0 ? 0 : t_strlen + t_inc;
			if ((stat = IO_write_uint4(length, p_stream)) != IO_NORMAL)
				return stat;
			break;
	}
	if (length)
	{
		stat = OXTStackSecurityWrite(p_string.getstring(), length - t_inc, p_stream);
		if (stat == IO_NORMAL && p_write_null)
			stat = IO_write_uint1(0, p_stream);
	}
	return stat;
}

IO_stat IO_write_cstring_legacy(const char *string, IO_handle stream, uint1 size)
{
	return IO_write_string_legacy_full(OXTString(string), stream, size, true);
}

////////////////////////////////////////////////////////////////////////////////

IO_stat IO_read_mccolor(OXTColor& r_color, IO_handle p_stream)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (t_stat == IO_NORMAL)
		t_stat = IO_read_uint2(&r_color . red, p_stream);

	if (t_stat == IO_NORMAL)
		t_stat = IO_read_uint2(&r_color . green, p_stream);

	if (t_stat == IO_NORMAL)
		t_stat = IO_read_uint2(&r_color . blue, p_stream);

	return t_stat;
}

IO_stat IO_write_mccolor(const OXTColor& p_color, IO_handle p_stream)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2(p_color . red, p_stream);

	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2(p_color . green, p_stream);

	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2(p_color . blue, p_stream);

	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////

uint64_t IO_bytes_left(IO_handle p_stream)
{
	int64_t t_size, t_place;
	t_size = OXTS_fsize(p_stream);
	t_place = OXTS_tell(p_stream);
	if (t_size <= 0 || t_place < 0 || t_place > t_size)
		return UINT64_MAX;
	return uint64_t(t_size - t_place);
}

bool IO_too_long_to_read(uint32_t p_length, IO_handle p_stream)
{
	// A short one is not asked about: the file's size and place are a
	// system call each, and its buffer costs nothing.
	return p_length > kIOLongRead && p_length > IO_bytes_left(p_stream);
}

////////////////////////////////////////////////////////////////////////////////

// Read/write a variable length integer. The value is either 2 or 4 bytes long.
// If the top-most bit is set in the first 2 byte word, then the second 2 word
// is present - this allows values up to 16383 to be represented with 2 bytes
// and values up to 2^31-1 in 4.

IO_stat IO_read_uint2or4(uint4 *dest, IO_handle stream)
{
	IO_stat t_stat;
	
	// Read in the first 2-byte word.
	uint16_t t_first;
	t_stat = IO_read_uint2(&t_first, stream);
	if (t_stat != IO_NORMAL)
		return t_stat;
		
	// If the top bit is clear, then we are done so return the value.
	if ((t_first & (1 << 15U)) == 0)
	{
		*dest = t_first;
		return IO_NORMAL;
	}

	// Read in the second 2-byte word.
	uint16_t t_second;
	t_stat = IO_read_uint2(&t_second, stream);
	if (t_stat != IO_NORMAL)
		return t_stat;
	
	// Combine first and second words.
	*dest = (t_first & 0x7fff) | (t_second << 15);
	return IO_NORMAL;
}

IO_stat IO_write_uint2or4(uint4 dest, IO_handle stream)
{
	// If we are writing out a value < 16384, we only need one 2-byte word.
	if (dest < 16384)
		return IO_write_uint2(dest, stream);
		
	// Write out the lowest 15 bits of the value, marking it as having another
	// word by setting the top bit.
	IO_stat t_stat;
	t_stat = IO_write_uint2((dest & 0x7fff) | 0x8000, stream);
	
	// Now write out the remaining 16 top bits.
	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint2(dest >> 15, stream);
	
	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////

// MW-2013-11-20: [[ UnicodeFileFormat ]] If as_unicode is false, this reads a
//   native string; otherwise it reads a byte-swapped UTF-16 string.
IO_stat IO_read_stringref_legacy(OXTStringRef& r_string, IO_handle p_stream, bool p_as_unicode, uint1 p_size)
{
	IO_stat stat = IO_NORMAL;
	OXTStringEncoding t_encoding = p_as_unicode ? kOXTStringEncodingUTF16BE : kOXTStringEncodingNative;
	
	uint4 t_length;
	char *t_bytes;
	if ((stat = IO_read_string_legacy_full(t_bytes, t_length, p_stream, p_size, true, !p_as_unicode)) != IO_NORMAL)
		return stat;
	
	if (!OXTStringCreateWithBytesAndRelease((byte_t *)t_bytes, t_length, t_encoding, false, r_string))
	{
		OXTMemoryDeallocate(t_bytes);
		return IO_ERROR;
	}
	
	return IO_NORMAL;
}

// MW-2013-11-20: [[ UnicodeFileFormat ]] If 'supports_unicode' is false, then this
//   reads the stringref as native; otherwise it expects a self-describing string.
IO_stat IO_read_stringref_new(OXTStringRef& r_string, IO_handle p_stream, bool p_supports_unicode, uint1 p_size)
{
	if (!p_supports_unicode)
		return IO_read_stringref_legacy(r_string, p_stream, false, p_size);
	
	uint32_t t_length;
	if (IO_read_uint2or4(&t_length, p_stream) != IO_NORMAL)
		return IO_ERROR;
	
	// OXT-Beyond: Damage, if it is longer than what is left of the file
	//   (IO_too_long_to_read): refused before a buffer of it is made and
	//   filled with zeros.
	if (IO_too_long_to_read(t_length, p_stream))
		return IO_ERROR;

    if (OXTStackSecurityReadUTF8StringRef(r_string, t_length, p_stream) != IO_NORMAL)
        return IO_ERROR;
	
	return IO_NORMAL;
}

IO_stat IO_write_stringref_legacy(OXTStringRef p_string, IO_handle p_stream, bool p_as_unicode, uint1 p_size)
{
	IO_stat stat = IO_NORMAL;
	OXTStringEncoding t_encoding = p_as_unicode ? kOXTStringEncodingUTF16BE : kOXTStringEncodingNative;
	
	OXTDataRef t_data = nil;
	if (!OXTStringEncode(p_string, t_encoding, false, t_data))
		return IO_ERROR;
	
	uindex_t t_length = OXTDataGetLength(t_data);
	const char *t_bytes = (const char *)OXTDataGetBytePtr(t_data);
	stat = IO_write_string_legacy_full(OXTString(t_bytes, t_length), p_stream, p_size, true);
	OXTValueRelease(t_data);
	return stat;
}

bool IO_needs_unicode_legacy(const OXTStringRef *p_strings, uindex_t p_count)
{
	bool t_needs_unicode;
	t_needs_unicode = false;
	for (uindex_t i = 0; i < p_count; i++)
	{
		// The two bytes of the length count the nul at the end as well.
		if (OXTStringGetLength(p_strings[i]) > (MAXUINT2 - 1) / sizeof(unichar_t))
			return false;
		if (!OXTStringCanBeNative(p_strings[i]))
			t_needs_unicode = true;
	}
	return t_needs_unicode;
}

IO_stat IO_write_stringref_new(OXTStringRef p_string, IO_handle p_stream, bool p_supports_unicode, uint1 p_size)
{
	if (!p_supports_unicode)
		return IO_write_stringref_legacy(p_string, p_stream, false, p_size);
	
	OXTAutoStringRefAsUTF8String t_utf8_string;
	if (!t_utf8_string.Lock(p_string))
		return IO_ERROR;
	
	if (IO_write_uint2or4(t_utf8_string.Size(), p_stream) != IO_NORMAL)
		return IO_ERROR;
	
	if (OXTStackSecurityWrite(*t_utf8_string, t_utf8_string.Size(), p_stream) != IO_NORMAL)
		return IO_ERROR;
		
	return IO_NORMAL;
}

//////////

IO_stat IO_read_nameref_legacy(OXTNameRef& r_name, IO_handle p_stream, bool p_as_unicode, uint1 p_size)
{
	IO_stat t_stat;
	OXTAutoStringRef t_string;
	t_stat = IO_read_stringref_legacy(&t_string, p_stream, p_as_unicode, p_size);
	if (t_stat == IO_NORMAL &&
		!OXTNameCreate(*t_string, r_name))
		t_stat = IO_ERROR;
	return t_stat;
}

IO_stat IO_read_nameref_new(OXTNameRef& r_name, IO_handle p_stream, bool p_supports_unicode, uint1 p_size)
{
	IO_stat t_stat;
	OXTAutoStringRef t_string;
	t_stat = IO_read_stringref_new(&t_string, p_stream, p_supports_unicode, p_size);
	if (t_stat == IO_NORMAL &&
		!OXTNameCreate(*t_string, r_name))
		t_stat = IO_ERROR;
	return t_stat;
}

IO_stat IO_write_nameref_new(OXTNameRef p_name, IO_handle p_stream, bool p_supports_unicode, uint1 p_size)
{
	return IO_write_stringref_new(OXTNameGetString(p_name), p_stream, p_supports_unicode, p_size);
}

//////////

IO_stat IO_read_stringref_legacy_utf8(OXTStringRef& r_string, IO_handle stream, uint1 size)
{
	// Read in the UTF-8 string and create a StringRef
	IO_stat stat = IO_NORMAL;
	char *t_bytes = nil;
	uint4 t_length = 0;
	if ((stat = IO_read_string_legacy_full(t_bytes, t_length, stream, size, true, false)) != IO_NORMAL)
		return stat;
	if (!OXTStringCreateWithBytesAndRelease((byte_t *)t_bytes, t_bytes != nil ? OXTCStringLength(t_bytes) : 0, kOXTStringEncodingUTF8, false, r_string))
	{
		OXTMemoryDeallocate (t_bytes);
		return IO_ERROR;
	}
	
	return IO_NORMAL;
}

IO_stat IO_write_stringref_legacy_utf8(OXTStringRef p_string, IO_handle stream, uint1 size)
{
	// Convert the string to UTF-8 encoding before writing it out
	IO_stat stat;
	char *t_bytes = nil;
	uindex_t t_length = 0;
	if (!OXTStringConvertToUTF8(p_string, t_bytes, t_length))
		return IO_ERROR;
	stat = IO_write_string_legacy_full(OXTString(t_bytes, t_length), stream, size, true);
	OXTMemoryDeleteArray(t_bytes);
	return stat;
}

//////////

enum
{
	IO_VALUEREF_NULL,
	IO_VALUEREF_BOOLEAN_FALSE,
	IO_VALUEREF_BOOLEAN_TRUE,
	IO_VALUEREF_NUMBER_INTEGER,
	IO_VALUEREF_NUMBER_DOUBLE,
	IO_VALUEREF_NAME_EMPTY,
	IO_VALUEREF_NAME_ANY,
	IO_VALUEREF_STRING_EMPTY,
	IO_VALUEREF_STRING_ANY,
	IO_VALUEREF_DATA_EMPTY,
	IO_VALUEREF_DATA_ANY,
	IO_VALUEREF_ARRAY_EMPTY,
	IO_VALUEREF_ARRAY_SEQUENCE,
	IO_VALUEREF_ARRAY_MAP,
    IO_VALUEREF_LIST_EMPTY,
    IO_VALUEREF_LIST_ANY,
};

IO_stat IO_write_valueref_new(OXTValueRef p_value, IO_handle p_stream)
{
	// OXT-Beyond: No room for as many arrays as there are in each other
	char t_here;
	if (OXTCallStackIsNearlyFull(&t_here))
		return IO_ERROR;

	IO_stat t_stat;
	switch(OXTValueGetTypeCode(p_value))
	{
		case kOXTValueTypeCodeNull:
			t_stat = IO_write_uint1(IO_VALUEREF_NULL, p_stream);
			break;
		case kOXTValueTypeCodeBoolean:
			t_stat = IO_write_uint1(p_value == kOXTFalse ? IO_VALUEREF_BOOLEAN_FALSE : IO_VALUEREF_BOOLEAN_TRUE, p_stream);
			break;
		case kOXTValueTypeCodeNumber:
			if (OXTNumberIsInteger((OXTNumberRef)p_value))
			{
				t_stat = IO_write_uint1(IO_VALUEREF_NUMBER_INTEGER, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_int4(OXTNumberFetchAsInteger((OXTNumberRef)p_value), p_stream);
			}
			else
			{
				t_stat = IO_write_uint1(IO_VALUEREF_NUMBER_DOUBLE, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_real8(OXTNumberFetchAsReal((OXTNumberRef)p_value), p_stream);
			}
			break;
		case kOXTValueTypeCodeName:
			if (OXTNameIsEmpty((OXTNameRef)p_value))
				t_stat = IO_write_uint1(IO_VALUEREF_NAME_EMPTY, p_stream);
			else
			{
				t_stat = IO_write_uint1(IO_VALUEREF_NAME_ANY, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_nameref_new((OXTNameRef)p_value, p_stream, true);
			}
			break;
		case kOXTValueTypeCodeString:
			if (OXTStringIsEmpty((OXTStringRef)p_value))
				t_stat = IO_write_uint1(IO_VALUEREF_STRING_EMPTY, p_stream);
			else
			{
				t_stat = IO_write_uint1(IO_VALUEREF_STRING_ANY, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_stringref_new((OXTStringRef)p_value, p_stream, true);
			}
			break;
		case kOXTValueTypeCodeData:
			if (OXTDataIsEmpty((OXTDataRef)p_value))
				t_stat = IO_write_uint1(IO_VALUEREF_DATA_EMPTY, p_stream);
			else
			{
				t_stat = IO_write_uint1(IO_VALUEREF_DATA_ANY, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_uint4(OXTDataGetLength((OXTDataRef)p_value), p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = OXTStackSecurityWrite((const char *)OXTDataGetBytePtr((OXTDataRef)p_value), OXTDataGetLength((OXTDataRef)p_value), p_stream);
			}
			break;
		case kOXTValueTypeCodeArray:
		{
			if (OXTArrayIsEmpty((OXTArrayRef)p_value))
				t_stat = IO_write_uint1(IO_VALUEREF_ARRAY_EMPTY, p_stream);
			else if (OXTArrayIsSequence((OXTArrayRef)p_value))
			{
				t_stat = IO_write_uint1(IO_VALUEREF_ARRAY_SEQUENCE, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_uint4(OXTArrayGetCount((OXTArrayRef)p_value), p_stream);
				for(uindex_t i = 1; t_stat == IO_NORMAL && i <= OXTArrayGetCount((OXTArrayRef)p_value); i++)
				{
					OXTValueRef t_element;
					if (!OXTArrayFetchValueAtIndex((OXTArrayRef)p_value, i, t_element))
						t_stat = IO_ERROR;
					if (t_stat == IO_NORMAL)
						t_stat = IO_write_valueref_new(t_element, p_stream);
				}
			}
			else
			{
				t_stat = IO_write_uint1(IO_VALUEREF_ARRAY_MAP, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_uint4(OXTArrayGetCount((OXTArrayRef)p_value), p_stream);
					
				uintptr_t t_iterator;
				OXTNameRef t_key;
				OXTValueRef t_value;
				t_iterator = 0;
				while(t_stat == IO_NORMAL &&
					  OXTArrayIterate((OXTArrayRef)p_value, t_iterator, t_key, t_value))
				{
					t_stat = IO_write_nameref_new(t_key, p_stream, true);
					if (t_stat == IO_NORMAL)
						t_stat = IO_write_valueref_new(t_value, p_stream);
				}
			}
		}	
		break;
        case kOXTValueTypeCodeProperList:
        {
            if (OXTProperListIsEmpty((OXTProperListRef)p_value))
                t_stat = IO_write_uint1(IO_VALUEREF_LIST_EMPTY, p_stream);
            else
            {
				t_stat = IO_write_uint1(IO_VALUEREF_LIST_ANY, p_stream);
				if (t_stat == IO_NORMAL)
					t_stat = IO_write_uint4(OXTProperListGetLength((OXTProperListRef)p_value), p_stream);
				for(uindex_t i = 0; t_stat == IO_NORMAL && i < OXTProperListGetLength((OXTProperListRef)p_value); i++)
				{
					if (t_stat == IO_NORMAL)
						t_stat = IO_write_valueref_new(OXTProperListFetchElementAtIndex((OXTProperListRef)p_value, i), p_stream);
				}
            }
        }
        break;
		default:
            OXTAssert(false);
			return IO_ERROR;
	}
	return t_stat;
}

IO_stat IO_read_valueref_new(OXTValueRef& r_value, IO_handle p_stream)
{
	// OXT-Beyond: Damage, or made up, when arrays are in each other so deep.
	//   (Five bytes are enough for each.)
	char t_here;
	if (OXTCallStackIsNearlyFull(&t_here))
		return IO_ERROR;

	IO_stat t_stat;
	t_stat = IO_NORMAL;
	
	uint1 t_type;
	if (t_stat == IO_NORMAL)
		t_stat = IO_read_uint1(&t_type, p_stream);
	
	if (t_stat == IO_NORMAL)
		switch(t_type)
		{
			case IO_VALUEREF_NULL:
				r_value = OXTValueRetain(kOXTNull);
				break;
			case IO_VALUEREF_BOOLEAN_FALSE:
				r_value = OXTValueRetain(kOXTFalse);
				break;
			case IO_VALUEREF_BOOLEAN_TRUE:
				r_value = OXTValueRetain(kOXTTrue);
				break;
			case IO_VALUEREF_NUMBER_INTEGER:
			{
				int4 t_integer;
				t_stat = IO_read_int4(&t_integer, p_stream);
				if (t_stat == IO_NORMAL &&
					!OXTNumberCreateWithInteger(t_integer, (OXTNumberRef&)r_value))
					t_stat = IO_ERROR;
			}
			break;
			case IO_VALUEREF_NUMBER_DOUBLE:
			{
				double t_double;
				t_stat = IO_read_real8(&t_double, p_stream);
				if (t_stat == IO_NORMAL &&
					!OXTNumberCreateWithReal(t_double, (OXTNumberRef&)r_value))
					t_stat = IO_ERROR;
			}
			break;
			case IO_VALUEREF_NAME_EMPTY:
				r_value = OXTValueRetain(kOXTEmptyName);
				break;
			case IO_VALUEREF_NAME_ANY:
				t_stat = IO_read_nameref_new((OXTNameRef&)r_value, p_stream, true);
				break;
			case IO_VALUEREF_STRING_EMPTY:
				r_value = OXTValueRetain(kOXTEmptyString);
				break;
			case IO_VALUEREF_STRING_ANY:
				t_stat = IO_read_stringref_new((OXTStringRef&)r_value, p_stream, true);
				break;
			case IO_VALUEREF_DATA_EMPTY:
				r_value = OXTValueRetain(kOXTEmptyData);
				break;
			case IO_VALUEREF_DATA_ANY:
			{
				uint4 t_length;
				t_stat = IO_read_uint4(&t_length, p_stream);
				
				// OXT-Beyond: Damage, if it is longer than what is left of
				//   the file (IO_too_long_to_read): refused before a buffer of
				//   it is made and filled with zeros.
				if (t_stat == IO_NORMAL && IO_too_long_to_read(t_length, p_stream))
					t_stat = IO_ERROR;

				uint8_t *t_bytes;
				t_bytes = nil;
				if (t_stat == IO_NORMAL &&
					!OXTMemoryNewArray(t_length, t_bytes))
					t_stat = IO_ERROR;
				
				if (t_stat == IO_NORMAL)
					t_stat = OXTStackSecurityRead((char *)t_bytes, t_length, p_stream);
				
				if (t_stat == IO_NORMAL &&
					!OXTDataCreateWithBytesAndRelease(t_bytes, t_length, (OXTDataRef&)r_value))
					t_stat = IO_ERROR;
			
				if (t_stat == IO_ERROR)
					OXTMemoryDeleteArray(t_bytes);
			}
			break;
			case IO_VALUEREF_ARRAY_EMPTY:
				r_value = OXTValueRetain(kOXTEmptyArray);
				break;
			case IO_VALUEREF_ARRAY_SEQUENCE:
			{
				OXTArrayRef t_mutable_array;
				t_mutable_array = nil;
				if (!OXTArrayCreateMutable(t_mutable_array))
					t_stat = IO_ERROR;
					
				uint4 t_length;
				if (t_stat == IO_NORMAL)
					t_stat = IO_read_uint4(&t_length, p_stream);
				for(uindex_t i = 0; t_stat == IO_NORMAL && i < t_length; i++)
				{
					OXTValueRef t_element;
					t_element = nil;
					
					t_stat = IO_read_valueref_new(t_element, p_stream);
					if (t_stat == IO_NORMAL &&
						!OXTArrayStoreValueAtIndex(t_mutable_array, i + 1, t_element))
						t_stat = IO_ERROR;
					
					if (t_element != nil)
						OXTValueRelease(t_element);
				}
				
				if (t_stat == IO_NORMAL &&
					!OXTArrayCopyAndRelease(t_mutable_array, (OXTArrayRef&)r_value))
					t_stat = IO_ERROR;
				
				if (t_stat == IO_ERROR &&
					t_mutable_array != nil)
					OXTValueRelease(t_mutable_array);
			}
			break;
			case IO_VALUEREF_ARRAY_MAP:
			{
				OXTArrayRef t_mutable_array;
				t_mutable_array = nil;
				if (!OXTArrayCreateMutable(t_mutable_array))
					t_stat = IO_ERROR;
				
				uint4 t_length;
				if (t_stat == IO_NORMAL)
					t_stat = IO_read_uint4(&t_length, p_stream);
				for(uindex_t i = 0; t_stat == IO_NORMAL && i < t_length; i++)
				{
					OXTNameRef t_key;
					t_key = nil;
					t_stat = IO_read_nameref_new(t_key, p_stream, true);
					
					// OXT-Beyond: Only when the key was read. The element's read
					//   status replaced the key's, so a damaged key went on to be
					//   stored as nil (a crash in OXTValueHash).
					OXTValueRef t_element;
					t_element = nil;
					if (t_stat == IO_NORMAL)
						t_stat = IO_read_valueref_new(t_element, p_stream);
					if (t_stat == IO_NORMAL &&
						!OXTArrayStoreValue(t_mutable_array, true, t_key, t_element))
						t_stat = IO_ERROR;
					
					if (t_key != nil)
						OXTValueRelease(t_key);
					
					if (t_element != nil)
						OXTValueRelease(t_element);
				}
				
				if (t_stat == IO_NORMAL &&
					!OXTArrayCopyAndRelease(t_mutable_array, (OXTArrayRef&)r_value))
					t_stat = IO_ERROR;
				
				if (t_stat == IO_ERROR &&
					t_mutable_array != nil)
					OXTValueRelease(t_mutable_array);
			}
            break;
			case IO_VALUEREF_LIST_EMPTY:
				r_value = OXTValueRetain(kOXTEmptyProperList);
				break;
			case IO_VALUEREF_LIST_ANY:
			{
				OXTProperListRef t_mutable_list;
				t_mutable_list = nil;
				if (!OXTProperListCreateMutable(t_mutable_list))
					t_stat = IO_ERROR;
                
				uint4 t_length;
				if (t_stat == IO_NORMAL)
					t_stat = IO_read_uint4(&t_length, p_stream);
				for(uindex_t i = 0; t_stat == IO_NORMAL && i < t_length; i++)
				{
					OXTValueRef t_element;
					t_element = nil;
					
					t_stat = IO_read_valueref_new(t_element, p_stream);
					if (t_stat == IO_NORMAL &&
						!OXTProperListPushElementOntoBack(t_mutable_list, t_element))
						t_stat = IO_ERROR;
					
					if (t_element != nil)
						OXTValueRelease(t_element);
				}
				
				if (t_stat == IO_NORMAL &&
					!OXTProperListCopyAndRelease(t_mutable_list, (OXTProperListRef&)r_value))
					t_stat = IO_ERROR;
				
				if (t_stat == IO_ERROR &&
					t_mutable_list != nil)
					OXTValueRelease(t_mutable_list);
			}
            break;
            // AL-2014-08-04: [[ Bug 13056 ]] Return IO_ERROR if we don't read a valid type
            default:
                return IO_ERROR;
		}
	
	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////
