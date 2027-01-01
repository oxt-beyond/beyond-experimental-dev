/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

// What a function of libfoundation does when one of the large blocks of memory it asks for is
// not to be had: it returns false, it says that this is why, it gives back what it has, and what
// it was given is as it was. A small block comes from the reserve, and the function does what it
// is for. (docs/development/memory-and-failures.md)
//
// Each step below is carried out once for every large block that it asks for, without that one,
// and the same with the small ones. The linker sends the calls of malloc in this program here,
// see libfoundation.gyp.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-bidi.h"
#include "foundation-chunk.h"
#include "foundation-filters.h"
#include "foundation-locale.h"
#include "foundation-unicode.h"

#include <vector>

#if defined(OXT_TEST_WITHOUT_MEMORY)

extern "C"
{
void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *block, size_t size);
void __real_free(void *block);
}

// The block that is not to be had: the first, the second, ... None is missing if this is 0
static unsigned s_missing = 0;
// Whether that is a small one. Only the large ones are counted otherwise
static bool s_missing_is_small = false;
// How many were asked for since then
static unsigned s_asked = 0;
// How many blocks there are now
static long s_blocks = 0;

static bool is_missing(size_t p_size)
{
	return s_missing != 0 && (p_size <= kOXTMemorySmallBlock) == s_missing_is_small && ++s_asked == s_missing;
}

static void *count_block(void *p_block)
{
	if (p_block != nullptr)
		s_blocks++;
	return p_block;
}

extern "C"
{
void *__wrap_malloc(size_t p_size)
{
	return is_missing(p_size) ? nullptr : count_block(__real_malloc(p_size));
}

void *__wrap_calloc(size_t p_count, size_t p_size)
{
	return is_missing(p_count * p_size) ? nullptr : count_block(__real_calloc(p_count, p_size));
}

void *__wrap_realloc(void *p_block, size_t p_size)
{
	if (is_missing(p_size))
		return nullptr;
	void *t_block = __real_realloc(p_block, p_size);
	return p_block == nullptr ? count_block(t_block) : t_block;
}

void __wrap_free(void *p_block)
{
	if (p_block != nullptr)
		s_blocks--;
	__real_free(p_block);
}
}

////////////////////////////////////////////////////////////////////////////////

// What the steps work on
struct Given
{
	const char *name;
	OXTStringRef text;
	OXTStringRef other;
	OXTDataRef data;
	OXTArrayRef array;
	OXTProperListRef list;
};

static Given s_given;

struct Step
{
	const char *name;
	bool (*run)(void);
};

// A step that changes a text, data, an array or a list: if it can't, they are as they were
template<typename T, typename Do>
static bool change(T p_value, bool (*p_copy)(T, T&), Do p_do)
{
	T t_value = nil;
	if (!p_copy(p_value, t_value))
		return false;
	bool t_is_done = p_do(t_value);
	if (!t_is_done)
	{
		unsigned t_missing = s_missing;
		s_missing = 0;
		EXPECT_TRUE(OXTValueIsEqualTo(t_value, p_value)) << "it has changed";
		s_missing = t_missing;
	}
	OXTValueRelease(t_value);
	return t_is_done;
}

#define TEXT(m_name, ...) { m_name, []() -> bool { OXTAutoStringRef r; return __VA_ARGS__; } }
#define DATA(m_name, ...) { m_name, []() -> bool { OXTAutoDataRef r; return __VA_ARGS__; } }
#define ARRAY(m_name, ...) { m_name, []() -> bool { OXTAutoArrayRef r; return __VA_ARGS__; } }
#define LIST(m_name, ...) { m_name, []() -> bool { OXTAutoProperListRef r; return __VA_ARGS__; } }
#define OTHER(m_name, ...) { m_name, []() -> bool { __VA_ARGS__ } }
#define CHANGE_TEXT(m_name, ...) { m_name, []() -> bool { return change(s_given.text, OXTStringMutableCopy, [](OXTStringRef x) -> bool { return __VA_ARGS__; }); } }
#define CHANGE_DATA(m_name, ...) { m_name, []() -> bool { return change(s_given.data, OXTDataMutableCopy, [](OXTDataRef x) -> bool { return __VA_ARGS__; }); } }
#define CHANGE_ARRAY(m_name, ...) { m_name, []() -> bool { return change(s_given.array, OXTArrayMutableCopy, [](OXTArrayRef x) -> bool { return __VA_ARGS__; }); } }
#define CHANGE_LIST(m_name, ...) { m_name, []() -> bool { return change(s_given.list, OXTProperListMutableCopy, [](OXTProperListRef x) -> bool { return __VA_ARGS__; }); } }
// Something that is to be given back with OXTMemoryDeleteArray
#define CHARS(m_name, m_type, m_call) { m_name, []() -> bool { m_type *c = nil; uindex_t n = 0; bool d = m_call; if (d) OXTMemoryDeleteArray(c); (void)n; return d; } }

static const OXTRange kMiddle = { 3, 20 };
static const unichar_t kChars[] = { 'a', 0x20AC, 0x0301, 0xD83D, 0xDE00 };

static bool store_on_path(OXTArrayRef x_array, OXTNameRef p_first, OXTNameRef p_second, OXTNameRef p_third)
{
	OXTNameRef t_path[] = { p_first, p_second, p_third };
	return OXTArrayStoreValueOnPath(x_array, false, t_path, 3, s_given.text);
}

static bool goes_through_chunks(OXTChunkType p_type)
{
	OXTAutoPointer<OXTTextChunkIterator> t_chunks =
			OXTChunkCreateTextChunkIterator(s_given.text, nil, p_type, OXTSTR("\n"), OXTSTR(","), kOXTStringOptionCompareExact);
	return t_chunks && t_chunks -> Next();
}

static bool remove_on_path(OXTArrayRef x_array, OXTNameRef p_first, OXTNameRef p_second)
{
	OXTNameRef t_path[] = { p_first, p_second };
	return OXTArrayRemoveValueOnPath(x_array, false, t_path, 2);
}

static bool store_mutable_arrays(OXTArrayRef x_array)
{
	for (index_t i = 1; i <= 3; i++)
	{
		OXTAutoArrayRef t_array;
		if (!OXTArrayCreateMutable(&t_array) ||
			!OXTArrayStoreValueAtIndex(*t_array, 1, s_given.text) ||
			!OXTArrayStoreValueAtIndex(x_array, i, *t_array))
			return false;
	}
	return true;
}

static bool map_element(void *, OXTValueRef p_element, OXTValueRef& r_new_element)
{
	r_new_element = OXTValueRetain(p_element);
	return true;
}

static compare_t compare_elements(const OXTValueRef *p_left, const OXTValueRef *p_right)
{
	return (compare_t)OXTValueGetTypeCode(*p_left) - (compare_t)OXTValueGetTypeCode(*p_right);
}

static compare_t compare_elements_of(void *, const OXTValueRef p_left, const OXTValueRef p_right)
{
	return compare_elements(&p_left, &p_right);
}

extern "C" bool OXTAggregateTypeInfo(OXTStringRef p_binding, OXTTypeInfoRef& r_typeinfo);

// The type of a C structure with very many parts (each is a letter)
static bool make_structure(OXTTypeInfoRef& r_type)
{
	static OXTStringRef s_parts = nil;
	if (s_parts == nil)
	{
		std::vector<char_t> t_letters(20000, 'j');
		EXPECT_TRUE(OXTStringCreateWithNativeChars(t_letters.data(), t_letters.size(), s_parts));
	}
	return OXTAggregateTypeInfo(s_parts, r_type);
}

// A record with an array of each kind that a compiled extension has
struct ArraysPart
{
	OXTNameRef name;
	uindex_t index;
};

// (every variant begins with its kind)
struct ArraysKind
{
	uint32_t kind;
};

struct ArraysVariant
{
	uint32_t kind;
	OXTNameRef name;
};

struct Arrays
{
	uint8_t *bytes;
	uindex_t byte_count;
	uindex_t *numbers;
	uindex_t number_count;
	OXTNameRef *names;
	uindex_t name_count;
	ArraysPart *parts;
	uindex_t part_count;
	ArraysKind **variants;
	uindex_t variant_count;
};

OXT_PICKLE_BEGIN_RECORD(ArraysPart)
	OXT_PICKLE_NAMEREF(name)
	OXT_PICKLE_UINDEX(index)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_RECORD(ArraysVariant)
	OXT_PICKLE_NAMEREF(name)
OXT_PICKLE_END_RECORD()

OXT_PICKLE_BEGIN_VARIANT(ArraysKind, kind)
	OXT_PICKLE_VARIANT_CASE(0, ArraysVariant)
OXT_PICKLE_END_VARIANT()

OXT_PICKLE_BEGIN_RECORD(Arrays)
	OXT_PICKLE_ARRAY_OF_BYTE(bytes, byte_count)
	OXT_PICKLE_ARRAY_OF_UINDEX(numbers, number_count)
	OXT_PICKLE_ARRAY_OF_NAMEREF(names, name_count)
	OXT_PICKLE_ARRAY_OF_RECORD(ArraysPart, parts, part_count)
	OXT_PICKLE_ARRAY_OF_VARIANT(ArraysKind, variants, variant_count)
OXT_PICKLE_END_RECORD()

// Reads such a record, whose arrays are large blocks. If it can't, there is nothing in the record,
// and no array has a number of elements
static bool read_record(void)
{
	static const uindex_t kCount = 70000;
	static std::vector<uint8_t> s_bytes;
	if (s_bytes.empty())
		for (int t_array = 0; t_array < 5; t_array++)
		{
			s_bytes.insert(s_bytes.end(), { (kCount & 0x7f) | 0x80, ((kCount >> 7) & 0x7f) | 0x80, kCount >> 14 });
			for (uindex_t i = 0; i < kCount; i++)
			{
				if (t_array == 4)
					s_bytes.push_back(0);
				if (t_array >= 2)
					s_bytes.insert(s_bytes.end(), { 1, 'n' });
				if (t_array != 2 && t_array != 4)
					s_bytes.push_back(5);
			}
		}

	OXTAutoValueRefBase<OXTStreamRef> t_stream;
	if (!OXTMemoryInputStreamCreate(s_bytes.data(), s_bytes.size(), &t_stream))
		return false;

	Arrays t_arrays;
	OXTMemoryClear(t_arrays);
	bool t_is_read = OXTPickleRead(*t_stream, kArraysPickleInfo, &t_arrays);
	if (t_is_read)
	{
		EXPECT_EQ(t_arrays.variant_count, kCount);
		OXTPickleRelease(kArraysPickleInfo, &t_arrays);
	}
	Arrays t_none;
	OXTMemoryClear(t_none);
	EXPECT_EQ(memcmp(&t_arrays, &t_none, sizeof(t_none)), 0) << "something is left of the record";
	return t_is_read;
}

static const Step kSteps[] =
{
	// Texts
	TEXT("OXTStringCreateWithChars", OXTStringCreateWithChars(OXTStringGetCharPtr(s_given.other), OXTStringGetLength(s_given.other), &r)),
	TEXT("OXTStringCreateUnicodeWithChars", OXTStringCreateUnicodeWithChars(OXTStringGetCharPtr(s_given.other), OXTStringGetLength(s_given.other), &r)),
	TEXT("OXTStringCreateWithNativeChars", OXTStringCreateWithNativeChars((const char_t *)OXTDataGetBytePtr(s_given.data), OXTDataGetLength(s_given.data), &r)),
	TEXT("OXTStringCreateWithStrings", OXTStringCreateWithStrings(&r, s_given.text, s_given.other)),
	TEXT("OXTStringCreateWithStringsAndSeparator", OXTStringCreateWithStringsAndSeparator(&r, 0x20AC, s_given.text, s_given.other)),
	TEXT("OXTStringFormat", OXTStringFormat(&r, "%d,%@,%s,%*.*@", 42, s_given.text, "abc", &kMiddle, s_given.other)),
	TEXT("OXTStringCopySubstring", OXTStringCopySubstring(s_given.text, kMiddle, &r)),
	TEXT("OXTStringCopySubstring, most", OXTStringCopySubstring(s_given.text, OXTRangeMake(1, UINDEX_MAX), &r)),
	TEXT("OXTStringMutableCopySubstring", OXTStringMutableCopySubstring(s_given.text, OXTRangeMake(1, UINDEX_MAX), &r)),
	TEXT("OXTStringCopyReversed", OXTStringCopyReversed(s_given.text, &r)),
	TEXT("OXTStringNativeCopy", OXTStringNativeCopy(s_given.text, &r)),
	TEXT("OXTStringUnicodeCopy", OXTStringUnicodeCopy(s_given.text, &r)),
	TEXT("OXTStringNormalizedCopyNFC", OXTStringNormalizedCopyNFC(s_given.text, &r)),
	TEXT("OXTStringNormalizedCopyNFD", OXTStringNormalizedCopyNFD(s_given.text, &r)),
	TEXT("OXTStringNormalizedCopyNFKC", OXTStringNormalizedCopyNFKC(s_given.text, &r)),
	TEXT("OXTStringNormalizedCopyNFKD", OXTStringNormalizedCopyNFKD(s_given.text, &r)),
	TEXT("OXTStringNormalizeLineEndings", OXTStringNormalizeLineEndings(s_given.text, kOXTStringLineEndingStyleCRLF, false, &r, nullptr)),
	TEXT("OXTStringCreateWithBytes, UTF-8", OXTStringCreateWithBytes(OXTDataGetBytePtr(s_given.data), OXTDataGetLength(s_given.data), kOXTStringEncodingUTF8, false, &r)),
	TEXT("OXTStringDecode, UTF-16", OXTStringDecode(s_given.data, kOXTStringEncodingUTF16BE, false, &r)),
	TEXT("OXTStringDecode, UTF-32", OXTStringDecode(s_given.data, kOXTStringEncodingUTF32LE, false, &r)),
	TEXT("OXTStringCreateWithSysString", OXTStringCreateWithSysString("/home/somebody/a file", &r)),
	TEXT("OXTStringCreateWithSysStringLossy", OXTStringCreateWithSysStringLossy("caf\xC3\xA9 and a name that is no text \xE9\xFF", &r)),
	TEXT("OXTValueCopyDescription", OXTValueCopyDescription(s_given.array, &r)),
	DATA("OXTStringEncode, UTF-8", OXTStringEncode(s_given.text, kOXTStringEncodingUTF8, false, &r)),
	DATA("OXTStringEncode, UTF-16", OXTStringEncode(s_given.text, kOXTStringEncodingUTF16BE, true, &r)),
	DATA("OXTStringEncode, UTF-32", OXTStringEncode(s_given.text, kOXTStringEncodingUTF32, false, &r)),
	DATA("OXTStringEncode, native", OXTStringEncode(s_given.text, kOXTStringEncodingNative, false, &r)),
	DATA("OXTDataConvertStringToData", OXTDataConvertStringToData(s_given.text, &r)),
	CHARS("OXTStringConvertToUnicode", unichar_t, OXTStringConvertToUnicode(s_given.text, c, n)),
	CHARS("OXTStringConvertToNative", char_t, OXTStringConvertToNative(s_given.text, c, n)),
	CHARS("OXTStringNormalizeAndConvertToNative", char_t, OXTStringNormalizeAndConvertToNative(s_given.text, c, n)),
	CHARS("OXTStringConvertToAscii", char_t, OXTStringConvertToAscii(s_given.text, c, n)),
	CHARS("OXTStringConvertToUTF8", char, OXTStringConvertToUTF8(s_given.text, c, n)),
	CHARS("OXTStringConvertToUTF32", uint32_t, OXTStringConvertToUTF32(s_given.text, c, n)),
	CHARS("OXTStringConvertToCString", char, OXTStringConvertToCString(s_given.text, c)),
	CHARS("OXTStringNormalizeAndConvertToCString", char, OXTStringNormalizeAndConvertToCString(s_given.text, c)),
	CHARS("OXTStringConvertToWString", unichar_t, OXTStringConvertToWString(s_given.text, c)),
	CHARS("OXTStringConvertToUTF8String", char, OXTStringConvertToUTF8String(s_given.text, c)),
	CHARS("OXTStringBreakIntoChunks", OXTRange, OXTStringBreakIntoChunks(s_given.text, ' ', kOXTStringOptionCompareExact, c, n)),
	CHARS("OXTBidiResolveTextDirection", uint8_t, OXTBidiResolveTextDirection(s_given.text, 0, c, n)),
	CHARS("OXTBidiGetVisualRuns", OXTBidiRun, OXTBidiGetVisualRuns(s_given.text, 0, c, n)),
	CHARS("OXTUnicodeCaseFold", unichar_t, OXTUnicodeCaseFold(OXTStringGetCharPtr(s_given.other), OXTStringGetLength(s_given.other), c, n)),
	OTHER("OXTStringConvertToSysString", char *c = nil; size_t n; if (!OXTStringConvertToSysString(s_given.text, c, n)) return false; OXTMemoryDeleteArray(c); return true;),
	OTHER("OXTStringMapIndices", OXTRange n; return OXTStringMapIndices(s_given.text, kOXTCharChunkTypeGrapheme, kMiddle, n);),
	OTHER("OXTStringUnmapIndices, words", OXTRange n; return OXTStringUnmapTrueWordIndices(s_given.text, kOXTLocaleBasic, kMiddle, n);),
	OTHER("OXTStringUnmapIndices, sentences", OXTRange n; return OXTStringUnmapSentenceIndices(s_given.text, kOXTLocaleBasic, kMiddle, n);),
	OTHER("OXTChunkCreateTextChunkIterator, words", return goes_through_chunks(kOXTChunkTypeTrueWord);),
	OTHER("OXTChunkCreateTextChunkIterator, sentences", return goes_through_chunks(kOXTChunkTypeSentence);),
	OTHER("OXTChunkCreateTextChunkIterator, lines", return goes_through_chunks(kOXTChunkTypeLine);),
	OTHER("OXTChunkCreateTextChunkIterator, characters", return goes_through_chunks(kOXTChunkTypeCharacter);),
	OTHER("OXTStringDivideAtChar", OXTAutoStringRef a, b; return OXTStringDivideAtChar(s_given.text, 'x', kOXTStringOptionCompareExact, &a, &b);),
	OTHER("OXTStringDivideAtIndex", OXTAutoStringRef a, b; return OXTStringDivideAtIndex(s_given.text, 7, &a, &b);),
	ARRAY("OXTStringSplit", OXTStringSplit(s_given.text, OXTSTR(" "), OXTSTR("x"), kOXTStringOptionCompareExact, &r)),
	ARRAY("OXTStringSplit, no keys", OXTStringSplit(s_given.text, OXTSTR(" "), nil, kOXTStringOptionCompareCaseless, &r)),
	LIST("OXTStringSplitByDelimiter", OXTStringSplitByDelimiter(s_given.text, OXTSTR(" "), kOXTStringOptionCompareExact, &r)),
	CHANGE_TEXT("OXTStringAppend", OXTStringAppend(x, s_given.other)),
	CHANGE_TEXT("OXTStringAppend, itself", OXTStringAppend(x, x)),
	CHANGE_TEXT("OXTStringAppendSubstring", OXTStringAppendSubstring(x, s_given.other, kMiddle)),
	CHANGE_TEXT("OXTStringAppendChars", OXTStringAppendChars(x, kChars, 5)),
	CHANGE_TEXT("OXTStringAppendNativeChars", OXTStringAppendNativeChars(x, (const char_t *)"abc", 3)),
	CHANGE_TEXT("OXTStringAppendCodepoint", OXTStringAppendCodepoint(x, 0x1F600)),
	CHANGE_TEXT("OXTStringAppendFormat", OXTStringAppendFormat(x, "%@ %d", s_given.other, 5)),
	CHANGE_TEXT("OXTStringPrepend", OXTStringPrepend(x, s_given.other)),
	CHANGE_TEXT("OXTStringPrepend, itself", OXTStringPrepend(x, x)),
	CHANGE_TEXT("OXTStringPrependSubstring", OXTStringPrependSubstring(x, s_given.other, kMiddle)),
	CHANGE_TEXT("OXTStringPrependNativeChar", OXTStringPrependNativeChar(x, 'a')),
	CHANGE_TEXT("OXTStringInsert", OXTStringInsert(x, 5, s_given.other)),
	CHANGE_TEXT("OXTStringInsert, itself", OXTStringInsert(x, 5, x)),
	CHANGE_TEXT("OXTStringInsertSubstring", OXTStringInsertSubstring(x, 5, s_given.other, kMiddle)),
	CHANGE_TEXT("OXTStringInsertChar", OXTStringInsertChar(x, 5, 0x20AC)),
	CHANGE_TEXT("OXTStringReplace", OXTStringReplace(x, kMiddle, s_given.other)),
	CHANGE_TEXT("OXTStringReplace, itself", OXTStringReplace(x, kMiddle, x)),
	CHANGE_TEXT("OXTStringRemove", OXTStringRemove(x, kMiddle)),
	CHANGE_TEXT("OXTStringSubstring", OXTStringSubstring(x, kMiddle)),
	CHANGE_TEXT("OXTStringPad", OXTStringPad(x, 3, 10, s_given.other)),
	CHANGE_TEXT("OXTStringPad, with nothing", OXTStringPad(x, 3, 70000, nil)),
	CHANGE_TEXT("OXTStringFold", OXTStringFold(x, kOXTStringOptionCompareCaseless)),
	CHANGE_TEXT("OXTStringLowercase", OXTStringLowercase(x, kOXTLocaleBasic)),
	CHANGE_TEXT("OXTStringUppercase", OXTStringUppercase(x, kOXTLocaleBasic)),
	CHANGE_TEXT("OXTStringFindAndReplace", OXTStringFindAndReplace(x, OXTSTR("a"), OXTSTR("a longer one"), kOXTStringOptionCompareExact)),
	CHANGE_TEXT("OXTStringFindAndReplace, caseless", OXTStringFindAndReplace(x, OXTSTR("AB"), s_given.other, kOXTStringOptionCompareCaseless)),
	CHANGE_TEXT("OXTStringFindAndReplace, shorter", OXTStringFindAndReplace(x, OXTSTR("ab"), OXTSTR("\xFF"), kOXTStringOptionCompareExact)),
	CHANGE_TEXT("OXTStringFindAndReplaceChar", OXTStringFindAndReplaceChar(x, 'a', 0x20AC, kOXTStringOptionCompareExact)),
	CHANGE_TEXT("OXTStringFindAndReplaceChar, caseless", OXTStringFindAndReplaceChar(x, 'A', 0x1F600, kOXTStringOptionCompareCaseless)),
	// (These two can't say that there was no memory. They must not crash)
	OTHER("OXTStringIsEqualTo", OXTStringIsEqualTo(s_given.text, s_given.other, kOXTStringOptionCompareCaseless); return true;),
	OTHER("OXTStringFirstIndexOf", uindex_t n; OXTStringFirstIndexOf(s_given.text, s_given.other, 0, kOXTStringOptionCompareCaseless, n); return true;),
	OTHER("OXTStringWildcardMatch", OXTStringWildcardMatch(s_given.text, OXTRangeMake(0, UINDEX_MAX), OXTSTR("*x*b*"), kOXTStringOptionCompareCaseless); return true;),

	// Numbers and names
	OTHER("OXTNumberCreateWithReal", OXTAutoNumberRef r; return OXTNumberCreateWithReal(1.5, &r);),
	OTHER("OXTNumberParse", OXTAutoNumberRef r; return OXTNumberParse(OXTSTR("12.5"), &r);),
	OTHER("OXTNameCreate", OXTNewAutoNameRef r; return OXTNameCreate(s_given.text, &r);),
	OTHER("OXTNameCreateWithNativeChars", OXTNewAutoNameRef r; return OXTNameCreateWithNativeChars((const char_t *)"a name of its own", 17, &r);),
	OTHER("OXTNameCreateWithIndex", OXTNewAutoNameRef r; return OXTNameCreateWithIndex(98765, &r);),
	OTHER("OXTValueInter", OXTAutoValueRef r; return OXTValueInter(s_given.array, &r);),

	// Data
	DATA("OXTDataCreateWithBytes", OXTDataCreateWithBytes(OXTDataGetBytePtr(s_given.data), OXTDataGetLength(s_given.data), &r)),
	DATA("OXTDataCreateWithData", OXTDataCreateWithData(&r, s_given.data, s_given.data)),
	DATA("OXTDataCopyRange", OXTDataCopyRange(s_given.data, OXTRangeMake(1, UINDEX_MAX), &r)),
	DATA("OXTDataCreateMutable", OXTDataCreateMutable(70000, &r)),
	CHANGE_DATA("OXTDataAppend", OXTDataAppend(x, s_given.data)),
	CHANGE_DATA("OXTDataAppend, itself", OXTDataAppend(x, x)),
	CHANGE_DATA("OXTDataAppendByte", OXTDataAppendByte(x, 5)),
	CHANGE_DATA("OXTDataPrepend", OXTDataPrepend(x, s_given.data)),
	CHANGE_DATA("OXTDataPrepend, itself", OXTDataPrepend(x, x)),
	CHANGE_DATA("OXTDataInsert", OXTDataInsert(x, 5, s_given.data)),
	CHANGE_DATA("OXTDataInsert, itself", OXTDataInsert(x, 5, x)),
	CHANGE_DATA("OXTDataRemove", OXTDataRemove(x, kMiddle)),
	CHANGE_DATA("OXTDataReplace", OXTDataReplace(x, kMiddle, s_given.data)),
	CHANGE_DATA("OXTDataReplace, itself", OXTDataReplace(x, kMiddle, x)),
	CHANGE_DATA("OXTDataReverse", OXTDataReverse(x)),
	CHANGE_DATA("OXTDataPad", OXTDataPad(x, 5, 70000)),
	TEXT("OXTFiltersBase64Encode", OXTFiltersBase64Encode(s_given.data, &r)),
	DATA("OXTFiltersBase64Decode", OXTFiltersBase64Decode(s_given.text, &r)),
	DATA("OXTFiltersCompress", OXTFiltersCompress(s_given.data, &r)),
	OTHER("OXTFiltersDecompress", OXTAutoDataRef a, b; return OXTFiltersCompress(s_given.data, &a) && OXTFiltersDecompress(*a, &b);),
	TEXT("OXTFiltersUrlEncode", OXTFiltersUrlEncode(s_given.text, &r)),
	TEXT("OXTFiltersUrlDecode", OXTFiltersUrlDecode(s_given.text, &r)),
	TEXT("OXTFiltersQuotedPrintableEncode", OXTFiltersQuotedPrintableEncode(s_given.data, &r)),
	DATA("OXTFiltersQuotedPrintableDecode", OXTFiltersQuotedPrintableDecode(s_given.text, &r)),

	// Arrays
	CHANGE_ARRAY("OXTArrayStoreValue", OXTArrayStoreValue(x, false, OXTNAME("another key"), s_given.text)),
	CHANGE_ARRAY("OXTArrayStoreValueAtIndex", OXTArrayStoreValueAtIndex(x, 54321, s_given.text)),
	CHANGE_ARRAY("OXTArrayRemoveValueAtIndex", OXTArrayRemoveValueAtIndex(x, 3)),
	CHANGE_ARRAY("OXTArrayStoreValueOnPath", store_on_path(x, OXTNAME("new"), OXTNAME("newer"), OXTNAME("newest"))),
	CHANGE_ARRAY("OXTArrayStoreValueOnPath, there", store_on_path(x, OXTNAME("more"), OXTNAME("more"), OXTNAME("newest"))),
	CHANGE_ARRAY("OXTArrayRemoveValueOnPath", remove_on_path(x, OXTNAME("more"), OXTNAME("more"))),
	ARRAY("OXTArrayCopyWithKindMark", OXTArrayCopyWithKindMark(s_given.array, kOXTArrayKindMarkDictionary, &r)),
	ARRAY("OXTArrayCopy of a mutable one", OXTArrayMutableCopy(s_given.array, &r) && OXTArrayStoreValueAtIndex(*r, 99, s_given.text) && r.MakeImmutable()),
	ARRAY("OXTArrayCopy of one with mutable ones in it", OXTArrayCreateMutable(&r) && store_mutable_arrays(*r) && r.MakeImmutable()),
	LIST("OXTArrayConvertToProperList", OXTArrayConvertToProperList(s_given.array, &r) || true),

	// Lists
	OTHER("OXTListAppend", OXTAutoListRef l; OXTAutoStringRef r; return OXTListCreateMutable(OXTSTR(", "), &l) && OXTListAppend(*l, s_given.text) && OXTListAppend(*l, s_given.other) && OXTListAppendSubstring(*l, s_given.text, kMiddle) && OXTListAppendFormat(*l, "%d", 5) && OXTListCopyAsString(*l, &r);),
	OTHER("OXTProperListCreate", OXTAutoProperListRef r; OXTValueRef v[] = { s_given.text, s_given.data, s_given.array }; return OXTProperListCreate(v, 3, &r);),
	CHANGE_LIST("OXTProperListPushElementOntoFront", OXTProperListPushElementOntoFront(x, s_given.text)),
	CHANGE_LIST("OXTProperListPushElementOntoBack", OXTProperListPushElementOntoBack(x, s_given.text)),
	CHANGE_LIST("OXTProperListAppendList", OXTProperListAppendList(x, s_given.list)),
	CHANGE_LIST("OXTProperListInsertElement", OXTProperListInsertElement(x, s_given.text, 1)),
	CHANGE_LIST("OXTProperListInsertList", OXTProperListInsertList(x, s_given.list, 1)),
	CHANGE_LIST("OXTProperListRemoveElements", OXTProperListRemoveElements(x, 0, 1)),
	CHANGE_LIST("OXTProperListReverse", OXTProperListReverse(x)),
	CHANGE_LIST("OXTProperListSort", OXTProperListSort(x, false, compare_elements)),
	CHANGE_LIST("OXTProperListStableSort", OXTProperListStableSort(x, false, compare_elements_of, nil)),
	LIST("OXTProperListCopySublist", OXTProperListCopySublist(s_given.list, OXTRangeMake(1, 2), &r)),
	LIST("OXTProperListMap", OXTProperListMap(s_given.list, map_element, &r, nil)),
	ARRAY("OXTProperListConvertToArray", OXTProperListConvertToArray(s_given.list, &r)),

	// Sets
	OTHER("OXTSetIncludeIndex", OXTAutoSetRef r; return OXTSetCreateMutable(&r) && OXTSetIncludeIndex(*r, 5) && OXTSetIncludeIndex(*r, 700000);),
	OTHER("OXTSetUnion", OXTAutoSetRef a, b; return OXTSetCreateMutable(&a) && OXTSetCreateSingleton(700000, &b) && OXTSetUnion(*a, *b);),

	// Errors
	OTHER("OXTErrorCreateWithMessage", OXTAutoErrorRef r; return OXTErrorCreateWithMessage(kOXTGenericErrorTypeInfo, s_given.text, nil, &r);),
	OTHER("OXTAggregateTypeInfo", OXTAutoTypeInfoRef r; return make_structure(&r);),

	// Streams
	OTHER("OXTPickleRead", return read_record();),
	OTHER("OXTMemoryOutputStreamFinish",
		OXTStreamRef t_stream;
		if (!OXTMemoryOutputStreamCreate(t_stream))
			return false;
		void *t_buffer = nil;
		size_t t_size = 0;
		bool t_is_done = OXTStreamWriteUInt32(t_stream, 5) &&
				OXTStreamWrite(t_stream, OXTDataGetBytePtr(s_given.data), OXTDataGetLength(s_given.data)) &&
				OXTMemoryOutputStreamFinish(t_stream, t_buffer, t_size);
		OXTValueRelease(t_stream);
		OXTMemoryDeallocate(t_buffer);
		return t_is_done;),
};

////////////////////////////////////////////////////////////////////////////////

// No more blocks than this of one step go missing one after another. (A step that asks for a
// thousand asks for them in a loop.)
static const unsigned kMaxMissing = 60;

// So many that the array and the list are large blocks
static const index_t kElements = 10000;

static void run_steps(const char *p_name, OXTStringRef p_text, OXTStringRef p_other, index_t p_elements = kElements)
{
	OXTAutoDataRef t_data;
	OXTAutoArrayRef t_array, t_inner;
	OXTAutoProperListRef t_list;
	OXTAutoNumberRef t_number;
	ASSERT_TRUE(OXTStringEncode(p_text, kOXTStringEncodingUTF8, false, &t_data));
	ASSERT_TRUE(OXTNumberCreateWithReal(2.5, &t_number));
	ASSERT_TRUE(OXTArrayCreateMutable(&t_inner));
	ASSERT_TRUE(OXTArrayStoreValue(*t_inner, false, OXTNAME("more"), kOXTEmptyArray));
	ASSERT_TRUE(t_inner.MakeImmutable());
	ASSERT_TRUE(OXTArrayCreateMutable(&t_array));
	for (index_t i = 1; i <= p_elements; i++)
		ASSERT_TRUE(OXTArrayStoreValueAtIndex(*t_array, i, i % 1000 == 0 ? (OXTValueRef)p_text : *t_number));
	ASSERT_TRUE(OXTArrayStoreValue(*t_array, false, OXTNAME("more"), *t_inner));
	ASSERT_TRUE(t_array.MakeImmutable());
	OXTAutoArray<OXTValueRef> t_values;
	ASSERT_TRUE(t_values.New(p_elements));
	for (index_t i = 0; i < p_elements; i++)
		t_values[i] = i % 1000 == 0 ? (OXTValueRef)p_text : i % 3 == 0 ? (OXTValueRef)p_other : *t_number;
	ASSERT_TRUE(OXTProperListCreate(t_values.Ptr(), t_values.Size(), &t_list));
	s_given = { p_name, p_text, p_other, *t_data, *t_array, *t_list };

	// What they are before anything fails
	OXTAutoStringRef t_text_before;
	OXTAutoDataRef t_data_before;
	ASSERT_TRUE(OXTStringUnicodeCopy(p_text, &t_text_before));
	ASSERT_TRUE(OXTDataCreateWithBytes(OXTDataGetBytePtr(*t_data), OXTDataGetLength(*t_data), &t_data_before));

	for (const Step& t_step : kSteps)
	{
		SCOPED_TRACE(std::string(t_step.name) + ", " + p_name);

		// (What the first times keep for later, a name or a converter, is no leak)
		for (int i = 0; i < 3; i++)
			EXPECT_TRUE(t_step.run()) << "with memory";
		long t_blocks = s_blocks;

		for (unsigned i = 1; i <= kMaxMissing; i++)
		{
			s_asked = 0;
			s_missing = i;
			bool t_is_done = t_step.run();
			bool t_was_missing = s_asked >= i;
			s_missing = 0;
			EXPECT_TRUE(t_is_done || t_was_missing) << "nothing was missing";
			EXPECT_TRUE(t_is_done || OXTErrorIsOutOfMemoryPending()) << "it does not say why, without block " << i;
			OXTErrorReset();
			// (and there is a reserve again for the next)
			EXPECT_TRUE(!s_missing_is_small || OXTMemoryRecover());

			EXPECT_TRUE(t_step.run()) << "after the one without block " << i;
			EXPECT_LE(s_blocks, t_blocks) << "a leak without block " << i;
			EXPECT_TRUE(OXTStringIsEqualTo(p_text, *t_text_before, kOXTStringOptionCompareExact)) << "the text, without block " << i;
			EXPECT_TRUE(OXTDataIsEqualTo(*t_data, *t_data_before)) << "the data, without block " << i;
			if (!t_was_missing || ::testing::Test::HasFailure())
				break;
		}
		if (::testing::Test::HasFatalFailure())
			return;
	}
}

static void make_text(const char *p_line, unichar_t p_char, unsigned p_times, OXTStringRef& r_text)
{
	OXTAutoStringRef t_text;
	ASSERT_TRUE(OXTStringCreateMutable(0, &t_text));
	for (unsigned i = 0; i < p_times; i++)
	{
		ASSERT_TRUE(OXTStringAppendFormat(*t_text, "%s%d ", p_line, i));
		if (p_char != 0)
		{
			ASSERT_TRUE(OXTStringAppendChar(*t_text, p_char));
		}
	}
	ASSERT_TRUE(OXTStringCopy(*t_text, r_text));
}

TEST(without_memory, native_texts)
{
	OXTAutoStringRef t_text, t_other;
	make_text("abx and much more of this =41\n", 0, 3000, &t_text);
	make_text("x Cd and much more of that", 0, 3000, &t_other);
	run_steps("native", *t_text, *t_other);
	EXPECT_TRUE(OXTMemoryRecover());
}

TEST(without_memory, unicode_texts)
{
	OXTAutoStringRef t_text, t_other;
	make_text("abx and much more of this e\n", 0x0301, 3000, &t_text);
	make_text("x Cd and much more of that", 0x05D0, 3000, &t_other);
	run_steps("Unicode", *t_text, *t_other);
	EXPECT_TRUE(OXTMemoryRecover());
}

TEST(without_memory, small_blocks)
{
	OXTAutoStringRef t_text, t_other, t_unicode_text, t_unicode_other;
	make_text("abx and more of this =41\n", 0, 20, &t_text);
	make_text("x Cd and more of that", 0, 20, &t_other);
	make_text("abx and more of this e\n", 0x0301, 20, &t_unicode_text);
	make_text("x Cd and more of that", 0x05D0, 20, &t_unicode_other);
	s_missing_is_small = true;
	run_steps("native, short", *t_text, *t_other, 100);
	run_steps("Unicode, short", *t_unicode_text, *t_unicode_other, 100);
	s_missing_is_small = false;
	EXPECT_TRUE(OXTMemoryRecover());
}

#endif
