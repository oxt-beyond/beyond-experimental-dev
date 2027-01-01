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
   Tom Perry (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#ifndef __OXT_FOUNDATION__
#define __OXT_FOUNDATION__

////////////////////////////////////////////////////////////////////////////////

#ifdef __ANDROID__
#define __PLATFORM_IS_ANDROID__
#endif

#ifdef __APPLE__
#include "TargetConditionals.h"
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  MACRO UNDEFINITIONS
//

// __VISUALC__ will be defined if the compiler being used is MS Visual C.
#undef __VISUALC__
// __GCC__ will be defined if the compiler being used is GCC
#undef __GCC__

// __WINDOWS__ will be defined if the Windows platform is the target.
#undef __WINDOWS__
// __MAC__ will be defined if the Mac platform is the target.
#undef __MAC__
// __LINUX__ will be defined if the Linux platform is the target.
#undef __LINUX__
// __SOLARIS__ will be defined if the Solaris platform is the target.
#undef __SOLARIS__
// __IOS__ will be defined if the iOS platform is the target.
#undef __IOS__
// __ANDROID__ will be defined if the Android platform is the target.
#undef __ANDROID__
// __WINDOWS_MOBILE__ will be defined if the WindowsCE platform is the target.
#undef __WINDOWS_MOBILE__
// __LINUX_MOBILE__ will be defined if the Linux mobile platform is the target.
#undef __LINUX_MOBILE__
// __EMSCRIPTEN__ will be defined if Emscripten JavaScript is the target
//#undef __EMSCRIPTEN__ // It will be defined by the compiler

// __32_BIT__ will be defined if the target processor is 32-bit.
#undef __32_BIT__
// __64_BIT__ will be defined if the target processor is 64-bit.
#undef __64_BIT__	

// __LITTLE_ENDIAN__ will be defined if the target processor uses LE byte-order.
#undef __LITTLE_ENDIAN__
// __LITTLE_ENDIAN__ will be defined if the target processor uses BE byte-order.
#undef __BIG_ENDIAN__

// __i386__ will be defined if the target processor is i386.
#undef __i386__
// __X86_64__ will be defined if the target processor is x86-64.
#undef __X86_64__
// __PPC__ will be defined if the target processor is PowerPC.
#undef __PPC__
// __PPC_64__ will be defined if the target processor is PowerPC-64.
#undef __PPC_64__
// __SPARC__ will be defined if the target processor is Sparc.
#undef __SPARC__
// __SPARC_64__ will be defined if the target processor is Sparc-64.
#undef __SPARC_64__
// __ARM__ will be defined if the target processor is 32-bit ARM.
#undef __ARM__
// __ARM64__ will be defined if the target processor is 64-bit ARM.
#undef __ARM64__

// __SMALL__ will be defined if pointers are 32-bit and indicies are 32-bit.
#undef __SMALL__
// __MEDIUM__ will be defined if pointers are 64-bit and indicies are 32-bit.
#undef __MEDIUM__
// __LARGE__ will be defined if pointers are 64-bit and indicies are 64-bit.
#undef __LARGE__

// __WINDOWS_1252__ will be defined if it is the native charset of the platform.
#undef __WINDOWS_1252__
// __MACROMAN__ will be defined if it is the native charset of the platform.
#undef __MACROMAN__
// __ISO_8859_1__ will be defined if it is the native charset of the platform.
#undef __ISO_8859_1__

// __CRLF__ will be defined if the native line ending is CR LF.
#undef __CRLF__
// __CR__ will be defined if the native line ending is CR.
#undef __CR__
// __LF__ will be defined if the native line ending is LF.
#undef __LF__

// __LP64__ will be defined if longs and pointers are 64 bits.
#undef __LP64__

// __HAS_CORE_FOUNDATION__ will be defined if the platform has the CF libraries.
#undef __HAS_CORE_FOUNDATION__

// __HAS_MULTIPLE_ABIS__ will be defined if the platform has more than one
// function ABI
#undef __HAS_MULTIPLE_ABIS__

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR WINDOWS
//

#if defined(_MSC_VER) && !defined(WINCE)

// Compiler
#define __VISUALC__ 1

// Platform
#define __WINDOWS__ 1

// Architecture
#if defined(_M_IX86)
#define __32_BIT__ 1 
#define __LITTLE_ENDIAN__ 1
#define __i386__ 1
#define __LP32__ 1
#define __SMALL__ 1
#define __HAS_MULTIPLE_ABIS__ 1
#elif defined(_M_X64)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __X86_64__ 1
#define __LLP64__ 1
#define __MEDIUM__ 1
#else
#error Unknown target architecture
#endif

// Native char set
#define __WINDOWS_1252__ 1 

// Native line endings
#define __CRLF__ 1

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR MAC
//

#if defined(__GNUC__) && defined(__APPLE__) && !TARGET_OS_IPHONE

// Compiler
#define __GCC__ 1

// Platform
#define __MAC__ 1

// Architecture
#if defined(__i386)
#define __32_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __i386__ 1
#define __LP32__ 1
#define __SMALL__ 1
#elif defined(__ppc__)
#define __32_BIT__ 1 
#define __BIG_ENDIAN__ 1 
#define __PPC__ 1
#define __LP32__ 1
#define __SMALL__ 1
#elif defined(__x86_64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __X86_64__ 1
#define __LP64__ 1
#define __MEDIUM__ 1
#elif defined(__arm64__) || defined(__aarch64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __ARM64__ 1
#define __LP64__ 1
#define __MEDIUM__ 1
#endif

// Native char set
#define __MACROMAN__ 1

// Native line endings
#define __CR__ 1

// Presence of CoreFoundation
#define __HAS_CORE_FOUNDATION__ (1)

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR LINUX
//

#if defined(__GNUC__) && !defined(__APPLE__) && !defined(__PLATFORM_IS_ANDROID__) && !defined(__EMSCRIPTEN__)

// Compiler
#define __GCC__ 1

// Platform
#define __LINUX__ 1

// Architecture
#if defined(__i386)
#define __32_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __i386__ 1
#define __LP32__ 1
#define __SMALL__
#elif defined(__x86_64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __X86_64__ 1
#define __LP64__ 1
#define __MEDIUM__ 1
#elif defined(__arm__)
#define __32_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __ARM__ 1
#define __LP32__ 1
#define __SMALL__ 1
#elif defined(__aarch64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __ARM64__ 1
#define __LP64__ 1
#define __MEDIUM__ 1
#endif

// Native char set
#define __ISO_8859_1__ 1

// Native line endings
#define __LF__ 1

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR IOS
//

#if defined(__GNUC__) && defined(__APPLE__) && TARGET_OS_IPHONE

// Compiler
#define __GCC__ 1

// Platform
#define __IOS__ 1

// Architecture
#if defined(__i386)
#define __32_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __i386__ 1
#define __LP32__ 1
#define __SMALL__ 1
#elif defined(__ppc__)
#define __32_BIT__ 1 
#define __BIG_ENDIAN__ 1 
#define __PPC__ 1
#define __LP32__ 1
#define __SMALL__ 1
#elif defined(__x86_64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __X86_64__ 1
#define __LP64__ 1
#define __MEDIUM__ 1
#elif defined(__arm__)
#define __32_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __ARM__ 1
#define __LP32__ 1
#define __SMALL__ 1 
#elif defined(__arm64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __ARM64__
#define __LP64__ 1
#define __MEDIUM__ 1
#endif

// Native char set
#define __MACROMAN__ 1

// Native line endings
#define __CR__ 1

// Presence of CoreFoundation
#define __HAS_CORE_FOUNDATION__ (1)

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR ANDROID
//

#if defined(__GNUC__) && !defined(__APPLE__) && defined(__PLATFORM_IS_ANDROID__)

// Compiler
#define __GCC__ (1)

// Platform
#define __ANDROID__ (1)

// Architecture
#if defined(__i386)
#define __32_BIT__ (1)
#define __LITTLE_ENDIAN__ (1)
#define __i386__ (1)
#define __LP32__ (1)
#define __SMALL__ (1)
#elif defined(__x86_64__)
#define __64_BIT__ (1)
#define __LITTLE_ENDIAN__ (1)
#define __X86_64__ (1)
#define __LP64__ (1)
#define __MEDIUM__ (1)
#elif defined(__arm__)
#define __32_BIT__ (1)
#define __LITTLE_ENDIAN__ (1)
#define __ARM__ (1)
#define __LP32__ (1)
#define __SMALL__ (1)
#elif defined(__aarch64__)
#define __64_BIT__ 1
#define __LITTLE_ENDIAN__ 1
#define __ARM64__ 1
#define __LP64__ 1
#define __MEDIUM__ 1
#endif

// Native char set
#define __ISO_8859_1__ (1)

// Native line endings
#define __LF__ (1)

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR EMSCRIPTEN JS

#if defined(__EMSCRIPTEN__)

// Nasty, evil hack -- remove me
#define __LITTLE_ENDIAN__ 1

// Compiler
#define __GCC__ (1)

// Architecture
#define __32_BIT__ (1)
#define __LP32__ (1)
#define __SMALL__ (1)

// Native char set
#define __ISO_8859_1__ (1)

// Native line endings
#define __LF__ (1)

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR WINDOWS MOBILE
//

////////////////////////////////////////////////////////////////////////////////
//
//  CONFIGURE DEFINITIONS FOR LINUX MOBILE
//

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  COMPILER HINT MACROS
//

// If we are using GCC or Clang, we can give the compiler various
// hints. This is particularly useful for Clang's static analysis
// feature.
#if defined(__GNUC__) || defined (__clang__) || defined (__llvm__)
#  define ATTRIBUTE_NORETURN  __attribute__((__noreturn__))
#  define ATTRIBUTE_UNUSED __attribute__((__unused__))
#  define ATTRIBUTE_PURE __attribute__((__pure__))
#else
#  define ATTRIBUTE_NORETURN
#  define ATTRIBUTE_UNUSED
#  define ATTRIBUTE_PURE
#endif

// A function that the compiler may not make part of the functions that call
// it. Its variables are then on the stack only while it runs, and not for as
// long as its caller does.
#if defined(_MSC_VER)
#  define ATTRIBUTE_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined (__clang__) || defined (__llvm__)
#  define ATTRIBUTE_NOINLINE __attribute__((__noinline__))
#else
#  define ATTRIBUTE_NOINLINE
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  SYMBOL EXPORTS
//

/* OXT_DLLEXPORT should be applied to declarations.  OXT_DLLEXPORT_DEF
 * should be applied to definitions. */
#ifdef _WIN32
/* On Windows, declaring something as having "dllexport" storage
 * modifies the naming of the corresponding symbol, so the export
 * attribute must be attached to declarations (and possibly to the
 * definition *as well* if no separate declaration appears) */
#  ifdef _MSC_VER
#    define OXT_DLLEXPORT __declspec(dllexport)
#  else
#    define OXT_DLLEXPORT __attribute__((dllexport))
#  endif
#  define OXT_DLLEXPORT_DEF OXT_DLLEXPORT
#else
/* On non-Windows platforms, the external visibility of a symbol is
 * simply a property of its definition (i.e. whether or not it should
 * appear in the list of exported symbols). */
#  define OXT_DLLEXPORT
#  define OXT_DLLEXPORT_DEF __attribute__((__visibility__("default"), __used__))
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  C++ COMPATIBILITY
//

#ifndef __has_feature
#  define __has_feature(x)	0
#endif
#ifndef __has_extension
#  define __has_extension(x) __has_feature(x)
#endif

// Ensure we have alignof(...) available
#if defined(__cplusplus) && !__has_feature(cxx_alignof)
// Testing __cplusplus isn't sufficient as some compilers changed the value before being fully-conforming
#  if defined(__clang__)
     // No need for a version check; Clang supports __has_feature as a built-in
     // so if we get here, it isn't supported
#    define alignof(x)      __alignof__(x)
#  elif defined(__GNUC__)
     // GCC added C++11 alignof(x) in GCC 4.8
#    if __GNUC__ < 4 || (__GNUC__ == 4 && __GNUC_MINOR__ < 8)
#      define alignof(x)    __alignof__(x)
#    endif
#  elif defined(_MSC_VER)
     // MSVC added C++11 alignof(x) in Visual Studio 2012 (compiler version 11.0, _MSC_VER 1700)
#    if (_MSC_VER < 1700)
#      define alignof(x)    __alignof(x)
#    endif
#  else
#    error Do not know how to get alignof(x) on this compiler
#  endif
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  FIXED WIDTH INTEGER TYPES
//

#if !defined(__STDC_LIMIT_MACROS)
#	define __STDC_LIMIT_MACROS 1
#endif
#include <stddef.h>
#include <stdint.h>
#include <stddef.h>
#include <limits.h>

#ifndef UINT8_MIN
#define UINT8_MIN (0U)
#endif
#ifndef UINT16_MIN
#define UINT16_MIN (0U)
#endif
#ifndef UINT32_MIN
#define UINT32_MIN (0U)
#endif
#ifndef UINT64_MIN
#define UINT64_MIN (0ULL)
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  DERIVED INTEGER TYPES
//

#undef __HAVE_SSIZE_T__
#if !defined(__VISUALC__)
#	define __HAVE_SSIZE_T__ 1
#endif /* !__VISUALC__ */

#ifdef __32_BIT__

typedef int32_t integer_t;
typedef uint32_t uinteger_t;

typedef int32_t intenum_t;
typedef uint32_t intset_t;

#define INTEGER_MIN INT32_MIN
#define INTEGER_MAX INT32_MAX
#define UINTEGER_MIN UINT32_MIN
#define UINTEGER_MAX UINT32_MAX

#define UINTPTR_MIN UINT32_MIN

#else /* !__32_BIT__ */

typedef int32_t integer_t;
typedef uint32_t uinteger_t;

typedef int32_t intenum_t;
typedef uint32_t intset_t;

#define INTEGER_MIN INT32_MIN
#define INTEGER_MAX INT32_MAX
#define UINTEGER_MIN UINT32_MIN
#define UINTEGER_MAX UINT32_MAX

#define UINTPTR_MIN UINT64_MIN

#endif /* !__32_BIT__ */

#if defined(__SMALL__) || defined(__MEDIUM__)

typedef uint32_t uindex_t;
typedef int32_t index_t;
typedef uint32_t hash_t;
typedef int32_t compare_t;

#define UINDEX_MIN UINT32_MIN
#define UINDEX_MAX UINT32_MAX
#define INDEX_MIN INT32_MIN
#define INDEX_MAX INT32_MAX

#elif defined(__LARGE__)

// This memory model would allow 64-bit indicies in Foundation types. This,
// however, has never been tested and so is only here for completeness at
// this time.

typedef uint64_t uindex_t;
typedef int64_t index_t;
typedef uint64_t hash_t;
typedef int64_t compare_t;

#define UINDEX_MIN UINT64_MIN
#define UINDEX_MAX UINT64_MAX
#define INDEX_MIN INT64_MIN
#define INDEX_MAX INT64_MAX

#else

#error No memory model defined for this platform and architecture combination

#endif

#if !defined(__HAVE_SSIZE_T__)
typedef intptr_t ssize_t;

#	define SSIZE_MAX INTPTR_MAX
#endif

#define SIZE_MIN UINTPTR_MIN
#define SSIZE_MIN INTPTR_MIN

typedef int64_t filepos_t;

////////////////////////////////////////////////////////////////////////////////
//
//  FLOATING-POINT TYPES
//

typedef double real64_t;
typedef float real32_t;

typedef double float64_t;
typedef float float32_t;



////////////////////////////////////////////////////////////////////////////////
//  SN-2014-06-25 [[ FieldCoordinates ]] typedef moved here
//
//  COORDINATES
//
typedef float32_t coord_t;

////////////////////////////////////////////////////////////////////////////////
//
//  CHAR AND STRING TYPES
//

// The 'char_t' type is used to hold a native encoded char.
typedef unsigned char char_t;

// The 'byte_t' type is used to hold a char in a binary string
// (native).  This cannot be anything other than to be "unsigned char"
// because we require the "sizeof" C++ operator to return sizes in
// units of byte_t, and because we require it to be valid to cast to a
// "byte_t*" in order to examine the object representation of a value.
typedef unsigned char byte_t;

// Constants used to represent the minimum and maximum values of a byte_t.
// We require bytes to be 8 bits in size.
static_assert(CHAR_BIT == 8, "Byte size is not 8 bits");
#define BYTE_MIN (0)
#define BYTE_MAX (255)

// The 'codepoint_t' type is used to hold a single Unicode codepoint (20-bit
// value).
typedef uint32_t codepoint_t;

// Constant to be used to represent an invalid codepoint (e.g. "no
// further characters)
#define CODEPOINT_NONE UINT32_MAX

// Constants used to represent the minimum and maximum values of a codepoint_t.
#define CODEPOINT_MIN 0
#define CODEPOINT_MAX 0x10ffff

// The 'unichar_t' type is used to hold a UTF-16 codeunit.
#ifdef __WINDOWS__
typedef wchar_t unichar_t;
#else
typedef uint16_t unichar_t;
#endif

// Constants used to represent the minimum and maximum values of a unichar_t.
#define UNICHAR_MIN UINT16_MIN
#define UNICHAR_MAX UINT16_MAX

#ifdef __WINDOWS__
typedef wchar_t *BSTR;
#endif

#if defined(__HAS_CORE_FOUNDATION__)
typedef const void *CFTypeRef;
typedef const struct __CFBoolean *CFBooleanRef;
typedef const struct __CFNumber *CFNumberRef;
typedef const struct __CFString *CFStringRef;
typedef const struct __CFData *CFDataRef;
typedef const struct __CFArray *CFArrayRef;
typedef const struct __CFDictionary *CFDictionaryRef;
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  POINTER TYPES
//

#if defined(__cplusplus) /* C++ */
#   define nil nullptr

#else /* C */
#	if defined(__GCC__)
#		define nil __null
#	else
#		define nil ((void*)0)
#	endif

#endif

////////////////////////////////////////////////////////////////////////////////
//
//  STRUCTURE TYPES
//

struct OXTRange
{
	uindex_t offset;
	uindex_t length;
};

////////////////////////////////////////////////////////////////////////////////
//
//  VALUE TYPES
//

typedef void *OXTValueRef;
typedef struct __OXTTypeInfo *OXTTypeInfoRef;
typedef struct __OXTNull *OXTNullRef;
typedef struct __OXTBoolean *OXTBooleanRef;
typedef struct __OXTNumber *OXTNumberRef;
typedef struct __OXTString *OXTStringRef;
typedef struct __OXTName *OXTNameRef;
typedef struct __OXTData *OXTDataRef;
typedef struct __OXTArray *OXTArrayRef;
typedef struct __OXTHandler *OXTHandlerRef;
typedef struct __OXTList *OXTListRef;
typedef struct __OXTSet *OXTSetRef;
typedef struct __OXTRecord *OXTRecordRef;
typedef struct __OXTError *OXTErrorRef;
typedef struct __OXTStream *OXTStreamRef;
typedef struct __OXTProperList *OXTProperListRef;
typedef struct __OXTForeignValue *OXTForeignValueRef;
typedef struct __OXTJavaObject *OXTJavaObjectRef;
typedef struct __OXTObjcObject *OXTObjcObjectRef;

// Forward declaration
typedef struct __OXTLocale* OXTLocaleRef;

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  REQUIRED STANDARD INCLUDES
//

// Required so that MSVC's <math.h> defines non-standard mathematical constants
#define _USE_MATH_DEFINES

#include <foundation-stdlib.h>
#include <math.h>

////////////////////////////////////////////////////////////////////////////////
//
//  NEW AND DELETE OPERATORS
//

#ifdef __cplusplus
# include <new>
using std::nothrow;
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  NARROWING CONVERSIONS
//

#include <atomic>
#include <utility>
#include <type_traits>
#include <limits>

/* A searchable way to do narrowing casts of numeric values (e.g. from
 * uint32_t to uint8_t or from uindex_t to std::ptrdiff_t).  Use in
 * preference to a C-style cast or a raw static_cast.  Should be used
 * when you're totally certain that overflow/underflow has been
 * logically ruled out elsewhere. */
template <typename To, typename From>
inline constexpr To OXTNarrowCast(From p_from) noexcept
{
    return static_cast<To>(std::forward<From>(p_from));
}

/* Checked narrowing conversion of numeric values.  Use when there's a
 * possibility that the input value might not fit into the output
 * type, and you want to check.  Note that this is safe to use in
 * generic/template code; if To can represent all values of From, it
 * optimises to nothing.*/
template <typename To, typename From>
inline bool OXTNarrow(From p_from, To& r_result)
{
    To t_to = static_cast<To>(p_from);
    if (static_cast<From>(t_to) != p_from)
        return false;
    if ((std::is_signed<From>::value != std::is_signed<To>::value) &&
        ((t_to < To{}) != (p_from < From{})))
        return false;
    r_result = t_to;
    return true;
}

////////////////////////////////////////////////////////////////////////////////
//
//  MINIMUM FUNCTIONS
//

// TODO: re-write when we adopt C++11
template <class T, class U> inline T OXTMin(T a, U b) { return a < b ? a : T(b); }

////////////////////////////////////////////////////////////////////////////////
//
//  MAXIMUM FUNCTIONS
//

// TODO: re-write when we adopt C++11
template <class T, class U> inline T OXTMax(T a, U b) { return a > b ? a : T(b); }

////////////////////////////////////////////////////////////////////////////////
//
//  ABSOLUTE VALUE FUNCTIONS
//

// (In the unsigned type, as the lowest number has no positive one in its own.)
inline uint32_t OXTAbs(int32_t a) { return a < 0 ? 0 - uint32_t(a) : uint32_t(a); }
inline uint64_t OXTAbs(int64_t a) { return a < 0 ? 0 - uint64_t(a) : uint64_t(a); }
inline float OXTAbs(float a) { return fabsf(a); }
inline double OXTAbs(double a) { return fabs(a); }

////////////////////////////////////////////////////////////////////////////////
//
//  SIGN FUNCTIONS
//

template <class T> inline compare_t OXTSgn(T a) { return a < 0 ? -1 : (a > 0 ? 1 : 0); }

////////////////////////////////////////////////////////////////////////////////
//
//  COMPARE FUNCTIONS
//

template <typename T> inline compare_t OXTCompare(T a, T b) { return ((a < b) ? -1 : ((a > b) ? 1 : 0)); }

////////////////////////////////////////////////////////////////////////////////
//
//  COMPARE FUNCTIONS
//

template <typename T> inline bool OXTIsPowerOfTwo(T x) { return (x & (x - 1)) == 0; }

template <typename T, typename U, typename V>
inline T OXTClamp(T value, U min, V max) {
	return OXTMax(OXTMin(value, max), min);
}

////////////////////////////////////////////////////////////////////////////////
//
//  BYTE ORDER FUNCTIONS
//

enum OXTByteOrder
{
	kOXTByteOrderUnknown,
	kOXTByteOrderLittleEndian,
	kOXTByteOrderBigEndian,
};

#ifdef __LITTLE_ENDIAN__
const OXTByteOrder kOXTByteOrderHost = kOXTByteOrderLittleEndian;
#else
const OXTByteOrder kOXTByteOrderHost = kOXTByteOrderBigEndian;
#endif

constexpr OXTByteOrder OXTByteOrderGetCurrent(void)
{
	return kOXTByteOrderHost;
}

constexpr uint8_t OXTSwapInt(uint8_t x) { return x; }
constexpr int8_t OXTSwapInt(int8_t x) { return x; }

constexpr uint16_t OXTSwapInt(uint16_t x)
{
	return (uint16_t)(x >> 8) | (uint16_t)(x << 8);
}
constexpr int16_t OXTSwapInt(int16_t x) { return int16_t(OXTSwapInt(uint16_t(x))); }

constexpr uint32_t OXTSwapInt(uint32_t x)
{
	return (x >> 24) | ((x >> 8) & 0xff00) | ((x & 0xff00) << 8) | (x << 24);
}
constexpr int32_t OXTSwapInt(int32_t x) { return int32_t(OXTSwapInt(uint32_t(x))); }

constexpr uint64_t OXTSwapInt(uint64_t x)
{
	return (x >> 56) | ((x >> 40) & 0xff00) | ((x >> 24) & 0xff0000) | ((x >> 8) & 0xff000000) |
			((x & 0xff000000) << 8) | ((x & 0xff0000) << 24) | ((x & 0xff00) << 40) | (x << 56);
}
constexpr int64_t OXTSwapInt(int64_t x) { return int64_t(OXTSwapInt(uint64_t(x))); }

#ifdef __WINDOWS__
/* A unichar_t is a wchar_t there, a type of its own. Without this C++ takes the
 * form for 32 bits, and what is left when that comes back into 16 bits is zero. */
constexpr unichar_t OXTSwapInt(unichar_t x) { return unichar_t(OXTSwapInt(uint16_t(x))); }
#endif

constexpr uint16_t OXTSwapInt16(uint16_t x) { return OXTSwapInt(x); }
constexpr uint32_t OXTSwapInt32(uint32_t x) { return OXTSwapInt(x); }
constexpr uint64_t OXTSwapInt64(uint64_t x) { return OXTSwapInt(x); }

template <typename T>
constexpr T OXTSwapIntBigToHost(T x)
{
	return (kOXTByteOrderHost == kOXTByteOrderBigEndian) ? x : OXTSwapInt(x);
}
template <typename T>
constexpr T OXTSwapIntHostToBig(T x) { return OXTSwapIntBigToHost(x); }

template <typename T>
constexpr T OXTSwapIntNetworkToHost(T x) { return OXTSwapIntBigToHost(x); }
template <typename T>
constexpr T OXTSwapIntHostToNetwork(T x) { return OXTSwapIntHostToBig(x); }

template <typename T>
constexpr T OXTSwapIntLittleToHost(T x)
{
	return (kOXTByteOrderHost == kOXTByteOrderLittleEndian) ? x : OXTSwapInt(x);
}
template <typename T>
constexpr T OXTSwapIntHostToLittle(T x) { return OXTSwapIntLittleToHost(x); }

constexpr uint16_t OXTSwapInt16BigToHost(uint16_t x) {return OXTSwapIntBigToHost(x);}
constexpr uint32_t OXTSwapInt32BigToHost(uint32_t x) {return OXTSwapIntBigToHost(x);}
constexpr uint64_t OXTSwapInt64BigToHost(uint64_t x) {return OXTSwapIntBigToHost(x);}

constexpr uint16_t OXTSwapInt16HostToBig(uint16_t x) {return OXTSwapIntHostToBig(x);}
constexpr uint32_t OXTSwapInt32HostToBig(uint32_t x) {return OXTSwapIntHostToBig(x);}
constexpr uint64_t OXTSwapInt64HostToBig(uint64_t x) {return OXTSwapIntHostToBig(x);}

constexpr uint16_t OXTSwapInt16LittleToHost(uint16_t x) {return OXTSwapIntLittleToHost(x);}
constexpr uint32_t OXTSwapInt32LittleToHost(uint32_t x) {return OXTSwapIntLittleToHost(x);}
constexpr uint64_t OXTSwapInt64LittleToHost(uint64_t x) {return OXTSwapIntLittleToHost(x);}

constexpr uint16_t OXTSwapInt16HostToLittle(uint16_t x) {return OXTSwapIntHostToLittle(x);}
constexpr uint32_t OXTSwapInt32HostToLittle(uint32_t x) {return OXTSwapIntHostToLittle(x);}
constexpr uint64_t OXTSwapInt64HostToLittle(uint64_t x) {return OXTSwapIntHostToLittle(x);}

constexpr uint16_t OXTSwapInt16NetworkToHost(uint16_t x) {return OXTSwapIntNetworkToHost(x);}
constexpr uint32_t OXTSwapInt32NetworkToHost(uint32_t x) {return OXTSwapIntNetworkToHost(x);}
constexpr uint64_t OXTSwapInt64NetworkToHost(uint64_t x) {return OXTSwapIntNetworkToHost(x);}

constexpr uint16_t OXTSwapInt16HostToNetwork(uint16_t x) {return OXTSwapIntHostToNetwork(x);}
constexpr uint32_t OXTSwapInt32HostToNetwork(uint32_t x) {return OXTSwapIntHostToNetwork(x);}
constexpr uint64_t OXTSwapInt64HostToNetwork(uint64_t x) {return OXTSwapIntHostToNetwork(x);}

////////////////////////////////////////////////////////////////////////////////
//
//  RANGE FUNCTIONS
//

inline OXTRange OXTRangeMake(uindex_t p_offset, uindex_t p_length)
{
	OXTRange t_range;
	t_range . offset = p_offset;
	t_range . length = p_length;
	return t_range;
}

inline OXTRange OXTRangeMakeMinMax(uindex_t p_min, uindex_t p_max)
{
	if (p_min > p_max)
		return OXTRangeMake(p_max, 0);
	return OXTRangeMake(p_min, p_max - p_min);
}

inline OXTRange OXTRangeSetMinimum(const OXTRange &p_range, uindex_t p_min)
{
	return OXTRangeMakeMinMax(p_min, p_range.offset + p_range.length);
}

inline OXTRange OXTRangeSetMaximum(const OXTRange &p_range, uindex_t p_max)
{
	return OXTRangeMakeMinMax(p_range.offset, p_max);
}

inline OXTRange OXTRangeIncrementOffset(const OXTRange &p_range, uindex_t p_increment)
{
	return OXTRangeSetMinimum(p_range, p_range.offset + p_increment);
}

inline bool OXTRangeIsEqual(const OXTRange &p_left, const OXTRange &p_right)
{
	return p_left.offset == p_right.offset && p_left.length == p_right.length;
}

inline bool OXTRangeIsEmpty(const OXTRange &p_range)
{
	return p_range.length == 0;
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  STARTUP / SHUTDOWN HANDLING
//

bool OXTInitialize(void);
void OXTFinalize(void);

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  DEBUG HANDLING
//

#if defined(_DEBUG)
#	define DEBUG_LOG 1
#endif

#define OXTUnreachableReturn(x) { OXTUnreachable(); return x;}

// If we are using GCC or Clang, we can give the compiler the hint that the
// assertion functions do not return. This is particularly useful for Clang's
// static analysis feature.
#if defined(__GNUC__) || defined (__clang__) || defined (__llvm__)
#define ATTRIBUTE_NORETURN  __attribute__((__noreturn__))
#else
#define ATTRIBUTE_NORETURN
#endif

#if defined(DEBUG_LOG)

extern void __OXTAssert(const char *file, uint32_t line, const char *message) ATTRIBUTE_NORETURN;
#define OXTAssert(m_expr) (void)( (!!(m_expr)) || (__OXTAssert(__FILE__, __LINE__, #m_expr), 0) )

extern void __OXTLog(const char *file, uint32_t line, const char *format, ...);
#define OXTLog(...) __OXTLog(__FILE__, __LINE__, __VA_ARGS__)


extern void __OXTUnreachable(void) ATTRIBUTE_NORETURN;
#define OXTUnreachable() __OXTUnreachable();

#else

#ifdef __clang_analyzer__
// (it takes what is asserted for a fact: tools/ci/static_analysis.py)
#define OXTAssert(expr)  (void)( (!!(expr)) || (__builtin_trap(), 0) )
#else
#define OXTAssert(expr)  (void)(0 ? (expr) : 0)
#endif

// (What is logged is looked at by the compiler, but never worked out)
static inline void __OXTLogNothing(const char *format, ...) { (void)format; }

#define OXTLog(...) (void)(0 ? __OXTLogNothing(__VA_ARGS__) : (void)0)


#if defined(__clang__) || (defined(__GNUC__) && (__GNUC__ >  4 || (__GNUC__ == 4 && __GNUC_MINOR__ > 5)))

#define OXTUnreachable() __builtin_unreachable()

#else // Neither GCC >= 4.5 or Clang compiler

#define OXTUnreachable()

#endif

#endif

#define OXT_CONCAT(X,Y) OXT_CONCAT_(X,Y)
#define OXT_CONCAT_(X,Y) X ## Y

#if (__cplusplus >= 201103L)
#define OXTStaticAssert(expr) static_assert(expr, #expr)
#else
template<bool> struct __OXTStaticAssert;
template<> struct __OXTStaticAssert<true> { };
#define OXTStaticAssert(expr)																						\
enum { OXT_CONCAT(__OXTSA_,__LINE__) = sizeof(__OXTStaticAssert<expr>) }
#endif

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  REAL NUMBERS MADE INTEGERS
//
// OXT-Beyond: a cast cuts off the fraction. What it gives when the number does not fit in
// the integer (or is no number) is left open by C++, so a compiler may take it that this
// never is. But a script can use any number ("repeat 3000000000 times"), and so can a file, and
// then the processor's answer is what comes of it: Intel's gives the smallest integer, here not
// once, and the others the nearest (or 0 for what is no number). Scripts were written with either,
// so each system gives what it always gave, also where the processor has no instruction for it, and
// it was the compiler that chose (test_core.cpp in libfoundation/test compares it with the cast).
// (A place in a text has 64 bits, as too far was wrong there: EvalExprAsPlace in exec-context.h.)
//

// An integer that the processor knows
template <typename Word> inline Word __OXTRealToWord(real64_t p_real)
{
	const Word t_least = (std::numeric_limits<Word>::min)(), t_most = (std::numeric_limits<Word>::max)();

	// (The most that there is can have more bits than a real number. The one after it has one.)
	if (p_real >= (real64_t)t_least && p_real < 2.0 * (real64_t)(t_most / 2 + 1))
		return (Word)p_real;

#if defined(__i386__) || defined(__X86_64__)
	if constexpr (std::is_signed<Word>::value)
		return t_least;
#if defined(__i386__) && defined(__clang__)
	// (Android: without a sign it is made of two integers of as many bits that have one)
	else if constexpr (sizeof(Word) == sizeof(int32_t))
		return p_real < 0.0 && p_real > -2147483649.0 ? (Word)(int32_t)p_real : t_most / 2 + 1;
	else if (!(p_real < 18446744073709551616.0))
		return 0;
#elif defined(__GNUC__) && !defined(__clang__)
	// (Linux)
	else if (p_real >= 18446744073709551616.0)
		return 0;
#endif
	// Without a sign it has the last bits of one of 64 bits, which has one
	else
		return (Word)__OXTRealToWord<int64_t>(p_real);
#else
#if defined(__ARM__)
	// (Old Android phones: 64 bits are made without a sign, which comes last)
	if constexpr (std::is_same<Word, int64_t>::value)
	{
		const uint64_t t_size = __OXTRealToWord<uint64_t>(p_real < 0.0 ? -p_real : p_real);
		return (Word)(p_real < 0.0 ? 0 - t_size : t_size);
	}
#endif
	if (p_real != p_real)
		return 0;
	return p_real < 0.0 ? t_least : t_most;
#endif
}

template <typename Integer, typename Real> inline Integer OXTRealToInteger(Real p_real)
{
	static_assert(std::is_integral<Integer>::value && std::is_floating_point<Real>::value, "this makes integers of real numbers");

#if defined(__i386__) && defined(__GNUC__) && !defined(__SSE2_MATH__)
	// 32-bit Linux still casts. An older part of the processor does this there, which counts
	// with more bits than a number is kept in: what is done in between can make 14 of what
	// was 15. (Its answer is the smallest integer, also of those of 16 bits.)
	return (Integer)p_real;
#else
	// A smaller integer has the last bits of one that the processor knows. Linux on ARM, old
	// Android phones and the web make one without a sign as easily as one that has it.
#if defined(__i386__) || defined(__X86_64__) || (defined(__ARM64__) && defined(__clang__))
	typedef int32_t Known;
#else
	typedef typename std::conditional<std::is_signed<Integer>::value, int32_t, uint32_t>::type Known;
#endif
	typedef typename std::conditional<(sizeof(Integer) < sizeof(int32_t)), Known, Integer>::type Word;
	return (Integer)__OXTRealToWord<Word>(p_real);
#endif
}

extern "C" {
    
////////////////////////////////////////////////////////////////////////////////
//
//  BYTE-WISE OPERATIONS
//
// OXT-Beyond: no bytes are at no address, so each of these does nothing when size is 0.
// The C library's functions may not be given a null pointer even then, and a compiler
// takes a pointer that they were given for one that is never null from there on.
//

// Clear the given block of memory to all 0's.
inline void OXTMemoryClear(void *dst, size_t size) { if (size != 0) memset(dst, 0, size); }

// Clear the given block of memory to all 0's, ensuring that the
// compiler never optimises it out.  Use this when clearing sensitive
// data from memory.
OXT_DLLEXPORT void OXTMemoryClearSecure(byte_t* dst, size_t size);

// Copy size bytes from src to dst, the blocks must not overlap.
inline void OXTMemoryCopy(void *dst, const void *src, size_t size) { if (size != 0) memcpy(dst, src, size); }

// Move size bytes from src to dst, the blocks may overlap.
inline void OXTMemoryMove(void *dst, const void *src, size_t size) { if (size != 0) memmove(dst, src, size); }

// Compare size bytes from left and right, returning true if they are all equal.
inline bool OXTMemoryEqual(const void *left, const void *right, size_t size) { return size == 0 || memcmp(left, right, size) == 0; }

// Compare size bytes from left and right. The return value is < 0, == 0 or > 0
// depending on whether left < right, left == right or left > right when
// compared using byte-wise lexicographic ordering.
inline compare_t OXTMemoryCompare(const void *left, const void *right, size_t size) { return size == 0 ? 0 : memcmp(left, right, size); }

//////////

}

// Clear the memory of the given structure to all 0's
template <typename T> void inline OXTMemoryClear(T&p_struct)
{
	OXTMemoryClear(&p_struct, sizeof(T));
}

// Securely clear the memory of the given structure to all 0's
template <typename T>
void inline OXTMemoryClearSecure(T& p_struct)
{
    OXTMemoryClearSecure(reinterpret_cast<byte_t*>(&p_struct),
                        sizeof(p_struct));
}

// Re-initialise an object to its default-constructed state
template <typename T> void inline OXTMemoryReinit(T& p_object)
{
    // Run the destructor then default constructor
    p_object.~T();
    new (&p_object) T();
}

// OXT-Beyond: whether a tool watches what the program does with its memory:
// valgrind's memcheck, or AddressSanitizer in a program that was built with
// it. Such a tool sees a use of a freed block only when the block was given
// back to the system. So what keeps freed blocks for the next ones of their
// kind (the pools of values, the engine's frames) keeps none when this is
// true.
bool OXTMemoryIsWatched(void);

////////////////////////////////////////////////////////////////////////////////
//
//  WHEN THERE IS NO MEMORY LEFT
//
//  (docs/development/memory-and-failures.md says more)
//
//  A function that needs memory returns false, or nil, if there is none for it. Who calls
//  it looks at that, in one of these ways:
//
//  * It does something about it. That is what a block of any size takes that depends on
//    what a script or a file holds: more can be asked for than there is.
//
//        if (!OXTStringMutableCopy(p_text, &t_text))
//            return false;
//
//  * It is something small, and can fail for no other reason. Then there is nothing
//    that could be done about it, and the program ends with a message there, not
//    somewhere else with a crash.
//
//        OXTMust(OXTStringCreateMutable(0, &t_text));
//
//    That hardly ever happens: a small block that there is no memory for gets it from a
//    reserve, and a script is told of the shortage after its statement (the engine's
//    nomemory.h).
//
//  * It is one of many small things, and a script or a file decides how many: the lines of
//    a text. All of them together can be more than the reserve. So the loop that makes them
//    asks before each, and stops when there is no more room:
//
//        if (!OXTMemoryHasRoom())
//            return false;
//
//    And what can't stop halfway asks before it begins, with OXTMemoryHasRoomFor.

// A block of up to this many bytes is a small one, and gets memory from the reserve
static const size_t kOXTMemorySmallBlock = 65536;

// There is no memory left and the program can't go on without it: it ends, with a message
extern "C" { [[noreturn]] OXT_DLLEXPORT void OXTMemoryNoneLeft(void); }

// For what has to be there, is small, and can only fail for want of memory
inline void OXTMust(bool p_is_done)
{
	if (!p_is_done)
		OXTMemoryNoneLeft();
}

// Whether there was no memory for something since the last time that OXTMemoryRecover
// found all well
extern std::atomic<bool> __OXTMemoryHasFailed;
inline bool OXTMemoryHasFailed(void)
{
	return __OXTMemoryHasFailed.load(std::memory_order_relaxed);
}

// Puts a reserve back in the place of one that is used up. False if there is still no
// memory for that
bool OXTMemoryRecover(void);

// Whether a loop can go on that makes small things. Once the reserve is in use, there has to be a
// quarter of it at least: for the next of them, and for all that is to do after the loop. If not,
// this has failed as any other step that there is no memory for
OXT_DLLEXPORT bool __OXTMemoryHasRoom(void);
inline bool OXTMemoryHasRoom(void)
{
	return !OXTMemoryHasFailed() || __OXTMemoryHasRoom();
}

// Whether there is memory now for many small things that take so many bytes together. If one of
// them is large, p_largest is its size
OXT_DLLEXPORT bool OXTMemoryHasRoomFor(size_t p_size, size_t p_largest = 0);

extern "C" {

////////////////////////////////////////////////////////////////////////////////
//
//  RESIZABLE BLOCK ALLOCATION (UNINITIALIZED)
//

// This method returns an unitialized block of memory of the given size in
// block. An error is raised if allocation fails.
OXT_DLLEXPORT bool OXTMemoryAllocate(size_t size, void*& r_block);

// This method returns an block of memory containing the same contents as the
// provided one.
OXT_DLLEXPORT bool OXTMemoryAllocateCopy(const void *block, size_t size, void*& r_new_block);

// This method reallocates a block of memory allocated using OXTMemoryAllocate.
// Any new space allocated is uninitialized. The new pointer to the block is
// returned. Note that the block may move regardless of new size. If the input
// block is nil, it is treated as an allocate call.
OXT_DLLEXPORT bool OXTMemoryReallocate(void *block, size_t new_size, void*& r_new_block);

// This method deallocates a block of memory allocated using OXTMemoryAllocate,
// or subsequently reallocated using OXTMemoryReallocate. The block passed in
// may be nil.
OXT_DLLEXPORT void OXTMemoryDeallocate(void *block);

//////////

}
    
template<typename T> bool OXTMemoryAllocate(size_t p_size, T*& r_block)
{
	void *t_block;
	if (OXTMemoryAllocate(p_size, t_block))
	{
		r_block = static_cast<T *>(t_block);
		return true;
	}
	return false;
}

template<typename T> bool OXTMemoryAllocateCopy(const T *p_block, size_t p_block_size, T*& r_block)
{
	void *t_block;
	if (OXTMemoryAllocateCopy(p_block, p_block_size, t_block))
	{
		r_block = static_cast<T *>(t_block);
		return true;
	}
	return false;
}

template<typename T> bool OXTMemoryReallocate(T *p_block, size_t p_new_size, T*& r_new_block)
{
	void *t_new_block;
	if (OXTMemoryReallocate(p_block, p_new_size, t_new_block))
	{
		r_new_block = static_cast<T *>(t_new_block);
		return true;
	}
	return false;
}

template<typename T> void OXTMemoryDeallocate(T* p_block) {
    OXTMemoryDeallocate (static_cast<void*>(p_block));
}

extern "C" {
    
////////////////////////////////////////////////////////////////////////////////
//
//  FIXED-SIZE RECORD ALLOCATION (INITIALIZED)
//

// This method allocates a fixed size record, and initializes its bytes to
// zero. An error is raised if allocation fails.
//
// Note that a block allocated with New must be freed with Delete.
OXT_DLLEXPORT bool OXTMemoryNew(size_t size, void*& r_record);

// This method deletes a fixed size record that was allocated with OXTMemoryNew.
OXT_DLLEXPORT void OXTMemoryDelete(void *p_record);

//////////

// SN-2014-06-19 [[ Bug 12651 ]] back key can not work, and it crush
// The placement new is needed in OXTMemorytNew
// to properly allocate the classes in OXTMessageEvent::create

}

template<typename T> bool OXTMemoryNew(T*& r_record)
{
	void *t_record;
	if (OXTMemoryNew(sizeof(T), t_record))
	{
        r_record = new (t_record) T;
		return true;
	}
	return false;
}

template<typename T> void OXTMemoryDelete(T* p_record)
{
	OXTMemoryDelete(static_cast<void *>(p_record));
}

// Allocates a block of memory for an object and default-constructs it
// (basically, ::operator new)
template <typename T>
bool OXTMemoryCreate(T*& r_object)
{
    // Allocate the memory then default-construct
    if (!OXTMemoryNew(r_object))
        return false;
    
    new (r_object) T();
    return true;
}

// De-allocates a block of memory after running the object's destructor
// (basically, ::operator delete).
template <typename T>
void OXTMemoryDestroy(T* p_object)
{
    // Run the object's destructor then delete it
    p_object->~T();
    OXTMemoryDelete(p_object);
}

////////////////////////////////////////////////////////////////////////////////
//
//  RESIZEABLE ARRAY ALLOCATION (INITIALIZED)
//

// This method allocates a resizable array of elements of the given size. All
// the bytes in the returned array are set to zero. An error is raised if
// allocation fails.
//
// Note that a block allocated with NewArray must be freed with DeleteArray.
bool OXTMemoryNewArray(uindex_t count, size_t size, void*& r_array, uindex_t& r_count);
bool OXTMemoryNewArray(uindex_t count, size_t size, void*& r_array);

// This method resizes an array, initializing any new bytes allocated to 0. If
// x_array is nil then it is treated as a NewArray call.
//
// Note that a block (re-)allocated with ResizeArray must be freed with DeleteArray.
bool OXTMemoryResizeArray(uindex_t new_count, size_t size, void*& x_array, uindex_t& x_count);

// OXT-Beyond: Make an array longer that is filled bit by bit. As ResizeArray,
// but an array that gets longer again gets room for half as many elements more
// than it has, so that it isn't copied for each one that is added.
// x_room belongs to the array as x_count does: it is the number of elements
// that there is room for, or 0 when nobody knows, as for an array that is new
// or was changed by anything else. The elements behind the last one are zero.
bool OXTMemoryExtendArray(uindex_t new_count, size_t size, void*& x_array, uindex_t& x_count, uindex_t& x_room);

// This method deallocates an array that was allocated or reallocated using the
// previous two methods.
void OXTMemoryDeleteArray(void *array);

/////////

template<typename T> bool OXTMemoryNewArray(uindex_t p_count, T*& r_array, uindex_t& r_count)
{
	void *t_array;
	if (OXTMemoryNewArray(p_count, sizeof(T), t_array, r_count))
		return r_array = static_cast<T *>(t_array), true;
	return false;
}

template<typename T> bool OXTMemoryNewArray(uindex_t p_count, T*& r_array)
{
	void *t_array;
	if (OXTMemoryNewArray(p_count, sizeof(T), t_array))
		return r_array = static_cast<T *>(t_array), true;
	return false;
}

template<typename T> inline bool OXTMemoryResizeArray(uindex_t p_new_count, T*& x_array, uindex_t& x_count)
{
	void *t_array;
	t_array = x_array;
	if (OXTMemoryResizeArray(p_new_count, sizeof(T), t_array, x_count))
	{
		x_array = static_cast<T *>(t_array);
		return true;
	}
	return false;
}

template<typename T> inline bool OXTMemoryExtendArray(uindex_t p_new_count, T*& x_array, uindex_t& x_count, uindex_t& x_room)
{
	void *t_array;
	t_array = x_array;
	if (OXTMemoryExtendArray(p_new_count, sizeof(T), t_array, x_count, x_room))
	{
		x_array = static_cast<T *>(t_array);
		return true;
	}
	return false;
}

template <typename T>
bool OXTMemoryResizeArrayInit(uindex_t p_new_count, T*& x_array, uindex_t& x_count)
{
    // Capture the current count before resizing
    uindex_t t_current_count = x_count;
    if (OXTMemoryResizeArray(p_new_count, x_array, x_count))
    {
        // Default construct any new elements that were allocated
        for (uindex_t i = t_current_count; i < p_new_count; i++)
            new (&x_array[i]) T();
        return true;
    }
    
    return false;
}

template<typename T> void OXTMemoryDeleteArray(T* p_array)
{
	OXTMemoryDeleteArray(static_cast<void *>(p_array));
}

// Array deleter that runs the destructor for each element
template <typename T>
void OXTMemoryDeleteArray(T* p_array, uindex_t N)
{
    // Run the destructor for each of the elements
    for (size_t i = 0; i < N; i++)
        p_array[i].~T();
    
    // Destroy the array
    OXTMemoryDeleteArray(p_array);
}

extern "C" {

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  HASHING UTILITIES
//

// CAVEAT: The values returned by any Hash function are not guaranteed to remain
//   the same from version to version. In particular, never serialize a hash
//   value - recompute on unserialization of the object.

// Return a hash for the given bool.
OXT_DLLEXPORT hash_t OXTHashBool(bool);

// Return a hash for the given integer.
OXT_DLLEXPORT hash_t OXTHashInteger(integer_t);
OXT_DLLEXPORT hash_t OXTHashUInteger(uinteger_t);
OXT_DLLEXPORT hash_t OXTHashSize(ssize_t);
OXT_DLLEXPORT hash_t OXTHashUSize(size_t);
OXT_DLLEXPORT hash_t OXTHashInt64(int64_t);
OXT_DLLEXPORT hash_t OXTHashUInt64(uint64_t);

// Return a hash value for the given double - note that (hopefully!) hashing
// an integer stored as a double will be the same as hashing the integer.
OXT_DLLEXPORT hash_t OXTHashDouble(double d);

// Returns a hash value for the given pointer.
OXT_DLLEXPORT hash_t OXTHashPointer(const void *p);

// Returns a hash value for the given sequence of bytes.
OXT_DLLEXPORT hash_t OXTHashBytes(const void *bytes, size_t byte_count);

// Returns a hash value for the given sequence of bytes, continuing a previous
// hashing sequence (byte_count should be a multiple of 4).
OXT_DLLEXPORT hash_t OXTHashBytesStream(hash_t previous, const void *bytes, size_t byte_count);

// Returns a hash value for the given sequence of native chars. The chars are
// folded before being processed.
OXT_DLLEXPORT hash_t OXTHashNativeChars(const char_t *chars,
                                      size_t char_count);

// Returns a hash value for the given sequence of code units. The chars are
// normalized and folded before being processed.
OXT_DLLEXPORT hash_t OXTHashChars(const unichar_t *chars,
                                size_t char_count);

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////
//
//  VALUE DEFINITIONS
//

typedef uint32_t OXTValueTypeCode;
enum
{
	kOXTValueTypeCodeNull,
	kOXTValueTypeCodeBoolean,
	kOXTValueTypeCodeNumber,
	kOXTValueTypeCodeName,
	kOXTValueTypeCodeString,
    kOXTValueTypeCodeData,
	kOXTValueTypeCodeArray,
	kOXTValueTypeCodeList,
	kOXTValueTypeCodeSet,
    kOXTValueTypeCodeProperList,
	kOXTValueTypeCodeCustom,
	kOXTValueTypeCodeRecord,
	kOXTValueTypeCodeHandler,
	kOXTValueTypeCodeTypeInfo,
    kOXTValueTypeCodeError,
    kOXTValueTypeCodeForeignValue,
};

enum
{
	kOXTValueCustomHeaderSize = sizeof(uint32_t) + sizeof(uint32_t) + sizeof(uintptr_t)
};

/* If you add a new function pointer to this structure, don't forget
 * to add a default implementation of the function to
 * foundation-custom.cpp */
struct OXTValueCustomCallbacks
{
	bool is_singleton : 1;
	void (*destroy)(OXTValueRef value);
	bool (*copy)(OXTValueRef value, bool release, OXTValueRef& r_value);
	bool (*equal)(OXTValueRef value, OXTValueRef other_value);
	hash_t (*hash)(OXTValueRef value);
	bool (*describe)(OXTValueRef value, OXTStringRef& r_desc);
    
    bool (*is_mutable)(OXTValueRef value);
    bool (*mutable_copy)(OXTValueRef, bool release, OXTValueRef& r_value);
};

// Create a custom value with the given callbacks.
OXT_DLLEXPORT bool OXTValueCreateCustom(OXTTypeInfoRef typeinfo, size_t extra_bytes, OXTValueRef& r_value);

// Fetch the typecode of the given value.
OXT_DLLEXPORT OXTValueTypeCode OXTValueGetTypeCode(OXTValueRef value);

// Fetch the typeinfo of the given value.
OXT_DLLEXPORT OXTTypeInfoRef OXTValueGetTypeInfo(OXTValueRef value);

// Fetch the retain count.
OXT_DLLEXPORT uindex_t OXTValueGetRetainCount(OXTValueRef value);

// This only works for custom valuerefs at the moment!
OXT_DLLEXPORT bool OXTValueIsMutable(OXTValueRef value);

OXT_DLLEXPORT bool OXTValueIsEmpty(OXTValueRef value);
OXT_DLLEXPORT bool OXTValueIsArray(OXTValueRef value);

// Reduce the reference count of the given value by one, destroying the value
// if it reaches 0. Note that (for convience) 'value' can be nil, it which case
// the call has no effect.
OXT_DLLEXPORT void OXTValueRelease(OXTValueRef value);

// Increment the reference count of the given value by one.
OXT_DLLEXPORT OXTValueRef OXTValueRetain(OXTValueRef value);

// Copies the given value ensuring the resulting value is immutable (which is
// why it can fail).
OXT_DLLEXPORT bool OXTValueCopy(OXTValueRef value, OXTValueRef& r_immutable_copy);
OXT_DLLEXPORT bool OXTValueCopyAndRelease(OXTValueRef value, OXTValueRef& r_immutable_copy);

// Copies the given value as a mutable value - only works for custom valuerefs at the moment.
OXT_DLLEXPORT bool OXTValueMutableCopy(OXTValueRef value, OXTValueRef& r_immutable_copy);
OXT_DLLEXPORT bool OXTValueMutableCopyAndRelease(OXTValueRef value, OXTValueRef& r_immutable_copy);

// Compares the two values in an exact fashion and returns true if they are
// equal. If the values are of different types, then they are not equal;
// otherwise comparison is as follows:
//   - null: the null object is a singleton and so two null values will
//     always be equal.
//   - boolean: the 'true' and 'false' objects are singletons and equal
//     to themselves but not each other.
//   - number: the two numbers must have exactly the same value (bit-wise).
//     A real is only equal to an integer if it has no fractional part
//     (i.e. no rounding is done).
//   - string: the two strings are equal iff they are of the same length and
//     comprise identical codepoint sequences (as unicode strings).
//   - array: the two arrays are equal iff they have the same keys and the
//     values of each corresponding keys are equal.
OXT_DLLEXPORT bool OXTValueIsEqualTo(OXTValueRef value, OXTValueRef other_value);

// Returns a hash value for the (exact) content of the value - in particular
// no folding is done for strings or names. Note that if the hash of two values
// is equal it does not mean the values are equal; although the converse is true
// (by definition of IsEqualTo).
OXT_DLLEXPORT hash_t OXTValueHash(OXTValueRef value);

// Returns a string description of the given value suitable for display and
// debugging (although not necessarily for general string formatting).
OXT_DLLEXPORT bool OXTValueCopyDescription(OXTValueRef value, OXTStringRef& r_desc);

// Returns true if pointer comparison is for the value is enough to determine
// equality. This is always true of booleans, nulls and names; other values
// must be interred first.
OXT_DLLEXPORT bool OXTValueIsUnique(OXTValueRef value);

// Inter the given value returning a new (immutable) value. Any two values that
// are equal as defined by IsEqualTo will inter to the same object. i.e. For
// interred values ref equivalence (i.e. comparing the pointers) is equivalent
// to IsEqualTo.
//
// Note that for singleton objects (nulls, booleans and names) interring just
// bumps the reference count and returns the same value as they already satisfy
//   x == y iff IsEqualTo(x, y)
//
OXT_DLLEXPORT bool OXTValueInter(OXTValueRef value, OXTValueRef& r_unique_value);

// As the 'Inter' method except that 'value' will be released. This allows
// optimization in some cases as the original value can be (potentially) reused
// to build the unique one (cutting down on copying).
//
OXT_DLLEXPORT bool OXTValueInterAndRelease(OXTValueRef value, OXTValueRef& r_unique_value);

// Fetch the 'extra bytes' field for the given custom value.
inline void *OXTValueGetExtraBytesPtr(OXTValueRef value) { return ((uint8_t *)value) + kOXTValueCustomHeaderSize; }

#if defined(_DEBUG)
// Emit a debug log message containing the description of the value
OXT_DLLEXPORT void OXTValueLog(OXTValueRef);
#endif
    
#if defined(__HAS_CORE_FOUNDATION__)
OXT_DLLEXPORT bool OXTValueCreateWithCFTypeRef(CFTypeRef p_cf_value, bool p_use_lists, OXTValueRef& r_cf_value);
OXT_DLLEXPORT bool OXTValueConvertToCFTypeRef(OXTValueRef p_value, bool p_use_lists, CFTypeRef& r_cf_value);
#endif
    
//////////

}

template<typename T> inline T OXTValueRetain(T value)
{
	return (T)OXTValueRetain((OXTValueRef)value);
}

// Utility function for assigning to OXTValueRef vars.
template<typename T> inline void OXTValueAssign(T& dst, T src)
{
	if (src == dst)
		return;

	OXTValueRetain(src);
	OXTValueRelease(dst);
	dst = src;
}

// Utility function for assigning to OXTValueRef vars.
template<typename T> inline void OXTValueAssignAndRelease(T& dst, T src)
{
	if (src == dst)
		return;

	OXTValueRelease(dst);
	dst = src;
}

template<typename T> inline bool OXTValueInter(T value, T& r_value)
{
	OXTValueRef t_unique_value;
	if (OXTValueInter(value, t_unique_value))
		return r_value = (T)t_unique_value, true;
	return false;
}

template<typename T> inline bool OXTValueInterAndRelease(T value, T& r_value)
{
	OXTValueRef t_unique_value;
	if (OXTValueInterAndRelease(value, t_unique_value))
		return r_value = (T)t_unique_value, true;
	return false;
}

template<typename T> inline bool OXTValueCreateCustom(OXTTypeInfoRef type, size_t p_extra_bytes, T& r_value)
{
	OXTValueRef t_value;
	if (OXTValueCreateCustom(type, p_extra_bytes, t_value))
		return r_value = (T)t_value, true;
	return false;
}

extern "C" {

////////////////////////////////////////////////////////////////////////////////
//
//  TYPE (META) DEFINITIONS
//

// A TypeInfoRef is a description of a type. TypeInfo's are uniqued objects with
// equality of typeinfo's defined by the typeinfo's kind. Once created, typeinfo's
// are equal iff their pointers are equal. (Note equal is not the same as conformance!)

// The 'any' type is essentially a union of all typeinfos.
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTAnyTypeInfo;

OXT_DLLEXPORT OXTTypeInfoRef OXTAnyTypeInfo(void) ATTRIBUTE_PURE;

// These are typeinfos for all the 'builtin' valueref types.
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTNullTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTBooleanTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTNumberTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTStringTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTNameTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTDataTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTArrayTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSetTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTListTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTProperListTypeInfo;

OXT_DLLEXPORT OXTTypeInfoRef OXTNullTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTBooleanTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTNumberTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTStringTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTNameTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTDataTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTArrayTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTSetTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTListTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTProperListTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTBoolTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignBoolTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUInt8TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSInt8TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUInt16TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSInt16TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUInt32TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSInt32TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUInt64TypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSInt64TypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUInt8TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSInt8TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUInt16TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSInt16TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUInt32TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSInt32TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUInt64TypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSInt64TypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTFloatTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTDoubleTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignFloatTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignDoubleTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTPointerTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignPointerTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUIntSizeTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSIntSizeTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUIntSizeTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSIntSizeTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUIntPtrTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSIntPtrTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUIntPtrTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSIntPtrTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTNaturalUIntTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTNaturalSIntTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTNaturalFloatTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignNaturalUIntTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignNaturalSIntTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignNaturalFloatTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCBoolTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCBoolTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCCharTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCUCharTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCSCharTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCUShortTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCSShortTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCUIntTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCSIntTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCULongTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCSLongTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCULongLongTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTCSLongLongTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCCharTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCUCharTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCSCharTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCUShortTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCSShortTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCUIntTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCSIntTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCULongTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCSLongTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCULongLongTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignCSLongLongTypeInfo(void) ATTRIBUTE_PURE;

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUIntTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTSIntTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignUIntTypeInfo(void) ATTRIBUTE_PURE;
OXT_DLLEXPORT OXTTypeInfoRef OXTForeignSIntTypeInfo(void) ATTRIBUTE_PURE;

//////////

// Returns true if the typeinfo is an alias.
OXT_DLLEXPORT bool OXTTypeInfoIsAlias(OXTTypeInfoRef typeinfo);

// Returns true if the typeinfo is a name.
OXT_DLLEXPORT bool OXTTypeInfoIsNamed(OXTTypeInfoRef typeinfo);

// Returns true if the typeinfo is an optional typeinfo.
OXT_DLLEXPORT bool OXTTypeInfoIsOptional(OXTTypeInfoRef typeinfo);

// Returns true if the typeinfo is of record type.
OXT_DLLEXPORT bool OXTTypeInfoIsRecord(OXTTypeInfoRef typeinfo);

// Returns true if the typeinfo is of handler type.
OXT_DLLEXPORT bool OXTTypeInfoIsHandler(OXTTypeInfoRef typeinfo);

// Returns true if the typeinfo is of error type.
OXT_DLLEXPORT bool OXTTypeInfoIsError(OXTTypeInfoRef typeinfo);

// Returns true if the typeinfo is of foreign type.
OXT_DLLEXPORT bool OXTTypeInfoIsForeign(OXTTypeInfoRef typeinfo);
    
// Returns true if the typeinfo is of custom type.
OXT_DLLEXPORT bool OXTTypeInfoIsCustom(OXTTypeInfoRef typeinfo);

// Returns the default value for the given type if it has one, otherwise nil.
OXT_DLLEXPORT OXTValueRef OXTTypeInfoGetDefault(OXTTypeInfoRef typeinfo);
    
// Typeinfo's form a chain with elements in the chain potentially providing critical
// information about the specified type. This structure describes the represented
// type, after a typeinfo chain has been suitably processed.
struct OXTResolvedTypeInfo
{
    bool is_optional : 1;
    // (This is nil if the type has no name)
    OXTTypeInfoRef named_type;
    OXTTypeInfoRef type;
    
    // The type to give to a value of it: the named one, if there is one.
    OXTTypeInfoRef GetTypeForValue(void) const
    {
        return named_type != nil ? named_type : type;
    }
};

// Resolves the given typeinfo to the base typeinfo (either a bound named typeinfo,
// or an anonymous non-meta typeinfo) if possible, and indicates if it is optional.
OXT_DLLEXPORT bool OXTTypeInfoResolve(OXTTypeInfoRef typeinfo, OXTResolvedTypeInfo& r_resolution);

// Returns true if the source typeinfo can be assigned to a slot with the target
// typeinfo. It is assumed that 'source' is a concrete typeinfo (one which has
// come from an actual value - in particular this means it will not be optional).
// It is further assumed that target is resolvable (i.e. if named, it has a binding).
//
// Conformance follows the following rules in order:
//   - if source is undefined (kOXTNullTypeInfo), then target must be optional.
//   - if source is of foreign type, then target must either be the source's bridge
//     type, the source type, or one of the source's supertypes.
//   - if target is of foreign type, then source must be target's bridge type.
//   - if source is of record type, then target must be the same type or one of source's
//     supertypes.
//   - if source is builtin then target must be the same builtin type.
//
OXT_DLLEXPORT bool OXTTypeInfoConforms(OXTTypeInfoRef source, OXTTypeInfoRef target);

OXT_DLLEXPORT bool OXTResolvedTypeInfoConforms(const OXTResolvedTypeInfo& source, const OXTResolvedTypeInfo& target);

//////////

// Creates a typeinfo for one of the builtin typecodes.
OXT_DLLEXPORT bool OXTBuiltinTypeInfoCreate(OXTValueTypeCode typecode, OXTTypeInfoRef& r_target);

//////////

enum OXTForeignPrimitiveType : uint8_t
{
    kOXTForeignPrimitiveTypeVoid,
    kOXTForeignPrimitiveTypeBool,
    kOXTForeignPrimitiveTypeUInt8,
    kOXTForeignPrimitiveTypeSInt8,
    kOXTForeignPrimitiveTypeUInt16,
    kOXTForeignPrimitiveTypeSInt16,
    kOXTForeignPrimitiveTypeUInt32,
    kOXTForeignPrimitiveTypeSInt32,
    kOXTForeignPrimitiveTypeUInt64,
    kOXTForeignPrimitiveTypeSInt64,
    kOXTForeignPrimitiveTypeFloat32,
    kOXTForeignPrimitiveTypeFloat64,
    kOXTForeignPrimitiveTypePointer,
};

struct OXTForeignTypeDescriptor
{
    size_t size;
    OXTTypeInfoRef basetype;
    OXTTypeInfoRef bridgetype;
    OXTForeignPrimitiveType *layout;
    uindex_t layout_size;
    bool (*initialize)(void *contents);
    void (*finalize)(void *contents);
    bool (*defined)(void *contents);
    bool (*move)(const OXTForeignTypeDescriptor* desc, void *source, void *target);
    bool (*copy)(const OXTForeignTypeDescriptor* desc, void *source, void *target);
    bool (*equal)(const OXTForeignTypeDescriptor* desc, void *left, void *right, bool& r_equal);
    bool (*hash)(const OXTForeignTypeDescriptor* desc, void *contents, hash_t& r_hash);
    bool (*doimport)(const OXTForeignTypeDescriptor* desc, void *contents, bool release, OXTValueRef& r_value);
    bool (*doexport)(const OXTForeignTypeDescriptor* desc, OXTValueRef value, bool release, void *contents);
	bool (*describe)(const OXTForeignTypeDescriptor* desc, void *contents, OXTStringRef & r_desc);
    
    /* The promotedtype typeinfo is the type to which this type must be promoted
     * when passed through variadic parameters. The 'promote' method does the
     * promotion. */
    OXTTypeInfoRef promotedtype;
    /* Promote the value in contents as necessary. The slot ptr must be big enough
     * to hold the promotedtype. */
    void (*promote)(void *contents);
};

OXT_DLLEXPORT bool OXTForeignTypeInfoCreate(const OXTForeignTypeDescriptor *descriptor, OXTTypeInfoRef& r_typeinfo);

OXT_DLLEXPORT const OXTForeignTypeDescriptor *OXTForeignTypeInfoGetDescriptor(OXTTypeInfoRef typeinfo);
OXT_DLLEXPORT void *OXTForeignTypeInfoGetLayoutType(OXTTypeInfoRef typeinfo);

//////////

// Creates a type which is alias for another type.
OXT_DLLEXPORT bool OXTAliasTypeInfoCreate(OXTNameRef name, OXTTypeInfoRef target, OXTTypeInfoRef& r_alias_typeinfo);

// Returnts the name of the alias.
OXT_DLLEXPORT OXTNameRef OXTAliasTypeInfoGetName(OXTTypeInfoRef typeinfo);

// Returns the target typeinfo.
OXT_DLLEXPORT OXTTypeInfoRef OXTAliasTypeInfoGetTarget(OXTTypeInfoRef typeinfo);

//////////

// Creates a type which refers to a named type. Named types are resolved by binding
// them to another type. It is an error to bind a bound named type, and an
// error to attempt to resolve an unbound named type.
OXT_DLLEXPORT bool OXTNamedTypeInfoCreate(OXTNameRef name, OXTTypeInfoRef& r_named_typeinfo);

// Fetch the name of the named typeinfo.
OXT_DLLEXPORT OXTNameRef OXTNamedTypeInfoGetName(OXTTypeInfoRef typeinfo);
    
// Returns true if the given named type is bound.
OXT_DLLEXPORT bool OXTNamedTypeInfoIsBound(OXTTypeInfoRef typeinfo);

// Returns the bound typeinfo, or nil if the type is unbound.
OXT_DLLEXPORT OXTTypeInfoRef OXTNamedTypeInfoGetBoundTypeInfo(OXTTypeInfoRef typeinfo);

// Bind the given named type to the target type. The bound_type cannot be a named
// type.
OXT_DLLEXPORT bool OXTNamedTypeInfoBind(OXTTypeInfoRef typeinfo, OXTTypeInfoRef bound_type);

// Unbind the given named type.
OXT_DLLEXPORT bool OXTNamedTypeInfoUnbind(OXTTypeInfoRef typeinfo);

// Resolve the given named type to its underlying type.
OXT_DLLEXPORT bool OXTNamedTypeInfoResolve(OXTTypeInfoRef typeinfo, OXTTypeInfoRef& r_bound_type);

//////////

// Creates an optional type. It is not allowed to create an optional type of an
// optional type. (Note optional named types are allowed, even if the named type
// is optional).
OXT_DLLEXPORT bool OXTOptionalTypeInfoCreate(OXTTypeInfoRef base, OXTTypeInfoRef& r_optional_typeinfo);

// Returns the base type of the given optional type.
OXT_DLLEXPORT OXTTypeInfoRef OXTOptionalTypeInfoGetBaseTypeInfo(OXTTypeInfoRef typeinfo);

//////////

// Create a typeinfo describing a custom typeinfo.
OXT_DLLEXPORT bool OXTCustomTypeInfoCreate(OXTTypeInfoRef base, const OXTValueCustomCallbacks *callbacks, OXTTypeInfoRef& r_typeinfo);

OXT_DLLEXPORT const OXTValueCustomCallbacks *OXTCustomTypeInfoGetCallbacks(OXTTypeInfoRef typeinfo);

//////////

struct OXTRecordTypeFieldInfo
{
	OXTNameRef name;
	OXTTypeInfoRef type;
};

// Create a description of a record with the given fields.
OXT_DLLEXPORT bool OXTRecordTypeInfoCreate(const OXTRecordTypeFieldInfo *fields, index_t field_count, OXTTypeInfoRef& r_typeinfo);

// Return the number of fields in the record.
OXT_DLLEXPORT uindex_t OXTRecordTypeInfoGetFieldCount(OXTTypeInfoRef typeinfo);

// Return the name of the field at the given index.
OXT_DLLEXPORT OXTNameRef OXTRecordTypeInfoGetFieldName(OXTTypeInfoRef typeinfo, uindex_t index);

// Return the type of the field at the given index.
OXT_DLLEXPORT OXTTypeInfoRef OXTRecordTypeInfoGetFieldType(OXTTypeInfoRef typeinfo, uindex_t index);

//////////

// Handler types describe the signature of a function.

enum OXTHandlerTypeFieldMode
{
	kOXTHandlerTypeFieldModeIn,
	kOXTHandlerTypeFieldModeOut,
	kOXTHandlerTypeFieldModeInOut,
    kOXTHandlerTypeFieldModeVariadic,
};

struct OXTHandlerTypeFieldInfo
{
	OXTTypeInfoRef type;
	OXTHandlerTypeFieldMode mode;
};

// Create a description of a handler with the given signature.
// If field_count is negative, the fields array must be terminated by
// an OXTHandlerTypeFieldInfo where name is null.
OXT_DLLEXPORT bool OXTHandlerTypeInfoCreate(const OXTHandlerTypeFieldInfo *fields, index_t field_count, OXTTypeInfoRef return_type, OXTTypeInfoRef& r_typeinfo);

// Create a description of a foreign handler with the given signature.
// If field_count is negative, the fields array must be terminated by
// an OXTHandlerTypeFieldInfo where name is null.
//
// Note: Foreign handlers and handlers are interchangeable for the most part. The
//   distinction is made so that the FFI knows when it needs to bridge from an
//   OXTHandlerRef to a C function ptr.
OXT_DLLEXPORT bool OXTForeignHandlerTypeInfoCreate(const OXTHandlerTypeFieldInfo *fields, index_t field_count, OXTTypeInfoRef return_type, OXTTypeInfoRef& r_typeinfo);

// Returns true if the handler is of foreign type.
OXT_DLLEXPORT bool OXTHandlerTypeInfoIsForeign(OXTTypeInfoRef typeinfo);

// Returns true if the handler is variadic.
OXT_DLLEXPORT bool OXTHandlerTypeInfoIsVariadic(OXTTypeInfoRef typeinfo);
    
// Get the return type of the handler. A return-type of kOXTNullTypeInfo means no
// value is returned.
OXT_DLLEXPORT OXTTypeInfoRef OXTHandlerTypeInfoGetReturnType(OXTTypeInfoRef typeinfo);

// Get the number of parameters the handler takes. If the handler is variadic,
// this returns the number of fixed parameters.
OXT_DLLEXPORT uindex_t OXTHandlerTypeInfoGetParameterCount(OXTTypeInfoRef typeinfo);

// Return the mode of the index'th parameter.
OXT_DLLEXPORT OXTHandlerTypeFieldMode OXTHandlerTypeInfoGetParameterMode(OXTTypeInfoRef typeinfo, uindex_t index);

// Return the type of the index'th parameter.
OXT_DLLEXPORT OXTTypeInfoRef OXTHandlerTypeInfoGetParameterType(OXTTypeInfoRef typeinfo, uindex_t index);
    
// Returns the 'native' layout ptr (an ffi_cif) for the handler type
OXT_DLLEXPORT bool OXTHandlerTypeInfoGetLayoutType(OXTTypeInfoRef typeinfo, int abi, void*& r_cif);
    
//////////

OXT_DLLEXPORT bool OXTErrorTypeInfoCreate(OXTNameRef domain, OXTStringRef message, OXTTypeInfoRef& r_typeinfo);

OXT_DLLEXPORT OXTNameRef OXTErrorTypeInfoGetDomain(OXTTypeInfoRef error);
OXT_DLLEXPORT OXTStringRef OXTErrorTypeInfoGetMessage(OXTTypeInfoRef error);

//////////

// Create a named typeinfo bound to an error typeinfo.
OXT_DLLEXPORT bool OXTNamedErrorTypeInfoCreate(OXTNameRef p_name, OXTNameRef p_domain, OXTStringRef p_message, OXTTypeInfoRef &r_typeinfo);

// Create a named typeinfo bound to a custom typeinfo.
OXT_DLLEXPORT bool OXTNamedCustomTypeInfoCreate(OXTNameRef p_name, OXTTypeInfoRef base, const OXTValueCustomCallbacks *callbacks, OXTTypeInfoRef& r_typeinfo);
	
// Create a named typeinfo bound to a foreign typeinfo.
OXT_DLLEXPORT bool OXTNamedForeignTypeInfoCreate(OXTNameRef p_name, const OXTForeignTypeDescriptor *p_descriptor, OXTTypeInfoRef& r_typeinfo);

//////////
    
OXT_DLLEXPORT bool OXTJavaVMInitialize();
OXT_DLLEXPORT void OXTJavaVMFinalize();

OXT_DLLEXPORT OXTTypeInfoRef OXTJavaGetObjectTypeInfo();
OXT_DLLEXPORT bool OXTJavaCreateJavaObjectTypeInfo();
    
OXT_DLLEXPORT bool OXTJavaObjectCreate(void *value, OXTJavaObjectRef& r_obj);
OXT_DLLEXPORT void *OXTJavaObjectGetObject(const OXTJavaObjectRef p_obj);

// Check that a Java param string is compatible with a handler signature typeinfo
OXT_DLLEXPORT bool OXTJavaCheckSignature(OXTTypeInfoRef p_signature, OXTStringRef p_params, OXTStringRef p_return, int p_call_type);

// Call a Java method using the JNI
OXT_DLLEXPORT bool OXTJavaCallJNIMethod(OXTNameRef p_class, void *p_method_id, int p_call_type, OXTTypeInfoRef p_signature, void *r_return, void **p_args, uindex_t p_arg_count);

// Get a Java method pointer for a given method in a class
OXT_DLLEXPORT void *OXTJavaGetMethodId(OXTNameRef p_class_name, OXTStringRef p_method_name, OXTStringRef p_arguments, OXTStringRef p_return, int p_call_type);

// Get the name of a Java class from an instance of that class
OXT_DLLEXPORT bool OXTJavaGetJObjectClassName(OXTJavaObjectRef p_object, OXTStringRef &r_name);
// Convert a Java object wrapping a jstring to a String Ref
OXT_DLLEXPORT bool OXTJavaConvertJStringToStringRef(OXTJavaObjectRef p_object, OXTStringRef &r_string);
// Convert a String Ref to a Java object wrapping a jstring
OXT_DLLEXPORT bool OXTJavaConvertStringRefToJString(OXTStringRef p_string, OXTJavaObjectRef &r_object);
// Convert a Java object wrapping a jByteArray to a Data Ref
OXT_DLLEXPORT bool OXTJavaConvertJByteArrayToDataRef(OXTJavaObjectRef p_object, OXTDataRef &r_data);
// Convert a Data Ref to a Java object wrapping a jByteArray
OXT_DLLEXPORT bool OXTJavaConvertDataRefToJByteArray(OXTDataRef p_data, OXTJavaObjectRef &r_object);

////////////////////////////////////////////////////////////////////////////////
//
//  BOOLEAN DEFINITIONS
//

OXT_DLLEXPORT extern OXTNullRef kOXTNull;

////////////////////////////////////////////////////////////////////////////////
//
//  BOOLEAN DEFINITIONS
//

OXT_DLLEXPORT extern OXTBooleanRef kOXTFalse;
OXT_DLLEXPORT extern OXTBooleanRef kOXTTrue;

OXT_DLLEXPORT bool OXTBooleanCreateWithBool(bool value, OXTBooleanRef& r_boolean);
    
#if defined(__HAS_CORE_FOUNDATION__)
OXT_DLLEXPORT bool OXTBooleanCreateWithCFBooleanRef(CFBooleanRef p_cf_number, OXTBooleanRef& r_number);
OXT_DLLEXPORT bool OXTBooleanConvertToCFBooleanRef(OXTBooleanRef p_number, CFBooleanRef& r_cf_number);
#endif
    
////////////////////////////////////////////////////////////////////////////////
//
//  NUMBER DEFINITIONS
//

OXT_DLLEXPORT bool OXTNumberCreateWithInteger(integer_t value, OXTNumberRef& r_number);
OXT_DLLEXPORT bool OXTNumberCreateWithUnsignedInteger(uinteger_t value, OXTNumberRef& r_number);
OXT_DLLEXPORT bool OXTNumberCreateWithReal(real64_t value, OXTNumberRef& r_number);

OXT_DLLEXPORT compare_t OXTNumberCompareTo(OXTNumberRef self, OXTNumberRef p_other_self);

OXT_DLLEXPORT bool OXTNumberIsInteger(OXTNumberRef number);
OXT_DLLEXPORT bool OXTNumberIsReal(OXTNumberRef number);

OXT_DLLEXPORT integer_t OXTNumberFetchAsInteger(OXTNumberRef number);
OXT_DLLEXPORT uinteger_t OXTNumberFetchAsUnsignedInteger(OXTNumberRef number);
OXT_DLLEXPORT real64_t OXTNumberFetchAsReal(OXTNumberRef number);

OXT_DLLEXPORT bool OXTNumberStrictFetchAsIndex(OXTNumberRef number,
                                             index_t& r_index);

OXT_DLLEXPORT bool OXTNumberParseOffsetPartial(OXTStringRef p_string, uindex_t offset, uindex_t &r_chars_used, OXTNumberRef &r_number);

OXT_DLLEXPORT bool OXTNumberParseOffset(OXTStringRef p_string, uindex_t offset, uindex_t char_count, OXTNumberRef &r_number);
OXT_DLLEXPORT bool OXTNumberParse(OXTStringRef string, OXTNumberRef& r_number);
OXT_DLLEXPORT bool OXTNumberParseInteger(OXTStringRef string, OXTNumberRef& r_number);
OXT_DLLEXPORT bool OXTNumberParseUnicodeChars(const unichar_t *chars, uindex_t char_count, OXTNumberRef& r_number);
    
#if defined(__HAS_CORE_FOUNDATION__)
OXT_DLLEXPORT bool OXTNumberCreateWithCFNumberRef(CFNumberRef p_cf_number, OXTNumberRef& r_number);
OXT_DLLEXPORT bool OXTNumberConvertToCFNumberRef(OXTNumberRef p_number, CFNumberRef& r_cf_number);
#endif
    
OXT_DLLEXPORT extern OXTNumberRef kOXTZero;
OXT_DLLEXPORT extern OXTNumberRef kOXTOne;
OXT_DLLEXPORT extern OXTNumberRef kOXTMinusOne;

#define DBL_INT_MAX     (1LL << DBL_MANT_DIG)   /* the maximum integer faithfully representable by a double */
#define DBL_INT_MIN     (-DBL_INT_MAX)          /* the minimum integer faithfully representable by a double */

////////////////////////////////////////////////////////////////////////////////
//
//  STRING DEFINITIONS
//

// The enumerated type describing the encoding of a sequence of bytes.
typedef uint32_t OXTStringEncoding;
enum
{
	// The (7-bit) ASCII encoding.
	kOXTStringEncodingASCII,
	// The standard Windows (Latin-1) encoding.
	kOXTStringEncodingWindows1252,
	// The standard Mac (Latin-1) encoding.
	kOXTStringEncodingMacRoman,
	// The standard Linux (Latin-1) encoding.
	kOXTStringEncodingISO8859_1,
	// The UTF-8 string encoding.  In LiveCode, this permits overlong
	// sequences when decoding, but does not generate them when
	// encoding.
	kOXTStringEncodingUTF8,
	// The UTF-16 string encoding in little endian byte-order.
	kOXTStringEncodingUTF16LE,
	// The UTF-16 string encoding in big endian byte-order.
	kOXTStringEncodingUTF16BE,
	// The UTF-32 string encoding in little endian byte-order.
	kOXTStringEncodingUTF32LE,
	// The UTF-32 string encoding in big endian byte-order.
	kOXTStringEncodingUTF32BE,
    
    kOXTStringEncodingUTF16,
    kOXTStringEncodingUTF32,
    
	// Map 'native' encoding to the appropriate concrete encoding depending
	// on platform.
#ifdef __WINDOWS_1252__
	kOXTStringEncodingNative = kOXTStringEncodingWindows1252,
#elif defined(__MACROMAN__)
	kOXTStringEncodingNative = kOXTStringEncodingMacRoman,
#elif defined(__ISO_8859_1__)
	kOXTStringEncodingNative = kOXTStringEncodingISO8859_1,
#endif
};

// The type describing options for various string methods.
typedef uint32_t OXTStringOptions;
enum
{
	// Compare the strings codepoint for codepoint.
	kOXTStringOptionCompareExact = 0,
	// Compare the strings codepoint for codepoint after normalization.
	kOXTStringOptionCompareNonliteral = 1,
    // Compare strings without normalization but with case folding
    kOXTStringOptionCompareFolded = 2,
	// Compare the strings codepoint for codepoint after normalization and
	// folding.
	kOXTStringOptionCompareCaseless = 3,
    
    // If this bit is set it means the strings are normalized.
    kOXTStringOptionNormalizeBit = 1 << 0,
    // If this bit is set it means the strings are folded.
    kOXTStringOptionFoldBit = 1 << 1,
};

/////////

// The empty string.
OXT_DLLEXPORT extern OXTStringRef kOXTEmptyString;

// The default string for the 'true' boolean value.
OXT_DLLEXPORT extern OXTStringRef kOXTTrueString;

// The default string for the 'false' boolean value.
OXT_DLLEXPORT extern OXTStringRef kOXTFalseString;

// The default string for the 'mixed' value of chunk properties.
OXT_DLLEXPORT extern OXTStringRef kOXTMixedString;

// The default string for ','.
OXT_DLLEXPORT extern OXTStringRef kOXTCommaString;

// The default string for '\n'.
OXT_DLLEXPORT extern OXTStringRef kOXTLineEndString;

// The default string for '\t'.
OXT_DLLEXPORT extern OXTStringRef kOXTTabString;

// The default string for '\0'.
OXT_DLLEXPORT extern OXTStringRef kOXTNulString;

/////////

// Creates an OXTStringRef wrapping the given constant c-string. Note that
// the c-string must be a C static string.
OXT_DLLEXPORT OXTStringRef OXTSTR(const char *string);

OXT_DLLEXPORT const char *OXTStringGetCString(OXTStringRef p_string);
OXT_DLLEXPORT bool OXTStringIsEqualToCString(OXTStringRef string, const char *cstring, OXTStringOptions options);
OXT_DLLEXPORT bool OXTStringSubstringIsEqualToCString(OXTStringRef string, OXTRange p_range, const char *cstring, OXTStringOptions options);
    
// Create an immutable string from the given bytes, interpreting them using
// the specified encoding.
OXT_DLLEXPORT bool OXTStringCreateWithBytes(const byte_t *bytes, uindex_t byte_count, OXTStringEncoding encoding, bool is_external_rep, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringCreateWithBytesAndRelease(byte_t *bytes, uindex_t byte_count, OXTStringEncoding encoding, bool is_external_rep, OXTStringRef& r_string);

// Create an immutable string from the given unicode char sequence.
OXT_DLLEXPORT bool OXTStringCreateWithChars(const unichar_t *chars, uindex_t char_count, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringCreateWithCharsAndRelease(unichar_t *chars, uindex_t char_count, OXTStringRef& r_string);

// Create an immutable string from the given unicode char sequence and force it
// to be unicode.
OXT_DLLEXPORT bool OXTStringCreateUnicodeWithChars(const unichar_t *chars, uindex_t char_count, OXTStringRef& r_string);

// Create an immutable string from the given NUL terminated unicode char sequence.
OXT_DLLEXPORT bool OXTStringCreateWithWString(const unichar_t *wstring, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringCreateWithWStringAndRelease(unichar_t *wstring, OXTStringRef& r_string);

// Create an immutable string from the given native char sequence.
OXT_DLLEXPORT bool OXTStringCreateWithNativeChars(const char_t *chars, uindex_t char_count, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringCreateWithNativeCharsAndRelease(char_t *chars, uindex_t char_count, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringCreateWithNativeCharBufferAndRelease(char_t* buffer, uindex_t char_count, uindex_t buffer_length, OXTStringRef& r_string);

// Create an immutable string from the given (native) c-string.
OXT_DLLEXPORT bool OXTStringCreateWithCString(const char *cstring, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringCreateWithCStringAndRelease(char *cstring /*delete[]*/, OXTStringRef& r_string);

#ifdef __HAS_CORE_FOUNDATION__
// Create a string from a CoreFoundation string object.
OXT_DLLEXPORT bool OXTStringCreateWithCFStringRef(CFStringRef cf_string, OXTStringRef& r_string);
#endif

// Create a string from a Pascal-style (counted) string. This always uses the MacRoman encoding.
OXT_DLLEXPORT bool OXTStringCreateWithPascalString(const unsigned char* pascal_string, OXTStringRef& r_string);
    
#if !defined(__WINDOWS__)
// Create a string from a C string in the system encoding
OXT_DLLEXPORT bool OXTStringCreateWithSysString(const char *sys_string, OXTStringRef &r_string);
#endif

#if defined(__LINUX__)
// OXT-Beyond: the same, for the name of a file. Linux takes any bytes in one,
// so it may hold some that are no text in the system encoding (a name from an
// old disk or archive, say): each of those becomes the replacement character,
// U+FFFD. The file cannot be opened by that name, but it can be listed.
OXT_DLLEXPORT bool OXTStringCreateWithSysStringLossy(const char *sys_string, OXTStringRef &r_string);
#endif

#if defined(__WINDOWS__)
// Create a string from a Windows BSTR
OXT_DLLEXPORT bool OXTStringCreateWithBSTR(const BSTR p_bstr, OXTStringRef& r_string);
#endif

// Creates a string from existing strings. The first variant exists to provide
// an optimised implementation in the (very common) case of only two strings.
OXT_DLLEXPORT bool OXTStringCreateWithStrings(OXTStringRef& r_string, OXTStringRef p_one, OXTStringRef p_two);
//OXT_DLLEXPORT bool OXTStringCreateWithStrings(OXTStringRef& r_string, OXTStringRef p_one, OXTStringRef p_two, OXTStringRef p_three, ...);

// Creates a string from existing strings, using the given in-fix character
OXT_DLLEXPORT bool OXTStringCreateWithStringsAndSeparator(OXTStringRef& r_string, unichar_t t_separator, OXTStringRef p_one, OXTStringRef p_two);
//OXT_DLLEXPORT bool OXTStringCreateWithStringsAndSeparator(OXTStringRef& r_string, unichar_t t_separator, OXTStringRef p_one, OXTStringRef p_two, OXTStringRef p_three, ...);

// Create a mutable string with the given initial capacity. Note that the
// initial capacity is only treated as a hint, the string will extend itself
// as necessary.
OXT_DLLEXPORT bool OXTStringCreateMutable(uindex_t initial_capacity, OXTStringRef& r_string);

/////////

// Encode the given string with the specified encoding. Characters which cannot
// be represented in the target encoding are replaced by '?'.
OXT_DLLEXPORT bool OXTStringEncode(OXTStringRef string, OXTStringEncoding encoding, bool is_external_rep, OXTDataRef& r_data);
OXT_DLLEXPORT bool OXTStringEncodeAndRelease(OXTStringRef string, OXTStringEncoding encoding, bool is_external_rep, OXTDataRef& r_data);

// Decode the given data, intepreting in the given encoding.
OXT_DLLEXPORT bool OXTStringDecode(OXTDataRef data, OXTStringEncoding encoding, bool is_external_rep, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStringDecodeAndRelease(OXTDataRef data, OXTStringEncoding encoding, bool is_external_rep, OXTStringRef& r_string);

// SN-2015-07-27: [[ Bug 15379 ]] We can need to build a string from data,
//  without any ASCII value conversion.
bool OXTStringCreateUnicodeStringFromData(OXTDataRef p_data, bool p_is_external_rep, OXTStringRef& r_string);

/////////

// Create an immutable string, built using the given format specification and
// argument list.
OXT_DLLEXPORT bool OXTStringFormat(OXTStringRef& r_string, const char *format, ...);
OXT_DLLEXPORT bool OXTStringFormatV(OXTStringRef& r_string, const char *format, va_list args);

/////////

// Copy the given string as immutable.
OXT_DLLEXPORT bool OXTStringCopy(OXTStringRef string, OXTStringRef& r_new_string);

// Copy the given string as immutable, releasing the original.
OXT_DLLEXPORT bool OXTStringCopyAndRelease(OXTStringRef string, OXTStringRef& r_new_string);

// Copy the given string as mutable.
OXT_DLLEXPORT bool OXTStringMutableCopy(OXTStringRef string, OXTStringRef& r_new_string);

// Copy the given string as mutable, releasing the original.
OXT_DLLEXPORT bool OXTStringMutableCopyAndRelease(OXTStringRef string, OXTStringRef& r_new_string);

/////////

// Copy a substring of the given string as immutable.
OXT_DLLEXPORT bool OXTStringCopySubstring(OXTStringRef string, OXTRange range, OXTStringRef& r_substring);

// Copy a substring of the given string as immutable, releasing the original.
OXT_DLLEXPORT bool OXTStringCopySubstringAndRelease(OXTStringRef string, OXTRange range, OXTStringRef& r_substring);

// Copy a substring of the given string as mutable.
OXT_DLLEXPORT bool OXTStringMutableCopySubstring(OXTStringRef string, OXTRange range, OXTStringRef& r_substring);

// Copy a substring of the given string as mutable, releasing the original.
OXT_DLLEXPORT bool OXTStringMutableCopySubstringAndRelease(OXTStringRef string, OXTRange range, OXTStringRef& r_substring);

/////////

// Copy a string, reversing its contents
OXT_DLLEXPORT bool OXTStringCopyReversed(OXTStringRef string, OXTStringRef& r_reversed);

/////////

// Returns true if the string is mutable
OXT_DLLEXPORT bool OXTStringIsMutable(const OXTStringRef string);

// Returns true if the string is the empty string.
OXT_DLLEXPORT bool OXTStringIsEmpty(OXTStringRef string);
    
// Returns true if the string is a (strict) integer string <-?(0|[1-9][0-9]*)>*/
OXT_DLLEXPORT bool OXTStringIsInteger(OXTStringRef string);

// Returns true if the the string only requires native characters to represent.
OXT_DLLEXPORT bool OXTStringCanBeNative(OXTStringRef string);

// Returns true if under the given comparison conditions, string cannot be represented natively.
OXT_DLLEXPORT bool OXTStringCantBeEqualToNative(OXTStringRef string, OXTStringOptions p_options);


// Returns true if the string is stored as native chars.
OXT_DLLEXPORT bool OXTStringIsNative(OXTStringRef string);

// Returns true if the string only requires BMP characters to represent.
OXT_DLLEXPORT bool OXTStringIsBasic(OXTStringRef string);

// Returns true if the string's grapheme -> codeunit mapping is one-to-one.
// Note that trivial entails basic, as any SMP codepoints are multi-codeunit.
OXT_DLLEXPORT bool OXTStringIsTrivial(OXTStringRef string);

/////////

// Returns the number of chars that make up the string. Note that a char is
// considered to be UTF-16 code unit. This is a strict upper bound for the
// length of the native char or unicode char sequence backing the string as
// natively encoded strings are at most the same length as their unicode encoded
// counterparts (the subtleties being surrogate pairs map to '?', and things
// like e,acute map to 'e-acute').
OXT_DLLEXPORT uindex_t OXTStringGetLength(const OXTStringRef string);

// Return a pointer to the char backing-store if possible. Note that if this
// method returns nil, then GetChars() must be used to fetch the contents as
// unicode codeunits.
OXT_DLLEXPORT const unichar_t *OXTStringGetCharPtr(OXTStringRef string);

// Return a pointer to the native char backing-store if possible. Note that if
// the method returns nil, then GetNativeChars() must be used to fetch the contents
// in native encoding.
OXT_DLLEXPORT const char_t *OXTStringGetNativeCharPtr(OXTStringRef string);
// The native length may be different from the string char count.
OXT_DLLEXPORT const char_t *OXTStringGetNativeCharPtrAndLength(OXTStringRef self, uindex_t& r_native_length);

// Returns the Unicode codepoint at the given index
OXT_DLLEXPORT codepoint_t OXTStringGetCodepointAtIndex(OXTStringRef string, uindex_t index);

// Returns the char at the given index.
OXT_DLLEXPORT unichar_t OXTStringGetCharAtIndex(OXTStringRef string, uindex_t index);

// Returns the native char at the given index.
OXT_DLLEXPORT char_t OXTStringGetNativeCharAtIndex(OXTStringRef string, uindex_t index);

// Returns the Unicode codepoint (not UTF-16 char) at the given codepoint index
OXT_DLLEXPORT codepoint_t OXTStringGetCodepointAtIndex(OXTStringRef string, uindex_t index);

// Returns the sequence of chars making up the given range in 'chars' and returns
// the number of chars generated. If 'chars' is nil, just the number of chars that
// would be generated is returned.
OXT_DLLEXPORT uindex_t OXTStringGetChars(OXTStringRef string, OXTRange range, unichar_t *chars);

// Returns the sequence of native chars making up the given range in 'chars' and
// returns the number of chars generated. If 'chars' is nil, just the number of chars
// that would be generated is returned. Any unmappable chars get generated as '?'.
OXT_DLLEXPORT uindex_t OXTStringGetNativeChars(OXTStringRef string, OXTRange range, char_t *chars);

// Nativize self
OXT_DLLEXPORT void OXTStringNativize(OXTStringRef string);

// Create a native copy of p_string
OXT_DLLEXPORT bool OXTStringNativeCopy(OXTStringRef p_string, OXTStringRef& r_copy);

// Create a Unicode copy of p_string
OXT_DLLEXPORT bool OXTStringUnicodeCopy(OXTStringRef p_string, OXTStringRef& r_copy);

// Maps from a codepoint (character) range to a code unit (StringRef) range
OXT_DLLEXPORT bool OXTStringMapCodepointIndices(OXTStringRef, OXTRange p_codepoint_range, OXTRange& r_string_range);

// Maps from a code unit (StringRef) range to a codepoint (character) range
OXT_DLLEXPORT bool OXTStringUnmapCodepointIndices(OXTStringRef, OXTRange p_string_range, OXTRange &r_codepoint_range);

// Maps from a grapheme (visual character) range to a code unit (StringRef) range
OXT_DLLEXPORT bool OXTStringMapGraphemeIndices(OXTStringRef, OXTRange p_grapheme_range, OXTRange& r_string_range);

// Maps from a code unit (StringRef) range to a grapheme (visual character) range
OXT_DLLEXPORT bool OXTStringUnmapGraphemeIndices(OXTStringRef, OXTRange p_string_range, OXTRange& r_grapheme_range);

// Maps from a word range to a codeunit (StringRef) range
OXT_DLLEXPORT bool OXTStringMapTrueWordIndices(OXTStringRef, OXTLocaleRef, OXTRange p_word_range, OXTRange& r_string_range);

// Maps from a codeunit (StringRef) range to a word range
OXT_DLLEXPORT bool OXTStringUnmapTrueWordIndices(OXTStringRef, OXTLocaleRef, OXTRange p_string_range, OXTRange &r_word_range);

// Maps from a sentence range to a codeunit (StringRef) range
OXT_DLLEXPORT bool OXTStringMapSentenceIndices(OXTStringRef, OXTLocaleRef, OXTRange p_sentence_range, OXTRange& r_string_range);

// Maps from a codeunit (StringRef) range to a sentence range
OXT_DLLEXPORT bool OXTStringUnmapSentenceIndices(OXTStringRef, OXTLocaleRef, OXTRange p_string_range, OXTRange &r_sentence_range);

// Maps from a paragraph range to a codeunit (StringRef) range
OXT_DLLEXPORT bool OXTStringMapParagraphIndices(OXTStringRef, OXTLocaleRef, OXTRange p_paragraph_range, OXTRange& r_string_range);

// Maps from a codeunit (StringRef) range to a word range
OXT_DLLEXPORT bool OXTStringUnmapParagraphIndices(OXTStringRef, OXTLocaleRef, OXTRange p_string_range, OXTRange &r_paragraph_range);

// Returns true if the codepoint is alphabetic or numeric.
OXT_DLLEXPORT bool OXTStringCodepointIsWordPart(codepoint_t p_codepoint);

// Returns the index of the beginning of the next grapheme after p_from.
uindex_t OXTStringGraphemeBreakIteratorAdvance(OXTStringRef self, uindex_t p_from);
// Returns the index of the beginning of the previous grapheme before p_from.
uindex_t OXTStringGraphemeBreakIteratorRetreat(OXTStringRef self, uindex_t p_from);
// Flexible grapheme/codepoint/codeunit mapping used for "char" chunk expressions
enum OXTCharChunkType
{
    kOXTCharChunkTypeCodeunit,   // UTF-16 code units
    kOXTCharChunkTypeCodepoint,  // Unicode codepoint values
    kOXTCharChunkTypeGrapheme,   // Graphical character boundaries
};

const OXTCharChunkType kOXTDefaultCharChunkType = kOXTCharChunkTypeGrapheme;

OXT_DLLEXPORT bool OXTStringMapIndices(OXTStringRef, OXTCharChunkType, OXTRange p_char_range, OXTRange &r_codeunit_range);
OXT_DLLEXPORT bool OXTStringUnmapIndices(OXTStringRef, OXTCharChunkType, OXTRange p_codeunit_range, OXTRange &r_char_range);

// OXT-Beyond: Returns how many chars there are in a range of code units, which begins where one of them does.
OXT_DLLEXPORT uindex_t OXTStringCountChars(OXTStringRef, OXTCharChunkType, OXTRange p_codeunit_range);

/////////

// Converts the contents of the string to bytes using the given encoding. The caller
// takes ownership of the byte array. Note that the returned array is NUL terminated,
// but this is not reflected in the byte count.
OXT_DLLEXPORT bool OXTStringConvertToBytes(OXTStringRef string, OXTStringEncoding encoding, bool is_external_rep, byte_t*& r_bytes, uindex_t& r_byte_count);

// [[ Bug 12204 ]] textEncode ASCII support is actually native
// Converts the contents of the string to ASCII characters - excluding the characters from the extended range
OXT_DLLEXPORT bool OXTStringConvertToAscii(OXTStringRef self, char_t *&r_chars, uindex_t& r_char_count);

// Converts the contents of the string to unicode. The caller takes ownership of the
// char array. Note that the returned array is NUL terminated, but this is not
// reflected in the char count.
OXT_DLLEXPORT bool OXTStringConvertToUnicode(OXTStringRef string, unichar_t*& r_chars, uindex_t& r_char_count);

// Converts the contents of the string to native - using '?' as the unmappable char.
// The caller takes ownership of the char array. Note that the returned array is NUL
// terminated, but this is not reflected in the char count.
OXT_DLLEXPORT bool OXTStringConvertToNative(OXTStringRef string, char_t*& r_chars, uindex_t& r_char_count);

// Normalizes and converts to native
OXT_DLLEXPORT bool OXTStringNormalizeAndConvertToNative(OXTStringRef string, char_t*& r_chars, uindex_t& r_char_count);

// Converts the contents of the string to UTF-8. The caller takes ownership of the
// char array. Note that the returned array is NUL terminated but this is not
// reflected in the char count.
OXT_DLLEXPORT bool OXTStringConvertToUTF8(OXTStringRef string, char*& r_chars, uindex_t& r_char_count);

// Converts the contents of the string to UTF-32.
OXT_DLLEXPORT bool OXTStringConvertToUTF32(OXTStringRef self, uint32_t *&r_codepoints, uinteger_t &r_char_count);

// Normalizes and converts to c-string
OXT_DLLEXPORT bool OXTStringNormalizeAndConvertToCString(OXTStringRef string, char*& r_cstring);

// Converts the content to char_t*
OXT_DLLEXPORT bool OXTStringConvertToCString(OXTStringRef string, char*& r_cstring);

// Converts the content to wchar_t*
OXT_DLLEXPORT bool OXTStringConvertToWString(OXTStringRef string, unichar_t*& r_wstring);

// Converts the content to unicode_t*
OXT_DLLEXPORT bool OXTStringConvertToUTF8String(OXTStringRef string, char*& r_utf8string);

#ifdef __HAS_CORE_FOUNDATION__
// Converts the content to CFStringRef
OXT_DLLEXPORT bool OXTStringConvertToCFStringRef(OXTStringRef string, CFStringRef& r_cfstring);
#endif

#ifdef __WINDOWS__
OXT_DLLEXPORT bool OXTStringConvertToBSTR(OXTStringRef string, BSTR& r_bstr);
#endif

// Converts the given string ref to a string in the system encoding.
// Note that the 'bytes' ptr is typed as 'char', however it should be considered
// as an opaque sequence of bytes with an 'unknowable' encoding.
// Note that the output string is allocated with an implicit NUL byte, but this
// is not included in the byte_count.
OXT_DLLEXPORT bool OXTStringConvertToSysString(OXTStringRef string, char*& r_bytes, size_t& r_byte_count);

/////////

// Returns the hash of the given string, processing as according to options.
OXT_DLLEXPORT hash_t OXTStringHash(OXTStringRef string, OXTStringOptions options);

// Returns true if the two strings are equal, processing as appropriate according
// to options.
OXT_DLLEXPORT bool OXTStringIsEqualTo(OXTStringRef string, OXTStringRef other, OXTStringOptions options);
OXT_DLLEXPORT bool OXTStringIsEqualToNativeChars(OXTStringRef string, const char_t *chars, uindex_t char_count, OXTStringOptions options);
OXT_DLLEXPORT bool OXTStringSubstringIsEqualToNativeChars(OXTStringRef self, OXTRange p_range, const char_t *p_chars, uindex_t p_char_count, OXTStringOptions p_options);

// Returns true if the substring is equal to the other, according to options
OXT_DLLEXPORT bool OXTStringSubstringIsEqualTo(OXTStringRef string, OXTRange range, OXTStringRef p_other, OXTStringOptions p_options);
OXT_DLLEXPORT bool OXTStringSubstringIsEqualToSubstring(OXTStringRef string, OXTRange range, OXTStringRef p_other, OXTRange other_range, OXTStringOptions p_options);

// Returns -1, 0, or 1, depending on whether left < 0, left == right or left > 0,
// processing as appropriate according to options. The ordering used is codepoint-
// wise lexicographic.
OXT_DLLEXPORT compare_t OXTStringCompareTo(OXTStringRef string, OXTStringRef other, OXTStringOptions options);

// Returns true if the string begins with the prefix string, processing as
// appropriate according to options.
// If 'r_string_match_length' is used, then it will contain the length of the
// match in 'string'. This might not be the same as the length of 'prefix' due
// to case folding and normalization concerns in unicode strings.
OXT_DLLEXPORT bool OXTStringBeginsWith(OXTStringRef string, OXTStringRef prefix, OXTStringOptions options, uindex_t *r_string_match_length = nil);
OXT_DLLEXPORT bool OXTStringSharedPrefix(OXTStringRef self, OXTRange p_range, OXTStringRef p_prefix, OXTStringOptions p_options, uindex_t& r_string_match_length);
OXT_DLLEXPORT bool OXTStringBeginsWithCString(OXTStringRef string, const char_t *prefix_cstring, OXTStringOptions options);

// Returns true if the string ends with the suffix string, processing as
// appropriate according to options.
// If 'r_string_match_length' is used, then it will contain the length of the
// match in 'string'. This might not be the same as the length of 'suffix' due
// to case folding and normalization concerns in unicode strings.
OXT_DLLEXPORT bool OXTStringEndsWith(OXTStringRef string, OXTStringRef suffix, OXTStringOptions options, uindex_t *r_string_match_length = nil);
OXT_DLLEXPORT bool OXTStringSharedSuffix(OXTStringRef self, OXTRange p_range, OXTStringRef p_suffix, OXTStringOptions p_options, uindex_t& r_string_match_length);
OXT_DLLEXPORT bool OXTStringEndsWithCString(OXTStringRef string, const char_t *suffix_cstring, OXTStringOptions options);

// Returns true if the string contains the given needle string, processing as
// appropriate according to options.
OXT_DLLEXPORT bool OXTStringContains(OXTStringRef string, OXTStringRef needle, OXTStringOptions options);

// Returns true if the substring contains the given needle string, processing as
// appropriate according to options.
OXT_DLLEXPORT bool OXTStringSubstringContains(OXTStringRef string, OXTRange range, OXTStringRef needle, OXTStringOptions options);

//////////

// Find the first offset of needle in string, on or after index 'after',
// processing as appropriate according to options.
OXT_DLLEXPORT bool OXTStringFirstIndexOf(OXTStringRef string, OXTStringRef needle, uindex_t after, OXTStringOptions options, uindex_t& r_offset);
OXT_DLLEXPORT bool OXTStringFirstIndexOfStringInRange(OXTStringRef string, OXTStringRef p_needle, OXTRange p_range, OXTStringOptions p_options, uindex_t& r_offset);

// Find the first offset of needle in string - where needle is a Unicode character
// (note it is a codepoint, not unichar - i.e. a 20-bit value).
OXT_DLLEXPORT bool OXTStringFirstIndexOfChar(OXTStringRef string, codepoint_t needle, uindex_t after, OXTStringOptions options, uindex_t& r_offset);
// Find the first offset of needle in given range of string - where needle is a Unicode character
// (note it is a codepoint, not unichar - i.e. a 20-bit value).
OXT_DLLEXPORT bool OXTStringFirstIndexOfCharInRange(OXTStringRef self, codepoint_t p_needle, OXTRange p_range, OXTStringOptions p_options, uindex_t& r_offset);

// Find the last offset of needle in string, on or before index 'before',
// processing as appropriate according to options.
OXT_DLLEXPORT bool OXTStringLastIndexOf(OXTStringRef string, OXTStringRef needle, uindex_t before, OXTStringOptions options, uindex_t& r_offset);
OXT_DLLEXPORT bool OXTStringLastIndexOfStringInRange(OXTStringRef string, OXTStringRef p_needle, OXTRange p_range, OXTStringOptions p_options, uindex_t& r_offset);

// Find the last offset of needle in string - where needle is a Unicode character
// (note it is a codepoint, not unichar - i.e. a 20-bit value).
OXT_DLLEXPORT bool OXTStringLastIndexOfChar(OXTStringRef string, codepoint_t needle, uindex_t before, OXTStringOptions options, uindex_t& r_offset);

// Search 'range' of 'string' for 'needle' processing as appropriate to optiosn
// and returning any located string in 'result'. If the result is false, no range is
// returned.
OXT_DLLEXPORT bool OXTStringFind(OXTStringRef string, OXTRange range, OXTStringRef needle, OXTStringOptions options, OXTRange* r_result);

// Search 'range' of 'string' for 'needle' processing as appropriate to options
// and returning the number of occurrences found.
OXT_DLLEXPORT uindex_t OXTStringCount(OXTStringRef string, OXTRange range, OXTStringRef needle, OXTStringOptions options);
OXT_DLLEXPORT uindex_t OXTStringCountChar(OXTStringRef string, OXTRange range, codepoint_t needle, OXTStringOptions options);
    
//////////

// Find the first index of separator in string processing as according to
// options, then split the string into head and tail - the strings either side
// of the needle.
OXT_DLLEXPORT bool OXTStringDivide(OXTStringRef string, OXTStringRef separator, OXTStringOptions options, OXTStringRef& r_head, OXTStringRef& r_tail);
OXT_DLLEXPORT bool OXTStringDivideAtChar(OXTStringRef string, codepoint_t separator, OXTStringOptions options, OXTStringRef& r_head, OXTStringRef& r_tail);
OXT_DLLEXPORT bool OXTStringDivideAtIndex(OXTStringRef self, uindex_t p_offset, OXTStringRef& r_head, OXTStringRef& r_tail);

//////////

// Break the string into ranges inbetween the given delimiter char. A trailing
// empty range is ignored. The caller is responsible for deleting the returned
// array.
OXT_DLLEXPORT bool OXTStringBreakIntoChunks(OXTStringRef string, codepoint_t separator, OXTStringOptions options, OXTRange*& r_ranges, uindex_t& r_range_count);

//////////
    
// Search 'range' of 'string' for 'needle' processing as appropriate to options
// and taking into account 'delimiter' and 'skip'.
// The function searches for 'needle' after 'skip' occurrences of 'delimiter'.
// The total number of delimiters encountered before 'needle' is found is
// returned in 'r_index'.
// If 'r_found' is not nil, it will return the range of the needle string in
// 'string'.
// If 'r_before' is not nil, it will return the range of the last delimiter before
// the found 'needle' string.
// If 'r_after' is not nil, it will return the range of the first delimiter after
// the found 'needle' string.
// If 'needle' is not found in the given range (after skipping) then false is
// returned.
// Additionally, if 'needle' is the empty string, then
// Note: The search done for 'needle' is as a string, in particular 'needle'
//   can contain 'delimiter'.
// Note: If needle is the empty string then false will be returned.
OXT_DLLEXPORT bool OXTStringDelimitedOffset(OXTStringRef string, OXTRange range, OXTStringRef needle, OXTStringRef delimiter, uindex_t skip, OXTStringOptions options, uindex_t& r_index, OXTRange *r_found, OXTRange *r_before, OXTRange *r_after);

OXT_DLLEXPORT bool OXTStringForwardDelimitedRegion(OXTStringRef string,
                                                 OXTRange range,
                                                 OXTStringRef delimiter,
                                                 OXTRange region,
                                                 OXTStringOptions options,
                                                 OXTRange& r_range);

//////////
    
// Transform the string to its folded form as specified by 'options'. The folded
// form of a string is that which is used to perform comparisons.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringFold(OXTStringRef string, OXTStringOptions options);

// Lowercase the string.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringLowercase(OXTStringRef string, OXTLocaleRef p_in_locale);

// Uppercase the string.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringUppercase(OXTStringRef string, OXTLocaleRef p_in_locale);

/////////

// Append suffix to string.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringAppend(OXTStringRef string, OXTStringRef suffix);
OXT_DLLEXPORT bool OXTStringAppendSubstring(OXTStringRef string, OXTStringRef suffix, OXTRange range);
OXT_DLLEXPORT bool OXTStringAppendChars(OXTStringRef string, const unichar_t *chars, uindex_t count);
OXT_DLLEXPORT bool OXTStringAppendNativeChars(OXTStringRef string, const char_t *chars, uindex_t count);
OXT_DLLEXPORT bool OXTStringAppendChar(OXTStringRef string, unichar_t p_char);
OXT_DLLEXPORT bool OXTStringAppendNativeChar(OXTStringRef string, char_t p_char);
OXT_DLLEXPORT bool OXTStringAppendCodepoint(OXTStringRef string, codepoint_t p_codepoint);

// Prepend prefix to string.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringPrepend(OXTStringRef string, OXTStringRef prefix);
OXT_DLLEXPORT bool OXTStringPrependSubstring(OXTStringRef string, OXTStringRef suffix, OXTRange range);
OXT_DLLEXPORT bool OXTStringPrependChars(OXTStringRef string, const unichar_t *chars, uindex_t count);
OXT_DLLEXPORT bool OXTStringPrependNativeChars(OXTStringRef string, const char_t *chars, uindex_t count);
OXT_DLLEXPORT bool OXTStringPrependChar(OXTStringRef string, unichar_t p_char);
OXT_DLLEXPORT bool OXTStringPrependNativeChar(OXTStringRef string, char_t p_char);
OXT_DLLEXPORT bool OXTStringPrependCodepoint(OXTStringRef string, codepoint_t p_codepoint);

// Insert new_string into string at offset 'at'.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringInsert(OXTStringRef string, uindex_t at, OXTStringRef new_string);
OXT_DLLEXPORT bool OXTStringInsertSubstring(OXTStringRef string, uindex_t at, OXTStringRef new_string, OXTRange range);
OXT_DLLEXPORT bool OXTStringInsertChars(OXTStringRef string, uindex_t at, const unichar_t *chars, uindex_t count);
OXT_DLLEXPORT bool OXTStringInsertNativeChars(OXTStringRef string, uindex_t at, const char_t *chars, uindex_t count);
OXT_DLLEXPORT bool OXTStringInsertChar(OXTStringRef string, uindex_t at, unichar_t p_char);
OXT_DLLEXPORT bool OXTStringInsertNativeChar(OXTStringRef string, uindex_t at, char_t p_char);
OXT_DLLEXPORT bool OXTStringInsertCodepoint (OXTStringRef string, uindex_t p_at, codepoint_t p_codepoint);

// Remove 'range' characters from 'string'.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringRemove(OXTStringRef string, OXTRange range);

// Retain only 'range' characters from 'string'.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringSubstring(OXTStringRef string, OXTRange range);

// Replace 'range' characters in 'string' with 'replacement'.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringReplace(OXTStringRef string, OXTRange range, OXTStringRef replacement);

// Pad the end of the string with count copies of value. If value is nil then count
// uninitialized bytes will be inserted after at.
//
// Note that 'string' must be mutable.
OXT_DLLEXPORT bool OXTStringPad(OXTStringRef string, uindex_t at, uindex_t count, OXTStringRef value);

// Resolves the directionality of the string and returns true if it is left to right.
// (Uses OXTBidiFirstStrongIsolate to determine directionality).
OXT_DLLEXPORT bool OXTStringResolvesLeftToRight(OXTStringRef p_string);

// Find and replace all instances of pattern in target with replacement.
//
// Note that 'string' must be mutable.
OXT_DLLEXPORT bool OXTStringFindAndReplace(OXTStringRef string, OXTStringRef pattern, OXTStringRef replacement, OXTStringOptions options);
OXT_DLLEXPORT bool OXTStringFindAndReplaceChar(OXTStringRef string, codepoint_t pattern, codepoint_t replacement, OXTStringOptions options);

OXT_DLLEXPORT bool OXTStringWildcardMatch(OXTStringRef source, OXTRange source_range, OXTStringRef pattern, OXTStringOptions p_options);

/////////

// Append a formatted string to another string.
//
// Note that 'string' must be mutable, it is a fatal runtime error if it is not.
OXT_DLLEXPORT bool OXTStringAppendFormat(OXTStringRef string, const char *format, ...);
OXT_DLLEXPORT bool OXTStringAppendFormatV(OXTStringRef string, const char *format, va_list args);

//////////

OXT_DLLEXPORT bool OXTStringSplit(OXTStringRef string, OXTStringRef element_del, OXTStringRef key_del, OXTStringOptions options, OXTArrayRef& r_array);
OXT_DLLEXPORT bool OXTStringSplitColumn(OXTStringRef string, OXTStringRef col_del, OXTStringRef row_del, OXTStringOptions options, OXTArrayRef& r_array);

//////////

// Proper list versions of string splitting
OXT_DLLEXPORT bool OXTStringSplitByDelimiter(OXTStringRef self, OXTStringRef p_elem_del, OXTStringOptions p_options, OXTProperListRef& r_list);

//////////

// Converts two surrogate pair code units into a codepoint
OXT_DLLEXPORT codepoint_t OXTStringSurrogatesToCodepoint(unichar_t p_lead, unichar_t p_trail);

// Converts a codepoint to UTF-16 code units and returns the number of units
OXT_DLLEXPORT unsigned int OXTStringCodepointToSurrogates(codepoint_t, unichar_t (&r_units)[2]);

// Returns true if the code unit at the given index and the next code unit form
// a valid surrogate pair. Lone lead or trail code units are not valid pairs.
OXT_DLLEXPORT bool OXTStringIsValidSurrogatePair(OXTStringRef, uindex_t);

// Returns true if the codeunit at the given index in the string is the
// beginning of a new grapheme cluster.
OXT_DLLEXPORT bool OXTStringIsGraphemeClusterBoundary(OXTStringRef, uindex_t);
    
//////////

// Normalises a string into the requested form
OXT_DLLEXPORT bool OXTStringNormalizedCopyNFC(OXTStringRef, OXTStringRef&);
OXT_DLLEXPORT bool OXTStringNormalizedCopyNFD(OXTStringRef, OXTStringRef&);
OXT_DLLEXPORT bool OXTStringNormalizedCopyNFKC(OXTStringRef, OXTStringRef&);
OXT_DLLEXPORT bool OXTStringNormalizedCopyNFKD(OXTStringRef, OXTStringRef&);

//////////

// Utility to avoid multiple number conversion from a string when possible
OXT_DLLEXPORT bool OXTStringSetNumericValue(OXTStringRef self, double p_value);
OXT_DLLEXPORT bool OXTStringGetNumericValue(OXTStringRef self, double &r_value);

// The counterpart of the above for a string which has been found not to be a
// number: once marked, the conversion need not be attempted again. As with the
// numeric value, only an immutable string can be marked (false is returned
// for a mutable one) and the mark goes when the string's contents change.
OXT_DLLEXPORT bool OXTStringSetIsNotNumeric(OXTStringRef self);
OXT_DLLEXPORT bool OXTStringIsNotNumeric(OXTStringRef self);

// OXT-Beyond: where an integer is made of a text that is a number, such as "2.7", it is rounded (3)
// if nobody had asked for the number before, and its fraction is cut off (2) if somebody had. Scripts
// may go by either. A text that was rounded is marked, so that it still is after its number has been
// asked for. Only an immutable string can be marked, and OXTStringSetNumericValue takes the mark away.
OXT_DLLEXPORT bool OXTStringSetIsRounded(OXTStringRef self);
OXT_DLLEXPORT bool OXTStringIsRounded(OXTStringRef self);

enum OXTStringLineEndingStyle
{
    kOXTStringLineEndingStyleLF,
    kOXTStringLineEndingStyleCR,
    kOXTStringLineEndingStyleCRLF,
#if defined(__CRLF__)
    kOXTStringLineEndingStyleLegacyNative = kOXTStringLineEndingStyleCRLF,
#elif defined(__CR__)
    kOXTStringLineEndingStyleLegacyNative = kOXTStringLineEndingStyleCR,
#elif defined(__LF__)
    kOXTStringLineEndingStyleLegacyNative = kOXTStringLineEndingStyleLF,
#else
#error Unknown default line ending style (no __CRLF__, __CR__, __LF__ definition)
#endif
};

typedef uint32_t OXTStringLineEndingOptions;
enum
{
  /* Normalize any occurrence of PS (paragraph separator) to the specified line-ending style */
  kOXTStringLineEndingOptionNormalizePSToLineEnding = 1 << 0,
  /* Normalize any occurrence of LS (line separator) to VT (vertical tab) */
  kOXTStringLineEndingOptionNormalizeLSToVT = 1 << 1,
};

// Converts LF, CR, CRLF line endings in p_input to p_to_style line endings and
// places the result into r_output. PS to p_to_style and LS to VTAB conversions
// are performed if the appropriate flags are set in p_options. Detected line
// endings of p_input are returned in r_original_style.
OXT_DLLEXPORT bool
OXTStringNormalizeLineEndings(OXTStringRef p_input, 
                             OXTStringLineEndingStyle p_to_style, 
                             OXTStringLineEndingOptions p_options,
                             OXTStringRef& r_output, 
                             OXTStringLineEndingStyle* r_original_style);

////////////////////////////////////////////////////////////////////////////////
//
//  NAME DEFINITIONS
//

// Like OXTSTR but for NameRefs
OXT_DLLEXPORT OXTNameRef OXTNAME(const char *);

// Create a name using the given string.
OXT_DLLEXPORT bool OXTNameCreate(OXTStringRef string, OXTNameRef& r_name);
// Create a name using chars.
OXT_DLLEXPORT bool OXTNameCreateWithChars(const unichar_t *chars, uindex_t count, OXTNameRef& r_name);
// Create a name using native chars.
OXT_DLLEXPORT bool OXTNameCreateWithNativeChars(const char_t *chars, uindex_t count, OXTNameRef& r_name);
// Create a name using an index
OXT_DLLEXPORT bool OXTNameCreateWithIndex(index_t p_index, OXTNameRef& r_name);
    
// Create a name using the given string, releasing the original.
OXT_DLLEXPORT bool OXTNameCreateAndRelease(OXTStringRef string, OXTNameRef& r_name);

// Looks for an existing name matching the given string.
OXT_DLLEXPORT OXTNameRef OXTNameLookupCaseless(OXTStringRef string);
// Looks for an existing name matching the given index.
OXT_DLLEXPORT OXTNameRef OXTNameLookupIndex(index_t p_index);

// Returns a unsigned integer which can be used to order a table for a binary
// search.
OXT_DLLEXPORT uintptr_t OXTNameGetCaselessSearchKey(OXTNameRef name);

// Returns the string content of the name.
OXT_DLLEXPORT OXTStringRef OXTNameGetString(OXTNameRef name);

// Returns true if the given name is the empty name.
OXT_DLLEXPORT bool OXTNameIsEmpty(OXTNameRef name);

// Returns true if the names are equal under the options specified by options.
OXT_DLLEXPORT bool OXTNameIsEqualTo(OXTNameRef left, OXTNameRef right, OXTStringOptions p_options);

// Returns true if the names are equal caselessly.
OXT_DLLEXPORT bool OXTNameIsEqualToCaseless(OXTNameRef left, OXTNameRef right);

// The empty name object;
OXT_DLLEXPORT extern OXTNameRef kOXTEmptyName;

OXT_DLLEXPORT extern OXTNameRef kOXTTrueName;
OXT_DLLEXPORT extern OXTNameRef kOXTFalseName;

////////////////////////////////////////////////////////////////////////////////
//
//  DATA DEFINITIONS
//
// Immutable data methods

OXT_DLLEXPORT extern OXTDataRef kOXTEmptyData;

OXT_DLLEXPORT bool OXTDataCreateWithBytes(const byte_t *p_bytes, uindex_t p_byte_count, OXTDataRef& r_data);
OXT_DLLEXPORT bool OXTDataCreateWithBytesAndRelease(byte_t *p_bytes, uindex_t p_byte_count, OXTDataRef& r_data);

// Creates data from existing data. The first variant exists to provide an
// optimised implementation in the (very common) case of only two DataRefs.
OXT_DLLEXPORT bool OXTDataCreateWithData(OXTDataRef& r_string, OXTDataRef p_one, OXTDataRef p_two);
//OXT_DLLEXPORT bool OXTDataCreateWithData(OXTDataRef& r_string, OXTDataRef p_one, OXTDataRef p_two, OXTDataRef p_three, ...);

OXT_DLLEXPORT bool OXTDataConvertStringToData(OXTStringRef string, OXTDataRef& r_data);

OXT_DLLEXPORT bool OXTDataIsEmpty(OXTDataRef p_data);

OXT_DLLEXPORT uindex_t OXTDataGetLength(OXTDataRef p_data);
/* Return a pointer to the data string's underlying byte array.  Note
 * that if p_data is empty (i.e. has length zero) then
 * OXTDataGetBytePtr() may return null. */
OXT_DLLEXPORT const byte_t *OXTDataGetBytePtr(OXTDataRef p_data);

OXT_DLLEXPORT byte_t OXTDataGetByteAtIndex(OXTDataRef p_data, uindex_t p_index);

OXT_DLLEXPORT hash_t OXTDataHash(OXTDataRef p_data);
OXT_DLLEXPORT bool OXTDataIsEqualTo(OXTDataRef p_left, OXTDataRef p_right);

OXT_DLLEXPORT compare_t OXTDataCompareTo(OXTDataRef p_left, OXTDataRef p_right);

// Mutable data methods

OXT_DLLEXPORT bool OXTDataCreateMutable(uindex_t p_initial_capacity, OXTDataRef& r_data);

OXT_DLLEXPORT bool OXTDataCopy(OXTDataRef p_data, OXTDataRef& r_new_data);
OXT_DLLEXPORT bool OXTDataCopyAndRelease(OXTDataRef p_data, OXTDataRef& r_new_data);
OXT_DLLEXPORT bool OXTDataMutableCopy(OXTDataRef p_data, OXTDataRef& r_mutable_data);
OXT_DLLEXPORT bool OXTDataMutableCopyAndRelease(OXTDataRef p_data, OXTDataRef& r_mutable_data);

OXT_DLLEXPORT bool OXTDataCopyRange(OXTDataRef data, OXTRange range, OXTDataRef& r_new_data);
OXT_DLLEXPORT bool OXTDataCopyRangeAndRelease(OXTDataRef data, OXTRange range, OXTDataRef& r_new_data);
OXT_DLLEXPORT bool OXTDataMutableCopyRange(OXTDataRef data, OXTRange range, OXTDataRef& r_new_data);
OXT_DLLEXPORT bool OXTDataMutableCopyRangeAndRelease(OXTDataRef data, OXTRange range, OXTDataRef& r_new_data);

OXT_DLLEXPORT bool OXTDataIsMutable(const OXTDataRef p_data);

OXT_DLLEXPORT bool OXTDataAppend(OXTDataRef r_data, OXTDataRef p_suffix);
OXT_DLLEXPORT bool OXTDataAppendBytes(OXTDataRef r_data, const byte_t *p_bytes, uindex_t p_byte_count);
OXT_DLLEXPORT bool OXTDataAppendByte(OXTDataRef r_data, byte_t p_byte);

OXT_DLLEXPORT bool OXTDataPrepend(OXTDataRef r_data, OXTDataRef p_prefix);
OXT_DLLEXPORT bool OXTDataPrependBytes(OXTDataRef r_data, const byte_t *p_bytes, uindex_t p_byte_count);
OXT_DLLEXPORT bool OXTDataPrependByte(OXTDataRef r_data, byte_t p_byte);

OXT_DLLEXPORT bool OXTDataInsert(OXTDataRef r_data, uindex_t p_at, OXTDataRef p_new_data);
OXT_DLLEXPORT bool OXTDataInsertBytes(OXTDataRef self, uindex_t p_at, const byte_t *p_bytes, uindex_t p_byte_count);

OXT_DLLEXPORT bool OXTDataRemove(OXTDataRef r_data, OXTRange p_range);
OXT_DLLEXPORT bool OXTDataReplace(OXTDataRef r_data, OXTRange p_range, OXTDataRef p_new_data);
OXT_DLLEXPORT bool OXTDataReplaceBytes(OXTDataRef r_data, OXTRange p_range, const byte_t *p_new_data, uindex_t p_byte_count);

OXT_DLLEXPORT bool OXTDataReverse(OXTDataRef);

OXT_DLLEXPORT bool OXTDataPad(OXTDataRef data, byte_t byte, uindex_t count);

OXT_DLLEXPORT bool OXTDataContains(OXTDataRef p_data, OXTDataRef p_needle);
OXT_DLLEXPORT bool OXTDataBeginsWith(OXTDataRef p_data, OXTDataRef p_needle);
OXT_DLLEXPORT bool OXTDataEndsWith(OXTDataRef p_data, OXTDataRef p_needle);

OXT_DLLEXPORT bool OXTDataFirstIndexOf(OXTDataRef p_data, OXTDataRef p_chunk, OXTRange t_range, uindex_t& r_index);
OXT_DLLEXPORT bool OXTDataLastIndexOf(OXTDataRef p_data, OXTDataRef p_chunk, OXTRange t_range, uindex_t& r_index);

#if defined(__HAS_CORE_FOUNDATION__)
OXT_DLLEXPORT bool OXTDataCreateWithCFDataRef(CFDataRef p_cf_data, OXTDataRef& r_data);
OXT_DLLEXPORT bool OXTDataConvertToCFDataRef(OXTDataRef p_data, CFDataRef& r_cf_data);
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  ARRAY DEFINITIONS
//

OXT_DLLEXPORT extern OXTArrayRef kOXTEmptyArray;

// Create an immutable array containing the given keys and values.
OXT_DLLEXPORT bool OXTArrayCreate(bool case_sensitive, const OXTNameRef *keys, const OXTValueRef *values, uindex_t length, OXTArrayRef& r_array);

// Create an empty mutable array.
OXT_DLLEXPORT bool OXTArrayCreateMutable(OXTArrayRef& r_array);

// Make an immutable copy of the given array. If the 'copy and release' form is
// used then the original array is released (has its reference count reduced by
// one).
OXT_DLLEXPORT bool OXTArrayCopy(OXTArrayRef array, OXTArrayRef& r_new_array);
OXT_DLLEXPORT bool OXTArrayCopyAndRelease(OXTArrayRef array, OXTArrayRef& r_new_array);

// Make a mutable copy of the given array. If the 'copy and release' form is
// used then the original array is released (has its reference count reduced by
// one).
OXT_DLLEXPORT bool OXTArrayMutableCopy(OXTArrayRef array, OXTArrayRef& r_new_array);
OXT_DLLEXPORT bool OXTArrayMutableCopyAndRelease(OXTArrayRef array, OXTArrayRef& r_new_array);

// Returns 'true' if the given array is mutable.
OXT_DLLEXPORT bool OXTArrayIsMutable(OXTArrayRef array);

// Returns the number of elements in the array.
OXT_DLLEXPORT uindex_t OXTArrayGetCount(OXTArrayRef array);

// Fetch the value from the array with the given key. The returned value is
// not retained. If being stored elsewhere ValueCopy should be used to make an
// immutable copy first. If 'false' is returned it means the key was not found
// (in this case r_value is undefined).
OXT_DLLEXPORT bool OXTArrayFetchValue(OXTArrayRef array, bool case_sensitive, OXTNameRef key, OXTValueRef& r_value);
// Store the given value into the array. The value is copied appropriately so
// that the original can still be modified without affecting the copy in the
// array.
OXT_DLLEXPORT bool OXTArrayStoreValue(OXTArrayRef array, bool case_sensitive, OXTNameRef key, OXTValueRef value);
// Remove the given key from the array.
OXT_DLLEXPORT bool OXTArrayRemoveValue(OXTArrayRef array, bool case_sensitive, OXTNameRef key);

// Fetches index i in the given (sequence) array.
OXT_DLLEXPORT bool OXTArrayFetchValueAtIndex(OXTArrayRef array, index_t index, OXTValueRef& r_value);
// Store index i in the given (sequence) array.
OXT_DLLEXPORT bool OXTArrayStoreValueAtIndex(OXTArrayRef array, index_t index, OXTValueRef value);
// Remove index i from the given (sequence) array.
OXT_DLLEXPORT bool OXTArrayRemoveValueAtIndex(OXTArrayRef array, index_t index);

// Fetch the value from the array on the given path. The returned value is
// not retained. If being stored elsewhere ValueCopy should be used to make an
// immutable copy first. If 'false' is returned it means the key was not found
// (in this case r_value is undefined).
OXT_DLLEXPORT bool OXTArrayFetchValueOnPath(OXTArrayRef array, bool case_sensitive, const OXTNameRef *path, uindex_t path_length, OXTValueRef& r_value);
// Store the given value into the array on the given path. The value is retained
// and not copied before being inserted.
OXT_DLLEXPORT bool OXTArrayStoreValueOnPath(OXTArrayRef array, bool case_sensitive, const OXTNameRef *path, uindex_t path_length, OXTValueRef value);
// Remove the value on the given path in the array.
OXT_DLLEXPORT bool OXTArrayRemoveValueOnPath(OXTArrayRef array, bool case_sensitive, const OXTNameRef *path, uindex_t path_length);

// Apply the callback function to each element of the array. Do not modify the
// array within the callback as this will cause undefined behavior.
typedef bool (*OXTArrayApplyCallback)(void *context, OXTArrayRef array, OXTNameRef key, OXTValueRef value);
OXT_DLLEXPORT bool OXTArrayApply(OXTArrayRef array, OXTArrayApplyCallback callback, void *context);

// Iterate through the array. 'iterator' should be initialized to zero the first
// time the method is called, and should then be called until it returns 'false'.
// A return value of 'false' means no further elements. Do not modify the array
// inbetween calls to Iterate as this will cause undefined behavior.
OXT_DLLEXPORT bool OXTArrayIterate(OXTArrayRef array, uintptr_t& iterator, OXTNameRef& r_key, OXTValueRef& r_value);

// Returns true if the given array is the empty array.
OXT_DLLEXPORT bool OXTArrayIsEmpty(OXTArrayRef self);

// OXT-Beyond: an array's kind mark, as LiveCode 11's script knows it: the
// array was made a sequence or a dictionary ("[...]" and "{...}", "as a
// sequence" and "as a dictionary"), or neither, as every array made before
// was. The mark is only that: nothing that compares, hashes, copies the
// elements of, or saves an array reads it, and an array with keys 1 to N
// is no less a sequence for having none. Copies of an array (OXTArrayCopy,
// OXTArrayMutableCopy and their 'and release' forms) keep its mark;
// arrays built anew have none.
enum OXTArrayKindMark
{
    kOXTArrayKindMarkNone,
    kOXTArrayKindMarkSequence,
    kOXTArrayKindMarkDictionary,
};

OXT_DLLEXPORT OXTArrayKindMark OXTArrayGetKindMark(OXTArrayRef self);
// Sets the mark of a mutable array.
OXT_DLLEXPORT bool OXTArraySetKindMark(OXTArrayRef self, OXTArrayKindMark p_mark);
// An immutable copy of the array with the given mark (the array itself,
// retained, when it is immutable and has that mark already). An empty one
// is never kOXTEmptyArray unless the mark is none.
OXT_DLLEXPORT bool OXTArrayCopyWithKindMark(OXTArrayRef self, OXTArrayKindMark p_mark, OXTArrayRef& r_new_array);

#if defined(__HAS_CORE_FOUNDATION__)
// If p_use_lists is true, then any arrays which look like sequences will be
// converted to OXTProperListRef / CFArrayRef (depending on direction).
    
OXT_DLLEXPORT bool OXTArrayCreateWithCFDictionaryRef(CFDictionaryRef p_cf_dictionary, bool p_use_lists, OXTArrayRef& r_array);
OXT_DLLEXPORT bool OXTArrayConvertToCFDictionaryRef(OXTArrayRef p_value, bool p_use_lists, CFDictionaryRef& r_cf_value); 
OXT_DLLEXPORT bool OXTArrayCreateWithCFArrayRef(CFArrayRef p_cf_array, bool p_use_lists, OXTArrayRef& r_array);
// Attempt to convert the array to a CFArrayRef. If the array cannot be
// converted, r_cf_value is set to nullptr and true is returned.
OXT_DLLEXPORT bool OXTArrayConvertToCFArrayRef(OXTArrayRef p_value, bool p_use_lists, CFArrayRef& r_cf_value);
#endif

// Attempt to convert the array to a properlist. If the array cannot be
// converted to a list, r_list is set to nullptr and true is returned.
OXT_DLLEXPORT bool OXTArrayConvertToProperList(OXTArrayRef p_array, OXTProperListRef& r_list);
    
////////////////////////////////////////////////////////////////////////////////
//
//  LIST DEFINITIONS
//

OXT_DLLEXPORT extern OXTListRef kOXTEmptyList;

// Create a list from a static list of values - NOT IMPLEMENTED YET.
// bool OXTListCreate(char delimiter, const OXTValueRef *values, uindex_t value_count, OXTListRef& r_list);

}

// Create a mutable list - initially empty.
bool OXTListCreateMutable(char_t delimiter, OXTListRef& r_list);
bool OXTListCreateMutable(OXTStringRef p_delimiter, OXTListRef& r_list);

extern "C" {

// Eventually this will accept any value type, but for now - just strings, names, and booleans.
OXT_DLLEXPORT bool OXTListAppend(OXTListRef list, OXTValueRef value);

// Append a substring to the list.
OXT_DLLEXPORT bool OXTListAppendSubstring(OXTListRef list, OXTStringRef value, OXTRange range);

// Append a sequence of native chars as an element.
OXT_DLLEXPORT bool OXTListAppendNativeChars(OXTListRef list, const char_t *chars, uindex_t char_count);

// Append a formatted string as an element.
OXT_DLLEXPORT bool OXTListAppendFormat(OXTListRef list, const char *format, ...);

// Make an immutable copy of the list.
OXT_DLLEXPORT bool OXTListCopy(OXTListRef list, OXTListRef& r_new_list);

// Makes an immutable copy of the list and release the list
OXT_DLLEXPORT bool OXTListCopyAndRelease(OXTListRef list, OXTListRef& r_new_list);

// Make a copy of the list as a string.
OXT_DLLEXPORT bool OXTListCopyAsString(OXTListRef list, OXTStringRef& r_string);

// Make an copy of the list as a string and release the list.
OXT_DLLEXPORT bool OXTListCopyAsStringAndRelease(OXTListRef list, OXTStringRef& r_string);

// Returns true if nothing has been added to the list
OXT_DLLEXPORT bool OXTListIsEmpty(OXTListRef list);

////////////////////////////////////////////////////////////////////////////////
//
//  SET DEFINITIONS
//

extern OXTSetRef kOXTEmptySet;

OXT_DLLEXPORT bool OXTSetCreateSingleton(uindex_t element, OXTSetRef& r_set);
OXT_DLLEXPORT bool OXTSetCreateWithIndices(uindex_t *elements, uindex_t element_count, OXTSetRef& r_set);
OXT_DLLEXPORT bool OXTSetCreateWithLimbsAndRelease(uindex_t *limbs, uindex_t limb_count, OXTSetRef& r_set);

OXT_DLLEXPORT bool OXTSetCreateMutable(OXTSetRef& r_set);

OXT_DLLEXPORT bool OXTSetCopy(OXTSetRef set, OXTSetRef& r_new_set);
OXT_DLLEXPORT bool OXTSetCopyAndRelease(OXTSetRef set, OXTSetRef& r_new_set);

OXT_DLLEXPORT bool OXTSetMutableCopy(OXTSetRef set, OXTSetRef& r_new_set);
OXT_DLLEXPORT bool OXTSetMutableCopyAndRelease(OXTSetRef set, OXTSetRef& r_new_set);

OXT_DLLEXPORT bool OXTSetIsMutable(OXTSetRef self);

OXT_DLLEXPORT bool OXTSetIsEmpty(OXTSetRef set);
OXT_DLLEXPORT bool OXTSetIsEqualTo(OXTSetRef set, OXTSetRef other_set);

OXT_DLLEXPORT bool OXTSetContains(OXTSetRef set, OXTSetRef other_set);
OXT_DLLEXPORT bool OXTSetIntersects(OXTSetRef set, OXTSetRef other_set);

OXT_DLLEXPORT bool OXTSetContainsIndex(OXTSetRef set, uindex_t index);

OXT_DLLEXPORT bool OXTSetIncludeIndex(OXTSetRef set, uindex_t index);
OXT_DLLEXPORT bool OXTSetExcludeIndex(OXTSetRef set, uindex_t index);

OXT_DLLEXPORT bool OXTSetUnion(OXTSetRef set, OXTSetRef other_set);
OXT_DLLEXPORT bool OXTSetDifference(OXTSetRef set, OXTSetRef other_set);
OXT_DLLEXPORT bool OXTSetIntersect(OXTSetRef set, OXTSetRef other_set);

OXT_DLLEXPORT bool OXTSetIterate(OXTSetRef set, uindex_t& x_iterator, uindex_t& r_element);
OXT_DLLEXPORT bool OXTSetList(OXTSetRef set, uindex_t*& r_element, uindex_t& r_element_count);

////////////////////////////////////////////////////////////////////////////////
//
//  RECORD DEFINITIONS
//

OXT_DLLEXPORT bool OXTRecordCreate(OXTTypeInfoRef typeinfo, const OXTValueRef *values, uindex_t value_count, OXTRecordRef& r_record);

OXT_DLLEXPORT bool OXTRecordCreateMutable(OXTTypeInfoRef p_typeinfo, OXTRecordRef& r_record);

OXT_DLLEXPORT bool OXTRecordCopy(OXTRecordRef record, OXTRecordRef& r_new_record);
OXT_DLLEXPORT bool OXTRecordCopyAndRelease(OXTRecordRef record, OXTRecordRef& r_new_record);

OXT_DLLEXPORT bool OXTRecordMutableCopy(OXTRecordRef record, OXTRecordRef& r_new_record);
OXT_DLLEXPORT bool OXTRecordMutableCopyAndRelease(OXTRecordRef record, OXTRecordRef& r_new_record);

OXT_DLLEXPORT bool OXTRecordIsMutable(OXTRecordRef self);

OXT_DLLEXPORT bool OXTRecordFetchValue(OXTRecordRef record, OXTNameRef field, OXTValueRef& r_value);
OXT_DLLEXPORT bool OXTRecordStoreValue(OXTRecordRef record, OXTNameRef field, OXTValueRef value);

OXT_DLLEXPORT bool OXTRecordEncodeAsArray(OXTRecordRef record, OXTArrayRef & r_array);
OXT_DLLEXPORT bool OXTRecordDecodeFromArray(OXTArrayRef array, OXTTypeInfoRef p_typeinfo, OXTRecordRef & r_record);

OXT_DLLEXPORT bool OXTRecordIterate(OXTRecordRef record, uintptr_t& x_iterator, OXTNameRef& r_field, OXTValueRef& r_value);
    
////////////////////////////////////////////////////////////////////////////////
//
//  HANDLER DEFINITIONS
//

enum OXTHandlerQueryType
{
    kOXTHandlerQueryTypeNone,
    kOXTHandlerQueryTypeObjcSelector,
};
    
struct OXTHandlerCallbacks
{
    size_t size;
    void (*release)(void *context);
    bool (*invoke)(void *context, OXTValueRef *arguments, uindex_t argument_count, OXTValueRef& r_value);
	bool (*describe)(void *context, OXTStringRef& r_desc);
    bool (*query)(void *context, OXTHandlerQueryType type, void *r_info);
};

OXT_DLLEXPORT bool OXTHandlerCreate(OXTTypeInfoRef typeinfo, const OXTHandlerCallbacks *callbacks, void *context, OXTHandlerRef& r_handler);

OXT_DLLEXPORT void *OXTHandlerGetContext(OXTHandlerRef handler);
OXT_DLLEXPORT const OXTHandlerCallbacks *OXTHandlerGetCallbacks(OXTHandlerRef handler);
    
/* Invoke the given handler with the specified arguments. If an error is thrown
 * then false is returned.
 * Note: The normal version must be called from the engine thread. Use
 *       ExternalInvoke if the current thread is unknown. */
OXT_DLLEXPORT bool OXTHandlerInvoke(OXTHandlerRef handler, OXTValueRef *arguments, uindex_t argument_count, OXTValueRef& r_value);
OXT_DLLEXPORT bool OXTHandlerExternalInvoke(OXTHandlerRef handler, OXTValueRef *arguments, uindex_t argument_count, OXTValueRef& r_value);

/* Invoke the given handler with the specified arguments. If an error is thrown
 * then the error object is returned.
 * Note: The normal version must be called from the engine thread. Use
 *       ExternalInvoke if the current thread is unknown. */
OXT_DLLEXPORT /*copy*/ OXTErrorRef OXTHandlerTryToInvokeWithList(OXTHandlerRef handler, OXTProperListRef& x_arguments, OXTValueRef& r_value);
OXT_DLLEXPORT /*copy*/ OXTErrorRef OXTHandlerTryToExternalInvokeWithList(OXTHandlerRef handler, OXTProperListRef& x_arguments, OXTValueRef& r_value);
   
/* Create a C function ptr which calls the given handler ref. The function ptr is
 * stored in the handler ref and is freed when it is. On 32-bit Win32, the calling
 * convention used is __cdecl. */
OXT_DLLEXPORT bool OXTHandlerGetFunctionPtr(OXTHandlerRef handler, void*& r_func_ptr);

/* Create a C function ptr with a specific ABI. The function ptr is stored in the
 * handler ref and is freed when it is. The ABI argument only has an effect on 32-bit
 * Win32, on all other platforms it is ignored. */
enum OXTHandlerAbiKind
{
	kOXTHandlerAbiDefault,
	kOXTHandlerAbiStdCall,
	kOXTHandlerAbiThisCall,
	kOXTHandlerAbiFastCall,
	kOXTHandlerAbiCDecl,
	kOXTHandlerAbiPascal,
	kOXTHandlerAbiRegister
};
OXT_DLLEXPORT bool OXTHandlerGetFunctionPtrWithAbi(OXTHandlerRef handler, OXTHandlerAbiKind p_convention, void*& r_func_ptr);

////////////////////////////////////////////////////////////////////////////////
//
//  ERROR DEFINITIONS
//

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTOutOfMemoryErrorTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTGenericErrorTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUnboundTypeErrorTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTUnimplementedErrorTypeInfo;

OXT_DLLEXPORT bool OXTErrorCreate(OXTTypeInfoRef typeinfo, OXTArrayRef info, OXTErrorRef& r_error);
OXT_DLLEXPORT bool OXTErrorCreateS(OXTErrorRef& r_error,
								 OXTTypeInfoRef typeinfo,
								 ...);
OXT_DLLEXPORT bool OXTErrorCreateV(OXTErrorRef& r_error,
								 OXTTypeInfoRef typeinfo,
								 va_list args);

OXT_DLLEXPORT bool OXTErrorCreateWithMessage(OXTTypeInfoRef typeinfo, OXTStringRef message, OXTArrayRef info, OXTErrorRef & r_error);
OXT_DLLEXPORT bool OXTErrorCreateWithMessageS(OXTErrorRef& r_error,
											OXTTypeInfoRef typeinfo,
											OXTStringRef message,
											...);
OXT_DLLEXPORT bool OXTErrorCreateWithMessageV(OXTErrorRef& r_error,
											OXTTypeInfoRef typeinfo,
											OXTStringRef message,
											va_list args);
	
OXT_DLLEXPORT bool OXTErrorUnwind(OXTErrorRef error, OXTValueRef target, uindex_t row, uindex_t column);

OXT_DLLEXPORT OXTNameRef OXTErrorGetDomain(OXTErrorRef error);
OXT_DLLEXPORT OXTArrayRef OXTErrorGetInfo(OXTErrorRef error);
OXT_DLLEXPORT OXTStringRef OXTErrorGetMessage(OXTErrorRef error);

OXT_DLLEXPORT uindex_t OXTErrorGetDepth(OXTErrorRef error);
OXT_DLLEXPORT OXTValueRef OXTErrorGetTargetAtLevel(OXTErrorRef error, uindex_t level);
OXT_DLLEXPORT uindex_t OXTErrorGetRowAtLevel(OXTErrorRef error, uindex_t row);
OXT_DLLEXPORT uindex_t OXTErrorGetColumnAtLevel(OXTErrorRef error, uindex_t column);

// Create and throw an error. The arguments are used to build the info dictionary.
// They should be a sequence of pairs (const char *key, OXTValueRef value), and finish
// with nil.
OXT_DLLEXPORT bool OXTErrorCreateAndThrow(OXTTypeInfoRef typeinfo, ...);

OXT_DLLEXPORT bool OXTErrorCreateAndThrowWithMessage(OXTTypeInfoRef typeinfo, OXTStringRef message_format, ...);
    
// Throw the given error code (local to the current thread).
OXT_DLLEXPORT bool OXTErrorThrow(OXTErrorRef error);

// Catch the current error code (on the current thread) if any and clear it.
OXT_DLLEXPORT bool OXTErrorCatch(OXTErrorRef& r_error);

// Resets the error state on the current thread. This call is equivalent to:
//     OXTAutoErrorRef t_error;
//     OXTErrorCatach(&t_error);
OXT_DLLEXPORT void OXTErrorReset(void);

// Returns true if there is an error pending on the current thread.
OXT_DLLEXPORT bool OXTErrorIsPending(void);

// Returns true if the pending error is that there was no memory (OXTErrorThrowOutOfMemory).
OXT_DLLEXPORT bool OXTErrorIsOutOfMemoryPending(void);

// Returns any pending error (on the current thread) without clearing it.
OXT_DLLEXPORT OXTErrorRef OXTErrorPeek(void);


// Throw an out of memory error.
OXT_DLLEXPORT bool OXTErrorThrowOutOfMemory(void);
    
// Throw an unbound type error.
OXT_DLLEXPORT bool OXTErrorThrowUnboundType(OXTTypeInfoRef type);
    
// Throw an unimplemented error.
OXT_DLLEXPORT bool OXTErrorThrowUnimplemented(OXTStringRef thing);

// Throw a generic runtime error (one that hasn't had a class made for it yet).
// The message argument is optional (nil if no message).
OXT_DLLEXPORT bool OXTErrorThrowGeneric(OXTStringRef message);
    
// Throw a generic runtime error with formatted message.
OXT_DLLEXPORT bool OXTErrorThrowGenericWithMessage(OXTStringRef message, ...);

// For the last step of a function that LiveCode Builder code calls, and that has no result to say
// how it went. Who calls it looks for a pending error before anything else, so there has to be one
// if the step failed. Want of memory has left its own.
inline void OXTOrThrow(bool p_is_done)
{
	if (!p_is_done && !OXTErrorIsPending())
		OXTErrorThrowGeneric(nil);
}

////////////////////////////////////////////////////////////////////////////////
//
//  FOREIGN DEFINITIONS
//

OXT_DLLEXPORT extern OXTTypeInfoRef kOXTForeignImportErrorTypeInfo;
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTForeignExportErrorTypeInfo;

OXT_DLLEXPORT bool OXTForeignValueCreate(OXTTypeInfoRef typeinfo, void *contents, OXTForeignValueRef& r_value);
OXT_DLLEXPORT bool OXTForeignValueCreateAndRelease(OXTTypeInfoRef typeinfo, void *contents, OXTForeignValueRef& r_value);

OXT_DLLEXPORT void *OXTForeignValueGetContentsPtr(OXTValueRef value);

OXT_DLLEXPORT bool OXTForeignValueExport(OXTTypeInfoRef typeinfo, OXTValueRef value, OXTForeignValueRef& r_value);

////////////////////////////////////////////////////////////////////////////////
//
//  STREAM DEFINITIONS
//

// Basic stream creation.

struct OXTStreamCallbacks
{
	// Cleanup all resources associated with the stream.
	void (*destroy)(OXTStreamRef stream);
	// Returns true if attempting to read or write anymore will result in eof.
	bool (*is_finished)(OXTStreamRef stream, bool& r_finished);
	// Get the number of bytes available for read on the stream immediately
	// without needing to block (or hitting eof).
	bool (*get_available_for_read)(OXTStreamRef stream, size_t& r_amount);
	// Read the given number of bytes in the buffer - this call only succeeds
	// if amount bytes are successfully read.
	bool (*read)(OXTStreamRef stream, void *buffer, size_t amount);
	// Get the number of bytes available for writing to the stream immediately
	// without needing to block (or hitting eof).
	bool (*get_available_for_write)(OXTStreamRef stream, size_t& r_amount);
	// Write the given number of bytes to the stream - this call only succeeds
	// if amount bytes are successfully written.
	bool (*write)(OXTStreamRef stream, const void *buffer, size_t amount);
	// Skip the given number of bytes - this call only suceeds if there are amount
	// bytes to skip.
	bool (*skip)(OXTStreamRef stream, size_t amount);
	// Record the current location in the stream and ensure that as long as no
	// more than 'limit' bytes are read, 'reset' can be called to return to the
	// mark.
	bool (*mark)(OXTStreamRef stream, size_t limit);
	// Return the stream to the previously 'marked' position.
	bool (*reset)(OXTStreamRef stream);
	// Return the stream position.
	bool (*tell)(OXTStreamRef stream, filepos_t& r_position);
	// Set the stream position - position must be within the extent of the stream,
	// attempts to seek past the end of the stream is an error.
	bool (*seek)(OXTStreamRef stream, filepos_t position);
};

enum
{
	kOXTStreamHeaderSize = sizeof(OXTStreamCallbacks *)
};

// Create a stream running using the giving callbacks. Note that the lifetime
// of 'callbacks' must exceed that of the stream.
OXT_DLLEXPORT bool OXTStreamCreate(const OXTStreamCallbacks *callbacks, size_t extra_bytes, OXTStreamRef& r_stream);

// Fetch the callback pointer attached to the stream - this can be used for type-
// checking.
OXT_DLLEXPORT const OXTStreamCallbacks *OXTStreamGetCallbacks(OXTStreamRef stream);

// Fetch the start of the 'extra bytes' for the stream.
OXT_DLLEXPORT inline void *OXTStreamGetExtraBytesPtr(OXTStreamRef stream) { return ((uint8_t *)OXTValueGetExtraBytesPtr(stream)) + kOXTStreamHeaderSize; }

// Memory-based input stream

// Create a read-only stream targetting a memory block. The lifetime of the
// memory block must exceed that of the stream.
OXT_DLLEXPORT bool OXTMemoryInputStreamCreate(const void *block, size_t size, OXTStreamRef& r_stream);

// Memory-based output stream

// Create a write-only stream that outputs to memory.
OXT_DLLEXPORT bool OXTMemoryOutputStreamCreate(OXTStreamRef& r_stream);
// Finish the memory output and return the buffer. The stream will continue
// to work, but will be reset to empty and a new buffer accumulated.
OXT_DLLEXPORT bool OXTMemoryOutputStreamFinish(OXTStreamRef stream, void*& r_buffer, size_t& r_size);

// Capabilities

// If a stream is readable it means that the 'Read' method work.
OXT_DLLEXPORT bool OXTStreamIsReadable(OXTStreamRef stream);
// If a stream is writable it means that the 'Write' method works.
OXT_DLLEXPORT bool OXTStreamIsWritable(OXTStreamRef stream);
// If a stream is markable it means that the stream supports the 'Mark' and
// 'Reset' methods.
OXT_DLLEXPORT bool OXTStreamIsMarkable(OXTStreamRef stream);
// If a stream is seekable it means that the stream supports the 'Tell' and
// 'Seek' methods.
OXT_DLLEXPORT bool OXTStreamIsSeekable(OXTStreamRef stream);

// Readable streams

// Returns the number of bytes available on the stream without blocking (or
// hitting eof).
OXT_DLLEXPORT bool OXTStreamGetAvailableForRead(OXTStreamRef stream, size_t& r_available);
// Attempt to read 'amount' bytes into the given buffer.
OXT_DLLEXPORT bool OXTStreamRead(OXTStreamRef stream, void *buffer, size_t amount);

// Returns the number of bytes space available on the stream for writing
// without blocking.
OXT_DLLEXPORT bool OXTStreamGetAvailableForWrite(OXTStreamRef stream, size_t& r_available);
// Attempt to write 'amount' bytes to the output stream.
OXT_DLLEXPORT bool OXTStreamWrite(OXTStreamRef stream, const void *buffer, size_t amount);

// Readable and writable streams.

// If reading or writing a single byte would result in failure due to end of
// file, 'finished' will contain true.
OXT_DLLEXPORT bool OXTStreamIsFinished(OXTStreamRef stream, bool& r_finished);

// Attempt to skip 'amount' bytes. This call only succeeds if the stream pointer
// is 'amount' bytes away from eod.
OXT_DLLEXPORT bool OXTStreamSkip(OXTStreamRef stream, size_t amount);

// Markable streams only

// Record the current location in the stream. If the stream head moves no further
// than 'read_limit' bytes forward, then the 'Reset' method will allow a return to
// the mark.
OXT_DLLEXPORT bool OXTStreamMark(OXTStreamRef stream, size_t read_limit);
// Reset the stream to the last recorded mark.
OXT_DLLEXPORT bool OXTStreamReset(OXTStreamRef stream);

// Seekable streams only

// Fetch the current stream position.
OXT_DLLEXPORT bool OXTStreamTell(OXTStreamRef stream, filepos_t& r_position);
// Set the current stream position.
OXT_DLLEXPORT bool OXTStreamSeek(OXTStreamRef stream, filepos_t position);

// Simple byte-based serialization / unserialization functions. These are all
// wrappers around read/write, and assume no higher-level structure.

// Fixed-size unsigned and signed integer functions.
OXT_DLLEXPORT bool OXTStreamReadUInt8(OXTStreamRef stream, uint8_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadUInt16(OXTStreamRef stream, uint16_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadUInt32(OXTStreamRef stream, uint32_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadUInt64(OXTStreamRef stream, uint64_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadInt8(OXTStreamRef stream, int8_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadInt16(OXTStreamRef stream, int16_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadInt32(OXTStreamRef stream, int32_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadInt64(OXTStreamRef stream, int64_t& r_value);

OXT_DLLEXPORT bool OXTStreamWriteUInt8(OXTStreamRef stream, uint8_t value);
OXT_DLLEXPORT bool OXTStreamWriteUInt16(OXTStreamRef stream, uint16_t value);
OXT_DLLEXPORT bool OXTStreamWriteUInt32(OXTStreamRef stream, uint32_t value);
OXT_DLLEXPORT bool OXTStreamWriteUInt64(OXTStreamRef stream, uint64_t value);
OXT_DLLEXPORT bool OXTStreamWriteInt8(OXTStreamRef stream, int8_t value);
OXT_DLLEXPORT bool OXTStreamWriteInt16(OXTStreamRef stream, int16_t value);
OXT_DLLEXPORT bool OXTStreamWriteInt32(OXTStreamRef stream, int32_t value);
OXT_DLLEXPORT bool OXTStreamWriteInt64(OXTStreamRef stream, int64_t value);

// Variable-sized unsigned and signing integer functions. These methods use
// the top-bit of successive bytes to indicate whether more bytes follow - each
// byte encodes 7 bits of information.
OXT_DLLEXPORT bool OXTStreamReadCompactUInt32(OXTStreamRef stream, uint32_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadCompactUInt64(OXTStreamRef stream, uint64_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadCompactSInt32(OXTStreamRef stream, uint32_t& r_value);
OXT_DLLEXPORT bool OXTStreamReadCompactSInt64(OXTStreamRef stream, uint64_t& r_value);

// Fixed-size binary-floating point functions.
OXT_DLLEXPORT bool OXTStreamReadFloat(OXTStreamRef stream, float& r_value);
OXT_DLLEXPORT bool OXTStreamReadDouble(OXTStreamRef stream, double& r_value);

OXT_DLLEXPORT bool OXTStreamWriteFloat(OXTStreamRef stream, float value);
OXT_DLLEXPORT bool OXTStreamWriteDouble(OXTStreamRef stream, double value);

// Known valueref functions - these assume the given type is present.
OXT_DLLEXPORT bool OXTStreamReadBoolean(OXTStreamRef stream, OXTBooleanRef& r_boolean);
OXT_DLLEXPORT bool OXTStreamReadNumber(OXTStreamRef stream, OXTNumberRef& r_number);
OXT_DLLEXPORT bool OXTStreamReadName(OXTStreamRef stream, OXTNameRef& r_name);
OXT_DLLEXPORT bool OXTStreamReadString(OXTStreamRef stream, OXTStringRef& r_string);
OXT_DLLEXPORT bool OXTStreamReadArray(OXTStreamRef stream, OXTArrayRef& r_array);
OXT_DLLEXPORT bool OXTStreamReadSet(OXTStreamRef stream, OXTSetRef& r_set);

// Variant valueref functions - these tag the data with the type, allowing
// easy encoding/decoding of any value type (that supports serialization).
OXT_DLLEXPORT bool OXTStreamReadValue(OXTStreamRef stream, OXTValueRef& r_value);

////////////////////////////////////////////////////////////////////////////////
//
//  PROPER LIST DEFINITIONS
//

// The type describing options for list sorting.
typedef uint32_t OXTProperListSortType;
enum
{
	// Sort using a codepoint by codepoint comparison.
	kOXTProperListSortTypeText = 0,
	// Sort using a byte by byte comparison.
	kOXTProperListSortTypeBinary = 1,
    // Sort by collation according to the system locale.
	kOXTProperListSortTypeInternational = 2,
	// Sorts numerically
	kOXTProperListSortTypeNumeric = 3,
    // Sorts chronologically by date / time
	kOXTProperListSortTypeDateTime = 4,
};

/////////

OXT_DLLEXPORT extern OXTProperListRef kOXTEmptyProperList;

// Create an immutable list containing the given values.
OXT_DLLEXPORT bool OXTProperListCreate(const OXTValueRef *values, uindex_t length, OXTProperListRef& r_list);

// Create an immutable list containing valuerefs built from a sequence of
// raw values. The raw values should be sequential in memory, size(type) apart.
// If the foreign type does not bridge (has no import method), then a boxed
// foreign value is created (OXTForeignValueRef).
OXT_DLLEXPORT bool OXTProperListCreateWithForeignValues(OXTTypeInfoRef type, const void *values, uindex_t value_count, OXTProperListRef& r_list);

// Create a c-array of foreign values from the given list. The original list is
// not released. Ownership of the foreign value array is passed to the caller.
// p_typeinfo must be a foreign typeinfo. If any value in the list is not of the
// given type, or cannot be exported as that type, this returns false.
OXT_DLLEXPORT bool OXTProperListConvertToForeignValues(OXTProperListRef list, OXTTypeInfoRef p_typeinfo, void*& r_values_ptr, uindex_t& r_values_count);
    
// Create an empty mutable list.
OXT_DLLEXPORT bool OXTProperListCreateMutable(OXTProperListRef& r_list);

// Create an immutable list taking ownership of the given array of
// values.  Takes ownership of both the underlying OXTValueRef
// references, and the p_values buffer.
bool OXTProperListCreateAndRelease(OXTValueRef *p_values, uindex_t p_length, OXTProperListRef& r_list);
    
// Make an immutable copy of the given list. If the 'copy and release' form is
// used then the original list is released (has its reference count reduced by
// one).
OXT_DLLEXPORT bool OXTProperListCopy(OXTProperListRef list, OXTProperListRef& r_new_list);
OXT_DLLEXPORT bool OXTProperListCopyAndRelease(OXTProperListRef list, OXTProperListRef& r_new_list);

// Make a mutable copy of the given list. If the 'copy and release' form is
// used then the original list is released (has its reference count reduced by
// one).
OXT_DLLEXPORT bool OXTProperListMutableCopy(OXTProperListRef list, OXTProperListRef& r_new_list);
OXT_DLLEXPORT bool OXTProperListMutableCopyAndRelease(OXTProperListRef list, OXTProperListRef& r_new_list);

// Returns 'true' if the given list is mutable.
OXT_DLLEXPORT bool OXTProperListIsMutable(OXTProperListRef list);

// Returns the number of elements in the list.
OXT_DLLEXPORT uindex_t OXTProperListGetLength(OXTProperListRef list);

// Returns true if the given list is the empty list.
OXT_DLLEXPORT bool OXTProperListIsEmpty(OXTProperListRef list);

// Iterate over the elements in the list.
OXT_DLLEXPORT bool OXTProperListIterate(OXTProperListRef list, uintptr_t& x_iterator, OXTValueRef& r_element);

// Apply the callback to each element of list. The contents should not be modified.
typedef bool (*OXTProperListApplyCallback)(void *context, OXTValueRef element);
OXT_DLLEXPORT bool OXTProperListApply(OXTProperListRef list, OXTProperListApplyCallback p_callback, void *context);

// Apply the callback to each element of list to create a new list.
typedef bool (*OXTProperListMapCallback)(void *context, OXTValueRef element, OXTValueRef& r_new_element);
OXT_DLLEXPORT bool OXTProperListMap(OXTProperListRef list, OXTProperListMapCallback p_callback, OXTProperListRef& r_new_list, void *context);

// Sort list by comparing elements using the provided callback.
typedef compare_t (*OXTProperListQuickSortCallback)(const OXTValueRef *left, const OXTValueRef *right);
OXT_DLLEXPORT bool OXTProperListSort(OXTProperListRef list, bool p_reverse, OXTProperListQuickSortCallback p_callback);

typedef compare_t (*OXTProperListCompareElementCallback)(void *context, const OXTValueRef left, const OXTValueRef right);
OXT_DLLEXPORT bool OXTProperListStableSort(OXTProperListRef list, bool p_reverse, OXTProperListCompareElementCallback p_callback, void *context);

OXT_DLLEXPORT bool OXTProperListReverse(OXTProperListRef list);

// Fetch the first element of the list. The returned value is not retained.
OXT_DLLEXPORT OXTValueRef OXTProperListFetchHead(OXTProperListRef list);
OXT_DLLEXPORT // Fetch the last element of the list. The returned value is not retained.
OXTValueRef OXTProperListFetchTail(OXTProperListRef list);
// Fetch the element of the list at the specified index. The returned value is not retained.
OXT_DLLEXPORT OXTValueRef OXTProperListFetchElementAtIndex(OXTProperListRef list, uindex_t p_index);

// Copy the elements at the specified range as a list.
OXT_DLLEXPORT bool OXTProperListCopySublist(OXTProperListRef list, OXTRange p_range, OXTProperListRef& r_elements);

OXT_DLLEXPORT bool OXTProperListPushElementOntoFront(OXTProperListRef list, OXTValueRef p_value);
OXT_DLLEXPORT bool OXTProperListPushElementOntoBack(OXTProperListRef list, OXTValueRef p_value);
// Pushes all of the values in p_values onto the end of the list
OXT_DLLEXPORT bool OXTProperListPushElementsOntoFront(OXTProperListRef self, const OXTValueRef *p_values, uindex_t p_length);
OXT_DLLEXPORT bool OXTProperListPushElementsOntoBack(OXTProperListRef self, const OXTValueRef *p_values, uindex_t p_length);

OXT_DLLEXPORT bool OXTProperListAppendList(OXTProperListRef list, OXTProperListRef p_value);

// The returned value is owned by the caller.
OXT_DLLEXPORT bool OXTProperListPopFront(OXTProperListRef list, OXTValueRef& r_value);
OXT_DLLEXPORT bool OXTProperListPopBack(OXTProperListRef list, OXTValueRef& r_value);

OXT_DLLEXPORT bool OXTProperListInsertElement(OXTProperListRef list, OXTValueRef p_value, index_t p_index);
OXT_DLLEXPORT bool OXTProperListInsertElements(OXTProperListRef list, const OXTValueRef *p_value, uindex_t p_length, index_t p_index);
OXT_DLLEXPORT bool OXTProperListInsertList(OXTProperListRef list, OXTProperListRef p_value, index_t p_index);

OXT_DLLEXPORT bool OXTProperListRemoveElement(OXTProperListRef list, uindex_t p_index);
OXT_DLLEXPORT bool OXTProperListRemoveElements(OXTProperListRef list, uindex_t p_start, uindex_t p_finish);

OXT_DLLEXPORT bool OXTProperListFirstIndexOfElement(OXTProperListRef list, OXTValueRef p_needle, uindex_t p_after, uindex_t& r_offset);
OXT_DLLEXPORT bool OXTProperListFirstIndexOfElementInRange(OXTProperListRef list, OXTValueRef p_needle, OXTRange p_range, uindex_t& r_offset);

OXT_DLLEXPORT bool OXTProperListLastIndexOfElementInRange(OXTProperListRef list, OXTValueRef p_needle, OXTRange p_range, uindex_t & r_offset);

OXT_DLLEXPORT bool OXTProperListFirstOffsetOfList(OXTProperListRef list, OXTProperListRef p_needle, uindex_t p_after, uindex_t& r_offset);
OXT_DLLEXPORT bool OXTProperListFirstOffsetOfListInRange(OXTProperListRef list, OXTProperListRef p_needle, OXTRange p_range, uindex_t & r_offset);
OXT_DLLEXPORT bool OXTProperListLastOffsetOfListInRange(OXTProperListRef list, OXTProperListRef p_needle, OXTRange p_range, uindex_t & r_offset);

OXT_DLLEXPORT bool OXTProperListIsEqualTo(OXTProperListRef list, OXTProperListRef p_other);

OXT_DLLEXPORT bool OXTProperListBeginsWithList(OXTProperListRef list, OXTProperListRef p_prefix);
OXT_DLLEXPORT bool OXTProperListEndsWithList(OXTProperListRef list, OXTProperListRef p_suffix);

OXT_DLLEXPORT bool OXTProperListIsListOfType(OXTProperListRef list, OXTValueTypeCode p_type);
OXT_DLLEXPORT bool OXTProperListIsHomogeneous(OXTProperListRef list, OXTValueTypeCode& r_type);
    
#if defined(__HAS_CORE_FOUNDATION__)
OXT_DLLEXPORT bool OXTProperListCreateWithCFArrayRef(CFArrayRef p_cf_dictionary, bool p_use_lists, OXTProperListRef& r_list);
OXT_DLLEXPORT bool OXTProperListConvertToCFArrayRef(OXTProperListRef p_list, bool p_use_lists, CFArrayRef& r_list);
#endif
    
OXT_DLLEXPORT bool OXTProperListConvertToArray(OXTProperListRef p_list, OXTArrayRef& r_array);
    
////////////////////////////////////////////////////////////////////////////////
//
//  OBJC DEFINITIONS
//

/* The ObjcObject type manages the lifetime of the obj-c object it contains.
 * Specifcally, it sends 'release' to the object when the ObjcObject is dropped */
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTObjcObjectTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTObjcObjectTypeInfo(void) ATTRIBUTE_PURE;

/* The ObjcId type describes an id which is passed into, or out of an obj-c
 * method with no implicit action on its reference count. */
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTObjcIdTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTObjcIdTypeInfo(void) ATTRIBUTE_PURE;

/* The ObjcRetainedId type describes an id which is passed into, or out of an
 * obj-c method and is expected to already have been retained. (i.e. the
 * caller or callee expects to receive it with +1 ref count). */
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTObjcRetainedIdTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTObjcRetainedIdTypeInfo(void) ATTRIBUTE_PURE;

/* The ObjcAutoreleasedId type describes an id which has been placed in the
 * innermost autorelease pool before being returned to the caller. */
OXT_DLLEXPORT extern OXTTypeInfoRef kOXTObjcAutoreleasedIdTypeInfo;
OXT_DLLEXPORT OXTTypeInfoRef OXTObjcAutoreleasedIdTypeInfo(void) ATTRIBUTE_PURE;

/* The ObjcObjectCreateWithId function creates an ObjcObject out of a raw id
 * value, retaining it to make sure it owns a reference to it. */
OXT_DLLEXPORT bool OXTObjcObjectCreateWithId(void *value, OXTObjcObjectRef& r_obj);

/* The ObjcObjectCreateWithId function creates an ObjcObject out of a raw id
 * value, taking a +1 reference count from it (i.e. it assumes the value has
 * already been retained before being called). */
OXT_DLLEXPORT bool OXTObjcObjectCreateWithRetainedId(void *value, OXTObjcObjectRef& r_obj);

/* The ObjcObjectCreateWithAutoreleasedId function creates an ObjcObject out of
 * a raw id value which is in the innermost autorelease pool. Currently this
 * means that it retains it. */
OXT_DLLEXPORT bool OXTObjcObjectCreateWithAutoreleasedId(void *value, OXTObjcObjectRef& r_obj);

/* The ObjcObjectGetId function returns the raw id value contained within
 * an ObjcObject. The retain count of the id remains unchanged. */
OXT_DLLEXPORT void *OXTObjcObjectGetId(OXTObjcObjectRef obj);

/* The ObjcObjectGetRetainedId function returns the raw id value contained within
 * an ObjcObject. The id is retained before being returned. */
OXT_DLLEXPORT void *OXTObjcObjectGetRetainedId(OXTObjcObjectRef obj);

/* The ObjcObjectGetAutoreleasedId function returns the raw id value contained within
 * an ObjcObject. The id is autoreleased before being returned. */
OXT_DLLEXPORT void *OXTObjcObjectGetAutoreleasedId(OXTObjcObjectRef obj);

/* Create an ObjcObject containing an instance of the OXTObjcFormalDelegate class,
 * mapping protocol methods to OXTHandlerRefs, with
 * a context parameter. */
OXT_DLLEXPORT bool OXTObjcCreateDelegateWithContext(OXTStringRef p_protocol_name, OXTArrayRef p_handler_mapping, OXTValueRef p_context, OXTObjcObjectRef& r_object);

/* Create an ObjcObject containing an instance of  the OXTObjcFormalDelegate class,
 * mapping protocol methods to OXTHandlerRefs. */
OXT_DLLEXPORT bool OXTObjcCreateDelegate(OXTStringRef p_protocol_name, OXTArrayRef p_handler_mapping, OXTObjcObjectRef& r_object);

/* Create an ObjcObject containing an instance of  the OXTObjcInformalDelegate class,
 * mapping informal protocol methods specified as a list of foreign handler to OXTHandlerRefs, with
 * a context parameter. */
OXT_DLLEXPORT bool OXTObjcCreateInformalDelegateWithContext(OXTProperListRef p_foreign_handlers, OXTArrayRef p_handler_mapping, OXTValueRef p_context, OXTObjcObjectRef& r_object);
    
/* Create an ObjcObject containing an instance of  the OXTObjcInformalDelegate class,
 * mapping informal protocol methods specified as a list of foreign handler to OXTHandlerRefs. */
OXT_DLLEXPORT bool OXTObjcCreateInformalDelegate(OXTProperListRef p_foreign_handlers, OXTArrayRef p_handler_mapping, OXTObjcObjectRef& r_object);
    
////////////////////////////////////////////////////////////////////////////////

enum OXTPickleFieldType
{
    kOXTPickleFieldTypeNone,
    kOXTPickleFieldTypeByte,
    kOXTPickleFieldTypeUIndex,
    kOXTPickleFieldTypeIntEnum,
    kOXTPickleFieldTypeValueRef,
    kOXTPickleFieldTypeStringRef,
    kOXTPickleFieldTypeNameRef,
    kOXTPickleFieldTypeTypeInfoRef,
    kOXTPickleFieldTypeArrayOfByte,
    kOXTPickleFieldTypeArrayOfUIndex,
    kOXTPickleFieldTypeArrayOfValueRef,
    kOXTPickleFieldTypeArrayOfNameRef,
    kOXTPickleFieldTypeArrayOfTypeInfoRef,
    kOXTPickleFieldTypeArrayOfRecord,
    kOXTPickleFieldTypeArrayOfVariant,
};

struct OXTPickleRecordFieldInfo
{
    // The kind (native type) of the field.
    OXTPickleFieldType kind;
    // The name of the field.
    const char *tag;
    // The offset of the field within the record.
    size_t field_offset;
    // The offset of an associated field within the record
    // Variable sized arrays use this for the count field.
    size_t aux_field_offset;
    // Extra information about the field.
    // For callback fields, this is the function pointer.
    // For array of variant or record fields, this is the pickleinfo for the element.
    void *extra;
};

struct OXTPickleRecordInfo
{
    size_t size;
    OXTPickleRecordFieldInfo *fields;
};

struct OXTPickleVariantCaseInfo
{
    int kind;
    OXTPickleRecordInfo *record;
};

struct OXTPickleVariantInfo
{
    size_t kind_offset;
    OXTPickleVariantCaseInfo *cases;
};

#define OXT_PICKLE_BEGIN_RECORD(Type) \
    struct __##Type##_PickleImp { \
        typedef Type __struct; \
        static OXTPickleRecordFieldInfo __fields[]; \
        static OXTPickleRecordInfo __info; \
    }; \
    OXTPickleRecordInfo __##Type##_PickleImp::__info = { sizeof(Type), __##Type##_PickleImp::__fields }; \
    OXTPickleRecordInfo *k##Type##PickleInfo = &__##Type##_PickleImp::__info; \
    OXTPickleRecordFieldInfo __##Type##_PickleImp::__fields[] = {
#define OXT_PICKLE_END_RECORD() \
	{ kOXTPickleFieldTypeNone, nil, 0, 0, nil } \
    };

#define OXT_PICKLE_BEGIN_VARIANT(Type, Kind) \
    struct __##Type##_PickleImp { \
        typedef Type __struct; \
        static OXTPickleVariantCaseInfo __cases[]; \
        static OXTPickleVariantInfo __info; \
    }; \
    OXTPickleVariantInfo __##Type##_PickleImp::__info = { offsetof(Type, Kind), __##Type##_PickleImp::__cases }; \
    OXTPickleVariantInfo *k##Type##PickleInfo = &__##Type##_PickleImp::__info; \
    OXTPickleVariantCaseInfo __##Type##_PickleImp::__cases[] = {
#define OXT_PICKLE_END_VARIANT() \
        { -1, nil } \
    };
#define OXT_PICKLE_VARIANT_CASE(KindValue, Pickle) \
    { (int)KindValue, k##Pickle##PickleInfo },

#define OXT_PICKLE_FIELD(FType, FField, FExtra) \
    { kOXTPickleFieldType##FType, #FField, offsetof(__struct, FField), 0, (void *)FExtra },
#define OXT_PICKLE_FIELD_AUX(FType, FField, FAuxField, FExtra) \
    { kOXTPickleFieldType##FType, #FField, offsetof(__struct, FField), offsetof(__struct, FAuxField), (void *)FExtra },

#define OXT_PICKLE_UINDEX(Field) OXT_PICKLE_FIELD(UIndex, Field, 0)
#define OXT_PICKLE_VALUEREF(Field) OXT_PICKLE_FIELD(ValueRef, Field, 0)
#define OXT_PICKLE_STRINGREF(Field) OXT_PICKLE_FIELD(StringRef, Field, 0)
#define OXT_PICKLE_NAMEREF(Field) OXT_PICKLE_FIELD(NameRef, Field, 0)
#define OXT_PICKLE_TYPEINFOREF(Field) OXT_PICKLE_FIELD(TypeInfoRef, Field, 0)

#define OXT_PICKLE_INTENUM(EType, EField) OXT_PICKLE_FIELD(IntEnum, EField, k##EType##__Last)
#define OXT_PICKLE_INTSET(SType, SField) OXT_PICKLE_FIELD(IntEnum, SField, 0)

#define OXT_PICKLE_ARRAY_OF_BYTE(Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfByte, Field, CountField, 0)
#define OXT_PICKLE_ARRAY_OF_UINDEX(Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfUIndex, Field, CountField, 0)
#define OXT_PICKLE_ARRAY_OF_VALUEREF(Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfValueRef, Field, CountField, 0)
#define OXT_PICKLE_ARRAY_OF_NAMEREF(Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfNameRef, Field, CountField, 0)
#define OXT_PICKLE_ARRAY_OF_TYPEINFOREF(Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfTypeInfoRef, Field, CountField, 0)
#define OXT_PICKLE_ARRAY_OF_RECORD(Record, Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfRecord, Field, CountField, k##Record##PickleInfo)
#define OXT_PICKLE_ARRAY_OF_VARIANT(Variant, Field, CountField) OXT_PICKLE_FIELD_AUX(ArrayOfVariant, Field, CountField, k##Variant##PickleInfo)

// Read in the stream in the format conforming to the specified pickle info.
OXT_DLLEXPORT bool OXTPickleRead(OXTStreamRef stream, OXTPickleRecordInfo *info, void* r_record);

// Write the given record to the stream in the format conforming to the specified
// pickle info.
OXT_DLLEXPORT bool OXTPickleWrite(OXTStreamRef stream, OXTPickleRecordInfo *info, void* record);

// Release a record read in using OXTPickleRead.
OXT_DLLEXPORT void OXTPickleRelease(OXTPickleRecordInfo *info, void *record);

////////////////////////////////////////////////////////////////////////////////
//
//  TYPE CONVERSION
//

OXT_DLLEXPORT bool OXTTypeConvertStringToLongInteger(OXTStringRef p_string, integer_t& r_converted);
OXT_DLLEXPORT bool OXTTypeConvertStringToReal(OXTStringRef p_string, real64_t& r_converted, bool p_convert_octals = false);
OXT_DLLEXPORT bool OXTTypeConvertStringToBool(OXTStringRef p_string, bool& r_converted);
OXT_DLLEXPORT bool OXTTypeConvertDataToReal(OXTDataRef p_data, real64_t& r_converted, bool p_convert_octals = false);

}
    
#endif
