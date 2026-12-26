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

// OXT-Beyond: how a script stands still for the debugger, and goes on (debug.h). What the
// debugger's own scripts are told is in the script tests
// (tests/lcs/core/engine/debugger-messages.livecodescript).

#include "script_language.h"

#include "debug.h"
#include "dispatch.h"
#include "exec-keywords.h"
#include "handler.h"
#include "messagepath.h"
#include "scriptcontexts.h"
#include "stack.h"
#include "templateobjects.h"

#include <functional>

namespace
{

class TestStack : public MCStack
{
public:
	bool compile(const char *p_script)
	{
		if (hlist == nullptr)
			hlist = new MCHandlerlist;
		return hlist->parse(this, MCSTR(p_script)) == PS_NORMAL;
	}

	void take_window(Window p_window)
	{
		window = p_window;
		opened = 1;
	}

	void close_window(void)
	{
		destroywindow();
		window = Window();
		opened = 0;
	}
};

class DebuggerScreen : public MCUIDC
{
public:
	// What comes while a script stands still
	std::function<void(void)> while_it_waits;
	int waits = 0;

	Boolean wait(real8, Boolean, Boolean) override
	{
		waits++;
		while_it_waits();
		return False;
	}
};

class debugger : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		X_initialize_names();
		if (MCsystem == nil)
			MCS_preinit();
		X_clear_globals();
		MCundos = new MCUndolist;
		ASSERT_TRUE(MCErrorsInitialize());
		ASSERT_TRUE(MCScriptResultInitialize());
		MCGlobalVariablesInitialize();
		ASSERT_TRUE(MCGlobalVariablesOpen());
		char t_here;
		MCCallStackBegin(&t_here);
		MCscreen = m_screen = new DebuggerScreen;
		MCDeletedObjectsSetup();
		MCdispatcher = new MCDispatch;
		MCTemplatesOpen();
		MCDebugger::Initialize();

		m_stack = new TestStack;
		m_stack->setparent(MCdispatcher);
		m_debugger = new TestScript;
	}

	void TearDown() override
	{
		// (a message starts the engine's timer, whose signal ends a program that
		// does not wait for it)
		MCS_alarm(0.0);
		MCDebugger::Finalize();
		MCMessagePathFinalize();
		delete m_debugger;
		delete m_stack;
		MCTemplatesClose();
		delete MCdispatcher;
		MCdispatcher = nil;
		MCDeletedObjectsTeardown();
		delete MCscreen;
		MCscreen = nil;
		MCGlobalVariablesFinalize();
		MCScriptResultFinalize();
		MCErrorsFinalize();
		delete MCundos;
		MCundos = nil;
		MCFinalize();
	}

	static std::string value(MCObject *p_object, const char *p_expression)
	{
		MCExecContext ctxt(p_object, p_object->gethandlers(), nullptr);
		MCAutoValueRef t_value;
		MCAutoStringRef t_text;
		ctxt.eval(ctxt, MCSTR(p_expression), &t_value);
		if (ctxt.HasError())
			return "error " + text_of(*MCeerror);
		EXPECT_TRUE(ctxt.ConvertToString(*t_value, &t_text));
		return text_of(*t_text);
	}

	TestStack *m_stack = nullptr;
	TestScript *m_debugger = nullptr;
	DebuggerScreen *m_screen = nullptr;
};

} // namespace

TEST_F(debugger, is_as_new_when_an_engine_starts)
{
	auto t_is_as_new = []
	{
		EXPECT_FALSE(MCDebugger::IsStepping());
		EXPECT_FALSE(MCDebugger::IsFollowing());
		EXPECT_FALSE(MCDebugger::IsWatching());
		EXPECT_FALSE(MCDebugger::HasTraceStack());
		EXPECT_TRUE(MCDebugger::GetTraceReturn());
		EXPECT_FALSE(MCDebugger::GetTraceAbort());
		EXPECT_EQ(65535u, MCDebugger::GetTraceUntil());
		EXPECT_EQ(Window(), MCDebugger::GetWindow());
	};
	t_is_as_new();

	MCExecContext ctxt(m_stack, m_stack->gethandlers(), nullptr);
	MCDebugger::SetIsStepping(true);
	MCDebugger::SetTraceStack(m_stack);
	MCDebugger::SetTraceReturn(false);
	MCDebugger::SetTraceAbort(true);
	MCDebugger::SetTraceUntil(3);
	MCDebugger::SetWatchedVariables(ctxt, MCSTR(",,gOne,\n,,gTwo,gTwo is 2"));
	EXPECT_TRUE(MCDebugger::IsFollowing());
	EXPECT_TRUE(MCDebugger::IsWatching());
	EXPECT_EQ(m_stack, MCDebugger::GetTraceStack());

	MCDebugger::Initialize();
	t_is_as_new();
	MCAutoStringRef t_watched;
	ASSERT_TRUE(MCDebugger::CopyWatchedVariables(&t_watched));
	EXPECT_EQ("", text_of(*t_watched));
}

TEST_F(debugger, a_pause_is_over_once)
{
	for (bool t_is_stepping : { false, true })
	{
		MCDebugger::SetIsStepping(t_is_stepping);
		{
			MCDebuggerPause t_pause;
			EXPECT_FALSE(MCDebugger::IsStepping());
			{
				MCDebuggerPause t_inner;
				EXPECT_FALSE(MCDebugger::IsStepping());
			}
			EXPECT_FALSE(MCDebugger::IsStepping());
		}
		EXPECT_EQ(t_is_stepping, MCDebugger::IsStepping());
	}

	{
		MCDebuggerPause t_pause;
		t_pause.End();
		EXPECT_TRUE(MCDebugger::IsStepping());
		// What comes after the end is not undone
		MCDebugger::SetIsStepping(false);
	}
	EXPECT_FALSE(MCDebugger::IsStepping());
}

// (The debugger of a server is at the other end of a connection, which has none here)
#if !defined(MODE_SERVER)

// A script that stands still at "breakpoint", and a debugger that hears of it
class standing_still : public debugger
{
protected:
	void SetUp() override
	{
		debugger::SetUp();
		ASSERT_TRUE(m_stack->compile(
			"local sDone\n"
			"on test\n"
			"   put 1 into sDone\n"
			"   breakpoint\n"
			"   put 2 into sDone\n"
			"end test\n"));
		ASSERT_TRUE(m_debugger->compile(
			"local sHeard\n"
			"on traceBreak pHandler, pLine\n"
			"   put \"stopped at\" && pHandler && pLine & \".\" after sHeard\n"
			"end traceBreak\n"
			"on traceDone\n"
			"   put \"over.\" after sHeard\n"
			"end traceDone\n"));
		MCMessagePathInsertScript(m_debugger, true);
	}

	Exec_stat run_test()
	{
		MCHandler *t_handler = nullptr;
		EXPECT_EQ(ES_NORMAL, m_stack->gethandlers()->findhandler(HT_MESSAGE, MCNAME("test"), t_handler));
		MCExecContext ctxt(m_stack, m_stack->gethandlers(), t_handler);
		return t_handler->exec(ctxt, nullptr);
	}

	std::string done()
	{
		return value(m_stack, "sDone");
	}

	std::string heard()
	{
		return value(m_debugger, "sHeard");
	}
};

TEST_F(standing_still, until_the_debugger_lets_it_go)
{
	m_screen->while_it_waits = [this]
	{
		EXPECT_FALSE(MCDebugger::GetTraceReturn());
		EXPECT_EQ("1", done());
		EXPECT_EQ("stopped at test 4.", heard());
		if (m_screen->waits == 3)
			MCDebugger::SetTraceReturn(true);
	};
	EXPECT_EQ(ES_NORMAL, run_test());
	EXPECT_EQ(3, m_screen->waits);
	EXPECT_EQ("2", done());
	EXPECT_EQ("stopped at test 4.", heard());

	// It hears that this is over when nothing runs any more, and only once
	MCDebugger::NoneRuns();
	MCDebugger::NoneRuns();
	EXPECT_EQ("stopped at test 4.over.", heard());
}

TEST_F(standing_still, ends_with_the_engine)
{
	m_screen->while_it_waits = []
	{
		MCDebugger::LetGo();
	};
	run_test();
	EXPECT_EQ(1, m_screen->waits);
	EXPECT_TRUE(MCexitall);
	EXPECT_EQ("1", done());
	MCexitall = False;
}

TEST_F(standing_still, its_window_can_be_closed)
{
	static int s_window, s_other_window;
	Window t_window = (Window)&s_window;
	Window t_other_window = (Window)&s_other_window;

	m_stack->take_window(t_window);
	m_screen->while_it_waits = [&]
	{
		EXPECT_EQ(t_window, MCDebugger::GetWindow());
		MCDebugger::ForgetWindow(t_other_window);
		EXPECT_EQ(t_window, MCDebugger::GetWindow());

		// (what the window was has been freed after this)
		m_stack->close_window();
		EXPECT_EQ(Window(), MCDebugger::GetWindow());
		MCDebugger::SetTraceReturn(true);
	};
	EXPECT_EQ(ES_NORMAL, run_test());
	EXPECT_EQ(1, m_screen->waits);
	EXPECT_EQ("2", done());
	EXPECT_EQ(Window(), MCDebugger::GetWindow());
}

#endif
