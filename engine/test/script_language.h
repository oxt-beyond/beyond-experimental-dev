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

// OXT-Beyond: the script language with nothing around it, for tests. There is no window,
// no stack and no event loop, and the engine has not started: SetUp makes all that a
// script needs to be compiled and to run, as long as it only works something out
// (docs/development/script-pipeline.md).

#ifndef __MC_TEST_SCRIPT_LANGUAGE__
#define __MC_TEST_SCRIPT_LANGUAGE__

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "callstack.h"
#include "exec-context.h"
#include "globals.h"
#include "hndlrlst.h"
#include "mcerror.h"
#include "mcstring.h"
#include "object.h"
#include "scriptresult.h"
#include "system.h"
#include "uidc.h"
#include "undolst.h"
#include "variable.h"

#include <ctype.h>

#include <string>

inline std::string text_of(MCStringRef p_string)
{
	MCAutoStringRefAsUTF8String t_text;
	EXPECT_TRUE(t_text.Lock(p_string));
	return *t_text;
}

inline std::string text_of(MCError& p_error)
{
	MCAutoStringRef t_text;
	EXPECT_TRUE(p_error.copyasstringref(&t_text));
	return text_of(*t_text);
}

// An object that has a script, and is in no stack
class TestScript : public MCObject
{
public:
	bool compile(MCStringRef p_script)
	{
		if (hlist == nullptr)
			hlist = new MCHandlerlist;
		return hlist->parse(this, p_script) == PS_NORMAL;
	}

	bool compile(const char *p_script)
	{
		return compile(MCSTR(p_script));
	}

	bool visit_self(MCObjectVisitor *) override
	{
		return true;
	}
};

// All that a script asks of the screen: whether the user has stopped it, which is
// after so many questions here
class TestScreen : public MCUIDC
{
public:
	Boolean abortkey() override
	{
		return questions_left-- == 0;
	}

	int questions_left = -1;
};

class ScriptLanguage : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		X_initialize_names();
		if (MCsystem == nil)
			MCS_preinit();
#if defined(TARGET_PLATFORM_MACOS_X)
		// (an engine on a Mac makes these when it starts)
		static uint1 s_upper[256], s_lower[256];
		for (int i = 0; i < 256; i++)
		{
			s_upper[i] = uint1(toupper(i));
			s_lower[i] = uint1(tolower(i));
		}
		if (MCuppercasingtable == nullptr)
			MCuppercasingtable = s_upper;
		if (MClowercasingtable == nullptr)
			MClowercasingtable = s_lower;
#endif
		m_old_screen = MCscreen;
		m_old_undos = MCundos;

		ASSERT_TRUE(MCErrorsInitialize());
		ASSERT_TRUE(MCScriptResultInitialize());
		ASSERT_TRUE(MCVariable::ensureglobal(MCN_each, MCeach));
		ASSERT_TRUE(MCVariable::ensureglobal(MCN_msg, MCmb));
		MCCallStackInitialize();
		MCscreen = m_screen = new TestScreen;

		// (an object takes itself out of these when it is deleted)
		MCundos = new MCUndolist;
		MCDeletedObjectsSetup();
		m_object = new TestScript;
	}

	void TearDown() override
	{
		delete m_object;
		MCDeletedObjectsTeardown();
		delete MCundos;
		delete m_screen;
		while (MCglobals != nullptr)
		{
			MCVariable *t_global = MCglobals;
			MCglobals = MCglobals->getnext();
			delete t_global;
		}
		MCeach = nullptr;
		MCmb = nullptr;
		MCScriptResultFinalize();
		MCErrorsFinalize();
		MCundos = m_old_undos;
		MCscreen = m_old_screen;
		MCFinalize();
	}

	// What the script of the object gives for an expression, or its error
	std::string value(const char *p_expression)
	{
		char t_here;
		MCCallStackBegin(&t_here);
		MCExecContext ctxt(m_object, m_object->gethandlers(), nullptr);
		MCAutoValueRef t_value;
		MCAutoStringRef t_text;
		ctxt.eval(ctxt, MCSTR(p_expression), &t_value);
		if (ctxt.HasError())
		{
			std::string t_error = "error " + text_of(*MCeerror);
			MCeerror->clear();
			MCperror->clear();
			return t_error;
		}
		EXPECT_TRUE(ctxt.ConvertToString(*t_value, &t_text));
		return text_of(*t_text);
	}

	// The same for a function's statements
	std::string run(const char *p_statements)
	{
		std::string t_script = std::string("function test\n") + p_statements + "\nend test";
		if (!m_object->compile(t_script.c_str()))
			return "does not compile: " + text_of(*MCperror);
		return value("test()");
	}

	TestScript *m_object;
	TestScreen *m_screen;

private:
	MCUIDC *m_old_screen;
	MCUndolist *m_old_undos;
};

#endif
