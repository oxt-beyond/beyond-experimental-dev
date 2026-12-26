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

// Chars (grapheme clusters) of text with emoji sequences in it: a ZWJ
// sequence is one char, and regional indicators pair up into flags, two by
// two, as Unicode's extended grapheme clusters have it (neville,
// openxtalk.org p=27557). The legacyCharBreaks (MCUnicodeSetLegacyGraphemeBreaks)
// gives the old counts back: a ZWJ sequence several chars, any run of
// regional indicators one char.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-unicode.h"
#include "foundation-auto.h"
#include "foundation-locale.h"

#include "foundation-private.h"
#include "foundation-unicode-private.h"

#include <random>
#include <string>
#include <vector>

static void MakeText(std::initializer_list<codepoint_t> p_codepoints, MCStringRef& r_string)
{
    std::vector<unichar_t> t_units;
    for (codepoint_t t_cp : p_codepoints)
    {
        if (t_cp >= 0x10000)
        {
            t_units.push_back(unichar_t(0xD800 + ((t_cp - 0x10000) >> 10)));
            t_units.push_back(unichar_t(0xDC00 + ((t_cp - 0x10000) & 0x3FF)));
        }
        else
            t_units.push_back(unichar_t(t_cp));
    }
    ASSERT_TRUE(MCStringCreateWithChars(t_units.data(), uindex_t(t_units.size()), r_string));
}

static uindex_t CountChars(MCStringRef p_string)
{
    MCRange t_chars;
    EXPECT_TRUE(MCStringUnmapGraphemeIndices(p_string, MCRangeMake(0, MCStringGetLength(p_string)), t_chars));
    return t_chars.length;
}

// Restores the rules a test changed, whatever the test does.
struct LegacyBreaks
{
    bool m_was;
    explicit LegacyBreaks(bool p_legacy) : m_was(MCUnicodeGetLegacyGraphemeBreaks())
    {
        MCUnicodeSetLegacyGraphemeBreaks(p_legacy);
    }
    ~LegacyBreaks() { MCUnicodeSetLegacyGraphemeBreaks(m_was); }
};

#define MAN 0x1F468
#define WOMAN 0x1F469
#define GIRL 0x1F467
#define ZWJ 0x200D
#define RI_G 0x1F1EC
#define RI_B 0x1F1E7
#define RI_F 0x1F1EB
#define RI_R 0x1F1F7

TEST(graphemes, zwj_sequences_are_one_char)
{
    LegacyBreaks t_rules(false);

    MCAutoStringRef t_family, t_rainbow, t_technologist, t_around;
    MakeText({MAN, ZWJ, WOMAN, ZWJ, GIRL}, &t_family);
    MakeText({0x1F3F3, 0xFE0F, ZWJ, 0x1F308}, &t_rainbow);
    MakeText({WOMAN, 0x1F3FD, ZWJ, 0x1F4BB}, &t_technologist);
    MakeText({'a', MAN, ZWJ, WOMAN, ZWJ, GIRL, 'z'}, &t_around);

    EXPECT_EQ(CountChars(*t_family), 1u) << "family";
    EXPECT_EQ(CountChars(*t_rainbow), 1u) << "rainbow flag (pictograph, variation selector, joiner)";
    EXPECT_EQ(CountChars(*t_technologist), 1u) << "skin tone before the joiner";
    EXPECT_EQ(CountChars(*t_around), 3u) << "a, the family, z";

    // char 2 is the whole family: code units 1 to 8
    MCRange t_units;
    ASSERT_TRUE(MCStringMapGraphemeIndices(*t_around, MCRangeMake(1, 1), t_units));
    EXPECT_EQ(t_units.offset, 1u);
    EXPECT_EQ(t_units.length, 8u);

    // the field's cursor moves over the family whole, both ways
    EXPECT_EQ(MCStringGraphemeBreakIteratorAdvance(*t_around, 1), 9u);
    EXPECT_EQ(MCStringGraphemeBreakIteratorRetreat(*t_around, 9), 1u);
    EXPECT_FALSE(MCStringIsGraphemeClusterBoundary(*t_around, 4)) << "between the joiner and the woman";
    EXPECT_TRUE(MCStringIsGraphemeClusterBoundary(*t_around, 9)) << "before z";
}

TEST(graphemes, joiner_without_a_pictograph_before_it)
{
    LegacyBreaks t_rules(false);

    // a joiner stays with what is before it (GB9), but joins the next
    // pictograph only to a pictograph (GB11): "a" + joiner, then the woman
    MCAutoStringRef t_text;
    MakeText({'a', ZWJ, WOMAN}, &t_text);
    EXPECT_EQ(CountChars(*t_text), 2u);
}

TEST(graphemes, flags_pair_up)
{
    LegacyBreaks t_rules(false);

    MCAutoStringRef t_one, t_two, t_three, t_odd;
    MakeText({RI_G, RI_B}, &t_one);
    MakeText({RI_G, RI_B, RI_F, RI_R}, &t_two);
    MakeText({RI_G, RI_B, RI_F, RI_R, RI_G, RI_B}, &t_three);
    MakeText({'x', RI_G, RI_B, RI_F, RI_R, RI_G}, &t_odd);

    EXPECT_EQ(CountChars(*t_one), 1u);
    EXPECT_EQ(CountChars(*t_two), 2u);
    EXPECT_EQ(CountChars(*t_three), 3u);
    EXPECT_EQ(CountChars(*t_odd), 4u) << "x, two flags, one indicator on its own";

    // the second flag is code units 4 to 7, and the cursor stops between
    // the flags going back too
    MCRange t_units;
    ASSERT_TRUE(MCStringMapGraphemeIndices(*t_two, MCRangeMake(1, 1), t_units));
    EXPECT_EQ(t_units.offset, 4u);
    EXPECT_EQ(t_units.length, 4u);
    EXPECT_EQ(MCStringGraphemeBreakIteratorRetreat(*t_two, 8), 4u);
    EXPECT_TRUE(MCStringIsGraphemeClusterBoundary(*t_two, 4));
    EXPECT_FALSE(MCStringIsGraphemeClusterBoundary(*t_two, 6));
}

TEST(graphemes, unchanged_by_the_new_rules)
{
    LegacyBreaks t_rules(false);

    // the Scotland flag (a tag sequence), a skin tone, a combining accent,
    // Hangul jamo: one char each, as before
    MCAutoStringRef t_scotland, t_thumbs, t_accent, t_hangul, t_plain;
    MakeText({0x1F3F4, 0xE0067, 0xE0062, 0xE0073, 0xE0063, 0xE0074, 0xE007F}, &t_scotland);
    MakeText({0x1F44D, 0x1F3FD}, &t_thumbs);
    MakeText({'e', 0x301}, &t_accent);
    MakeText({0x1100, 0x1161, 0x11A8}, &t_hangul);
    MakeText({'a', 'b', 0x263A, 'c'}, &t_plain);

    EXPECT_EQ(CountChars(*t_scotland), 1u);
    EXPECT_EQ(CountChars(*t_thumbs), 1u);
    EXPECT_EQ(CountChars(*t_accent), 1u);
    EXPECT_EQ(CountChars(*t_hangul), 1u);
    EXPECT_EQ(CountChars(*t_plain), 4u);
}

TEST(graphemes, legacy_rules_give_the_old_counts)
{
    LegacyBreaks t_rules(true);

    MCAutoStringRef t_family, t_two, t_scotland, t_joiner;
    MakeText({MAN, ZWJ, WOMAN, ZWJ, GIRL}, &t_family);
    MakeText({RI_G, RI_B, RI_F, RI_R}, &t_two);
    MakeText({0x1F3F4, 0xE0067, 0xE0062, 0xE0073, 0xE0063, 0xE0074, 0xE007F}, &t_scotland);
    MakeText({'a', ZWJ, 'b'}, &t_joiner);

    EXPECT_EQ(CountChars(*t_family), 5u);
    EXPECT_EQ(CountChars(*t_two), 1u);
    EXPECT_EQ(CountChars(*t_scotland), 1u);
    EXPECT_EQ(CountChars(*t_joiner), 3u);
    EXPECT_TRUE(MCStringIsGraphemeClusterBoundary(*t_family, 2));
}

TEST(graphemes, rules_can_change_after_a_string_is_made)
{
    // what a string caches about itself holds under both rules
    MCAutoStringRef t_joiner;
    MakeText({'a', ZWJ, 'b'}, &t_joiner);
    {
        LegacyBreaks t_rules(true);
        EXPECT_EQ(CountChars(*t_joiner), 3u);
    }
    {
        LegacyBreaks t_rules(false);
        EXPECT_EQ(CountChars(*t_joiner), 2u);
    }
}

// Where the chars of a text begin, and where the last one ends, by the rules as
// they are written down: each place is looked at on its own.
static std::vector<uindex_t> FindPlacesBetweenChars(const std::vector<unichar_t>& p_units)
{
    std::vector<codepoint_t> t_codepoints;
    std::vector<uindex_t> t_starts;
    for (size_t i = 0; i < p_units.size(); )
    {
        codepoint_t t_codepoint = p_units[i];
        size_t t_length = 1;
        if ((p_units[i] & 0xFC00) == 0xD800 && i + 1 < p_units.size() && (p_units[i + 1] & 0xFC00) == 0xDC00)
        {
            t_codepoint = MCStringSurrogatesToCodepoint(p_units[i], p_units[i + 1]);
            t_length = 2;
        }
        t_codepoints.push_back(t_codepoint);
        t_starts.push_back(uindex_t(i));
        i += t_length;
    }

    std::vector<uindex_t> t_places(1, 0);
    for (size_t i = 1; i < t_codepoints.size(); i++)
    {
        codepoint_t t_left = t_codepoints[i - 1], t_right = t_codepoints[i];
        bool t_ends = MCUnicodeIsGraphemeClusterBoundary(t_left, t_right);
        if (!MCUnicodeGetLegacyGraphemeBreaks())
        {
            if (MCUnicodeIsRegionalIndicator(t_left) && MCUnicodeIsRegionalIndicator(t_right))
            {
                // two by two, from the first one of the run on
                size_t t_first = i - 1;
                while (t_first > 0 && MCUnicodeIsRegionalIndicator(t_codepoints[t_first - 1]))
                    t_first--;
                t_ends = (i - t_first) % 2 == 0;
            }
            else if (t_left == ZWJ && MCUnicodeIsExtendedPictographic(t_right))
            {
                size_t t_joined = i - 1;
                while (t_joined > 0 && MCUnicodeIsGraphemeExtend(t_codepoints[t_joined - 1]))
                    t_joined--;
                if (t_joined > 0 && MCUnicodeIsExtendedPictographic(t_codepoints[t_joined - 1]))
                    t_ends = false;
            }
        }
        if (t_ends)
            t_places.push_back(t_starts[i]);
    }
    if (!p_units.empty())
        t_places.push_back(uindex_t(p_units.size()));
    return t_places;
}

static std::string ShowUnits(const std::vector<unichar_t>& p_units)
{
    std::string t_shown;
    char t_unit[8];
    for (unichar_t u : p_units)
    {
        snprintf(t_unit, sizeof(t_unit), "%04X ", unsigned(u));
        t_shown += t_unit;
    }
    return t_shown;
}

// Everything that is asked about the chars of a string is what the rules say.
static void CheckChars(MCStringRef p_string, const std::vector<unichar_t>& p_units, const char *p_how)
{
    SCOPED_TRACE(ShowUnits(p_units) + p_how + (MCUnicodeGetLegacyGraphemeBreaks() ? ", old rules" : ""));
    std::vector<uindex_t> t_places = FindPlacesBetweenChars(p_units);
    uindex_t t_length = uindex_t(p_units.size());
    uindex_t t_chars = uindex_t(t_places.size()) - 1;

    ASSERT_EQ(MCStringGetLength(p_string), t_length);
    ASSERT_EQ(CountChars(p_string), t_chars);

    MCRange t_range;
    for (uindex_t i = 0; i <= t_chars; i++)
        for (uindex_t t_count = 0; t_count <= 3; t_count++)
        {
            uindex_t t_last = MCMin(i + t_count, t_chars);
            ASSERT_TRUE(MCStringMapGraphemeIndices(p_string, MCRangeMake(i, t_count), t_range));
            EXPECT_EQ(t_range.offset, t_places[i]) << "char " << i;
            EXPECT_EQ(t_range.length, t_places[t_last] - t_places[i]) << t_count << " chars from " << i;
            ASSERT_TRUE(MCStringUnmapGraphemeIndices(p_string, MCRangeMakeMinMax(t_places[i], t_places[t_last]), t_range));
            EXPECT_EQ(t_range.offset, i);
            EXPECT_EQ(t_range.length, t_last - i);
        }
    ASSERT_TRUE(MCStringMapGraphemeIndices(p_string, MCRangeMake(t_chars + 2, 1), t_range));
    EXPECT_EQ(t_range.offset, t_length);
    EXPECT_EQ(t_range.length, 0u);

    for (uindex_t i = 0, t_next = 0; i <= t_length; i++)
    {
        bool t_is_place = t_next < t_places.size() && t_places[t_next] == i;
        EXPECT_EQ(MCStringIsGraphemeClusterBoundary(p_string, i), t_is_place) << "at " << i;
        if (t_is_place)
            t_next++;
    }

    for (uindex_t i = 0; i < t_chars; i++)
    {
        uindex_t t_after = MCStringGraphemeBreakIteratorAdvance(p_string, t_places[i]);
        EXPECT_EQ(t_after, i + 1 < t_chars ? t_places[i + 1] : uindex_t(kMCLocaleBreakIteratorDone)) << "after char " << i;
        // (At the start it says either that it is there or that there is nothing before.)
        uindex_t t_before = MCStringGraphemeBreakIteratorRetreat(p_string, t_places[i + 1]);
        EXPECT_EQ(i == 0 && t_before == kMCLocaleBreakIteratorDone ? 0 : t_before, t_places[i]) << "before " << t_places[i + 1];
    }

    std::vector<unichar_t> t_reversed;
    for (uindex_t i = t_chars; i > 0; i--)
        t_reversed.insert(t_reversed.end(), p_units.begin() + t_places[i - 1], p_units.begin() + t_places[i]);
    MCAutoStringRef t_expected, t_is;
    ASSERT_TRUE(MCStringCreateWithChars(t_reversed.data(), uindex_t(t_reversed.size()), &t_expected));
    ASSERT_TRUE(MCStringCopyReversed(p_string, &t_is));
    EXPECT_TRUE(MCStringIsEqualTo(*t_is, *t_expected, kMCStringOptionCompareExact)) << "reversed";
}

// Under both rules, and once more under the first: what was found out about a
// string stays right when they change.
static void CheckCharsUnderBothRules(MCStringRef p_string, const std::vector<unichar_t>& p_units, const char *p_how)
{
    for (bool t_legacy : { false, true, false })
    {
        LegacyBreaks t_rules(t_legacy);
        CheckChars(p_string, p_units, p_how);
    }
}

// Most characters are seen at once to be a char of their own, and all others are
// looked at more closely.
TEST(graphemes, each_way_to_ask_agrees_with_the_rules)
{
    static const codepoint_t s_some[] =
    {
        'a', 'b', ' ', '\r', '\n', 0, 0x00E9, 0x00AD, 0x00A9, 0x20AC, 0x03B1, 0x4E2D, 0x263A,
        0x0301, 0x05BC, 0x200C, ZWJ, 0xFE0F, 0x0903, 0x0600,
        0x1100, 0x1161, 0x11A8, 0xAC00, 0xAC01,
        MAN, WOMAN, 0x1F3FD, RI_G, RI_B, 0x10400, 0xE0067,
        // halves of a pair
        0xD83D, 0xDC68,
    };
    std::mt19937_64 t_random(20261226);
    for (int t_case = 0; t_case < 3000; t_case++)
    {
        // (some of them have few kinds of characters, so that these meet)
        size_t t_kinds = 1 + t_random() % 6;
        std::vector<codepoint_t> t_palette;
        while (t_palette.size() < t_kinds)
            t_palette.push_back(s_some[t_random() % (sizeof(s_some) / sizeof(s_some[0]))]);

        std::vector<unichar_t> t_units;
        size_t t_length = t_random() % 9;
        for (size_t i = 0; i < t_length; i++)
        {
            unichar_t t_unit[2];
            unsigned int t_count = MCStringCodepointToSurrogates(t_palette[t_random() % t_kinds], t_unit);
            t_units.insert(t_units.end(), t_unit, t_unit + t_count);
        }
        uindex_t t_count = uindex_t(t_units.size());

        MCAutoStringRef t_made;
        ASSERT_TRUE(MCStringCreateWithChars(t_units.data(), t_count, &t_made));
        CheckCharsUnderBothRules(*t_made, t_units, "made at once");

        // A string is looked at, and changes.
        uindex_t t_half = t_count == 0 ? 0 : uindex_t(t_random() % (t_count + 1));
        MCAutoStringRef t_grown;
        ASSERT_TRUE(MCStringCreateMutable(0, &t_grown));
        ASSERT_TRUE(MCStringAppendChars(*t_grown, t_units.data(), t_half));
        CountChars(*t_grown);
        ASSERT_TRUE(MCStringAppendChars(*t_grown, t_units.data() + t_half, t_count - t_half));
        CheckCharsUnderBothRules(*t_grown, t_units, "added to");

        static const unichar_t s_extra[] = { 'x', 0x0301, 0x03B1 };
        ASSERT_TRUE(MCStringInsertChars(*t_grown, t_half, s_extra, 3));
        CountChars(*t_grown);
        ASSERT_TRUE(MCStringRemove(*t_grown, MCRangeMake(t_half, 3)));
        CheckCharsUnderBothRules(*t_grown, t_units, "taken from");

        if (::testing::Test::HasFailure())
            break;
    }
}

// A Greek or a Chinese text is as simple as a plain one: each unit is a char. It
// took as long to find the last char of one as to read all of it, each time.
TEST(graphemes, what_is_known_about_a_text)
{
    MCAutoStringRef t_greek, t_chinese, t_korean, t_accent, t_emoji, t_half, t_was_greek;
    MakeText({0x3B1, ' ', 0x3B2, '\r', '\n', 0x20AC}, &t_greek);
    MakeText({0x4E2D, 0x6587, 0x3002}, &t_chinese);
    MakeText({0xAC00, 0xAC01, 0xD55C}, &t_korean);
    MakeText({0x3B1, 'e', 0x301, 0x3B1}, &t_accent);
    MakeText({'a', MAN, 0x3B1}, &t_emoji);
    MakeText({'a', 0xD83D, 0x3B1}, &t_half);

    EXPECT_TRUE(MCStringIsTrivial(*t_greek));
    EXPECT_TRUE(MCStringIsBasic(*t_greek));
    EXPECT_FALSE(MCStringCanBeNative(*t_greek));
    EXPECT_TRUE(MCStringIsTrivial(*t_chinese));
    EXPECT_TRUE(MCStringIsTrivial(*t_korean));
    EXPECT_FALSE(MCStringIsTrivial(*t_accent));
    EXPECT_TRUE(MCStringIsBasic(*t_accent));
    EXPECT_FALSE(MCStringIsTrivial(*t_emoji));
    EXPECT_FALSE(MCStringIsBasic(*t_emoji));
    EXPECT_TRUE(MCStringIsBasic(*t_half));

    // It is asked again after a change.
    ASSERT_TRUE(MCStringMutableCopy(*t_greek, &t_was_greek));
    EXPECT_TRUE(MCStringIsTrivial(*t_was_greek));
    ASSERT_TRUE(MCStringAppendChar(*t_was_greek, 0x301));
    EXPECT_FALSE(MCStringIsTrivial(*t_was_greek));
    ASSERT_TRUE(MCStringRemove(*t_was_greek, MCRangeMake(MCStringGetLength(*t_was_greek) - 1, 1)));
    EXPECT_TRUE(MCStringIsTrivial(*t_was_greek));
    EXPECT_FALSE(MCStringCanBeNative(*t_was_greek));
}

// Which units can join the one beside them is looked up, and the rules are only asked
// about these. (They ask no more of a character than its property says, so one of each
// property is enough to be beside it.)
TEST(graphemes, a_unit_that_joins_none)
{
    static const unichar_t s_beside[] =
    {
        'a', '\r', '\n', 0, 0x0301, ZWJ, 0x0903, 0x0600, 0x1100, 0x1161, 0x11A8, 0xAC00, 0xAC01, 0x2764,
    };
    uindex_t t_plain = 0;
    for (uint32_t u = 0; u < 0x10000; u++)
    {
        unichar_t t_unit = unichar_t(u);
        uint8_t t_info = MCUnicodeGetUnitInfo(t_unit);
        char_t t_native;
        ASSERT_EQ((t_info & kMCUnicodeUnitIsNative) != 0, MCUnicodeCharMapToNative(t_unit, t_native)) << u;
        ASSERT_EQ(MCUnicodeGetUnitInfo(t_unit), t_info) << u;
        if (MCUnicodeIsPlainBoundary(t_unit, t_unit))
            t_plain++;
        if (u >= 0xD800 && u < 0xE000)
        {
            ASSERT_FALSE(MCUnicodeIsPlainBoundary(t_unit, 'a')) << u;
            ASSERT_FALSE(MCUnicodeIsPlainBoundary('a', t_unit)) << u;
            continue;
        }
        for (unichar_t t_beside : s_beside)
            for (bool t_legacy : { false, true })
            {
                LegacyBreaks t_rules(t_legacy);
                ASSERT_TRUE(!MCUnicodeIsPlainBoundary(t_unit, t_beside) ||
                            MCUnicodeIsGraphemeClusterBoundary(t_unit, t_beside)) << u << " and " << t_beside;
                ASSERT_TRUE(!MCUnicodeIsPlainBoundary(t_beside, t_unit) ||
                            MCUnicodeIsGraphemeClusterBoundary(t_beside, t_unit)) << t_beside << " and " << u;
            }
        if ((t_info & kMCUnicodeUnitIsNative) != 0)
            for (unichar_t t_beside : { unichar_t('a'), unichar_t('\n'), unichar_t(0x3B1), unichar_t(0x4E2D), unichar_t(0xAC00) })
            {
                ASSERT_TRUE(MCUnicodeIsPlainBoundary(t_unit, t_beside)) << u;
                ASSERT_TRUE(MCUnicodeIsPlainBoundary(t_beside, t_unit)) << u;
            }
    }
    // (nearly all but the accents and the halves of pairs)
    EXPECT_GT(t_plain, 60000u);

    // A flag, and an emoji that is joined to another one
    EXPECT_FALSE(MCUnicodeIsPlainBoundary(ZWJ, 0x2764));
    EXPECT_FALSE(MCUnicodeIsPlainBoundary(0x2764, ZWJ));
    // Korean: syllables stay apart, and letters make one
    EXPECT_TRUE(MCUnicodeIsPlainBoundary(0xAC00, 0xD55C));
    EXPECT_FALSE(MCUnicodeIsPlainBoundary(0x1100, 0x1161));
    EXPECT_FALSE(MCUnicodeIsPlainBoundary(0xAC00, 0x11A8));
}

// All that a string knows of itself is true.
static void CheckWhatItKnows(MCStringRef p_string, const std::vector<unichar_t>& p_units)
{
    const __MCString *self = p_string;
    if ((self->flags & kMCStringFlagIsIndirect) != 0)
        self = self->string;

    bool t_is_native = true, t_has_pair = false, t_is_trivial = true;
    std::vector<bool> t_ends;
    for (size_t i = 0; i < p_units.size(); i++)
    {
        char_t t_native;
        t_is_native = t_is_native && MCUnicodeCharMapToNative(p_units[i], t_native);
        if (i == 0)
            continue;
        unichar_t t_left = p_units[i - 1], t_right = p_units[i];
        bool t_has_half = (t_left & 0xF800) == 0xD800 || (t_right & 0xF800) == 0xD800;
        t_has_pair = t_has_pair || ((t_left & 0xFC00) == 0xD800 && (t_right & 0xFC00) == 0xDC00);
        t_ends.push_back(!t_has_half && MCUnicodeIsGraphemeClusterBoundaryUnderAllRules(t_left, t_right));
        t_is_trivial = t_is_trivial && t_ends.back();
    }

    ASSERT_EQ(self->char_count, p_units.size());
    if ((self->flags & kMCStringFlagIsNotNative) == 0)
    {
        ASSERT_TRUE(t_is_native);
        return;
    }
    EXPECT_FALSE((self->flags & kMCStringFlagCanBeNative) != 0 && !t_is_native);
    EXPECT_FALSE((self->flags & kMCStringFlagCantBeNative) != 0 && t_is_native);
    EXPECT_FALSE((self->flags & kMCStringFlagIsBasic) != 0 && t_has_pair);
    EXPECT_FALSE((self->flags & kMCStringFlagIsTrivial) != 0 && !t_is_trivial);
    if ((self->flags & (kMCStringFlagIsTrivial | kMCStringFlagHasNumber)) != 0)
        return;

    uindex_t t_start = self->knowledge.known_at_start, t_end = self->knowledge.known_at_end;
    ASSERT_LE(t_start, t_ends.size());
    ASSERT_LE(t_end, t_ends.size());
    for (uindex_t i = 0; i < t_start; i++)
        EXPECT_TRUE(t_ends[i]) << "place " << i << " of " << t_start << " at the start";
    for (uindex_t i = 0; i < t_end; i++)
        EXPECT_TRUE(t_ends[t_ends.size() - 1 - i]) << "place " << i << " of " << t_end << " at the end";
    EXPECT_TRUE((self->flags & kMCStringFlagHasLongChar) == 0 || (t_start < t_ends.size() && !t_ends[t_start]));
}

// A string is changed in every way there is, and between the changes it is asked for
// this and that: each answer is that of the characters it has at that time. (What was
// found out about them stays, as far as the change leaves them alone.)
TEST(graphemes, changes_and_questions)
{
    static const unichar_t s_plain[] = { 'a', '1', ' ', '\n', 0xE9, 0x3B1, 0x4E2D, 0xAC00 };
    static const unichar_t s_joining[] = { 0x301, ZWJ, 0x903, 0x600, 0x1100, 0x1161, 0x2764, 0xD83D, 0xDC68, 0xDDEC };
    std::mt19937_64 t_random(20261227);
    auto Below = [&](size_t p_count) { return uindex_t(t_random() % p_count); };

    for (int t_case = 0; t_case < 1500; t_case++)
    {
        MCAutoStringRef t_string;
        ASSERT_TRUE(MCStringCreateMutable(0, &t_string));
        std::vector<unichar_t> t_units;
        std::string t_story;
        // (some have native characters only, some none that join others, and in the
        // others these are rare, so that there is something to know)
        unsigned int t_kind = Below(4);
        LegacyBreaks t_rules(Below(3) == 0);

        for (int t_step = 0; t_step < 40; t_step++)
        {
            uindex_t t_count = uindex_t(t_units.size());
            unichar_t t_new[4];
            uindex_t t_new_count = Below(5);
            bool t_is_native = true;
            for (uindex_t i = 0; i < t_new_count; i++)
            {
                if (t_kind == 3 && Below(5) == 0)
                    t_new[i] = s_joining[Below(sizeof(s_joining) / sizeof(s_joining[0]))];
                else
                    t_new[i] = s_plain[Below(t_kind == 0 ? 5 : 8)];
                char_t t_native;
                t_is_native = t_is_native && MCUnicodeCharMapToNative(t_new[i], t_native);
            }
            char_t t_new_native[4];
            if (t_is_native)
                for (uindex_t i = 0; i < t_new_count; i++)
                    MCUnicodeCharMapToNative(t_new[i], t_new_native[i]);
            t_is_native = t_is_native && Below(2) == 0;

            // (at either end more often than in the middle)
            uindex_t t_at = Below(3) == 0 ? 0 : Below(2) == 0 ? t_count : Below(t_count + 1);
            uindex_t t_gone = MCMin(Below(4), t_count - t_at);
            bool t_done = true;
            unsigned int t_change = Below(8);
            switch (t_change)
            {
                case 0:
                case 1:
                    t_at = t_count;
                    t_gone = 0;
                    t_done = t_is_native ? MCStringAppendNativeChars(*t_string, t_new_native, t_new_count)
                                         : MCStringAppendChars(*t_string, t_new, t_new_count);
                    break;
                case 2:
                    t_at = t_gone = 0;
                    t_done = t_is_native ? MCStringPrependNativeChars(*t_string, t_new_native, t_new_count)
                                         : MCStringPrependChars(*t_string, t_new, t_new_count);
                    break;
                case 3:
                    t_gone = 0;
                    t_done = t_is_native ? MCStringInsertNativeChars(*t_string, t_at, t_new_native, t_new_count)
                                         : MCStringInsertChars(*t_string, t_at, t_new, t_new_count);
                    break;
                case 4:
                {
                    MCAutoStringRef t_text;
                    t_done = (t_is_native ? MCStringCreateWithNativeChars(t_new_native, t_new_count, &t_text)
                                          : MCStringCreateWithChars(t_new, t_new_count, &t_text)) &&
                             MCStringReplace(*t_string, MCRangeMake(t_at, t_gone), *t_text);
                    break;
                }
                case 5:
                case 6:
                    if (t_at == t_count && t_count > 0)
                        t_at -= MCMin(t_count, 1 + Below(3)), t_gone = t_count - t_at;
                    t_new_count = 0;
                    t_done = MCStringRemove(*t_string, MCRangeMake(t_at, t_gone));
                    break;
                default:
                {
                    // Another string takes over what it is, or a part of it, or puts two together.
                    t_new_count = 0;
                    MCAutoStringRef t_other;
                    unsigned int t_way = Below(4);
                    if (t_way == 0)
                    {
                        t_gone = 0;
                        t_done = MCStringMutableCopy(*t_string, &t_other);
                    }
                    else if (t_way == 1)
                    {
                        t_at = 0;
                        t_gone = MCMin(t_gone, t_count);
                        t_done = MCStringMutableCopySubstring(*t_string, MCRangeMake(t_gone, t_count - t_gone), &t_other);
                    }
                    else
                    {
                        MCAutoStringRef t_first, t_second, t_both;
                        t_done = MCStringCopySubstring(*t_string, MCRangeMake(0, t_at), &t_first) &&
                                 MCStringCopySubstring(*t_string, MCRangeMake(t_at + t_gone, t_count - t_at - t_gone), &t_second) &&
                                 (t_way == 2 ? MCStringCreateWithStrings(&t_both, *t_first, *t_second)
                                             : MCStringCreateWithStringsAndSeparator(&t_both, 0x3B2, *t_first, *t_second)) &&
                                 MCStringMutableCopy(*t_both, &t_other);
                        if (t_way == 3)
                        {
                            t_new[0] = 0x3B2;
                            t_new_count = 1;
                        }
                    }
                    if (t_done)
                        t_string.Reset(*t_other);
                    break;
                }
            }
            ASSERT_TRUE(t_done);
            t_units.erase(t_units.begin() + t_at, t_units.begin() + t_at + t_gone);
            t_units.insert(t_units.begin() + t_at, t_new, t_new + t_new_count);
            t_count = uindex_t(t_units.size());

            char t_part[80];
            snprintf(t_part, sizeof(t_part), "change %u at %u: %u away, %u new; ", t_change, t_at, t_gone, t_new_count);
            t_story += t_part;
            SCOPED_TRACE(t_story + ShowUnits(t_units));
            CheckWhatItKnows(*t_string, t_units);

            std::vector<uindex_t> t_places = FindPlacesBetweenChars(t_units);
            uindex_t t_chars = uindex_t(t_places.size()) - 1;
            for (unsigned int t_questions = Below(4); t_questions > 0; t_questions--)
            {
                uindex_t t_char = Below(3) == 0 ? 0 : Below(2) == 0 ? t_chars : Below(t_chars + 1);
                uindex_t t_to = t_char + Below(t_chars - t_char + 1);
                unsigned int t_question = Below(11);
                snprintf(t_part, sizeof(t_part), "question %u about char %u to %u; ", t_question, t_char, t_to);
                t_story += t_part;
                SCOPED_TRACE(t_part);
                MCRange t_range;
                switch (t_question)
                {
                    case 0:
                    case 1:
                        ASSERT_TRUE(MCStringMapGraphemeIndices(*t_string, MCRangeMakeMinMax(t_char, t_to), t_range));
                        EXPECT_EQ(t_range.offset, t_places[t_char]);
                        EXPECT_EQ(t_range.length, t_places[t_to] - t_places[t_char]);
                        break;
                    case 2:
                    case 3:
                        ASSERT_TRUE(MCStringUnmapGraphemeIndices(*t_string, MCRangeMakeMinMax(t_places[t_char], t_places[t_to]), t_range));
                        EXPECT_EQ(t_range.offset, t_char);
                        EXPECT_EQ(t_range.length, t_to - t_char);
                        break;
                    case 4:
                        EXPECT_EQ(MCStringCountChars(*t_string, kMCCharChunkTypeGrapheme, MCRangeMakeMinMax(t_places[t_char], t_places[t_to])), t_to - t_char);
                        break;
                    case 5:
                        if (t_char == t_chars)
                            break;
                        EXPECT_EQ(MCStringGraphemeBreakIteratorAdvance(*t_string, t_places[t_char]),
                                  t_char + 1 < t_chars ? t_places[t_char + 1] : uindex_t(kMCLocaleBreakIteratorDone));
                        break;
                    case 6:
                        if (t_char < 2)
                            break;
                        EXPECT_EQ(MCStringGraphemeBreakIteratorRetreat(*t_string, t_places[t_char]), t_places[t_char - 1]);
                        break;
                    case 7:
                    {
                        uindex_t t_place = Below(t_count + 1);
                        bool t_is_place = false;
                        for (uindex_t t_it : t_places)
                            t_is_place = t_is_place || t_it == t_place;
                        EXPECT_EQ(MCStringIsGraphemeClusterBoundary(*t_string, t_place), t_is_place) << "at " << t_place;
                        break;
                    }
                    case 8:
                    {
                        // (the same for codepoints)
                        std::vector<uindex_t> t_starts;
                        for (uindex_t i = 0; i < t_count; i++)
                            if (i == 0 || (t_units[i - 1] & 0xFC00) != 0xD800 || (t_units[i] & 0xFC00) != 0xDC00)
                                t_starts.push_back(i);
                        uindex_t t_codepoints = uindex_t(t_starts.size());
                        t_starts.push_back(t_count);
                        uindex_t t_from = Below(t_codepoints + 1), t_end = t_from + Below(t_codepoints - t_from + 1);
                        if (Below(2) == 0)
                        {
                            EXPECT_EQ(MCStringCountChars(*t_string, kMCCharChunkTypeCodepoint, MCRangeMakeMinMax(t_starts[t_from], t_starts[t_end])), t_end - t_from);
                            ASSERT_TRUE(MCStringUnmapCodepointIndices(*t_string, MCRangeMakeMinMax(t_starts[t_from], t_starts[t_end]), t_range));
                            EXPECT_EQ(t_range.offset, t_from);
                            EXPECT_EQ(t_range.length, t_end - t_from);
                        }
                        else
                        {
                            ASSERT_TRUE(MCStringMapCodepointIndices(*t_string, MCRangeMakeMinMax(t_from, t_end), t_range));
                            EXPECT_EQ(t_range.offset, t_starts[t_from]);
                            EXPECT_EQ(t_range.length, t_starts[t_end] - t_starts[t_from]);
                        }
                        EXPECT_TRUE(Below(4) != 0 || MCStringIsBasic(*t_string) == (t_codepoints == t_count));
                        break;
                    }
                    case 9:
                    {
                        bool t_native = true;
                        for (unichar_t t_unit : t_units)
                        {
                            char_t t_as_native;
                            t_native = t_native && MCUnicodeCharMapToNative(t_unit, t_as_native);
                        }
                        EXPECT_EQ(MCStringCanBeNative(*t_string), t_native);
                        break;
                    }
                    default:
                        // (it is only said of a string that is trivial under both rules)
                        EXPECT_TRUE(!MCStringIsTrivial(*t_string) || t_chars == t_count);
                        break;
                }
                CheckWhatItKnows(*t_string, t_units);
            }
            if (::testing::Test::HasFailure())
                return;
        }
    }
}
