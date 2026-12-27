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


// The lists that text is put together with (MCListRef): each new part comes
// behind a delimiter. And the sets of small numbers (MCSetRef).

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"

static void ExpectText(MCListRef p_list, const char *p_text)
{
    MCAutoStringRef t_text;
    ASSERT_TRUE(MCListCopyAsString(p_list, &t_text));
    EXPECT_TRUE(MCStringIsEqualToCString(*t_text, p_text, kMCStringOptionCompareExact))
        << MCStringGetCString(*t_text) << " is not " << p_text;
}

TEST(list, each_kind_of_part)
{
    MCAutoListRef t_list;
    ASSERT_TRUE(MCListCreateMutable(',', &t_list));
    EXPECT_TRUE(MCListIsEmpty(*t_list));
    ExpectText(*t_list, "");

    MCAutoNumberRef t_number;
    ASSERT_TRUE(MCNumberCreateWithInteger(12, &t_number));
    ASSERT_TRUE(MCListAppend(*t_list, MCSTR("text")));
    EXPECT_FALSE(MCListIsEmpty(*t_list));
    ASSERT_TRUE(MCListAppend(*t_list, MCNAME("name")));
    ASSERT_TRUE(MCListAppend(*t_list, *t_number));
    ASSERT_TRUE(MCListAppend(*t_list, kMCTrue));
    ASSERT_TRUE(MCListAppend(*t_list, kMCEmptyString));
    ASSERT_TRUE(MCListAppendFormat(*t_list, "%d%%", 5));
    ASSERT_TRUE(MCListAppendNativeChars(*t_list, (const char_t *)"chars", 5));
    ASSERT_TRUE(MCListAppendSubstring(*t_list, MCSTR("abcdef"), MCRangeMake(2, 3)));
    ExpectText(*t_list, "text,name,12,true,,5%,chars,cde");

    MCAutoListRef t_lines;
    ASSERT_TRUE(MCListCreateMutable(MCSTR(" and "), &t_lines));
    ASSERT_TRUE(MCListAppend(*t_lines, *t_list));
    ASSERT_TRUE(MCListAppend(*t_lines, kMCEmptyList));
    ASSERT_TRUE(MCListAppend(*t_lines, MCSTR("more")));
    ExpectText(*t_lines, "text,name,12,true,,5%,chars,cde and  and more");
}

TEST(list, a_copy_stays_as_it_is)
{
    MCAutoListRef t_list;
    ASSERT_TRUE(MCListCreateMutable('\n', &t_list));
    MCAutoListRef t_empty;
    ASSERT_TRUE(MCListCopy(*t_list, &t_empty));
    ASSERT_TRUE(MCListAppend(*t_list, MCSTR("one")));
    MCAutoListRef t_copy;
    ASSERT_TRUE(MCListCopy(*t_list, &t_copy));
    ASSERT_TRUE(MCListAppend(*t_list, MCSTR("two")));

    ExpectText(*t_empty, "");
    ExpectText(*t_copy, "one");
    ExpectText(*t_list, "one\ntwo");

    // One that nothing can change any more is its own copy
    MCAutoListRef t_again;
    ASSERT_TRUE(MCListCopy(*t_copy, &t_again));
    EXPECT_EQ(*t_copy, *t_again);

    // And one that nothing else holds becomes the copy
    MCListRef t_only, t_kept;
    ASSERT_TRUE(MCListCreateMutable('\n', t_only));
    ASSERT_TRUE(MCListAppend(t_only, MCSTR("three")));
    ASSERT_TRUE(MCListCopyAndRelease(t_only, t_kept));
    EXPECT_EQ(t_only, t_kept);
    ExpectText(t_kept, "three");
    MCValueRelease(t_kept);
}

TEST(list, can_be_put_into_itself)
{
    MCAutoListRef t_list;
    ASSERT_TRUE(MCListCreateMutable(',', &t_list));
    ASSERT_TRUE(MCListAppend(*t_list, MCSTR("a")));
    ASSERT_TRUE(MCListAppend(*t_list, MCSTR("b")));
    ASSERT_TRUE(MCListAppend(*t_list, *t_list));
    ExpectText(*t_list, "a,b,a,b");
}

TEST(set, all_the_elements_of_a_limb)
{
    MCAutoSetRef t_set;
    ASSERT_TRUE(MCSetCreateMutable(&t_set));
    for (uindex_t i = 0; i < 70; i++)
        ASSERT_TRUE(MCSetIncludeIndex(*t_set, i));
    for (uindex_t i = 0; i < 70; i += 31)
        ASSERT_TRUE(MCSetExcludeIndex(*t_set, i));
    for (uindex_t i = 0; i < 100; i++)
        EXPECT_EQ(i < 70 && i % 31 != 0, MCSetContainsIndex(*t_set, i)) << i;
}
