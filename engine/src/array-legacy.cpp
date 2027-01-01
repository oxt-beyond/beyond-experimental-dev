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
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"

#include "objectstream.h"

#include "stacksecurity.h"
#include "callstack.h"

// Arrays as stacks and arrayEncode wrote them before version 7.0: how large one is, whether it
// has others in it, and the reading and writing. Their text is native.

////////////////////////////////////////////////////////////////////////////////

struct measure_array_context_t
{
	uint32_t size;
	bool nested_only;
};

// OXT-Beyond: A key as the formats before 7.0 write it: native, a character
//   with no native form as "?". It is a copy. OXTStringGetCString made the
//   key itself native when its record was measured, and a key is a name
//   that every array with it shares, so arrayEncode with a version before
//   7.0, and saving a stack in a format before 7.0 with arrays in its
//   custom properties, changed the keys of the script's own arrays, and of
//   the stack, to "?" in memory, where the key they had then found
//   nothing. The copy has the characters the key was changed to, so what
//   is written is as before.
static bool legacy_array_key(OXTNameRef p_key, OXTStringRef& r_native)
{
	return OXTStringNativeCopy(OXTNameGetString(p_key), r_native);
}

// The bytes of a native key up to its first nul, as before
static uindex_t legacy_array_key_length(OXTStringRef p_native_key)
{
	return OXTCStringLength(OXTStringGetCString(p_native_key));
}

// OXT-Beyond: The length of a text value as save_array_to_stream writes it:
//   its native copy's. Its length in UTF-16 was measured, which is that but
//   for a character outside the BMP (two units, one native "?") and one
//   that NFC composes (an "e" and its accent, one native "é"), so the
//   size of the array custom properties was too big, and a stack saved in
//   a format before 7.0 with such a character in one could not be opened.
static uindex_t legacy_value_length(OXTStringRef p_value)
{
	if (OXTStringIsNative(p_value))
		return OXTStringGetLength(p_value);

	OXTAutoStringRefAsNativeChars t_native;
	const char_t *t_chars;
	uindex_t t_length;
	if (!t_native.Lock(p_value, t_chars, t_length))
		// (with no memory for it, as before: the value is written from such
		// a copy, so then it is not written)
		return OXTStringGetLength(p_value);
	return t_length;
}

static bool measure_array_entry_with_key(uindex_t p_key_length, OXTValueRef p_value, uint32_t& r_size)
{
	// Size of record is:
	//   1 byte - identifier
	//   4 bytes - length not including identifier byte
	//   * bytes - C string of key

	uint32_t t_size;
	t_size = 1 + 4 + p_key_length + 1;
	switch(OXTValueGetTypeCode(p_value))
	{
	case kOXTValueTypeCodeNull:
		break;
	case kOXTValueTypeCodeBoolean:
		t_size += 4 + (p_value == kOXTTrue ? 4 : 5);
		break;
	case kOXTValueTypeCodeString:
		t_size += 4 + legacy_value_length((OXTStringRef)p_value);
		break;
	case kOXTValueTypeCodeName:
		t_size += 4 + legacy_value_length(OXTNameGetString((OXTNameRef)p_value));
        break;
	case kOXTValueTypeCodeNumber:
		t_size += 8;
		break;
	case kOXTValueTypeCodeArray:
		// OXT-Beyond: An empty array is written as empty text, its length
		//   and no characters (save_array_to_stream): 4 bytes, where the 5
		//   of an array with no entries was measured, and a stack saved in
		//   a format before 7.0 with one in an array custom property could
		//   not be opened.
		if (OXTArrayGetCount((OXTArrayRef)p_value) == 0)
			t_size += 4;
		else
		{
			uint32_t t_array_size;
			if (!OXTArrayMeasureForStreamLegacy((OXTArrayRef)p_value, false, t_array_size))
				return false;
			t_size += t_array_size;
		}
		break;
    case kOXTValueTypeCodeData:
        t_size += 4 + OXTDataGetLength((OXTDataRef)p_value);
        break;
	default:
		// (a list, written as no value: save_array_to_stream)
		break;
	}

	r_size = t_size;
	return true;
}

static bool measure_array_entry(OXTNameRef p_key, OXTValueRef p_value, uint32_t& r_size)
{
	OXTAutoStringRef t_key;
	if (!legacy_array_key(p_key, &t_key))
		// (with no memory for the copy, its length as it is: the key is
		// written from a copy too, so then it is not written)
		return measure_array_entry_with_key(OXTStringGetLength(OXTNameGetString(p_key)), p_value, r_size);
	return measure_array_entry_with_key(legacy_array_key_length(*t_key), p_value, r_size);
}

static bool measure_array(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	measure_array_context_t *ctxt;
	ctxt = (measure_array_context_t *)p_context;

	if (ctxt -> nested_only &&
		OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeArray)
		return true;

	uint32_t t_size;
	if (!measure_array_entry(p_key, p_value, t_size))
		return false;
	ctxt -> size += t_size;

	return true;
}

bool OXTArrayMeasureForStreamLegacy(OXTArrayRef self, bool p_nested_only, uint32_t& r_size)
{
	char t_here;
	if (OXTCallStackIsNearlyFull(&t_here))
		return false;

	measure_array_context_t ctxt;
	ctxt . size = 0;
	ctxt . nested_only = p_nested_only;
	
	if (!OXTArrayApply(self, measure_array, &ctxt))
		return false;

	// If we are measuring nested elements only, and there are none, we measure
	// as nothing (otherwise there is a header byte plus count).
	if (!ctxt . nested_only || ctxt . size != 0)
		ctxt . size += 5;

	r_size = ctxt . size;
	return true;
}

static bool is_array_nested(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray)
		return false;

	return true;
}

bool OXTArrayIsNestedLegacy(OXTArrayRef self)
{
	// The 'is_array_nested' method terminates when it encounters an array value;
	// therefore if the array is nested, it will return false.
	return !OXTArrayApply(self, is_array_nested, nil);
}

IO_stat OXTArrayLoadFromHandleLegacy(OXTArrayRef self, IO_handle p_stream)
{
	IO_stat t_stat;
	t_stat = IO_NORMAL;

	uint32_t t_nfilled;
	if (t_stat == IO_NORMAL)
		t_stat = IO_read_uint4(&t_nfilled, p_stream);

	bool t_decrypt, t_large, t_encrypted;
	if (t_stat == IO_NORMAL)
	{
		t_decrypt = (t_nfilled & SAVE_ENCRYPTED) != 0;
		t_large = (t_nfilled & SAVE_LARGE) != 0;
		t_nfilled &= ~(SAVE_ENCRYPTED | SAVE_LARGE);
		
		t_encrypted = OXTStackSecurityIsIOEncryptionEnabled();
		OXTStackSecuritySetIOEncryptionEnabled(t_decrypt);
	}

	if (t_stat == IO_NORMAL)
	{
		uint32_t t_size;
		t_size = t_large ? 4 : 2;
		
		uint32_t t_nprops;
		t_nprops = t_nfilled;
		while(t_nprops-- && t_stat == IO_NORMAL)
		{
			OXTNewAutoNameRef t_name;
			OXTAutoValueRef t_value;

			char *t_key = nil;
			uint32_t t_length = 0;
			
			// IM-2013-04-04 loadkeys() would previously translate the key string,
			// so we pass p_translate = true.
			t_stat = IO_read_string_legacy_full(t_key, t_length, p_stream, 1, true, true);
			if (t_stat == IO_NORMAL)
				if (!OXTNameCreateWithNativeChars((const char_t*)t_key, t_length, &t_name))
					t_stat = IO_ERROR;
			
			OXTMemoryDeallocate(t_key);
			
			char *t_buffer = nil;
			if (t_stat == IO_NORMAL)
				t_stat = IO_read_string_legacy_full(t_buffer, t_length, p_stream, t_size, false, false);
			
			if (t_stat == IO_NORMAL)
				if (!OXTStringCreateWithNativeChars((const char_t *)t_buffer, t_length, (OXTStringRef&)&t_value))
					t_stat = IO_ERROR;
			
			OXTMemoryDeallocate(t_buffer);

			if (t_stat == IO_NORMAL)
				if (!OXTArrayStoreValue(self, true, *t_name, *t_value))
					t_stat = IO_ERROR;
		}
		
		OXTStackSecuritySetIOEncryptionEnabled(t_encrypted);
	}

	return t_stat;
}

IO_stat OXTArrayLoadFromStreamLegacy(OXTArrayRef self, OXTObjectInputStream& p_stream)
{
	// OXT-Beyond: Damage, or made up, when arrays are in each other so deep.
	char t_here;
	if (OXTCallStackIsNearlyFull(&t_here))
		return IO_ERROR;

	IO_stat t_stat;
	t_stat = IO_NORMAL;

	uint32_t t_nfilled;
	t_nfilled = 0;
	if (t_stat == IO_NORMAL)
		t_stat = p_stream . ReadU32(t_nfilled);

	//if (t_stat == IO_NORMAL && t_nfilled == 0)
	//	return t_stat;

	while(t_stat == IO_NORMAL)
	{
		uint8_t t_type;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadU8(t_type);
		if (t_stat == IO_NORMAL && t_type == 0)
			break;

		uint32_t t_length;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadU32(t_length);

		OXTAutoStringRef t_key;
		if (t_stat == IO_NORMAL)
			t_stat = p_stream . ReadStringRefNew(&t_key, false);
        
		OXTNewAutoNameRef t_key_name;
		if (t_stat == IO_NORMAL)
		{
			if (!OXTStringIsEmpty(*t_key))
			{
				if (!OXTNameCreate(*t_key, &t_key_name))
					t_stat = IO_ERROR;
			}
			else
				t_key_name = kOXTEmptyName;
		}

		OXTValueRef t_value;
		t_value = nil;
		if (t_stat == IO_NORMAL)
		{
			switch((Value_format)(t_type - 1))
			{
			case VF_UNDEFINED:
				// OXT-Beyond: Kept, as it is released below. Without that the
				//   engine lost its empty string after some hundred of these.
				t_value = OXTValueRetain(kOXTEmptyString);
				break;
			case VF_STRING:
				{
					uint32_t t_string_length;
					t_stat = p_stream . ReadU32(t_string_length);

					// OXT-Beyond: Damage, if it is longer than what is left:
					//   refused before a buffer of it is made and filled with
					//   zeros.
					if (t_stat == IO_NORMAL && p_stream . IsTooLongToRead(t_string_length))
						t_stat = IO_EOF;

					char *t_string;
					t_string = nil;
					if (t_stat == IO_NORMAL)
						if (!OXTMemoryNewArray(t_string_length, t_string))
							t_stat = IO_ERROR;

					if (t_stat == IO_NORMAL)
						t_stat = p_stream . Read(t_string, t_string_length);

					if (t_stat == IO_NORMAL)
					{
                        // AL-2014-04-14: [[ Bug 11989 ]] Prevent memory leak in array loading.
						OXTStringRef t_string_val;
                        t_string_val = nil;
						if (OXTStringCreateWithNativeChars((const char_t *)t_string, t_string_length, t_string_val))
							t_value = t_string_val;
						else
                        {
							t_stat = IO_ERROR;
                            OXTValueRelease(t_string_val);
                        }
					}

					OXTMemoryDeleteArray(t_string);
				}
				break;
			case VF_BOTH:
			case VF_NUMBER:
				{
					double t_real;
					t_stat = p_stream . ReadFloat64(t_real);
					if (t_stat == IO_NORMAL)
					{
                        // AL-2014-04-14: [[ Bug 11989 ]] Prevent memory leak in array loading.
						OXTNumberRef t_number;
                        t_number = nil;
						if (OXTNumberCreateWithReal(t_real, t_number))
							t_value = t_number;
						else
                        {
							t_stat = IO_ERROR;
                            OXTValueRelease(t_number);
                        }
					}
				}
				break;
			case VF_ARRAY:
				{
					OXTArrayRef t_array;
					t_array = nil;
					if (!OXTArrayCreateMutable(t_array))
						t_stat = IO_ERROR;
					if (t_stat == IO_NORMAL)
						t_stat = OXTArrayLoadFromStreamLegacy(t_array, p_stream);
					if (t_stat == IO_NORMAL)
						t_value = t_array;
					else
						OXTValueRelease(t_array);
				}
				break;
            // AL-2014-05-23: [[ Bug 12493 ]] Prevent crash cause by bad type data while decoding array
            default:
                t_stat = IO_ERROR;
			}
		}

		if (t_stat == IO_NORMAL)
			if (!OXTArrayStoreValue(self, true, *t_key_name, t_value))
				t_stat = IO_ERROR;

		OXTValueRelease(t_value);
	}

	return t_stat;
}

struct array_info_context_t
{
	bool is_large;
	uindex_t non_array_count;
};

static bool get_array_info(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	array_info_context_t *ctxt;
	ctxt = (array_info_context_t *)p_context;

	if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString &&
		OXTStringGetLength((OXTStringRef)p_value) > MAXUINT2)
		ctxt -> is_large = true;
    
    // MW-2014-10-21: [[ Bug 13732 ]] Make sure we check the length of dataref's too to
    //   ensure we mark the array as large if necessary.
    if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData &&
        OXTDataGetLength((OXTDataRef)p_value) > MAXUINT2)
        ctxt -> is_large = true;

	if (OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeArray)
		ctxt -> non_array_count += 1;

	return true;
}

struct save_array_to_handle_context_t
{
	bool is_large;
	IO_handle stream;
};

static bool save_array_to_handle(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	save_array_to_handle_context_t *ctxt;
	ctxt = (save_array_to_handle_context_t *)p_context;

	IO_handle t_stream;
	t_stream = ctxt -> stream;

	if (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray)
		return true;

	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (t_stat == IO_NORMAL)
	{
		OXTAutoMallocPointer<char> t_key_string;
        
        // SN-2015-04-23: [[ Bug 15258 ]] We don't want to nativise the string,
        //  but rather to get a C-String copy of it.
        if (!OXTStringConvertToCString(OXTNameGetString(p_key), &t_key_string))
            return false;
        
		// IM-2013-04-04: [[ BZ 10811 ]] pre 6.0 versions of loadkeys() expect
		// a null-terminated string of non-zero length (including null),
		// but IO_write_string() writes a single zero byte for an empty string
		// so we need a special case here.
		if (*t_key_string == nil || (*t_key_string)[0] == '\0')
		{
			// write length + null
			t_stat = IO_write_uint1(1, t_stream);
			// write null
			if (t_stat == IO_NORMAL)
				t_stat = IO_write_uint1(0, t_stream);
		}
		else
			t_stat = IO_write_cstring_legacy(*t_key_string, t_stream, 1);
	}

	OXTAutoStringRef t_string;
	if (t_stat == IO_NORMAL)
		if (!OXTValueConvertToStringForSave(p_value, &t_string))
			t_stat = IO_ERROR;

	if (t_stat == IO_NORMAL)
	{
		uint32_t t_size;
		if (ctxt -> is_large)
			t_size = 4;
		else
			t_size = 2;
		
        // SN-2015-04-23: [[ Bug 15258 ]] We don't want to nativise the string,
        //  but rather to get a C-String copy of it.
        OXTAutoMallocPointer<char_t> t_c_string;
        uindex_t t_length;
        
        // SN-2015-06-03: [[ Bug 15455 ]] The length can be different from a
        //  C-string length, as image for instance can be stored as custom props
        if (!OXTStringConvertToNative(*t_string, &t_c_string, t_length))
            return false;
        
		t_stat = IO_write_string_legacy_full(OXTString((const char*)*t_c_string, (uint4)t_length), t_stream, t_size, false);
	}
	
	return t_stat == IO_NORMAL;
}

IO_stat OXTArraySaveToHandleLegacy(OXTArrayRef self, IO_handle p_stream)
{
	array_info_context_t t_info;
	t_info . is_large = false;
	t_info . non_array_count = 0;
	(void)OXTArrayApply(self, get_array_info, &t_info);

	uint32_t t_writable_nfilled;
	t_writable_nfilled = t_info . non_array_count;
	if (OXTStackSecurityIsIOEncrypted())
		t_writable_nfilled |= SAVE_ENCRYPTED;
	if (t_info . is_large)
		t_writable_nfilled |= SAVE_LARGE;
	
	save_array_to_handle_context_t t_save;
	t_save . is_large = t_info . is_large;
	t_save . stream = p_stream;

	IO_stat t_stat;
	t_stat = IO_NORMAL;
	if (t_stat == IO_NORMAL)
		t_stat = IO_write_uint4(t_writable_nfilled, p_stream);

	if (!OXTArrayApply(self, save_array_to_handle, &t_save))
		t_stat = IO_ERROR;

	return t_stat;
}

struct save_array_to_stream_context_t
{
	bool nested_only;
	OXTObjectOutputStream *stream;
};

static bool save_array_to_stream(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	save_array_to_stream_context_t *ctxt;
	ctxt = (save_array_to_stream_context_t *)p_context;

	if (ctxt -> nested_only && OXTValueGetTypeCode(p_value) != kOXTValueTypeCodeArray)
		return true;

	OXTStringRef t_str_value;
    OXTAutoStringRef t_string_buffer;
	unsigned int t_type;
	switch(OXTValueGetTypeCode(p_value))
	{
	case kOXTValueTypeCodeNull:
		t_type = VF_UNDEFINED;
		t_str_value = kOXTEmptyString;
		break;
	case kOXTValueTypeCodeBoolean:
		t_type = VF_STRING;
		t_str_value = p_value == kOXTTrue ? kOXTTrueString : kOXTFalseString;
		break;
	case kOXTValueTypeCodeName:
		t_type = VF_STRING;
		t_str_value = OXTNameGetString((OXTNameRef)p_value);
		break;
	case kOXTValueTypeCodeString:
		t_type = VF_STRING;
		t_str_value = (OXTStringRef)p_value;
		break;
    case kOXTValueTypeCodeData:
        t_type = VF_STRING;
        if (!OXTStringDecode((OXTDataRef)p_value, kOXTStringEncodingNative, false, &t_string_buffer))
            return false;
        t_str_value = *t_string_buffer;
        break;
	case kOXTValueTypeCodeNumber:
		t_type = VF_NUMBER;
		t_str_value = nil;
		break;
	case kOXTValueTypeCodeArray:
        if (OXTArrayGetCount((OXTArrayRef)p_value) != 0)
        {
            t_type = VF_ARRAY;
            t_str_value = nil;
        }
        else
        {
            t_type = VF_STRING;
            t_str_value = kOXTEmptyString;
        }
		break;
    default:
		// OXT-Beyond: A list, or another kind of value that only newer stack
		//   files and extensions have. These formats have nothing for it, and
		//   it is written as no value, as it is measured. A damaged file can
		//   have one in a custom property, and saving its stack in a format
		//   before 7.0 ended the engine.
		t_type = VF_UNDEFINED;
		t_str_value = kOXTEmptyString;
		break;
	}

	// OXT-Beyond: The key written, and measured, is a native copy
	//   (legacy_array_key).
	OXTAutoStringRef t_key;
	if (!legacy_array_key(p_key, &t_key))
		return false;

	uint32_t t_size;
	if (!measure_array_entry_with_key(legacy_array_key_length(*t_key), p_value, t_size))
		return false;

	IO_stat t_stat;
	t_stat = ctxt -> stream -> WriteU8(t_type + 1);
	if (t_stat == IO_NORMAL)
		t_stat = ctxt -> stream -> WriteU32(t_size - 1);
	if (t_stat == IO_NORMAL)
		t_stat = ctxt -> stream -> WriteStringRefNew(*t_key, false);
	if (t_stat == IO_NORMAL)
		switch((Value_format)t_type)
		{
		case VF_UNDEFINED:
			break;
        case VF_STRING:
        {
			// SN-2014-08-05: [[ Bug 13050 ]] VF_STRING is used for binary as well, so that
			//  we can't use strlen() to get the size of the string.
			OXTAutoStringRefAsNativeChars t_native_string;
			const char_t *t_native_chars;
			uindex_t t_native_length;
			if (!t_native_string.Lock(t_str_value, t_native_chars, t_native_length))
				t_stat = IO_ERROR;

			if (t_stat == IO_NORMAL)
				t_stat = ctxt -> stream -> WriteU32(t_native_length);
			if (t_stat == IO_NORMAL)
				t_stat = ctxt -> stream -> Write(t_native_chars, t_native_length);
        }
			break;
		case VF_NUMBER:
			t_stat = ctxt -> stream -> WriteFloat64(OXTNumberFetchAsReal((OXTNumberRef)p_value));
			break;
		case VF_ARRAY:
			t_stat = OXTArraySaveToStreamLegacy((OXTArrayRef)p_value, false, *(ctxt -> stream));
			break;
		default:
			OXTAssert(false);
			break;
		}

	return t_stat == IO_NORMAL;
}

IO_stat OXTArraySaveToStreamLegacy(OXTArrayRef self, bool p_nested_only, OXTObjectOutputStream& p_stream)
{
	// OXT-Beyond: No room for as many arrays as there are in each other
	char t_here;
	if (OXTCallStackIsNearlyFull(&t_here))
		return IO_ERROR;

	IO_stat t_stat;
	t_stat = IO_NORMAL;

	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU32(OXTArrayGetCount(self));

	if (t_stat == IO_NORMAL)
	{
		save_array_to_stream_context_t t_save;
		t_save . nested_only = p_nested_only;
		t_save . stream = &p_stream;
		if (!OXTArrayApply(self, save_array_to_stream, &t_save))
			t_stat = IO_ERROR;
	}

	if (t_stat == IO_NORMAL)
		t_stat = p_stream . WriteU8(0);

	return t_stat;
}

////////////////////////////////////////////////////////////////////////////////
