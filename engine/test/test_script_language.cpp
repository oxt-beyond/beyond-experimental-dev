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

// OXT-Beyond: the script language with nothing around it. There is no window, no
// stack and no event loop here, and the engine has not started: SetUp makes all that a
// script needs to be compiled and to run, as long as it only works something out. What
// the language gives a script is in tests/lcs; what is held here is that it needs no
// more than this (docs/development/script-pipeline.md).

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "callstack.h"
#include "debug.h"
#include "exec.h"
#include "exec-keywords.h"
#include "globals.h"
#include "scriptresult.h"
#include "handler.h"
#include "hndlrlst.h"
#include "mcerror.h"
#include "mcstring.h"
#include "object.h"
#include "param.h"
#include "scriptpt.h"
#include "system.h"
#include "uidc.h"
#include "undolst.h"
#include "util.h"
#include "variable.h"

#include <ctype.h>

#include <algorithm>
#include <string>

namespace
{

std::string text_of(MCStringRef p_string)
{
	MCAutoStringRefAsUTF8String t_text;
	EXPECT_TRUE(t_text.Lock(p_string));
	return *t_text;
}

std::string text_of(MCError& p_error)
{
	MCAutoStringRef t_text;
	EXPECT_TRUE(p_error.copyasstringref(&t_text));
	return text_of(*t_text);
}

// An object that has a script, and is in no stack
class Script : public MCObject
{
public:
	bool compile(const char *p_script)
	{
		if (hlist == nullptr)
			hlist = new MCHandlerlist;
		return hlist->parse(this, MCSTR(p_script)) == PS_NORMAL;
	}

	bool visit_self(MCObjectVisitor *) override
	{
		return true;
	}
};

// All that a script asks of the screen: whether the user has stopped it, which is
// after so many questions here
class Screen : public MCUIDC
{
public:
	Boolean abortkey() override
	{
		return questions_left-- == 0;
	}

	int questions_left = -1;
};

class script_language : public ::testing::Test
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
		MCscreen = m_screen = new Screen;

		// (an object takes itself out of these when it is deleted)
		MCundos = new MCUndolist;
		MCDeletedObjectsSetup();
		m_object = new Script;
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

	Script *m_object;
	Screen *m_screen;

private:
	MCUIDC *m_old_screen;
	MCUndolist *m_old_undos;
};

} // namespace

TEST_F(script_language, works_out_an_expression)
{
	static const struct { const char *expression, *value; } s_cases[] =
	{
		{ "1 + 2 * 3", "7" },
		{ "(1 + 2) * 3", "9" },
		{ "2 ^ 3 ^ 2", "512" },
		{ "-7 div 2 & comma & -7 mod 2", "-3,-1" },
		{ "\"3\" + \"4.5\"", "7.5" },
		{ "1 / 3", "0.333333" },
		{ "\"a\" & \"b\" && \"c\"", "ab c" },
		{ "\"A\" is \"a\"", "true" },
		{ "\"2.0\" is 2", "true" },
		{ "\"b\" < \"a\" or not (1 > 2)", "true" },
		{ "\"b\" is among the items of \"a,b,c\"", "true" },
		{ "char 2 to 4 of \"abcdef\"", "bcd" },
		{ "last word of \"x y  z\"", "z" },
		{ "item -2 of \"a,b,c\"", "b" },
		{ "the number of lines in (\"a\" & return & \"b\")", "2" },
		{ "toUpper(\"abc\") & the length of \"abc\"", "ABC3" },
		{ "offset(\"c\", \"abcabc\", 3)", "3" },
		{ "replaceText(\"a1b22\", \"[0-9]+\", \"-\")", "a-b-" },
		{ "format(\"%05.1f|%-3s|%x\", 3.14159, \"a\", 255)", "003.1|a  |ff" },
		{ "baseConvert(\"ff\", 16, 2)", "11111111" },
		{ "max(3, 1, 2) + sum(\"1,2,3\")", "9" },
		{ "base64Encode(\"abc\")", "YWJj" },
		{ "numToCodepoint(233) is \"E\" & numToCodepoint(769)", "true" },
		{ "value(\"6 * 7\")", "42" },
	};
	for (const auto& t_case : s_cases)
		EXPECT_EQ(value(t_case.expression), t_case.value) << t_case.expression;
}

TEST_F(script_language, runs_statements)
{
	EXPECT_EQ(run(
		"local t\n"
		"repeat with i = 1 to 9\n"
		"   if i is 3 then next repeat\n"
		"   if i > 5 then exit repeat\n"
		"   put i after t\n"
		"end repeat\n"
		"repeat for each word w in \"a b c\"\n"
		"   put w after t\n"
		"end repeat\n"
		"repeat 2\n"
		"   put \".\" after t\n"
		"end repeat\n"
		"return t"), "1245abc..");
	EXPECT_EQ(run(
		"switch \"b\"\n"
		"case \"a\"\n   return 1\n"
		"case \"b\"\n"
		"case \"c\"\n   return 2\n"
		"default\n   return 3\n"
		"end switch"), "2");
	EXPECT_EQ(run(
		"local a\n"
		"put 1 into a[\"x\"][\"y\"]\n"
		"add 4 to a[\"x\"][\"z\"]\n"
		"put a[\"x\"] into a\n"
		"combine a using comma and \":\"\n"
		"return a"), "y:1,z:4");
	EXPECT_EQ(run(
		"local t = \"10,-9,8\"\n"
		"sort items of t descending numeric by the abs of each\n"
		"filter items of t without \"-*\"\n"
		"replace comma with \"/\" in t\n"
		"put \"<\" before t\n"
		"return t"), "<10/8");
	EXPECT_EQ(run("do \"get 3\" & return & \"put it + 1 into it\"\nreturn it"), "4");
	// (a word that means nothing is itself)
	EXPECT_EQ(run("return \"<\" & anyWord & \">\""), "<anyWord>");
}

TEST_F(script_language, calls_handlers)
{
	ASSERT_TRUE(m_object->compile(
		"local sCount = 0\n"
		"constant kTwo = 2\n"
		"\n"
		"function factorial n\n"
		"   if n <= 1 then return 1\n"
		"   return n * factorial(n - 1)\n"
		"end factorial\n"
		"\n"
		"private command increase @xNumber, pBy\n"
		"   add pBy to xNumber\n"
		"   add 1 to sCount\n"
		"end increase\n"
		"\n"
		"function increased\n"
		"   local t = 5\n"
		"   increase t, kTwo\n"
		"   increase t, kTwo\n"
		"   return t & comma & sCount\n"
		"end increased\n"
		"\n"
		"function parameters\n"
		"   return paramCount() & param(2)\n"
		"end parameters\n")) << text_of(*MCperror);
	EXPECT_EQ(value("factorial(10)"), "3628800");
	EXPECT_EQ(value("increased()"), "9,2");
	// (the variables of a script stay)
	EXPECT_EQ(value("increased()"), "9,4");
	EXPECT_EQ(value("parameters(1, \"b\", 3)"), "3b");
}

TEST_F(script_language, gives_a_result_in_three_ways)
{
	ASSERT_TRUE(m_object->compile(
		"on plain\n   return 1\nend plain\n"
		"on good\n   return 2 for value\nend good\n"
		"on bad\n   return 3 for error\nend bad\n"
		"on nothing\n   get 5\nend nothing\n"
		"\n"
		"function commands\n"
		"   local t\n"
		"   put \"old\" into it\n"
		"   plain\n   put it & \"/\" & the result & return after t\n"
		"   good\n   put it & \"/\" & the result & return after t\n"
		"   bad\n   put it & \"/\" & the result & return after t\n"
		"   put \"old\" into it\n"
		"   nothing\n   put it & \"/\" & the result after t\n"
		"   return t\n"
		"end commands\n"
		"\n"
		"function functions\n"
		"   local t\n"
		"   put plain() & \"/\" & the result & return after t\n"
		"   put good() & \"/\" & the result & return after t\n"
		"   put bad() & \"/\" & the result after t\n"
		"   return t\n"
		"end functions\n"
		"function plain\n   return 1\nend plain\n"
		"function good\n   return 2 for value\nend good\n"
		"function bad\n   return 3 for error\nend bad\n")) << text_of(*MCperror);
	EXPECT_EQ(value("commands()"), "old/1\n2/\n/3\nold/");
	EXPECT_EQ(value("functions()"), "1/1\n2/\n/3");
}

TEST_F(script_language, leaves_the_result_as_the_last_command_left_it)
{
	ASSERT_TRUE(m_object->compile(
		"on returns\n   return 1\nend returns\n"
		"on returnsNothing\n   returns\nend returnsNothing\n"
		"function f\n   returnsNothing\n   return the result & param(0) & param(1) & \".\"\nend f\n"));
	EXPECT_EQ(value("f()"), "1f.");
}

TEST_F(script_language, knows_whose_handler_has_called)
{
	Script *t_other = new Script;
	MCExecContext t_context(m_object, nullptr, nullptr), t_caller(t_other, nullptr, nullptr);
	MCExecContext *t_old_caller = MCECptr;
	MCECptr = &t_caller;
	EXPECT_EQ(t_context.GetHandleOfCaller().Get(), t_other);
	// The engine has called this one
	MCECptr = nullptr;
	EXPECT_EQ(t_context.GetHandleOfCaller().Get(), m_object);
	MCECptr = t_old_caller;
	delete t_other;
}

TEST_F(script_language, says_what_is_wrong_with_a_script)
{
	static const struct { const char *script; const char *first; uint2 line; } s_cases[] =
	{
		{ "on a\n   put 1 into\nend a", "", 2 },
		{ "on a\n   if true then\n      get 1\nend a", "", 4 },
		{ "on a\n   get \"no end\nend a", "", 2 },
		{ "on a\n   get (1 + \nend a", "", 2 },
		{ "local a, 2\n", "", 1 },
		{ "on a\n\n\n   repeat with 5\n   end repeat\nend a", "", 4 },
	};
	for (const auto& t_case : s_cases)
	{
		EXPECT_FALSE(m_object->compile(t_case.script)) << t_case.script;
		uint2 t_line, t_column;
		MCperror->geterrorloc(t_line, t_column);
		EXPECT_EQ(t_line, t_case.line) << t_case.script << "\n" << text_of(*MCperror);
		EXPECT_TRUE(MCeerror->isclear());
	}
	// The next one is not blamed for it
	EXPECT_TRUE(m_object->compile("on a\nend a"));
	EXPECT_TRUE(MCperror->isclear());
}

// Whoever reads a script tells the script point what is wrong with it. That knows the
// line, the word that was read last, and the column. (That is where the word before it
// begins, in every engine since LiveCode's.)
TEST_F(script_language, writes_down_where_a_script_is_wrong)
{
	MCScriptPoint sp(m_object, nullptr, MCSTR("get one two\n  put three"));
	Symbol_type t_type;
	for (int i = 0; i < 3; i++)
		ASSERT_EQ(sp.next(t_type), PS_NORMAL);
	sp.adderror(PE_GET_BADEXP);
	ASSERT_EQ(sp.next(t_type), PS_EOL);
	ASSERT_EQ(sp.skip_eol(), PS_NORMAL);
	ASSERT_EQ(sp.next(t_type), PS_NORMAL);
	sp.adderror(PE_STATEMENT_NOTSEP);
	// Or it is told where, for what began before that
	sp.adderror(PE_PUT_BADEXP, 7, 3);
	EXPECT_EQ(text_of(*MCperror),
			  std::to_string(PE_GET_BADEXP) + ",1,5,two\n" +
			  std::to_string(PE_STATEMENT_NOTSEP) + ",2,1,put\n" +
			  std::to_string(PE_PUT_BADEXP) + ",7,3");
	MCperror->clear();

	// What is only tried is not written down
	MCerrorlock++;
	sp.adderror(PE_GET_BADEXP);
	sp.adderror(PE_PUT_BADEXP, 7, 3);
	MCerrorlock--;
	EXPECT_TRUE(MCperror->isclear());
	EXPECT_TRUE(MCeerror->isclear());
}

TEST_F(script_language, says_where_an_error_came_from)
{
	ASSERT_TRUE(m_object->compile(
		"function outer\n"
		"   inner\n"
		"   return 1\n"
		"end outer\n"
		"on inner\n"
		"   get 1 / 0\n"
		"end inner\n"));
	// Each line is what failed, its line and its column; and the handler and the
	// object, where one of them ends
	EXPECT_EQ(value("outer()"),
	          "error "
	          "153,6,1\n"
	          "223,6,1\n"
	          "241,6,1,inner\n"
	          "353,0,0,the templateControl\n"
	          "573,2,1,inner\n"
	          "241,2,1,outer\n"
	          "353,0,0,the templateControl\n"
	          "219,0,1,outer\n"
	          "831,0,1");
}

TEST_F(script_language, catches_an_error)
{
	EXPECT_EQ(run(
		"local t\n"
		"try\n"
		"   put \"a\" after t\n"
		"   throw \"mine\"\n"
		"   put \"b\" after t\n"
		"catch tError\n"
		"   put tError after t\n"
		"finally\n"
		"   put \"c\" after t\n"
		"end try\n"
		"return t"), "aminec");
	EXPECT_TRUE(MCeerror->isclear());
	EXPECT_EQ(run("throw \"mine\""), "error mine");
}

TEST_F(script_language, stops_when_the_user_says_so)
{
	ASSERT_TRUE(m_object->compile(
		"local sTurns = 0\n"
		"on forever\n"
		"   repeat forever\n"
		"      add 1 to sTurns\n"
		"   end repeat\n"
		"end forever\n"
		"function turns\n"
		"   return sTurns\n"
		"end turns\n"
		"function test\n"
		"   forever\n"
		"end test\n"));
	// (it is asked at each call, of which there are two, and after each turn of a loop)
	m_screen->questions_left = 5;
	EXPECT_EQ(value("test()"),
	          "error "
	          "488,4,1\n"
	          "241,3,1,forever\n"
	          "353,0,0,the templateControl\n"
	          "573,11,1,forever\n"
	          "241,11,1,test\n"
	          "353,0,0,the templateControl\n"
	          "219,0,1,test\n"
	          "831,0,1");
	EXPECT_EQ(value("turns()"), "4");
}

TEST_F(script_language, stops_at_an_exit_to_top)
{
	ASSERT_TRUE(m_object->compile(
		"local sSteps\n"
		"function steps\n"
		"   return sSteps\n"
		"end steps\n"
		"function nothing\n"
		"end nothing\n"
		"function outer pCall\n"
		"   put \"a\" into sSteps\n"
		"   try\n"
		"      inner\n"
		"   catch tError\n"
		"      put \"no error\" after sSteps\n"
		"   finally\n"
		"      if pCall then get nothing()\n"
		"      put \"f\" after sSteps\n"
		"   end try\n"
		"   put \"c\" after sSteps\n"
		"end outer\n"
		"on inner\n"
		"   put \"b\" after sSteps\n"
		"   exit to top\n"
		"   put \"d\" after sSteps\n"
		"end inner\n"));
	EXPECT_EQ(value("outer(false)"), "");
	// It is no error, and whoever has started it has to see to it
	EXPECT_TRUE(bool(MCexitall));
	MCexitall = False;
	// The finally part starts, but goes no further than its first statement
	EXPECT_EQ(value("steps()"), "ab");

	// The call of a function there ends it, and all goes on
	EXPECT_EQ(value("outer(true)"), "");
	EXPECT_FALSE(bool(MCexitall));
	EXPECT_EQ(value("steps()"), "abfc");
}

TEST_F(script_language, stops_a_handler_that_calls_itself_without_end)
{
	std::string t_error = run("return test()");
	EXPECT_EQ(t_error.substr(0, 12), "error 2,0,0\n");
	// There are no more lines than these, however deep it was
	EXPECT_EQ(std::count(t_error.begin(), t_error.end(), '\n') + 1, 1025);
}
