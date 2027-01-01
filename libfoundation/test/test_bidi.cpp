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

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-bidi.h"
#include "foundation-unicode.h"

#include "foundation-private.h"

#include <unicode/ubidi.h>

#include <chrono>
#include <random>
#include <string>
#include <vector>

// The parts of a text in the order in which they are seen: each one's text, with
// "<" before it where it goes from right to left. Hebrew's letters are written as
// capitals here.
static std::string seen(const std::string& p_text, uint8_t p_base_level)
{
	std::vector<unichar_t> t_chars;
	for (char t_char : p_text)
		t_chars.push_back(t_char >= 'A' && t_char <= 'Z' ? unichar_t(0x05D0 + (t_char - 'A')) : unichar_t(t_char));

	OXTAutoStringRef t_string;
	EXPECT_TRUE(OXTStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));

	OXTAutoArray<OXTBidiRun> t_runs;
	EXPECT_TRUE(OXTBidiGetVisualRuns(*t_string, p_base_level, t_runs.PtrRef(), t_runs.SizeRef()));

	std::string t_seen;
	for (uindex_t i = 0; i < t_runs.Size(); i++)
	{
		if (i > 0)
			t_seen += "|";
		if (t_runs[i].level & 1)
			t_seen += "<";
		t_seen += p_text.substr(t_runs[i].range.offset, t_runs[i].range.length);
	}
	return t_seen;
}

TEST(bidi, visual_runs)
{
	EXPECT_EQ(seen("", 0), "");
	EXPECT_EQ(seen("save 123", 0), "save 123");
	EXPECT_EQ(seen("ABC DEF", 1), "<ABC DEF");

	// a number at the end of a Hebrew text, at its start and in it
	EXPECT_EQ(seen("ABC 123", 1), "123|<ABC ");
	EXPECT_EQ(seen("123 ABC", 1), "< ABC|123");
	EXPECT_EQ(seen("ABC 123 DEF", 1), "< DEF|123|<ABC ");

	// a Hebrew word in an English text, and two with a number between them
	EXPECT_EQ(seen("save ABC now", 0), "save |<ABC| now");
	EXPECT_EQ(seen("save ABC 123 DEF now", 0), "save |< DEF|123|<ABC | now");

	// an English word in a Hebrew text, with a number
	EXPECT_EQ(seen("ABC lines DEF", 1), "< DEF|lines|<ABC ");
	EXPECT_EQ(seen("ABC line 12 DEF", 1), "< DEF|line 12|<ABC ");
}

// Where each character is seen, by ICU's rule L2 from the same levels
TEST(bidi, visual_runs_are_in_the_order_of_icu)
{
	// letters of both directions, digits of both kinds, what stands between them,
	// and what begins and ends a part of another direction
	static const unichar_t kChars[] = {
		'a', 'b', ' ', '1', '2', '.', '(', ')', '-',
		0x05D0, 0x05D1, 0x0627, 0x0628, 0x0661, 0x0662,
		kOXTBidiLRE, kOXTBidiRLE, kOXTBidiLRO, kOXTBidiRLO, kOXTBidiPDF,
		kOXTBidiLRI, kOXTBidiRLI, kOXTBidiFSI, kOXTBidiPDI, kOXTBidiLRM, kOXTBidiRLM,
	};

	std::minstd_rand t_random(1);
	for (int t_try = 0; t_try < 2000; t_try++)
	{
		std::vector<unichar_t> t_chars(1 + t_random() % 24);
		for (unichar_t& t_char : t_chars)
			t_char = kChars[t_random() % (sizeof(kChars) / sizeof(kChars[0]))];

		OXTAutoStringRef t_string;
		ASSERT_TRUE(OXTStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));

		uint8_t t_base = uint8_t(t_try & 1);
		OXTAutoArray<uint8_t> t_levels;
		ASSERT_TRUE(OXTBidiResolveTextDirection(*t_string, t_base, t_levels.PtrRef(), t_levels.SizeRef()));
		ASSERT_EQ(t_levels.Size(), t_chars.size());

		std::vector<int32_t> t_theirs(t_chars.size());
		ubidi_reorderVisual(t_levels.Ptr(), int32_t(t_chars.size()), t_theirs.data());

		OXTAutoArray<OXTBidiRun> t_runs;
		ASSERT_TRUE(OXTBidiGetVisualRuns(*t_string, t_base, t_runs.PtrRef(), t_runs.SizeRef()));
		std::vector<int32_t> t_ours;
		for (uindex_t i = 0; i < t_runs.Size(); i++)
			for (uindex_t j = 0; j < t_runs[i].range.length; j++)
				t_ours.push_back(int32_t(t_runs[i].range.offset + ((t_runs[i].level & 1) ? t_runs[i].range.length - 1 - j : j)));

		ASSERT_EQ(t_ours, t_theirs) << "text " << t_try;
	}
}

// The level of each character, for text in a paragraph with this level
static std::vector<int> levels(const std::vector<unichar_t>& p_chars, uint8_t p_base_level)
{
	OXTAutoStringRef t_string;
	EXPECT_TRUE(OXTStringCreateWithChars(p_chars.data(), uindex_t(p_chars.size()), &t_string));

	OXTAutoArray<uint8_t> t_levels;
	EXPECT_TRUE(OXTBidiResolveTextDirection(*t_string, p_base_level, t_levels.PtrRef(), t_levels.SizeRef()));
	EXPECT_EQ(t_levels.Size(), p_chars.size());
	return std::vector<int>(t_levels.Ptr(), t_levels.Ptr() + t_levels.Size());
}

// A text in which nothing goes from right to left is all at level 0, and there is a short
// way to say so. The long way has to say the same: it is taken when a letter of Hebrew
// comes at the end, behind a Latin one that keeps it from changing what stands before
TEST(bidi, one_way_is_level_zero)
{
	// letters, digits, what stands between them, spaces, a tab, the ends of lines and
	// paragraphs, brackets, marks, and what has no width ...
	static const unichar_t kLatin[] = {
		'a', 'Z', ' ', '1', '2', '.', ',', ':', '+', '-', '$', '%', '#', '(', ')', '[', ']', '<', '"', '\t', 0x0B, '\n', '\r',
		0x01, 0x1C, 0x1F, 0x7F, 0x85, 0xA0, 0xAB, 0xAD, 0xB2, 0xE9, 0x0301, 0x0391, 0x0416, 0x0531, 0x058F,
	};
	// ... and of other scripts (Devanagari, Ethiopic with its mark, Han, a zero width
	// space and a joiner, a bracket of Han, an emoji in two parts)
	static const unichar_t kOthers[] = {
		'a', '1', ' ', '(', ')', 0x0915, 0x094D, 0x0966, 0x1208, 0x1361, 0x4E00, 0x3001, 0x3008, 0x3009,
		0x200B, 0x200D, 0x2028, 0x20AC, 0xFF11, 0xD83D, 0xDE00,
	};

	std::minstd_rand t_random(1);
	for (int t_try = 0; t_try < 4000; t_try++)
	{
		const unichar_t *t_from = (t_try & 1) ? kOthers : kLatin;
		size_t t_count = (t_try & 1) ? sizeof(kOthers) / sizeof(kOthers[0]) : sizeof(kLatin) / sizeof(kLatin[0]);

		std::vector<unichar_t> t_chars(1 + t_random() % 24);
		for (unichar_t& t_char : t_chars)
			t_char = t_from[t_random() % t_count];

		std::vector<int> t_zeros(t_chars.size(), 0);
		ASSERT_EQ(levels(t_chars, 0), t_zeros) << "text " << t_try;

		t_chars.push_back('x');
		t_chars.push_back(0x05D0);
		std::vector<int> t_long_way = levels(t_chars, 0);
		ASSERT_EQ(t_long_way.back(), 1);
		t_long_way.resize(t_zeros.size());
		ASSERT_EQ(t_long_way, t_zeros) << "text " << t_try;
	}

	EXPECT_EQ(levels({}, 0), std::vector<int>());

	// every character before Hebrew's first, one by one
	for (unichar_t c = 1; c < 0x0590; c++)
		ASSERT_EQ(levels({'1', c, '2', 'x', 0x05D0}, 0), (std::vector<int>{0, 0, 0, 0, 1})) << "U+" << std::hex << c;
}

// What is not to take the short way: each of these makes a level of its own, for itself
// or for what comes after it
TEST(bidi, each_way_has_its_level)
{
	EXPECT_EQ(levels({'a', 0x05D0, 'b'}, 0), (std::vector<int>{0, 1, 0}));
	EXPECT_EQ(levels({'a', 0x0628, 'b'}, 0), (std::vector<int>{0, 1, 0}));
	EXPECT_EQ(levels({'a', 0x0661, 'b'}, 0), (std::vector<int>{0, 2, 0}));
	// (a letter of Adlam, in two parts)
	EXPECT_EQ(levels({'a', 0xD83A, 0xDD00, 'b'}, 0)[1], 1);
	EXPECT_EQ(levels({'a', kOXTBidiRLM, '.', kOXTBidiRLM}, 0), (std::vector<int>{0, 1, 1, 1}));

	static const unichar_t kBeginnings[] = {kOXTBidiLRE, kOXTBidiRLE, kOXTBidiLRO, kOXTBidiLRI, kOXTBidiRLI, kOXTBidiFSI};
	for (unichar_t t_beginning : kBeginnings)
		EXPECT_EQ(levels({'a', t_beginning, 'b'}, 0)[2], 2) << "U+" << std::hex << t_beginning;
	EXPECT_EQ(levels({'a', kOXTBidiRLO, 'b'}, 0)[2], 1);

	// in a paragraph from right to left, letters and digits of Latin are at level 2
	EXPECT_EQ(levels({'a', ' ', '1', '.'}, 1), (std::vector<int>{2, 2, 2, 1}));
}

// Native characters go from left to right, or the way of what is around them: in a text that has no
// others and goes from left to right, each is at level 0. So it is with a letter of Hebrew behind them.
TEST(bidi, native_characters_go_from_left_to_right)
{
	std::minstd_rand t_random(2);
	for (int t_try = 0; t_try < 1000; t_try++)
	{
		std::vector<unichar_t> t_chars(1 + t_random() % 40);
		for (unichar_t& t_char : t_chars)
			t_char = OXTUnicodeCharMapFromNative(char_t(t_random() % 256));
		const std::vector<int> t_zeros(t_chars.size(), 0);
		ASSERT_EQ(t_zeros, levels(t_chars, 0)) << "text " << t_try;

		std::vector<unichar_t> t_longer(t_chars);
		t_longer.push_back('x');
		t_longer.push_back(0x05D0);
		std::vector<int> t_levels(levels(t_longer, 0));
		t_levels.resize(t_zeros.size());
		ASSERT_EQ(t_zeros, t_levels) << "text " << t_try;
	}
	EXPECT_EQ(std::vector<int>(), levels({}, 0));

	// (In a text that starts from right to left they don't)
	EXPECT_EQ(std::vector<int>({1, 2, 2, 1}), levels({' ', 'a', '1', '.'}, 1));
}

// An isolate takes no part in what is around it, and what is around it goes on behind it
TEST(bidi, text_around_an_isolate_is_one)
{
	const unichar_t A = 0x05D0, LRI = kOXTBidiLRI, RLI = kOXTBidiRLI, FSI = kOXTBidiFSI, PDI = kOXTBidiPDI;
	EXPECT_EQ(std::vector<int>({0, 0, 1, 0, 0}), levels({'a', RLI, A, PDI, 'b'}, 0));
	EXPECT_EQ(std::vector<int>({1, 1, 2, 1, 1}), levels({A, LRI, 'a', PDI, A}, 0));
	// (a number behind the isolate belongs to the letter before it)
	EXPECT_EQ(std::vector<int>({1, 1, 2, 1, 2}), levels({A, LRI, 'a', PDI, '1'}, 0));
	EXPECT_EQ(std::vector<int>({1, 1, 2, 2, 3, 2, 1, 1}), levels({A, LRI, 'a', RLI, A, PDI, PDI, A}, 1));
	EXPECT_EQ(std::vector<int>({0, 0, 1, 0, 1}), levels({'a', FSI, A, PDI, A}, 0));
}

// The first letter of a text that is joined to those beside it, or 0
static codepoint_t joining(const std::vector<unichar_t>& p_chars)
{
	codepoint_t t_letter = 0;
	return OXTUnicodeFindJoiningLetter(p_chars.data(), uindex_t(p_chars.size()), t_letter) ? t_letter : 0;
}

TEST(bidi, joining_letters)
{
	// none in Latin, Hebrew and Chinese, nor in Arabic's digits and marks
	EXPECT_EQ(joining({}), 0U);
	EXPECT_EQ(joining({'a', 'b', ' ', '1'}), 0U);
	EXPECT_EQ(joining({0x05D0, 0x05D1}), 0U);
	EXPECT_EQ(joining({0x4E2D, 0x6587}), 0U);
	EXPECT_EQ(joining({0x0661, 0x060C, 0x064E}), 0U);
	EXPECT_EQ(joining({0x200D}), 0U);

	// to both sides (beh), and to the one before only (alef)
	EXPECT_EQ(joining({0x0628}), 0x0628U);
	EXPECT_EQ(joining({'a', ' ', 0x0627, 0x0628}), 0x0627U);
	EXPECT_EQ(joining({0x200D, 0x064E, 0x0628}), 0x0628U);

	// hamza is joined to none
	EXPECT_EQ(joining({0x0621}), 0U);
	EXPECT_EQ(joining({0x0621, 0x0644}), 0x0644U);

	// Syriac, Mongolian, and Adlam, which has two units to a letter
	EXPECT_EQ(joining({0x0712}), 0x0712U);
	EXPECT_EQ(joining({0x1820}), 0x1820U);
	EXPECT_EQ(joining({0xD83A, 0xDD00}), 0x1E900U);
	// half a letter is none
	EXPECT_EQ(joining({0xD83A}), 0U);
	EXPECT_EQ(joining({0xD83A, 0x0628}), 0x0628U);
}

// The direction of numbers and of what stands between them goes by the last
// letter before them (rules W2 and W7), which ICU finds its own way
TEST(bidi, levels_of_numbers_are_those_of_icu)
{
	static const unichar_t kChars[] = {
		'a', 0x05D0, 0x0627, '1', '2', 0x0661, ',', '+', '$', '!', ' ',
	};

	UErrorCode t_error = U_ZERO_ERROR;
	UBiDi *t_bidi = ubidi_openSized(0, 0, &t_error);
	ASSERT_TRUE(U_SUCCESS(t_error));

	int t_compared = 0;
	std::minstd_rand t_random(1);
	for (int t_try = 0; t_try < 5000; t_try++)
	{
		// few kinds of characters give long ways between two letters
		size_t t_kinds = 1 + t_random() % (sizeof(kChars) / sizeof(kChars[0]));
		std::vector<unichar_t> t_chars(1 + t_random() % 40);
		for (unichar_t& t_char : t_chars)
			t_char = kChars[(t_try + t_random() % t_kinds) % (sizeof(kChars) / sizeof(kChars[0]))];
		// (spaces at the end of a line have a rule of their own there, L1)
		t_chars.push_back('a');

		OXTAutoStringRef t_string;
		ASSERT_TRUE(OXTStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));

		uint8_t t_base = uint8_t(t_random() % 2);
		OXTAutoArray<uint8_t> t_levels;
		ASSERT_TRUE(OXTBidiResolveTextDirection(*t_string, t_base, t_levels.PtrRef(), t_levels.SizeRef()));

		ubidi_setPara(t_bidi, reinterpret_cast<const UChar *>(t_chars.data()), int32_t(t_chars.size()), t_base, nullptr, &t_error);
		const UBiDiLevel *t_theirs = ubidi_getLevels(t_bidi, &t_error);
		ASSERT_TRUE(U_SUCCESS(t_error));

		// (ICU leaves the rules out where all of the text goes one way: then
		// its level is the paragraph's)
		if (ubidi_getDirection(t_bidi) != UBIDI_MIXED)
			continue;
		t_compared++;

		ASSERT_EQ(std::vector<int>(t_levels.Ptr(), t_levels.Ptr() + t_levels.Size()),
		          std::vector<int>(t_theirs, t_theirs + t_chars.size())) << "text " << t_try;
	}
	EXPECT_GT(t_compared, 2000);
	ubidi_close(t_bidi);
}

// A text with no letter in it, and one of characters that are passed over. The
// way back to the last letter was gone for each digit: these took half a minute.
TEST(bidi, a_long_text_without_a_letter)
{
	for (unichar_t t_char : {unichar_t('1'), unichar_t(0x00AD)})
	{
		std::vector<unichar_t> t_chars(200000, t_char);
		OXTAutoStringRef t_string;
		ASSERT_TRUE(OXTStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));

		for (uint8_t t_base : {uint8_t(0), uint8_t(1)})
		{
			OXTAutoArray<uint8_t> t_levels;
			auto t_start = std::chrono::steady_clock::now();
			ASSERT_TRUE(OXTBidiResolveTextDirection(*t_string, t_base, t_levels.PtrRef(), t_levels.SizeRef()));
			EXPECT_LT(std::chrono::steady_clock::now() - t_start, std::chrono::seconds(5));

			// a number in a text from right to left goes from left to right
			uint8_t t_level = t_base == 0 ? 0 : t_char == '1' ? 2 : 1;
			EXPECT_EQ(t_levels[0], t_level);
			EXPECT_EQ(t_levels[t_levels.Size() - 1], t_level);
		}
	}
}
