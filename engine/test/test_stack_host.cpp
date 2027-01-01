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

#include "engine_with_objects.h"

#include "button.h"
#include "chunk.h"
#include "exec.h"
#include "lockmessages.h"
#include "stack-host.h"

#include <vector>

// What stacks ask of the rest of the engine (stack-host.h), and what they do with the answers. The
// engine's own answers are in the script tests ("find ... in field", stackFiles, stacks that are
// named by their file, in tests/lcs/core/interface); here a test gives its own.

namespace
{

class TestHost : public OXTStackHost
{
public:
	std::vector<std::string> looked_for;
	std::string there;
	OXTStack *loaded = nil;
	int resolved = 0;
	OXTChunk *expression = nil;
	OXTObject *object = nil;
	uint32_t card_id = 0;
	std::vector<OXTStack *> forgotten;

	bool GetObject(OXTChunk *p_expression, OXTExecContext& ctxt, OXTObject*& r_object, uint32_t& r_card_id) override
	{
		resolved += 1;
		expression = p_expression;
		if (object == nil)
			return false;
		r_object = object;
		r_card_id = card_id;
		return true;
	}

	bool LoadStack(OXTStringRef p_filename, OXTStack*& r_stack) override
	{
		OXTAutoStringRefAsUTF8String t_name;
		if (!t_name . Lock(p_filename))
			return false;
		looked_for . push_back(*t_name);
		if (there != *t_name)
			return false;
		r_stack = loaded;
		return true;
	}

	void ForgetEvents(OXTStack *p_stack) override
	{
		forgotten . push_back(p_stack);
	}
};

class stack_host : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		// (no script is told of what is made and done here)
		OXTMessagesSetLocked(true);
		m_stack = add_stack("Host");
		OXTStackSetHost(&m_host);
	}

	void TearDown() override
	{
		OXTEngineConnectStacks();
		OXTMessagesSetLocked(false);
		EngineWithObjects::TearDown();
	}

	OXTStack *add_stack(const char *p_name)
	{
		OXTStack *t_stack = make_stack();
		t_stack -> setparent(OXTdispatcher);
		t_stack -> setname_cstring(p_name);
		t_stack -> appendcard(make_card(t_stack, "a"));
		OXTdispatcher -> appendstack(t_stack);
		return t_stack;
	}

	OXTStack *find(const char *p_name)
	{
		OXTNewAutoNameRef t_name;
		OXTMust(OXTNameCreateWithNativeChars((const char_t *)p_name, OXTCStringLength(p_name), &t_name));
		return m_stack -> findstackname(*t_name);
	}

	// "mark cards by finding ... in" an expression, which the host has to know
	int cards_with(const char *p_text)
	{
		OXTAutoStringRef t_text;
		OXTMust(OXTStringCreateWithCString(p_text, &t_text));
		OXTExecContext ctxt(m_stack, nil, nil);
		m_stack -> markfind(ctxt, FM_NORMAL, *t_text, &m_expression, True);
		int t_count = 0;
		OXTCard *t_card = m_stack -> getcards();
		do
		{
			t_count += t_card -> getmark() ? 1 : 0;
			t_card = t_card -> next();
		}
		while (t_card != m_stack -> getcards());
		return t_count;
	}

	TestHost m_host;
	OXTStack *m_stack = nil;
	OXTChunk m_expression {False};
};

}

TEST_F(stack_host, a_stack_that_is_open_is_found_without_a_file)
{
	OXTStack *t_other = add_stack("Other");
	EXPECT_EQ(t_other, find("Other"));
	EXPECT_EQ(t_other, find("other"));
	EXPECT_EQ(m_stack, find("Host"));
	EXPECT_EQ(t_other, OXTdispatcher -> findstackname(t_other -> getname()));
	EXPECT_EQ(0u, m_host . looked_for . size());
}

TEST_F(stack_host, a_name_that_no_stack_has_is_a_file_or_begins_the_name_of_one)
{
	EXPECT_EQ(nullptr, find("My (New) Stack"));
	EXPECT_EQ((std::vector<std::string>{"My (New) Stack", "my__new__stack.mc", "my__new__stack.rev"}), m_host . looked_for);

	// The first that is there is the stack
	m_host . looked_for . clear();
	m_host . loaded = add_stack("Other");
	m_host . there = "my__new__stack.mc";
	EXPECT_EQ(m_host . loaded, find("My (New) Stack"));
	EXPECT_EQ(2u, m_host . looked_for . size());
}

TEST_F(stack_host, the_stack_files_of_a_stack_come_before_a_file_of_that_name)
{
	m_stack -> setstackfiles(OXTSTR("Other,/somewhere/other.oxtstack"));
	m_host . loaded = add_stack("Its main stack");
	m_host . there = "/somewhere/other.oxtstack";
	EXPECT_EQ(m_host . loaded, find("Other"));
	EXPECT_EQ((std::vector<std::string>{"/somewhere/other.oxtstack"}), m_host . looked_for);

	// If the file is gone, the name is looked for as any other
	m_host . looked_for . clear();
	m_host . there = "";
	EXPECT_EQ(nullptr, find("Other"));
	ASSERT_EQ(4u, m_host . looked_for . size());
	EXPECT_EQ("/somewhere/other.oxtstack", m_host . looked_for[0]);
	EXPECT_EQ("Other", m_host . looked_for[1]);
}

TEST_F(stack_host, what_is_searched_is_asked_for_on_each_card)
{
	m_stack -> appendcard(make_card(m_stack, "b"));
	m_stack -> appendcard(make_card(m_stack, "c"));

	// There is no such field
	EXPECT_EQ(0, cards_with("word"));
	EXPECT_EQ(3, m_host . resolved);
	EXPECT_EQ(&m_expression, m_host . expression);

	// What is there is no field
	OXTButton *t_button = new OXTButton;
	t_button -> setparent(m_stack -> getcards());
	m_stack -> appendcontrol(t_button);
	m_stack -> getcards() -> newcontrol(t_button, False);
	m_host . object = t_button;
	EXPECT_EQ(0, cards_with("word"));
	EXPECT_EQ(6, m_host . resolved);

	// A field of another card is not searched
	m_host . card_id = 5;
	EXPECT_EQ(0, cards_with("word"));
	EXPECT_EQ(9, m_host . resolved);
}

TEST_F(stack_host, no_event_waits_for_a_stack_that_is_deleted)
{
	OXTStack *t_other = add_stack("Other");
	EXPECT_EQ(0u, m_host . forgotten . size());
	remove(t_other);
	ASSERT_LE(1u, m_host . forgotten . size());
	for (OXTStack *t_stack : m_host . forgotten)
		EXPECT_EQ(t_other, t_stack);
}
