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
#include "handler.h"
#include "messagepath.h"
#include "scriptcontexts.h"
#include "scriptflow.h"
#include "stack.h"
#include "stack-window.h"
#include "templateobjects.h"

#include <functional>

namespace
{

class TestWindow : public OXTStackWindow
{
public:
	TestWindow(OXTStack& p_stack, Window p_window)
		: OXTStackWindow(p_stack)
	{
		m_handle = p_window;
	}
};

class TestStack : public OXTStack
{
public:
	bool compile(const char *p_script)
	{
		return m_script.EnsureHandlers()->parse(this, OXTSTR(p_script)) == PS_NORMAL;
	}

	void take_window(Window p_window)
	{
		m_window . reset(new TestWindow(*this, p_window));
		opened = 1;
	}

	void close_window(void)
	{
		destroywindow();
		opened = 0;
	}
};

class DebuggerScreen : public OXTUIDC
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
		ASSERT_TRUE(OXTInitialize());
		X_initialize_names();
		if (OXTsystem == nil)
			OXTS_preinit();
		X_clear_globals();
		OXTUndoInitialize();
		ASSERT_TRUE(OXTErrorsInitialize());
		ASSERT_TRUE(OXTScriptResultInitialize());
		OXTGlobalVariablesInitialize();
		ASSERT_TRUE(OXTGlobalVariablesOpen());
		char t_here;
		OXTCallStackBegin(&t_here);
		m_screen = new DebuggerScreen;
		OXTScreenReplace(m_screen);
		OXTDeletedObjectsSetup();
		OXTDispatcherOpen();
		OXTTemplatesOpen();
		OXTDebugger::Initialize();

		m_stack = new TestStack;
		m_stack->setparent(OXTdispatcher);
		m_debugger = new TestScript;
	}

	void TearDown() override
	{
		// (a message starts the engine's timer, whose signal ends a program that
		// does not wait for it)
		OXTS_alarm(0.0);
		OXTDebugger::Finalize();
		OXTMessagePathFinalize();
		delete m_debugger;
		delete m_stack;
		OXTTemplatesClose();
		delete OXTdispatcher;
		OXTDispatcherInitialize();
		OXTDeletedObjectsTeardown();
		delete OXTscreen;
		OXTScreenReplace(nil);
		OXTGlobalVariablesFinalize();
		OXTScriptResultFinalize();
		OXTErrorsFinalize();
		OXTUndoFinalize();
		OXTU_finalize_names();
		OXTFinalize();
	}

	static std::string value(OXTObject *p_object, const char *p_expression)
	{
		OXTExecContext ctxt(p_object, p_object->gethandlers(), nullptr);
		OXTAutoValueRef t_value;
		OXTAutoStringRef t_text;
		ctxt.eval(ctxt, OXTSTR(p_expression), &t_value);
		if (ctxt.HasError())
			return "error " + text_of(*OXTeerror);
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
		EXPECT_FALSE(OXTDebugger::IsStepping());
		EXPECT_FALSE(OXTDebugger::IsFollowing());
		EXPECT_FALSE(OXTDebugger::IsWatching());
		EXPECT_FALSE(OXTDebugger::HasTraceStack());
		EXPECT_TRUE(OXTDebugger::GetTraceReturn());
		EXPECT_FALSE(OXTDebugger::GetTraceAbort());
		EXPECT_EQ(65535u, OXTDebugger::GetTraceUntil());
		EXPECT_EQ(Window(), OXTDebugger::GetWindow());
	};
	t_is_as_new();

	OXTExecContext ctxt(m_stack, m_stack->gethandlers(), nullptr);
	OXTDebugger::SetIsStepping(true);
	OXTDebugger::SetTraceStack(m_stack);
	OXTDebugger::SetTraceReturn(false);
	OXTDebugger::SetTraceAbort(true);
	OXTDebugger::SetTraceUntil(3);
	OXTDebugger::SetWatchedVariables(ctxt, OXTSTR(",,gOne,\n,,gTwo,gTwo is 2"));
	EXPECT_TRUE(OXTDebugger::IsFollowing());
	EXPECT_TRUE(OXTDebugger::IsWatching());
	EXPECT_EQ(m_stack, OXTDebugger::GetTraceStack());

	OXTDebugger::Initialize();
	t_is_as_new();
	OXTAutoStringRef t_watched;
	ASSERT_TRUE(OXTDebugger::CopyWatchedVariables(&t_watched));
	EXPECT_EQ("", text_of(*t_watched));
}

TEST_F(debugger, a_pause_is_over_once)
{
	for (bool t_is_stepping : { false, true })
	{
		OXTDebugger::SetIsStepping(t_is_stepping);
		{
			OXTDebuggerPause t_pause;
			EXPECT_FALSE(OXTDebugger::IsStepping());
			{
				OXTDebuggerPause t_inner;
				EXPECT_FALSE(OXTDebugger::IsStepping());
			}
			EXPECT_FALSE(OXTDebugger::IsStepping());
		}
		EXPECT_EQ(t_is_stepping, OXTDebugger::IsStepping());
	}

	{
		OXTDebuggerPause t_pause;
		t_pause.End();
		EXPECT_TRUE(OXTDebugger::IsStepping());
		// What comes after the end is not undone
		OXTDebugger::SetIsStepping(false);
	}
	EXPECT_FALSE(OXTDebugger::IsStepping());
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
		OXTMessagePathInsertScript(m_debugger, true);
	}

	Exec_stat run_test()
	{
		OXTHandler *t_handler = nullptr;
		EXPECT_EQ(ES_NORMAL, m_stack->gethandlers()->findhandler(HT_MESSAGE, OXTNAME("test"), t_handler));
		OXTExecContext ctxt(m_stack, m_stack->gethandlers(), t_handler);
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
		EXPECT_FALSE(OXTDebugger::GetTraceReturn());
		EXPECT_EQ("1", done());
		EXPECT_EQ("stopped at test 4.", heard());
		if (m_screen->waits == 3)
			OXTDebugger::SetTraceReturn(true);
	};
	EXPECT_EQ(ES_NORMAL, run_test());
	EXPECT_EQ(3, m_screen->waits);
	EXPECT_EQ("2", done());
	EXPECT_EQ("stopped at test 4.", heard());

	// It hears that this is over when nothing runs any more, and only once
	OXTDebugger::NoneRuns();
	OXTDebugger::NoneRuns();
	EXPECT_EQ("stopped at test 4.over.", heard());
}

TEST_F(standing_still, ends_with_the_engine)
{
	m_screen->while_it_waits = []
	{
		OXTDebugger::LetGo();
	};
	run_test();
	EXPECT_EQ(1, m_screen->waits);
	EXPECT_TRUE(OXTExitToTop::IsAsked());
	EXPECT_EQ("1", done());
	OXTExitToTop::SetAsked(false);
}

TEST_F(standing_still, its_window_can_be_closed)
{
	static int s_window, s_other_window;
	Window t_window = (Window)&s_window;
	Window t_other_window = (Window)&s_other_window;

	m_stack->take_window(t_window);
	m_screen->while_it_waits = [&]
	{
		EXPECT_EQ(t_window, OXTDebugger::GetWindow());
		OXTDebugger::ForgetWindow(t_other_window);
		EXPECT_EQ(t_window, OXTDebugger::GetWindow());

		// (what the window was has been freed after this)
		m_stack->close_window();
		EXPECT_EQ(Window(), OXTDebugger::GetWindow());
		OXTDebugger::SetTraceReturn(true);
	};
	EXPECT_EQ(ES_NORMAL, run_test());
	EXPECT_EQ(1, m_screen->waits);
	EXPECT_EQ("2", done());
	EXPECT_EQ(Window(), OXTDebugger::GetWindow());
}

#endif
