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

#include "prefix.h"

#include "nomemory.h"

#include "../../libbrowser/src/libbrowser_internal.h"

#include <stdlib.h>
#include <string>

// What a page calls a script's handler with: lists and dictionaries of libbrowser's own. A page
// decides how much there is of it, so there can be too little memory for it at any place

namespace
{

// The request for memory that fails: the first, the second, ... None does if this is 0
unsigned s_missing = 0;
unsigned s_asked = 0;
// How many pieces of memory there are
long s_pieces = 0;

bool allocate(size_t p_size, void *&r_piece)
{
	if (++s_asked == s_missing)
		return false;
	r_piece = malloc(p_size);
	s_pieces++;
	return r_piece != nullptr;
}

bool reallocate(void *p_piece, size_t p_size, void *&r_piece)
{
	if (p_piece == nullptr)
		return allocate(p_size, r_piece);
	if (++s_asked == s_missing)
		return false;
	r_piece = realloc(p_piece, p_size);
	return r_piece != nullptr;
}

void deallocate(void *p_piece)
{
	if (p_piece != nullptr)
		s_pieces--;
	free(p_piece);
}

class browser_values : public ::testing::Test
{
protected:
	void SetUp(void) override
	{
		s_missing = s_asked = 0;
		s_pieces = 0;
		OXTBrowserLibrarySetAllocator(allocate);
		OXTBrowserLibrarySetReallocator(reallocate);
		OXTBrowserLibrarySetDeallocator(deallocate);
	}

	void TearDown(void) override
	{
		OXTBrowserLibrarySetAllocator(nullptr);
		OXTBrowserLibrarySetReallocator(nullptr);
		OXTBrowserLibrarySetDeallocator(nullptr);
		is_script_told();
	}

	// Whether the running statement would be told that there was no memory. Once
	static bool is_script_told(void)
	{
		bool t_is_told = OXTMemoryHasFailed();
		OXTMemoryRecover();
		OXTNoMemoryForget();
		return t_is_told;
	}

	// Runs p_step without the first piece of memory that it asks for, then without the second, and
	// so on until it has all. Each time but the last it has to fail, and to keep nothing
	template <typename Step>
	void without_each_piece(Step p_step)
	{
		for (s_missing = 1; s_missing < 10000; s_missing++)
		{
			s_asked = 0;
			bool t_is_done = p_step();
			ASSERT_EQ(s_pieces, 0) << "without piece " << s_missing;
			if (s_asked < s_missing)
			{
				EXPECT_TRUE(t_is_done);
				EXPECT_GT(s_missing, 10u);
				return;
			}
			ASSERT_FALSE(t_is_done) << "without piece " << s_missing;
		}
		FAIL() << "it has no end";
	}
};

// [true, 7, 0.5, "text", ["one"], {"key": "one", "list": ["one"]}]
bool make_list(OXTBrowserListRef &r_list)
{
	OXTBrowserAutoList t_list, t_inner;
	OXTBrowserAutoDictionary t_dictionary;
	if (!OXTBrowserListCreate(&t_list) ||
		!OXTBrowserListCreate(&t_inner) ||
		!OXTBrowserListAppendUTF8String(*t_inner, "one") ||
		!OXTBrowserDictionaryCreate(&t_dictionary) ||
		!OXTBrowserDictionarySetUTF8String(*t_dictionary, "key", "one") ||
		!OXTBrowserDictionarySetList(*t_dictionary, "list", *t_inner) ||
		!OXTBrowserListAppendBoolean(*t_list, true) ||
		!OXTBrowserListAppendInteger(*t_list, 7) ||
		!OXTBrowserListAppendDouble(*t_list, 0.5) ||
		!OXTBrowserListAppendUTF8String(*t_list, "text") ||
		!OXTBrowserListAppendList(*t_list, *t_inner) ||
		!OXTBrowserListAppendDictionary(*t_list, *t_dictionary))
		return false;
	r_list = t_list.Take();
	return true;
}

// Whether that is what a list has
void expect_list(OXTBrowserListRef p_list)
{
	uint32_t t_size = 0;
	bool t_boolean = false;
	int32_t t_integer = 0;
	double t_number = 0;
	OXTBrowserAutoString t_text, t_one, t_other;
	OXTBrowserListRef t_inner = nil;
	OXTBrowserDictionaryRef t_dictionary = nil;
	ASSERT_TRUE(OXTBrowserListGetSize(p_list, t_size));
	EXPECT_EQ(t_size, 6u);
	EXPECT_TRUE(OXTBrowserListGetBoolean(p_list, 0, t_boolean) && t_boolean);
	EXPECT_TRUE(OXTBrowserListGetInteger(p_list, 1, t_integer) && t_integer == 7);
	EXPECT_TRUE(OXTBrowserListGetDouble(p_list, 2, t_number) && t_number == 0.5);
	ASSERT_TRUE(OXTBrowserListGetUTF8String(p_list, 3, &t_text));
	EXPECT_STREQ(*t_text, "text");
	ASSERT_TRUE(OXTBrowserListGetList(p_list, 4, t_inner));
	ASSERT_TRUE(OXTBrowserListGetUTF8String(t_inner, 0, &t_one));
	EXPECT_STREQ(*t_one, "one");
	ASSERT_TRUE(OXTBrowserListGetDictionary(p_list, 5, t_dictionary));
	ASSERT_TRUE(OXTBrowserDictionaryGetUTF8String(t_dictionary, "key", &t_other));
	EXPECT_STREQ(*t_other, "one");
	EXPECT_FALSE(OXTBrowserDictionaryGetUTF8String(t_dictionary, "nothing", &t_other));
}

}

TEST_F(browser_values, a_list_keeps_what_it_gets)
{
	{
		OXTBrowserAutoList t_list;
		ASSERT_TRUE(make_list(&t_list));
		expect_list(*t_list);
	}
	EXPECT_EQ(s_pieces, 0);
}

TEST_F(browser_values, a_list_without_memory)
{
	without_each_piece([]() {
		OXTBrowserAutoList t_list;
		return make_list(&t_list);
	});
}

#ifdef __LINUX__
// The page's process sends it as JSON on Linux
TEST_F(browser_values, a_list_that_is_sent)
{
	const char *t_sent = "[true, 7, 0.5, \"text\", [\"one\"], {\"key\": \"one\", \"list\": [\"one\"]}]";
	{
		OXTBrowserAutoList t_list;
		ASSERT_TRUE(OXTBrowserListCreateFromJSON(t_sent, &t_list));
		expect_list(*t_list);
	}
	EXPECT_EQ(s_pieces, 0);

	without_each_piece([t_sent]() {
		OXTBrowserAutoList t_list;
		bool t_is_done = OXTBrowserListCreateFromJSON(t_sent, &t_list);
		// The page's process gets no answer, so the script is told
		EXPECT_EQ(is_script_told(), !t_is_done);
		return t_is_done;
	});
}

TEST_F(browser_values, what_is_no_list_is_refused)
{
	std::string t_deep(100000, '[');
	for (const char *t_sent : {"", "7", "[", "[1", "[1,", "[1,]", "[\"a]", "[{\"a\"}]", "[{\"a\": 1]", "[1] 2", t_deep.c_str()})
	{
		OXTBrowserAutoList t_list;
		EXPECT_FALSE(OXTBrowserListCreateFromJSON(t_sent, &t_list)) << std::string(t_sent, 0, 20);
		EXPECT_EQ(*t_list, nullptr);
		EXPECT_FALSE(is_script_told());
	}
	EXPECT_EQ(s_pieces, 0);
}
#endif
