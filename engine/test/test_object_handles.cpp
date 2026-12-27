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
#include "exec.h"
#include "group.h"
#include "objptr.h"

#include <utility>
#include <vector>

// A handle remembers an object that can be deleted (objecthandle.h), and a card knows its
// controls by such handles and by their ids (objptr.h).

namespace
{

class object_handles : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		m_stack = make_stack();
		m_card = make_card(m_stack, "c");
	}

	void TearDown() override
	{
		delete m_card;
		delete m_stack;
		EngineWithObjects::TearDown();
	}

	MCButton *make_button(void)
	{
		MCButton *t_button = new MCButton;
		t_button->setparent(m_card);
		return t_button;
	}

	MCStack *m_stack;
	MCCard *m_card;
};

} // namespace

TEST_F(object_handles, one_to_nothing)
{
	MCObjectHandle t_none, t_nil(nullptr), t_no_object(static_cast<MCObject *>(nullptr));
	for (const MCObjectHandle *t_handle : { &t_none, &t_nil, &t_no_object })
	{
		EXPECT_FALSE(t_handle->IsBound());
		EXPECT_FALSE(t_handle->IsValid());
		EXPECT_FALSE(*t_handle);
		EXPECT_EQ(nullptr, t_handle->Get());
		EXPECT_EQ(nullptr, t_handle->UnsafeGet());
		EXPECT_FALSE(t_handle->IsBoundTo(m_card));
	}
	EXPECT_TRUE(t_none == t_nil);
}

TEST_F(object_handles, tell_that_the_object_is_gone)
{
	MCButton *t_button = make_button();
	MCObjectHandle t_handle(t_button), t_same = static_cast<MCObject *>(t_button)->GetHandle();
	EXPECT_TRUE(t_handle.IsBound());
	EXPECT_TRUE(t_handle.IsValid());
	EXPECT_EQ(t_button, t_handle.Get());
	EXPECT_EQ(t_button, t_handle.GetAs<MCButton>());
	EXPECT_EQ(CT_BUTTON, t_handle->gettype());
	EXPECT_TRUE(t_handle.IsBoundTo(t_button));
	EXPECT_FALSE(t_handle.IsBoundTo(m_card));
	EXPECT_TRUE(t_handle == t_same);
	EXPECT_TRUE(t_handle != MCObjectHandle(m_card));

	delete t_button;
	for (const MCObjectHandle *t_each : { &t_handle, &t_same })
	{
		// There was one, and it is gone
		EXPECT_TRUE(t_each->IsBound());
		EXPECT_FALSE(t_each->IsValid());
		EXPECT_EQ(nullptr, t_each->UnsafeGet());
	}
	EXPECT_TRUE(t_handle == t_same);
}

TEST_F(object_handles, are_copied_moved_and_changed)
{
	MCButton *t_one = make_button(), *t_two = make_button();
	MCObjectHandle t_handle(t_one);
	{
		MCObjectHandle t_copy(t_handle), t_moved(std::move(t_copy));
		EXPECT_FALSE(t_copy.IsBound());
		EXPECT_EQ(t_one, t_moved.Get());
		t_copy = t_two;
		swap(t_copy, t_moved);
		EXPECT_EQ(t_one, t_copy.Get());
		EXPECT_EQ(t_two, t_moved.Get());
		const MCObjectHandle& t_itself = t_moved;
		t_moved = t_itself;
		EXPECT_EQ(t_two, t_moved.Get());
		t_copy = std::move(t_moved);
		EXPECT_EQ(t_two, t_copy.Get());
		t_copy = nullptr;
		EXPECT_FALSE(t_copy.IsBound());
	}
	// (the others have gone, and this one is as it was)
	EXPECT_EQ(t_one, t_handle.Get());

	delete t_one;
	EXPECT_FALSE(t_handle.IsValid());
	t_handle = t_two;
	EXPECT_EQ(t_two, t_handle.Get());
	delete t_two;
	EXPECT_FALSE(t_handle.IsValid());
}

TEST_F(object_handles, outlive_the_object_in_a_list)
{
	std::vector<MCObjectHandle> t_handles;
	std::vector<MCButton *> t_buttons;
	for (int i = 0; i < 100; i++)
	{
		t_buttons.push_back(make_button());
		t_handles.emplace_back(t_buttons.back());
	}
	for (size_t i = 0; i < t_buttons.size(); i += 2)
		delete t_buttons[i];
	for (size_t i = 0; i < t_buttons.size(); i++)
	{
		EXPECT_TRUE(t_handles[i].IsBound());
		ASSERT_EQ(i % 2 == 1, t_handles[i].IsValid());
		if (i % 2 == 1)
		{
			EXPECT_EQ(t_buttons[i], t_handles[i].Get());
			delete t_buttons[i];
		}
	}
	for (const MCObjectHandle& t_handle : t_handles)
		EXPECT_FALSE(t_handle.IsValid());
}

TEST_F(object_handles, a_command_asks_whether_its_object_is_there)
{
	MCExecContext ctxt(nil, nil, nil);
	MCButton *t_button = make_button();
	MCObjectHandle t_handle(t_button), t_card(m_card);
	EXPECT_TRUE(ctxt.EnsureObjectIsThere(t_handle, EE_CHUNK_NOTARGET));
	EXPECT_TRUE(ctxt.EnsureObjectsAreThere({ t_card, t_handle }, EE_CHUNK_NOTARGET));
	// (a command that does without an object)
	EXPECT_TRUE(ctxt.EnsureObjectIsThere(MCObjectHandle(), EE_CHUNK_NOTARGET));
	EXPECT_FALSE(ctxt.HasError());

	delete t_button;
	EXPECT_FALSE(ctxt.EnsureObjectIsThere(t_handle, EE_CHUNK_NOTARGET));
	EXPECT_TRUE(ctxt.HasError());

	MCExecContext t_other(nil, nil, nil);
	EXPECT_FALSE(t_other.EnsureObjectsAreThere({ t_card, t_handle }, EE_CHUNK_NOTARGET));
	EXPECT_TRUE(t_other.HasError());
}

TEST_F(object_handles, a_card_knows_its_control)
{
	MCButton *t_button = make_button();
	t_button->setid(1005);
	{
		MCObjptr t_pointer;
		t_pointer.setparent(m_card);
		t_pointer.setref(t_button);
		EXPECT_EQ(1005u, t_pointer.getid());
		EXPECT_EQ(t_button, t_pointer.getref());
		EXPECT_EQ(t_button, t_pointer.Get().Get());
		EXPECT_EQ(nullptr, t_pointer.getrefasgroup());

		// Gone: it does not look for another one with that id
		delete t_button;
		EXPECT_EQ(nullptr, t_pointer.getref());
		EXPECT_TRUE(t_pointer.Get().IsBound());
		EXPECT_EQ(nullptr, t_pointer.getrefasgroup());
		EXPECT_EQ(1005u, t_pointer.getid());
	}
}

TEST_F(object_handles, a_card_finds_its_control_by_the_id)
{
	MCObjptr t_pointer;
	EXPECT_EQ(nullptr, t_pointer.getref());
	t_pointer.setid(1005);
	EXPECT_EQ(nullptr, t_pointer.getref());

	// None in this stack yet. It is looked for each time
	t_pointer.setparent(m_card);
	EXPECT_EQ(nullptr, t_pointer.getref());
	EXPECT_FALSE(t_pointer.Get().IsBound());

	MCGroup *t_group = new MCGroup;
	t_group->setparent(m_card);
	t_group->setid(1005);
	m_stack->appendcontrol(t_group);
	EXPECT_EQ(t_group, t_pointer.getref());
	EXPECT_EQ(t_group, t_pointer.getrefasgroup());

	// Another id is looked for anew
	t_pointer.setid(1006);
	EXPECT_EQ(nullptr, t_pointer.getref());
	t_pointer.setid(1005);
	EXPECT_EQ(t_group, t_pointer.getref());
	t_pointer.clearref();
	EXPECT_EQ(t_group, t_pointer.getref());

	m_stack->removecontrol(t_group);
	delete t_group;
	EXPECT_EQ(nullptr, t_pointer.getref());
}
