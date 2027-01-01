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

// OXT-Beyond: patches from one file to another (bsdiff.h). The development
// engine makes them, for an installer, and the installer's engine applies them.

#include "gtest/gtest.h"

#include "prefix.h"

#include "bsdiff.h"

#include <string>

#if defined(MODE_DEVELOPMENT) || defined(MODE_INSTALLER)

namespace
{

// A number as a stream has it
std::string number(int32_t p_value)
{
	uint32_t t_bits = (uint32_t)p_value;
	return std::string{ (char)(t_bits >> 24), (char)(t_bits >> 16), (char)(t_bits >> 8), (char)t_bits };
}

class Input: public OXTBsDiffInputStream
{
public:
	// (p_has_size: whether it says how long it is)
	explicit Input(const std::string& p_text, bool p_has_size = true)
		: m_text(p_text), m_has_size(p_has_size)
	{
	}

	bool Measure(uint32_t& r_size) override
	{
		if (!m_has_size)
			return false;
		r_size = m_claimed != 0 ? m_claimed : (uint32_t)m_text.size();
		return true;
	}

	bool ReadBytes(void *r_buffer, uint32_t p_count) override
	{
		if (m_text.size() - m_at < p_count)
			return false;
		m_text.copy((char *)r_buffer, p_count, m_at);
		m_at += p_count;
		return true;
	}

	bool ReadInt32(int32_t& r_value) override
	{
		uint8_t t_bytes[4];
		if (!ReadBytes(t_bytes, 4))
			return false;
		r_value = (int32_t)((uint32_t)t_bytes[0] << 24 | t_bytes[1] << 16 | t_bytes[2] << 8 | t_bytes[3]);
		return true;
	}

	// Has it say that it is longer than it is
	void Claim(uint32_t p_size) { m_claimed = p_size; }

private:
	std::string m_text;
	bool m_has_size;
	uint32_t m_claimed = 0;
	size_t m_at = 0;
};

class Output: public OXTBsDiffOutputStream
{
public:
	bool Rewind(void) override
	{
		m_at = 0;
		return true;
	}

	bool WriteBytes(const void *p_buffer, uint32_t p_count) override
	{
		text.replace(m_at, p_count, (const char *)p_buffer, p_count);
		m_at += p_count;
		return true;
	}

	bool WriteInt32(int32_t p_value) override
	{
		return WriteBytes(number(p_value).data(), 4);
	}

	std::string text;

private:
	size_t m_at = 0;
};

#ifdef MODE_INSTALLER

// 4 bytes that are 1 more than those of the old file, 2 of its own, then 3 bytes from the old file's 6th on
std::string patch(void)
{
	return number(24) + number(7) + number(2) + number(9) +
			number(4) + number(2) + number(1) +
			number(3) + number(0) + number(0) +
			std::string("\1\1\1\1\0\0\0", 7) +
			"xy";
}

TEST(bsdiff, a_patch_is_applied)
{
	Input t_patch(patch()), t_old("abcdefgh");
	Output t_new;
	EXPECT_TRUE(OXTBsDiffApply(&t_patch, &t_old, &t_new));
	EXPECT_EQ(t_new.text, "bcdexyfgh");
}

// A patch that ends in its first numbers. The memory for what it holds was never
// asked for, and what the pointers to it had held before was given back.
TEST(bsdiff, a_patch_that_ends_early_is_not)
{
	for (size_t t_length = 0; t_length < 16; t_length += 4)
	{
		Input t_patch(patch().substr(0, t_length)), t_old("abcdefgh");
		Output t_new;
		EXPECT_FALSE(OXTBsDiffApply(&t_patch, &t_old, &t_new)) << t_length;
		EXPECT_EQ(t_new.text, "") << t_length;
	}
	for (size_t t_length = 16; t_length < patch().size(); t_length++)
	{
		Input t_patch(patch().substr(0, t_length)), t_old("abcdefgh");
		Output t_new;
		EXPECT_FALSE(OXTBsDiffApply(&t_patch, &t_old, &t_new)) << t_length;
	}
}

// Each of its numbers in turn, as one that nothing can have so many bytes of
TEST(bsdiff, a_patch_whose_numbers_are_wrong_is_not)
{
	// (The seventh and the tenth are where it goes on in the old file: that can be anywhere)
	for (size_t t_number : { 0, 1, 2, 3, 4, 5, 7, 8 })
		for (int32_t t_value : { -1, -4, INT32_MIN, INT32_MAX })
		{
			std::string t_text = patch();
			t_text.replace(t_number * 4, 4, number(t_value));
			Input t_patch(t_text), t_old("abcdefgh");
			// (so much memory is not asked for in vain)
			if (t_number < 4 && t_value > 0)
				continue;
			Output t_new;
			EXPECT_FALSE(OXTBsDiffApply(&t_patch, &t_old, &t_new)) << t_number << ": " << t_value;
			EXPECT_EQ(t_new.text, "") << t_number << ": " << t_value;
		}
}

TEST(bsdiff, what_is_outside_the_old_file_is_zero)
{
	for (int32_t t_skip : { 100, -100, INT32_MAX, INT32_MIN })
	{
		std::string t_text = patch();
		t_text.replace(6 * 4, 4, number(t_skip));
		Input t_patch(t_text), t_old("abcdefgh");
		Output t_new;
		EXPECT_TRUE(OXTBsDiffApply(&t_patch, &t_old, &t_new)) << t_skip;
		EXPECT_EQ(t_new.text, std::string("bcdexy\0\0\0", 9)) << t_skip;
	}
}

TEST(bsdiff, an_old_file_without_a_size_is_no_base)
{
	Input t_patch(patch()), t_old("abcdefgh", false);
	Output t_new;
	EXPECT_FALSE(OXTBsDiffApply(&t_patch, &t_old, &t_new));
}

#else

// What an installer makes of the old file with a patch
std::string patched(const std::string& p_patch, const std::string& p_old)
{
	Input t_patch(p_patch);
	int32_t t_control_size = 0, t_diff_size = 0, t_extra_size = 0, t_new_size = 0;
	EXPECT_TRUE(t_patch.ReadInt32(t_control_size) && t_patch.ReadInt32(t_diff_size) &&
			t_patch.ReadInt32(t_extra_size) && t_patch.ReadInt32(t_new_size));
	EXPECT_EQ(p_patch.size(), size_t(16 + t_control_size + t_diff_size + t_extra_size));

	std::string t_new;
	size_t t_diff = 16 + t_control_size, t_extra = t_diff + t_diff_size, t_old = 0;
	for (int32_t t_at = 0; t_at < t_control_size; t_at += 12)
	{
		int32_t t_same = 0, t_more = 0, t_skip = 0;
		EXPECT_TRUE(t_patch.ReadInt32(t_same) && t_patch.ReadInt32(t_more) && t_patch.ReadInt32(t_skip));
		for (; t_same > 0; t_same--)
			t_new += char(p_patch.at(t_diff++) + p_old.at(t_old++));
		t_new += p_patch.substr(t_extra, t_more);
		t_extra += t_more;
		t_old += t_skip;
	}
	EXPECT_EQ(t_new.size(), size_t(t_new_size));
	return t_new;
}

TEST(bsdiff, a_patch_makes_the_new_file_of_the_old)
{
	const std::string t_long(3000, 'z');
	static const std::string kPairs[][2] =
	{
		{ "The quick brown fox jumps over the lazy dog.", "The quick brown cat jumps over the lazy dogs." },
		{ "abcdefgh", "" },
		{ "", "abcdefgh" },
		{ "one two three four five six seven eight nine ten", "six seven eight nine ten one two three four five" },
	};
	for (const auto& t_pair : kPairs)
	{
		Input t_old(t_pair[0] + t_long), t_new(t_long + t_pair[1]);
		Output t_patch;
		EXPECT_TRUE(OXTBsDiffBuild(&t_old, &t_new, &t_patch));
		EXPECT_EQ(patched(t_patch.text, t_pair[0] + t_long), t_long + t_pair[1]) << t_pair[1];
	}
}

// Files that cannot be read. The memory for what comes after them was never asked
// for, and what the pointers to it had held before was given back.
TEST(bsdiff, there_is_no_patch_for_a_file_that_cannot_be_read)
{
	for (int t_case = 0; t_case < 4; t_case++)
	{
		Input t_old("abcdefgh", t_case != 0), t_new("abcdxyefgh", t_case != 1);
		if (t_case == 2)
			t_old.Claim(100);
		if (t_case == 3)
			t_new.Claim(100);
		Output t_patch;
		EXPECT_FALSE(OXTBsDiffBuild(&t_old, &t_new, &t_patch)) << t_case;
		EXPECT_EQ(t_patch.text, "") << t_case;
	}
}

#endif

}

#endif
