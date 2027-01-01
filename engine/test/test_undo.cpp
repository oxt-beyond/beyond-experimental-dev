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

#include <functional>
#include <string>

// The records of what can be undone (undolst.h), with objects that only write down what is
// asked of them. What it does to text and to controls is in
// tests/lcs/core/field/undo-text.livecodescript and
// tests/lcs/core/interface/undo-controls.livecodescript.

namespace
{

class Thing : public OXTObject
{
public:
	Thing(char p_name, std::string& r_log)
		: m_name(p_name), m_log(r_log)
	{
	}

	~Thing(void) override
	{
		m_log += '~';
		m_log += m_name;
		m_log += ' ';
	}

	bool visit_self(OXTObjectVisitor *) override
	{
		return true;
	}

	void undo(Ustruct *) override
	{
		m_log += m_name;
		m_log += ' ';
		if (m_while_undone)
			m_while_undone();
	}

	void freeundo(Ustruct *) override
	{
		m_log += '-';
		m_log += m_name;
		m_log += ' ';
	}

	// What a handler of a message that the undo sends would do
	std::function<void()> m_while_undone;

private:
	char m_name;
	std::string& m_log;
};

class undo : public EngineWithObjects
{
protected:
	std::string m_log;
	Thing *m_a = nil;
	Thing *m_b = nil;
	Thing *m_c = nil;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		m_a = new Thing('a', m_log);
		m_b = new Thing('b', m_log);
		m_c = new Thing('c', m_log);
	}

	void TearDown() override
	{
		OXTUndoForget();
		delete m_a;
		delete m_b;
		delete m_c;
		EngineWithObjects::TearDown();
	}

	static Ustruct *save(Thing *p_thing, Undo_type p_type = UT_MOVE)
	{
		Ustruct *t_state = new Ustruct(p_type);
		EXPECT_TRUE(OXTUndoSave(p_thing, t_state));
		return t_state;
	}

	// What has been asked of the objects since the last time
	std::string log(void)
	{
		std::string t_log;
		t_log . swap(m_log);
		return t_log;
	}
};

} // anonymous namespace

TEST_F(undo, begins_with_nothing)
{
	EXPECT_FALSE(OXTUndoPerform());
	EXPECT_FALSE(OXTUndoIsUndone());
	EXPECT_EQ(OXTUndoGetState(m_a), nullptr);
	OXTUndoForget();
	OXTUndoForgetObject(m_a);
	EXPECT_EQ(log(), "");
}

TEST_F(undo, a_state_begins_with_nothing_in_it)
{
	Ustruct t_state(UT_DELETE_TEXT);
	EXPECT_EQ(t_state . type, UT_DELETE_TEXT);
	EXPECT_EQ(t_state . ud . text . data, nullptr);
	EXPECT_EQ(t_state . ud . text . index, 0u);
	EXPECT_FALSE(t_state . ud . text . newline);
}

TEST_F(undo, is_undone_and_done_again)
{
	Ustruct *t_state = save(m_a);
	EXPECT_EQ(OXTUndoGetState(m_a), t_state);
	EXPECT_FALSE(OXTUndoIsUndone());

	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a ");
	EXPECT_TRUE(OXTUndoIsUndone());
	EXPECT_EQ(OXTUndoGetState(m_a), t_state);

	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a ");
	EXPECT_FALSE(OXTUndoIsUndone());
}

TEST_F(undo, what_is_new_has_not_been_undone)
{
	save(m_a);
	EXPECT_TRUE(OXTUndoPerform());
	save(m_b);
	EXPECT_FALSE(OXTUndoIsUndone());
}

TEST_F(undo, only_the_first_record_gives_its_state)
{
	Ustruct *t_state = save(m_a);
	save(m_b);
	EXPECT_EQ(OXTUndoGetState(m_a), t_state);
	EXPECT_EQ(OXTUndoGetState(m_b), nullptr);
}

TEST_F(undo, what_was_undone_last_is_done_again_first)
{
	save(m_a);
	save(m_b);
	save(m_c);
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a b c ");
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "c b a ");
}

TEST_F(undo, forgets_all)
{
	save(m_a);
	save(m_b);
	OXTUndoForget();
	EXPECT_EQ(log(), "-a -b ");
	EXPECT_FALSE(OXTUndoPerform());
	EXPECT_EQ(log(), "");
}

TEST_F(undo, forgets_every_record_of_an_object)
{
	save(m_a);
	save(m_b);
	save(m_a);
	OXTUndoForgetObject(m_a);
	EXPECT_EQ(log(), "-a -a ");
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "b ");
}

// Only the record has a control that was deleted
TEST_F(undo, a_deleted_control_goes_with_its_record)
{
	Thing *t_deleted = new Thing('d', m_log);
	save(t_deleted, UT_DELETE);
	OXTUndoForget();
	// It goes as any other that is deleted, once no message of it can be on its way
	EXPECT_EQ(log(), "-d ");
	OXTDeletedObjectsDoDrain();
	EXPECT_EQ(log(), "~d ");
}

TEST_F(undo, a_deleted_control_goes_when_there_is_nothing_that_it_could_come_back_on)
{
	Thing *t_deleted = new Thing('d', m_log);
	save(t_deleted, UT_DELETE);
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "-d ");
	OXTDeletedObjectsDoDrain();
	EXPECT_EQ(log(), "~d ");
	EXPECT_FALSE(OXTUndoPerform());
}

////////////////////////////////////////////////////////////////////////////////

// What happens in the middle of an undo, as a handler of its messages can do anything

TEST_F(undo, an_undo_in_an_undo_does_nothing)
{
	save(m_a);
	save(m_b);
	m_a -> m_while_undone = []() { EXPECT_FALSE(OXTUndoPerform()); };
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a b ");
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "b a ");
}

TEST_F(undo, what_is_done_in_an_undo_is_undone_with_it)
{
	save(m_a);
	m_a -> m_while_undone = [this]() { save(m_c); };
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a c -c ");
	EXPECT_TRUE(OXTUndoIsUndone());

	// The next time there is only what was undone
	m_a -> m_while_undone = nullptr;
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a ");
	EXPECT_FALSE(OXTUndoIsUndone());
}

TEST_F(undo, an_undo_in_an_undo_takes_back_what_was_done_in_it)
{
	save(m_a);
	m_a -> m_while_undone = [this]() {
		save(m_c);
		EXPECT_TRUE(OXTUndoPerform());
	};
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a c -c ");
	m_a -> m_while_undone = nullptr;
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a ");
}

// It would never end otherwise
TEST_F(undo, what_is_done_in_every_undo_does_not_go_on_for_ever)
{
	save(m_a);
	m_a -> m_while_undone = [this]() { save(m_c); };
	m_c -> m_while_undone = [this]() { save(m_b); };
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a c -c -b ");
}

TEST_F(undo, the_rest_is_undone_when_one_is_forgotten_meanwhile)
{
	save(m_a);
	save(m_b);
	save(m_c);
	m_a -> m_while_undone = [this]() { OXTUndoForgetObject(m_b); };
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a -b c ");
	m_a -> m_while_undone = nullptr;
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "c a ");
}

TEST_F(undo, a_record_goes_when_its_object_is_forgotten_as_it_is_undone)
{
	save(m_a);
	save(m_b);
	m_a -> m_while_undone = [this]() { OXTUndoForgetObject(m_a); };
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a -a b ");
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "b ");
}

TEST_F(undo, one_that_has_been_undone_can_be_forgotten_too)
{
	save(m_a);
	save(m_b);
	m_b -> m_while_undone = [this]() { OXTUndoForgetObject(m_a); };
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a b -a ");
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "b ");
}

// It forgets what was done since
TEST_F(undo, the_undo_goes_on_when_all_is_forgotten_meanwhile)
{
	save(m_a);
	save(m_b);
	m_a -> m_while_undone = [this]() {
		save(m_c);
		OXTUndoForget();
	};
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "a -c b ");
	m_a -> m_while_undone = nullptr;
	EXPECT_TRUE(OXTUndoPerform());
	EXPECT_EQ(log(), "b a ");
}
