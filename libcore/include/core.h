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
//  Private Header File:
//    core.h
//
//  Description:
//    This file contains core methods abstracting away from the C runtime-
//    library. It is not yet ready for general use throughout the engine and
//    should currently only be used by the capsule and deploy modules.
//
//  Changes:
//    2009-07-04 MW Created.
//
////////////////////////////////////////////////////////////////////////////////

#ifndef __OXT_CORE__
#define __OXT_CORE__

////////////////////////////////////////////////////////////////////////////////

#include <stdarg.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t uindex_t;
typedef int32_t index_t;
typedef uint32_t hash_t;
typedef int32_t compare_t;

typedef char char_t;

#if defined(_WIN32) || defined(_WINCE)
typedef wchar_t unichar_t;
typedef wchar_t *BSTR;
#else
typedef uint16_t unichar_t;
#endif

#if defined(_MACOSX)
typedef const struct __CFString * CFStringRef;
typedef const struct __CFData * CFDataRef;
#endif

#ifndef nil
#  ifdef __cplusplus
#    define nil nullptr
#  else
#    define nil 0
#  endif
#endif

#if defined(_MACOSX) && defined(__LP64__)
#define _MACOSX_NOCARBON
#endif

// AL-2014-07-30: [[ Bug 13000 ]] Ensure ___LITTLE_ENDIAN__ is defined appropriately
#ifdef __ppc__
#undef __LITTLE_ENDIAN__
#undef __BIG_ENDIAN__
#define __BIG_ENDIAN__ 1
#else
#undef __LITTLE_ENDIAN__
#undef __BIG_ENDIAN__
#define __LITTLE_ENDIAN__ 1
#endif

////////////////////////////////////////////////////////////////////////////////

#ifdef _DEBUG
extern void __OXTAssert(const char *file, uint32_t line, const char *message);
#define OXTAssert(m_expr) (void)( (!!(m_expr)) || (__OXTAssert(__FILE__, __LINE__, #m_expr), 0) )

extern void __OXTLog(const char *file, uint32_t line, const char *format, ...);
#define OXTLog(...) __OXTLog(__FILE__, __LINE__, __VA_ARGS__)

#else
#define OXTAssert(expr)
#define OXTLog(...)
#endif

////////////////////////////////////////////////////////////////////////////////

// This method returns an unitialized block of memory of the given size in
// block. An error is raised if allocation fails.
bool OXTMemoryAllocate(uindex_t size, void*& r_block);

// This method reallocates a block of memory allocated using OXTMemoryAllocate.
// Any new space allocated is uninitialized. The new pointer to the block is
// returned. Note that the block may move regardless of new size. If the input
// block is nil, it is treated as an allocate call.
bool OXTMemoryReallocate(void *block, uindex_t new_size, void*& r_new_block);

// This method deallocates a block of memory allocated using OXTMemoryAllocate,
// or subsequently reallocated using OXTMemoryReallocate. The block passed in
// may be nil.
void OXTMemoryDeallocate(void *block);

//////////

template<typename T> bool OXTMemoryAllocate(uindex_t p_size, T*& r_block)
{
	void *t_block;
	if (OXTMemoryAllocate(p_size, t_block))
	{
		r_block = static_cast<T *>(t_block);
		return true;
	}
	return false;
}

template<typename T> bool OXTMemoryReallocate(T *p_block, uindex_t p_new_size, T*& r_new_block)
{
	void *t_new_block;
	if (OXTMemoryReallocate(p_block, p_new_size, t_new_block))
	{
		r_new_block = static_cast<T *>(t_new_block);
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////

// This method allocates a fixed size record, and initializes its bytes to
// zero. An error is raised if allocation fails. Note that blocks allocated
// using this method are not necessarily interchangeable with the other
// memory allocation functions.
bool OXTMemoryNew(uindex_t size, void*& r_record);

// This method deletes a fixed size record that was allocated with OXTMemoryNew.
void OXTMemoryDelete(void *p_record);

//////////

#include <new>
using std::nothrow;

// This method provides type-safe construction of an object.
template<typename T> bool OXTMemoryNew(T*& r_record)
{
	void *t_record;
	if (OXTMemoryNew(sizeof(T), t_record))
	{
		// Notice here we use the 'placement-new' operator we defined above to
		// do the type conversion. This ensures any type-specific initialization
		// is done.
		r_record = new (t_record) T;

		return true;
	}
	return false;
}

template<typename T> void OXTMemoryDelete(T* p_record)
{
	// (an object that there was no memory for)
	if (p_record == nil)
		return;

	// Notice here we invoke the destructor for the type directly. This ensures
	// any type-specific finalization is done.
	p_record -> ~T();

	OXTMemoryDelete(static_cast<void *>(p_record));
}

////////////////////////////////////////////////////////////////////////////////

// This method allocates a resizable array of elements of the given size. All
// the bytes in the returned array are set to zero. An error is raised if
// allocation failes.
bool OXTMemoryNewArray(uindex_t p_count, uindex_t p_size, void*& r_array);

// This method resizes an array, initializing any new bytes allocated to 0.
bool OXTMemoryResizeArray(uindex_t p_new_count, uindex_t p_size, void*& x_array, uindex_t& x_count);

// This method deallocates an array that was allocated or reallocated using the
// previous two methods.
void OXTMemoryDeleteArray(void *p_array);

//////////

template<typename T> inline bool OXTMemoryNewArray(uindex_t p_count, T*& r_array)
{
	void *t_array;
	if (OXTMemoryNewArray(p_count, sizeof(T), t_array))
		return r_array = static_cast<T *>(t_array), true;
	return false;
}

template<typename T> inline bool OXTMemoryResizeArray(uindex_t p_new_count, T*& r_array, uindex_t& x_count)
{
	void *t_array;
	t_array = r_array;
	if (OXTMemoryResizeArray(p_new_count, sizeof(T), t_array, x_count))
		return r_array = static_cast<T *>(t_array), true;
	return false;
}

////////////////////////////////////////////////////////////////////////////////

void OXTMemoryClear(void *dst, uindex_t size);
void OXTMemoryCopy(void *dst, const void *src, uindex_t size);

////////////////////////////////////////////////////////////////////////////////

// Split a string into an array of 'tokens', where a token is separated by space
// characters. If a token starts with a double-quote, it continues until a
// terminating quote.
//
// The array returned should be freed with OXTMemoryDeleteArray, and the strings
// it contains, freed with OXTCStringFree.
//
bool OXTCStringTokenize(const char *string, char**& r_elements, uint32_t& r_element_count);

// Split a string into an array of substrings separated by the specified character.
// substrings are all characters between separators not including separators,
// and will create empty strings where there are neighbouring separators.
//
// The array returned should be freed with OXTMemoryDeleteArray, and the strings
// it contains, freed with OXTCStringFree.
//
bool OXTCStringSplit(const char *string, char p_separator, char**& r_elements, uint32_t& r_element_count);

bool OXTCStringFormat(char*& r_string, const char *format, ...);
bool OXTCStringFormatV(char*& r_string, const char *format, va_list args);
bool OXTCStringAppendFormat(char*& x_string, const char *format, ...);
bool OXTCStringClone(const char *s, char*& r_s);
bool OXTCStringCloneSubstring(const char *p_string, uint32_t p_length, char*& r_new_string);
bool OXTCStringAppend(char*& x_string, const char *string);
void OXTCStringFree(char *s);

void OXTCStringArrayFree(char **cstrings, uint32_t count);

bool OXTCStringIsEmpty(const char *s);
bool OXTCStringIsInteger(const char *s);

uint32_t OXTCStringLength(const char *s);

bool OXTCStringToUnicode(const char *string, unichar_t*& r_unicode_string);

bool OXTCStringFromUnicode(const unichar_t* unicode_string, char*& r_string);
bool OXTCStringFromUnicodeSubstring(const unichar_t* unicode_string, uint32_t length, char*& r_string);

bool OXTCStringEqual(const char *x, const char *y);
bool OXTCStringEqualCaseless(const char *x, const char *y);
bool OXTCStringEqualSubstring(const char *x, const char *y, index_t length);
bool OXTCStringEqualSubstringCaseless(const char *x, const char *y, index_t length);

bool OXTCStringContains(const char *string, const char *needle);

bool OXTCStringBeginsWith(const char *string, const char *prefix);
bool OXTCStringBeginsWithCaseless(const char *string, const char *prefix);
bool OXTCStringEndsWith(const char *string, const char *suffix);
bool OXTCStringEndsWithCaseless(const char *string, const char *suffix);

bool OXTCStringToCardinal(const char *string, uint32_t& r_value);

bool OXTCStringFirstIndexOf(const char *p_string, char p_search, uint32_t &r_index);
bool OXTCStringFirstIndexOf(const char *p_string, const char *p_search, uint32_t &r_index);
bool OXTCStringLastIndexOf(const char *p_string, char p_search, uint32_t &r_index);
bool OXTCStringLastIndexOf(const char *p_string, const char *p_search, uint32_t &r_index);

////////////////////////////////////////////////////////////////////////////////

inline uint32_t OXTMin(uint32_t a, uint32_t b) { return a < b ? a : b; }
inline uint32_t OXTMax(uint32_t a, uint32_t b) { return a > b ? a : b; }
inline int32_t OXTMin(int32_t a, int32_t b) { return a < b ? a : b; }
inline int32_t OXTMax(int32_t a, int32_t b) { return a > b ? a : b; }
inline int64_t OXTMin(int64_t a, int64_t b) { return a < b ? a : b; }
inline int64_t OXTMax(int64_t a, int64_t b) { return a > b ? a : b; }
inline uint64_t OXTMin(uint64_t a, uint64_t b) { return a < b ? a : b; }
inline uint64_t OXTMax(uint64_t a, uint64_t b) { return a > b ? a : b; }
inline double OXTMin(double a, double b) { return a < b ? a : b; }
inline double OXTMax(double a, double b) { return a > b ? a : b; }
inline float OXTMin(float a, float b) { return a < b ? a : b; }
inline float OXTMax(float a, float b) { return a > b ? a : b; }

inline uint32_t OXTAbs(int32_t a) { return a < 0 ? uint32_t(-a) : uint32_t(a); }
inline uint64_t OXTAbs(int64_t a) { return a < 0 ? uint64_t(-a) : uint64_t(a); }
inline float OXTAbs(float a) { return fabsf(a); }
inline double OXTAbs(double a) { return fabs(a); }
inline compare_t OXTSgn(int32_t a) { return a < 0 ? -1 : (a > 0 ? 1 : 0); }
inline compare_t OXTSgn(int64_t a) { return a < 0 ? -1 : (a > 0 ? 1 : 0); }
inline compare_t OXTCompare(int a, int b) { return a < b ? -1 : (a > b ? 1 : 0); }
inline compare_t OXTCompare(unsigned int a, unsigned int b) { return a < b ? -1 : (a > b ? 1 : 0); }
inline compare_t OXTCompare(long a, long b) { return a < b ? -1 : (a > b ? 1 : 0); }
inline compare_t OXTCompare(unsigned long a, unsigned long b) { return a < b ? -1 : (a > b ? 1 : 0); }
inline compare_t OXTCompare(long long a, long long b) { return a < b ? -1 : (a > b ? 1 : 0); }
inline compare_t OXTCompare(unsigned long long a, unsigned long long b) { return a < b ? -1 : (a > b ? 1 : 0); }

inline bool OXTIsPowerOfTwo(uint32_t x) { return (x & (x - 1)) == 0; }

inline float OXTClamp(float value, float min, float max) {return OXTMax(min, OXTMin(max, value));}

////////////////////////////////////////////////////////////////////////////////

void OXTListPushFront(void *& x_list, void *element);
void *OXTListPopFront(void *&x_list);

//////////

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
