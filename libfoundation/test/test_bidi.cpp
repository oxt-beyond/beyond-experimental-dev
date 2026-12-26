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

#include <unicode/ubidi.h>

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

	MCAutoStringRef t_string;
	EXPECT_TRUE(MCStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));

	MCAutoArray<MCBidiRun> t_runs;
	EXPECT_TRUE(MCBidiGetVisualRuns(*t_string, p_base_level, t_runs.PtrRef(), t_runs.SizeRef()));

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
		kMCBidiLRE, kMCBidiRLE, kMCBidiLRO, kMCBidiRLO, kMCBidiPDF,
		kMCBidiLRI, kMCBidiRLI, kMCBidiFSI, kMCBidiPDI, kMCBidiLRM, kMCBidiRLM,
	};

	std::minstd_rand t_random(1);
	for (int t_try = 0; t_try < 2000; t_try++)
	{
		std::vector<unichar_t> t_chars(1 + t_random() % 24);
		for (unichar_t& t_char : t_chars)
			t_char = kChars[t_random() % (sizeof(kChars) / sizeof(kChars[0]))];

		MCAutoStringRef t_string;
		ASSERT_TRUE(MCStringCreateWithChars(t_chars.data(), uindex_t(t_chars.size()), &t_string));

		uint8_t t_base = uint8_t(t_try & 1);
		MCAutoArray<uint8_t> t_levels;
		ASSERT_TRUE(MCBidiResolveTextDirection(*t_string, t_base, t_levels.PtrRef(), t_levels.SizeRef()));
		ASSERT_EQ(t_levels.Size(), t_chars.size());

		std::vector<int32_t> t_theirs(t_chars.size());
		ubidi_reorderVisual(t_levels.Ptr(), int32_t(t_chars.size()), t_theirs.data());

		MCAutoArray<MCBidiRun> t_runs;
		ASSERT_TRUE(MCBidiGetVisualRuns(*t_string, t_base, t_runs.PtrRef(), t_runs.SizeRef()));
		std::vector<int32_t> t_ours;
		for (uindex_t i = 0; i < t_runs.Size(); i++)
			for (uindex_t j = 0; j < t_runs[i].range.length; j++)
				t_ours.push_back(int32_t(t_runs[i].range.offset + ((t_runs[i].level & 1) ? t_runs[i].range.length - 1 - j : j)));

		ASSERT_EQ(t_ours, t_theirs) << "text " << t_try;
	}
}
