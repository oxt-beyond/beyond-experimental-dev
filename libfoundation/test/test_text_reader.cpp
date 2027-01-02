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

// Two texts are compared codepoint by codepoint, with the case folded and with the
// characters that join put together, as the script asks for it. OXTTextReader
// reads a text in that way, and it knows a lot of cases that go quickly.
//
// Here the same is done as simply as it can be done, and one step at a time: the
// whole text is read into a list, which says for each codepoint what it comes from.
// Then the reader, and the functions of foundation-unicode.h that compare and
// search with it, have to give what the list gives. The texts are made at random,
// always the same ones. Others are tried with
//
//     OXT_TEXT_READER=FIRST,COUNT test-libFoundation --gtest_filter='text_reader.*'

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-text.h"
#include "foundation-unicode.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

typedef std::basic_string<unichar_t> Text;

////////////////////////////////////////////////////////////////////////////////
// Texts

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

// Characters that do something to each other
const std::vector<unichar_t> kKinds[] =
{
	// Plain ones, and those that mean something in a pattern
	{ 'a', 'b', 'A', 'B', ' ', ',', '\n', '\r', '*', '?', '[', ']', '-', '!' },
	// Accents, and letters that are the same when the case is folded
	{ 'a', 'e', 'E', 0x301, 0x300, 0x327, 0xE9, 0xC9, 0x3A3, 0x3C3, 0x3C2, 'k', 0x212A, 0x17F, 's', 0xB5, 0x3BC, 0xDF, 0x1E9E },
	{ 0x130, 0x131, 'i', 'I', 0x307, 0x345, 0x3B9, 0x399, 0x1FBE, 0x1F80, 0x390, 0x344, 0x308, 0x301, 0x3A9, 0x2126, 0x212B, 0xC5, 'A', 0x30A },
	// Emoji and halves of them
	{ 0xD83D, 0xDE00, 0xDC68, 0x200D, 0xFE0F, 0xD83D, 0xDC69, 'a', 'b', 0x20AC, 0x201C, 0xD83C, 0xDFFB, 0xD800, 0xDC00 },
	// Letters of Korean, Japanese and Hindi
	{ 0x1100, 0x1161, 0x11A8, 0xAC00, 0xAC01, 0x3042, 0x3099, 0x304B, 0x304C, 0x4E00, 0x915, 0x93C, 0x958, 0x9CD },
	// What NFC takes apart: letters of Hebrew and Hindi, an accent, and notes
	{ 0x5E9, 0xFB2A, 0x5C1, 0x5BC, 0xFB2C, 0x5B8, 0x344, 0x308, 0x301, 0x958, 0x915, 0x93C, '*', 'a', 0xFB49, 0xD834, 0xDD5E, 0xDD57, 0xDD65, 0xDD60 },
	// Characters that are none, or that are not seen
	{ 0, 1, 0x7F, 0x80, 0xA0, 0xAD, 0x2028, 0x200B, 0x2000, 0x2001, 0xFFFF, 0xFFFE, 0xF8FF, 0xFB01, 0xF900, 'a', 0x303 },
};

// A text with one byte or two for a character
class Sample
{
public:
	Sample(void) : m_native(false) {}

	Sample(const Text& p_text, bool p_native) : m_native(p_native)
	{
		if (!p_native)
			m_units = p_text;
		else
			for (unichar_t t_char : p_text)
				m_native_chars += char_t(t_char);
	}

	bool native(void) const { return m_native; }

	uindex_t length(void) const
	{
		return uindex_t(m_native ? m_native_chars.size() : m_units.size());
	}

	const void *chars(uindex_t p_from = 0) const
	{
		if (m_native)
			return m_native_chars.data() + p_from;
		return m_units.data() + p_from;
	}

	unichar_t operator [] (uindex_t p_index) const
	{
		return m_native ? unichar_t(OXTUnicodeMapFromNative(m_native_chars[p_index])) : m_units[p_index];
	}

	// The characters as they are kept
	Text kept(void) const
	{
		return m_native ? Text(m_native_chars.begin(), m_native_chars.end()) : m_units;
	}

private:
	bool m_native;
	Text m_units;
	std::basic_string<char_t> m_native_chars;
};

Sample MakeSample(Numbers& p_numbers, uindex_t p_longest)
{
	const std::vector<unichar_t>& t_kind = kKinds[p_numbers.below(sizeof(kKinds) / sizeof(kKinds[0]))];
	bool t_repeats = p_numbers.below(6) == 0;

	Text t_text;
	uindex_t t_length = p_numbers.below(p_longest + 1);
	while (t_text.size() < t_length)
	{
		if (t_repeats && !t_text.empty() && p_numbers.below(12) != 0)
			t_text += t_text.back();
		else
			t_text += t_kind[p_numbers.below(uindex_t(t_kind.size()))];
	}
	return Sample(t_text, p_numbers.below(4) == 0);
}

// Another text that has something in common with the first
Sample MakeOther(Numbers& p_numbers, const Sample& p_sample)
{
	Text t_text = p_sample.kept();
	uindex_t t_length = uindex_t(t_text.size());
	uindex_t t_at = p_numbers.below(t_length + 1);
	switch (p_numbers.below(6))
	{
		case 0:
			return MakeSample(p_numbers, 5);
		case 1:
			// (Not a half of a pair in place of a native character)
			t_text.insert(t_at, 1, unichar_t('a' + p_numbers.below(3)));
			break;
		case 2:
			if (t_at < t_length)
				t_text.erase(t_at, 1);
			break;
		case 3:
			if (t_at < t_length)
				t_text.insert(t_at, 1, t_text[t_at]);
			break;
		default:
			t_text = t_text.substr(t_at, p_numbers.below(7));
	}
	return Sample(t_text, p_sample.native());
}

std::string Show(const Sample& p_sample)
{
	std::string t_shown = p_sample.native() ? "native" : "wide";
	for (uindex_t i = 0; i < p_sample.length(); i++)
	{
		char t_char[8];
		snprintf(t_char, sizeof(t_char), " %X", unsigned(p_sample.kept()[i]));
		t_shown += t_char;
	}
	return t_shown;
}

////////////////////////////////////////////////////////////////////////////////
// A text as it is compared, done simply

// A codepoint, the part of the text that it comes from, and the part that has been
// put together with it
struct Char
{
	codepoint_t codepoint;
	uindex_t start;
	uindex_t finish;
	uindex_t run_start;
	uindex_t run_finish;
};

typedef std::vector<Char> Chars;

// The codepoints of UTF-16 or of native text. (Half a surrogate pair is one too.)
template<typename Units>
Chars ReadCodepoints(const Units& p_units, uindex_t p_from, uindex_t p_to)
{
	Chars t_chars;
	uindex_t t_index = p_from;
	while (t_index < p_to)
	{
		Char t_char = { p_units[t_index], t_index, t_index + 1, 0, 0 };
		if (t_char.finish < p_to &&
		    (t_char.codepoint & 0xFC00) == 0xD800 && (p_units[t_char.finish] & 0xFC00) == 0xDC00)
		{
			t_char.codepoint = 0x10000 + ((t_char.codepoint - 0xD800) << 10) + (p_units[t_char.finish] - 0xDC00);
			t_char.finish++;
		}
		t_chars.push_back(t_char);
		t_index = t_char.finish;
	}
	return t_chars;
}

// The codepoints that one or two become when they are normalised
Chars Normalise(codepoint_t p_first, codepoint_t p_second, bool (*p_form)(const unichar_t *, uindex_t, unichar_t*&, uindex_t&))
{
	unichar_t t_units[2];
	uindex_t t_length = OXTStringCodepointToSurrogates(p_first, t_units);
	Text t_text(t_units, t_length);
	if (p_second != UINT32_MAX)
	{
		t_length = OXTStringCodepointToSurrogates(p_second, t_units);
		t_text.append(t_units, t_length);
	}

	OXTAutoArray<unichar_t> t_normalised;
	EXPECT_TRUE(p_form(t_text.data(), uindex_t(t_text.size()), t_normalised.PtrRef(), t_normalised.SizeRef()));
	return ReadCodepoints(t_normalised, 0, t_normalised.Size());
}

int CombiningClass(const Char& p_char)
{
	return OXTUnicodeGetIntegerProperty(p_char.codepoint, kOXTUnicodePropertyCanonicalCombiningClass);
}

// NFC of a run, as the Unicode standard describes it: take everything apart, put the
// accents in their order, and put together what goes together.
Chars Compose(const Chars& p_run)
{
	Chars t_parts;
	for (const Char& t_char : p_run)
		for (Char t_part : Normalise(t_char.codepoint, UINT32_MAX, OXTUnicodeNormaliseNFD))
		{
			t_part.start = t_char.start;
			t_part.finish = t_char.finish;
			t_parts.push_back(t_part);
		}

	for (size_t t_from = 0, t_to; t_from < t_parts.size(); t_from = t_to)
	{
		t_to = t_from + 1;
		while (t_to < t_parts.size() && CombiningClass(t_parts[t_to]) != 0)
			t_to++;
		std::stable_sort(t_parts.begin() + t_from, t_parts.begin() + t_to,
		                 [](const Char& p_a, const Char& p_b) { return CombiningClass(p_a) < CombiningClass(p_b); });
	}

	Chars t_composed;
	size_t t_starter = SIZE_MAX;
	int t_last_class = -1;
	for (const Char& t_part : t_parts)
	{
		int t_class = CombiningClass(t_part);
		if (t_starter != SIZE_MAX && t_last_class < t_class)
		{
			Char& x_starter = t_composed[t_starter];
			Chars t_pair = Normalise(x_starter.codepoint, t_part.codepoint, OXTUnicodeNormaliseNFC);
			if (t_pair.size() == 1)
			{
				x_starter.codepoint = t_pair[0].codepoint;
				x_starter.start = std::min(x_starter.start, t_part.start);
				x_starter.finish = std::max(x_starter.finish, t_part.finish);
				continue;
			}
		}

		t_composed.push_back(t_part);
		t_last_class = t_class;
		if (t_class == 0)
		{
			t_starter = t_composed.size() - 1;
			t_last_class = -1;
		}
	}
	return t_composed;
}

bool Folds(OXTUnicodeCompareOption p_option)
{
	return p_option == kOXTUnicodeCompareOptionFolded || p_option == kOXTUnicodeCompareOptionCaseless;
}

bool Composes(OXTUnicodeCompareOption p_option)
{
	return p_option == kOXTUnicodeCompareOptionNormalised || p_option == kOXTUnicodeCompareOptionCaseless;
}

codepoint_t Fold(codepoint_t p_codepoint, OXTUnicodeCompareOption p_option)
{
	return Folds(p_option) ? codepoint_t(OXTUnicodeGetCharacterProperty(p_codepoint, kOXTUnicodePropertySimpleCaseFolding)) : p_codepoint;
}

bool IsBase(codepoint_t p_codepoint)
{
	return OXTUnicodeGetBinaryProperty(p_codepoint, kOXTUnicodePropertyGraphemeBase) ||
	       OXTUnicodeGetBinaryProperty(p_codepoint, kOXTUnicodePropertyWhiteSpace);
}

// What the characters from p_from to p_to are when they are compared
Chars Read(const Sample& p_sample, uindex_t p_from, uindex_t p_to, OXTUnicodeCompareOption p_option)
{
	Chars t_chars = ReadCodepoints(p_sample, p_from, p_to);
	for (Char& t_char : t_chars)
		t_char.codepoint = Fold(t_char.codepoint, p_option);

	Chars t_read;
	size_t t_from = 0;
	while (t_from < t_chars.size())
	{
		size_t t_to = t_from + 1;
		Chars t_run(1, t_chars[t_from]);
		if (Composes(p_option) && !p_sample.native())
		{
			while (t_to < t_chars.size() && !IsBase(t_chars[t_to].codepoint))
				t_run.push_back(t_chars[t_to++]);
			t_run = Compose(t_run);
		}

		for (Char t_char : t_run)
		{
			t_char.run_start = t_chars[t_from].start;
			t_char.run_finish = t_chars[t_to - 1].finish;
			t_read.push_back(t_char);
		}
		t_from = t_to;
	}
	return t_read;
}

////////////////////////////////////////////////////////////////////////////////
// The functions of foundation-unicode.h, done simply

typedef std::vector<codepoint_t> Codepoints;

Codepoints GetCodepoints(const Chars& p_chars)
{
	Codepoints t_codepoints;
	for (const Char& t_char : p_chars)
		t_codepoints.push_back(t_char.codepoint);
	return t_codepoints;
}

int Compare(const Codepoints& p_first, const Codepoints& p_second)
{
	return p_first < p_second ? -1 : p_first == p_second ? 0 : 1;
}

// How much of the text has to be taken to have its first p_count codepoints
uindex_t FinishOf(const Chars& p_chars, size_t p_count, uindex_t p_start)
{
	uindex_t t_finish = p_start;
	for (size_t i = 0; i < p_count; i++)
		t_finish = std::max(t_finish, i + 1 == p_chars.size() || p_chars[i + 1].run_start != p_chars[i].run_start ? p_chars[i].run_finish : p_chars[i].finish);
	return t_finish;
}

// The same from the end
uindex_t StartOf(const Chars& p_chars, size_t p_count, uindex_t p_finish)
{
	uindex_t t_start = p_finish;
	for (size_t i = p_chars.size(); i > p_chars.size() - p_count; i--)
		t_start = std::min(t_start, i == 1 || p_chars[i - 2].run_start != p_chars[i - 1].run_start ? p_chars[i - 1].run_start : p_chars[i - 1].start);
	return t_start;
}

// Whether the text from p_from begins with the other one, and what of it that is
bool BeginsWith(const Sample& p_sample, uindex_t p_from, const Sample& p_other, OXTUnicodeCompareOption p_option, uindex_t& r_length)
{
	Chars t_chars = Read(p_sample, p_from, p_sample.length(), p_option);
	Codepoints t_text = GetCodepoints(t_chars);
	Codepoints t_other = GetCodepoints(Read(p_other, 0, p_other.length(), p_option));
	if (t_other.size() > t_text.size() || !std::equal(t_other.begin(), t_other.end(), t_text.begin()))
		return false;
	r_length = FinishOf(t_chars, t_other.size(), p_from) - p_from;
	return true;
}

bool EndsWith(const Sample& p_sample, uindex_t p_to, const Sample& p_other, OXTUnicodeCompareOption p_option, uindex_t& r_length)
{
	Chars t_chars = Read(p_sample, 0, p_to, p_option);
	Codepoints t_text = GetCodepoints(t_chars);
	Codepoints t_other = GetCodepoints(Read(p_other, 0, p_other.length(), p_option));
	if (t_other.size() > t_text.size() || !std::equal(t_other.rbegin(), t_other.rend(), t_text.rbegin()))
		return false;
	r_length = p_to - StartOf(t_chars, t_other.size(), p_to);
	return true;
}

// The first place in the text from which on it begins with the other one
bool Find(const Sample& p_sample, const Sample& p_other, OXTUnicodeCompareOption p_option, OXTRange& r_range)
{
	for (uindex_t i = 0; p_other.length() != 0 && i < p_sample.length(); i++)
		if (BeginsWith(p_sample, i, p_other, p_option, r_range.length))
		{
			r_range.offset = i;
			return true;
		}
	return false;
}

bool FirstIndexOfChar(const Sample& p_sample, codepoint_t p_char, OXTUnicodeCompareOption p_option, uindex_t& r_index)
{
	Chars t_chars = Read(p_sample, 0, p_sample.length(), p_option);
	for (size_t i = 0; i < t_chars.size(); i++)
		if (t_chars[i].codepoint == Fold(p_char, p_option))
		{
			r_index = i == 0 || t_chars[i - 1].run_start != t_chars[i].run_start ? t_chars[i].run_start : t_chars[i].start;
			return true;
		}
	return false;
}

// These look only where the other text's first (or last) codepoint is.
bool FirstIndexOf(const Sample& p_sample, const Sample& p_other, OXTUnicodeCompareOption p_option, uindex_t& r_index)
{
	Chars t_other = Read(p_other, 0, p_other.length(), p_option);
	Chars t_chars = Read(p_sample, 0, p_sample.length(), p_option);

	// (One character that stays what it is may be anywhere.)
	if (!p_sample.native() && p_other.length() == 1 &&
	    t_other.size() == 1 && t_other[0].codepoint == Fold(p_other[0], p_option) &&
	    p_other[0] < (p_other.native() ? 0x80 : 0xD800))
		return FirstIndexOfChar(p_sample, p_other[0], p_option, r_index);

	uindex_t t_ignored;
	for (size_t i = 0; !t_other.empty() && i < t_chars.size(); i++)
		if (t_chars[i].codepoint == t_other[0].codepoint)
		{
			r_index = i == 0 || t_chars[i - 1].run_start != t_chars[i].run_start ? t_chars[i].run_start : t_chars[i].start;
			if (BeginsWith(p_sample, r_index, p_other, p_option, t_ignored))
				return true;
		}
	return false;
}

bool LastIndexOf(const Sample& p_sample, const Sample& p_other, OXTUnicodeCompareOption p_option, uindex_t& r_index)
{
	Chars t_other = Read(p_other, 0, p_other.length(), p_option);
	Chars t_chars = Read(p_sample, 0, p_sample.length(), p_option);
	for (size_t i = t_chars.size(); !t_other.empty() && i > 0; i--)
		if (t_chars[i - 1].codepoint == t_other.back().codepoint)
		{
			uindex_t t_length;
			uindex_t t_finish = i == t_chars.size() || t_chars[i].run_start != t_chars[i - 1].run_start ? t_chars[i - 1].run_finish : t_chars[i - 1].finish;
			if (EndsWith(p_sample, t_finish, p_other, p_option, t_length))
			{
				r_index = t_finish - t_length;
				return true;
			}
		}
	return false;
}

// Whether the brackets that begin at x_index have the codepoint
bool BracketsHave(const Codepoints& p_pattern, size_t& x_index, codepoint_t p_codepoint)
{
	auto at = [&](size_t p_index) { return p_index < p_pattern.size() ? p_pattern[p_index] : 0; };

	size_t t_index = x_index + 1;
	bool t_not = at(t_index) == '!';
	if (t_not)
		t_index++;

	bool t_has = false, t_has_other = false, t_any = false;
	codepoint_t t_from = 0;
	for (; t_index < p_pattern.size(); t_index++)
	{
		codepoint_t t_codepoint = p_pattern[t_index];
		if (t_codepoint == ']' && t_any)
		{
			x_index = t_index;
			return t_not ? t_has_other && !t_has : t_has;
		}

		bool t_is_it;
		if (t_codepoint == '-' && t_any && at(t_index + 1) != ']')
			t_is_it = p_codepoint >= t_from && p_codepoint <= at(t_index + 1);
		else
		{
			t_is_it = p_codepoint == t_codepoint;
			t_from = t_codepoint;
			t_any = true;
		}
		t_has = t_has || t_is_it;
		t_has_other = t_has_other || !t_is_it;
	}
	return false;
}

bool WildcardMatch(const Codepoints& p_text, size_t p_text_index, const Codepoints& p_pattern, size_t p_pattern_index)
{
	size_t i = p_text_index, j = p_pattern_index;
	for (; j < p_pattern.size(); i++, j++)
	{
		if (p_pattern[j] == '*')
		{
			// (Two of them are no more than one.)
			while (j + 1 < p_pattern.size() && p_pattern[j + 1] == '*')
				j++;
			if (j + 1 == p_pattern.size())
				return true;
			for (; i <= p_text.size(); i++)
				if (WildcardMatch(p_text, i, p_pattern, j + 1))
					return true;
			return false;
		}

		if (i == p_text.size())
			return false;
		// (A pattern ends with a NUL character.)
		if (p_pattern[j] == 0)
			return p_text[i] == 0;
		if (p_pattern[j] == '[')
		{
			if (!BracketsHave(p_pattern, j, p_text[i]))
				return false;
		}
		else if (p_pattern[j] != '?' && p_pattern[j] != p_text[i])
			return false;
	}
	return i == p_text.size();
}

////////////////////////////////////////////////////////////////////////////////

// Calls p_test with two texts and an option, for each of many texts
template<typename Test>
void ForSamples(Test p_test)
{
	unsigned long t_first = 0, t_count = 1500;
	if (const char *t_range = getenv("OXT_TEXT_READER"))
	{
		ASSERT_EQ(2, sscanf(t_range, "%lu,%lu", &t_first, &t_count));
	}

	for (unsigned long i = t_first; i < t_first + t_count; i++)
	{
		Numbers t_numbers(i + 1);
		Sample t_sample = MakeSample(t_numbers, i % 4 == 0 ? 40 : 12);
		Sample t_other = MakeOther(t_numbers, t_sample);
		if (i % 5 == 0)
			std::swap(t_sample, t_other);

		for (OXTUnicodeCompareOption t_option : { kOXTUnicodeCompareOptionExact, kOXTUnicodeCompareOptionNormalised, kOXTUnicodeCompareOptionFolded, kOXTUnicodeCompareOptionCaseless })
		{
			SCOPED_TRACE(testing::Message() << "text " << i << ", option " << int(t_option) << ": " << Show(t_sample) << "; the other: " << Show(t_other));
			p_test(t_sample, t_other, t_option, t_numbers);
			if (testing::Test::HasFailure())
				return;
		}
	}
}

// What the reader says where it is, with p_read of the codepoints read
void ExpectPlace(OXTTextReader& p_reader, const Chars& p_chars, size_t p_read, uindex_t p_length, bool p_from_end)
{
	SCOPED_TRACE(testing::Message() << p_read << " codepoints read" << (p_from_end ? " from the end" : ""));
	ASSERT_EQ(p_read < p_chars.size(), p_reader.HasData());
	if (!p_reader.HasData())
	{
		EXPECT_EQ(0u, p_reader.Peek());
		EXPECT_EQ(p_length, p_reader.GetPosition());
		EXPECT_EQ(p_length, p_reader.GetReadLength());
		return;
	}

	size_t t_index = p_from_end ? p_chars.size() - p_read - 1 : p_read;
	const Char& t_char = p_chars[t_index];
	EXPECT_EQ(t_char.codepoint, p_reader.Peek());
	if (p_from_end)
	{
		bool t_is_first = t_index + 1 == p_chars.size() || p_chars[t_index + 1].run_start != t_char.run_start;
		EXPECT_EQ(p_length - (t_is_first ? t_char.run_finish : t_char.finish), p_reader.GetPosition());
		EXPECT_EQ(p_length - StartOf(p_chars, p_read, p_length), p_reader.GetReadLength());
	}
	else
	{
		bool t_is_first = t_index == 0 || p_chars[t_index - 1].run_start != t_char.run_start;
		EXPECT_EQ(t_is_first ? t_char.run_start : t_char.start, p_reader.GetPosition());
		EXPECT_EQ(FinishOf(p_chars, p_read, 0), p_reader.GetReadLength());
	}
}

TEST(text_reader, reads_a_text_as_it_is_compared)
{
	ForSamples([](const Sample& p_sample, const Sample& p_other, OXTUnicodeCompareOption p_option, Numbers& p_numbers)
	{
		Chars t_chars = Read(p_sample, 0, p_sample.length(), p_option);
		for (bool t_from_end : { false, true })
		{
			OXTTextReader t_reader(p_sample.chars(), p_sample.length(), p_sample.native(), p_option, t_from_end);

			// On the way it goes back to a place where it has been.
			size_t t_place_at = p_numbers.below(uindex_t(t_chars.size() + 1));
			size_t t_back_from = t_place_at + p_numbers.below(uindex_t(t_chars.size() - t_place_at + 1));
			bool t_was_back = false;
			OXTTextReader::Place t_place = t_reader.GetPlace();
			for (size_t t_read = 0; ; t_read++)
			{
				ASSERT_NO_FATAL_FAILURE(ExpectPlace(t_reader, t_chars, t_read, p_sample.length(), t_from_end));
				if (t_read == t_place_at && !t_was_back)
					t_place = t_reader.GetPlace();
				if (t_read == t_back_from && !t_was_back)
				{
					t_was_back = true;
					t_reader.ReturnTo(t_place);
					t_read = t_place_at;
					ASSERT_NO_FATAL_FAILURE(ExpectPlace(t_reader, t_chars, t_read, p_sample.length(), t_from_end));
				}
				if (!t_reader.HasData())
					break;
				t_reader.Advance();
			}
		}
	});
}

// The codepoints from the cursor to the end
Codepoints ReadRest(OXTTextReader& p_reader)
{
	Codepoints t_codepoints;
	while (p_reader.HasData())
	{
		t_codepoints.push_back(p_reader.Peek());
		p_reader.Advance();
	}
	return t_codepoints;
}

TEST(text_reader, skips_only_what_is_not_looked_for)
{
	ForSamples([](const Sample& p_sample, const Sample& p_other, OXTUnicodeCompareOption p_option, Numbers& p_numbers)
	{
		Codepoints t_codepoints = GetCodepoints(Read(p_sample, 0, p_sample.length(), p_option));
		Codepoints t_other = GetCodepoints(Read(p_other, 0, p_other.length(), p_option));

		OXTTextReader t_reader(p_sample.chars(), p_sample.length(), p_sample.native(), p_option);
		size_t t_from = p_numbers.below(uindex_t(t_codepoints.size() + 1));
		for (size_t i = 0; i < t_from; i++)
			t_reader.Advance();
		codepoint_t t_wanted = t_other.empty() ? 'z' : t_other[p_numbers.below(uindex_t(t_other.size()))];
		t_reader.SkipTo(t_wanted);

		Codepoints t_rest = ReadRest(t_reader);
		ASSERT_LE(t_rest.size(), t_codepoints.size() - t_from);
		size_t t_to = t_codepoints.size() - t_rest.size();
		EXPECT_TRUE(std::equal(t_rest.begin(), t_rest.end(), t_codepoints.begin() + t_to));
		EXPECT_EQ(t_codepoints.begin() + t_to, std::find(t_codepoints.begin() + t_from, t_codepoints.begin() + t_to, t_wanted));

		OXTTextReader t_first(p_sample.chars(), p_sample.length(), p_sample.native(), p_option);
		OXTTextReader t_second(p_other.chars(), p_other.length(), p_other.native(), p_option);
		OXTTextReader::SkipSame(t_first, t_second);
		Codepoints t_first_rest = ReadRest(t_first), t_second_rest = ReadRest(t_second);
		ASSERT_LE(t_first_rest.size(), t_codepoints.size());
		size_t t_same = t_codepoints.size() - t_first_rest.size();
		ASSERT_EQ(t_same, t_other.size() - t_second_rest.size());
		EXPECT_TRUE(std::equal(t_first_rest.begin(), t_first_rest.end(), t_codepoints.begin() + t_same));
		EXPECT_TRUE(std::equal(t_second_rest.begin(), t_second_rest.end(), t_other.begin() + t_same));
		EXPECT_TRUE(std::equal(t_codepoints.begin(), t_codepoints.begin() + t_same, t_other.begin()));
	});
}

int SignOf(int32_t p_number)
{
	return p_number < 0 ? -1 : p_number > 0;
}

#define EXPECT_FOUND(EXPECTED, ACTUAL, INDEX) \
	do { \
		uindex_t t_expected_index = 0, t_actual_index = 0; \
		bool t_expected, t_found; \
		{ uindex_t& INDEX = t_expected_index; t_expected = (EXPECTED); } \
		{ uindex_t& INDEX = t_actual_index; t_found = (ACTUAL); } \
		EXPECT_EQ(t_expected, t_found) << #ACTUAL; \
		if (t_expected && t_found) \
		{ \
			EXPECT_EQ(t_expected_index, t_actual_index) << #ACTUAL; \
		} \
	} while (0)

TEST(text_reader, compares_and_searches_as_the_simple_way_does)
{
	ForSamples([](const Sample& p_sample, const Sample& p_other, OXTUnicodeCompareOption p_option, Numbers& p_numbers)
	{
		const void *t_chars = p_sample.chars(), *t_other_chars = p_other.chars();
		uindex_t t_length = p_sample.length(), t_other_length = p_other.length();
		bool t_native = p_sample.native(), t_other_native = p_other.native();
		Codepoints t_codepoints = GetCodepoints(Read(p_sample, 0, t_length, p_option));
		Codepoints t_other = GetCodepoints(Read(p_other, 0, t_other_length, p_option));

		EXPECT_EQ(Compare(t_codepoints, t_other), SignOf(OXTUnicodeCompare(t_chars, t_length, t_native, t_other_chars, t_other_length, t_other_native, p_option)));

		EXPECT_FOUND(BeginsWith(p_sample, 0, p_other, p_option, t_index),
		             OXTUnicodeBeginsWith(t_chars, t_length, t_native, t_other_chars, t_other_length, t_other_native, p_option, &t_index), t_index);
		EXPECT_FOUND(EndsWith(p_sample, t_length, p_other, p_option, t_index),
		             OXTUnicodeEndsWith(t_chars, t_length, t_native, t_other_chars, t_other_length, t_other_native, p_option, &t_index), t_index);
		EXPECT_FOUND(FirstIndexOf(p_sample, p_other, p_option, t_index),
		             OXTUnicodeFirstIndexOf(t_chars, t_length, t_native, t_other_chars, t_other_length, t_other_native, p_option, t_index), t_index);
		EXPECT_FOUND(LastIndexOf(p_sample, p_other, p_option, t_index),
		             OXTUnicodeLastIndexOf(t_chars, t_length, t_native, t_other_chars, t_other_length, t_other_native, p_option, t_index), t_index);

		OXTRange t_expected_range = { 0, 0 }, t_range = { 0, 0 };
		bool t_is_there = Find(p_sample, p_other, p_option, t_expected_range);
		EXPECT_EQ(t_is_there, OXTUnicodeFind(t_chars, t_length, t_native, t_other_chars, t_other_length, t_other_native, p_option, t_range));
		if (t_is_there)
		{
			EXPECT_EQ(t_expected_range.offset, t_range.offset);
			EXPECT_EQ(t_expected_range.length, t_range.length);
			// (What replaces one after the other goes on behind it.)
			EXPECT_NE(0u, t_range.length);
		}

		// (The simple way takes very long with many stars.)
		uindex_t t_pattern_length = std::min(t_other_length, uindex_t(12));
		EXPECT_EQ(WildcardMatch(t_codepoints, 0, GetCodepoints(Read(p_other, 0, t_pattern_length, p_option)), 0),
		          OXTUnicodeWildcardMatch(t_chars, t_length, t_native, t_other_chars, t_pattern_length, t_other_native, p_option));

		if (!t_native)
		{
			const unichar_t *t_units = static_cast<const unichar_t *>(t_chars);
			codepoint_t t_char = t_other_length == 0 ? 'z' : p_other[0];
			EXPECT_FOUND(FirstIndexOfChar(p_sample, t_char, p_option, t_index),
			             OXTUnicodeFirstIndexOfChar(t_units, t_length, t_char, p_option, t_index), t_index);

			// Texts that are the same have the same hash.
			if (!t_other_native && t_codepoints == t_other)
			{
				EXPECT_EQ(OXTUnicodeHash(t_units, t_length, p_option),
				          OXTUnicodeHash(static_cast<const unichar_t *>(t_other_chars), t_other_length, p_option));
			}
		}
	});
}

////////////////////////////////////////////////////////////////////////////////

// There can be any number of accents, and 256 at a time are put together.
TEST(text_reader, many_accents)
{
	for (uindex_t t_count : { 254u, 255u, 256u, 257u, 511u, 512u, 2000u })
		for (unichar_t t_accent : { 0x301, 0x344, 0x327 })
			for (OXTUnicodeCompareOption t_option : { kOXTUnicodeCompareOptionNormalised, kOXTUnicodeCompareOptionCaseless })
			{
				SCOPED_TRACE(testing::Message() << t_count << " times " << t_accent << ", option " << int(t_option));
				Text t_text = Text(1, 'e') + Text(t_count, t_accent) + Text(1, 'x');
				// The first accent goes into the letter. (0x344 is two of them.)
				size_t t_expected = (t_accent == 0x344 ? 2 : 1) * t_count + 1;
				for (bool t_from_end : { false, true })
				{
					OXTTextReader t_reader(t_text.data(), uindex_t(t_text.size()), false, t_option, t_from_end);
					Codepoints t_codepoints = ReadRest(t_reader);
					EXPECT_EQ(t_text.size(), t_reader.GetPosition());
					// (From the end, the letter can be left alone.)
					EXPECT_EQ(t_expected + (t_from_end && t_count % 256 == 0), t_codepoints.size());
					EXPECT_EQ(codepoint_t('x'), t_from_end ? t_codepoints.front() : t_codepoints.back());
				}
			}
}

// What is read from a file that is no text can have thousands of NULs in a row. They
// were put together as a letter is with its accents, 256 at a time, and from each
// place that was looked at anew.
TEST(text_reader, control_characters_are_on_their_own)
{
	for (unichar_t t_control : { 0x00, 0x01, 0x1F, 0x7F, 0x80, 0x9F })
		for (OXTUnicodeCompareOption t_option : { kOXTUnicodeCompareOptionExact, kOXTUnicodeCompareOptionNormalised,
		                                         kOXTUnicodeCompareOptionFolded, kOXTUnicodeCompareOptionCaseless })
		{
			SCOPED_TRACE(testing::Message() << t_control << ", option " << int(t_option));
			Text t_text = Text(1, 0x20AC) + Text(1000, t_control) + Text(1, 'x') + Text(1, 0x301) + Text(1, t_control) + Text(1, 0x301);
			OXTTextReader t_reader(t_text.data(), uindex_t(t_text.size()), false, t_option);
			// All before the x can be skipped. (The x has an accent, and may become
			// another letter with it)
			bool t_composes = t_option == kOXTUnicodeCompareOptionNormalised || t_option == kOXTUnicodeCompareOptionCaseless;
			t_reader.SkipTo('y');
			EXPECT_EQ(t_composes ? 1001u : t_text.size(), t_reader.GetPosition());

			// (An accent behind one is not its own)
			OXTTextReader t_all(t_text.data(), uindex_t(t_text.size()), false, t_option);
			Codepoints t_codepoints = ReadRest(t_all);
			EXPECT_EQ(t_text.size(), t_codepoints.size());
			EXPECT_EQ(codepoint_t(0x301), t_codepoints.back());
		}
}

// NFC makes two codepoints of a Hebrew shin with its dot. What a script does with
// such letters is what it did before there was a reader.
class text_reader_apart : public testing::Test
{
protected:
	static OXTStringRef Make(std::initializer_list<unichar_t> p_chars)
	{
		static std::vector<OXTStringRef> s_strings;
		OXTStringRef t_string = nil;
		EXPECT_TRUE(OXTStringCreateWithChars(p_chars.begin(), uindex_t(p_chars.size()), t_string));
		s_strings.push_back(t_string);
		return t_string;
	}

	static bool Is(OXTStringRef p_string, std::initializer_list<unichar_t> p_chars)
	{
		return OXTStringIsEqualTo(p_string, Make(p_chars), kOXTStringOptionCompareExact);
	}
};

TEST_F(text_reader_apart, replace_takes_the_whole_letter)
{
	// The shin with its dot, a shin, and the dot
	const std::initializer_list<unichar_t> kLetters[] = { { 0xFB2A }, { 0x5E9 }, { 0x5E9, 0x5C1 } };
	for (auto t_letter : kLetters)
	{
		OXTAutoStringRef t_string;
		ASSERT_TRUE(OXTStringMutableCopy(Make({ 'x', 0xFB2A, 'y', 0xFB2A, 0xFB2A, 'z', 0xFB2A }), &t_string));
		EXPECT_TRUE(OXTStringFindAndReplace(*t_string, Make(t_letter), OXTSTR("-"), kOXTStringOptionCompareCaseless));
		EXPECT_TRUE(Is(*t_string, { 'x', '-', 'y', '-', '-', 'z', '-' }));
	}
}

TEST_F(text_reader_apart, a_letter_is_not_one_without_its_dot)
{
	OXTAutoStringRef t_string;
	ASSERT_TRUE(OXTStringMutableCopy(Make({ 0x5E9, 'x', 0x5E9, 0x5C2, 0x915 }), &t_string));
	EXPECT_TRUE(OXTStringFindAndReplace(*t_string, Make({ 0xFB2A }), OXTSTR("-"), kOXTStringOptionCompareCaseless));
	EXPECT_TRUE(OXTStringFindAndReplace(*t_string, Make({ 0x958 }), OXTSTR("-"), kOXTStringOptionCompareCaseless));
	EXPECT_TRUE(Is(*t_string, { 0x5E9, 'x', 0x5E9, 0x5C2, 0x915 }));
}

TEST_F(text_reader_apart, split_goes_on_behind_the_letter)
{
	OXTAutoArrayRef t_array;
	ASSERT_TRUE(OXTStringSplit(Make({ 'x', 0xFB2A, 'y', 0xFB2A, 'z' }), Make({ 0x5E9 }), nil, kOXTStringOptionCompareCaseless, &t_array));
	EXPECT_EQ(3u, OXTArrayGetCount(*t_array));
}

TEST_F(text_reader_apart, an_accent_is_where_its_letter_is)
{
	OXTStringRef t_string = Make({ 'x', 0xFB2A, 0x5B8, 'y' });
	uindex_t t_index = 0;
	EXPECT_TRUE(OXTStringFirstIndexOf(t_string, Make({ 0x5C1 }), 0, kOXTStringOptionCompareCaseless, t_index));
	EXPECT_EQ(1u, t_index);
	EXPECT_TRUE(OXTStringFirstIndexOf(t_string, Make({ 0x5B8 }), 0, kOXTStringOptionCompareCaseless, t_index));
	EXPECT_EQ(2u, t_index);
	EXPECT_TRUE(OXTStringFirstIndexOf(t_string, Make({ 0x5B8, 'y' }), 0, kOXTStringOptionCompareCaseless, t_index));
	EXPECT_EQ(2u, t_index);
}

TEST_F(text_reader_apart, a_pattern_finds_them_behind_a_star)
{
	auto match = [](OXTStringRef p_string, OXTStringRef p_pattern)
	{
		return OXTStringWildcardMatch(p_string, OXTRangeMake(0, UINDEX_MAX), p_pattern, kOXTStringOptionCompareCaseless);
	};

	OXTStringRef t_string = Make({ 'x', 0xFB2A, 'y', 0xFB2A });
	EXPECT_TRUE(match(t_string, Make({ '*', 0xFB2A, '*' })));
	EXPECT_TRUE(match(t_string, Make({ '*', 0xFB2A })));
	EXPECT_TRUE(match(t_string, Make({ '*', 0x5C1 })));
	EXPECT_TRUE(match(t_string, Make({ '*', 0x5C1, 'y', '*' })));
	EXPECT_FALSE(match(t_string, Make({ '*', 0x5E9 })));
	EXPECT_FALSE(match(t_string, Make({ '*', 0xFB2B, '*' })));

	// These two ended the engine while this was written.
	EXPECT_TRUE(match(Make({ 0x344, 0x344 }), Make({ '*', 0x344 })));
	EXPECT_TRUE(match(Make({ 0x344, 0x344, 0x344 }), Make({ 0x344, '*', 0x344 })));
}

// Each star more made this take many times as long.
TEST(text_reader, a_pattern_with_many_stars)
{
	Text t_text(60, 'a'), t_pattern;
	for (int i = 0; i < 20; i++)
		t_pattern += Text(1, '*') + Text(1, 'a');
	t_pattern += 'b';
	EXPECT_FALSE(OXTUnicodeWildcardMatch(t_text.data(), uindex_t(t_text.size()), false, t_pattern.data(), uindex_t(t_pattern.size()), false, kOXTUnicodeCompareOptionCaseless));
	t_text += 'b';
	EXPECT_TRUE(OXTUnicodeWildcardMatch(t_text.data(), uindex_t(t_text.size()), false, t_pattern.data(), uindex_t(t_pattern.size()), false, kOXTUnicodeCompareOptionCaseless));
}

} // namespace
