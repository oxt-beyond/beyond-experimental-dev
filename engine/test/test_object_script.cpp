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

// The script of an object (objectscript.h): when it is compiled, what becomes of its handlers
// while they run and afterwards, and its behavior. What scripts get of all that is in
// tests/lcs/core/engine/object-scripts.livecodescript.

#include "script_language.h"
#include "engine_with_objects.h"

#include "engine-settings.h"
#include "exec-engine.h"
#include "handler.h"
#include "messagepath.h"
#include "objectscript.h"
#include "parentscript.h"

namespace
{

class ObjectWithScript : public TestScript
{
public:
	ObjectWithScript(void) {}
	ObjectWithScript(const ObjectWithScript& p_other) : TestScript(p_other) {}

	MCObjectScript& script(void)
	{
		return m_script;
	}

	void set_opened(bool p_opened)
	{
		opened = p_opened ? 1 : 0;
	}
};

class object_script : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		X_initialize_names();
		ASSERT_TRUE(MCScriptResultInitialize());
		MCGlobalVariablesInitialize();
		ASSERT_TRUE(MCGlobalVariablesOpen());
		char t_here;
		MCCallStackBegin(&t_here);
		m_stack = make_stack();
		m_stack->setparent(MCdispatcher);
		// (A stack that is not in this list is taken for another one's substack)
		MCdispatcher->appendstack(m_stack);
		m_object = make_object();
	}

	void TearDown() override
	{
		MCS_alarm(0.0);
		delete m_object;
		MCdispatcher->removestack(m_stack);
		delete m_stack;
		MCMessagePathFinalize();
		MCParentScript::Cleanup();
		MCGlobalVariablesFinalize();
		MCScriptResultFinalize();
		EngineWithObjects::TearDown();
	}

	ObjectWithScript *make_object(void)
	{
		ObjectWithScript *t_object = new ObjectWithScript;
		t_object->setparent(m_stack);
		return t_object;
	}

	static MCHandler *handler(ObjectWithScript *p_object, const char *p_name)
	{
		return p_object->script().Find(HT_MESSAGE, MCNAME(p_name));
	}

	static std::string global(const char *p_name)
	{
		MCVariable *t_variable;
		EXPECT_TRUE(MCVariable::ensureglobal(MCNAME(p_name), t_variable));
		MCAutoStringRef t_text;
		MCExecContext ctxt(nil, nil, nil);
		EXPECT_TRUE(ctxt.ConvertToString(t_variable->getvalueref(), &t_text));
		return text_of(*t_text);
	}

	MCStack *m_stack;
	ObjectWithScript *m_object;
};

}

TEST_F(object_script, begins_with_nothing)
{
	MCObjectScript& t_script = m_object->script();
	EXPECT_STREQ("", text_of(t_script.GetText()).c_str());
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	EXPECT_TRUE(t_script.Compile(false));
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	EXPECT_FALSE(t_script.HasMistake());
	EXPECT_FALSE(t_script.Hears(MCM_idle));
	EXPECT_EQ(nullptr, t_script.GetBehavior());
	EXPECT_EQ(nullptr, t_script.GetBehaviorObject());
	EXPECT_FALSE(t_script.IsBehavior());
}

TEST_F(object_script, is_compiled_when_somebody_asks)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on test\nend test\n\non closeControl\nend closeControl\n"));
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	// (this does not ask)
	EXPECT_FALSE(t_script.IsKnownToHear(HH_CLOSE_CONTROL));

	EXPECT_NE(nullptr, handler(m_object, "TEST"));
	EXPECT_NE(nullptr, t_script.GetHandlers());
	EXPECT_EQ(nullptr, handler(m_object, "other"));
	EXPECT_TRUE(t_script.IsKnownToHear(HH_CLOSE_CONTROL));
	EXPECT_FALSE(t_script.IsKnownToHear(HH_OPEN_CONTROL));
	EXPECT_FALSE(t_script.IsKnownToHear(HH_IDLE));

	// No text at all is an empty one
	t_script.SetText(nil);
	EXPECT_STREQ("", text_of(t_script.GetText()).c_str());
}

TEST_F(object_script, keeps_the_handlers_until_the_new_text_is_compiled)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on first\nend first\n"));
	ASSERT_TRUE(t_script.Compile(false));
	t_script.SetText(MCSTR("on second\nend second\n"));
	EXPECT_TRUE(t_script.Compile(false));
	EXPECT_NE(nullptr, handler(m_object, "first"));
	EXPECT_TRUE(t_script.Recompile());
	EXPECT_EQ(nullptr, handler(m_object, "first"));
	EXPECT_NE(nullptr, handler(m_object, "second"));

	t_script.Clear();
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	EXPECT_EQ(nullptr, handler(m_object, "second"));
	EXPECT_TRUE(MCStringIsEmpty(t_script.GetText()));
}

TEST_F(object_script, hears_of_messages_before_and_after_others_too)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("before idle\nend idle\n\nafter mouseWithin\nend mouseWithin\n\n"
		"private on mouseStillDown\nend mouseStillDown\n\nfunction openControl\nend openControl\n"));
	EXPECT_TRUE(t_script.Hears(MCM_idle));
	EXPECT_TRUE(t_script.IsKnownToHear(HH_IDLE));
	EXPECT_TRUE(t_script.IsKnownToHear(HH_MOUSE_WITHIN));
	// Nobody can send it one that is private, and a function is no message
	EXPECT_FALSE(t_script.Hears(MCM_mouse_still_down));
	EXPECT_FALSE(t_script.IsKnownToHear(HH_MOUSE_STILL_DOWN));
	EXPECT_FALSE(t_script.IsKnownToHear(HH_OPEN_CONTROL));

	// An external says so for its stack (MCStack::setidlefunc)
	t_script.SetIsKnownToHear(HH_OPEN_CONTROL);
	EXPECT_TRUE(t_script.IsKnownToHear(HH_OPEN_CONTROL));
	EXPECT_TRUE(t_script.IsKnownToHear(HH_IDLE));
}

TEST_F(object_script, a_mistake_is_found_once)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on test\nend test\n\non broken\nput into\nend broken\n"));
	EXPECT_FALSE(t_script.Compile(false));
	EXPECT_TRUE(t_script.HasMistake());
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	EXPECT_TRUE(MCperror->isempty());
	EXPECT_FALSE(t_script.Compile(false));
	EXPECT_EQ(nullptr, handler(m_object, "test"));
	EXPECT_FALSE(t_script.Hears(MCM_idle));

	// Whoever sets a script is told what is wrong
	EXPECT_FALSE(t_script.Recompile());
	EXPECT_FALSE(MCperror->isempty());
	MCperror->clear();

	t_script.SetText(MCSTR("on test\nend test\n"));
	EXPECT_FALSE(t_script.Compile(false));
	EXPECT_TRUE(t_script.Recompile());
	EXPECT_FALSE(t_script.HasMistake());
	EXPECT_NE(nullptr, handler(m_object, "test"));

	t_script.SetText(MCSTR("on"));
	EXPECT_FALSE(t_script.Recompile());
	MCperror->clear();
	t_script.Clear();
	EXPECT_FALSE(t_script.HasMistake());
}

// What comes before the mistake is compiled when it is told, and can be asked
TEST_F(object_script, a_mistake_is_told_to_the_object_itself)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on scriptParsingError pWhat\nglobal gTold\nput \"told\" after gTold\n"
		"end scriptParsingError\n\non broken\nput into\nend broken\n"));
	EXPECT_FALSE(t_script.Compile(true));
	EXPECT_STREQ("told", global("gTold").c_str());
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	EXPECT_TRUE(MCperror->isempty());
	EXPECT_FALSE(t_script.Compile(true));
	EXPECT_STREQ("told", global("gTold").c_str());
}

TEST_F(object_script, an_object_that_is_in_no_stack_waits)
{
	m_object->setparent(nil);
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on test\nend test\n"));
	EXPECT_TRUE(t_script.Compile(false));
	EXPECT_TRUE(t_script.Recompile());
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	m_object->setparent(m_stack);
	EXPECT_NE(nullptr, handler(m_object, "test"));
}

TEST_F(object_script, handlers_go_when_the_object_closes)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on test\nend test\n"));
	ASSERT_TRUE(t_script.Compile(false));
	t_script.Lock();
	t_script.DeleteHandlersAfterClose();
	EXPECT_NE(nullptr, t_script.GetHandlers());
	t_script.Unlock();
	EXPECT_NE(nullptr, t_script.GetHandlers());
	t_script.DeleteHandlersAfterClose();
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	EXPECT_NE(nullptr, handler(m_object, "test"));

	// Not where there is a script local
	t_script.SetText(MCSTR("local sCount\n\non test\nend test\n"));
	ASSERT_TRUE(t_script.Recompile());
	t_script.DeleteHandlersAfterClose();
	EXPECT_NE(nullptr, t_script.GetHandlers());
}

TEST_F(object_script, handlers_that_run_can_be_left)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on first\nend first\n"));
	ASSERT_TRUE(t_script.Compile(false));
	MCHandlerlist *t_first = t_script.GetHandlers();
	EXPECT_EQ(0u, t_script.GetRunning());
	t_script.Lock();
	t_script.Lock();
	EXPECT_EQ(2u, t_script.GetRunning());

	EXPECT_TRUE(t_script.LeaveHandlers());
	EXPECT_EQ(nullptr, t_script.GetHandlers());
	t_script.SetText(MCSTR("on second\nend second\n"));
	ASSERT_TRUE(t_script.Recompile());
	EXPECT_NE(t_first, t_script.GetHandlers());
	// The ones that are left are still there
	MCHandler *t_handler;
	EXPECT_EQ(ES_NORMAL, t_first->findhandler(HT_MESSAGE, MCNAME("first"), t_handler));

	// Once more, while the first ones still run
	EXPECT_TRUE(t_script.LeaveHandlers());
	EXPECT_TRUE(t_script.LeaveHandlers());
	t_script.Unlock();
	EXPECT_EQ(ES_NORMAL, t_first->findhandler(HT_MESSAGE, MCNAME("first"), t_handler));
	t_script.Unlock();
	EXPECT_EQ(0u, t_script.GetRunning());

	// What is left of an object goes with it
	EXPECT_NE(nullptr, handler(m_object, "second"));
	t_script.Lock();
	EXPECT_TRUE(t_script.LeaveHandlers());
}

TEST_F(object_script, handlers_cannot_always_be_left)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("local sCount\n\non test\nend test\n"));
	ASSERT_TRUE(t_script.Compile(false));
	t_script.Lock();

	t_script.SetIsBehavior(true);
	EXPECT_FALSE(t_script.LeaveHandlers());
	EXPECT_NE(nullptr, t_script.GetHandlers());
	t_script.SetIsBehavior(false);

	MCExecContext ctxt(m_object, nil, nil);
	MCEngineSetPreserveVariables(ctxt, true);
	EXPECT_FALSE(t_script.LeaveHandlers());
	EXPECT_NE(nullptr, t_script.GetHandlers());
	MCEngineSetPreserveVariables(ctxt, false);
	EXPECT_TRUE(t_script.LeaveHandlers());
	t_script.Unlock();
}

TEST_F(object_script, a_copy_compiles_for_itself)
{
	MCObjectScript& t_script = m_object->script();
	t_script.SetText(MCSTR("on test\nend test\n"));
	ASSERT_TRUE(t_script.Compile(false));
	t_script.SetIsBehavior(true);
	t_script.Lock();

	ObjectWithScript *t_copy = new ObjectWithScript(*m_object);
	EXPECT_STREQ("on test\nend test\n", text_of(t_copy->script().GetText()).c_str());
	EXPECT_EQ(nullptr, t_copy->script().GetHandlers());
	EXPECT_EQ(0u, t_copy->script().GetRunning());
	EXPECT_FALSE(t_copy->script().IsBehavior());
	t_copy->setparent(m_stack);
	EXPECT_NE(nullptr, handler(t_copy, "test"));
	EXPECT_NE(handler(m_object, "test"), handler(t_copy, "test"));
	delete t_copy;

	t_script.Unlock();
	t_script.SetIsBehavior(false);
	EXPECT_NE(nullptr, handler(m_object, "test"));
}

TEST_F(object_script, a_behavior_is_let_go_when_it_changes)
{
	ObjectWithScript *t_behavior = make_object();
	t_behavior->script().SetText(MCSTR("on idle\nend idle\n"));

	MCObjectScript& t_script = m_object->script();
	MCParentScriptUse *t_use = MCParentScript::Acquire(m_object, 1001, MCNAME("behaviors"));
	ASSERT_NE(nullptr, t_use);
	t_script.SetBehavior(t_use);
	EXPECT_EQ(t_use, t_script.GetBehavior());
	EXPECT_EQ(t_use->GetParent(), m_object->getparentscript());
	// It is known by its number and its stack until it is found
	EXPECT_EQ(nullptr, t_script.GetBehaviorObject());
	EXPECT_FALSE(m_object->handlesmessage(MCM_idle));
	ASSERT_TRUE(t_use->GetParent()->Resolve(t_behavior));
	EXPECT_EQ(t_behavior, t_script.GetBehaviorObject());
	EXPECT_TRUE(t_behavior->script().IsBehavior());

	// The object hears of what its behavior does
	EXPECT_FALSE(t_script.Hears(MCM_idle));
	EXPECT_TRUE(m_object->handlesmessage(MCM_idle));
	EXPECT_TRUE(m_object->hashandler(uint32_t(HH_IDLE)));
	EXPECT_FALSE(m_object->hasownhandler(HH_IDLE));

	// A copy has the same one, for itself
	ObjectWithScript *t_copy = new ObjectWithScript(*m_object);
	EXPECT_NE(nullptr, t_copy->script().GetBehavior());
	EXPECT_NE(t_use, t_copy->script().GetBehavior());
	EXPECT_EQ(t_behavior, t_copy->script().GetBehaviorObject());

	t_script.SetBehavior(nullptr);
	EXPECT_EQ(nullptr, t_script.GetBehavior());
	EXPECT_EQ(nullptr, m_object->getparentscript());
	EXPECT_TRUE(t_behavior->script().IsBehavior());
	delete t_copy;
	// Nobody has it for a behavior now
	EXPECT_FALSE(t_behavior->script().IsBehavior());
	delete t_behavior;
}
