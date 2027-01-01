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

#ifndef __OXT_FOUNDATION_LEGACY__
#define __OXT_FOUNDATION_LEGACY__

#ifndef __OXT_FOUNDATION__
#include "foundation.h"
#endif

////////////////////////////////////////////////////////////////////////////////

class OXTString;

typedef OXTStringOptions     OXTCompareOptions;
#define kOXTCompareExact     kOXTStringOptionCompareExact
#define kOXTCompareCaseless  kOXTStringOptionCompareCaseless

////////////////////////////////////////////////////////////////////////////////

// This method is used by the old-style array saving code to convert a value to
// a string for serialization.
bool OXTValueConvertToStringForSave(OXTValueRef value, OXTStringRef& r_string);

////////////////////////////////////////////////////////////////////////////////

bool OXTStringCreateWithOldString(const OXTString&, OXTStringRef &r_string);

// Attempt to interpret the given string as a base-10 integer. It returns false
// if conversion fails, otherwise 'r_integer' is set to the result.
bool OXTStringToInteger(OXTStringRef string, integer_t& r_integer);

inline bool OXTStringToInt16(OXTStringRef string, int16_t& r_integer)
{
	integer_t t_integer;
	if (!OXTStringToInteger(string, t_integer))
		return false;
	if (t_integer < INT16_MIN || t_integer > INT16_MAX)
		return false;
	r_integer = (int16_t)t_integer;
	return true;
}

inline bool OXTStringToUInt16(OXTStringRef string, uint16_t& r_integer)
{
	integer_t t_integer;
	if (!OXTStringToInteger(string, t_integer))
		return false;
	if (t_integer < (integer_t) UINT16_MIN || t_integer > (integer_t) UINT16_MAX)
		return false;
	r_integer = (uint16_t)t_integer;
	return true;
}

// Attempt to interpret the given string as a double. It returns false if conversion
// fails, otherwise 'r_real' is set to the result.
bool OXTStringToDouble(OXTStringRef string, double& r_double);

////////////////////////////////////////////////////////////////////////////////

enum IO_stat
{
    IO_NORMAL,
    IO_NONE,
    IO_ERROR,
    IO_EOF,
    IO_TIMEOUT
};

struct OXTSystemFileHandle;
typedef OXTSystemFileHandle * IO_handle;
class OXTObjectInputStream;
class OXTObjectOutputStream;

// Returns true if the array is of sequence type (numeric keys starting at one
// with no holes).
bool OXTArrayIsSequence(OXTArrayRef array);

// SN-2015-06-15: [[ Bug 15457 ]] Returns true if the array a dense, numeric
//  sequence - but does not have to start with 1.
bool OXTArrayIsNumericSequence(OXTArrayRef self, index_t &r_start_index);

// OXT-Beyond: the keys and values of a numeric sequence (one that
//  OXTArrayIsNumericSequence says starts at p_start), in the order of their
//  keys: r_keys and r_values each have room for OXTArrayGetCount(self). They
//  are the array's own, not retained.
bool OXTArrayListNumericSequence(OXTArrayRef self, index_t p_start, OXTNameRef *r_keys, OXTValueRef *r_values);

// Constructs a string containing the list of all keys in the array separated by
// the given delimiter.
bool OXTArrayListKeys(OXTArrayRef array, char delimiter, OXTStringRef& r_list);

// Returns the size of the array on disk when saved to an objectstream. If
// 'nested_only' is set, it only includes keys of the array which are arrays.
// OXT-Beyond: false when arrays are in each other so deep that there is no room to go on to
//   the next.
bool OXTArrayMeasureForStreamLegacy(OXTArrayRef array, bool nested_only, uint32_t& r_size);
// Returns true if the array contains any values which are arrays.
bool OXTArrayIsNestedLegacy(OXTArrayRef array);
// Loads keys from the IO_handle, adding them to the array.
IO_stat OXTArrayLoadFromHandleLegacy(OXTArrayRef array, IO_handle stream);
// Loads keys from the InputStream, adding them to the array.
IO_stat OXTArrayLoadFromStreamLegacy(OXTArrayRef array, OXTObjectInputStream& stream);
// Saves keys to the IO_handle.
IO_stat OXTArraySaveToHandleLegacy(OXTArrayRef array, IO_handle stream);
// Saves keys to the outputstream. If 'nested_only' is true, only keys with
// array values are saved.
IO_stat OXTArraySaveToStreamLegacy(OXTArrayRef array, bool nested_only, OXTObjectOutputStream& stream);

////////////////////////////////////////////////////////////////////////////////

// These are classed as 'legacy' at the moment as (ideally) they won't be
// necessary when unicodification has happened - but we shall see...
bool OXTListAppendCString(OXTListRef list, const char *cstring);
bool OXTListAppendInteger(OXTListRef list, integer_t value);
bool OXTListAppendUnsignedInteger(OXTListRef self, uinteger_t p_value);

////////////////////////////////////////////////////////////////////////////////

int UTF8ToUnicode(const char * lpSrcStr, int cchSrc, uint16_t * lpDestStr, int cchDest);
int UnicodeToUTF8(const uint16_t *lpSrcStr, int cchSrc, char *lpDestStr, int cchDest);

////////////////////////////////////////////////////////////////////////////////
bool OXTCStringClone(const char *s, char*& r_s);
bool OXTCStringCloneSubstring(const char *p_string, uint32_t p_length, char*& r_new_string);
bool OXTCStringAppend(char *& x_string, const char *p_suffix);
bool OXTCStringFormat(char*& r_string, const char *format, ...);
bool OXTCStringAppendFormat(char*& x_string, const char *format, ...);

void OXTCStringFree(char *s);

bool OXTCStringEqual(const char *x, const char *y);
bool OXTCStringEqualCaseless(const char *x, const char *y);
bool OXTCStringEqualSubstring(const char *x, const char *y, index_t length);
bool OXTCStringEqualSubstringCaseless(const char *x, const char *y, index_t length);

bool OXTCStringBeginsWith(const char *string, const char *prefix);
bool OXTCStringEndsWith(const char *string, const char *suffix);

uint32_t OXTCStringLength(const char *s);

bool OXTCStringSplit(const char *string, char p_separator, char**& r_elements, uint32_t& r_element_count);

void OXTCStringArrayFree(char **cstrings, uint32_t count);

bool OXTCStringToUnicode(const char *string, unichar_t*& r_unicode_string);
bool OXTCStringFromUnicode(const unichar_t* unicode_string, char*& r_string);

bool OXTCStringFromUnicodeSubstring(const unichar_t *p_chars, uint32_t p_char_count, char*& r_string);

bool OXTCStringTokenize(const char *string, char**& r_elements, uint32_t& r_element_count);

bool OXTCStringFirstIndexOf(const char *p_string, char p_search, uint32_t &r_index);
bool OXTCStringFirstIndexOf(const char *p_string, const char *p_search, uint32_t &r_index);
bool OXTCStringLastIndexOf(const char *p_string, char p_search, uint32_t &r_index);
bool OXTCStringLastIndexOf(const char *p_string, const char *p_search, uint32_t &r_index);
bool OXTCStringContains(const char *p_haystack, const char *p_needle);

bool OXTCStringIsEmpty(const char *);

////////////////////////////////////////////////////////////////////////////////

void OXTListPushFront(void *& x_list, void *element);
void *OXTListPopFront(void *&x_list);
void OXTListPushBack(void *& x_list, void *element);

//////////

template<typename T> inline void OXTListPushBack(T*& x_list, T *p_element)
{
	void *t_list;
	t_list = x_list;
	OXTListPushBack(t_list, p_element);
	x_list = static_cast<T *>(t_list);
}

template<typename T> inline void OXTListPushFront(T*& x_list, T *p_element)
{
	void *t_list;
	t_list = x_list;
	OXTListPushFront(t_list, p_element);
	x_list = static_cast<T *>(t_list);
}

template<typename T> inline T *OXTListPopFront(T*& x_list)
{
	void *t_list, *t_element;
	t_list = x_list;
	t_element = OXTListPopFront(t_list);
	x_list = static_cast<T *>(t_list);
	return static_cast<T *>(t_element);
}

////////////////////////////////////////////////////////////////////////////////

#endif
