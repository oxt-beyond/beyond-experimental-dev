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

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-unicode.h"
#include "foundation-locale.h"
#include "foundation-auto.h"

#include "foundation-private.h"

#include <unicode/uchar.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#if defined(__linux__)
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>
#endif


TEST(string, creation)
//
// Checks string creation.
//
{
	OXTAutoStringRef t_string;

	const char* t_c_string = "Hello";
	ASSERT_TRUE(
		OXTStringCreateWithBytes(
			reinterpret_cast<const byte_t*>(t_c_string),
			5,
			kOXTStringEncodingASCII,
			false,
			&t_string
		)
	);

	ASSERT_STREQ(t_c_string, OXTStringGetCString(*t_string));
}

TEST(string, format_int)
//
// Checks that basic integer formatting using OXTStringFormat works
//
{
	OXTAutoStringRef t_string;

	ASSERT_TRUE(OXTStringFormat(&t_string, "%i %i", 1, 2));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "1 2");
}

TEST(string, format_double_f)
//
// Checks that floating-point formatting using %f works
//
{
	OXTAutoStringRef t_string;

	ASSERT_TRUE(OXTStringFormat(&t_string, "%.2f %.2f", 1.0, 2.0));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "1.00 2.00");
}

TEST(string, format_double_g)
//
// Checks that floating-point formatting using %g works
//
{
	OXTAutoStringRef t_string;

	ASSERT_TRUE(OXTStringFormat(&t_string, "%g %g", 1.0, 2.0));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "1 2");
}

TEST(string, format_int_and_float)
//
// Checks that combinations of integer and floating-point parameters to OXTStringFormat work
//
{
	OXTAutoStringRef t_string;

	ASSERT_TRUE(OXTStringFormat(&t_string, "%i %.2f %u %g", 1, 2.0, 3, 4.0));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "1 2.00 3 4");
}

TEST(string, format_string)
//
// Checks that C-string formats work
//
{
	OXTAutoStringRef t_string;

	const char* t_cstring = "abcdef";
	ASSERT_TRUE(OXTStringFormat(&t_string, "%.3s %s", t_cstring, t_cstring));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "abc abcdef");
}

TEST(string, format_stringref)
//
// Checks that stringref arguments to OXTStringFormat work
//
{
	OXTAutoStringRef t_string;
	OXTStringRef kTestString = OXTSTR("hello, world");

	ASSERT_TRUE(OXTStringFormat(&t_string, "%@", kTestString));
	ASSERT_STREQ(OXTStringGetCString(*t_string), OXTStringGetCString(kTestString));
}

TEST(string, format_stringref_with_range)
//
// Checks that stringref subrange arguments to OXTStringFormat work
//
{
	OXTAutoStringRef t_string;
	OXTStringRef kTestString = OXTSTR("hello, world");

	OXTRange t_range = OXTRangeMake(0, 5);
	ASSERT_TRUE(OXTStringFormat(&t_string, "%*@", &t_range, kTestString));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "hello");
}

TEST(string, format_null_valueref)
//
// Checks that a nullptr valueref maps to (null) [ Bug 19866 ]
//
{	OXTAutoStringRef t_string;

	ASSERT_TRUE(OXTStringFormat(&t_string, "%@", nullptr));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "(null)");
}

TEST(string, format_everything)
//
// Checks formatting with lots of different options
//
{
	OXTAutoStringRef t_string;
	OXTStringRef kTestString = OXTSTR("hello, world!");

	OXTRange t_range1 = OXTRangeMake(0, 5);
	OXTRange t_range2 = OXTRangeMake(12, 1);

	ASSERT_TRUE(OXTStringFormat(&t_string, "Test: %*@%s%*@ %u%g %i%i%i %.3f", &t_range1, kTestString,
		"?", &t_range2, kTestString, 4, 2.0, 0, 1, 2, 0.007));
	ASSERT_STREQ(OXTStringGetCString(*t_string), "Test: hello?! 42 012 0.007");
}

static void check_bidi_of_surrogate_range(int p_lower, int p_upper)
{
    int t_size = p_upper - p_lower;

		OXTAutoArray<unichar_t> t_pua_chars;
		ASSERT_TRUE(t_pua_chars.Resize(t_size * 2));
    for(int i = 0; i < t_size; i++)
    {
        OXTUnicodeCodepointToSurrogates(i + p_lower,
                                       t_pua_chars[i*2], t_pua_chars[i*2 + 1]);
    }

		OXTAutoArray<uint8_t> t_props;
		ASSERT_TRUE(t_props.Resize(t_size));
    OXTUnicodeGetProperty(t_pua_chars.Ptr(), t_size, kOXTUnicodePropertyBidiClass, kOXTUnicodePropertyTypeUint8, t_props.Ptr());

    for(int i = 0; i < t_size; i++)
    {
            ASSERT_TRUE(t_props[i] == kOXTUnicodeDirectionLeftToRight);
    }
}

TEST(string, surrogate_unicode_props)
//
// Checks that OXTUnicodeGetProperty correctly deals with surrogates
// (Regression test for Bug 19045)
//
{
    const int kSPUA_A_Lower = 0xF0000;
    const int kSPUA_A_Upper = 0xFFFFD + 1; // non-inclusive
    check_bidi_of_surrogate_range(kSPUA_A_Lower, kSPUA_A_Upper);

    const int kSPUA_B_Lower = 0x100000;
    const int kSPUA_B_Upper = 0x10FFFD + 1; // non-inclusive
    check_bidi_of_surrogate_range(kSPUA_B_Lower, kSPUA_B_Upper);
}

TEST(string, not_numeric_mark)
//
// OXTStringSetIsNotNumeric marks only an immutable string, and the mark goes
// with any change to the string's contents (HyperXTalk pull request #628).
//
{
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithCString("apple", &t_string));
    ASSERT_FALSE(OXTStringIsNotNumeric(*t_string));
    ASSERT_TRUE(OXTStringSetIsNotNumeric(*t_string));
    ASSERT_TRUE(OXTStringIsNotNumeric(*t_string));

    // A mutable string cannot be marked.
    OXTAutoStringRef t_mutable;
    ASSERT_TRUE(OXTStringCreateMutable(0, &t_mutable));
    ASSERT_TRUE(OXTStringAppend(*t_mutable, *t_string));
    ASSERT_FALSE(OXTStringSetIsNotNumeric(*t_mutable));
    ASSERT_FALSE(OXTStringIsNotNumeric(*t_mutable));
}

TEST(string, rounded_mark)
//
// OXTStringSetIsRounded marks only an immutable string. The mark stays with the
// string's characters, goes with any change to them, and goes when the string is
// given a number.
//
{
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithCString("2.7", &t_string));
    EXPECT_FALSE(OXTStringIsRounded(*t_string));
    ASSERT_TRUE(OXTStringSetNumericValue(*t_string, 2.7));
    ASSERT_TRUE(OXTStringSetIsRounded(*t_string));
    EXPECT_TRUE(OXTStringIsRounded(*t_string));

    // Its number is still there, and it is still marked when it has been asked for
    double t_number;
    ASSERT_TRUE(OXTStringGetNumericValue(*t_string, t_number));
    EXPECT_EQ(2.7, t_number);
    EXPECT_TRUE(OXTStringIsRounded(*t_string));

    // A mutable string made of it, which shares its characters, and can't be marked itself
    OXTAutoStringRef t_mutable;
    ASSERT_TRUE(OXTStringMutableCopy(*t_string, &t_mutable));
    EXPECT_TRUE(OXTStringIsRounded(*t_mutable));
    ASSERT_TRUE(OXTStringAppendNativeChars(*t_mutable, (const char_t *)"5", 1));
    EXPECT_FALSE(OXTStringIsRounded(*t_mutable));
    EXPECT_FALSE(OXTStringSetIsRounded(*t_mutable));
    EXPECT_FALSE(OXTStringIsRounded(*t_mutable));
    EXPECT_TRUE(OXTStringIsRounded(*t_string));

    ASSERT_TRUE(OXTStringSetNumericValue(*t_string, 2.7));
    EXPECT_FALSE(OXTStringIsRounded(*t_string));
}

// Make an immutable string with one reference, give it a number or the
// not-numeric mark, turn it mutable in place (as OXTStringMutableCopyAndRelease
// does when it holds the only reference), change it with p_change and make it
// immutable again.
template<typename Change>
static OXTStringRef change_in_place(const char *p_text, bool p_numeric, double p_number, Change p_change)
{
    OXTStringRef t_string = nullptr;
    EXPECT_TRUE(OXTStringCreateWithCString(p_text, t_string));
    if (p_numeric)
        EXPECT_TRUE(OXTStringSetNumericValue(t_string, p_number));
    else
        EXPECT_TRUE(OXTStringSetIsNotNumeric(t_string));

    OXTStringRef t_mutable = nullptr;
    EXPECT_TRUE(OXTStringMutableCopyAndRelease(t_string, t_mutable));
    // The same string, now mutable: this is the case the flags survive.
    EXPECT_EQ(t_mutable, t_string);
    p_change(t_mutable);

    OXTStringRef t_immutable = nullptr;
    EXPECT_TRUE(OXTStringCopyAndRelease(t_mutable, t_immutable));
    return t_immutable;
}

TEST(string, number_forgotten_after_substring)
//
// A string whose number was known, then cut down in place by
// OXTStringSubstring, must not give the old number back.
//
{
    OXTStringRef t_string = change_in_place("123x", true, 123, [](OXTStringRef s) {
        ASSERT_TRUE(OXTStringSubstring(s, OXTRangeMake(3, 1)));
    });
    double t_number;
    EXPECT_FALSE(OXTStringGetNumericValue(t_string, t_number));
    EXPECT_FALSE(OXTStringIsNotNumeric(t_string));
    EXPECT_TRUE(OXTStringIsEqualToCString(t_string, "x", kOXTStringOptionCompareExact));
    OXTValueRelease(t_string);

    t_string = change_in_place("12abc", false, 0, [](OXTStringRef s) {
        ASSERT_TRUE(OXTStringSubstring(s, OXTRangeMake(0, 2)));
    });
    EXPECT_FALSE(OXTStringIsNotNumeric(t_string));
    EXPECT_TRUE(OXTStringIsEqualToCString(t_string, "12", kOXTStringOptionCompareExact));
    OXTValueRelease(t_string);
}

TEST(string, number_forgotten_after_find_and_replace_char)
//
// The same for OXTStringFindAndReplaceChar (which hands a native string to
// its native form).
//
{
    OXTStringRef t_string = change_in_place("1x", false, 0, [](OXTStringRef s) {
        ASSERT_TRUE(OXTStringFindAndReplaceChar(s, (codepoint_t)'x', (codepoint_t)'2', kOXTStringOptionCompareExact));
    });
    EXPECT_FALSE(OXTStringIsNotNumeric(t_string));
    EXPECT_TRUE(OXTStringIsEqualToCString(t_string, "12", kOXTStringOptionCompareExact));
    OXTValueRelease(t_string);

    t_string = change_in_place("15", true, 15, [](OXTStringRef s) {
        ASSERT_TRUE(OXTStringFindAndReplaceChar(s, (codepoint_t)'5', (codepoint_t)'6', kOXTStringOptionCompareExact));
    });
    double t_number;
    EXPECT_FALSE(OXTStringGetNumericValue(t_string, t_number));
    EXPECT_TRUE(OXTStringIsEqualToCString(t_string, "16", kOXTStringOptionCompareExact));
    OXTValueRelease(t_string);
}

TEST(string, rounding_forgotten_after_a_change)
//
// And for the mark that it is rounded, with each of the ways of changing it.
//
{
    auto change_rounded = [](void (*p_change)(OXTStringRef)) {
        OXTStringRef t_string = change_in_place("2.7", true, 2.7, [&](OXTStringRef s) {
            p_change(s);
        });
        EXPECT_FALSE(OXTStringIsRounded(t_string));
        OXTValueRelease(t_string);

        EXPECT_TRUE(OXTStringCreateWithCString("2.7", t_string));
        EXPECT_TRUE(OXTStringSetIsRounded(t_string));
        OXTStringRef t_mutable = nullptr;
        EXPECT_TRUE(OXTStringMutableCopyAndRelease(t_string, t_mutable));
        EXPECT_TRUE(OXTStringIsRounded(t_mutable));
        p_change(t_mutable);
        EXPECT_FALSE(OXTStringIsRounded(t_mutable));
        OXTValueRelease(t_mutable);
    };
    change_rounded([](OXTStringRef s) { ASSERT_TRUE(OXTStringSubstring(s, OXTRangeMake(1, 2))); });
    change_rounded([](OXTStringRef s) { ASSERT_TRUE(OXTStringAppendNativeChars(s, (const char_t *)"1", 1)); });
    change_rounded([](OXTStringRef s) { ASSERT_TRUE(OXTStringRemove(s, OXTRangeMake(0, 1))); });
    change_rounded([](OXTStringRef s) {
        ASSERT_TRUE(OXTStringFindAndReplaceChar(s, (codepoint_t)'7', (codepoint_t)'2', kOXTStringOptionCompareExact));
    });
}

TEST(string, number_forgotten_after_append)
//
// And for a change that goes through __OXTStringChanged.
//
{
    OXTStringRef t_string = change_in_place("abc", false, 0, [](OXTStringRef s) {
        ASSERT_TRUE(OXTStringAppendNativeChars(s, (const char_t *)"1", 1));
    });
    EXPECT_FALSE(OXTStringIsNotNumeric(t_string));
    OXTValueRelease(t_string);
}

TEST(string, whitespace_below_0x100_matches_icu)
//
// OXTUnicodeIsWhitespace answers for the code points below U+0100 itself
// (HyperXTalk pull request #628); it must agree with ICU's White_Space
// property, which it asks for every other code point.
//
{
    for (codepoint_t i = 0; i < 0x100; i++)
        EXPECT_EQ(OXTUnicodeIsWhitespace(i), !!u_hasBinaryProperty(i, UCHAR_WHITE_SPACE)) << "U+" << std::hex << i;
}

// The native character set's "e acute" (U+00E9), whichever set it is.
static char_t native_e_acute()
{
    const unichar_t t_char = 0x00E9;
    OXTAutoStringRef t_string;
    if (!OXTStringCreateWithChars(&t_char, 1, &t_string) || !OXTStringIsNative(*t_string))
        return 0;
    return OXTStringGetNativeCharAtIndex(*t_string, 0);
}

TEST(string, nativize_after_composing)
//
// Text whose characters do not map to native ones, but compose to ones that
// do ("e" and a combining acute accent make a native "e acute"), is made
// native from its normalised copy, which is then native itself: its bytes
// were read as 16-bit characters, past its end.
//
{
    const unichar_t t_decomposed[] = {'C', 'a', 'f', 'e', 0x0301, ' ', 'a', 'u', ' ', 'l', 'a', 'i', 't'};
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithChars(t_decomposed, sizeof(t_decomposed) / sizeof(t_decomposed[0]), &t_string));

    uindex_t t_length = 0;
    const char_t *t_native = OXTStringGetNativeCharPtrAndLength(*t_string, t_length);
    ASSERT_NE(t_native, nullptr);
    ASSERT_EQ(t_length, 12u);
    char_t t_e_acute = native_e_acute();
    ASSERT_NE(t_e_acute, 0);
    const char_t t_expected[] = {'C', 'a', 'f', t_e_acute, ' ', 'a', 'u', ' ', 'l', 'a', 'i', 't'};
    EXPECT_EQ(0, memcmp(t_native, t_expected, sizeof(t_expected)));
    EXPECT_EQ(t_native[t_length], 0);
}

TEST(string, nativize_after_composing_with_unmappable)
//
// The same with a character that has no native form: that grapheme becomes
// "?", the composed one its native character.
//
{
    const unichar_t t_chars[] = {'e', 0x0301, 0xD83D, 0xDE00, 'x'};
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithChars(t_chars, 5, &t_string));

    uindex_t t_length = 0;
    const char_t *t_native = OXTStringGetNativeCharPtrAndLength(*t_string, t_length);
    ASSERT_NE(t_native, nullptr);
    ASSERT_EQ(t_length, 3u);
    char_t t_e_acute = native_e_acute();
    EXPECT_EQ(t_native[0], t_e_acute);
    EXPECT_EQ(t_native[1], '?');
    EXPECT_EQ(t_native[2], 'x');
}

TEST(string, codepoints_of_two_units_one_by_one)
//
// Goes from codepoint to codepoint as the server does with what a page
// writes. Whether two units are one codepoint was read off the second unit
// of the text, wherever they are.
//
{
	const unichar_t kText[] = {'a', 0xD83D, 0xDE00, 'b', 0xD83D, 0xDE00, 0xD83D, 'c', 0xDE00, 0xD83D};
	const uint32_t kCodepoints[] = {'a', 0x1F600, 'b', 0x1F600, 0xD83D, 'c', 0xDE00, 0xD83D};

	// (the second time with an emoji at the beginning, where it was right)
	for (uinteger_t t_from = 0; t_from < 2; t_from++)
	{
		uinteger_t t_index = 0;
		for (uinteger_t i = t_from; i < sizeof(kCodepoints) / sizeof(kCodepoints[0]); i++)
			EXPECT_EQ(kCodepoints[i], OXTUnicodeCodepointAdvance(kText + t_from, sizeof(kText) / sizeof(kText[0]) - t_from, t_index)) << t_from << ", " << i;
		EXPECT_EQ(sizeof(kText) / sizeof(kText[0]) - t_from, t_index);
	}
}

TEST(string, map_codepoint_indices_after_surrogate_pair)
//
// Codepoint ranges count codepoints all the way: the walk used to stop by
// code units, so a range after a surrogate pair came out short or empty.
//
{
    // "a", U+1F600, "b", U+1F601, "c"
    const unichar_t t_chars[] = {'a', 0xD83D, 0xDE00, 'b', 0xD83D, 0xDE01, 'c'};
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithChars(t_chars, 7, &t_string));

    const uindex_t t_expected[][2] = {{0, 1}, {1, 2}, {3, 1}, {4, 2}, {6, 1}, {7, 0}};
    for (uindex_t i = 0; i < 6; i++)
    {
        OXTRange t_units;
        ASSERT_TRUE(OXTStringMapCodepointIndices(*t_string, OXTRangeMake(i, 1), t_units));
        EXPECT_EQ(t_units.offset, t_expected[i][0]) << "codepoint " << i + 1;
        EXPECT_EQ(t_units.length, t_expected[i][1]) << "codepoint " << i + 1;
    }

    OXTRange t_units;
    ASSERT_TRUE(OXTStringMapCodepointIndices(*t_string, OXTRangeMake(1, 3), t_units));
    EXPECT_EQ(t_units.offset, 1u);
    EXPECT_EQ(t_units.length, 5u);
    ASSERT_TRUE(OXTStringMapCodepointIndices(*t_string, OXTRangeMake(0, UINDEX_MAX), t_units));
    EXPECT_EQ(t_units.offset, 0u);
    EXPECT_EQ(t_units.length, 7u);

    // and back
    OXTRange t_codepoints;
    ASSERT_TRUE(OXTStringUnmapCodepointIndices(*t_string, OXTRangeMake(3, 3), t_codepoints));
    EXPECT_EQ(t_codepoints.offset, 2u);
    EXPECT_EQ(t_codepoints.length, 2u);
}

TEST(string, find_one_ascii_char_in_unicode_text)
//
// The search for one character below 0x41 in a UTF-16 string (the line,
// item and column delimiters) scans its code units (from HyperXTalk pull
// request #645). It finds what OXTUnicodeFind, the search it replaces, finds:
// the same first match, one code unit long, or none, in the whole string
// and in a range of it, with surrogate pairs, combining marks and
// characters that fold or normalise to others all about.
//
{
    // Characters of every kind the fast path must step over or stop at:
    // delimiters, letters on both sides of 0x41 (A folds to a), a combining
    // acute accent after a comma, a precomposed e acute, both halves of a
    // surrogate pair, a fullwidth comma (which is not a comma) and the
    // native characters the string must not be made of on its own.
    const unichar_t t_alphabet[] = {
        '\n', '\r', '\t', ',', ' ', '0', '9', '@', 'A', 'a', 'z',
        0x0301, 0x00E9, 0x263A, 0xD83D, 0xDE00, 0xFF0C, 0x2028, 0x0000,
    };
    const uindex_t t_alphabet_size = sizeof(t_alphabet) / sizeof(t_alphabet[0]);
    const codepoint_t t_needles[] = {'\n', '\r', '\t', ',', ' ', '0', '@', 0x0000};

    uint32_t t_seed = 12345;
    for (int t_case = 0; t_case < 2000; t_case++)
    {
        unichar_t t_chars[64];
        // a smiley first keeps the string UTF-16
        t_chars[0] = 0x263A;
        t_seed = t_seed * 1103515245 + 12345;
        uindex_t t_length = 1 + (t_seed >> 16) % 63;
        for (uindex_t i = 1; i < t_length; i++)
        {
            t_seed = t_seed * 1103515245 + 12345;
            unichar_t t_char = t_alphabet[(t_seed >> 16) % t_alphabet_size];
            // a high surrogate is followed by its low one, and a low one
            // never stands alone, so the string holds whole pairs only
            if (t_char == 0xDE00)
                t_char = 'z';
            t_chars[i] = t_char;
            if (t_char == 0xD83D)
            {
                if (i + 1 < t_length)
                    t_chars[++i] = 0xDE00;
                else
                    t_chars[i] = 'z';
            }
        }

        OXTAutoStringRef t_string;
        ASSERT_TRUE(OXTStringCreateWithChars(t_chars, t_length, &t_string));
        ASSERT_FALSE(OXTStringIsNative(*t_string));

        t_seed = t_seed * 1103515245 + 12345;
        uindex_t t_start = (t_seed >> 16) % t_length;
        t_seed = t_seed * 1103515245 + 12345;
        uindex_t t_count = (t_seed >> 16) % (t_length - t_start + 1);
        OXTRange t_ranges[] = {OXTRangeMake(0, t_length), OXTRangeMake(t_start, t_count)};

        for (codepoint_t t_needle_char : t_needles)
        {
            unichar_t t_needle_unit = (unichar_t)t_needle_char;
            OXTAutoStringRef t_needle;
            ASSERT_TRUE(OXTStringCreateWithChars(&t_needle_unit, 1, &t_needle));

            for (const OXTRange &t_range : t_ranges)
            {
                for (OXTStringOptions t_options : {kOXTStringOptionCompareExact, kOXTStringOptionCompareCaseless})
                {
                    OXTRange t_expected = OXTRangeMake(0, 0);
                    bool t_expected_found = OXTUnicodeFind(t_chars + t_range.offset, t_range.length, false,
                                                          &t_needle_unit, 1, false,
                                                          kOXTUnicodeCompareOptionExact, t_expected);
                    if (t_expected_found)
                        t_expected.offset += t_range.offset;

                    OXTRange t_found = OXTRangeMake(0, 0);
                    bool t_did_find = OXTStringFind(*t_string, t_range, *t_needle, t_options, &t_found);
                    EXPECT_EQ(t_did_find, t_expected_found)
                        << "case " << t_case << " needle " << t_needle_char;
                    if (t_did_find && t_expected_found)
                    {
                        EXPECT_EQ(t_found.offset, t_expected.offset)
                            << "case " << t_case << " needle " << t_needle_char;
                        EXPECT_EQ(t_found.length, 1u);
                        EXPECT_EQ(t_expected.length, 1u);
                    }

                    // and with no range asked for
                    EXPECT_EQ(OXTStringFind(*t_string, t_range, *t_needle, t_options, nil), t_expected_found);
                }
            }
        }
    }
}

TEST(string, lines_of_unicode_text_by_their_delimiter)
//
// The searches the fast path serves, through OXTStringDelimitedOffset and
// OXTStringFind as the engine's chunks use them.
//
{
    // "a,b☺\nć,d\n\n😀,e" (the smiley keeps it UTF-16)
    const unichar_t t_chars[] = {'a', ',', 'b', 0x263A, '\n', 'c', 0x0301, ',', 'd', '\n', '\n',
                                 0xD83D, 0xDE00, ',', 'e'};
    const uindex_t t_length = sizeof(t_chars) / sizeof(t_chars[0]);
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithChars(t_chars, t_length, &t_string));
    ASSERT_FALSE(OXTStringIsNative(*t_string));

    OXTRange t_found;
    ASSERT_TRUE(OXTStringFind(*t_string, OXTRangeMake(0, t_length), kOXTLineEndString,
                             kOXTStringOptionCompareExact, &t_found));
    EXPECT_EQ(t_found.offset, 4u);
    EXPECT_EQ(t_found.length, 1u);
    ASSERT_TRUE(OXTStringFind(*t_string, OXTRangeMake(5, t_length - 5), kOXTLineEndString,
                             kOXTStringOptionCompareExact, &t_found));
    EXPECT_EQ(t_found.offset, 9u);
    ASSERT_TRUE(OXTStringFind(*t_string, OXTRangeMake(10, t_length - 10), kOXTLineEndString,
                             kOXTStringOptionCompareExact, &t_found));
    EXPECT_EQ(t_found.offset, 10u);
    EXPECT_FALSE(OXTStringFind(*t_string, OXTRangeMake(11, t_length - 11), kOXTLineEndString,
                              kOXTStringOptionCompareExact, &t_found));
    // a comma after a combining mark is still a comma
    ASSERT_TRUE(OXTStringFind(*t_string, OXTRangeMake(5, t_length - 5), kOXTCommaString,
                             kOXTStringOptionCompareCaseless, &t_found));
    EXPECT_EQ(t_found.offset, 7u);
    // a comma after a surrogate pair
    ASSERT_TRUE(OXTStringFind(*t_string, OXTRangeMake(11, t_length - 11), kOXTCommaString,
                             kOXTStringOptionCompareCaseless, &t_found));
    EXPECT_EQ(t_found.offset, 13u);

    // the third line ("") and its delimiter, found through the delimited offset
    uindex_t t_index;
    OXTRange t_line, t_before, t_after;
    ASSERT_TRUE(OXTStringDelimitedOffset(*t_string, OXTRangeMake(0, t_length), kOXTCommaString,
                                        kOXTLineEndString, 0, kOXTStringOptionCompareExact,
                                        t_index, &t_line, &t_before, &t_after));
    EXPECT_EQ(t_index, 0u);
    EXPECT_EQ(t_line.offset, 1u);
}

#if defined(__LINUX__)
// File names that are no text in the system's encoding (UTF-8, where there is
// no locale too): each byte that is none becomes U+FFFD
// The options of a comparison, as the caseSensitive and the formSensitive
// give them
static const OXTStringOptions kAllOptions[] = {
    kOXTStringOptionCompareExact,
    kOXTStringOptionCompareNonliteral,
    kOXTStringOptionCompareFolded,
    kOXTStringOptionCompareCaseless,
};

static bool composes(OXTStringOptions p_options)
{
    return p_options == kOXTStringOptionCompareNonliteral || p_options == kOXTStringOptionCompareCaseless;
}

// The string of these characters, held in 16 bits each even if all of them are
// native: one that is not native is put in at p_at and taken out again. With
// p_look its characters are counted while it is in, and again afterwards.
static OXTStringRef string_in_16_bits(const std::vector<unichar_t>& p_chars, uindex_t p_at = 0, bool p_look = false)
{
    OXTAutoStringRef t_string;
    OXTStringRef t_mutable;
    if (!OXTStringCreateWithChars(p_chars.data(), uindex_t(p_chars.size()), &t_string) ||
        !OXTStringMutableCopy(*t_string, t_mutable))
        return nullptr;
    
    const unichar_t t_snowman = 0x2603;
    EXPECT_TRUE(OXTStringInsertChars(t_mutable, p_at, &t_snowman, 1));
    OXTRange t_ignored;
    if (p_look)
        OXTStringMapGraphemeIndices(t_mutable, OXTRangeMake(0, 1), t_ignored);
    EXPECT_TRUE(OXTStringRemove(t_mutable, OXTRangeMake(p_at, 1)));
    if (p_look)
        OXTStringMapGraphemeIndices(t_mutable, OXTRangeMake(0, 1), t_ignored);
    EXPECT_FALSE(OXTStringIsNative(t_mutable));
    return t_mutable;
}

// The platform's own characters but for the NUL, in their order, and a string
// of them that is held as such
static std::vector<unichar_t> native_chars(OXTStringRef& r_string)
{
    std::vector<unichar_t> t_chars;
    char_t t_native[255];
    for (int i = 0; i < 255; i++)
        t_native[i] = char_t(i + 1);
    if (OXTStringCreateWithNativeChars(t_native, 255, r_string))
        for (uindex_t i = 0; i < 255; i++)
            t_chars.push_back(OXTStringGetCharAtIndex(r_string, i));
    EXPECT_TRUE(OXTStringIsNative(r_string));
    return t_chars;
}

TEST(string, same_text_in_16_bits)
//
// A text with only native characters left in it is the same as the native one,
// whatever was in it before and whatever was asked of it. (It was not equal to
// it, nor found in it, with some of the options.)
//
{
    OXTAutoStringRef t_native;
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"abcab", 5, &t_native));
    const std::vector<unichar_t> t_chars = {'a', 'b', 'c', 'a', 'b'};
    
    for (OXTStringOptions t_options : kAllOptions)
        for (uindex_t t_at : {0, 2, 5})
            for (bool t_look : {false, true})
            {
                SCOPED_TRACE(::testing::Message() << "options " << t_options << " at " << t_at << " look " << t_look);
                OXTAutoStringRef t_same, t_part, t_last, t_other;
                t_same.Give(string_in_16_bits(t_chars, t_at, t_look));
                t_part.Give(string_in_16_bits({'a', 'b'}, t_at == 5 ? 2 : 0, t_look));
                t_last.Give(string_in_16_bits({'b'}, 0, t_look));
                t_other.Give(string_in_16_bits({'a', 'b', 'c', 'a', 'c'}, t_at, t_look));
                
                EXPECT_TRUE(OXTStringIsEqualTo(*t_same, *t_native, t_options));
                EXPECT_TRUE(OXTStringIsEqualTo(*t_native, *t_same, t_options));
                EXPECT_FALSE(OXTStringIsEqualTo(*t_other, *t_native, t_options));
                EXPECT_FALSE(OXTStringIsEqualTo(*t_native, *t_other, t_options));
                EXPECT_FALSE(OXTStringIsEqualTo(*t_native, *t_part, t_options));
                EXPECT_TRUE(OXTStringSubstringIsEqualTo(*t_native, OXTRangeMake(3, 2), *t_part, t_options));
                EXPECT_FALSE(OXTStringSubstringIsEqualTo(*t_native, OXTRangeMake(2, 2), *t_part, t_options));
                
                EXPECT_TRUE(OXTStringBeginsWith(*t_native, *t_part, t_options));
                EXPECT_TRUE(OXTStringEndsWith(*t_native, *t_part, t_options));
                EXPECT_FALSE(OXTStringBeginsWith(*t_native, *t_last, t_options));
                uindex_t t_length;
                EXPECT_TRUE(OXTStringSharedPrefix(*t_native, OXTRangeMake(0, 5), *t_part, t_options, t_length));
                EXPECT_EQ(t_length, 2u);
                EXPECT_TRUE(OXTStringSharedSuffix(*t_native, OXTRangeMake(0, 5), *t_part, t_options, t_length));
                EXPECT_EQ(t_length, 2u);
                
                EXPECT_TRUE(OXTStringContains(*t_native, *t_part, t_options));
                EXPECT_FALSE(OXTStringContains(*t_native, *t_other, t_options));
                EXPECT_TRUE(OXTStringSubstringContains(*t_native, OXTRangeMake(2, 3), *t_part, t_options));
                EXPECT_FALSE(OXTStringSubstringContains(*t_native, OXTRangeMake(1, 3), *t_part, t_options));
                EXPECT_EQ(OXTStringCount(*t_native, OXTRangeMake(0, 5), *t_part, t_options), 2u);
                OXTRange t_found;
                EXPECT_TRUE(OXTStringFind(*t_native, OXTRangeMake(1, 4), *t_part, t_options, &t_found));
                EXPECT_EQ(t_found.offset, 3u);
                EXPECT_EQ(t_found.length, 2u);
                
                uindex_t t_offset;
                EXPECT_TRUE(OXTStringFirstIndexOf(*t_native, *t_part, 1, t_options, t_offset));
                EXPECT_EQ(t_offset, 3u);
                EXPECT_TRUE(OXTStringLastIndexOf(*t_native, *t_part, 4, t_options, t_offset));
                EXPECT_EQ(t_offset, 0u);
                
                OXTAutoStringRef t_replaced;
                OXTStringRef t_mutable;
                ASSERT_TRUE(OXTStringMutableCopy(*t_native, t_mutable));
                EXPECT_TRUE(OXTStringFindAndReplace(t_mutable, *t_part, *t_last, t_options));
                EXPECT_TRUE(OXTStringCopyAndRelease(t_mutable, &t_replaced));
                EXPECT_TRUE(OXTStringIsEqualToCString(*t_replaced, "bcb", kOXTStringOptionCompareExact));
                
                EXPECT_TRUE(OXTStringCanBeNative(*t_same));
                EXPECT_TRUE(OXTStringCanBeNative(*t_part));
            }
}

TEST(string, one_char_in_native_text)
//
// The place of one character that is not held as a native one in a text that
// is. The bytes of the text were read two at a time, to twice its length: "s"
// was the 4th character of "abcdefs", and a Chinese character the 1st of "ba".
//
{
    OXTAutoStringRef t_text, t_s, t_newline, t_chinese, t_lines;
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"abcdefs", 7, &t_text));
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"ab\ncd\nef", 8, &t_lines));
    t_s.Give(string_in_16_bits({'s'}));
    t_newline.Give(string_in_16_bits({'\n'}));
    const unichar_t t_char = 'b' | ('a' << 8);
    ASSERT_TRUE(OXTStringCreateWithChars(&t_char, 1, &t_chinese));
    
    for (OXTStringOptions t_options : kAllOptions)
    {
        SCOPED_TRACE(t_options);
        uindex_t t_offset = 0;
        EXPECT_TRUE(OXTStringFirstIndexOf(*t_text, *t_s, 0, t_options, t_offset));
        EXPECT_EQ(t_offset, 6u);
        EXPECT_TRUE(OXTStringLastIndexOf(*t_text, *t_s, UINDEX_MAX, t_options, t_offset));
        EXPECT_EQ(t_offset, 6u);
        EXPECT_TRUE(OXTStringFirstIndexOf(*t_lines, *t_newline, 0, t_options, t_offset));
        EXPECT_EQ(t_offset, 2u);
        EXPECT_TRUE(OXTStringLastIndexOf(*t_lines, *t_newline, UINDEX_MAX, t_options, t_offset));
        EXPECT_EQ(t_offset, 5u);
        EXPECT_FALSE(OXTStringFirstIndexOf(*t_text, *t_newline, 0, t_options, t_offset));
        EXPECT_FALSE(OXTStringLastIndexOf(*t_text, *t_newline, UINDEX_MAX, t_options, t_offset));
        
        OXTAutoStringRef t_back;
        ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"back", 4, &t_back));
        EXPECT_FALSE(OXTStringFirstIndexOf(*t_back, *t_chinese, 0, t_options, t_offset));
        EXPECT_FALSE(OXTStringLastIndexOf(*t_back, *t_chinese, UINDEX_MAX, t_options, t_offset));
        EXPECT_FALSE(OXTStringContains(*t_back, *t_chinese, t_options));
    }
}

TEST(string, last_index_in_range)
//
// Where something is last in a part of a string is told from the beginning of
// the string, as where it is first is, however the two are held.
//
{
    const std::vector<unichar_t> t_chars = {'x', '.', 'a', 'x', '.', 'x', '.', 'b'};
    OXTAutoStringRef t_native, t_in_16_bits, t_dot, t_dot_in_16_bits;
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"x.ax.x.b", 8, &t_native));
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"x.", 2, &t_dot));
    t_in_16_bits.Give(string_in_16_bits(t_chars));
    t_dot_in_16_bits.Give(string_in_16_bits({'x', '.'}));
    
    for (OXTStringOptions t_options : kAllOptions)
        for (OXTStringRef t_string : {*t_native, *t_in_16_bits})
            for (OXTStringRef t_needle : {*t_dot, *t_dot_in_16_bits})
            {
                SCOPED_TRACE(::testing::Message() << "options " << t_options << " native "
                             << OXTStringIsNative(t_string) << OXTStringIsNative(t_needle));
                uindex_t t_offset = 0;
                EXPECT_TRUE(OXTStringLastIndexOfStringInRange(t_string, t_needle, OXTRangeMake(2, 6), t_options, t_offset));
                EXPECT_EQ(t_offset, 5u);
                EXPECT_TRUE(OXTStringLastIndexOfStringInRange(t_string, t_needle, OXTRangeMake(2, 4), t_options, t_offset));
                EXPECT_EQ(t_offset, 3u);
                EXPECT_FALSE(OXTStringLastIndexOfStringInRange(t_string, t_needle, OXTRangeMake(6, 2), t_options, t_offset));
                EXPECT_TRUE(OXTStringFirstIndexOfStringInRange(t_string, t_needle, OXTRangeMake(2, 6), t_options, t_offset));
                EXPECT_EQ(t_offset, 3u);
            }
}

TEST(string, count_in_range)
//
// How often something is in a part of a string, however the two are held. (The
// place where the part begins was added twice unless both were held as native
// characters, so others were counted, and some past the end of the string.)
//
{
    const std::vector<unichar_t> t_chars = {'x', '.', 'a', 'x', '.', 'x', '.', 'b'};
    OXTAutoStringRef t_native, t_in_16_bits, t_two, t_two_in_16_bits, t_one, t_one_in_16_bits;
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"x.ax.x.b", 8, &t_native));
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"x.", 2, &t_two));
    ASSERT_TRUE(OXTStringCreateWithNativeChars((const char_t *)"x", 1, &t_one));
    t_in_16_bits.Give(string_in_16_bits(t_chars));
    t_two_in_16_bits.Give(string_in_16_bits({'x', '.'}));
    t_one_in_16_bits.Give(string_in_16_bits({'x'}));
    
    for (OXTStringOptions t_options : kAllOptions)
        for (OXTStringRef t_string : {*t_native, *t_in_16_bits})
            for (OXTStringRef t_needle : {*t_two, *t_two_in_16_bits, *t_one, *t_one_in_16_bits})
            {
                SCOPED_TRACE(::testing::Message() << "options " << t_options << " native "
                             << OXTStringIsNative(t_string) << OXTStringIsNative(t_needle)
                             << " length " << OXTStringGetLength(t_needle));
                EXPECT_EQ(OXTStringCount(t_string, OXTRangeMake(0, 8), t_needle, t_options), 3u);
                EXPECT_EQ(OXTStringCount(t_string, OXTRangeMake(1, 7), t_needle, t_options), 2u);
                EXPECT_EQ(OXTStringCount(t_string, OXTRangeMake(2, 3), t_needle, t_options), 1u);
                EXPECT_EQ(OXTStringCount(t_string, OXTRangeMake(4, 4), t_needle, t_options), 1u);
                EXPECT_EQ(OXTStringCount(t_string, OXTRangeMake(6, 2), t_needle, t_options), 0u);
                EXPECT_EQ(OXTStringCount(t_string, OXTRangeMake(8, 0), t_needle, t_options), 0u);
            }
}

TEST(string, chars_that_are_native_ones_otherwise)
//
// Whatever is the same as a native character when case is folded or combining
// sequences are composed (the Kelvin sign is a K, "e" and an accent are one
// letter) must be found in native text too, where most of what is not native
// is not looked for at all. All characters are tried, alone and behind the
// letters that native ones are composed from, so this holds for the native
// characters of every platform. (The hash of the two is the same if they are,
// which saves comparing each with each.)
//
{
    OXTAutoStringRef t_native;
    const std::vector<unichar_t> t_native_chars = native_chars(&t_native);
    ASSERT_EQ(t_native_chars.size(), 255u);
    
    std::set<unichar_t> t_bases;
    for (unichar_t t_char : t_native_chars)
    {
        OXTAutoStringRef t_string, t_decomposed;
        ASSERT_TRUE(OXTStringCreateWithChars(&t_char, 1, &t_string));
        ASSERT_TRUE(OXTStringNormalizedCopyNFD(*t_string, &t_decomposed));
        if (OXTStringGetLength(*t_decomposed) > 1)
            t_bases.insert(OXTStringGetCharAtIndex(*t_decomposed, 0));
    }
    
    std::vector<std::vector<unichar_t>> t_candidates;
    for (uint32_t i = 0x80; i < 0x10000; i++)
    {
        unichar_t t_char = unichar_t(i);
        if ((i >= 0xD800 && i <= 0xDFFF) ||
            std::find(t_native_chars.begin(), t_native_chars.end(), t_char) != t_native_chars.end())
            continue;
        t_candidates.push_back({t_char});
        if (u_getCombiningClass(i) != 0)
            for (unichar_t t_base : t_bases)
                t_candidates.push_back({t_base, t_char});
    }
    
    for (OXTStringOptions t_options : {kOXTStringOptionCompareNonliteral, kOXTStringOptionCompareCaseless})
    {
        std::map<hash_t, unichar_t> t_hashes;
        for (unichar_t t_char : t_native_chars)
        {
            OXTAutoStringRef t_string;
            t_string.Give(string_in_16_bits({t_char}));
            t_hashes[OXTStringHash(*t_string, t_options)] = t_char;
        }
        
        uindex_t t_singles = 0, t_pairs = 0;
        for (const auto& t_chars : t_candidates)
        {
            OXTAutoStringRef t_string;
            ASSERT_TRUE(OXTStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));
            auto t_same = t_hashes.find(OXTStringHash(*t_string, t_options));
            if (t_same == t_hashes.end())
                continue;
            
            SCOPED_TRACE(::testing::Message() << "options " << t_options << std::hex << " U+" << t_chars.front()
                         << " U+" << t_chars.back() << " is U+" << t_same->second);
            OXTAutoStringRef t_in_16_bits, t_one;
            t_in_16_bits.Give(string_in_16_bits({t_same->second}));
            ASSERT_TRUE(OXTStringIsEqualTo(*t_string, *t_in_16_bits, t_options));
            
            ASSERT_TRUE(OXTStringCreateWithChars(&t_same->second, 1, &t_one));
            ASSERT_TRUE(OXTStringIsNative(*t_one));
            EXPECT_TRUE(OXTStringIsEqualTo(*t_string, *t_one, t_options));
            EXPECT_TRUE(OXTStringIsEqualTo(*t_one, *t_string, t_options));
            EXPECT_TRUE(OXTStringContains(*t_native, *t_string, t_options));
            uindex_t t_place = 0;
            EXPECT_TRUE(OXTStringFirstIndexOf(*t_native, *t_string, 0, t_options, t_place));
            EXPECT_TRUE(OXTStringSubstringIsEqualTo(*t_native, OXTRangeMake(t_place, 1), *t_string, t_options));
            EXPECT_TRUE(OXTStringLastIndexOf(*t_native, *t_string, UINDEX_MAX, t_options, t_place));
            EXPECT_TRUE(OXTStringSubstringIsEqualTo(*t_native, OXTRangeMake(t_place, 1), *t_string, t_options));
            
            // With the formSensitive it is no native one
            for (OXTStringOptions t_form : {kOXTStringOptionCompareExact, kOXTStringOptionCompareFolded})
            {
                EXPECT_FALSE(OXTStringIsEqualTo(*t_string, *t_one, t_form));
                EXPECT_FALSE(OXTStringIsEqualTo(*t_one, *t_string, t_form));
                EXPECT_FALSE(OXTStringSubstringIsEqualTo(*t_one, OXTRangeMake(0, 1), *t_string, t_form));
                EXPECT_FALSE(OXTStringContains(*t_native, *t_string, t_form));
            }
            EXPECT_FALSE(OXTStringCanBeNative(*t_string));
            (t_chars.size() == 1 ? t_singles : t_pairs)++;
        }
        
        // The Kelvin and the Angstrom sign and the Greek question mark at least
        EXPECT_GE(t_singles, 3u);
        EXPECT_GE(t_pairs, t_bases.size());
    }
}

TEST(string, letter_that_is_two_when_normalized)
//
// The Hindi letter RRA has a character of its own, which is two when text is
// normalized. As one it was not found in a text, with the options that
// normalize; as two it was.
//
{
    const std::vector<unichar_t> t_chars = {'a', 0x092C, 0x095C, 0x093E};
    const unichar_t t_rra = 0x095C;
    const unichar_t t_parts[] = {0x0921, 0x093C};
    OXTAutoStringRef t_text, t_one, t_two;
    ASSERT_TRUE(OXTStringCreateWithChars(t_chars.data(), 4, &t_text));
    ASSERT_TRUE(OXTStringCreateWithChars(&t_rra, 1, &t_one));
    ASSERT_TRUE(OXTStringCreateWithChars(t_parts, 2, &t_two));
    
    for (OXTStringOptions t_options : kAllOptions)
    {
        SCOPED_TRACE(t_options);
        uindex_t t_offset = 0;
        EXPECT_TRUE(OXTStringFirstIndexOf(*t_text, *t_one, 0, t_options, t_offset));
        EXPECT_EQ(t_offset, 2u);
        EXPECT_EQ(OXTStringFirstIndexOf(*t_text, *t_two, 0, t_options, t_offset), composes(t_options));
        EXPECT_EQ(t_offset, 2u);
    }
}

TEST(string, utf8_of_ascii_and_of_others)
//
// Bytes that are all ASCII become a text in one go, and such a text becomes
// bytes in one go. They are looked at eight at a time, so one that is not ASCII
// is tried at every place of a text of up to 25 letters.
//
{
    static const struct { std::string bytes; std::vector<unichar_t> chars; bool is_letter; } t_others[] =
    {
        {"x", {'x'}, true},
        {std::string(1, '\0'), {0}, true},
        {"\x7F", {0x7F}, true},
        {"\xC2\x80", {0x80}, true},
        {"\xC3\xBF", {0xFF}, true},
        {"\xE2\x98\x83", {0x2603}, true},
        {"\xF0\x9F\x98\x80", {0xD83D, 0xDE00}, true},
        // (These belong to no letter, and are left out)
        {"\x80", {}, false},
        {"\xFF", {}, false},
    };
    for (const auto& t_other : t_others)
        for (uindex_t t_before = 0; t_before <= 24; t_before++)
            for (uindex_t t_behind = 0; t_before + t_behind <= 24; t_behind++)
            {
                SCOPED_TRACE(::testing::Message() << std::hex << int(byte_t(t_other.bytes[0])) << std::dec
                             << " behind " << t_before << " and in front of " << t_behind);
                const std::string t_front = std::string("The quick brown fox jumps").substr(0, t_before);
                const std::string t_back = std::string("over the lazy dog, twice.").substr(0, t_behind);
                const std::string t_bytes = t_front + t_other.bytes + t_back;
                const std::string t_wanted = t_other.is_letter ? t_bytes : t_front + t_back;
                std::vector<unichar_t> t_chars(t_front.begin(), t_front.end());
                t_chars.insert(t_chars.end(), t_other.chars.begin(), t_other.chars.end());
                t_chars.insert(t_chars.end(), t_back.begin(), t_back.end());
                
                OXTAutoStringRef t_string, t_expected;
                ASSERT_TRUE(OXTStringCreateWithBytes((const byte_t *)t_bytes.data(), uindex_t(t_bytes.size()),
                                                    kOXTStringEncodingUTF8, false, &t_string));
                ASSERT_TRUE(OXTStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_expected));
                EXPECT_EQ(OXTStringGetLength(*t_string), t_chars.size());
                EXPECT_TRUE(OXTStringIsEqualTo(*t_string, *t_expected, kOXTStringOptionCompareExact));
                EXPECT_EQ(OXTStringIsNative(*t_string), OXTStringIsNative(*t_expected));
                
                // The text, one that has its characters from another, and one of 16 bits
                OXTAutoStringRef t_shared, t_in_16_bits;
                ASSERT_TRUE(OXTStringMutableCopy(*t_string, &t_shared));
                if (!t_chars.empty())
                    t_in_16_bits.Give(string_in_16_bits(t_chars));
                for (OXTStringRef t_text : {*t_string, *t_shared, *t_in_16_bits})
                {
                    if (t_text == nil)
                        continue;
                    char *t_utf8 = nil;
                    uindex_t t_count = 0;
                    ASSERT_TRUE(OXTStringConvertToUTF8(t_text, t_utf8, t_count));
                    EXPECT_EQ(std::string(t_utf8, t_count), t_wanted);
                    EXPECT_EQ(t_utf8[t_count], '\0');
                    OXTMemoryDeleteArray(t_utf8);
                }
            }
}

TEST(string, sys_string_lossy)
{
    static const struct { const char *bytes; const char *utf8; } t_names[] =
    {
        {"", ""},
        {"plain.txt", "plain.txt"},
        {"caf\xC3\xA9-\xF0\x9F\x98\x80", "caf\xC3\xA9-\xF0\x9F\x98\x80"},
        {"bad\xE9.txt", "bad\xEF\xBF\xBD.txt"},
        {"\xC3x\xC3\xA9", "\xEF\xBF\xBDx\xC3\xA9"},
        {"\xF0\x9F", "\xEF\xBF\xBD\xEF\xBF\xBD"},
        {"\xFF", "\xEF\xBF\xBD"},
    };
    for (uindex_t i = 0; i < sizeof(t_names) / sizeof(t_names[0]); i++)
    {
        OXTAutoStringRef t_string, t_expected;
        ASSERT_TRUE(OXTStringCreateWithSysStringLossy(t_names[i].bytes, &t_string)) << i;
        ASSERT_TRUE(OXTStringCreateWithBytes((const byte_t *)t_names[i].utf8, strlen(t_names[i].utf8),
                                            kOXTStringEncodingUTF8, false, &t_expected));
        EXPECT_TRUE(OXTStringIsEqualTo(*t_string, *t_expected, kOXTStringOptionCompareExact)) << i;
    }
}
#endif

// The capacity of a string is the number of characters that fit in its block
// without the NUL after them, or 0 when the block has no room for more than
// the string. The tests below fill all the room a string says it has: with a
// capacity that is too large, the last characters or the NUL land behind the
// block, which the sanitizers report (tools/ci/foundation_tests.py).

static void fill_room(OXTStringRef p_string)
{
    uindex_t t_length = OXTStringGetLength(p_string);
    uindex_t t_more = p_string -> capacity > t_length ? p_string -> capacity - t_length : 1;
    for (uindex_t i = 0; i < t_more; i++)
        ASSERT_TRUE(OXTStringAppendNativeChars(p_string, (const char_t *)"x", 1));
    ASSERT_EQ(t_length + t_more, OXTStringGetLength(p_string));
    EXPECT_EQ('x', OXTStringGetCharAtIndex(p_string, t_length + t_more - 1));
    EXPECT_EQ(0, OXTStringGetCharAtIndex(p_string, t_length + t_more));
}

// A mutable string with room for p_room characters that holds p_times p_chars
static OXTStringRef mutable_with_room(const unichar_t *p_chars, uindex_t p_char_count, uindex_t p_times, uindex_t p_room)
{
    OXTStringRef t_string = nullptr;
    EXPECT_TRUE(OXTStringCreateMutable(p_room, t_string));
    for (uindex_t i = 0; i < p_times; i++)
        EXPECT_TRUE(OXTStringAppendChars(t_string, p_chars, p_char_count));
    EXPECT_GE(t_string -> capacity, p_room);
    return t_string;
}

TEST(string, room_after_replace)
{
    const unichar_t t_letters[] = { 'a', 0x4E00 };
    for (uindex_t i = 0; i < 2; i++)
    {
        OXTAutoStringRef t_string;
        t_string.Give(mutable_with_room(&t_letters[i], 1, 100, 0));
        OXTAutoStringRef t_pattern;
        ASSERT_TRUE(OXTStringCreateWithChars(&t_letters[i], 1, &t_pattern));
        ASSERT_TRUE(OXTStringFindAndReplace(*t_string, *t_pattern, OXTSTR("bc"), kOXTStringOptionCompareExact));
        ASSERT_EQ(200u, OXTStringGetLength(*t_string));
        fill_room(*t_string);
    }
}

TEST(string, room_after_nativize)
{
    // Every character has its native one as it is, and only when composed
    const unichar_t t_plain[] = { 'e', 'f' };
    const unichar_t t_composing[] = { 'e', 0x0301 };
    // This one has none, so that "?" stands for it
    const unichar_t t_unmappable[] = { 'e', 0x4E00 };
    const unichar_t *t_texts[] = { t_plain, t_composing, t_unmappable };
    for (uindex_t i = 0; i < 3; i++)
    {
        OXTAutoStringRef t_string;
        t_string.Give(mutable_with_room(t_texts[i], 2, 20, 1000));
        // (Unicode, whatever it holds)
        ASSERT_NE(nullptr, OXTStringGetCharPtr(*t_string));
        ASSERT_FALSE(OXTStringIsNative(*t_string));
        OXTStringNativize(*t_string);
        ASSERT_TRUE(OXTStringIsNative(*t_string));
        fill_room(*t_string);
    }
}

TEST(string, room_after_case_change)
{
    const unichar_t t_letters[] = { 0x0416, 0x0436 };
    OXTLocaleRef t_locale = nullptr;
    ASSERT_TRUE(OXTLocaleCreateWithName(OXTSTR("en_US"), t_locale));
    for (uindex_t i = 0; i < 3; i++)
    {
        OXTAutoStringRef t_string;
        t_string.Give(mutable_with_room(t_letters, 2, 20, 1000));
        if (i == 0)
            ASSERT_TRUE(OXTStringLowercase(*t_string, t_locale));
        else if (i == 1)
            ASSERT_TRUE(OXTStringUppercase(*t_string, t_locale));
        else
            ASSERT_TRUE(OXTStringFold(*t_string, kOXTStringOptionCompareCaseless));
        ASSERT_EQ(40u, OXTStringGetLength(*t_string));
        EXPECT_EQ(t_letters[i == 1 ? 0 : 1], OXTStringGetCharAtIndex(*t_string, 0));
        EXPECT_EQ(0, OXTStringGetCharAtIndex(*t_string, 40));
        fill_room(*t_string);
    }
    OXTLocaleRelease(t_locale);
}

TEST(string, room_of_a_block_taken_over)
{
    // Blocks with room for the NUL alone, for more, and not even for that
    const uindex_t t_sizes[] = { 11, 16, 10 };
    for (uindex_t i = 0; i < 3; i++)
    {
        char_t *t_block;
        ASSERT_TRUE(OXTMemoryNewArray(t_sizes[i], t_block));
        OXTMemoryCopy(t_block, "0123456789", 10);
        OXTStringRef t_string = nullptr;
        ASSERT_TRUE(OXTStringCreateWithNativeCharBufferAndRelease(t_block, 10, t_sizes[i], t_string));
        OXTAutoStringRef t_mutable;
        ASSERT_TRUE(OXTStringMutableCopyAndRelease(t_string, &t_mutable));
        fill_room(*t_mutable);
    }
}

TEST(string, room_of_a_converted_copy)
{
    // 80 characters that compose to 40 native ones, and 40 native ones that
    // become Unicode
    const unichar_t t_composing[] = { 'e', 0x0301 };
    for (uindex_t i = 0; i < 2; i++)
    {
        OXTStringRef t_text = nullptr;
        ASSERT_TRUE(OXTStringCopyAndRelease(mutable_with_room(t_composing, i == 0 ? 2 : 1, 40, 0), t_text));
        OXTStringRef t_copy = nullptr;
        ASSERT_TRUE(i == 0 ? OXTStringNativeCopy(t_text, t_copy) : OXTStringUnicodeCopy(t_text, t_copy));
        ASSERT_EQ(40u, OXTStringGetLength(t_copy));
        OXTAutoStringRef t_mutable;
        ASSERT_TRUE(OXTStringMutableCopyAndRelease(t_copy, &t_mutable));
        fill_room(*t_mutable);
        OXTValueRelease(t_text);
    }
}

// How the block of a string that is added to gets larger (__OXTMemoryGrow)

// Puts p_times p_chars after p_string and returns how often its block became
// too small. With p_look, an immutable copy of the string is made and let go
// of after each piece, as when a script looks at a variable it adds to.
static uindex_t grow(OXTStringRef p_string, const unichar_t *p_chars, uindex_t p_char_count, uindex_t p_times, bool p_look, uindex_t& r_copied)
{
    uindex_t t_changes = 0;
    const void *t_block = p_string -> chars;
    uindex_t t_capacity = p_string -> capacity;
    r_copied = 0;
    for (uindex_t i = 0; i < p_times; i++)
    {
        uindex_t t_length = OXTStringGetLength(p_string);
        if (!OXTStringAppendChars(p_string, p_chars, p_char_count))
        {
            ADD_FAILURE() << "piece " << i;
            break;
        }
        if (p_string -> chars != t_block || p_string -> capacity != t_capacity)
        {
            t_changes++;
            r_copied += t_length;
            t_block = p_string -> chars;
            t_capacity = p_string -> capacity;
        }
        if (p_look)
        {
            OXTAutoStringRef t_copy;
            EXPECT_TRUE(OXTStringCopy(p_string, &t_copy));
            EXPECT_FALSE(OXTStringIsMutable(*t_copy));
        }
    }
    return t_changes;
}

static void expect_pieces(OXTStringRef p_string, const unichar_t *p_chars, uindex_t p_char_count, uindex_t p_times)
{
    ASSERT_EQ(p_char_count * p_times, OXTStringGetLength(p_string));
    for (uindex_t i = 0; i < p_char_count * p_times; i++)
        ASSERT_EQ(p_chars[i % p_char_count], OXTStringGetCharAtIndex(p_string, i)) << i;
    EXPECT_EQ(0, OXTStringGetCharAtIndex(p_string, p_char_count * p_times));
}

static const unichar_t kNativePiece[] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g' };
static const unichar_t kUnicodePiece[] = { 'a', 0x4E00, 'c', 'd', 0x4E01, 'f', 'g' };

TEST(string, many_pieces_are_copied_few_times)
{
    const unichar_t *t_pieces[] = { kNativePiece, kUnicodePiece };
    for (uindex_t i = 0; i < 2; i++)
    {
        OXTAutoStringRef t_string;
        ASSERT_TRUE(OXTStringCreateMutable(0, &t_string));
        uindex_t t_copied;
        uindex_t t_changes = grow(*t_string, t_pieces[i], 7, 100000, false, t_copied);
        // Every 64 characters, that would be more than 10,000 times
        EXPECT_LT(t_changes, 100u);
        EXPECT_LE(t_copied, 9u * 700000);
        EXPECT_LE((*t_string) -> capacity - 700000, 700000u / 8 + 64);
        expect_pieces(*t_string, t_pieces[i], 7, 100000);
    }
}

TEST(string, looking_at_a_long_string_takes_no_room)
{
    const unichar_t *t_pieces[] = { kNativePiece, kUnicodePiece };
    for (uindex_t i = 0; i < 2; i++)
    {
        OXTAutoStringRef t_string;
        ASSERT_TRUE(OXTStringCreateMutable(0, &t_string));
        uindex_t t_copied;
        // (each copy of a short one is cut to size)
        grow(*t_string, t_pieces[i], 7, 3000, true, t_copied);
        EXPECT_LT(grow(*t_string, t_pieces[i], 7, 97000, true, t_copied), 100u);
        EXPECT_LE(t_copied, 9u * 700000);
        expect_pieces(*t_string, t_pieces[i], 7, 100000);
    }
}

TEST(string, first_pieces_get_what_they_need)
{
    OXTAutoStringRef t_text;
    {
        OXTAutoStringRef t_string;
        ASSERT_TRUE(OXTStringCreateMutable(0, &t_string));
        uindex_t t_copied;
        grow(*t_string, kNativePiece, 7, 10000, false, t_copied);
        ASSERT_TRUE(OXTStringCopyAndRelease(t_string.Take(), &t_text));
    }
    // A copy of a block that another string has, so one of its own
    OXTAutoStringRef t_copy;
    ASSERT_TRUE(OXTStringMutableCopy(*t_text, &t_copy));
    // (each larger than the room that can be left, 63 characters)
    OXTAutoStringRef t_piece;
    ASSERT_TRUE(OXTStringCopySubstring(*t_text, OXTRangeMake(0, 70), &t_piece));
    for (uindex_t i = 1; i <= 2; i++)
    {
        ASSERT_TRUE(OXTStringAppend(*t_copy, *t_piece));
        EXPECT_LT((*t_copy) -> capacity - OXTStringGetLength(*t_copy), 64u) << i;
    }
    // The third time, it is a string that is added to again and again
    ASSERT_TRUE(OXTStringAppend(*t_copy, *t_piece));
    EXPECT_GT((*t_copy) -> capacity - OXTStringGetLength(*t_copy), 8000u);
    expect_pieces(*t_copy, kNativePiece, 7, 10030);
    expect_pieces(*t_text, kNativePiece, 7, 10000);
}

TEST(string, a_large_piece_gets_what_it_needs)
{
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateMutable(0, &t_string));
    uindex_t t_copied;
    grow(*t_string, kNativePiece, 7, 10000, false, t_copied);
    OXTAutoStringRef t_piece;
    ASSERT_TRUE(OXTStringCopy(*t_string, &t_piece));
    ASSERT_TRUE(OXTStringAppend(*t_string, *t_piece));
    EXPECT_LT((*t_string) -> capacity - 140000, 64u);
    expect_pieces(*t_string, kNativePiece, 7, 20000);
}

#if defined(__linux__) && !defined(__SANITIZE_ADDRESS__)
// Puts pieces after a string until there is no memory left, in a process that
// can have little more than it has. Returns 0 if the string got to the end of
// it, and still holds what was put there.
static int fill_memory(void)
{
    static char_t t_piece[65536];
    memset(t_piece, 'x', sizeof(t_piece));
    
    // Up to a block that has just been given its room
    OXTStringRef t_string;
    if (!OXTStringCreateMutable(0, t_string))
        return 1;
    uindex_t t_capacity = 0;
    while (t_capacity < 64 * 1024 * 1024)
    {
        if (!OXTStringAppendNativeChars(t_string, t_piece, sizeof(t_piece)))
            return 2;
        t_capacity = t_string -> capacity;
    }
    
    // The next one has an eighth more, and half of that is all there is
    unsigned long t_pages = 0;
    FILE *t_file = fopen("/proc/self/statm", "r");
    if (t_file == nullptr || fscanf(t_file, "%lu", &t_pages) != 1)
        return 3;
    fclose(t_file);
    struct rlimit t_limit;
    t_limit . rlim_cur = t_limit . rlim_max = t_pages * sysconf(_SC_PAGESIZE) + t_capacity / 16;
    if (setrlimit(RLIMIT_AS, &t_limit) != 0)
        return 4;
    
    while (OXTStringAppendNativeChars(t_string, t_piece, sizeof(t_piece)))
        if (t_string -> capacity > t_capacity + t_capacity / 16)
            return 5;
    if (!OXTErrorIsPending())
        return 6;
    
    uindex_t t_length = OXTStringGetLength(t_string);
    if (t_length < t_capacity + t_capacity / 16 - 4 * sizeof(t_piece))
        return 7;
    for (uindex_t i = 0; i < t_length; i++)
        if (t_string -> native_chars[i] != 'x')
            return 8;
    return t_string -> native_chars[t_length] == 0 ? 0 : 9;
}

TEST(string, without_memory_for_the_room_there_is_none)
{
    EXPECT_EXIT(_exit(fill_memory()), ::testing::ExitedWithCode(0), "");
}
#endif

TEST(string, copies_do_not_share_the_room)
{
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateMutable(0, &t_string));
    uindex_t t_copied;
    grow(*t_string, kNativePiece, 7, 10000, false, t_copied);
    while ((*t_string) -> capacity - OXTStringGetLength(*t_string) < 1000)
        ASSERT_TRUE(OXTStringAppendChars(*t_string, kNativePiece, 7));
    uindex_t t_times = OXTStringGetLength(*t_string) / 7;

    OXTStringRef t_copy = nullptr;
    ASSERT_TRUE(OXTStringCopy(*t_string, t_copy));
    ASSERT_TRUE(OXTStringAppendNativeChars(*t_string, (const char_t *)"xyz", 3));
    ASSERT_EQ(t_times * 7 + 3, OXTStringGetLength(*t_string));
    EXPECT_EQ('x', OXTStringGetCharAtIndex(*t_string, t_times * 7));
    expect_pieces(t_copy, kNativePiece, 7, t_times);

    // The copy has the block now, and the room in it is its own
    OXTAutoStringRef t_other;
    ASSERT_TRUE(OXTStringMutableCopyAndRelease(t_copy, &t_other));
    fill_room(*t_other);
    EXPECT_EQ('x', OXTStringGetCharAtIndex(*t_string, t_times * 7));
    EXPECT_EQ('y', OXTStringGetCharAtIndex(*t_string, t_times * 7 + 1));
}

// A type of its own can say that it cannot describe its values. What is written
// with one of them had no text at all there, and the program ended.
TEST(string, a_value_that_cannot_be_described_has_a_text)
{
	OXTValueCustomCallbacks t_callbacks = {};
	t_callbacks.destroy = [](OXTValueRef) {};
	t_callbacks.describe = [](OXTValueRef, OXTStringRef&) { return false; };
	OXTAutoTypeInfoRef t_type;
	ASSERT_TRUE(OXTCustomTypeInfoCreate(kOXTNullTypeInfo, &t_callbacks, &t_type));
	OXTAutoValueRef t_value;
	ASSERT_TRUE(OXTValueCreateCustom(*t_type, 0, &t_value));

	OXTAutoStringRef t_text;
	ASSERT_TRUE(OXTStringFormat(&t_text, "[%@]", *t_value));
	EXPECT_TRUE(OXTStringBeginsWithCString(*t_text, (const char_t *)"[<custom", kOXTStringOptionCompareExact));
	EXPECT_TRUE(OXTStringEndsWithCString(*t_text, (const char_t *)">]", kOXTStringOptionCompareExact));
	EXPECT_FALSE(OXTErrorIsPending());

	// One that runs into an error has none, and neither has the text around it
	t_callbacks.describe = [](OXTValueRef, OXTStringRef&) { return OXTErrorThrowGeneric(OXTSTR("no")); };
	OXTAutoTypeInfoRef t_failing_type;
	ASSERT_TRUE(OXTCustomTypeInfoCreate(kOXTNullTypeInfo, &t_callbacks, &t_failing_type));
	OXTAutoValueRef t_failing_value;
	ASSERT_TRUE(OXTValueCreateCustom(*t_failing_type, 0, &t_failing_value));
	OXTAutoStringRef t_no_text;
	EXPECT_FALSE(OXTStringFormat(&t_no_text, "[%@]", *t_failing_value));
	EXPECT_TRUE(OXTErrorIsPending());
	OXTErrorReset();
}

// A text with more characters than an uindex_t can say, or as many, can't be made: with the NUL
// behind them they came out as few, or none, and the characters were copied behind that block.
// (There is no such number of them here. They are not looked at.)
TEST(string, no_more_chars_than_can_be_counted)
{
	static const char_t kNative[] = "abcd";
	static const unichar_t kChars[] = {'a', 'b', 'c', 'd'};

	OXTStringRef t_text = nil;
	EXPECT_FALSE(OXTStringCreateWithNativeChars(kNative, UINDEX_MAX, t_text));
	EXPECT_TRUE(OXTErrorIsPending());
	OXTErrorReset();
	EXPECT_FALSE(OXTStringCreateWithChars(kChars, UINDEX_MAX, t_text));
	OXTErrorReset();
	EXPECT_FALSE(OXTStringCreateUnicodeWithChars(kChars, UINDEX_MAX, t_text));
	OXTErrorReset();
	EXPECT_EQ(nullptr, t_text);

	char_t *t_block = nil;
	ASSERT_TRUE(OXTMemoryNewArray(4, t_block));
	EXPECT_FALSE(OXTStringCreateWithNativeCharsAndRelease(t_block, UINDEX_MAX, t_text));
	OXTErrorReset();
	EXPECT_FALSE(OXTStringCreateWithBytesAndRelease(t_block, UINDEX_MAX, kOXTStringEncodingNative, false, t_text));
	OXTErrorReset();
	OXTMemoryDeleteArray(t_block);

	OXTAutoStringRef t_mutable;
	ASSERT_TRUE(OXTStringMutableCopy(OXTSTR("0123456789"), &t_mutable));
	for (uindex_t t_count : {UINDEX_MAX, UINDEX_MAX - 1, UINDEX_MAX - 5, UINDEX_MAX - 10})
	{
		EXPECT_FALSE(OXTStringAppendNativeChars(*t_mutable, kNative, t_count)) << t_count;
		EXPECT_FALSE(OXTStringPrependNativeChars(*t_mutable, kNative, t_count)) << t_count;
		EXPECT_FALSE(OXTStringInsertNativeChars(*t_mutable, 5, kNative, t_count)) << t_count;
		OXTErrorReset();
	}
	EXPECT_TRUE(OXTStringIsEqualTo(*t_mutable, OXTSTR("0123456789"), kOXTStringOptionCompareExact));
}

// How many characters there are, and how much room, was looked at as a number of bytes in 32 bits
// with a sign. Of a text with 1,073,741,824 characters or more UTF-8 was nothing at all, and what
// was made from so much UTF-8 was NULs. (Here only the first few are there, and the room is for these.)
TEST(string, utf8_of_more_than_a_gigabyte)
{
	static const size_t kMany = 0x40000001;

	static const unichar_t kChars[] = {'a', 'b', 'c', 'd'};
	byte_t t_bytes[3] = {0, 0, 0};
	EXPECT_EQ(3u, OXTUnicodeCharsMapToUTF8(kChars, kMany, t_bytes, 3));
	EXPECT_EQ(0, memcmp(t_bytes, "abc", 3));

	unichar_t t_chars[4] = {0, 0, 0, 0};
	EXPECT_EQ(4u, OXTUnicodeCharsMapFromUTF8((const byte_t *)"abcd", 4, t_chars, kMany));
	EXPECT_EQ(0, memcmp(t_chars, kChars, sizeof(kChars)));
}

// Every character of UTF-16 as UTF-8 and back, and what fits where there is less room
TEST(string, utf8_there_and_back)
{
	static const struct { std::vector<unichar_t> chars; std::string bytes; } kTexts[] = {
		{{}, ""},
		{{'a'}, "a"},
		{{0x7f, 0x80}, "\x7f\xc2\x80"},
		{{0x7ff, 0x800}, "\xdf\xbf\xe0\xa0\x80"},
		{{0xffff, 'x'}, "\xef\xbf\xbfx"},
		{{0xd800, 0xdc00}, "\xf0\x90\x80\x80"},
		{{0xdbff, 0xdfff, '.'}, "\xf4\x8f\xbf\xbf."},
		// the half of a pair alone
		{{0xd800}, "\xed\xa0\x80"},
		{{'a', 0xd800, 'b'}, "a\xed\xa0\x80""b"},
		{{0xdc00, 0xd800}, "\xed\xb0\x80\xed\xa0\x80"},
	};
	for (const auto& t_text : kTexts)
	{
		const size_t t_char_count = t_text.chars.size(), t_byte_count = t_text.bytes.size();
		std::vector<unichar_t> t_chars(t_char_count + 1, 0xabcd);
		std::string t_bytes(t_byte_count + 1, '?');
		EXPECT_EQ(t_byte_count, OXTUnicodeCharsMapToUTF8(t_text.chars.data(), t_char_count, nil, 0));
		EXPECT_EQ(t_char_count, OXTUnicodeCharsMapFromUTF8((const byte_t *)t_text.bytes.data(), t_byte_count, nil, 0));
		if (t_char_count == 0)
			continue;
		EXPECT_EQ(t_byte_count, OXTUnicodeCharsMapToUTF8(t_text.chars.data(), t_char_count, (byte_t *)&t_bytes[0], t_byte_count));
		EXPECT_EQ(t_text.bytes + "?", t_bytes);
		EXPECT_EQ(t_char_count, OXTUnicodeCharsMapFromUTF8((const byte_t *)t_text.bytes.data(), t_byte_count, t_chars.data(), t_char_count));
		EXPECT_EQ(0xabcd, t_chars.back());
		t_chars.pop_back();
		EXPECT_EQ(t_text.chars, t_chars);

		// (A character that there is no room for is left out, and all after it)
		for (size_t t_room = 1; t_room < t_byte_count; t_room++)
		{
			std::string t_short(t_room + 1, '?');
			size_t t_count = OXTUnicodeCharsMapToUTF8(t_text.chars.data(), t_char_count, (byte_t *)&t_short[0], t_room);
			EXPECT_LE(t_count, t_room);
			EXPECT_EQ(t_text.bytes.substr(0, t_count), t_short.substr(0, t_count));
			EXPECT_EQ(std::string(t_room + 1 - t_count, '?'), t_short.substr(t_count));
		}
	}
}
