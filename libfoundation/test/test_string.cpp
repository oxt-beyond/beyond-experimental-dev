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
#include "foundation-auto.h"

#include <unicode/uchar.h>


TEST(string, creation)
//
// Checks string creation.
//
{
	MCAutoStringRef t_string;

	const char* t_c_string = "Hello";
	ASSERT_TRUE(
		MCStringCreateWithBytes(
			reinterpret_cast<const byte_t*>(t_c_string),
			5,
			kMCStringEncodingASCII,
			false,
			&t_string
		)
	);

	ASSERT_STREQ(t_c_string, MCStringGetCString(*t_string));
}

TEST(string, format_int)
//
// Checks that basic integer formatting using MCStringFormat works
//
{
	MCAutoStringRef t_string;

	ASSERT_TRUE(MCStringFormat(&t_string, "%i %i", 1, 2));
	ASSERT_STREQ(MCStringGetCString(*t_string), "1 2");
}

TEST(string, format_double_f)
//
// Checks that floating-point formatting using %f works
//
{
	MCAutoStringRef t_string;

	ASSERT_TRUE(MCStringFormat(&t_string, "%.2f %.2f", 1.0, 2.0));
	ASSERT_STREQ(MCStringGetCString(*t_string), "1.00 2.00");
}

TEST(string, format_double_g)
//
// Checks that floating-point formatting using %g works
//
{
	MCAutoStringRef t_string;

	ASSERT_TRUE(MCStringFormat(&t_string, "%g %g", 1.0, 2.0));
	ASSERT_STREQ(MCStringGetCString(*t_string), "1 2");
}

TEST(string, format_int_and_float)
//
// Checks that combinations of integer and floating-point parameters to MCStringFormat work
//
{
	MCAutoStringRef t_string;

	ASSERT_TRUE(MCStringFormat(&t_string, "%i %.2f %u %g", 1, 2.0, 3, 4.0));
	ASSERT_STREQ(MCStringGetCString(*t_string), "1 2.00 3 4");
}

TEST(string, format_string)
//
// Checks that C-string formats work
//
{
	MCAutoStringRef t_string;

	const char* t_cstring = "abcdef";
	ASSERT_TRUE(MCStringFormat(&t_string, "%.3s %s", t_cstring, t_cstring));
	ASSERT_STREQ(MCStringGetCString(*t_string), "abc abcdef");
}

TEST(string, format_stringref)
//
// Checks that stringref arguments to MCStringFormat work
//
{
	MCAutoStringRef t_string;
	MCStringRef kTestString = MCSTR("hello, world");

	ASSERT_TRUE(MCStringFormat(&t_string, "%@", kTestString));
	ASSERT_STREQ(MCStringGetCString(*t_string), MCStringGetCString(kTestString));
}

TEST(string, format_stringref_with_range)
//
// Checks that stringref subrange arguments to MCStringFormat work
//
{
	MCAutoStringRef t_string;
	MCStringRef kTestString = MCSTR("hello, world");

	MCRange t_range = MCRangeMake(0, 5);
	ASSERT_TRUE(MCStringFormat(&t_string, "%*@", &t_range, kTestString));
	ASSERT_STREQ(MCStringGetCString(*t_string), "hello");
}

TEST(string, format_null_valueref)
//
// Checks that a nullptr valueref maps to (null) [ Bug 19866 ]
//
{	MCAutoStringRef t_string;

	ASSERT_TRUE(MCStringFormat(&t_string, "%@", nullptr));
	ASSERT_STREQ(MCStringGetCString(*t_string), "(null)");
}

TEST(string, format_everything)
//
// Checks formatting with lots of different options
//
{
	MCAutoStringRef t_string;
	MCStringRef kTestString = MCSTR("hello, world!");

	MCRange t_range1 = MCRangeMake(0, 5);
	MCRange t_range2 = MCRangeMake(12, 1);

	ASSERT_TRUE(MCStringFormat(&t_string, "Test: %*@%s%*@ %u%g %i%i%i %.3f", &t_range1, kTestString,
		"?", &t_range2, kTestString, 4, 2.0, 0, 1, 2, 0.007));
	ASSERT_STREQ(MCStringGetCString(*t_string), "Test: hello?! 42 012 0.007");
}

static void check_bidi_of_surrogate_range(int p_lower, int p_upper)
{
    int t_size = p_upper - p_lower;

		MCAutoArray<unichar_t> t_pua_chars;
		ASSERT_TRUE(t_pua_chars.Resize(t_size * 2));
    for(int i = 0; i < t_size; i++)
    {
        MCUnicodeCodepointToSurrogates(i + p_lower,
                                       t_pua_chars[i*2], t_pua_chars[i*2 + 1]);
    }

		MCAutoArray<uint8_t> t_props;
		ASSERT_TRUE(t_props.Resize(t_size));
    MCUnicodeGetProperty(t_pua_chars.Ptr(), t_size, kMCUnicodePropertyBidiClass, kMCUnicodePropertyTypeUint8, t_props.Ptr());

    for(int i = 0; i < t_size; i++)
    {
            ASSERT_TRUE(t_props[i] == kMCUnicodeDirectionLeftToRight);
    }
}

TEST(string, surrogate_unicode_props)
//
// Checks that MCUnicodeGetProperty correctly deals with surrogates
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
// MCStringSetIsNotNumeric marks only an immutable string, and the mark goes
// with any change to the string's contents (HyperXTalk pull request #628).
//
{
    MCAutoStringRef t_string;
    ASSERT_TRUE(MCStringCreateWithCString("apple", &t_string));
    ASSERT_FALSE(MCStringIsNotNumeric(*t_string));
    ASSERT_TRUE(MCStringSetIsNotNumeric(*t_string));
    ASSERT_TRUE(MCStringIsNotNumeric(*t_string));

    // A mutable string cannot be marked.
    MCAutoStringRef t_mutable;
    ASSERT_TRUE(MCStringCreateMutable(0, &t_mutable));
    ASSERT_TRUE(MCStringAppend(*t_mutable, *t_string));
    ASSERT_FALSE(MCStringSetIsNotNumeric(*t_mutable));
    ASSERT_FALSE(MCStringIsNotNumeric(*t_mutable));
}

// Make an immutable string with one reference, give it a number or the
// not-numeric mark, turn it mutable in place (as MCStringMutableCopyAndRelease
// does when it holds the only reference), change it with p_change and make it
// immutable again.
template<typename Change>
static MCStringRef change_in_place(const char *p_text, bool p_numeric, double p_number, Change p_change)
{
    MCStringRef t_string = nullptr;
    EXPECT_TRUE(MCStringCreateWithCString(p_text, t_string));
    if (p_numeric)
        EXPECT_TRUE(MCStringSetNumericValue(t_string, p_number));
    else
        EXPECT_TRUE(MCStringSetIsNotNumeric(t_string));

    MCStringRef t_mutable = nullptr;
    EXPECT_TRUE(MCStringMutableCopyAndRelease(t_string, t_mutable));
    // The same string, now mutable: this is the case the flags survive.
    EXPECT_EQ(t_mutable, t_string);
    p_change(t_mutable);

    MCStringRef t_immutable = nullptr;
    EXPECT_TRUE(MCStringCopyAndRelease(t_mutable, t_immutable));
    return t_immutable;
}

TEST(string, number_forgotten_after_substring)
//
// A string whose number was known, then cut down in place by
// MCStringSubstring, must not give the old number back.
//
{
    MCStringRef t_string = change_in_place("123x", true, 123, [](MCStringRef s) {
        ASSERT_TRUE(MCStringSubstring(s, MCRangeMake(3, 1)));
    });
    double t_number;
    EXPECT_FALSE(MCStringGetNumericValue(t_string, t_number));
    EXPECT_FALSE(MCStringIsNotNumeric(t_string));
    EXPECT_TRUE(MCStringIsEqualToCString(t_string, "x", kMCStringOptionCompareExact));
    MCValueRelease(t_string);

    t_string = change_in_place("12abc", false, 0, [](MCStringRef s) {
        ASSERT_TRUE(MCStringSubstring(s, MCRangeMake(0, 2)));
    });
    EXPECT_FALSE(MCStringIsNotNumeric(t_string));
    EXPECT_TRUE(MCStringIsEqualToCString(t_string, "12", kMCStringOptionCompareExact));
    MCValueRelease(t_string);
}

TEST(string, number_forgotten_after_find_and_replace_char)
//
// The same for MCStringFindAndReplaceChar (which hands a native string to
// its native form).
//
{
    MCStringRef t_string = change_in_place("1x", false, 0, [](MCStringRef s) {
        ASSERT_TRUE(MCStringFindAndReplaceChar(s, (codepoint_t)'x', (codepoint_t)'2', kMCStringOptionCompareExact));
    });
    EXPECT_FALSE(MCStringIsNotNumeric(t_string));
    EXPECT_TRUE(MCStringIsEqualToCString(t_string, "12", kMCStringOptionCompareExact));
    MCValueRelease(t_string);

    t_string = change_in_place("15", true, 15, [](MCStringRef s) {
        ASSERT_TRUE(MCStringFindAndReplaceChar(s, (codepoint_t)'5', (codepoint_t)'6', kMCStringOptionCompareExact));
    });
    double t_number;
    EXPECT_FALSE(MCStringGetNumericValue(t_string, t_number));
    EXPECT_TRUE(MCStringIsEqualToCString(t_string, "16", kMCStringOptionCompareExact));
    MCValueRelease(t_string);
}

TEST(string, number_forgotten_after_append)
//
// And for a change that goes through __MCStringChanged.
//
{
    MCStringRef t_string = change_in_place("abc", false, 0, [](MCStringRef s) {
        ASSERT_TRUE(MCStringAppendNativeChars(s, (const char_t *)"1", 1));
    });
    EXPECT_FALSE(MCStringIsNotNumeric(t_string));
    MCValueRelease(t_string);
}

TEST(string, whitespace_below_0x100_matches_icu)
//
// MCUnicodeIsWhitespace answers for the code points below U+0100 itself
// (HyperXTalk pull request #628); it must agree with ICU's White_Space
// property, which it asks for every other code point.
//
{
    for (codepoint_t i = 0; i < 0x100; i++)
        EXPECT_EQ(MCUnicodeIsWhitespace(i), !!u_hasBinaryProperty(i, UCHAR_WHITE_SPACE)) << "U+" << std::hex << i;
}

// The native character set's "e acute" (U+00E9), whichever set it is.
static char_t native_e_acute()
{
    const unichar_t t_char = 0x00E9;
    MCAutoStringRef t_string;
    if (!MCStringCreateWithChars(&t_char, 1, &t_string) || !MCStringIsNative(*t_string))
        return 0;
    return MCStringGetNativeCharAtIndex(*t_string, 0);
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
    MCAutoStringRef t_string;
    ASSERT_TRUE(MCStringCreateWithChars(t_decomposed, sizeof(t_decomposed) / sizeof(t_decomposed[0]), &t_string));

    uindex_t t_length = 0;
    const char_t *t_native = MCStringGetNativeCharPtrAndLength(*t_string, t_length);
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
    MCAutoStringRef t_string;
    ASSERT_TRUE(MCStringCreateWithChars(t_chars, 5, &t_string));

    uindex_t t_length = 0;
    const char_t *t_native = MCStringGetNativeCharPtrAndLength(*t_string, t_length);
    ASSERT_NE(t_native, nullptr);
    ASSERT_EQ(t_length, 3u);
    char_t t_e_acute = native_e_acute();
    EXPECT_EQ(t_native[0], t_e_acute);
    EXPECT_EQ(t_native[1], '?');
    EXPECT_EQ(t_native[2], 'x');
}

TEST(string, map_codepoint_indices_after_surrogate_pair)
//
// Codepoint ranges count codepoints all the way: the walk used to stop by
// code units, so a range after a surrogate pair came out short or empty.
//
{
    // "a", U+1F600, "b", U+1F601, "c"
    const unichar_t t_chars[] = {'a', 0xD83D, 0xDE00, 'b', 0xD83D, 0xDE01, 'c'};
    MCAutoStringRef t_string;
    ASSERT_TRUE(MCStringCreateWithChars(t_chars, 7, &t_string));

    const uindex_t t_expected[][2] = {{0, 1}, {1, 2}, {3, 1}, {4, 2}, {6, 1}, {7, 0}};
    for (uindex_t i = 0; i < 6; i++)
    {
        MCRange t_units;
        ASSERT_TRUE(MCStringMapCodepointIndices(*t_string, MCRangeMake(i, 1), t_units));
        EXPECT_EQ(t_units.offset, t_expected[i][0]) << "codepoint " << i + 1;
        EXPECT_EQ(t_units.length, t_expected[i][1]) << "codepoint " << i + 1;
    }

    MCRange t_units;
    ASSERT_TRUE(MCStringMapCodepointIndices(*t_string, MCRangeMake(1, 3), t_units));
    EXPECT_EQ(t_units.offset, 1u);
    EXPECT_EQ(t_units.length, 5u);
    ASSERT_TRUE(MCStringMapCodepointIndices(*t_string, MCRangeMake(0, UINDEX_MAX), t_units));
    EXPECT_EQ(t_units.offset, 0u);
    EXPECT_EQ(t_units.length, 7u);

    // and back
    MCRange t_codepoints;
    ASSERT_TRUE(MCStringUnmapCodepointIndices(*t_string, MCRangeMake(3, 3), t_codepoints));
    EXPECT_EQ(t_codepoints.offset, 2u);
    EXPECT_EQ(t_codepoints.length, 2u);
}

TEST(string, find_one_ascii_char_in_unicode_text)
//
// The search for one character below 0x41 in a UTF-16 string (the line,
// item and column delimiters) scans its code units (from HyperXTalk pull
// request #645). It finds what MCUnicodeFind, the search it replaces, finds:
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

        MCAutoStringRef t_string;
        ASSERT_TRUE(MCStringCreateWithChars(t_chars, t_length, &t_string));
        ASSERT_FALSE(MCStringIsNative(*t_string));

        t_seed = t_seed * 1103515245 + 12345;
        uindex_t t_start = (t_seed >> 16) % t_length;
        t_seed = t_seed * 1103515245 + 12345;
        uindex_t t_count = (t_seed >> 16) % (t_length - t_start + 1);
        MCRange t_ranges[] = {MCRangeMake(0, t_length), MCRangeMake(t_start, t_count)};

        for (codepoint_t t_needle_char : t_needles)
        {
            unichar_t t_needle_unit = (unichar_t)t_needle_char;
            MCAutoStringRef t_needle;
            ASSERT_TRUE(MCStringCreateWithChars(&t_needle_unit, 1, &t_needle));

            for (const MCRange &t_range : t_ranges)
            {
                for (MCStringOptions t_options : {kMCStringOptionCompareExact, kMCStringOptionCompareCaseless})
                {
                    MCRange t_expected = MCRangeMake(0, 0);
                    bool t_expected_found = MCUnicodeFind(t_chars + t_range.offset, t_range.length, false,
                                                          &t_needle_unit, 1, false,
                                                          kMCUnicodeCompareOptionExact, t_expected);
                    if (t_expected_found)
                        t_expected.offset += t_range.offset;

                    MCRange t_found = MCRangeMake(0, 0);
                    bool t_did_find = MCStringFind(*t_string, t_range, *t_needle, t_options, &t_found);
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
                    EXPECT_EQ(MCStringFind(*t_string, t_range, *t_needle, t_options, nil), t_expected_found);
                }
            }
        }
    }
}

TEST(string, lines_of_unicode_text_by_their_delimiter)
//
// The searches the fast path serves, through MCStringDelimitedOffset and
// MCStringFind as the engine's chunks use them.
//
{
    // "a,b☺\nć,d\n\n😀,e" (the smiley keeps it UTF-16)
    const unichar_t t_chars[] = {'a', ',', 'b', 0x263A, '\n', 'c', 0x0301, ',', 'd', '\n', '\n',
                                 0xD83D, 0xDE00, ',', 'e'};
    const uindex_t t_length = sizeof(t_chars) / sizeof(t_chars[0]);
    MCAutoStringRef t_string;
    ASSERT_TRUE(MCStringCreateWithChars(t_chars, t_length, &t_string));
    ASSERT_FALSE(MCStringIsNative(*t_string));

    MCRange t_found;
    ASSERT_TRUE(MCStringFind(*t_string, MCRangeMake(0, t_length), kMCLineEndString,
                             kMCStringOptionCompareExact, &t_found));
    EXPECT_EQ(t_found.offset, 4u);
    EXPECT_EQ(t_found.length, 1u);
    ASSERT_TRUE(MCStringFind(*t_string, MCRangeMake(5, t_length - 5), kMCLineEndString,
                             kMCStringOptionCompareExact, &t_found));
    EXPECT_EQ(t_found.offset, 9u);
    ASSERT_TRUE(MCStringFind(*t_string, MCRangeMake(10, t_length - 10), kMCLineEndString,
                             kMCStringOptionCompareExact, &t_found));
    EXPECT_EQ(t_found.offset, 10u);
    EXPECT_FALSE(MCStringFind(*t_string, MCRangeMake(11, t_length - 11), kMCLineEndString,
                              kMCStringOptionCompareExact, &t_found));
    // a comma after a combining mark is still a comma
    ASSERT_TRUE(MCStringFind(*t_string, MCRangeMake(5, t_length - 5), kMCCommaString,
                             kMCStringOptionCompareCaseless, &t_found));
    EXPECT_EQ(t_found.offset, 7u);
    // a comma after a surrogate pair
    ASSERT_TRUE(MCStringFind(*t_string, MCRangeMake(11, t_length - 11), kMCCommaString,
                             kMCStringOptionCompareCaseless, &t_found));
    EXPECT_EQ(t_found.offset, 13u);

    // the third line ("") and its delimiter, found through the delimited offset
    uindex_t t_index;
    MCRange t_line, t_before, t_after;
    ASSERT_TRUE(MCStringDelimitedOffset(*t_string, MCRangeMake(0, t_length), kMCCommaString,
                                        kMCLineEndString, 0, kMCStringOptionCompareExact,
                                        t_index, &t_line, &t_before, &t_after));
    EXPECT_EQ(t_index, 0u);
    EXPECT_EQ(t_line.offset, 1u);
}

#if defined(__LINUX__)
// File names that are no text in the system's encoding (UTF-8, where there is
// no locale too): each byte that is none becomes U+FFFD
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
        MCAutoStringRef t_string, t_expected;
        ASSERT_TRUE(MCStringCreateWithSysStringLossy(t_names[i].bytes, &t_string)) << i;
        ASSERT_TRUE(MCStringCreateWithBytes((const byte_t *)t_names[i].utf8, strlen(t_names[i].utf8),
                                            kMCStringEncodingUTF8, false, &t_expected));
        EXPECT_TRUE(MCStringIsEqualTo(*t_string, *t_expected, kMCStringOptionCompareExact)) << i;
    }
}
#endif
