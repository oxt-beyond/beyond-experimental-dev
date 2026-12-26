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

// The same text can be held in several ways: with one byte for a character or
// with two, in a string that changes or in one that does not, and in one that
// shares its characters with another. A script can't see which it is, and
// something that only looks at a text may change it, so what a function gives
// must not depend on it.
//
// The first test here calls the functions of foundation.h that take a text with
// the same texts, held in all of these ways, and compares what they give. The
// texts are made at random, always the same ones. Others are tried with
//
//     OXT_TEXT_FORMS=FIRST,COUNT test-libFoundation --gtest_filter='string_forms.*'
//
// The second compares the searches with a simple search that goes through a text
// one place after the other. The rest are what the two have found, one by one.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-locale.h"
#include "foundation-unicode.h"

#include "foundation-private.h"

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

typedef std::basic_string<unichar_t> Text;

////////////////////////////////////////////////////////////////////////////////
// Texts and the ways to hold them

enum Form
{
	kFormNative,            // one byte for a character
	kFormWide,              // two
	kFormNativeMutable,     // the same in a string that can change
	kFormWideMutable,
	kFormNativeShared,      // in one that shares its characters with a copy
	kFormWideShared,
	kFormNativeLeft,        // and in one whose copy is gone again
	kFormWideLeft,
	kFormCount
};

const char *const kFormNames[] =
{
	"native", "wide", "native mutable", "wide mutable",
	"native shared", "wide shared", "native left", "wide left",
};

// The same numbers on every platform
class Numbers
{
public:
	explicit Numbers(uint64_t p_seed) : m_state(p_seed * 0x9E3779B97F4A7C15ull + 1) {}
	
	// 0 to p_limit - 1
	uindex_t below(uindex_t p_limit)
	{
		m_state ^= m_state << 13;
		m_state ^= m_state >> 7;
		m_state ^= m_state << 17;
		return p_limit == 0 ? 0 : uint32_t(m_state >> 32) % p_limit;
	}
	
private:
	uint64_t m_state;
};

// A string held in one of the ways, and the copy that it shares its characters
// with (if any)
class Held
{
public:
	Held(void) {}
	
	// p_looked_at: what is found out about a text when it is looked at is kept
	// with it, so that is done before
	void make(const Text& p_text, Form p_form, bool p_looked_at)
	{
		MCAutoStringRef t_plain;
		ASSERT_TRUE(MCStringCreateWithChars(p_text.data(), uindex_t(p_text.size()), &t_plain));
		if (p_form & 1)
		{
			MCAutoStringRef t_wide;
			ASSERT_TRUE(MCStringUnicodeCopy(*t_plain, &t_wide));
			t_plain.Reset(*t_wide);
		}
		
		if (p_form < kFormNativeMutable)
			m_string.Reset(*t_plain);
		else
		{
			ASSERT_TRUE(MCStringMutableCopy(*t_plain, &m_string));
			// One more character and away again: from here on it has characters
			// of its own
			ASSERT_TRUE(MCStringAppendNativeChar(*m_string, 'x'));
			ASSERT_TRUE(MCStringRemove(*m_string, MCRangeMake(uindex_t(p_text.size()), 1)));
		}
		
		if (p_looked_at)
		{
			real64_t t_number;
			MCStringIsTrivial(*m_string);
			MCStringCanBeNative(*m_string);
			// (The engine notes which number a text is. It does that with one that
			// doesn't change; the others say no.)
			if (MCTypeConvertStringToReal(*m_string, t_number))
				MCStringSetNumericValue(*m_string, t_number);
			else
				MCStringSetIsNotNumeric(*m_string);
		}
		
		if (p_form >= kFormNativeShared)
		{
			ASSERT_TRUE(MCStringCopy(*m_string, &m_copy));
		}
		if (p_form >= kFormNativeLeft)
			m_copy.Reset();
	}
	
	MCStringRef string(void) const { return *m_string; }
	MCStringRef copy(void) const { return *m_copy; }
	
private:
	MCAutoStringRef m_string;
	MCAutoStringRef m_copy;
};

// Characters that make the functions find something: few of them, so that they
// come often
const unichar_t kPlainChars[] = { 'a', 'b', ',', ':', ' ', '\n', '\r' };
const unichar_t kLetters[] = { 'a', 'A', 'b', 'B', 'e', 'E', 0xE9, 0xC9, 0xDF, 0xB5, 0xFF, '1', '.', '-', '*', '?', '[' };
const unichar_t kUnicodeChars[] = { 'a', 'A', 'e', 0xE9, 0xC9, 0x301, 0x391, 0x3B1, 0xD83D, 0xDE00, 0x200D, ',', '\n', 0x5D0 };
// Letters that only one side of a pair of cases has a native character for, and
// signs that are taken for a letter
const unichar_t kFoldingChars[] = { 'k', 'K', 0x212A, 0xFF, 0x178, 0xB5, 0x3BC, 0x39C, 0x3A9, 0x3C9, 0x2126, 0xE5, 0xC5, 0x212B, 0xDF, 0x1E9E, 's', 0x17F };
// Characters that are two or three when texts are compared: letters of Hebrew and
// Hindi, an accent, and notes, which are pairs of these units
const unichar_t kApartChars[] = { 0x5E9, 0xFB2A, 0x5C1, 0x5BC, 0xFB2C, 0x344, 0x308, 0x301, 0x958, 0x915, 0x93C, 0xD834, 0xDD5E, 0xDD57, 0xDD65, 'a', ',', '*' };
const unichar_t kNumberChars[] = { '0', '1', '2', '9', '.', '-', '+', 'e', ' ', 'x' };

enum
{
	kPlainKind,
	kLettersKind,
	kNumbersKind,
	kNativeKind,
	kSearchKindCount,       // the simple search knows the characters up to here
	
	kUnicodeKind = kSearchKindCount,
	kFoldingKind,
	kApartKind,
	kKindCount
};

template <size_t N>
unichar_t OneOf(const unichar_t (&p_chars)[N], Numbers& x_numbers)
{
	return p_chars[x_numbers.below(N)];
}

// Any character that this platform has a native one for. (Linux has the table of
// Windows for the case of native characters, and that takes some of its control
// characters for letters. These are left out.)
unichar_t AnyNative(Numbers& x_numbers)
{
	char_t t_char;
	do
		t_char = char_t(x_numbers.below(256));
#if defined(__ISO_8859_1__)
	while (t_char >= 0x80 && t_char < 0xA0);
#else
	while (false);
#endif
	return MCUnicodeCharMapFromNative(t_char);
}

Text SomeText(Numbers& x_numbers, uindex_t p_kind, uindex_t p_longest)
{
	Text t_text;
	uindex_t t_length;
	t_length = x_numbers.below(p_longest + 1);
	while (t_text.size() < t_length)
	{
		switch (p_kind)
		{
			case kPlainKind: t_text += OneOf(kPlainChars, x_numbers); break;
			case kLettersKind: t_text += OneOf(kLetters, x_numbers); break;
			case kNumbersKind: t_text += OneOf(kNumberChars, x_numbers); break;
			case kNativeKind: t_text += AnyNative(x_numbers); break;
			case kUnicodeKind: t_text += OneOf(kUnicodeChars, x_numbers); break;
			case kFoldingKind: t_text += OneOf(kFoldingChars, x_numbers); break;
			case kApartKind: t_text += OneOf(kApartChars, x_numbers); break;
		}
	}
	return t_text;
}

// Which cases to try, by default or by OXT_TEXT_FORMS
void WhichCases(uint64_t p_count, uint64_t& r_first, uint64_t& r_end)
{
	r_first = 1;
	const char *t_given;
	t_given = getenv("OXT_TEXT_FORMS");
	if (t_given != nullptr)
	{
		char *t_rest;
		r_first = strtoull(t_given, &t_rest, 10);
		if (*t_rest == ',')
			p_count = strtoull(t_rest + 1, nullptr, 10);
	}
	r_end = r_first + p_count;
}

////////////////////////////////////////////////////////////////////////////////
// What a function has given, as something that can be compared and read

class Told
{
public:
	void add(const char *p_what) { m_text += p_what; m_text += ' '; }
	void add(uint64_t p_number) { add(std::to_string(p_number).c_str()); }
	void add(bool p_value) { add(p_value ? "true" : "false"); }
	void add(const MCRange& p_range) { add((std::to_string(p_range.offset) + "+" + std::to_string(p_range.length)).c_str()); }
	void add_number(MCNumberRef p_number) { add(std::to_string(MCNumberFetchAsReal(p_number)).c_str()); }
	
	void add(const unichar_t *p_chars, uindex_t p_count)
	{
		m_text += '[';
		for (uindex_t i = 0; i < p_count; i++)
		{
			if (p_chars[i] >= 33 && p_chars[i] < 127)
				m_text += char(p_chars[i]);
			else
			{
				char t_hex[8];
				snprintf(t_hex, sizeof(t_hex), "\\%x", unsigned(p_chars[i]));
				m_text += t_hex;
			}
		}
		m_text += "] ";
	}
	
	void add(const Text& p_text) { add(p_text.data(), uindex_t(p_text.size())); }
	
	void add(MCStringRef p_string)
	{
		if (p_string == nil)
		{
			add("none");
			return;
		}
		std::vector<unichar_t> t_chars(MCStringGetLength(p_string) + 1);
		uindex_t t_count;
		t_count = MCStringGetChars(p_string, MCRangeMake(0, MCStringGetLength(p_string)), &t_chars[0]);
		add(&t_chars[0], t_count);
		
		// What a string says of its characters, and which number they are, is what
		// a new one with the same characters finds out.
		MCAutoStringRef t_new;
		if (!MCStringCreateWithChars(&t_chars[0], t_count, &t_new) ||
		    MCStringIsBasic(p_string) != MCStringIsBasic(*t_new) ||
		    MCStringIsTrivial(p_string) != MCStringIsTrivial(*t_new) ||
		    MCStringCanBeNative(p_string) != MCStringCanBeNative(*t_new))
			m_is_mistaken = true;
		
		real64_t t_noted_number, t_number;
		bool t_has_number, t_is_number;
		t_has_number = MCStringGetNumericValue(p_string, t_noted_number);
		t_is_number = MCTypeConvertStringToReal(*t_new, t_number);
		if ((t_has_number && !(t_is_number && t_noted_number == t_number)) ||
		    (MCStringIsNotNumeric(p_string) && t_is_number))
			m_is_mistaken = true;
	}
	
	void add(MCValueRef p_value)
	{
		if (p_value != nil && MCValueGetTypeCode(p_value) == kMCValueTypeCodeString)
			add(static_cast<MCStringRef>(p_value));
		else
			add("not a string");
	}
	
	// The keys and elements in an order that doesn't change
	void add(MCArrayRef p_array)
	{
		std::map<std::string, std::string> t_sorted;
		MCNameRef t_key;
		MCValueRef t_value;
		uintptr_t t_iterator;
		t_iterator = 0;
		while (MCArrayIterate(p_array, t_iterator, t_key, t_value))
		{
			Told t_told_key, t_told_value;
			t_told_key.add(MCNameGetString(t_key));
			t_told_value.add(t_value);
			t_sorted[t_told_key.text()] = t_told_value.text();
			m_is_mistaken = m_is_mistaken || t_told_key.is_mistaken() || t_told_value.is_mistaken();
		}
		m_text += '{';
		for (const auto& t_pair : t_sorted)
			m_text += t_pair.first + "= " + t_pair.second;
		m_text += "} ";
	}
	
	void add_bytes(const void *p_bytes, size_t p_count)
	{
		const byte_t *t_bytes;
		t_bytes = static_cast<const byte_t *>(p_bytes);
		m_text += '<';
		for (size_t i = 0; i < p_count; i++)
		{
			char t_hex[4];
			snprintf(t_hex, sizeof(t_hex), "%02x", unsigned(t_bytes[i]));
			m_text += t_hex;
		}
		m_text += "> ";
	}
	
	const std::string& text(void) const { return m_text; }
	
	// Whether a string has something wrong to say about its own characters
	bool is_mistaken(void) const { return m_is_mistaken; }
	
private:
	std::string m_text;
	bool m_is_mistaken = false;
};

////////////////////////////////////////////////////////////////////////////////
// The functions

// What a function is given: up to three texts, and numbers
struct Given
{
	MCStringRef text[3];
	uindex_t n[4];          // small numbers, some of them behind the end of a text
	MCStringOptions options;
	
	uindex_t length(int i) const { return MCStringGetLength(text[i]); }
	MCRange range(void) const { return MCRangeMake(n[0], n[1]); }
	// A place in the first text, and a range of it
	uindex_t index(void) const { return n[0] % (length(0) + 1); }
	MCRange inside(void) const { return MCRangeMake(index(), n[1] % (length(0) - index() + 1)); }
};

struct Function
{
	const char *name;
	int texts;               // how many it takes
	bool changes;            // whether it changes the first of them
	std::function<void (const Given&, Told&)> run;
};

// A few functions give one answer for a string that is held as native characters
// and another for the same one held with two bytes for each, and always have.
// MCStringUppercase is one, for a letter whose capital is not a native
// character. Scripts may count on either answer, so both stay. The comparison
// leaves out what has a character with two answers; the tests
// letters_with_no_native_capital and compatibility_forms say what they are.
typedef bool (*CopyChanged)(MCStringRef p_string, MCStringRef& r_changed);

bool HasTwoAnswers(MCStringRef p_text, CopyChanged p_function)
{
	static std::map<CopyChanged, std::vector<bool>> s_chars;
	std::vector<bool>& t_chars = s_chars[p_function];
	for (int i = int(t_chars.size()); i < 256; i++)
	{
		char_t t_char;
		t_char = char_t(i);
		MCAutoStringRef t_native, t_wide, t_from_native, t_from_wide;
		if (!MCStringCreateWithNativeChars(&t_char, 1, &t_native) ||
			!MCStringUnicodeCopy(*t_native, &t_wide) ||
			!p_function(*t_native, &t_from_native) ||
			!p_function(*t_wide, &t_from_wide))
			abort();
		t_chars.push_back(!MCStringIsEqualTo(*t_from_native, *t_from_wide, kMCStringOptionCompareExact));
	}
	
	if (!MCStringCanBeNative(p_text))
		return false;
	for (uindex_t i = 0; i < MCStringGetLength(p_text); i++)
		if (t_chars[MCStringGetNativeCharAtIndex(p_text, i)])
			return true;
	return false;
}

bool CopyInLowercase(MCStringRef p_string, MCStringRef& r_changed)
{
	return MCStringMutableCopy(p_string, r_changed) && MCStringLowercase(r_changed, kMCLocaleBasic);
}

bool CopyInUppercase(MCStringRef p_string, MCStringRef& r_changed)
{
	return MCStringMutableCopy(p_string, r_changed) && MCStringUppercase(r_changed, kMCLocaleBasic);
}

const codepoint_t kSomeChars[] = { 'a', 'B', ',', '\n', 0xE9, 0xC9, 0x3A9, 0x1F600, 0x301, 'e' };

std::vector<Function> AllFunctions(void)
{
	std::vector<Function> f;
	
#define READS(m_name, m_texts, ...) f.push_back(Function{m_name, m_texts, false, [](const Given& g, Told& t) __VA_ARGS__});
#define CHANGES(m_name, m_texts, ...) f.push_back(Function{m_name, m_texts, true, [](const Given& g, Told& t) __VA_ARGS__});
	READS("GetLength", 1, { t.add(uint64_t(MCStringGetLength(g.text[0]))); })
	READS("IsEmpty", 1, { t.add(MCStringIsEmpty(g.text[0])); })
	READS("IsInteger", 1, { t.add(MCStringIsInteger(g.text[0])); })
	READS("CanBeNative", 1, { t.add(MCStringCanBeNative(g.text[0])); })
	READS("CantBeEqualToNative", 1, { t.add(MCStringCantBeEqualToNative(g.text[0], g.options)); })
	READS("ResolvesLeftToRight", 1, { t.add(MCStringResolvesLeftToRight(g.text[0])); })
	READS("CopySubstring", 1, { MCAutoStringRef s; t.add(MCStringCopySubstring(g.text[0], g.range(), &s)); t.add(*s); })
	READS("MutableCopySubstring", 1, { MCAutoStringRef s; t.add(MCStringMutableCopySubstring(g.text[0], g.range(), &s)); t.add(*s); })
	READS("CopyReversed", 1, { MCAutoStringRef s; t.add(MCStringCopyReversed(g.text[0], &s)); t.add(*s); })
	READS("MutableCopy", 1, { MCAutoStringRef s; t.add(MCStringMutableCopy(g.text[0], &s)); t.add(*s); })
	READS("NativeCopy", 1, { MCAutoStringRef s; if (MCStringCanBeNative(g.text[0])) { t.add(MCStringNativeCopy(g.text[0], &s)); t.add(*s); } })
	READS("UnicodeCopy", 1, { MCAutoStringRef s; t.add(MCStringUnicodeCopy(g.text[0], &s)); t.add(*s); })
	READS("GetCodepointAtIndex", 1, { for (uindex_t i = 0; i < g.length(0); i++) t.add(uint64_t(MCStringGetCodepointAtIndex(g.text[0], i))); })
	READS("GetCharPtr", 1, { t.add(MCStringGetCharPtr(g.text[0]), g.length(0)); })
	READS("GetCharAtIndex", 1, { for (uindex_t i = 0; i < g.length(0); i++) t.add(uint64_t(MCStringGetCharAtIndex(g.text[0], i))); })
	READS("GetNativeCharAtIndex", 1, { for (uindex_t i = 0; i < g.length(0); i++) t.add(uint64_t(MCStringGetNativeCharAtIndex(g.text[0], i))); })
	READS("GetChars", 1, { std::vector<unichar_t> c(g.n[1] + 1); uindex_t n = MCStringGetChars(g.text[0], g.range(), &c[0]); t.add(&c[0], n); })
	READS("GetNativeChars", 1, { std::vector<char_t> c(g.n[1] + 1); uindex_t n = MCStringGetNativeChars(g.text[0], g.range(), &c[0]); t.add_bytes(&c[0], n); })
#define INDICES(m_name, m_call) READS(m_name, 1, { MCRange r = MCRangeMake(0, 0); bool ok = m_call; t.add(ok); if (ok) t.add(r); })
	INDICES("MapCodepointIndices", MCStringMapCodepointIndices(g.text[0], g.range(), r))
	INDICES("UnmapCodepointIndices", MCStringUnmapCodepointIndices(g.text[0], g.inside(), r))
	INDICES("MapGraphemeIndices", MCStringMapGraphemeIndices(g.text[0], g.range(), r))
	INDICES("UnmapGraphemeIndices", MCStringUnmapGraphemeIndices(g.text[0], g.inside(), r))
	INDICES("MapTrueWordIndices", MCStringMapTrueWordIndices(g.text[0], kMCLocaleBasic, g.range(), r))
	INDICES("UnmapTrueWordIndices", MCStringUnmapTrueWordIndices(g.text[0], kMCLocaleBasic, g.inside(), r))
	INDICES("MapSentenceIndices", MCStringMapSentenceIndices(g.text[0], kMCLocaleBasic, g.range(), r))
	INDICES("UnmapSentenceIndices", MCStringUnmapSentenceIndices(g.text[0], kMCLocaleBasic, g.inside(), r))
	INDICES("MapIndices codeunit", MCStringMapIndices(g.text[0], kMCCharChunkTypeCodeunit, g.inside(), r))
	INDICES("MapIndices codepoint", MCStringMapIndices(g.text[0], kMCCharChunkTypeCodepoint, g.inside(), r))
	INDICES("MapIndices grapheme", MCStringMapIndices(g.text[0], kMCCharChunkTypeGrapheme, g.inside(), r))
	INDICES("UnmapIndices codeunit", MCStringUnmapIndices(g.text[0], kMCCharChunkTypeCodeunit, g.inside(), r))
	INDICES("UnmapIndices codepoint", MCStringUnmapIndices(g.text[0], kMCCharChunkTypeCodepoint, g.inside(), r))
	INDICES("UnmapIndices grapheme", MCStringUnmapIndices(g.text[0], kMCCharChunkTypeGrapheme, g.inside(), r))
#define ENCODES(m_name, m_encoding) READS("Encode " m_name, 1, { for (int b = 0; b < 2; b++) { MCAutoDataRef d; bool ok = MCStringEncode(g.text[0], m_encoding, b != 0, &d); t.add(ok); if (ok) t.add_bytes(MCDataGetBytePtr(*d), MCDataGetLength(*d)); } })
	ENCODES("ASCII", kMCStringEncodingASCII)
	ENCODES("Windows1252", kMCStringEncodingWindows1252)
	ENCODES("MacRoman", kMCStringEncodingMacRoman)
	ENCODES("ISO8859_1", kMCStringEncodingISO8859_1)
	ENCODES("UTF8", kMCStringEncodingUTF8)
	ENCODES("UTF16", kMCStringEncodingUTF16)
	ENCODES("UTF16BE", kMCStringEncodingUTF16BE)
	ENCODES("UTF16LE", kMCStringEncodingUTF16LE)
	ENCODES("UTF32", kMCStringEncodingUTF32)
	ENCODES("UTF32BE", kMCStringEncodingUTF32BE)
	ENCODES("UTF32LE", kMCStringEncodingUTF32LE)
#define CONVERTS(m_name, m_type, m_count, m_call) READS(m_name, 1, { m_type *c = nil; m_count n = 0; bool ok = m_call(g.text[0], c, n); t.add(ok); if (ok) t.add_bytes(c, n * sizeof(m_type)); MCMemoryDeleteArray(c); })
	CONVERTS("ConvertToAscii", char_t, uindex_t, MCStringConvertToAscii)
	CONVERTS("ConvertToUnicode", unichar_t, uindex_t, MCStringConvertToUnicode)
	CONVERTS("ConvertToNative", char_t, uindex_t, MCStringConvertToNative)
	CONVERTS("NormalizeAndConvertToNative", char_t, uindex_t, MCStringNormalizeAndConvertToNative)
	CONVERTS("ConvertToUTF8", char, uindex_t, MCStringConvertToUTF8)
	CONVERTS("ConvertToSysString", char, size_t, MCStringConvertToSysString)
	READS("ConvertToUTF32", 1, { uint32_t *c = nil; uinteger_t n = 0; bool ok = MCStringConvertToUTF32(g.text[0], c, n); t.add(ok); if (ok) t.add_bytes(c, n * 4); MCMemoryDeallocate(c); })
	READS("Hash", 1, { t.add(uint64_t(MCStringHash(g.text[0], g.options))); })
	READS("IsGraphemeClusterBoundary", 1, { for (uindex_t i = 0; i <= g.length(0); i++) t.add(MCStringIsGraphemeClusterBoundary(g.text[0], i)); })
	READS("IsValidSurrogatePair", 1, { for (uindex_t i = 0; i < g.length(0); i++) t.add(MCStringIsValidSurrogatePair(g.text[0], i)); })
#define NORMALIZES(m_name, m_call) READS(m_name, 1, { MCAutoStringRef s; if (!HasTwoAnswers(g.text[0], m_call)) { t.add(m_call(g.text[0], &s)); t.add(*s); } })
	NORMALIZES("NormalizedCopyNFC", MCStringNormalizedCopyNFC)
	NORMALIZES("NormalizedCopyNFD", MCStringNormalizedCopyNFD)
	NORMALIZES("NormalizedCopyNFKC", MCStringNormalizedCopyNFKC)
	NORMALIZES("NormalizedCopyNFKD", MCStringNormalizedCopyNFKD)
	READS("BreakIntoChunks", 1, { MCRange *r = nil; uindex_t n = 0; t.add(MCStringBreakIntoChunks(g.text[0], kSomeChars[g.n[2] % 10], g.options, r, n)); for (uindex_t i = 0; i < n; i++) t.add(r[i]); MCMemoryDeleteArray(r); })
	READS("CountChar", 1, { t.add(uint64_t(MCStringCountChar(g.text[0], g.range(), kSomeChars[g.n[2] % 10], g.options))); })
	READS("FirstIndexOfChar", 1, { uindex_t o = 0; bool ok = MCStringFirstIndexOfChar(g.text[0], kSomeChars[g.n[2] % 10], g.n[0], g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("FirstIndexOfCharInRange", 1, { uindex_t o = 0; bool ok = MCStringFirstIndexOfCharInRange(g.text[0], kSomeChars[g.n[2] % 10], g.range(), g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("LastIndexOfChar", 1, { uindex_t o = 0; bool ok = MCStringLastIndexOfChar(g.text[0], kSomeChars[g.n[2] % 10], g.n[0], g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("DivideAtChar", 1, { MCAutoStringRef a; MCAutoStringRef b; bool ok = MCStringDivideAtChar(g.text[0], kSomeChars[g.n[2] % 10], g.options, &a, &b); t.add(ok); t.add(*a); t.add(*b); })
	READS("DivideAtIndex", 1, { MCAutoStringRef a; MCAutoStringRef b; bool ok = MCStringDivideAtIndex(g.text[0], g.index(), &a, &b); t.add(ok); t.add(*a); t.add(*b); })
	READS("Format", 1, { MCAutoStringRef s; t.add(MCStringFormat(&s, "<%@>", g.text[0])); t.add(*s); })
	READS("Name", 1, { MCNewAutoNameRef a; t.add(MCNameCreate(g.text[0], &a)); t.add(MCNameGetString(*a)); })
	READS("NameLookupCaseless", 1, { MCNewAutoNameRef a; if (MCNameCreate(g.text[0], &a)) t.add(MCNameLookupCaseless(g.text[0]) != nil); })
	READS("NumberParseInteger", 1, { MCAutoNumberRef a; bool ok = MCNumberParseInteger(g.text[0], &a); t.add(ok); if (ok) t.add(std::to_string(MCNumberFetchAsReal(*a)).c_str()); })
	READS("NumberParseOffset", 1, { MCAutoNumberRef a; MCRange r = g.inside(); bool ok = MCNumberParseOffset(g.text[0], r.offset, r.length, &a); t.add(ok); if (ok) t.add(std::to_string(MCNumberFetchAsReal(*a)).c_str()); })
	READS("NumberParseOffsetPartial", 1, { MCAutoNumberRef a; uindex_t n = 0; bool ok = MCNumberParseOffsetPartial(g.text[0], g.index(), n, &a); t.add(ok); if (ok) { t.add(uint64_t(n)); t.add(std::to_string(MCNumberFetchAsReal(*a)).c_str()); } })
	READS("DataConvertStringToData", 1, { MCAutoDataRef d; bool ok = MCDataConvertStringToData(g.text[0], &d); t.add(ok); if (ok) t.add_bytes(MCDataGetBytePtr(*d), MCDataGetLength(*d)); })
	READS("NumberParse", 1, { MCAutoNumberRef a; bool ok = MCNumberParse(g.text[0], &a); t.add(ok); if (ok) t.add(std::to_string(MCNumberFetchAsReal(*a)).c_str()); })
	READS("ConvertStringToReal", 1, { real64_t a = 0; bool ok = MCTypeConvertStringToReal(g.text[0], a); t.add(ok); if (ok) t.add(std::to_string(a).c_str()); })
	READS("ConvertStringToLongInteger", 1, { integer_t a = 0; bool ok = MCTypeConvertStringToLongInteger(g.text[0], a); t.add(ok); if (ok) t.add(std::to_string(a).c_str()); })
	READS("ConvertStringToBool", 1, { bool a = false; bool ok = MCTypeConvertStringToBool(g.text[0], a); t.add(ok); if (ok) t.add(a); })
	READS("IsEqualToNativeChars", 1, { static const char_t c[] = { 'a', 0xE9, 'B', ',' }; uindex_t n = g.n[2] % 5; t.add(MCStringIsEqualToNativeChars(g.text[0], c, n, g.options)); t.add(MCStringSubstringIsEqualToNativeChars(g.text[0], g.range(), c, n, g.options)); })
	READS("BeginsWithCString", 1, { static const char *const c[] = { "", "a", "B", "1", "ab", ",", "e" }; t.add(MCStringBeginsWithCString(g.text[0], (const char_t *)c[g.n[2] % 7], g.options)); })
	READS("EndsWithCString", 1, { static const char *const c[] = { "", "a", "B", "1", "ab", ",", "e" }; t.add(MCStringEndsWithCString(g.text[0], (const char_t *)c[g.n[2] % 7], g.options)); })
	READS("IsEqualToCString", 1, { static const char *const c[] = { "", "a", "B", "1", "ab", ",", "e" }; t.add(MCStringIsEqualToCString(g.text[0], c[g.n[2] % 7], g.options)); t.add(MCStringSubstringIsEqualToCString(g.text[0], g.range(), c[g.n[2] % 7], g.options)); })
	READS("ListAppend", 1, { MCAutoListRef l; MCAutoStringRef s; if (MCListCreateMutable(',', &l) && MCListAppend(*l, g.text[0]) && MCListAppendSubstring(*l, g.text[0], g.inside()) && MCListCopyAsString(*l, &s)) t.add(*s); })

	// These take the text over, whoever else has it
	READS("CopyAndRelease", 1, { MCStringRef s = nil; bool ok = MCStringCopyAndRelease(MCValueRetain(g.text[0]), s); t.add(ok); if (ok) { t.add(s); MCValueRelease(s); } })
	READS("CopySubstringAndRelease", 1, { MCStringRef s = nil; bool ok = MCStringCopySubstringAndRelease(MCValueRetain(g.text[0]), g.range(), s); t.add(ok); if (ok) { t.add(s); MCValueRelease(s); } })
	READS("MutableCopyAndRelease", 1, { MCStringRef s = nil; bool ok = MCStringMutableCopyAndRelease(MCValueRetain(g.text[0]), s); t.add(ok); if (ok) { t.add(MCStringAppendNativeChar(s, 'z')); t.add(s); MCValueRelease(s); } })
	READS("MutableCopySubstringAndRelease", 1, { MCStringRef s = nil; bool ok = MCStringMutableCopySubstringAndRelease(MCValueRetain(g.text[0]), g.range(), s); t.add(ok); if (ok) { t.add(MCStringPrependNativeChar(s, 'z')); t.add(s); MCValueRelease(s); } })
	READS("EncodeAndRelease", 1, { MCDataRef d = nil; bool ok = MCStringEncodeAndRelease(MCValueRetain(g.text[0]), kMCStringEncodingUTF8, false, d); t.add(ok); if (ok) { t.add_bytes(MCDataGetBytePtr(d), MCDataGetLength(d)); MCValueRelease(d); } })
	READS("NameCreateAndRelease", 1, { MCNewAutoNameRef a; bool ok = MCNameCreateAndRelease(MCValueRetain(g.text[0]), &a); t.add(ok); if (ok) t.add(MCNameGetString(*a)); })
	READS("ValueInter", 1, { MCStringRef s = nil; bool ok = MCValueInter(g.text[0], s); t.add(ok); if (ok) { t.add(s); MCValueRelease(s); } })

	READS("IsEqualTo", 2, { t.add(MCStringIsEqualTo(g.text[0], g.text[1], g.options)); })
	READS("SubstringIsEqualTo", 2, { t.add(MCStringSubstringIsEqualTo(g.text[0], g.range(), g.text[1], g.options)); })
	READS("SubstringIsEqualToSubstring", 2, { t.add(MCStringSubstringIsEqualToSubstring(g.text[0], g.range(), g.text[1], MCRangeMake(g.n[2], g.n[1]), g.options)); })
	READS("CompareTo", 2, { compare_t c = MCStringCompareTo(g.text[0], g.text[1], g.options); t.add(c < 0 ? "less" : c > 0 ? "more" : "equal"); })
	READS("NameIsEqualTo", 2, { MCNewAutoNameRef a; MCNewAutoNameRef b; if (MCNameCreate(g.text[0], &a) && MCNameCreate(g.text[1], &b)) t.add(MCNameIsEqualTo(*a, *b, g.options)); })
	READS("BeginsWith", 2, { uindex_t n = 0; bool ok = MCStringBeginsWith(g.text[0], g.text[1], g.options, &n); t.add(ok); if (ok) t.add(uint64_t(n)); })
	READS("SharedPrefix", 2, { uindex_t n = 0; bool ok = MCStringSharedPrefix(g.text[0], g.range(), g.text[1], g.options, n); t.add(ok); if (ok) t.add(uint64_t(n)); })
	READS("EndsWith", 2, { uindex_t n = 0; bool ok = MCStringEndsWith(g.text[0], g.text[1], g.options, &n); t.add(ok); if (ok) t.add(uint64_t(n)); })
	READS("SharedSuffix", 2, { uindex_t n = 0; bool ok = MCStringSharedSuffix(g.text[0], g.range(), g.text[1], g.options, n); t.add(ok); if (ok) t.add(uint64_t(n)); })
	READS("Contains", 2, { t.add(MCStringContains(g.text[0], g.text[1], g.options)); })
	READS("SubstringContains", 2, { t.add(MCStringSubstringContains(g.text[0], g.range(), g.text[1], g.options)); })
	READS("FirstIndexOf", 2, { uindex_t o = 0; bool ok = MCStringFirstIndexOf(g.text[0], g.text[1], g.n[0], g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("FirstIndexOfStringInRange", 2, { uindex_t o = 0; bool ok = MCStringFirstIndexOfStringInRange(g.text[0], g.text[1], g.range(), g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("LastIndexOf", 2, { uindex_t o = 0; bool ok = MCStringLastIndexOf(g.text[0], g.text[1], g.n[0], g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("LastIndexOfStringInRange", 2, { uindex_t o = 0; bool ok = MCStringLastIndexOfStringInRange(g.text[0], g.text[1], g.range(), g.options, o); t.add(ok); if (ok) t.add(uint64_t(o)); })
	READS("Find", 2, { MCRange r = MCRangeMake(0, 0); bool ok = MCStringFind(g.text[0], g.range(), g.text[1], g.options, &r); t.add(ok); if (ok) t.add(r); })
	READS("Count", 2, { t.add(uint64_t(MCStringCount(g.text[0], g.range(), g.text[1], g.options))); })
	READS("WildcardMatch", 2, { t.add(MCStringWildcardMatch(g.text[0], g.range(), g.text[1], g.options)); })
	READS("SplitByDelimiter", 2, { MCAutoProperListRef l; bool ok = MCStringSplitByDelimiter(g.text[0], g.text[1], g.options, &l); t.add(ok); if (ok) for (uindex_t i = 0; i < MCProperListGetLength(*l); i++) t.add(MCProperListFetchElementAtIndex(*l, i)); })
	READS("Split", 2, { MCAutoArrayRef a; bool ok = MCStringSplit(g.text[0], g.text[1], nil, g.options, &a); t.add(ok); if (ok) t.add(*a); })
	READS("CreateWithStrings", 2, { MCAutoStringRef s; t.add(MCStringCreateWithStrings(&s, g.text[0], g.text[1])); t.add(*s); })
	READS("CreateWithStringsAndSeparator", 2, { MCAutoStringRef s; t.add(MCStringCreateWithStringsAndSeparator(&s, g.n[2] % 2 ? ',' : 0x3A9, g.text[0], g.text[1])); t.add(*s); })
	READS("Format %*s", 2, { MCAutoStringRef s; t.add(MCStringFormat(&s, "%@%*s%@", g.text[0], int(g.n[2] % 5), "", g.text[1])); t.add(*s); })

	READS("Split with keys", 3, { MCAutoArrayRef a; bool ok = MCStringSplit(g.text[0], g.text[1], g.text[2], g.options, &a); t.add(ok); if (ok) t.add(*a); })
	READS("DelimitedOffset", 3, { uindex_t i = 0; MCRange a = MCRangeMake(0, 0); MCRange b = a; MCRange c = a; bool ok = MCStringDelimitedOffset(g.text[0], g.range(), g.text[1], g.text[2], g.n[2] % 3, g.options, i, &a, &b, &c); t.add(ok); if (ok) { t.add(uint64_t(i)); t.add(a); t.add(b); t.add(c); } })
	READS("ForwardDelimitedRegion", 2, { MCRange r = MCRangeMake(0, 0); bool ok = MCStringForwardDelimitedRegion(g.text[0], g.range(), g.text[1], MCRangeMake(g.n[2] % 4, g.n[3] % 4), g.options, r); t.add(ok); if (ok) t.add(r); })

	CHANGES("Lowercase", 1, { if (!HasTwoAnswers(g.text[0], CopyInLowercase)) t.add(MCStringLowercase(g.text[0], kMCLocaleBasic)); })
	CHANGES("Uppercase", 1, { if (!HasTwoAnswers(g.text[0], CopyInUppercase)) t.add(MCStringUppercase(g.text[0], kMCLocaleBasic)); })
	CHANGES("Fold", 1, { t.add(MCStringFold(g.text[0], g.options)); })
	CHANGES("Nativize", 1, { if (MCStringCanBeNative(g.text[0])) MCStringNativize(g.text[0]); })
	CHANGES("Remove", 1, { t.add(MCStringRemove(g.text[0], g.range())); })
	CHANGES("Substring", 1, { t.add(MCStringSubstring(g.text[0], g.range())); })
	CHANGES("AppendChar", 1, { t.add(MCStringAppendChar(g.text[0], unichar_t(kSomeChars[g.n[2] % 7]))); })
	CHANGES("AppendNativeChar", 1, { t.add(MCStringAppendNativeChar(g.text[0], char_t(kSomeChars[g.n[2] % 6]))); })
	CHANGES("AppendCodepoint", 1, { t.add(MCStringAppendCodepoint(g.text[0], kSomeChars[g.n[2] % 10])); })
	CHANGES("AppendChars", 1, { static const unichar_t c[] = { 'q', 0xE9, 0x3A9 }; t.add(MCStringAppendChars(g.text[0], c, g.n[2] % 4)); })
	CHANGES("AppendNativeChars", 1, { static const char_t c[] = { 'q', 0xE9, 'z' }; t.add(MCStringAppendNativeChars(g.text[0], c, g.n[2] % 4)); })
	CHANGES("PrependChar", 1, { t.add(MCStringPrependChar(g.text[0], unichar_t(kSomeChars[g.n[2] % 7]))); })
	CHANGES("PrependNativeChar", 1, { t.add(MCStringPrependNativeChar(g.text[0], char_t(kSomeChars[g.n[2] % 6]))); })
	CHANGES("PrependCodepoint", 1, { t.add(MCStringPrependCodepoint(g.text[0], kSomeChars[g.n[2] % 10])); })
	CHANGES("PrependChars", 1, { static const unichar_t c[] = { 'q', 0xE9, 0x3A9 }; t.add(MCStringPrependChars(g.text[0], c, g.n[2] % 4)); })
	CHANGES("PrependNativeChars", 1, { static const char_t c[] = { 'q', 0xE9, 'z' }; t.add(MCStringPrependNativeChars(g.text[0], c, g.n[2] % 4)); })
	CHANGES("InsertChar", 1, { t.add(MCStringInsertChar(g.text[0], g.n[0], unichar_t(kSomeChars[g.n[2] % 7]))); })
	CHANGES("InsertNativeChar", 1, { t.add(MCStringInsertNativeChar(g.text[0], g.n[0], char_t(kSomeChars[g.n[2] % 6]))); })
	CHANGES("InsertChars", 1, { static const unichar_t c[] = { 'q', 0xE9, 0x3A9 }; t.add(MCStringInsertChars(g.text[0], g.n[0], c, g.n[2] % 4)); })
	CHANGES("InsertNativeChars", 1, { static const char_t c[] = { 'q', 0xE9, 'z' }; t.add(MCStringInsertNativeChars(g.text[0], g.n[0], c, g.n[2] % 4)); })
	CHANGES("InsertCodepoint", 1, { t.add(MCStringInsertCodepoint(g.text[0], g.n[0], kSomeChars[g.n[3] % 10])); })
	CHANGES("FindAndReplaceChar", 1, { t.add(MCStringFindAndReplaceChar(g.text[0], kSomeChars[g.n[2] % 7], kSomeChars[g.n[3] % 7], g.options)); })
	CHANGES("AppendFormat", 1, { t.add(MCStringAppendFormat(g.text[0], "%d", int(g.n[2]))); })
	CHANGES("Append", 2, { t.add(MCStringAppend(g.text[0], g.text[1])); })
	CHANGES("AppendSubstring", 2, { t.add(MCStringAppendSubstring(g.text[0], g.text[1], g.range())); })
	CHANGES("Prepend", 2, { t.add(MCStringPrepend(g.text[0], g.text[1])); })
	CHANGES("PrependSubstring", 2, { t.add(MCStringPrependSubstring(g.text[0], g.text[1], g.range())); })
	CHANGES("Insert", 2, { t.add(MCStringInsert(g.text[0], g.n[2], g.text[1])); })
	CHANGES("InsertSubstring", 2, { t.add(MCStringInsertSubstring(g.text[0], g.n[2], g.text[1], g.range())); })
	CHANGES("Replace", 2, { t.add(MCStringReplace(g.text[0], g.range(), g.text[1])); })
	CHANGES("Pad", 2, { t.add(MCStringPad(g.text[0], g.index(), g.n[2] % 4, g.text[1])); })
	CHANGES("FindAndReplace", 3, { t.add(MCStringFindAndReplace(g.text[0], g.text[1], g.text[2], g.options)); })
	// A text that is changed by itself
	CHANGES("Append to itself", 1, { t.add(MCStringAppend(g.text[0], g.text[0])); })
	CHANGES("Prepend to itself", 1, { t.add(MCStringPrepend(g.text[0], g.text[0])); })
	CHANGES("Insert in itself", 1, { t.add(MCStringInsert(g.text[0], g.n[2], g.text[0])); })
	CHANGES("Replace by itself", 1, { t.add(MCStringReplace(g.text[0], g.range(), g.text[0])); })
	CHANGES("Append a part of itself", 1, { t.add(MCStringAppendSubstring(g.text[0], g.text[0], g.range())); })
	CHANGES("Prepend a part of itself", 1, { t.add(MCStringPrependSubstring(g.text[0], g.text[0], g.range())); })
	CHANGES("Insert a part of itself", 1, { t.add(MCStringInsertSubstring(g.text[0], g.n[2], g.text[0], g.range())); })
	return f;
}

// One case: a few texts and numbers, and each function with these texts held in
// several ways
void RunCase(uint64_t p_case, const std::vector<Function>& p_functions, uindex_t p_ways, std::map<std::string, std::vector<std::string> >& x_found, uint64_t& x_calls)
{
	Numbers n(p_case);
	
	Text t_texts[3];
	uindex_t t_kind;
	bool t_has_folding;
	t_kind = n.below(kKindCount);
	t_has_folding = t_kind == kFoldingKind;
	t_texts[0] = SomeText(n, t_kind, n.below(8) == 0 ? 40 : 12);
	for (int i = 1; i < 3; i++)
	{
		uindex_t t_other_kind;
		t_other_kind = n.below(3) == 0 ? n.below(kKindCount) : t_kind;
		t_has_folding = t_has_folding || t_other_kind == kFoldingKind;
		t_texts[i] = SomeText(n, t_other_kind, n.below(3) == 0 ? 6 : 2);
	}
	
	Given g;
	for (int i = 0; i < 4; i++)
		g.n[i] = n.below(8) == 0 ? n.below(50) : n.below(uindex_t(t_texts[0].size()) + 2);
	g.options = n.below(4);
	
	// With the formSensitive alone, the Kelvin sign is no k for a native text,
	// but it is one for a text with a special character. That is so on purpose
	// (chars_that_are_native_ones_otherwise in test_string.cpp).
	if (t_has_folding && g.options == kMCStringOptionCompareFolded)
		g.options = kMCStringOptionCompareCaseless;
	
	// Some texts have characters that need two bytes
	bool t_can_be_native[3];
	for (int i = 0; i < 3; i++)
	{
		MCAutoStringRef t_string;
		ASSERT_TRUE(MCStringCreateWithChars(t_texts[i].data(), uindex_t(t_texts[i].size()), &t_string));
		t_can_be_native[i] = MCStringIsNative(*t_string);
	}
	
	for (const Function& f : p_functions)
	{
		std::string t_first, t_first_way;
		bool t_first_stays_native;
		t_first_stays_native = false;
		for (uindex_t t_way = 0; t_way < p_ways; t_way++)
		{
			Held t_held[3];
			std::string t_this_way;
			for (int i = 0; i < f.texts; i++)
			{
				// (The first way is the simplest: one byte for a character,
				// where the text can be held so.)
				uindex_t t_form;
				t_form = t_way == 0 ? uindex_t(kFormNative) : n.below(kFormCount);
				if (i == 0 && f.changes && t_form < kFormNativeMutable)
					t_form += kFormNativeMutable;
				if (!t_can_be_native[i])
					t_form |= 1;
				
				bool t_looked_at;
				t_looked_at = t_way != 0 && n.below(2) == 0;
				ASSERT_NO_FATAL_FAILURE(t_held[i].make(t_texts[i], Form(t_form), t_looked_at));
				g.text[i] = t_held[i].string();
				
				t_this_way += (i == 0 ? "" : ", ");
				t_this_way += kFormNames[t_form];
				t_this_way += t_looked_at ? " (looked at)" : "";
			}
			
			bool t_was_native;
			t_was_native = f.changes && MCStringIsNative(g.text[0]);
			
			x_calls++;
			Told t;
			f.run(g, t);
			if (f.changes)
				t.add(g.text[0]);
			if (t.is_mistaken())
				x_found[std::string(f.name) + ", what the string knows of itself"].push_back("case " + std::to_string(p_case) + ", " + t_this_way + ": " + t.text());
			
			// Whether a native text is still one afterwards depends on what was
			// put into it, and not on how that was held. (Bytes that a script
			// puts behind a native text make bytes of it.) MCStringFindAndReplace
			// makes Unicode of all three if one of them is, and always has.
			if (t_was_native && strcmp(f.name, "FindAndReplace") != 0)
			{
				if (t_way == 0)
					t_first_stays_native = MCStringIsNative(g.text[0]);
				else if (t_first_stays_native != MCStringIsNative(g.text[0]))
					t.add(t_first_stays_native ? "IS NATIVE NO LONGER" : "IS STILL NATIVE");
			}
			
			// Nothing else may have changed.
			for (int i = 0; i < f.texts; i++)
			{
				Told t_was, t_is, t_copy_is;
				t_was.add(t_texts[i]);
				t_is.add(t_held[i].string());
				t_copy_is.add(t_held[i].copy());
				if (!(i == 0 && f.changes) && t_is.text() != t_was.text())
					t.add("AN ARGUMENT HAS CHANGED");
				if (t_held[i].copy() != nil && t_copy_is.text() != t_was.text())
					t.add("A COPY HAS CHANGED");
			}
			// Nor may the empty string, which is one for everybody.
			ASSERT_TRUE(MCStringIsNative(kMCEmptyString)) << f.name << " has changed the empty string";
			
			if (t_way == 0)
			{
				t_first = t.text();
				t_first_way = t_this_way;
			}
			else if (t.text() != t_first)
			{
				Told t_with;
				for (int i = 0; i < f.texts; i++)
					t_with.add(t_texts[i]);
				t_with.add("numbers");
				for (int i = 0; i < 4; i++)
					t_with.add(uint64_t(g.n[i]));
				t_with.add("options");
				t_with.add(uint64_t(g.options));
				x_found[f.name].push_back("case " + std::to_string(p_case) + ": " + t_with.text() +
				                          "\n    " + t_first_way + ": " + t_first +
				                          "\n    " + t_this_way + ": " + t.text());
				break;
			}
		}
	}
}

TEST(string_forms, same_answer_however_the_text_is_held)
{
	std::vector<Function> t_functions;
	t_functions = AllFunctions();
	
	uint64_t t_first, t_end;
	WhichCases(1000, t_first, t_end);
	
	std::map<std::string, std::vector<std::string> > t_found;
	uint64_t t_calls;
	t_calls = 0;
	for (uint64_t i = t_first; i < t_end; i++)
		ASSERT_NO_FATAL_FAILURE(RunCase(i, t_functions, 6, t_found, t_calls));
	
	for (const auto& t_pair : t_found)
	{
		// The shortest of them says it best.
		const std::string *t_shortest;
		t_shortest = &t_pair.second[0];
		for (const std::string& t_one : t_pair.second)
			if (t_one.size() < t_shortest->size())
				t_shortest = &t_one;
		ADD_FAILURE() << t_pair.first << ", " << t_pair.second.size() << " times, such as\n  " << *t_shortest;
	}
	EXPECT_GE(t_calls, (t_end - t_first) * t_functions.size());
}

////////////////////////////////////////////////////////////////////////////////
// The searches, against a simple one. Its texts have no characters that join
// with others or that take two units, so that a character is a place.

const uindex_t kNowhere = UINDEX_MAX;

unichar_t Folded(unichar_t p_char)
{
	char_t t_native;
	if (!MCUnicodeCharMapToNative(p_char, t_native))
		return p_char;
	return MCUnicodeCharMapFromNative(MCNativeCharFold(t_native));
}

class SimpleSearch
{
public:
	SimpleSearch(const Text& p_text, MCStringOptions p_options) : m_text(p_text), m_folds((p_options & kMCStringOptionFoldBit) != 0) {}
	
	bool is_at(uindex_t p_place, uindex_t p_end, const Text& p_needle) const
	{
		if (p_needle.empty() || p_place > p_end || p_end - p_place < p_needle.size())
			return false;
		for (uindex_t i = 0; i < p_needle.size(); i++)
			if (!same(m_text[p_place + i], p_needle[i]))
				return false;
		return true;
	}
	
	// The first and the last place in a range
	uindex_t first(const Text& p_needle, uindex_t p_start, uindex_t p_end) const
	{
		for (uindex_t i = p_start; i < p_end; i++)
			if (is_at(i, p_end, p_needle))
				return i;
		return kNowhere;
	}
	uindex_t last(const Text& p_needle, uindex_t p_start, uindex_t p_end) const
	{
		for (uindex_t i = p_end; i > p_start; i--)
			if (is_at(i - 1, p_end, p_needle))
				return i - 1;
		return kNowhere;
	}
	
	// The places one after the other
	std::vector<uindex_t> all(const Text& p_needle, uindex_t p_start, uindex_t p_end) const
	{
		std::vector<uindex_t> t_places;
		for (uindex_t i = first(p_needle, p_start, p_end); i != kNowhere; i = first(p_needle, i + uindex_t(p_needle.size()), p_end))
			t_places.push_back(i);
		return t_places;
	}
	
	// How many characters are the same from the start or from the end on
	uindex_t prefix(const Text& p_other) const
	{
		uindex_t i;
		for (i = 0; i < m_text.size() && i < p_other.size() && same(m_text[i], p_other[i]); i++)
			;
		return i;
	}
	uindex_t suffix(const Text& p_other) const
	{
		uindex_t i;
		for (i = 0; i < m_text.size() && i < p_other.size() && same(m_text[m_text.size() - 1 - i], p_other[p_other.size() - 1 - i]); i++)
			;
		return i;
	}
	
private:
	bool same(unichar_t p_left, unichar_t p_right) const
	{
		return m_folds ? Folded(p_left) == Folded(p_right) : p_left == p_right;
	}
	
	const Text& m_text;
	bool m_folds;
};

// What is found, as the functions of foundation.h say it and as the simple
// search does
#define EXPECT_PLACE(m_expected, m_call) \
	do { \
		uindex_t t_place = kNowhere; \
		bool t_is_there = m_call; \
		EXPECT_EQ((m_expected) != kNowhere, t_is_there) << #m_call; \
		if (t_is_there) \
		{ \
			EXPECT_EQ(m_expected, t_place) << #m_call; \
		} \
	} while (0)

void SearchCase(uint64_t p_case)
{
	Numbers n(p_case);
	
	uindex_t t_kind;
	t_kind = n.below(kSearchKindCount);
	
	Text t_text, t_needle, t_key, t_other;
	t_text = SomeText(n, t_kind, n.below(8) == 0 ? 60 : 12);
	do
		t_needle = SomeText(n, t_kind, n.below(3) == 0 ? 4 : 2);
	while (t_needle.empty());
	do
		t_key = SomeText(n, t_kind, n.below(3) == 0 ? 4 : 2);
	while (t_key.empty());
	// (sometimes the start, sometimes the end of the text)
	t_other = SomeText(n, t_kind, 6);
	if (n.below(3) == 0)
		t_other = t_text.substr(0, n.below(uindex_t(t_text.size()) + 1)) + t_other;
	else if (n.below(3) == 0)
		t_other += t_text.substr(n.below(uindex_t(t_text.size()) + 1));
	
	MCStringOptions t_options;
	t_options = n.below(4);
	uindex_t t_length, t_start, t_end, t_skip;
	t_length = uindex_t(t_text.size());
	t_start = n.below(3) == 0 ? n.below(t_length + 1) : 0;
	t_end = n.below(3) == 0 ? t_start + n.below(t_length - t_start + 1) : t_length;
	t_skip = n.below(4);
	
	Told t_with;
	t_with.add(t_text);
	t_with.add(t_needle);
	t_with.add(t_key);
	t_with.add(t_other);
	t_with.add(MCRangeMakeMinMax(t_start, t_end));
	t_with.add(uint64_t(t_skip));
	t_with.add("options");
	t_with.add(uint64_t(t_options));
	SCOPED_TRACE("case " + std::to_string(p_case) + ": " + t_with.text());
	
	Held t_held, t_held_needle, t_held_key, t_held_other;
	ASSERT_NO_FATAL_FAILURE(t_held.make(t_text, Form(n.below(kFormCount)), n.below(2) == 0));
	ASSERT_NO_FATAL_FAILURE(t_held_needle.make(t_needle, Form(n.below(kFormCount)), n.below(2) == 0));
	ASSERT_NO_FATAL_FAILURE(t_held_key.make(t_key, Form(n.below(kFormCount)), n.below(2) == 0));
	ASSERT_NO_FATAL_FAILURE(t_held_other.make(t_other, Form(n.below(kFormCount)), n.below(2) == 0));
	MCStringRef t_string, t_needle_string, t_key_string, t_other_string;
	t_string = t_held.string();
	t_needle_string = t_held_needle.string();
	t_key_string = t_held_key.string();
	t_other_string = t_held_other.string();
	
	SimpleSearch t_simple(t_text, t_options);
	MCRange t_range;
	t_range = MCRangeMakeMinMax(t_start, t_end);
	std::vector<uindex_t> t_all, t_all_in_range;
	t_all = t_simple.all(t_needle, 0, t_length);
	t_all_in_range = t_simple.all(t_needle, t_start, t_end);
	
	// Where it is
	EXPECT_PLACE(t_simple.first(t_needle, t_start, t_length), MCStringFirstIndexOf(t_string, t_needle_string, t_start, t_options, t_place));
	EXPECT_PLACE(t_simple.first(t_needle, t_start, t_end), MCStringFirstIndexOfStringInRange(t_string, t_needle_string, t_range, t_options, t_place));
	EXPECT_PLACE(t_simple.last(t_needle, 0, t_end), MCStringLastIndexOf(t_string, t_needle_string, t_end, t_options, t_place));
	EXPECT_PLACE(t_simple.last(t_needle, t_start, t_end), MCStringLastIndexOfStringInRange(t_string, t_needle_string, t_range, t_options, t_place));
	
	Text t_char(1, t_needle[0]);
	EXPECT_PLACE(t_simple.first(t_char, t_start, t_length), MCStringFirstIndexOfChar(t_string, t_char[0], t_start, t_options, t_place));
	EXPECT_PLACE(t_simple.first(t_char, t_start, t_end), MCStringFirstIndexOfCharInRange(t_string, t_char[0], t_range, t_options, t_place));
	EXPECT_PLACE(t_simple.last(t_char, 0, t_end), MCStringLastIndexOfChar(t_string, t_char[0], t_end, t_options, t_place));
	
	MCRange t_found;
	t_found = MCRangeMake(kNowhere, 0);
	EXPECT_EQ(!t_all_in_range.empty(), MCStringFind(t_string, t_range, t_needle_string, t_options, &t_found));
	if (!t_all_in_range.empty())
	{
		EXPECT_EQ(t_all_in_range[0], t_found.offset);
		EXPECT_EQ(t_needle.size(), t_found.length);
	}
	
	// Whether it is there, and how often
	EXPECT_EQ(!t_all.empty(), MCStringContains(t_string, t_needle_string, t_options));
	EXPECT_EQ(!t_all_in_range.empty(), MCStringSubstringContains(t_string, t_range, t_needle_string, t_options));
	EXPECT_EQ(t_all_in_range.size(), MCStringCount(t_string, t_range, t_needle_string, t_options));
	EXPECT_EQ(t_simple.all(t_char, t_start, t_end).size(), MCStringCountChar(t_string, t_range, t_char[0], t_options));
	
	// The start, the end and the whole
	uindex_t t_prefix, t_suffix, t_match;
	t_prefix = t_simple.prefix(t_other);
	t_suffix = t_simple.suffix(t_other);
	EXPECT_EQ(t_prefix == t_other.size(), MCStringBeginsWith(t_string, t_other_string, t_options, &t_match));
	EXPECT_EQ(t_suffix == t_other.size(), MCStringEndsWith(t_string, t_other_string, t_options, &t_match));
	EXPECT_EQ(t_prefix == t_other.size() && t_prefix == t_length, MCStringIsEqualTo(t_string, t_other_string, t_options));
	
	int t_order;
	if (t_prefix < t_length && t_prefix < t_other.size())
	{
		bool t_folds;
		t_folds = (t_options & kMCStringOptionFoldBit) != 0;
		unichar_t t_left, t_right;
		t_left = t_folds ? Folded(t_text[t_prefix]) : t_text[t_prefix];
		t_right = t_folds ? Folded(t_other[t_prefix]) : t_other[t_prefix];
		t_order = t_left < t_right ? -1 : 1;
	}
	else
		t_order = t_length < t_other.size() ? -1 : t_length > t_other.size() ? 1 : 0;
	compare_t t_compared;
	t_compared = MCStringCompareTo(t_string, t_other_string, t_options);
	EXPECT_EQ(t_order, t_compared < 0 ? -1 : t_compared > 0 ? 1 : 0);
	
	// Between the places: replace, split and the offset of an item
	{
		Text t_expected;
		uindex_t t_from;
		t_from = 0;
		for (uindex_t t_place : t_all)
		{
			t_expected += t_text.substr(t_from, t_place - t_from) + t_other;
			t_from = t_place + uindex_t(t_needle.size());
		}
		t_expected += t_text.substr(t_from);
		
		MCAutoStringRef t_replaced;
		ASSERT_TRUE(MCStringMutableCopy(t_string, &t_replaced));
		ASSERT_TRUE(MCStringFindAndReplace(*t_replaced, t_needle_string, t_other_string, t_options));
		Told t_is, t_should_be;
		t_is.add(*t_replaced);
		t_should_be.add(t_expected);
		EXPECT_EQ(t_should_be.text(), t_is.text()) << "MCStringFindAndReplace";
	}
	{
		// (A delimiter at the very end has no element behind it.)
		Told t_expected, t_expected_keyed;
		std::map<std::string, std::string> t_elements;
		uindex_t t_from;
		t_from = 0;
		while (t_from < t_length)
		{
			uindex_t t_to;
			t_to = t_simple.first(t_needle, t_from, t_length);
			if (t_to == kNowhere)
				t_to = t_length;
			t_expected.add(t_text.substr(t_from, t_to - t_from));
			t_from = t_to + uindex_t(t_needle.size());
		}
		
		// With keys: what comes first, the delimiter of the key or that of the
		// element. Without its own, an element is a key.
		t_from = 0;
		while (t_from < t_length)
		{
			uindex_t t_key_end, t_value, t_to;
			for (t_key_end = t_from; t_key_end < t_length; t_key_end++)
				if (t_simple.is_at(t_key_end, t_length, t_key) || t_simple.is_at(t_key_end, t_length, t_needle))
					break;
			t_to = t_value = t_key_end;
			if (t_key_end < t_length && t_simple.is_at(t_key_end, t_length, t_key))
			{
				t_to = t_simple.first(t_needle, t_key_end, t_length);
				if (t_to == kNowhere)
					t_to = t_length;
				if (t_to - t_key_end >= t_key.size())
					t_value += uindex_t(t_key.size());
			}
			Told t_told_key, t_told_value;
			t_told_key.add(t_text.substr(t_from, t_key_end - t_from));
			t_told_value.add(t_text.substr(t_value, t_to - t_value));
			
			// (Keys that differ only in their case are two keys.)
			t_elements[t_told_key.text()] = t_told_value.text();
			t_from = t_to + uindex_t(t_needle.size());
		}
		
		MCAutoProperListRef t_list;
		ASSERT_TRUE(MCStringSplitByDelimiter(t_string, t_needle_string, t_options, &t_list));
		Told t_is;
		for (uindex_t i = 0; i < MCProperListGetLength(*t_list); i++)
			t_is.add(MCProperListFetchElementAtIndex(*t_list, i));
		EXPECT_EQ(t_expected.text(), t_is.text()) << "MCStringSplitByDelimiter";
		
		MCAutoArrayRef t_array;
		ASSERT_TRUE(MCStringSplit(t_string, t_needle_string, nil, t_options, &t_array));
		Told t_array_is;
		for (uindex_t i = 1; i <= MCArrayGetCount(*t_array); i++)
		{
			MCValueRef t_value;
			ASSERT_TRUE(MCArrayFetchValueAtIndex(*t_array, i, t_value));
			t_array_is.add(t_value);
		}
		EXPECT_EQ(t_expected.text(), t_array_is.text()) << "MCStringSplit";
		
		MCAutoArrayRef t_keyed;
		ASSERT_TRUE(MCStringSplit(t_string, t_needle_string, t_key_string, t_options, &t_keyed));
		std::map<std::string, std::string> t_keyed_is;
		MCNameRef t_name;
		MCValueRef t_value;
		uintptr_t t_iterator;
		t_iterator = 0;
		while (MCArrayIterate(*t_keyed, t_iterator, t_name, t_value))
		{
			Told t_told_key, t_told_value;
			t_told_key.add(MCNameGetString(t_name));
			t_told_value.add(t_value);
			t_keyed_is[t_told_key.text()] = t_told_value.text();
		}
		EXPECT_EQ(t_elements, t_keyed_is) << "MCStringSplit, with keys";
	}
	{
		// The place of the other delimiter's text behind some of the needles
		std::vector<uindex_t> t_delimiters;
		t_delimiters = t_all_in_range;
		uindex_t t_from, t_place;
		t_from = t_start;
		t_place = kNowhere;
		if (t_skip <= t_delimiters.size())
		{
			if (t_skip > 0)
				t_from = t_delimiters[t_skip - 1] + uindex_t(t_needle.size());
			t_place = t_simple.first(t_key, t_from, t_end);
		}
		
		uindex_t t_index;
		MCRange t_at, t_before, t_after;
		bool t_is_there;
		t_is_there = MCStringDelimitedOffset(t_string, t_range, t_key_string, t_needle_string, t_skip, t_options, t_index, &t_at, &t_before, &t_after);
		ASSERT_EQ(t_place != kNowhere, t_is_there) << "MCStringDelimitedOffset";
		if (t_is_there)
		{
			std::vector<uindex_t> t_between;
			t_between = t_simple.all(t_needle, t_from, t_place);
			EXPECT_EQ(t_place, t_at.offset);
			EXPECT_EQ(t_key.size(), t_at.length);
			EXPECT_EQ(t_skip + t_between.size(), t_index);
			
			MCRange t_expected;
			if (!t_between.empty())
				t_expected = MCRangeMake(t_between.back(), uindex_t(t_needle.size()));
			else if (t_skip > 0)
				t_expected = MCRangeMake(t_delimiters[t_skip - 1], uindex_t(t_needle.size()));
			else
				t_expected = MCRangeMake(t_start, 0);
			EXPECT_EQ(t_expected.offset, t_before.offset) << "the delimiter before";
			EXPECT_EQ(t_expected.length, t_before.length) << "the delimiter before";
			
			uindex_t t_next;
			t_next = t_simple.first(t_needle, t_place + uindex_t(t_key.size()), t_end);
			t_expected = t_next == kNowhere ? MCRangeMake(t_end, 0) : MCRangeMake(t_next, uindex_t(t_needle.size()));
			EXPECT_EQ(t_expected.offset, t_after.offset) << "the delimiter after";
			EXPECT_EQ(t_expected.length, t_after.length) << "the delimiter after";
		}
	}
}

TEST(string_forms, searches_find_what_a_simple_one_finds)
{
	uint64_t t_first, t_end;
	WhichCases(5000, t_first, t_end);
	for (uint64_t i = t_first; i < t_end; i++)
	{
		ASSERT_NO_FATAL_FAILURE(SearchCase(i));
		// One of them is enough to read
		if (HasFailure())
			break;
	}
}

////////////////////////////////////////////////////////////////////////////////
// What these two have found

Text FromCodepoints(std::initializer_list<codepoint_t> p_codepoints)
{
	Text t_text;
	for (codepoint_t t_codepoint : p_codepoints)
	{
		unichar_t t_units[2];
		t_text.append(t_units, MCStringCodepointToSurrogates(t_codepoint, t_units));
	}
	return t_text;
}

Text FromAscii(const char *p_ascii)
{
	Text t_text;
	for (; *p_ascii != '\0'; p_ascii++)
		t_text += unichar_t(*p_ascii);
	return t_text;
}

std::string Read(MCStringRef p_string)
{
	Told t_told;
	t_told.add(p_string);
	return t_told.text();
}

std::string Read(const Text& p_text)
{
	Told t_told;
	t_told.add(p_text);
	return t_told.text();
}

// A test for each of the ways to hold a text
class StringInEachForm : public ::testing::TestWithParam<int>
{
protected:
	// p_other: one that goes with it, held in the same way
	void Make(const Text& p_text)
	{
		m_held.push_back(std::unique_ptr<Held>(new Held));
		m_held.back()->make(p_text, Form(GetParam()), false);
	}
	void Make(const char *p_ascii) { Make(FromAscii(p_ascii)); }
	
	MCStringRef Get(uindex_t p_index = 0) const { return m_held[p_index]->string(); }
	
	// Another one of the same text that can change, whose characters the first
	// one shares
	void GetMutable(MCAutoStringRef& r_string, uindex_t p_index = 0) const
	{
		ASSERT_TRUE(MCStringMutableCopy(Get(p_index), &r_string));
	}
	
private:
	std::vector<std::unique_ptr<Held> > m_held;
};

std::string FormName(const ::testing::TestParamInfo<int>& p_info)
{
	std::string t_name;
	t_name = kFormNames[p_info.param];
	for (char& t_char : t_name)
		if (t_char == ' ')
			t_char = '_';
	return t_name;
}

INSTANTIATE_TEST_SUITE_P(string_forms, StringInEachForm, ::testing::Range(0, int(kFormCount)), FormName);

std::string ReadSplit(MCStringRef p_text, MCStringRef p_element, MCStringRef p_key)
{
	MCAutoArrayRef t_array;
	if (!MCStringSplit(p_text, p_element, p_key, kMCStringOptionCompareExact, &t_array))
		return "false";
	Told t_told;
	t_told.add(*t_array);
	return t_told.text();
}

// An empty element read what is before the text or behind it, until something
// there stopped it or the engine crashed.
TEST_P(StringInEachForm, split_with_an_empty_element)
{
	Make("\n");
	Make(": ");
	Make("a: 1\n\nb: 2");
	EXPECT_EQ("{[] = [] [a] = [1] [b] = [2] } ", ReadSplit(Get(2), Get(0), Get(1)));
	Make("\na: 1");
	EXPECT_EQ("{[] = [] [a] = [1] } ", ReadSplit(Get(3), Get(0), Get(1)));
	Make("\n\n");
	EXPECT_EQ("{[] = [] } ", ReadSplit(Get(4), Get(0), Get(1)));
}

// An element whose end has only a part of the key's delimiter, or nothing behind it
TEST_P(StringInEachForm, split_with_a_key_and_no_value)
{
	Make("\n");
	Make(": ");
	Make("a:\nb: \nc:");
	EXPECT_EQ("{[a:] = [] [b] = [] [c:] = [] } ", ReadSplit(Get(2), Get(0), Get(1)));
	Make("a: ");
	EXPECT_EQ("{[a] = [] } ", ReadSplit(Get(3), Get(0), Get(1)));
	Make("key");
	EXPECT_EQ("{[key] = [] } ", ReadSplit(Get(4), Get(0), Get(1)));
}

// The key's delimiter is looked for once, and again when an element has gone past it.
TEST_P(StringInEachForm, split_with_a_key_in_some_elements)
{
	Make("\n");
	Make("=");
	Make("a=1\nb\nc\nd=2=3\ne\n=4\nf=");
	EXPECT_EQ("{[] = [4] [a] = [1] [b] = [] [c] = [] [d] = [2=3] [e] = [] [f] = [] } ", ReadSplit(Get(2), Get(0), Get(1)));
	Make("a\nb\nc=1");
	EXPECT_EQ("{[a] = [] [b] = [] [c] = [1] } ", ReadSplit(Get(3), Get(0), Get(1)));
	// It begins with the first delimiter, or ends with it.
	Make("\n=");
	Make("a\n=1\nb\nc\n=2");
	EXPECT_EQ("{[=1] = [] [=2] = [] [a] = [] [b] = [] [c] = [] } ", ReadSplit(Get(5), Get(0), Get(4)));
	Make("=\n");
	Make("a=\nb\nc=\nd");
	EXPECT_EQ("{[a] = [=] [b] = [] [c] = [=] [d] = [] } ", ReadSplit(Get(7), Get(0), Get(6)));
}

TEST_P(StringInEachForm, last_index_at_the_very_end)
{
	Make("xxab");
	Make("ab");
	uindex_t t_place;
	t_place = 99;
	EXPECT_TRUE(MCStringLastIndexOf(Get(0), Get(1), 4, kMCStringOptionCompareExact, t_place));
	EXPECT_EQ(2u, t_place);
	EXPECT_TRUE(MCStringLastIndexOf(Get(1), Get(1), 2, kMCStringOptionCompareExact, t_place));
	EXPECT_EQ(0u, t_place);
	EXPECT_FALSE(MCStringLastIndexOf(Get(1), Get(0), 2, kMCStringOptionCompareExact, t_place));
}

// itemOffset("c", "a,b,c,d", 2) with the wholeMatches asks whether there is a
// delimiter on both sides. The one before the "c" is one that was skipped.
TEST_P(StringInEachForm, delimiter_before_that_was_skipped)
{
	Make("a,b,c,d");
	Make("c");
	Make(",");
	uindex_t t_index;
	MCRange t_found, t_before, t_after;
	ASSERT_TRUE(MCStringDelimitedOffset(Get(0), MCRangeMake(0, 7), Get(1), Get(2), 2, kMCStringOptionCompareExact, t_index, &t_found, &t_before, &t_after));
	EXPECT_EQ(2u, t_index);
	EXPECT_EQ(4u, t_found.offset);
	EXPECT_EQ(3u, t_before.offset);
	EXPECT_EQ(1u, t_before.length);
	EXPECT_EQ(5u, t_after.offset);
}

std::string ReadEncoded(MCStringRef p_string, MCStringEncoding p_encoding)
{
	MCAutoDataRef t_data;
	if (!MCStringEncode(p_string, p_encoding, false, &t_data))
		return "false";
	Told t_told;
	t_told.add_bytes(MCDataGetBytePtr(*t_data), MCDataGetLength(*t_data));
	return t_told.text();
}

// An empty text held with two bytes a character was read far behind its end, and
// a native character other than an ASCII one was the number of its byte (which
// on a Mac is that of another character).
TEST_P(StringInEachForm, to_utf32)
{
	Make(FromCodepoints({ 'a', 0xE9 }));
	EXPECT_EQ("<61000000e9000000> ", ReadEncoded(Get(0), kMCStringEncodingUTF32LE));
	EXPECT_EQ("<00000061000000e9> ", ReadEncoded(Get(0), kMCStringEncodingUTF32BE));
	Make("");
	EXPECT_EQ("<> ", ReadEncoded(Get(1), kMCStringEncodingUTF32LE));
	if ((GetParam() & 1) != 0)
	{
		Make(FromCodepoints({ 0x1F600, 0x5D0 }));
		EXPECT_EQ("<00f60100d0050000> ", ReadEncoded(Get(2), kMCStringEncodingUTF32LE));
	}
}

TEST(string_forms, from_utf32_with_bytes_missing)
{
	// (The block has just the size of what is in it: with more, a sanitizer
	// would not see that something behind it is read.)
	for (uindex_t t_count = 0; t_count <= 9; t_count++)
	{
		MCAutoArray<byte_t> t_bytes;
		ASSERT_TRUE(t_bytes.New(t_count));
		for (uindex_t i = 0; i < t_count; i++)
			t_bytes[i] = i % 4 == 0 ? byte_t('a' + i / 4) : 0;
		MCAutoStringRef t_string;
		ASSERT_TRUE(MCStringCreateWithBytes(t_bytes.Ptr(), t_count, kMCStringEncodingUTF32LE, false, &t_string));
		EXPECT_EQ(Read(FromAscii("abc").substr(0, (t_count + 3) / 4)), Read(*t_string)) << t_count << " bytes";
	}
}

// Changed with a copy of itself, whose characters it still has
TEST_P(StringInEachForm, changed_with_its_own_copy)
{
	Make("abc");
	
	typedef bool (*Change)(MCStringRef x_string, MCStringRef p_copy);
	struct { const char *expected; Change change; } t_changes[] =
	{
		{ "abcabc", [](MCStringRef x, MCStringRef c) { return MCStringAppend(x, c); } },
		{ "abcbc", [](MCStringRef x, MCStringRef c) { return MCStringAppendSubstring(x, c, MCRangeMake(1, 9)); } },
		{ "abcabc", [](MCStringRef x, MCStringRef c) { return MCStringPrepend(x, c); } },
		{ "bcabc", [](MCStringRef x, MCStringRef c) { return MCStringPrependSubstring(x, c, MCRangeMake(1, 9)); } },
		{ "aabcbc", [](MCStringRef x, MCStringRef c) { return MCStringInsert(x, 1, c); } },
		{ "abcbc", [](MCStringRef x, MCStringRef c) { return MCStringInsertSubstring(x, 1, c, MCRangeMake(1, 9)); } },
		{ "aabcc", [](MCStringRef x, MCStringRef c) { return MCStringReplace(x, MCRangeMake(1, 1), c); } },
		{ "aabcabcbc", [](MCStringRef x, MCStringRef c) { return MCStringPad(x, 1, 2, c); } },
		{ "abc", [](MCStringRef x, MCStringRef c) { return MCStringFindAndReplace(x, c, c, kMCStringOptionCompareExact); } },
	};
	for (const auto& t_one : t_changes)
	{
		// With a copy that something else has too, and with one that only this
		// change has
		MCAutoStringRef t_string, t_copy;
		GetMutable(t_string);
		ASSERT_TRUE(MCStringCopy(*t_string, &t_copy));
		EXPECT_TRUE(t_one.change(*t_string, *t_copy));
		EXPECT_EQ(Read(FromAscii(t_one.expected)), Read(*t_string));
		EXPECT_EQ(Read(FromAscii("abc")), Read(*t_copy));
		
		MCAutoStringRef t_itself;
		GetMutable(t_itself);
		EXPECT_TRUE(t_one.change(*t_itself, *t_itself));
		EXPECT_EQ(Read(FromAscii(t_one.expected)), Read(*t_itself));
	}
	EXPECT_EQ(Read(FromAscii("abc")), Read(Get()));
}

// In a text with one byte for a character, there is none that needs two
TEST_P(StringInEachForm, replace_one_char_by_one_that_needs_two_bytes)
{
	Make("a-b");
	MCAutoStringRef t_string;
	GetMutable(t_string);
	EXPECT_TRUE(MCStringFindAndReplaceChar(*t_string, 0x5D0, '+', kMCStringOptionCompareExact));
	EXPECT_EQ(Read(FromAscii("a-b")), Read(*t_string));
	EXPECT_TRUE(MCStringFindAndReplaceChar(*t_string, '-', 0x5D0, kMCStringOptionCompareExact));
	EXPECT_EQ(Read(FromCodepoints({ 'a', 0x5D0, 'b' })), Read(*t_string));
	EXPECT_TRUE(MCStringFindAndReplaceChar(*t_string, 0x5D0, 0xE9, kMCStringOptionCompareExact));
	EXPECT_EQ(Read(FromCodepoints({ 'a', 0xE9, 'b' })), Read(*t_string));
}

TEST_P(StringInEachForm, pad)
{
	Make("ab");
	Make("-");
	MCAutoStringRef t_string;
	GetMutable(t_string);
	EXPECT_TRUE(MCStringPad(*t_string, 1, 3, Get(1)));
	EXPECT_TRUE(MCStringPad(*t_string, 0, 0, Get(1)));
	EXPECT_EQ(Read(FromAscii("a---b")), Read(*t_string));
	
	// (Behind the end is at the end.)
	Held t_wide;
	ASSERT_NO_FATAL_FAILURE(t_wide.make(FromCodepoints({ 0x5D0 }), kFormWide, false));
	EXPECT_TRUE(MCStringPad(*t_string, 99, 2, t_wide.string()));
	EXPECT_EQ(Read(FromCodepoints({ 'a', '-', '-', '-', 'b', 0x5D0, 0x5D0 })), Read(*t_string));
	
	// More than a text can have
	EXPECT_FALSE(MCStringPad(*t_string, 0, INDEX_MAX, *t_string));
	MCErrorReset();
}

// A native text that is padded with native characters stays one, however these
// are held.
TEST(string_forms, pad_a_native_text)
{
	Held t_wide;
	ASSERT_NO_FATAL_FAILURE(t_wide.make(FromAscii("-"), kFormWide, false));
	ASSERT_FALSE(MCStringIsNative(t_wide.string()));
	MCAutoStringRef t_string;
	ASSERT_TRUE(MCStringCreateMutable(0, &t_string));
	ASSERT_TRUE(MCStringAppendNativeChars(*t_string, (const char_t *)"ab", 2));
	EXPECT_TRUE(MCStringPad(*t_string, 1, 3, t_wide.string()));
	EXPECT_EQ(Read(FromAscii("a---b")), Read(*t_string));
	EXPECT_TRUE(MCStringIsNative(*t_string));
}

// NFKC changes some native characters, but not in a string that is held as
// native ones. NFKD has always given what NFC gives. Scripts may count on both.
TEST_P(StringInEachForm, compatibility_forms)
{
	const Text t_native = FromCodepoints({ 'x', 0xAA, 0xE9 });
	const Text t_other = FromCodepoints({ 0xFB01, 'e', 0x301 });
	Make(t_native);
	Make(t_other);
	
	MCAutoStringRef t_nfkc, t_nfkd, t_nfd;
	EXPECT_TRUE(MCStringNormalizedCopyNFKC(Get(0), &t_nfkc));
	EXPECT_EQ(Read((GetParam() & 1) == 0 ? t_native : FromCodepoints({ 'x', 'a', 0xE9 })), Read(*t_nfkc));
	EXPECT_TRUE(MCStringNormalizedCopyNFKD(Get(0), &t_nfkd));
	EXPECT_EQ(Read(t_native), Read(*t_nfkd));
	EXPECT_TRUE(MCStringNormalizedCopyNFD(Get(0), &t_nfd));
	EXPECT_EQ(Read(FromCodepoints({ 'x', 0xAA, 'e', 0x301 })), Read(*t_nfd));
	
	MCAutoStringRef t_other_nfkc, t_other_nfkd;
	EXPECT_TRUE(MCStringNormalizedCopyNFKC(Get(1), &t_other_nfkc));
	EXPECT_EQ(Read(FromCodepoints({ 'f', 'i', 0xE9 })), Read(*t_other_nfkc));
	EXPECT_TRUE(MCStringNormalizedCopyNFKD(Get(1), &t_other_nfkd));
	EXPECT_EQ(Read(FromCodepoints({ 0xFB01, 0xE9 })), Read(*t_other_nfkd));
	
	// The texts themselves stay as they were.
	EXPECT_EQ(Read(t_native), Read(Get(0)));
	EXPECT_EQ(Read(t_other), Read(Get(1)));
}

// ICU is given the characters of a text, which is held as Unicode from then on.
// The empty string stays as it is. It is one that everybody has: when its characters
// were changed to two bytes each, a text that was made empty later was read as if it
// had some.
TEST(string_forms, looking_for_words)
{
	MCRange t_range;
	EXPECT_TRUE(MCStringUnmapTrueWordIndices(kMCEmptyString, kMCLocaleBasic, MCRangeMake(0, 0), t_range));
	EXPECT_TRUE(MCStringIsNative(kMCEmptyString));
	
	MCAutoStringRef t_native;
	ASSERT_TRUE(MCStringCreateWithNativeChars((const char_t *)"two words", 9, &t_native));
	EXPECT_TRUE(MCStringMapTrueWordIndices(*t_native, kMCLocaleBasic, MCRangeMake(1, 1), t_range));
	EXPECT_EQ(4u, t_range.offset);
	EXPECT_EQ(5u, t_range.length);
	// (A few functions give another answer from here on, and scripts may count on it:
	// see TestTwoAnswersAfterALook in held-in-different-ways.livecodescript.)
	EXPECT_FALSE(MCStringIsNative(*t_native));
}

// A string is held as Unicode once somebody has asked for its characters like that.
// The empty string is not: bytes that a script puts behind a variable stay bytes only
// when what it holds is native.
TEST(string_forms, the_empty_string_stays_native)
{
	const unichar_t *t_chars;
	t_chars = MCStringGetCharPtr(kMCEmptyString);
	ASSERT_NE(nullptr, t_chars);
	EXPECT_EQ(0, t_chars[0]);
	EXPECT_TRUE(MCStringIsNative(kMCEmptyString));
	
	// Any other one is, also when it is empty: a script can ask for the encoding
	// of a field without text, and that is "unicode".
	MCAutoStringRef t_own;
	ASSERT_TRUE(MCStringCreateMutable(0, &t_own));
	EXPECT_TRUE(MCStringIsNative(*t_own));
	t_chars = MCStringGetCharPtr(*t_own);
	ASSERT_NE(nullptr, t_chars);
	EXPECT_EQ(0, t_chars[0]);
	EXPECT_FALSE(MCStringIsNative(*t_own));
}

////////////////////////////////////////////////////////////////////////////////
// Characters that join with those before them

// A match has to end where the characters do that belong together: replace left
// the second half of an emoji behind when a joiner was after it.
TEST(string_forms, emoji_before_a_joiner)
{
	const Text t_man = FromCodepoints({ 0x1F468 });
	const Text t_couple = FromCodepoints({ 0x1F468, 0x200D, 0x1F469 });
	Held t_needle, t_text;
	ASSERT_NO_FATAL_FAILURE(t_needle.make(t_man, kFormWide, false));
	ASSERT_NO_FATAL_FAILURE(t_text.make(Text(1, 'x') + t_couple, kFormWide, false));
	
	MCAutoStringRef t_string;
	ASSERT_TRUE(MCStringMutableCopy(t_text.string(), &t_string));
	EXPECT_TRUE(MCStringFindAndReplace(*t_string, t_needle.string(), kMCEmptyString, kMCStringOptionCompareCaseless));
	EXPECT_EQ(Read(Text(1, 'x') + FromCodepoints({ 0x200D, 0x1F469 })), Read(*t_string));
	
	uindex_t t_place;
	MCRange t_found;
	EXPECT_TRUE(MCStringFirstIndexOf(t_text.string(), t_needle.string(), 0, kMCStringOptionCompareCaseless, t_place));
	EXPECT_EQ(1u, t_place);
	EXPECT_TRUE(MCStringFind(t_text.string(), MCRangeMake(0, 6), t_needle.string(), kMCStringOptionCompareCaseless, &t_found));
	EXPECT_EQ(1u, t_found.offset);
	EXPECT_EQ(2u, t_found.length);
}

// A letter with any number of marks. More than 256 went behind the end of the
// array that they are put in order in.
TEST(string_forms, many_marks)
{
	const codepoint_t kMarks[] = { 0x301, 0x327, 0x1D165 };
	for (codepoint_t t_mark : kMarks)
	{
		for (uindex_t t_count : { 1, 2, 63, 127, 128, 129, 254, 255, 256, 257, 300, 1000 })
		{
			SCOPED_TRACE(std::to_string(t_count) + " of " + std::to_string(t_mark));
			Text t_marks, t_text;
			for (uindex_t i = 0; i < t_count; i++)
				t_marks += FromCodepoints({ t_mark });
			t_text = FromAscii("xe") + t_marks + FromAscii("z");
			
			Held t_held, t_same, t_end, t_other;
			ASSERT_NO_FATAL_FAILURE(t_held.make(t_text, kFormWide, false));
			ASSERT_NO_FATAL_FAILURE(t_same.make(t_text, kFormWideMutable, false));
			ASSERT_NO_FATAL_FAILURE(t_end.make(Text(1, 'E') + t_marks + FromAscii("Z"), kFormWide, false));
			ASSERT_NO_FATAL_FAILURE(t_other.make(t_text + FromAscii("z"), kFormWide, false));
			for (MCStringOptions t_options = 0; t_options < 4; t_options++)
			{
				bool t_folds;
				t_folds = (t_options & kMCStringOptionFoldBit) != 0;
				EXPECT_TRUE(MCStringIsEqualTo(t_held.string(), t_same.string(), t_options));
				EXPECT_FALSE(MCStringIsEqualTo(t_held.string(), t_other.string(), t_options));
				EXPECT_TRUE(MCStringBeginsWith(t_other.string(), t_held.string(), t_options));
				EXPECT_EQ(t_folds, MCStringEndsWith(t_held.string(), t_end.string(), t_options));
				EXPECT_EQ(t_folds, MCStringContains(t_held.string(), t_end.string(), t_options));
				EXPECT_EQ(MCStringHash(t_held.string(), t_options), MCStringHash(t_same.string(), t_options));
			}
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// Letters whose case Unicode changes in another way than the native characters

// How a string is held decides which capitals these letters get, and it has
// always been so. In ISO 8859-1 the capital of a y with a diaeresis is the byte
// that it has in Windows 1252.
TEST(string_forms, letters_with_no_native_capital)
{
	const Text t_small = FromCodepoints({ 'a', 0xDF, 0xB5, 0xFF, 0xE9 });
	const Text t_unicode_capitals = FromCodepoints({ 'A', 'S', 'S', 0x39C, 0x178, 0xC9 });
	const Text t_unicode_small = FromCodepoints({ 'a', 's', 's', 0x3BC, 0xFF, 0xE9 });
#if defined(__ISO_8859_1__)
	const Text t_native_capitals = FromCodepoints({ 'A', 0xDF, 0xB5, 0x9F, 0xC9 });
#else
	const Text t_native_capitals = FromCodepoints({ 'A', 0xDF, 0xB5, 0x178, 0xC9 });
#endif
	for (int t_form = 0; t_form < kFormCount; t_form++)
	{
		SCOPED_TRACE(kFormNames[t_form]);
		bool t_native;
		t_native = (t_form & 1) == 0;
		Held t_held;
		ASSERT_NO_FATAL_FAILURE(t_held.make(t_small, Form(t_form), false));
		
		MCAutoStringRef t_string;
		ASSERT_TRUE(MCStringMutableCopy(t_held.string(), &t_string));
		EXPECT_TRUE(MCStringUppercase(*t_string, kMCLocaleBasic));
		EXPECT_EQ(Read(t_native ? t_native_capitals : t_unicode_capitals), Read(*t_string));
		EXPECT_TRUE(MCStringAppendNativeChar(*t_string, '!'));
		EXPECT_EQ(Read((t_native ? t_native_capitals : t_unicode_capitals) + FromAscii("!")), Read(*t_string));
		EXPECT_TRUE(MCStringLowercase(*t_string, kMCLocaleBasic));
		EXPECT_EQ(Read((t_native ? t_small : t_unicode_small) + FromAscii("!")), Read(*t_string));
		EXPECT_EQ(Read(t_small), Read(t_held.string()));
	}
}

// But strings that are the same without their case have to fold to the same
// string. The micro sign became a Greek letter in some of them, and so one text
// had two places in a sorted list.
TEST(string_forms, micro_sign_folded)
{
	const Text t_text = FromCodepoints({ 'A', 0xDF, 0xB5, 0xC9 });
	const Text t_folded = FromCodepoints({ 'a', 0xDF, 0xB5, 0xE9 });
	for (int t_form = 0; t_form < kFormCount; t_form++)
	{
		SCOPED_TRACE(kFormNames[t_form]);
		Held t_held;
		ASSERT_NO_FATAL_FAILURE(t_held.make(t_text, Form(t_form), false));
		
		MCAutoStringRef t_string;
		ASSERT_TRUE(MCStringMutableCopy(t_held.string(), &t_string));
		EXPECT_TRUE(MCStringFold(*t_string, kMCStringOptionCompareCaseless));
		EXPECT_EQ(Read(t_folded), Read(*t_string));
		EXPECT_TRUE(MCStringAppendNativeChar(*t_string, '!'));
		EXPECT_EQ(Read(t_folded + FromAscii("!")), Read(*t_string));
		EXPECT_EQ(Read(t_text), Read(t_held.string()));
	}
}

// An array didn't find its key "5 [micro sign]m" with such a text
TEST(string_forms, micro_sign_in_a_key)
{
	const Text t_key = FromCodepoints({ '5', ' ', 0xB5, 'm' });
	for (int t_form = 0; t_form < kFormCount * kFormCount; t_form++)
	{
		SCOPED_TRACE(std::string(kFormNames[t_form / kFormCount]) + ", found with " + kFormNames[t_form % kFormCount]);
		Held t_stored, t_asked;
		ASSERT_NO_FATAL_FAILURE(t_stored.make(t_key, Form(t_form / kFormCount), false));
		ASSERT_NO_FATAL_FAILURE(t_asked.make(t_key, Form(t_form % kFormCount), false));
		
		MCAutoArrayRef t_array;
		MCNewAutoNameRef t_name;
		MCValueRef t_value;
		ASSERT_TRUE(MCArrayCreateMutable(&t_array));
		ASSERT_TRUE(MCNameCreate(t_stored.string(), &t_name));
		EXPECT_TRUE(MCArrayStoreValue(*t_array, false, *t_name, kMCTrue));
		
		t_name.Reset();
		ASSERT_TRUE(MCNameCreate(t_asked.string(), &t_name));
		EXPECT_TRUE(MCArrayFetchValue(*t_array, false, *t_name, t_value));
		EXPECT_TRUE(MCArrayStoreValue(*t_array, false, *t_name, kMCFalse));
		EXPECT_EQ(1u, MCArrayGetCount(*t_array));
	}
}

// The micro sign is before the sharp s in the order of the native characters,
// and the Greek letter is not
TEST(string_forms, order_of_the_micro_sign)
{
	for (int t_form = 0; t_form < kFormCount * kFormCount; t_form++)
	{
		SCOPED_TRACE(std::string(kFormNames[t_form / kFormCount]) + ", " + kFormNames[t_form % kFormCount]);
		Held t_micro, t_sharp, t_longer;
		ASSERT_NO_FATAL_FAILURE(t_micro.make(FromCodepoints({ 'a', 0xB5 }), Form(t_form / kFormCount), false));
		ASSERT_NO_FATAL_FAILURE(t_sharp.make(FromCodepoints({ 'A', 0xDF }), Form(t_form % kFormCount), false));
		ASSERT_NO_FATAL_FAILURE(t_longer.make(FromCodepoints({ 'A', 0xB5, 'x' }), Form(t_form % kFormCount), false));
		EXPECT_GT(0, MCStringCompareTo(t_micro.string(), t_sharp.string(), kMCStringOptionCompareCaseless));
		EXPECT_LT(0, MCStringCompareTo(t_sharp.string(), t_micro.string(), kMCStringOptionCompareCaseless));
		EXPECT_GT(0, MCStringCompareTo(t_micro.string(), t_longer.string(), kMCStringOptionCompareCaseless));
		EXPECT_LT(0, MCStringCompareTo(t_longer.string(), t_micro.string(), kMCStringOptionCompareCaseless));
		EXPECT_EQ(0, MCStringCompareTo(t_micro.string(), t_micro.string(), kMCStringOptionCompareCaseless));
	}
}

////////////////////////////////////////////////////////////////////////////////
// Values that are unique: everybody who asks for this text (or array, or data)
// gets the same one, so it has to stay what it is. The last one that had it could
// change it. When it was then for a moment what it had been before, who asked for
// it got this one, and saw all later changes: the name of a custom property was
// a different one after a variable had been changed.

// p_how: one of the two ways to get one that can change from the only holder
template <typename T>
T OneToChange(T p_unique, int p_how, bool (*p_copy)(T, T&), bool (*p_copy_and_release)(T, T&))
{
	T t_value;
	if (p_how == 0)
	{
		EXPECT_TRUE(p_copy_and_release(p_unique, t_value));
	}
	else
	{
		EXPECT_TRUE(p_copy(p_unique, t_value));
		MCValueRelease(p_unique);
	}
	return t_value;
}

TEST(string_forms, unique_string_is_not_changed)
{
	const Text t_text = FromAscii("one that is only here");
	for (int i = 0; i < 2; i++)
	{
		// (not MCSTR, whose texts are kept for ever)
		MCStringRef t_plain, t_unique, t_string, t_again;
		ASSERT_TRUE(MCStringCreateWithNativeChars((const char_t *)"one that is only here", 21, t_plain));
		ASSERT_TRUE(MCValueInterAndRelease(t_plain, t_unique));
		
		t_string = OneToChange(t_unique, i, MCStringMutableCopy, MCStringMutableCopyAndRelease);
		EXPECT_TRUE(MCStringAppendNativeChar(t_string, '!'));
		EXPECT_TRUE(MCStringRemove(t_string, MCRangeMake(21, 1)));
		
		ASSERT_TRUE(MCStringCreateWithNativeChars((const char_t *)"one that is only here", 21, t_plain));
		ASSERT_TRUE(MCValueInterAndRelease(t_plain, t_again));
		EXPECT_TRUE(MCStringAppendNativeChar(t_string, '!'));
		EXPECT_EQ(Read(t_text), Read(t_again));
		EXPECT_EQ(Read(t_text + FromAscii("!")), Read(t_string));
		MCValueRelease(t_again);
		MCValueRelease(t_string);
	}
}

TEST(string_forms, unique_data_is_not_changed)
{
	const byte_t kBytes[] = { 1, 2, 3, 250 };
	for (int i = 0; i < 2; i++)
	{
		MCDataRef t_plain, t_unique, t_data, t_again;
		ASSERT_TRUE(MCDataCreateWithBytes(kBytes, 4, t_plain));
		ASSERT_TRUE(MCValueInterAndRelease(t_plain, t_unique));
		
		t_data = OneToChange(t_unique, i, MCDataMutableCopy, MCDataMutableCopyAndRelease);
		EXPECT_TRUE(MCDataAppendByte(t_data, 4));
		EXPECT_TRUE(MCDataRemove(t_data, MCRangeMake(4, 1)));
		
		ASSERT_TRUE(MCDataCreateWithBytes(kBytes, 4, t_plain));
		ASSERT_TRUE(MCValueInterAndRelease(t_plain, t_again));
		EXPECT_TRUE(MCDataAppendByte(t_data, 4));
		EXPECT_EQ(4u, MCDataGetLength(t_again));
		EXPECT_EQ(5u, MCDataGetLength(t_data));
		MCValueRelease(t_again);
		MCValueRelease(t_data);
	}
}

TEST(string_forms, unique_array_is_not_changed)
{
	auto t_get_unique = [](MCArrayRef& r_array)
	{
		MCArrayRef t_array;
		ASSERT_TRUE(MCArrayCreateMutable(t_array));
		ASSERT_TRUE(MCArrayStoreValueAtIndex(t_array, 1, MCSTR("one that is only here")));
		ASSERT_TRUE(MCArrayCopyAndRelease(t_array, t_array));
		ASSERT_TRUE(MCValueInterAndRelease(t_array, r_array));
	};
	for (int i = 0; i < 2; i++)
	{
		MCArrayRef t_unique, t_array, t_again;
		ASSERT_NO_FATAL_FAILURE(t_get_unique(t_unique));
		
		t_array = OneToChange(t_unique, i, MCArrayMutableCopy, MCArrayMutableCopyAndRelease);
		EXPECT_TRUE(MCArrayStoreValueAtIndex(t_array, 2, kMCEmptyString));
		EXPECT_TRUE(MCArrayRemoveValueAtIndex(t_array, 2));
		
		ASSERT_NO_FATAL_FAILURE(t_get_unique(t_again));
		EXPECT_TRUE(MCArrayStoreValueAtIndex(t_array, 2, kMCEmptyString));
		EXPECT_EQ(1u, MCArrayGetCount(t_again));
		EXPECT_EQ(2u, MCArrayGetCount(t_array));
		MCValueRelease(t_again);
		MCValueRelease(t_array);
	}
}

TEST(string_forms, unique_list_is_not_changed)
{
	auto t_get_unique = [](MCProperListRef& r_list)
	{
		MCProperListRef t_list;
		ASSERT_TRUE(MCProperListCreateMutable(t_list));
		ASSERT_TRUE(MCProperListPushElementOntoBack(t_list, MCSTR("one that is only here")));
		ASSERT_TRUE(MCProperListCopyAndRelease(t_list, t_list));
		ASSERT_TRUE(MCValueInterAndRelease(t_list, r_list));
	};
	for (int i = 0; i < 2; i++)
	{
		MCProperListRef t_unique, t_list, t_again;
		ASSERT_NO_FATAL_FAILURE(t_get_unique(t_unique));
		
		t_list = OneToChange(t_unique, i, MCProperListMutableCopy, MCProperListMutableCopyAndRelease);
		EXPECT_TRUE(MCProperListPushElementOntoBack(t_list, kMCEmptyString));
		EXPECT_TRUE(MCProperListRemoveElement(t_list, 1));
		
		ASSERT_NO_FATAL_FAILURE(t_get_unique(t_again));
		EXPECT_TRUE(MCProperListPushElementOntoBack(t_list, kMCEmptyString));
		EXPECT_EQ(1u, MCProperListGetLength(t_again));
		EXPECT_EQ(2u, MCProperListGetLength(t_list));
		MCValueRelease(t_again);
		MCValueRelease(t_list);
	}
}

TEST(string_forms, unique_set_is_not_changed)
{
	auto t_get_unique = [](MCSetRef& r_set)
	{
		MCSetRef t_set;
		ASSERT_TRUE(MCSetCreateMutable(t_set));
		ASSERT_TRUE(MCSetIncludeIndex(t_set, 77));
		ASSERT_TRUE(MCSetCopyAndRelease(t_set, t_set));
		ASSERT_TRUE(MCValueInterAndRelease(t_set, r_set));
	};
	for (int i = 0; i < 2; i++)
	{
		MCSetRef t_unique, t_set, t_again;
		ASSERT_NO_FATAL_FAILURE(t_get_unique(t_unique));
		
		t_set = OneToChange(t_unique, i, MCSetMutableCopy, MCSetMutableCopyAndRelease);
		EXPECT_TRUE(MCSetIncludeIndex(t_set, 5));
		EXPECT_TRUE(MCSetExcludeIndex(t_set, 5));
		
		ASSERT_NO_FATAL_FAILURE(t_get_unique(t_again));
		EXPECT_TRUE(MCSetIncludeIndex(t_set, 5));
		EXPECT_FALSE(MCSetContainsIndex(t_again, 5));
		EXPECT_TRUE(MCSetContainsIndex(t_again, 77));
		EXPECT_TRUE(MCSetContainsIndex(t_set, 5));
		MCValueRelease(t_again);
		MCValueRelease(t_set);
	}
}

} // namespace
