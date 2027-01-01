/* Copyright (C) 2009-2015 LiveCode Ltd.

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

////////////////////////////////////////////////////////////////////////////////
//
//  Private Source File:
//    core.cpp
//
//  Description:
//    This file contains core methods abstracting away from the C runtime-
//    library.
//
//  Changes:
//    2009-07-04 MW Created.
//    2009-07-29 MW Moved from kernel to libcore.
//
////////////////////////////////////////////////////////////////////////////////

#include "core.h"

#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cctype>

////////////////////////////////////////////////////////////////////////////////

int UTF8ToUnicode(const char * lpSrcStr, int cchSrc, uint16_t * lpDestStr, int cchDest);
int UnicodeToUTF8(const uint16_t *lpSrcStr, int cchSrc, char *lpDestStr, int cchDest);

////////////////////////////////////////////////////////////////////////////////

#if defined(_DEBUG)

#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)

#include <windows.h>
#include <crtdbg.h>

void __OXTAssert(const char *p_file, uint32_t p_line, const char *p_message)
{
	_CrtDbgReport(_CRT_ASSERT, p_file, p_line, NULL, "%s", p_message);
}

void __OXTLog(const char *p_file, uint32_t p_line, const char *p_format, ...)
{
	char *t_string;
	t_string = nil;

	va_list t_args;
	va_start(t_args, p_format);
	OXTCStringFormatV(t_string, p_format, t_args);
	va_end(t_args);

	_CrtDbgReport(_CRT_WARN, p_file, p_line, NULL, "[%u] %s\n", GetCurrentProcessId(), t_string);

	OXTCStringFree(t_string);
}

#elif defined(_MACOSX) || defined(_LINUX)

#include <unistd.h>

void __OXTAssert(const char *p_file, uint32_t p_line, const char *p_message)
{
}

void __OXTLog(const char *p_file, uint32_t p_line, const char *p_format, ...)
{
	fprintf(stderr, "[%d] ", getpid());
	va_list t_args;
	va_start(t_args, p_format);
	vfprintf(stderr, p_format, t_args);
	va_end(t_args);
	fprintf(stderr, "\n");
}

#elif defined(TARGET_SUBPLATFORM_ANDROID)

#include <android/log.h>

void __OXTAssert(const char *p_file, uint32_t p_line, const char *p_message)
{
}

void __OXTLog(const char *p_file, uint32_t p_line, const char *p_format, ...)
{
	va_list args;
	va_start(args, p_format);
	__android_log_vprint(ANDROID_LOG_INFO, "revandroid", p_format, args);
	va_end(args);
}

#endif

#endif

////////////////////////////////////////////////////////////////////////////////

bool OXTMemoryAllocate(uindex_t p_size, void*& r_block)
{
	void *t_block;
	t_block = malloc(p_size);
	if (t_block != nil)
	{
		r_block = t_block;
		return true;
	}
	return false;
}

bool OXTMemoryReallocate(void *p_block, uindex_t p_new_size, void*& r_new_block)
{
	void *t_new_block;
	t_new_block = realloc(p_block, p_new_size);
	if (t_new_block != nil)
	{
		r_new_block = t_new_block;
		return true;
	}
	return false;
}

void OXTMemoryDeallocate(void *p_block)
{
	free(p_block);
}

bool OXTMemoryNew(uindex_t p_size, void*& r_record)
{
	if (OXTMemoryAllocate(p_size, r_record))
	{
		OXTMemoryClear(r_record, p_size);
		return true;
	}
	return false;
}

void OXTMemoryDelete(void *p_record)
{
	OXTMemoryDeallocate(p_record);
}

bool OXTMemoryNewArray(uindex_t p_count, uindex_t p_size, void*& r_array)
{
	if (OXTMemoryAllocate(p_count * p_size, r_array))
	{
		OXTMemoryClear(r_array, p_count * p_size);
		return true;
	}
	return false;
}

bool OXTMemoryResizeArray(uindex_t p_new_count, uindex_t p_size, void*& x_array, uindex_t& x_count)
{
	if (OXTMemoryReallocate(x_array, p_new_count * p_size, x_array))
	{
		if (p_new_count > x_count)
			OXTMemoryClear(static_cast<char *>(x_array) + x_count * p_size, (p_new_count - x_count) * p_size);
		x_count = p_new_count;
		return true;
	}
	return false;
}

void OXTMemoryDeleteArray(void *p_array)
{
	OXTMemoryDeallocate(p_array);
}

void OXTMemoryClear(void *p_bytes, uindex_t p_size)
{
	memset(p_bytes, 0, p_size);
}

void OXTMemoryCopy(void *p_dst, const void *p_src, uindex_t p_size)
{
	memcpy(p_dst, p_src, p_size);
}

////////////////////////////////////////////////////////////////////////////////

uint32_t OXTCStringLength(const char *p_string)
{
	if (p_string == nil)
		return 0;
	return (uint32_t)strlen(p_string);
}

bool OXTCStringIsEmpty(const char *p_string)
{
	return p_string == nil || *p_string == '\0';
}

bool OXTCStringIsInteger(const char *p_string)
{
	if (p_string == nil)
		return false;
	
	while(isdigit(*p_string++))
		;
	
	if (*p_string == '\0')
		return true;
	
	return false;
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
		for(uint32_t i = 0; i < t_element_count; i++)
			OXTCStringFree(t_elements[i]);
		OXTMemoryDeleteArray(t_elements);
	}
	
	return t_success;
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
		for(uint32_t i = 0; i < t_element_count; i++)
			OXTCStringFree(t_elements[i]);
		OXTMemoryDeleteArray(t_elements);
	}
	
	return t_success;
}

bool OXTCStringFormat(char*& r_string, const char *p_format, ...)
{
	va_list t_args;
	int t_count;
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
	va_start(t_args, p_format);
	t_count = _vscprintf(p_format, t_args);
	va_end(t_args);
#elif defined(_MACOSX) || defined(_LINUX) || defined(TARGET_SUBPLATFORM_ANDROID) || defined(__EMSCRIPTEN__)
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

bool OXTCStringFormatV(char*& r_string, const char *p_format, va_list p_args)
{
	// (Reading the arguments once uses them up)
	va_list t_args;
	va_copy(t_args, p_args);
	
	int t_count;
#if defined(_WINDOWS) || defined(_WINDOWS_SERVER)
	t_count = _vscprintf(p_format, t_args);
#elif defined(_MACOSX) || defined(_LINUX) || defined(TARGET_SUBPLATFORM_ANDROID) || defined(__EMSCRIPTEN__)
	t_count = vsnprintf(nil, 0, p_format, t_args);
#else
#error "Implement OXTCStringFormat"
#endif
	va_end(t_args);

	char *t_new_string;
	if (!OXTMemoryAllocate(t_count + 1, t_new_string))
		return false;

	vsnprintf(t_new_string, t_count + 1, p_format, p_args);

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
#elif defined(_MACOSX) || defined(_LINUX) || defined(TARGET_SUBPLATFORM_ANDROID) || defined(__EMSCRIPTEN__)
	va_start(t_args, p_format);
	t_count = vsnprintf(nil, 0, p_format, t_args);
	va_end(t_args);
#else
#error "Implement OXTCStringFormat"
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

bool OXTCStringClone(const char *p_string, char *& r_new_string)
{
	if (p_string == nil)
	{
		r_new_string = nil;
		return true;
	}

	if (!OXTMemoryAllocate((uindex_t)strlen(p_string) + 1, r_new_string))
		return false;
	strcpy(r_new_string, p_string);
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

void OXTCStringFree(char *p_string)
{
	OXTMemoryDeallocate(p_string);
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

bool OXTCStringBeginsWithCaseless(const char *p_string, const char *p_prefix)
{
	return (uindex_t)strlen(p_string) >= (uindex_t)strlen(p_prefix) && OXTCStringEqualSubstringCaseless(p_string, p_prefix, (uindex_t)strlen(p_prefix));
}

bool OXTCStringEndsWith(const char *p_string, const char *p_suffix)
{
	return strlen(p_string) >= strlen(p_suffix) && strcmp(p_string + strlen(p_string) - strlen(p_suffix), p_suffix) == 0;
}

bool OXTCStringEndsWithCaseless(const char *p_string, const char *p_suffix)
{
	return strlen(p_string) >= strlen(p_suffix) && OXTCStringEqualCaseless(p_string + strlen(p_string) - strlen(p_suffix), p_suffix);
}

bool OXTCStringToCardinal(const char *p_string, uint32_t& r_value)
{
	if (*p_string == 0)
		return false;

	uint32_t t_value;
	t_value = 0;
	while(*p_string != 0)
	{
		if (!isdigit(*p_string))
			return false;

		uint32_t t_new_value;
		t_new_value = t_value * 10 + (*p_string - '0');
		if (t_new_value < t_value)
			return false;

		t_value = t_new_value;
		p_string++;
	}

	r_value = t_value;

	return true;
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

////////////////////////////////////////////////////////////////////////////////

struct OXTList
{
	OXTList *next;
};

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
