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

// OXT-Beyond: what the script language does by itself (script_language.h): this runs with an
// engine around it, and without one. What needs a command, a chunk or a function of the engine
// is in test_script_language.cpp, and what the language gives a script is in tests/lcs.

#include "script_language.h"

#include "handler.h"
#include "scriptcontexts.h"
#include "scriptflow.h"
#include "scriptpt.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace
{

class language_scripts : public ScriptLanguage
{
};

} // namespace

TEST_F(language_scripts, works_out_an_expression)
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
		{ "toUpper(\"abc\") & the length of \"abc\"", "ABC3" },
		{ "offset(\"c\", \"abcabc\", 3)", "3" },
		{ "replaceText(\"a1b22\", \"[0-9]+\", \"-\")", "a-b-" },
		{ "format(\"%05.1f|%-3s|%x\", 3.14159, \"a\", 255)", "003.1|a  |ff" },
		{ "baseConvert(\"ff\", 16, 2)", "11111111" },
		{ "max(3, 1, 2) + sum(\"1,2,3\")", "9" },
		{ "numToCodepoint(233) is \"E\" & numToCodepoint(769)", "true" },
	};
	for (const auto& t_case : s_cases)
		EXPECT_EQ(value(t_case.expression), t_case.value) << t_case.expression;
}

TEST_F(language_scripts, knows_what_a_value_is)
{
	static const struct { const char *expression, *value; } s_cases[] =
	{
		{ "\"1e3\" is a number", "true" },
		{ "\"1.5\" is an integer", "false" },
		{ "\"yes\" is not a boolean", "true" },
		{ "\"1,2\" is a point", "true" },
		{ "\"1,2,3\" is a rect", "false" },
		{ "\"light sea green\" is a color", "true" },
		{ "\"#20B2A\" is a color", "false" },
		{ "\"abc\" is not an array", "true" },
		{ "\"abc\" is an ascii string", "true" },
		{ "the length of \"a\" is strictly an integer", "true" },
		{ "\"1\" is strictly an integer", "false" },
		{ "\"1\" is strictly a string", "true" },
		{ "(1 / 2) is strictly a real", "true" },
		{ "(1 is 1) is strictly a boolean", "true" },
		{ "textEncode(\"a\", \"UTF-8\") is strictly a binary string", "true" },
		{ "empty is not strictly nothing", "true" },
		{ "\"1,1\" is within \"0,0,2,2\"", "true" },
	};
	for (const auto& t_case : s_cases)
		EXPECT_EQ(value(t_case.expression), t_case.value) << t_case.expression;
}

TEST_F(language_scripts, finds_patterns)
{
	EXPECT_EQ(run(
		"local x, y, a, b\n"
		"if not matchText(\"ab12\", \"([a-z]+)([0-9]+)\", x, y) then return \"none\"\n"
		"if not matchChunk(\"ab12\", \"(b1)\", a, b) then return \"none\"\n"
		"return y & x & a & b"), "12ab23");
}

TEST_F(language_scripts, runs_loops_and_a_switch)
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
	// (a word that means nothing is itself)
	EXPECT_EQ(run("return \"<\" & anyWord & \">\""), "<anyWord>");
}

TEST_F(language_scripts, calls_handlers)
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
		"end increased\n")) << text_of(*OXTperror);
	EXPECT_EQ(value("factorial(10)"), "3628800");
	EXPECT_EQ(value("increased()"), "9,2");
	// (the variables of a script stay)
	EXPECT_EQ(value("increased()"), "9,4");
}

// A line between the handlers that gives them other names (OXTScriptPoint::readalias). What
// scripts get of it is in tests/lcs/core/engine/handler-aliases
TEST_F(language_scripts, gives_handlers_other_names)
{
	static const struct { const char *line; bool is_one; } s_cases[] =
	{
		{ "alias \"rev*\" for \"oxt*\"", true },
		{ "\t ALIAS\t\"REV*\"For\"OXT*\" \t", true },
		{ "alias \"revOne\" for \"oxtOne\" -- an old name", true },
		{ "alias \"revOne\" for \"oxtOne\"# an old name", true },
		{ "alias \"revOne\" for \"oxtOne\"//", true },
		{ "alias \"revOne\" for \"oxtOne\"/* an old name */", true },
		{ "alias \"rev*\" for \"oxt*\"\r", true },
		{ "alias", false },
		{ "alias ", false },
		{ "alias \"", false },
		{ "alias \"rev*", false },
		{ "alias \"rev*\"", false },
		{ "alias \"rev*\" f", false },
		{ "alias \"rev*\" fo", false },
		{ "alias \"rev*\" for", false },
		{ "alias \"rev*\" for ", false },
		{ "alias \"rev*\" for \"", false },
		{ "alias \"rev*\" for \"oxt*", false },
		{ "alias \"rev*\" for \"oxt*\" -", false },
		{ "alias \"rev*\" for \"oxt*\" /", false },
		{ "alias \"rev*\" for \"oxt*\"; get 1", false },
		{ "alias \"rev*\" for \"oxt*\" \"more\"", false },
		{ "alias \"rev*\" \\\n for \"oxt*\"", false },
		{ "alias\n\"rev*\" for \"oxt*\"", false },
		{ "alias \"rev*\" for \"oxtOne\"", false },
		{ "alias \"revOne\" for \"oxt*\"", false },
		{ "alias \"\" for \"oxtOne\"", false },
		{ "alias \"revOne\" for \"\"", false },
		{ "alias \"*\" for \"oxt*\"", false },
		{ "alias \"rev*\" for \"*\"", false },
		{ "alias \"r*v*\" for \"o*t*\"", false },
		{ "alias \"rev\xC2\xA0*\" for \"oxt*\"", false },
		{ "alias\xC2\xA0\"rev*\" for \"oxt*\"", false },
		{ "\"alias\" \"rev*\" for \"oxt*\"", false },
		{ "alias8 \"rev*\" for \"oxt*\"", false },
	};
	const char *t_handler = "function oxtOne\n   return 1\nend oxtOne";
	auto has_it = [this](void) { OXTHandler *t_found; return m_object->gethandlers()->findhandler(HT_FUNCTION, OXTNAME("revOne"), t_found) == ES_NORMAL; };
	for (const auto& t_case : s_cases)
	{
		// before the handler, and after it as the last of the script
		for (const std::string& t_script : { std::string(t_case.line) + "\n" + t_handler, std::string(t_handler) + "\n" + t_case.line })
		{
			OXTAutoStringRef t_text;
			ASSERT_TRUE(OXTStringCreateWithBytes((const byte_t *)t_script.data(), t_script.size(), kOXTStringEncodingUTF8, false, &t_text));
			ASSERT_TRUE(m_object->compile(*t_text)) << t_script << "\n" << text_of(*OXTperror);
			OXTperror->clear();
			EXPECT_EQ(has_it(), t_case.is_one) << t_script;
			EXPECT_EQ(value("oxtOne()"), "1") << t_script;
		}
	}
}

// Of some handlers and several such lines, each name finds the one it found before the names were
// given, and else the first that gets it
TEST_F(language_scripts, finds_a_handler_by_each_of_its_names)
{
	std::string t_script = "alias \"c*\" for \"a*\"\nalias \"oldest\" for \"a0\"\nalias \"c*\" for \"b*\"\nalias \"b*\" for \"a*\"\n";
	const int k_count = 300;
	for (int i = 0; i < k_count; i++)
	{
		std::string t_number = std::to_string(i);
		t_script += "function a" + t_number + "\nreturn \"a" + t_number + "\"\nend a" + t_number + "\n";
		if (i % 2 == 0)
			t_script += "function B" + t_number + "\nreturn \"b" + t_number + "\"\nend B" + t_number + "\n";
		if (i % 3 == 0)
			t_script += "private function c" + t_number + "\nreturn \"c" + t_number + "\"\nend c" + t_number + "\n";
	}
	// (the second time in place of the first)
	for (int j = 0; j < 2; j++)
	{
		ASSERT_TRUE(m_object->compile(t_script.c_str())) << text_of(*OXTperror);
		for (int i = 0; i < k_count; i++)
		{
			std::string t_number = std::to_string(i);
			auto named = [&](const char *p_letter) { return value((p_letter + t_number + "()").c_str()); };
			EXPECT_EQ(named("A"), "a" + t_number);
			EXPECT_EQ(named("b"), (i % 2 == 0 ? "b" : "a") + t_number);
			EXPECT_EQ(named("C"), (i % 3 == 0 ? "c" : "a") + t_number);
		}
		EXPECT_EQ(value("oldest()"), "a0");
		OXTHandler *t_found;
		EXPECT_NE(m_object->gethandlers()->findhandler(HT_FUNCTION, OXTNAME("c300"), t_found), ES_NORMAL);
		EXPECT_NE(m_object->gethandlers()->findhandler(HT_MESSAGE, OXTNAME("c1"), t_found), ES_NORMAL);
	}
	ASSERT_TRUE(m_object->compile("function a1\nend a1"));
	OXTHandler *t_found;
	EXPECT_NE(m_object->gethandlers()->findhandler(HT_FUNCTION, OXTNAME("c1"), t_found), ES_NORMAL);
}

TEST_F(language_scripts, keeps_what_goes_wrong_for_others_from_the_script)
{
	OXTExecContext ctxt(m_object, nullptr, nullptr);
	{
		OXTExecStatOfOthers t_others(ctxt);
		ctxt.Throw();
		EXPECT_TRUE(ctxt.HasError());
	}
	EXPECT_FALSE(ctxt.HasError());

	// And an error of the script's own is still there afterwards
	ctxt.Throw();
	{
		OXTExecStatOfOthers t_others(ctxt);
		EXPECT_FALSE(ctxt.HasError());
	}
	EXPECT_TRUE(ctxt.HasError());
}

TEST_F(language_scripts, notes_a_hundred_handlers_at_most)
{
	OXTExecContext t_first(m_object, nullptr, nullptr), t_other(m_object, nullptr, nullptr);
	OXTExecContext t_deeper(m_object, nullptr, nullptr);
	std::vector<std::unique_ptr<OXTScriptContextsEntry>> t_entries;
	t_entries.emplace_back(new OXTScriptContextsEntry(t_first));
	while (t_entries.size() < OXTScriptContexts::kMost)
		t_entries.emplace_back(new OXTScriptContextsEntry(t_other));
	t_entries.emplace_back(new OXTScriptContextsEntry(t_deeper, 7, 3));
	EXPECT_EQ(OXTScriptContexts::GetCount(), 100u);
	EXPECT_EQ(OXTScriptContexts::Get(0), &t_first);
	EXPECT_EQ(OXTScriptContexts::Get(99), &t_other);
	EXPECT_EQ(t_deeper.GetLine(), 0);

	// The one that was not noted takes nobody off
	t_entries.pop_back();
	EXPECT_EQ(OXTScriptContexts::GetCount(), 100u);
	t_entries.pop_back();
	EXPECT_EQ(OXTScriptContexts::GetCount(), 99u);
	while (!t_entries.empty())
		t_entries.pop_back();
	EXPECT_EQ(OXTScriptContexts::GetCount(), 0u);
}

TEST_F(language_scripts, knows_which_handler_the_debugger_looks_at)
{
	OXTExecContext t_outer(m_object, nullptr, nullptr), t_inner(m_object, nullptr, nullptr);
	EXPECT_EQ(OXTScriptContexts::GetDebugged(), nullptr);
	{
		OXTScriptContextsEntry t_waits(t_outer);
		EXPECT_EQ(OXTScriptContexts::GetDebugged(), nullptr);
		OXTScriptContexts::SetDebugged(1);
		EXPECT_EQ(OXTScriptContexts::GetDebugged(), nullptr);
		{
			OXTScriptContextsEntry t_waits_too(t_inner);
			EXPECT_EQ(OXTScriptContexts::GetDebugged(), &t_inner);
			OXTScriptContexts::SetDebugged(0);
			EXPECT_EQ(OXTScriptContexts::GetDebugged(), &t_outer);
			OXTScriptContexts::SetDebugged(1);
		}
		// It has ended. (What was on the stack there was used all the same)
		EXPECT_EQ(OXTScriptContexts::GetDebugged(), nullptr);
		OXTScriptContexts::SetDebugged(0);
		OXTScriptContexts::SetNoneDebugged();
		EXPECT_EQ(OXTScriptContexts::GetDebugged(), nullptr);
	}
}

TEST_F(language_scripts, has_global_variables)
{
	// "msg" is there without a declaration, in every script. (What "put"
	// does with "msg" is each platform's own: a server writes it to its page)
	OXTVariable *t_own = OXTGlobalVariablesGetNewest();
	ASSERT_TRUE(OXTGlobalVariablesGetMessageBox()->setvalueref(OXTNAME("3")));
	EXPECT_EQ(run("return msg + 1"), "4");
	EXPECT_EQ(value("msg"), "3");
	EXPECT_EQ(OXTGlobalVariablesGetNewest(), t_own);

	// Any other one is there from when a script names it, for all scripts
	EXPECT_EQ(run("global gFirst, gSecond\nput 7 into gFirst\nput 8 into gSecond\nreturn gFirst"), "7");
	EXPECT_EQ(run("global gFirst\nreturn gFirst"), "7");
	OXTVariable *t_second = OXTGlobalVariablesGetNewest();
	ASSERT_NE(t_second, nullptr);
	EXPECT_TRUE(t_second->hasname(OXTNAME("gSecond")));
	ASSERT_NE(t_second->getnext(), nullptr);
	EXPECT_TRUE(t_second->getnext()->hasname(OXTNAME("gFirst")));

	// The engine can add one of its own, and what came last can go again
	OXTVariable *t_engines = nullptr;
	ASSERT_TRUE(OXTVariable::createwithname(OXTNAME("$_OWN"), t_engines));
	ASSERT_TRUE(t_engines->setvalueref(OXTNAME("own")));
	OXTGlobalVariablesAdd(t_engines);
	EXPECT_EQ(OXTVariable::lookupglobal(OXTNAME("$_OWN")), t_engines);
	EXPECT_EQ(run("return $_OWN"), "own");
	// (a script that uses it goes first)
	ASSERT_TRUE(m_object->compile("on nothing\nend nothing"));
	OXTGlobalVariablesDeleteNewerThan(t_second);
	EXPECT_EQ(OXTGlobalVariablesGetNewest(), t_second);
	EXPECT_EQ(OXTVariable::lookupglobal(OXTNAME("$_OWN")), nullptr);
	EXPECT_EQ(OXTVariable::lookupglobal(OXTNAME("GFIRST")), t_second->getnext());
}

TEST_F(language_scripts, says_what_is_wrong_with_a_script)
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
		OXTperror->geterrorloc(t_line, t_column);
		EXPECT_EQ(t_line, t_case.line) << t_case.script << "\n" << text_of(*OXTperror);
		EXPECT_TRUE(OXTeerror->isclear());
	}
	// The next one is not blamed for it
	EXPECT_TRUE(m_object->compile("on a\nend a"));
	EXPECT_TRUE(OXTperror->isclear());
}

// The key of an array that is wrong, and a text or a comment that has no end, are errors:
// "set the script" says so, and the IDE shows them. But the script compiles, and runs
TEST_F(language_scripts, notes_an_error_and_compiles)
{
	static const struct { const char *script; Parse_errors error; } s_cases[] =
	{
		{ "function test\n   get tList[ ]\n   return 5\nend test", PE_VARIABLE_BADINDEX },
		{ "function test\n   get tList[\"a\"\n   return 5\nend test", PE_VARIABLE_NORBRACE },
		{ "function test\"\n   return 5\nend test", PE_PARSE_BADLIT },
		{ "function test/* more\n   return 5\nend test", PE_PARSE_BADCHAR },
	};
	for (const auto& t_case : s_cases)
	{
		EXPECT_TRUE(m_object->compile(t_case.script)) << t_case.script;
		EXPECT_NE(text_of(*OXTperror).find(std::to_string(t_case.error)), std::string::npos) << t_case.script << "\n" << text_of(*OXTperror);
		OXTperror->clear();
		EXPECT_EQ(value("test()"), "5") << t_case.script;
	}
}

// Whoever reads a script tells the script point what is wrong with it. That knows the
// line, the word that was read last, and the column. (That is where the word before it
// begins, in every engine since LiveCode's.)
TEST_F(language_scripts, writes_down_where_a_script_is_wrong)
{
	OXTScriptPoint sp(m_object, nullptr, OXTSTR("get one two\n  put three"));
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
	EXPECT_EQ(text_of(*OXTperror),
			  std::to_string(PE_GET_BADEXP) + ",1,5,two\n" +
			  std::to_string(PE_STATEMENT_NOTSEP) + ",2,1,put\n" +
			  std::to_string(PE_PUT_BADEXP) + ",7,3");
	OXTperror->clear();

	// What is only tried is not written down
	{
		OXTErrorsLocked t_locked;
		sp.adderror(PE_GET_BADEXP);
		sp.adderror(PE_PUT_BADEXP, 7, 3);
	}
	EXPECT_TRUE(OXTperror->isclear());
	EXPECT_TRUE(OXTeerror->isclear());
}

TEST_F(language_scripts, catches_an_error)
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
	EXPECT_TRUE(OXTeerror->isclear());
	EXPECT_EQ(run("throw \"mine\""), "error mine");
}

TEST_F(language_scripts, stops_at_an_exit_to_top)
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
	EXPECT_TRUE(OXTExitToTop::IsAsked());
	OXTExitToTop::SetAsked(false);
	// The finally part starts, but goes no further than its first statement
	EXPECT_EQ(value("steps()"), "ab");

	// The call of a function there ends it, and all goes on
	EXPECT_EQ(value("outer(true)"), "");
	EXPECT_FALSE(OXTExitToTop::IsAsked());
	EXPECT_EQ(value("steps()"), "abfc");
}

// However a try is left, it is no longer open. While one is, a message that the engine sends
// says nothing of its error
TEST_F(language_scripts, leaves_no_try_open)
{
	static const char *k_scripts[] =
	{
		"try\nend try",
		"try\nput 1 into tX\nend try",
		"try\nthrow \"a\"\nend try",
		"try\nreturn 1\ncatch e\nend try",
		"try\nthrow \"a\"\ncatch e\nthrow \"b\"\nend try",
		"try\nthrow \"a\"\ncatch e\nthrow \"b\"\nfinally\nput 1 into tX\nend try",
		"try\nthrow \"a\"\ncatch e\nput 1 into tX\nfinally\nthrow \"c\"\nend try",
		"try\nthrow \"a\"\ncatch e\npass test\nend try",
		"try\ntry\nthrow \"a\"\nfinally\nreturn 2\nend try\ncatch e\nend try",
		"repeat 2\ntry\nexit repeat\nfinally\nnext repeat\nend try\nend repeat",
		"try\nexit to top\nfinally\nput 1 into tX\nend try",
	};
	for (const char *t_script : k_scripts)
	{
		run(t_script);
		EXPECT_EQ(0, OXTOpenTry::Count()) << t_script;
		OXTExitToTop::SetAsked(false);
		OXTeerror->clear();
	}

	OXTOpenTry t_one;
	EXPECT_EQ(1, OXTOpenTry::Count());
	EXPECT_EQ(run("try\nthrow \"a\"\ncatch e\nreturn e\nend try"), "a");
	EXPECT_EQ(1, OXTOpenTry::Count());
}

TEST_F(language_scripts, stops_a_handler_that_calls_itself_without_end)
{
#if defined(__SANITIZE_ADDRESS__)
	// (Each call takes more of the stack then, and it would stop at fewer lines)
	char t_here;
	OXTCallStackBegin(&t_here);
	OXTCallStackSetRecursionLimit(3 * OXTCallStackGetRecursionLimit(), &t_here);
#endif
	std::string t_error = run("return test()");
	EXPECT_EQ(t_error.substr(0, 12), "error 2,0,0\n");
	// There are no more lines than these, however deep it was
	EXPECT_EQ(std::count(t_error.begin(), t_error.end(), '\n') + 1, 1025);
}

namespace
{

// p_first, and then p_more p_count times
std::string row(const char *p_first, const char *p_more, int p_count, const char *p_last = "")
{
	std::string t_row = p_first;
	for (int i = 0; i < p_count; i++)
		t_row += p_more;
	return t_row + p_last;
}

} // namespace

// Each operator works out all that is before it, so the last one would wait on the stack
// for as many as there are here
TEST_F(language_scripts, works_out_rows_that_are_longer_than_the_stack)
{
	EXPECT_EQ(value(row("0", "+1", 200000).c_str()), "200000");
	EXPECT_EQ(value(row("200000", "-1", 200000).c_str()), "0");
	EXPECT_EQ(value(row("true", " and true", 200000).c_str()), "true");
	EXPECT_EQ(value(row("the length of (\"\"", "&\"a\"", 20000, ")").c_str()), "20000");
	EXPECT_EQ(value(row("", "not ", 200001, "true").c_str()), "false");
	EXPECT_EQ(value(row(row("", "-(", 200001, "1").c_str(), ")", 200001).c_str()), "-1");
}

// Where each needs the value of the next one, there is a value or an error
TEST_F(language_scripts, stops_at_what_is_too_deep_for_the_stack)
{
	EXPECT_EQ(value(row(row("", "1+(", 1000, "1").c_str(), ")", 1000).c_str()), "1001");
	EXPECT_EQ(value(row(row("", "abs(", 1000, "-1").c_str(), ")", 1000).c_str()), "1");
	EXPECT_EQ(value(row("2", "^1", 1000).c_str()), "2");

	static const struct { const char *more, *middle, *end; } s_cases[] =
	{
		{ "1+(", "1", ")" },
		{ "abs(", "1", ")" },
		{ "1^", "1", "" },
		{ "(", "1", ")" },
	};
	for (const auto& t_case : s_cases)
	{
		std::string t_text = row("", t_case.more, 300000, t_case.middle);
		std::string t_value = value(row(t_text.c_str(), t_case.end, 300000).c_str());
		EXPECT_TRUE(t_value == "1" || t_value == "300001" || t_value.substr(0, 6) == "error ")
			<< t_case.more << ": " << t_value.substr(0, 60);
	}

	// All works as before after that
	EXPECT_EQ(value("1+(2+(3+4))"), "10");
}

TEST_F(language_scripts, tells_70000_variables_of_a_handler_apart)
{
	OXTHandler t_handler(HT_FUNCTION, false);
	OXTNewAutoNameRef t_late;
	for (uindex_t i = 0; i < 70000; i++)
	{
		OXTAutoStringRef t_text;
		OXTNewAutoNameRef t_name;
		ASSERT_TRUE(OXTStringFormat(&t_text, "v%u", i));
		ASSERT_TRUE(OXTNameCreate(*t_text, &t_name));
		if (i == 66000)
			t_late = *t_name;

		OXTVarref *t_ref = nullptr;
		ASSERT_EQ(t_handler.newvar(*t_name, kOXTEmptyString, &t_ref), PS_NORMAL);
		ASSERT_EQ(t_ref->getindex(), i);
		delete t_ref;
	}

	OXTVarref *t_ref = nullptr;
	ASSERT_EQ(t_handler.findvar(*t_late, &t_ref), PS_NORMAL);
	EXPECT_EQ(t_ref->getindex(), 66000u);
	delete t_ref;

	// As when a statement that has declared some does not compile
	uindex_t t_counts[3];
	t_handler.getdeclarations(t_counts);
	EXPECT_EQ(t_counts[0], 70000u);
	t_counts[0] = 3;
	t_handler.undeclare(t_counts);
	t_handler.getdeclarations(t_counts);
	EXPECT_EQ(t_counts[0], 3u);
	ASSERT_EQ(t_handler.newvar(*t_late, kOXTEmptyString, &t_ref), PS_NORMAL);
	EXPECT_EQ(t_ref->getindex(), 3u);
	delete t_ref;
}

TEST_F(language_scripts, goes_to_the_right_case_of_a_very_long_switch)
{
	std::string t_script = "local t\nrepeat for each item n in \"2,40000,69999,none\"\nswitch n\n";
	for (int i = 0; i < 70000; i++)
	{
		std::string t_number = std::to_string(i);
		t_script += "case " + t_number + "\nput " + t_number + " & comma after t\nbreak\n";
	}
	t_script += "default\nput \"default\" after t\nend switch\nend repeat\nreturn t";
	EXPECT_EQ(run(t_script.c_str()), "2,40000,69999,default");
}
