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

#include "numbertext.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTCStringClone(const char *p_string, char *& r_new_string)
{
	if (p_string == nil)
	{
		r_new_string = nil;
		return true;
	}

	if (!OXTMemoryAllocate(strlen(p_string) + 1, r_new_string))
		return false;
	strcpy(r_new_string, p_string);
	return true;
}

bool OXTCStringAppend(char*& x_string, const char *p_extra_string)
{
	uint32_t t_old_length, t_new_length;
	t_old_length = OXTCStringLength(x_string);
	t_new_length = OXTCStringLength(p_extra_string);
	
	if (!OXTMemoryReallocate(x_string, t_old_length + t_new_length + 1, x_string))
		return false;
	
	OXTMemoryCopy(x_string + t_old_length, p_extra_string, t_new_length + 1);

	return true;
}

bool OXTCStringCloneSubstring(const char *p_string, uint32_t p_length, char*& r_new_string)
{
	if (!OXTMemoryAllocate(p_length + 1, r_new_string))
		return false;
	OXTMemoryCopy(r_new_string, p_string, p_length);
	r_new_string[p_length] = '\0';
	return true;
}

bool OXTCStringFormat(char*& r_string, const char *p_format, ...)
{
	va_list t_args;
	int t_count;
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
	va_start(t_args, p_format);
	t_count = _vscprintf(p_format, t_args);
	va_end(t_args);
#elif defined(_MACOSX) || defined(_LINUX) || defined(TARGET_SUBPLATFORM_ANDROID) || defined(_MAC_SERVER) || defined(_LINUX_SERVER) || defined(__EMSCRIPTEN__)
	va_start(t_args, p_format);
	t_count = vsnprintf(nil, 0, p_format, t_args);
	va_end(t_args);
#else
#error "Implement OXTCStringFormat"
#endif

	char *t_new_string;
	if (!OXTMemoryAllocate(t_count + 1, t_new_string))
		return false;

	va_start(t_args, p_format);
	vsnprintf(t_new_string, t_count + 1, p_format, t_args);
	va_end(t_args);

	r_string = t_new_string;

	return true;
}

bool OXTCStringAppendFormat(char*& x_string, const char *p_format, ...)
{
	va_list t_args;
	int t_count;
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
	va_start(t_args, p_format);
	t_count = _vscprintf(p_format, t_args);
	va_end(t_args);
#elif defined(_MACOSX) || defined(_LINUX) || defined(TARGET_SUBPLATFORM_ANDROID) || defined(_MAC_SERVER) || defined(_LINUX_SERVER) || defined(__EMSCRIPTEN__)
	va_start(t_args, p_format);
	t_count = vsnprintf(nil, 0, p_format, t_args);
	va_end(t_args);
#else
#error "Implement OXTCStringAppendFormat"
#endif

	uint32_t t_old_length;
	t_old_length = OXTCStringLength(x_string);
	
	if (!OXTMemoryReallocate(x_string, t_old_length + t_count + 1, x_string))
		return false;
	
	va_start(t_args, p_format);
	vsnprintf(x_string + t_old_length, t_count + 1, p_format, t_args);
	va_end(t_args);
	
	return true;
}

void OXTCStringFree(char *p_string)
{
	OXTMemoryDeallocate(p_string);
}

uint32_t OXTCStringLength(const char *p_string)
{
	if (p_string == nil)
		return 0;
	return (uint32_t)strlen(p_string);
}

bool OXTCStringEqual(const char *p_left, const char *p_right)
{
	return strcmp(p_left, p_right) == 0;
}

bool OXTCStringEqualCaseless(const char *p_left, const char *p_right)
{
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
	return _stricmp(p_left, p_right) == 0;
#else
	return strcasecmp(p_left, p_right) == 0;
#endif
}

bool OXTCStringEqualSubstring(const char *p_left, const char *p_right, index_t p_length)
{
	return strncmp(p_left, p_right, p_length) == 0;
}

bool OXTCStringEqualSubstringCaseless(const char *p_left, const char *p_right, index_t p_length)
{
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
	return _strnicmp(p_left, p_right, p_length) == 0;
#else
	return strncasecmp(p_left, p_right, p_length) == 0;
#endif
}

bool OXTCStringBeginsWith(const char *p_string, const char *p_prefix)
{
	return strlen(p_string) >= strlen(p_prefix) && strncmp(p_string, p_prefix, strlen(p_prefix)) == 0;
}

bool OXTCStringEndsWith(const char *p_string, const char *p_suffix)
{
	return strlen(p_string) >= strlen(p_suffix) && strcmp(p_string + strlen(p_string) - strlen(p_suffix), p_suffix) == 0;
}

bool OXTCStringSplit(const char *p_string, char p_split_char, char**& r_elements, uint32_t& r_element_count)
{
	bool t_success;
	t_success = true;

	char **t_elements;
	t_elements = nil;
	
	uint32_t t_element_count;
	t_element_count = 0;
	
	if (p_string != nil)
	{
		const char *t_ptr;
		t_ptr = p_string;
		
		const char *t_next;
		t_next = p_string;
		
		while(t_success && (t_next != nil))
		{
			t_next = strchr(t_ptr, p_split_char);
			
			// Add a new element to the array, and clone the substring
			t_success = OXTMemoryResizeArray(t_element_count + 1, t_elements, t_element_count);
			if (t_success)
				t_success = OXTCStringCloneSubstring(t_ptr, (t_next == nil) ? OXTCStringLength(t_ptr) : t_next - t_ptr, t_elements[t_element_count - 1]);
			t_ptr = t_next + 1;
		}
	}
	
	if (t_success)
	{
		r_elements = t_elements;
		r_element_count = t_element_count;
	}
	else
	{
		OXTAssert(t_elements != nil || t_element_count == 0);
		for(uint32_t i = 0; i < t_element_count; i++)
			OXTCStringFree(t_elements[i]);
		OXTMemoryDeleteArray(t_elements);
	}
	
	return t_success;
}

void OXTCStringArrayFree(char **p_strings, uint32_t p_count)
{
	if (p_strings == nil)
		return;

	for(uint32_t i = 0; i < p_count; i++)
		OXTCStringFree(p_strings[i]);
	OXTMemoryDeleteArray(p_strings);
}


bool OXTCStringToUnicode(const char *p_string, unichar_t*& r_unicode_string)
{
	uint32_t t_cstring_length;
	t_cstring_length = OXTCStringLength(p_string);
	
	uint32_t t_length;
	t_length = UTF8ToUnicode(p_string, t_cstring_length, nil, 0) / 2;
	
	if (!OXTMemoryNewArray(t_length + 1, r_unicode_string))
		return false;
	
	t_length = UTF8ToUnicode(p_string, t_cstring_length, (uint16_t *)r_unicode_string, t_length * 2) / 2;
	r_unicode_string[t_length] = '\0';
	
	return true;
}

bool OXTCStringFromUnicodeSubstring(const unichar_t *p_chars, uint32_t p_char_count, char*& r_string)
{
	uint32_t t_length;
	t_length = UnicodeToUTF8((const uint16_t *)p_chars, p_char_count * 2, nil, 0);
	
	if (!OXTMemoryNewArray(t_length + 1, r_string))
		return false;

	t_length = UnicodeToUTF8((const uint16_t *)p_chars, p_char_count * 2, r_string, t_length);
	r_string[t_length] = '\0';
	
	return true;
}

bool OXTCStringFromUnicode(const unichar_t *p_unicode_string, char*& r_string)
{
	if (NULL == p_unicode_string)
		return false;

	uint32_t t_wstring_length;
	t_wstring_length = 0;
	while(p_unicode_string[t_wstring_length] != 0)
		t_wstring_length++;
	
	return OXTCStringFromUnicodeSubstring(p_unicode_string, t_wstring_length, r_string);
}

////////////////////////////////////////////////////////////////////////////////

// Convert the given UTF-8 string to Unicode. Both counts are in bytes.
// Returns the number of bytes used.
int32_t UTF8ToUnicode(const char *p_src, int32_t p_src_count, uint16_t *p_dst, int32_t p_dst_count)
{
	int32_t t_made;
	t_made = 0;
	
	for(;;)
	{
		if (p_src_count == 0)
			break;
		
		uint32_t t_consumed;
		t_consumed = 0;
		
		uint32_t t_codepoint;
		if ((p_src[0] & 0x80) == 0)
		{
			t_codepoint = p_src[0];
			t_consumed = 1;
		}
		else if ((p_src[0] & 0x40) == 0)
		{
			// This is an error
		}
		else if ((p_src[0] & 0x20) == 0)
		{
			if (p_src_count >= 2)
			{
				t_codepoint = (p_src[0] & 0x1f) << 6;
				if ((p_src[1] & 0xc0) == 0x80)
				{
					t_codepoint |= (p_src[1] & 0x3f);
					t_consumed = 2;
				}
			}
		}
		else if ((p_src[0] & 0x10) == 0)
		{
			if (p_src_count >= 3)
			{
				t_codepoint = (p_src[0] & 0x0f) << 12;
				if ((p_src[1] & 0xc0) == 0x80)
				{
					t_codepoint |= (p_src[1] & 0x3f) << 6;
					if ((p_src[2] & 0xc0) == 0x80)
					{
						t_codepoint |= (p_src[2] & 0x3f);
						t_consumed = 3;
					}
				}
			}
		}
		else if ((p_src[0] & 0x08) == 0)
		{
			if (p_src_count >= 4)
			{
				t_codepoint = (p_src[0] & 0x07) << 18;
				if ((p_src[1] & 0xc0) == 0x80)
				{
					t_codepoint |= (p_src[1] & 0x3f) << 12;
					if ((p_src[2] & 0xc0) == 0x80)
					{
						t_codepoint |= (p_src[2] & 0x3f) << 6;
						if ((p_src[3] & 0xc0) == 0x80)
						{
							t_codepoint |= p_src[3] & 0x3f;
							t_consumed = 4;
						}
					}
				}
			}	
		}
		
		if (t_consumed != 0)
		{
			if (t_codepoint < 65536)
			{
				if (p_dst_count != 0)
				{
					if ((t_made + 1) * 2 > p_dst_count)
						break;
					
					p_dst[t_made] = t_codepoint;
					
				}
				t_made += 1;
			}
			else
			{
				if (p_dst_count != 0)
				{
					if ((t_made + 2) * 2 > p_dst_count)
						break;
					
					t_codepoint -= 0x10000;
					
					p_dst[t_made + 0] = 0xD800 + (t_codepoint >> 10);
					p_dst[t_made + 1] = 0xDC00 + (t_codepoint & 0x03ff);
				}
				
				t_made += 2;
			}
		}
		else
			t_consumed = 1;
		
		p_src += t_consumed;
		p_src_count -= t_consumed;
	}
	
	return t_made * 2;
}

// Converts the given UTF-16 string to UTF-8. Both counts are in bytes.
// Returns the number of bytes generated.
int32_t UnicodeToUTF8(const uint16_t *p_src, int32_t p_src_count, char *p_dst, int32_t p_dst_count)
{
	int32_t t_made;
	t_made = 0;
	
	for(;;)
	{
		if (p_src_count < 2)
			break;
		
		uint32_t t_codepoint;
		t_codepoint = p_src[0];
		if (t_codepoint < 0xD800 ||
			t_codepoint >= 0xDC00 ||
			p_src_count < 4 ||
			p_src[1] < 0xDC00 ||
			p_src[1] >= 0xE000)
		{
			p_src_count -= 2;
			p_src += 1;
		}
		else
		{
			t_codepoint = 0x10000 + ((t_codepoint - 0xD800) << 10) + (p_src[1] - 0xDC00);
			p_src_count -= 4;
			p_src += 2;
		}
		
		if (t_codepoint < 128)
		{
			if (p_dst_count != 0)
			{
				if (t_made + 1 > p_dst_count)
					break;
				
				p_dst[t_made] = t_codepoint;
			}
			
			t_made += 1;
		}
		else if (t_codepoint < 0x0800)
		{
			if (p_dst_count != 0)
			{
				if (t_made + 2 > p_dst_count)
					break;
				
				p_dst[t_made + 0] = 0xc0 | (t_codepoint >> 6);
				p_dst[t_made + 1] = 0x80 | (t_codepoint & 0x3f);
			}
			
			t_made += 2;
		}
		else if (t_codepoint < 0x10000)
		{
			if (p_dst_count != 0)
			{
				if (t_made + 3 > p_dst_count)
					break;
				
				p_dst[t_made + 0] = 0xe0 | (t_codepoint >> 12);
				p_dst[t_made + 1] = 0x80 | ((t_codepoint >> 6) & 0x3f);
				p_dst[t_made + 2] = 0x80 | (t_codepoint & 0x3f);
			}
			
			t_made += 3;
		}
		else
		{
			if (p_dst_count != 0)
			{
				if (t_made + 4 > p_dst_count)
					break;
				
				p_dst[t_made + 0] = 0xf0 | (t_codepoint >> 18);
				p_dst[t_made + 1] = 0x80 | ((t_codepoint >> 12) & 0x3f);
				p_dst[t_made + 2] = 0x80 | ((t_codepoint >> 6) & 0x3f);
				p_dst[t_made + 3] = 0x80 | (t_codepoint & 0x3f);
			}
			
			t_made += 4;
		}
	}
	
	return t_made;
}

////////////////////////////////////////////////////////////////////////////////

struct OXTList
{
	OXTList *next;
};

void OXTListPushBack(void*& x_list, void *p_element)
{
	if (x_list == nil)
	{
		x_list = p_element;
		return;
	}

	OXTList *t_list, *t_element, *t_previous;
	t_list = static_cast<OXTList *>(x_list);
	t_element = static_cast<OXTList *>(p_element);
	for(t_previous = t_list; t_previous -> next != nil; t_previous = t_previous -> next)
		;
	t_previous -> next = t_element;
}

void *OXTListPopFront(void*& x_list)
{
	void *t_element;
	t_element = x_list;
	x_list = static_cast<void **>(x_list)[0];
	return t_element;
}

void OXTListPushFront(void*& x_list, void *p_element)
{
	if (x_list == nil)
	{
		x_list = p_element;
		return;
	}

	OXTList *t_list, *t_element;
	t_list = static_cast<OXTList *>(x_list);
	t_element = static_cast<OXTList *>(p_element);
	t_element -> next = t_list;

	x_list = t_element;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTValueConvertToStringForSave(OXTValueRef self, OXTStringRef& r_string)
{
	bool t_success;
	t_success = true;

	switch(OXTValueGetTypeCode(self))
	{
	case kOXTValueTypeCodeNull:
		r_string = OXTValueRetain(kOXTEmptyString);
		break;
	case kOXTValueTypeCodeBoolean:
		r_string = OXTValueRetain(self == kOXTTrue ? kOXTTrueString : kOXTFalseString);
		break;
	case kOXTValueTypeCodeName:
		r_string = OXTValueRetain(OXTNameGetString((OXTNameRef)self));
		break;
	case kOXTValueTypeCodeNumber:
		t_success = OXTU_r8tos(OXTNumberFetchAsReal(static_cast<OXTNumberRef>(self)),
		                      8, 6, 0, r_string);
		break;
	case kOXTValueTypeCodeString:
		t_success = OXTStringCopy((OXTStringRef)self, r_string);
		break;
    case kOXTValueTypeCodeData:
        t_success = OXTStringDecode((OXTDataRef)self, kOXTStringEncodingNative, false, r_string);
        break;
	case kOXTValueTypeCodeArray:
		r_string = OXTValueRetain(kOXTEmptyString);
		break;
	default:
		// OXT-Beyond: The formats this is for have nothing for the other kinds
		//   of value (a list). It said that there was a string, and gave none.
		r_string = OXTValueRetain(kOXTEmptyString);
		break;
	}

	return t_success;
}

bool OXTValueIsEmpty(OXTValueRef p_value)
{
    // AL-2014-10-31: [[ Bug 13890 ]] An empty array is not necessarily equal to kOXTEmptyArray,
    //  so we need to use OXTArrayIsEmpty instead.
    return p_value == kOXTNull ||
            p_value == kOXTEmptyName ||
            (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray && OXTArrayIsEmpty((OXTArrayRef)p_value)) ||
            (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString && OXTStringIsEmpty((OXTStringRef)p_value)) ||
            (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeName && OXTNameIsEmpty((OXTNameRef)p_value)) ||
            (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData && OXTDataIsEmpty((OXTDataRef)p_value)) ||
            (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeList && OXTListIsEmpty((OXTListRef)p_value));
}

bool OXTValueIsArray(OXTValueRef p_value)
{
	return OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTStringCreateWithOldString(const OXTString& p_old_string, OXTStringRef& r_string)
{
	return OXTStringCreateWithNativeChars((const char_t *)p_old_string . getstring(), p_old_string . getlength(), r_string);
}

bool OXTStringToInteger(OXTStringRef p_string, integer_t& r_integer)
{
	// OXT-Beyond: The number is read from a native copy of the string.
	//   OXTStringGetCString made the string itself native, a character with
	//   no native form becoming "?", and the string is the caller's: a
	//   script's resource or control name, whose every holder then saw the
	//   "?". A string with such a character is no integer either way.
	OXTAutoStringRef t_native;
	if (!OXTStringNativeCopy(p_string, &t_native))
		return false;

	const char *t_chars;
	t_chars = OXTStringGetCString(*t_native);
	if (t_chars == nil)
		return false;

	char *t_end;
	t_end = nil;
	
	integer_t t_value;
	t_value = strtol(t_chars, &t_end, 10);
	
	if (t_end != t_chars + strlen(t_chars))
		return false;
	
	r_integer = t_value;
	return true;
}

bool OXTStringToDouble(OXTStringRef p_string, double& r_real)
{
	char *t_end;
	t_end = nil;
	
    OXTAutoStringRefAsCString t_string;
    if (!OXTOrTellScript(t_string . Lock(p_string)))
        return false;
    
	double t_value;
	t_value = strtod(*t_string, &t_end);
	
	if (t_end != *t_string + strlen(*t_string))
		return false;
	
	r_real = t_value;
	return true;
}

bool OXTCStringTokenize(const char *p_string, char**& r_elements, uint32_t& r_element_count)
{
	bool t_success;
	t_success = true;

	char **t_elements;
	t_elements = nil;
	
	uint32_t t_element_count;
	t_element_count = 0;
	
	if (p_string != nil)
	{
		const char *t_ptr;
		t_ptr = p_string;
		
		const char *t_token;
		t_token = nil;
		
		while(t_success)
		{
			// Skip spaces
			while(*t_ptr == ' ')
				t_ptr += 1;
			
			t_token = t_ptr;
			
			// If we find a quote, start a quoted token, else loop until whitespace
			if (*t_ptr == '"')
			{
				t_ptr += 1;
				while(*t_ptr != '\0' && *t_ptr != '"')
					t_ptr += 1;
				
				if (*t_ptr == '"')
					t_ptr += 1;
			}
			else
			{
				while(*t_ptr != '\0' && *t_ptr != ' ')
					t_ptr += 1;
			}
			
			// If ptr and token are the same, we have exhausted the string
			if (t_ptr == t_token)
				break;
			
			// Add a new element to the array, and clone the substring
			t_success = OXTMemoryResizeArray(t_element_count + 1, t_elements, t_element_count);
			if (t_success)
				t_success = OXTCStringCloneSubstring(t_token, t_ptr - t_token, t_elements[t_element_count - 1]);
		}
	}
	
	if (t_success)
	{
		r_elements = t_elements;
		r_element_count = t_element_count;
	}
	else
	{
		OXTAssert(t_elements != nil || t_element_count == 0);
		for(uint32_t i = 0; i < t_element_count; i++)
			OXTCStringFree(t_elements[i]);
		OXTMemoryDeleteArray(t_elements);
	}
	
	return t_success;
}

bool OXTCStringFirstIndexOf(const char *p_string, char p_search, uint32_t &r_index)
{
	if (p_string == nil)
		return false;
	
	const char *t_position;
	t_position = strchr(p_string, p_search);
	if (t_position != nil)
	{
		r_index  = t_position - p_string;
		return true;
	}
	else
		return false;
}

bool OXTCStringFirstIndexOf(const char *p_string, const char *p_search, uint32_t &r_index)
{
	if (p_string == nil)
		return false;
	
	const char *t_position;
	t_position = strstr(p_string, p_search);
	if (t_position != nil)
	{
		r_index  = t_position - p_string;
		return true;
	}
	else
		return false;
}

bool OXTCStringLastIndexOf(const char *p_string, char p_search, uint32_t &r_index)
{
	if (p_string == nil)
		return false;
	
	const char *t_position;
	t_position = strrchr(p_string, p_search);
	if (t_position != nil)
	{
		r_index  = t_position - p_string;
		return true;
	}
	else
		return false;
}

bool OXTCStringLastIndexOf(const char *p_string, const char *p_search, uint32_t &r_index)
{
	if (p_string == nil)
		return false;
	
	const char *t_position;
	t_position = strstr(p_string, p_search);
	if (t_position != nil)
	{
		const char *t_next;
		while ((t_next = strstr(t_position + 1, p_search)) != nil)
			t_position = t_next;
	}
	if (t_position != nil)
	{
		r_index  = t_position - p_string;
		return true;
	}
	else
		return false;
}

bool OXTCStringContains(const char *p_haystack, const char *p_needle)
{
	return strstr(p_haystack, p_needle) != nil;
}

bool OXTCStringIsEmpty(const char *p_string)
{
	return p_string == nil || *p_string == '\0';
}

////////////////////////////////////////////////////////////////////////////////

struct get_array_extent_context_t
{
	index_t minimum;
	index_t maximum;
};

// The characters of a key, one at a time, whether they are native or not
template<typename CharAt>
static bool get_chars_as_index(const CharAt& p_char_at, uindex_t p_length, index_t& r_index)
{
    // A key is an index only when it is an integer written the way
    // OXTArrayFetchValueAtIndex looks it up: digits, after a '-' for a
    // negative number, with no leading zero. Other keys are keys of their
    // own, even when they have the same numeric value: "01" (AL-2015-01-05:
    // [[ Bug 14303 ]]), "1.5", "2.00", "+1" or " 1". (The number the engine
    // may have stored for the key isn't used, as it can come from such text:
    // a "1.5" written as a number in a script, or "2.00" used in arithmetic.)
    uindex_t t_start;
    t_start = 0;
    if (p_length > 1 && p_char_at(0) == '-')
        t_start = 1;

    if (p_length == t_start || p_length - t_start > 18)
        return false;

    if (p_length > 1 && p_char_at(t_start) == '0')
        return false;
    
    int64_t t_value;
    t_value = 0;
    for (uindex_t i = t_start; i < p_length; i++)
    {
        codepoint_t t_char;
        t_char = p_char_at(i);
        if (t_char < '0' || t_char > '9')
            return false;
        t_value = t_value * 10 + (t_char - '0');
    }
    
    if (t_start == 1)
        t_value = -t_value;
    
    if (t_value < INDEX_MIN || t_value > INDEX_MAX)
        return false;
    
    r_index = (index_t)t_value;
    return true;
}

static bool get_name_as_index(OXTNameRef p_name, index_t& r_index)
{
    OXTStringRef t_key;
    t_key = OXTNameGetString(p_name);
    
    uindex_t t_length;
    t_length = OXTStringGetLength(t_key);
    
    // OXT-Beyond: a key in native characters, as nearly every one is, is
    //  read from its characters. Asking the string for each codepoint took
    //  most of the time of "repeat for each key" in a numerical array, which
    //  reads every key twice. The answer is the same: a native character is
    //  a digit or a '-' only where its codepoint is.
    const char_t *t_native;
    t_native = OXTStringGetNativeCharPtr(t_key);
    if (t_native != nil)
        return get_chars_as_index([t_native](uindex_t i) -> codepoint_t { return t_native[i]; },
                                  t_length, r_index);
    
    return get_chars_as_index([t_key](uindex_t i) -> codepoint_t { return OXTStringGetCodepointAtIndex(t_key, i); },
                              t_length, r_index);
}

static bool get_array_extent(void *context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	get_array_extent_context_t *ctxt;
	ctxt = (get_array_extent_context_t *)context;

	index_t t_index;
	if (!get_name_as_index(p_key, t_index))
		return false;

	ctxt -> minimum = OXTMin(ctxt -> minimum, t_index);
	ctxt -> maximum = OXTMax(ctxt -> maximum, t_index);

	return true;
}

bool OXTArrayIsSequence(OXTArrayRef self)
{
    int32_t t_start_index;
    
    // IsSequence returns true if the sequence starts with 1 only
    return OXTArrayIsNumericSequence(self, t_start_index) && t_start_index == 1;
}

bool OXTArrayIsNumericSequence(OXTArrayRef self, int32_t &r_start_index)
{
    get_array_extent_context_t ctxt;
    ctxt . minimum = INDEX_MAX;
    ctxt . maximum = INDEX_MIN;
    
    if (OXTArrayApply(self, get_array_extent, &ctxt) &&
            // (Without a sign: from the smallest index to the largest is further than an index_t goes)
            (uindex_t)ctxt . maximum - (uindex_t)ctxt . minimum + 1 == OXTArrayGetCount(self))
    {
        r_start_index = ctxt . minimum;
        return true;
    }
    
    return false;
}

struct list_numeric_sequence_context_t
{
    index_t start;
    uindex_t count;
    OXTNameRef *keys;
    OXTValueRef *values;
};

static bool list_numeric_sequence(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
    list_numeric_sequence_context_t *ctxt;
    ctxt = (list_numeric_sequence_context_t *)p_context;
    
    index_t t_index;
    if (!get_name_as_index(p_key, t_index))
        return false;
    
    int64_t t_offset;
    t_offset = int64_t(t_index) - int64_t(ctxt -> start);
    if (t_offset < 0 || t_offset >= int64_t(ctxt -> count))
        return false;
    
    ctxt -> keys[t_offset] = p_key;
    ctxt -> values[t_offset] = p_value;
    return true;
}

// OXT-Beyond: one walk of the array puts each entry where its key says,
//  so that "repeat for each key" and "repeat for each element" of a
//  numeric sequence go in order without looking each key up by its number
//  (the number made into a name, twice, and the name found in the array)
bool OXTArrayListNumericSequence(OXTArrayRef self, index_t p_start, OXTNameRef *r_keys, OXTValueRef *r_values)
{
    list_numeric_sequence_context_t ctxt;
    ctxt . start = p_start;
    ctxt . count = OXTArrayGetCount(self);
    ctxt . keys = r_keys;
    ctxt . values = r_values;
    
    return OXTArrayApply(self, list_numeric_sequence, &ctxt);
}

static bool list_keys(void *p_context, OXTArrayRef p_array, OXTNameRef p_key, OXTValueRef p_value)
{
	OXTListRef t_list = (OXTListRef)p_context;

	return OXTListAppend(t_list, p_key);
}

bool OXTArrayListKeys(OXTArrayRef self, char p_delimiter, OXTStringRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(p_delimiter, &t_list))
		return false;

	return OXTArrayApply(self, list_keys, *t_list) &&
		OXTListCopyAsString(*t_list, r_list);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTListAppendCString(OXTListRef self, const char *p_cstring)
{
	return OXTListAppendNativeChars(self, (const char_t *)p_cstring, OXTCStringLength(p_cstring));
}

bool OXTListAppendInteger(OXTListRef self, integer_t p_value)
{
	char_t t_buffer[16];
	snprintf((char *)t_buffer, sizeof(t_buffer), "%d", p_value);
	return OXTListAppendNativeChars(self, t_buffer, OXTCStringLength((char *)t_buffer));
}

bool OXTListAppendUnsignedInteger(OXTListRef self, uinteger_t p_value)
{
	char_t t_buffer[16];
	snprintf((char *)t_buffer, sizeof(t_buffer), "%u", p_value);
	return OXTListAppendNativeChars(self, t_buffer, OXTCStringLength((char *)t_buffer));
}

////////////////////////////////////////////////////////////////////////////////

