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


// The parts of a text (lines, items, words and so on), one after the other
// (OXTTextChunkIterator), in a part of a text, and what is among them. More
// cases than the ones made up here:
//
//     OXT_CHUNKS=FIRST,COUNT test-libFoundation --gtest_filter='chunk.*'

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-chunk.h"

#include "random_numbers.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

typedef std::u16string Text;

// In a part of a text, a chunk's place counts from the start of the text
struct Part
{
    uindex_t offset;
    uindex_t length;

    bool operator == (const Part& p_other) const
    {
        return offset == p_other.offset && length == p_other.length;
    }
};

typedef std::vector<Part> Parts;

static void PrintTo(const Part& p_part, std::ostream *x_stream)
{
    *x_stream << p_part.offset << "+" << p_part.length;
}

static const OXTChunkType kKinds[] =
{
    kOXTChunkTypeLine, kOXTChunkTypeParagraph, kOXTChunkTypeSentence, kOXTChunkTypeItem, kOXTChunkTypeTrueWord,
    kOXTChunkTypeWord, kOXTChunkTypeCharacter, kOXTChunkTypeCodepoint, kOXTChunkTypeCodeunit,
};

static std::string InWords(const Text& p_text)
{
    std::string t_words = "\"";
    for (char16_t t_char : p_text)
        if (t_char >= 0x20 && t_char < 0x7F)
            t_words += char(t_char);
        else
            t_words += "<" + std::to_string(unsigned(t_char)) + ">";
    return t_words + "\"";
}

static Text MakeText(Numbers& x_numbers, uindex_t p_most, bool p_native)
{
    static const char16_t *kPieces[] =
    {
        u"a", u"b", u"ab", u"X", u"7", u",", u",", u"\n", u"\n", u" ", u" ", u"\"", u". ", u"! A", u"\r\n", u"\t",
        u"\u00E9", u"e\u0301", u"\U0001F600", u"\u2029", u"\u0391",
    };
    Text t_text;
    for (uindex_t i = x_numbers.below(p_most); i > 0; i--)
        t_text += kPieces[x_numbers.below(p_native ? 17 : 21)];
    return t_text;
}

static OXTStringRef MakeString(const Text& p_text)
{
    OXTStringRef t_string;
    if (!OXTStringCreateWithChars((const unichar_t *)p_text.data(), uindex_t(p_text.size()), t_string))
        return nullptr;
    return t_string;
}

struct Delimiters
{
    Text line;
    Text item;
};

static std::unique_ptr<OXTTextChunkIterator> Iterator(OXTStringRef p_text, OXTRange *p_range, OXTChunkType p_kind,
                                                     const Delimiters& p_delimiters)
{
    OXTAutoStringRef t_line, t_item;
    t_line.Give(MakeString(p_delimiters.line));
    t_item.Give(MakeString(p_delimiters.item));
    return std::unique_ptr<OXTTextChunkIterator>(
        OXTChunkCreateTextChunkIterator(p_text, p_range, p_kind, *t_line, *t_item, kOXTStringOptionCompareExact));
}

static Parts PartsOf(OXTStringRef p_text, OXTRange *p_range, OXTChunkType p_kind, const Delimiters& p_delimiters)
{
    Parts t_parts;
    std::unique_ptr<OXTTextChunkIterator> t_iterator = Iterator(p_text, p_range, p_kind, p_delimiters);
    while (t_iterator->Next())
        t_parts.push_back({t_iterator->GetRange().offset, t_iterator->GetRange().length});
    return t_parts;
}

// Lines, items and paragraphs: a delimiter at the end begins no new one
static Parts Split(const Text& p_text, const Text& p_delimiter)
{
    Parts t_parts;
    size_t t_from = 0;
    while (t_from < p_text.size())
    {
        size_t t_to = std::min(p_text.find(p_delimiter, t_from), p_text.size());
        t_parts.push_back({uindex_t(t_from), uindex_t(t_to - t_from)});
        t_from = t_to + p_delimiter.size();
    }
    return t_parts;
}

static bool IsSpace(char16_t p_char)
{
    return (p_char >= 9 && p_char <= 13) || p_char == 32 || p_char == 0x2029;
}

// Words: what is between spaces, or from one quote to the next, or to the end
// of the line
static Parts Words(const Text& p_text, const Text& p_line_delimiter)
{
    Parts t_parts;
    size_t t_from = 0, t_length = p_text.size();
    for (;;)
    {
        while (t_from < t_length && IsSpace(p_text[t_from]))
            t_from++;
        if (t_from == t_length)
            return t_parts;
        size_t t_to = t_from;
        if (p_text[t_from] == '"')
        {
            size_t t_quote = std::min(p_text.find(u'"', t_from + 1), t_length);
            size_t t_line = std::min(p_text.find(p_line_delimiter, t_from + 1), t_length);
            t_to = t_quote == t_line ? t_length : t_quote < t_line ? t_quote + 1 : t_line + p_line_delimiter.size();
        }
        else
            while (t_to < t_length && !IsSpace(p_text[t_to]))
                t_to++;
        t_parts.push_back({uindex_t(t_from), uindex_t(t_to - t_from)});
        t_from = t_to;
    }
}

static Delimiters SomeDelimiters(Numbers& x_numbers)
{
    Delimiters t_delimiters = {u"\n", u","};
    if (x_numbers.below(4) == 0)
        t_delimiters.line = u"\r\n";
    if (x_numbers.below(4) == 0)
        t_delimiters.item = x_numbers.below(2) == 0 ? u"ab" : u"\u0391";
    return t_delimiters;
}

TEST(chunk, made_up_texts)
{
    uint64_t t_first, t_end;
    WhichCases("OXT_CHUNKS", 3000, t_first, t_end);
    for (uint64_t i = t_first; i < t_end && !HasFailure(); i++)
    {
        Numbers t_numbers(i);
        Text t_text = MakeText(t_numbers, 30, i % 2 == 0);
        Delimiters t_delimiters = SomeDelimiters(t_numbers);
        SCOPED_TRACE("OXT_CHUNKS=" + std::to_string(i) + ",1: " + InWords(t_text) +
                     " items end with " + InWords(t_delimiters.item));
        OXTAutoStringRef t_string;
        t_string.Give(MakeString(t_text));

        EXPECT_EQ(Split(t_text, t_delimiters.line), PartsOf(*t_string, nullptr, kOXTChunkTypeLine, t_delimiters));
        EXPECT_EQ(Split(t_text, t_delimiters.item), PartsOf(*t_string, nullptr, kOXTChunkTypeItem, t_delimiters));
        EXPECT_EQ(Split(t_text, u"\n"), PartsOf(*t_string, nullptr, kOXTChunkTypeParagraph, t_delimiters));
        EXPECT_EQ(Words(t_text, t_delimiters.line), PartsOf(*t_string, nullptr, kOXTChunkTypeWord, t_delimiters));

        // The others are next to each other and leave nothing out
        for (OXTChunkType t_kind : {kOXTChunkTypeSentence, kOXTChunkTypeCharacter, kOXTChunkTypeCodepoint, kOXTChunkTypeCodeunit})
        {
            uindex_t t_at = 0;
            for (const Part& t_part : PartsOf(*t_string, nullptr, t_kind, t_delimiters))
            {
                EXPECT_EQ(t_at, t_part.offset) << "kind " << t_kind;
                EXPECT_NE(0u, t_part.length) << "kind " << t_kind;
                t_at = t_part.offset + t_part.length;
            }
            EXPECT_EQ(t_text.size(), t_at) << "kind " << t_kind;
        }
    }
}

TEST(chunk, a_part_of_a_text_is_as_a_text_of_its_own)
{
    uint64_t t_first, t_end;
    WhichCases("OXT_CHUNKS", 3000, t_first, t_end);
    for (uint64_t i = t_first; i < t_end && !HasFailure(); i++)
    {
        Numbers t_numbers(i);
        Text t_text = MakeText(t_numbers, 30, i % 2 == 0);
        Delimiters t_delimiters = SomeDelimiters(t_numbers);
        OXTAutoStringRef t_string;
        t_string.Give(MakeString(t_text));

        // It begins and ends where a char does
        std::vector<uindex_t> t_places(1, 0);
        for (const Part& t_char : PartsOf(*t_string, nullptr, kOXTChunkTypeCharacter, t_delimiters))
            t_places.push_back(t_char.offset + t_char.length);
        uindex_t t_from = t_places[t_numbers.below(uindex_t(t_places.size()))];
        uindex_t t_to = t_places[t_numbers.below(uindex_t(t_places.size()))];
        if (t_from > t_to)
            std::swap(t_from, t_to);

        SCOPED_TRACE("OXT_CHUNKS=" + std::to_string(i) + ",1: " + InWords(t_text) + " from " + std::to_string(t_from) +
                     " to " + std::to_string(t_to) + " items end with " + InWords(t_delimiters.item));
        OXTRange t_range = OXTRangeMakeMinMax(t_from, t_to);
        OXTAutoStringRef t_part;
        t_part.Give(MakeString(t_text.substr(t_from, t_to - t_from)));
        for (OXTChunkType t_kind : kKinds)
        {
            Parts t_expected = PartsOf(*t_part, nullptr, t_kind, t_delimiters);
            for (Part& x_part : t_expected)
                x_part.offset += t_from;
            EXPECT_EQ(t_expected, PartsOf(*t_string, &t_range, t_kind, t_delimiters)) << "kind " << t_kind;
        }
    }
}

TEST(chunk, among_and_where)
{
    uint64_t t_first, t_end;
    WhichCases("OXT_CHUNKS", 6000, t_first, t_end);
    uint64_t t_found = 0;
    for (uint64_t i = t_first; i < t_end && !HasFailure(); i++)
    {
        Numbers t_numbers(i);
        Text t_text = MakeText(t_numbers, 30, i % 2 == 0);
        Delimiters t_delimiters = SomeDelimiters(t_numbers);
        Text t_delimiter = t_delimiters.item;
        OXTAutoStringRef t_string;
        t_string.Give(MakeString(t_text));

        // One of the items, or another text. (One with a delimiter in it is
        // searched for as a whole, which the next test has.)
        Parts t_items = Split(t_text, t_delimiter);
        Text t_needle;
        if (!t_items.empty() && t_numbers.below(3) != 0)
        {
            const Part& t_item = t_items[t_numbers.below(uindex_t(t_items.size()))];
            t_needle = t_text.substr(t_item.offset, t_item.length);
        }
        else
            t_needle = MakeText(t_numbers, 4, true);
        // (With a delimiter of two chars, one can begin in what is searched for)
        if (t_needle.empty() || t_needle.find(t_delimiter) != Text::npos || t_delimiter.size() > 1)
            continue;

        SCOPED_TRACE("OXT_CHUNKS=" + std::to_string(i) + ",1: " + InWords(t_needle) + " in " + InWords(t_text) +
                     " items end with " + InWords(t_delimiter));
        // The iterator compares what the chars are, and here "e" and an accent
        // are an e with an accent
        if (t_text.find(u'\u0301') != Text::npos || t_needle.find(u'\u0301') != Text::npos)
            continue;
        OXTAutoStringRef t_needle_string;
        t_needle_string.Give(MakeString(t_needle));

        uindex_t t_skip = t_numbers.below(4), t_whole = 0, t_within = 0;
        bool t_among = false;
        for (size_t j = t_items.size(); j-- > 0; )
        {
            Text t_item = t_text.substr(t_items[j].offset, t_items[j].length);
            t_among |= t_item == t_needle;
            if (j >= t_skip && t_item == t_needle)
                t_whole = uindex_t(j) - t_skip + 1;
            if (j >= t_skip && t_item.find(t_needle) != Text::npos)
                t_within = uindex_t(j) - t_skip + 1;
        }
        t_found += t_among;
        EXPECT_EQ(t_among, Iterator(*t_string, nullptr, kOXTChunkTypeItem, t_delimiters)->IsAmong(*t_needle_string));
        EXPECT_EQ(t_whole, Iterator(*t_string, nullptr, kOXTChunkTypeItem, t_delimiters)->
                               ChunkOffset(*t_needle_string, t_skip, nullptr, true)) << "after " << t_skip;
        EXPECT_EQ(t_within, Iterator(*t_string, nullptr, kOXTChunkTypeItem, t_delimiters)->
                                ChunkOffset(*t_needle_string, t_skip, nullptr, false)) << "after " << t_skip;
    }
    if (t_end - t_first >= 1000)
    {
        EXPECT_GT(t_found, (t_end - t_first) / 10);
    }
}

TEST(chunk, among_with_a_delimiter_in_it)
{
    static const struct
    {
        const char *needle;
        const char *text;
        bool among;
        uindex_t place;
    } kCases[] =
    {
        {"a,b", "a,b,c,d", true, 1},
        {"b,c", "a,b,c", true, 2},
        {"a,b", "aa,b,cc", false, 0},
        {"a,b", "aa,b,a,bb,a,b", true, 5},
        {",", "a,,b", false, 0},
        {"b", "a,,b", true, 3},
        {"b", "ab,ba,bb", false, 0},
        {"a", "", false, 0},
    };
    for (const auto& t_case : kCases)
    {
        SCOPED_TRACE(std::string(t_case.needle) + " in " + t_case.text);
        OXTAutoStringRef t_needle, t_text;
        ASSERT_TRUE(OXTStringCreateWithCString(t_case.needle, &t_needle));
        ASSERT_TRUE(OXTStringCreateWithCString(t_case.text, &t_text));
        EXPECT_EQ(t_case.among, Iterator(*t_text, nullptr, kOXTChunkTypeItem, {u"\n", u","})->IsAmong(*t_needle));
        EXPECT_EQ(t_case.place, Iterator(*t_text, nullptr, kOXTChunkTypeItem, {u"\n", u","})->
                                    ChunkOffset(*t_needle, 0, nullptr, true));
    }
}

TEST(chunk, any_number_of_places_that_are_none)
{
    // Each was one call deeper, and some hundred thousand ended the engine
    Text t_text;
    for (int i = 0; i < 400000; i++)
        t_text += u"abc,";
    for (int i = 0; i < 2; i++)
    {
        OXTAutoStringRef t_string, t_needle;
        t_string.Give(MakeString(t_text));
        t_needle.Give(MakeString(u"b"));
        EXPECT_EQ(i == 1, Iterator(*t_string, nullptr, kOXTChunkTypeItem, {u"\n", u","})->IsAmong(*t_needle));
        EXPECT_EQ(i == 1 ? 400001u : 0u, Iterator(*t_string, nullptr, kOXTChunkTypeItem, {u"\n", u","})->
                                             ChunkOffset(*t_needle, 0, nullptr, true));
        t_text += u"b";
    }
}

// Chunk p_first of 10 elements, or in the range of 4 to 8: where it begins, or -1
static int ByExpression(OXTProperListRef p_list, bool p_in_range, integer_t p_first, bool p_start, bool p_end)
{
    OXTRange t_range = OXTRangeMake(3, 5);
    uindex_t t_first, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(p_list, p_in_range ? &t_range : nullptr, p_first,
                                                            true, p_start, p_end, t_first, t_count))
        return -1;
    return t_count == 0 ? -2 : int(t_first);
}

TEST(chunk, a_range_behind_the_end_has_none)
{
    // "byte -1 of item 10 of x" looks there when x has less than ten items. What was
    // counted was minus that many, without its sign: some four billion
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateWithBytes((const byte_t *)"a,b,c", 5, &t_data));
    OXTAutoStringRef t_string;
    ASSERT_TRUE(OXTStringCreateWithCString("a,b,c", &t_string));
    OXTAutoProperListRef t_list;
    ASSERT_TRUE(OXTProperListCreateMutable(&t_list));
    for (int i = 0; i < 5; i++)
        ASSERT_TRUE(OXTProperListPushElementOntoBack(*t_list, kOXTTrue));

    for (uindex_t t_offset : {0u, 3u, 4u, 5u, 6u, 12u, uindex_t(UINDEX_MAX)})
        for (uindex_t t_length : {0u, 1u, 2u, 5u, 6u, uindex_t(UINDEX_MAX)})
        {
            SCOPED_TRACE(testing::Message() << t_length << " from " << t_offset);
            OXTRange t_range = OXTRangeMake(t_offset, t_length);
            uindex_t t_there = t_offset < 5 ? OXTMin(t_length, 5 - t_offset) : 0;
            uindex_t t_first[3], t_count[3];
            ASSERT_TRUE(OXTChunkGetExtentsOfByteChunkByRangeInRange(*t_data, &t_range, -1, -1, false, false, false,
                                                                   t_first[0], t_count[0]));
            ASSERT_TRUE(OXTChunkGetExtentsOfCodeunitChunkByRangeInRange(*t_string, &t_range, -1, -1, false, false, false,
                                                                       t_first[1], t_count[1]));
            ASSERT_TRUE(OXTChunkGetExtentsOfElementChunkByRangeInRange(*t_list, &t_range, -1, -1, false, false, false,
                                                                      t_first[2], t_count[2]));
            for (int i = 0; i < 3; i++)
            {
                // the last one, if there is one
                EXPECT_EQ(t_there == 0 ? 0u : t_there - 1, t_first[i]) << i;
                EXPECT_EQ(t_there == 0 ? 0u : 1u, t_count[i]) << i;
            }
        }
}

// A text or a list may have more parts than an integer_t counts
TEST(chunk, of_more_than_two_billion)
{
    struct Many
    {
        static uinteger_t Count(void *, OXTRange *) { return 3000000000u; }
    };
    int64_t t_from, t_many;
    ASSERT_TRUE(OXTChunkGetExtentsByRangeInRange(true, false, false, -2, -1, Many::Count, nullptr, nullptr, t_from, t_many));
    EXPECT_EQ(2999999998, t_from);
    EXPECT_EQ(2, t_many);
    ASSERT_TRUE(OXTChunkGetExtentsByRangeInRange(true, false, false, 1, -1, Many::Count, nullptr, nullptr, t_from, t_many));
    EXPECT_EQ(0, t_from);
    EXPECT_EQ(3000000000, t_many);
    ASSERT_TRUE(OXTChunkGetExtentsByRangeInRange(true, false, false, 2900000000, 3000000000, Many::Count, nullptr, nullptr, t_from, t_many));
    EXPECT_EQ(2899999999, t_from);
    EXPECT_EQ(100000001, t_many);
    EXPECT_FALSE(OXTChunkGetExtentsByRangeInRange(true, false, false, 2900000000, 3000000001, Many::Count, nullptr, nullptr, t_from, t_many));
    EXPECT_FALSE(OXTChunkGetExtentsByRangeInRange(true, false, false, -3000000001LL, 5, Many::Count, nullptr, nullptr, t_from, t_many));

    uindex_t t_first, t_count;
    ASSERT_TRUE(OXTChunkGetExtentsByExpressionInRange(true, false, false, -1, Many::Count, nullptr, nullptr, t_first, t_count));
    EXPECT_EQ(2999999999u, t_first);
    EXPECT_EQ(1u, t_count);
    ASSERT_TRUE(OXTChunkGetExtentsByExpressionInRange(false, false, false, INTEGER_MIN, Many::Count, nullptr, nullptr, t_first, t_count));
    EXPECT_EQ(852516352u, t_first);
}

// Places that are not there, as far away as a script says. A text of ten
TEST(chunk, far_away)
{
    struct Ten
    {
        static uinteger_t Count(void *, OXTRange *) { return 10; }
    };

    for (int64_t t_far : {(int64_t)11, (int64_t)INT32_MAX, (int64_t)INT32_MAX + 1, (int64_t)UINT32_MAX,
                          (int64_t)UINT32_MAX + 1, (int64_t)UINT32_MAX + 2, kOXTChunkFarthestPlace})
    {
        SCOPED_TRACE(t_far);
        auto Check = [&](int64_t p_from, int64_t p_to, int64_t p_first, int64_t p_count, bool p_backwards = false)
        {
            SCOPED_TRACE(testing::Message() << p_from << " to " << p_to);
            int64_t t_first, t_count;
            ASSERT_TRUE(OXTChunkGetExtentsByRangeInRange(false, false, false, p_from, p_to, Ten::Count, nullptr, nullptr, t_first, t_count));
            EXPECT_EQ(p_first, t_first);
            EXPECT_EQ(p_count, t_count);
            
            // It is an error for who wants parts that are there, unless it goes backwards: then it is no part at all
            EXPECT_EQ(p_backwards, OXTChunkGetExtentsByRangeInRange(true, false, false, p_from, p_to, Ten::Count, nullptr, nullptr, t_first, t_count));
        };
        
        Check(1, t_far, 0, t_far);
        Check(-3, t_far, 7, t_far - 7);
        Check(t_far, t_far, t_far - 1, 1);
        Check(t_far, 2, t_far - 1, 0, true);
        Check(-t_far, -2, 0, 9);
        Check(-t_far, t_far, 0, t_far);
        Check(-t_far, -t_far, 0, 0);
        Check(3, -t_far, 2, 0, true);
    }
}

TEST(chunk, which_ones)
{
    OXTAutoProperListRef t_list;
    ASSERT_TRUE(OXTProperListCreateMutable(&t_list));
    for (int i = 0; i < 10; i++)
        ASSERT_TRUE(OXTProperListPushElementOntoBack(*t_list, kOXTTrue));

    for (bool t_in_range : {false, true})
    {
        int t_length = t_in_range ? 5 : 10;
        SCOPED_TRACE(t_length);
        for (int i = 1; i <= t_length; i++)
        {
            EXPECT_EQ(i - 1, ByExpression(*t_list, t_in_range, i, false, false)) << i;
            EXPECT_EQ(t_length - i, ByExpression(*t_list, t_in_range, -i, false, false)) << -i;
        }
        for (int i : {0, t_length + 1, -t_length - 1})
            EXPECT_EQ(-1, ByExpression(*t_list, t_in_range, i, false, false)) << i;
        // Before the first, and after the last
        EXPECT_EQ(-2, ByExpression(*t_list, t_in_range, 0, true, false));
        EXPECT_EQ(t_length, ByExpression(*t_list, t_in_range, t_length + 1, false, true));

        OXTRange t_range = OXTRangeMake(3, 5);
        uindex_t t_first, t_count;
        for (int i = 1; i <= t_length; i++)
            for (int j = i; j <= t_length; j++)
                for (int t_how = 0; t_how < 4; t_how++)
                {
                    ASSERT_TRUE(OXTChunkGetExtentsOfElementChunkByRangeInRange(
                        *t_list, t_in_range ? &t_range : nullptr,
                        t_how & 1 ? i - t_length - 1 : i, t_how & 2 ? j - t_length - 1 : j,
                        true, false, false, t_first, t_count));
                    EXPECT_EQ(uindex_t(i - 1), t_first);
                    EXPECT_EQ(uindex_t(j - i + 1), t_count);
                }
        EXPECT_FALSE(OXTChunkGetExtentsOfElementChunkByRangeInRange(*t_list, t_in_range ? &t_range : nullptr, 1, t_length + 1,
                                                                   true, false, false, t_first, t_count));
        EXPECT_FALSE(OXTChunkGetExtentsOfElementChunkByRangeInRange(*t_list, t_in_range ? &t_range : nullptr, 0, 1,
                                                                   true, false, false, t_first, t_count));
        EXPECT_FALSE(OXTChunkGetExtentsOfElementChunkByRangeInRange(*t_list, t_in_range ? &t_range : nullptr, 3, 2,
                                                                   true, false, false, t_first, t_count));
    }
}

// Where a part was found in a text that is longer than these, it can begin behind their end, or
// go beyond it. What is counted from its end then was counted from the 4,294,967,295th
TEST(chunk, in_a_part_that_is_not_all_there)
{
    OXTAutoProperListRef t_list;
    ASSERT_TRUE(OXTProperListCreateMutable(&t_list));
    for (int i = 0; i < 4; i++)
        ASSERT_TRUE(OXTProperListPushElementOntoBack(*t_list, kOXTTrue));
    OXTAutoDataRef t_data;
    ASSERT_TRUE(OXTDataCreateWithBytes((const byte_t *)"abcd", 4, &t_data));

    const struct { OXTRange range; int count; } kRanges[] =
    {
        {OXTRangeMake(0, 4), 4}, {OXTRangeMake(1, 2), 2}, {OXTRangeMake(1, 9), 3}, {OXTRangeMake(3, 2), 1},
        {OXTRangeMake(1, UINDEX_MAX), 3}, {OXTRangeMake(4, 0), 0}, {OXTRangeMake(4, 3), 0},
        {OXTRangeMake(5, 0), 0}, {OXTRangeMake(9, 2), 0}, {OXTRangeMake(UINDEX_MAX, 1), 0},
    };
    for (const auto& t_case : kRanges)
        for (int t_kind = 0; t_kind < 3; t_kind++)
        {
            SCOPED_TRACE(testing::Message() << t_case.range.offset << "+" << t_case.range.length << " of kind " << t_kind);
            auto t_extents = [&](integer_t p_first, integer_t p_last) {
                OXTRange t_range = t_case.range;
                uindex_t t_first = 99, t_count = 99;
                EXPECT_TRUE(t_kind == 0 ? OXTChunkGetExtentsOfByteChunkByRangeInRange(*t_data, &t_range, p_first, p_last, false, false, false, t_first, t_count) :
                            t_kind == 1 ? OXTChunkGetExtentsOfCodeunitChunkByRangeInRange(OXTSTR("abcd"), &t_range, p_first, p_last, false, false, false, t_first, t_count) :
                                          OXTChunkGetExtentsOfElementChunkByRangeInRange(*t_list, &t_range, p_first, p_last, false, false, false, t_first, t_count));
                return Part{t_first, t_count};
            };
            uindex_t t_last = t_case.count == 0 ? 0 : t_case.count - 1;
            EXPECT_EQ((Part{t_last, t_case.count == 0 ? 0u : 1u}), t_extents(-1, -1));
            EXPECT_EQ((Part{0, uindex_t(t_case.count)}), t_extents(1, -1));
            EXPECT_EQ((Part{0, uindex_t(t_case.count)}), t_extents(-t_case.count - (t_case.count == 0), -1));
        }
}
