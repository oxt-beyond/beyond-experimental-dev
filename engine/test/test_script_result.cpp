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

// The owner of 'the result' (scriptresult.h), as the engine's own functions use it.
// What a script gets of it is in test_script_language.cpp and in the script tests.

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "exec-context.h"
#include "scriptresult.h"
#include "variable.h"

#include <string>

namespace
{

class script_result : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		ASSERT_TRUE(MCScriptResultInitialize());
	}

	void TearDown() override
	{
		MCScriptResultFinalize();
		MCFinalize();
	}

	static std::string text(void)
	{
		MCExecContext ctxt(nullptr, nullptr, nullptr);
		MCAutoValueRef t_value;
		MCAutoStringRef t_text;
		MCAutoStringRefAsUTF8String t_utf8;
		if (!MCScriptResultCopy(&t_value) || !ctxt.ConvertToString(*t_value, &t_text) ||
		    !t_utf8.Lock(*t_text))
			return "(nothing)";
		return *t_utf8;
	}
};

} // namespace

TEST_F(script_result, is_clear_then_what_was_set)
{
	EXPECT_TRUE(MCScriptResultIsClear());
	// (this is for an empty text that somebody has set)
	EXPECT_FALSE(MCScriptResultIsEmpty());
	EXPECT_EQ(text(), "");

	MCScriptResultSet("can't open file");
	EXPECT_FALSE(MCScriptResultIsClear());
	EXPECT_FALSE(MCScriptResultIsEmpty());
	EXPECT_EQ(text(), "can't open file");

	MCScriptResultSet("");
	EXPECT_FALSE(MCScriptResultIsClear());
	EXPECT_TRUE(MCScriptResultIsEmpty());

	// (as when a library of the system has no words for what is wrong)
	MCScriptResultSet(static_cast<const char *>(nullptr));
	EXPECT_TRUE(MCScriptResultIsEmpty());

	EXPECT_TRUE(MCScriptResultSetValue(MCSTR("a text")));
	EXPECT_EQ(text(), "a text");
	MCScriptResultSetNumber(2.5);
	EXPECT_EQ(text(), "2.5");

	MCScriptResultClear();
	EXPECT_TRUE(MCScriptResultIsClear());
}

TEST_F(script_result, is_gone_before_and_after)
{
	MCScriptResultFinalize();
	MCAutoValueRef t_value;
	EXPECT_FALSE(MCScriptResultCopy(&t_value));
	{
		// (a signal can come before the engine has a result)
		MCScriptResultKeeper t_keeper;
	}
	EXPECT_FALSE(MCScriptResultCopy(&t_value));

	ASSERT_TRUE(MCScriptResultInitialize());
	EXPECT_TRUE(MCScriptResultIsClear());
	// Windows' engine makes it twice: what it said while it started is over
	MCScriptResultSet("said while it started");
	ASSERT_TRUE(MCScriptResultInitialize());
	EXPECT_TRUE(MCScriptResultIsClear());
}

TEST_F(script_result, a_copy_stays_when_the_result_changes)
{
	MCScriptResultSet("first");
	MCAutoValueRef t_value;
	ASSERT_TRUE(MCScriptResultCopy(&t_value));
	MCScriptResultSet("second");
	EXPECT_TRUE(MCStringIsEqualToCString(static_cast<MCStringRef>(*t_value), "first", kMCCompareExact));
}

TEST_F(script_result, others_can_use_it_for_a_while)
{
	// (an external holds on to it)
	MCVariable *t_variable = MCScriptResultGetVariable();

	MCScriptResultSet("mine");
	{
		MCScriptResultKeeper t_keeper;
		EXPECT_TRUE(MCScriptResultIsClear());
		EXPECT_EQ(MCScriptResultGetVariable(), t_variable);
		MCScriptResultSet("the debugger's");
		{
			MCScriptResultKeeper t_inner;
			EXPECT_TRUE(MCScriptResultIsClear());
			MCScriptResultSetNumber(1);
		}
		EXPECT_EQ(text(), "the debugger's");
	}
	EXPECT_EQ(text(), "mine");
	EXPECT_EQ(MCScriptResultGetVariable(), t_variable);

	// A number stays one, and what is clear is clear, not empty
	MCScriptResultSetNumber(2.5);
	{
		MCScriptResultKeeper t_keeper;
		MCScriptResultSet("other");
	}
	double t_number;
	EXPECT_TRUE(t_variable->fetchdouble(t_number));
	EXPECT_EQ(t_number, 2.5);
	MCScriptResultClear();
	{
		MCScriptResultKeeper t_keeper;
		MCScriptResultSet("other");
	}
	EXPECT_TRUE(MCScriptResultIsClear());
}

// The debugger can stop a script between a handler's 'return x for error' and what its
// caller makes of that
TEST_F(script_result, how_it_was_returned_is_kept_too)
{
	MCExecContext ctxt(nullptr, nullptr, nullptr);
	ctxt.SetTheReturnError(MCSTR("bad"));
	{
		MCScriptResultKeeper t_keeper;
		// (nobody has returned anything in here yet)
		MCScriptResultSet("other");
		MCExecValue t_value;
		MCScriptResultFinishFunction(ctxt, t_value);
		ASSERT_EQ(t_value.type, kMCExecValueTypeValueRef);
		EXPECT_FALSE(MCValueIsEmpty(t_value.valueref_value));
		MCExecTypeRelease(t_value);
	}
	EXPECT_EQ(text(), "bad");
	MCExecValue t_value;
	MCScriptResultFinishFunction(ctxt, t_value);
	EXPECT_TRUE(MCValueIsEmpty(t_value.valueref_value));
	EXPECT_EQ(text(), "bad");
	MCExecTypeRelease(t_value);

	// It has been taken: this is an ordinary result now
	MCScriptResultFinishFunction(ctxt, t_value);
	EXPECT_FALSE(MCValueIsEmpty(t_value.valueref_value));
	MCExecTypeRelease(t_value);
	EXPECT_FALSE(ctxt.HasError());
}
