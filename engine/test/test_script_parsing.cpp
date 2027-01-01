/* Copyright (C) 2027 OXT-Beyond contributors.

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

// OXT-Beyond: how the script compiler reads an expression, a property and a chunk: the values
// that it makes of them, and the errors that somebody gets who writes one wrong, each with the
// place in the line. All of them are worked out here without an object around (script_language.h);
// what a chunk finds in a stack is in tests/lcs/core/interface/object-references.livecodescript.

#include "script_language.h"

#include "engine-settings.h"
#include "parseerrors.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

// The names of the errors that are met here
#define PARSE_ERROR(name) { PE_##name, #name }
const struct { int number; const char *name; } s_errors[] =
{
	PARSE_ERROR(ADD_BADDEST),
	PARSE_ERROR(AVERAGE_BADPARAM),
	PARSE_ERROR(CHUNK_BADDEST),
	PARSE_ERROR(CHUNK_BADEXP),
	PARSE_ERROR(CHUNK_BADORDER),
	PARSE_ERROR(CHUNK_BADPREP),
	PARSE_ERROR(CHUNK_BADRANGE),
	PARSE_ERROR(CHUNK_NOCHUNK),
	PARSE_ERROR(CHUNK_NOENDEXP),
	PARSE_ERROR(CHUNK_NOSTARTEXP),
	PARSE_ERROR(CHUNK_NOVARIABLE),
	PARSE_ERROR(DELETE_BADVAREXP),
	PARSE_ERROR(EXPRESSION_BADCHUNK),
	PARSE_ERROR(EXPRESSION_BADFUNCTION),
	PARSE_ERROR(EXPRESSION_DOUBLEBINOP),
	PARSE_ERROR(EXPRESSION_NOBINOP),
	PARSE_ERROR(EXPRESSION_NOFACT),
	PARSE_ERROR(EXPRESSION_NORPAR),
	PARSE_ERROR(EXPRESSION_NOTFACT),
	PARSE_ERROR(EXPRESSION_NOTLITERAL),
	PARSE_ERROR(EXPRESSION_WANTRPAR),
	PARSE_ERROR(FACTOR_BADPARAM),
	PARSE_ERROR(FACTOR_NOOF),
	PARSE_ERROR(FACTOR_NOLPAREN),
	PARSE_ERROR(FACTOR_NORPAREN),
	PARSE_ERROR(FUNCTION_BADFORM),
	PARSE_ERROR(FUNCTION_BADPARAMS),
	PARSE_ERROR(FUNCTION_CANTMODIFY),
	PARSE_ERROR(GENERAL_CANTMODIFY),
	PARSE_ERROR(GENERAL_NOMODIFY),
	PARSE_ERROR(GET_BADEXP),
	PARSE_ERROR(HANDLERLIST_BADHANDLER),
	PARSE_ERROR(HANDLER_BADCOMMAND),
	PARSE_ERROR(HANDLER_NOCOMMAND),
	PARSE_ERROR(IS_BADVALIDTYPE),
	PARSE_ERROR(IS_NORIGHT),
	PARSE_ERROR(IS_NOVALIDTYPE),
	PARSE_ERROR(LENGTH_BADPARAM),
	PARSE_ERROR(MATCH_BADPARAM),
	PARSE_ERROR(MAX_BADPARAM),
	PARSE_ERROR(OFFSET_BADPARAMS),
	PARSE_ERROR(PARAM_BADEXP),
	PARSE_ERROR(PARSE_BADLIT),
	PARSE_ERROR(PROPERTY_BADCHUNK),
	PARSE_ERROR(PROPERTY_BADINDEX),
	PARSE_ERROR(PROPERTY_CANTMODIFY),
	PARSE_ERROR(PROPERTY_MISSINGOFORIN),
	PARSE_ERROR(PROPERTY_MISSINGTARGET),
	PARSE_ERROR(PROPERTY_NOPROP),
	PARSE_ERROR(PROPERTY_NOTAPROP),
	PARSE_ERROR(PROPERTY_NOTOF),
	PARSE_ERROR(PROPERTY_NOTOFORIN),
	PARSE_ERROR(PUT_BADCHUNK),
	PARSE_ERROR(SET_NOPROP),
	PARSE_ERROR(SET_NOTO),
	PARSE_ERROR(SHOW_BADEFFECT),
	PARSE_ERROR(SHOW_BADTARGET),
	PARSE_ERROR(STATEMENT_BADPARAMS),
	PARSE_ERROR(STATEMENT_BADSEP),
	PARSE_ERROR(THERE_NOOBJECT),
	PARSE_ERROR(VARIABLE_BADINDEX),
	PARSE_ERROR(VARIABLE_NORBRACE),
	PARSE_ERROR(VISUAL_NOTVISUAL),
};
#undef PARSE_ERROR

class script_parsing : public ScriptLanguage
{
protected:
	// What is wrong with a statement: each error with its column, the first that was found
	// first. Nothing, if it compiles
	std::string wrong(const std::string& p_statement)
	{
		std::string t_script = "on test\n" + p_statement + "\nend test";
		bool t_compiles = m_object->compile(t_script.c_str());
		std::string t_errors = t_compiles ? "" : text_of(*OXTperror);
		OXTperror->clear();
		if (t_compiles)
			return "";

		std::string t_wrong;
		for (size_t t_start = 0; t_start < t_errors.size(); )
		{
			size_t t_end = std::min(t_errors.find('\n', t_start), t_errors.size());
			unsigned int t_number = 0, t_line = 0, t_column = 0;
			EXPECT_GE(sscanf(t_errors.c_str() + t_start, "%u,%u,%u", &t_number, &t_line, &t_column), 3) << t_errors;
			std::string t_name = std::to_string(t_number);
			for (const auto& t_error : s_errors)
				if (t_error.number == (int)t_number)
					t_name = t_error.name;
			// (what the handler and the script say after the statement is always the same)
			if (t_name == "HANDLER_BADCOMMAND" || t_name == "HANDLERLIST_BADHANDLER")
				break;
			t_wrong += (t_wrong.empty() ? "" : ", ") + t_name + " " + std::to_string(t_column);
			if (t_line != 2)
				t_wrong += " of line " + std::to_string(t_line);
			t_start = t_end + 1;
		}
		return t_wrong;
	}

	struct Case
	{
		const char *script;
		const char *result;
	};

	template<size_t N>
	void check_errors(const Case (&p_cases)[N])
	{
		for (const Case& t_case : p_cases)
			EXPECT_EQ(wrong(t_case.script), t_case.result) << t_case.script;
	}

	template<size_t N>
	void check_values(const Case (&p_cases)[N])
	{
		for (const Case& t_case : p_cases)
			EXPECT_EQ(run((std::string("return ") + t_case.script).c_str()), t_case.result) << t_case.script;
	}
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

TEST_F(script_parsing, an_expression_has_a_value)
{
	static const Case s_cases[] =
	{
		// The order that operators go in, and brackets
		{ "1 + 2 * 3 - 4 / 2", "5" },
		{ "(1 + 2) * (3 - 4) / 2", "-1.5" },
		{ "((((7))))", "7" },
		{ "2 ^ 3 ^ 2 & 2 * 3 ^ 2", "51218" },
		{ "100 div 7 mod 4 * 3", "6" },
		{ "1 & 2 + 3 & 4", "154" },
		{ "3 > 2 is true and 1 < 0 is false", "true" },
		{ "not true or true", "true" },
		{ "not (true or true)", "false" },
		{ "1 bitOr 2 bitAnd 3 bitXor 8", "11" },
		// A sign is the value's own, or takes one from another
		{ "-7 + -3", "-10" },
		{ "1 - -1", "2" },
		{ "2 * -3", "-6" },
		{ "(-2) ^ 2 & comma & -2 ^ 2", "4,4" },
		{ "+3 - +2", "1" },
		// What comes after an operator of what a value is
		{ "3 is a number and \"x\" is not a number", "true" },
		{ "(\"1,2\" is a point) & 1", "true1" },
		// ("number & 1" is what 3 is asked to be, and no more than "number" is read of it)
		{ "3 is a number & 1", "true" },
		// Items: a comma between two values makes a text of them
		{ "(1, 2, 3)", "1,2,3" },
		{ "(1 + 1, \"a\" & \"b\", (3))", "2,ab,3" },
		{ "max(1, 2, 3) & max((3), (4))", "34" },
		// Numbers and texts
		{ "0x1F + 1e3 - .5", "1030.5" },
		{ "3 & 3.0 & 03 & 1e1", "33.0031e1" },
		{ "\"\" & 'a' & \"b c\"", "'a'b c" },
		// A word that is nothing is itself, and so are many that are something
		{ "anyWord & 1", "anyWord1" },
		{ "width & foo & loc", "widthfooloc" },
		{ "pi > 3 and quote is numToChar(34)", "true" },
		{ "up & down", "updown" },
		// A function: with brackets, and with "the"
		{ "abs(-3) + the abs of -4", "7" },
		{ "the length of \"abc\" + length(\"ab\")", "5" },
		{ "char 2 of \"abc\" & max(1, 5, 3) & offset(\"c\", \"abc\")", "b53" },
		// A chunk in an expression
		{ "char 2 to 3 of \"abcd\" & word 2 of \"x y\"", "bcy" },
		{ "item 1 + 1 of \"a,b,c\"", "b" },
		{ "char -1 of (\"ab\" & \"cd\")", "d" },
		{ "middle byte of \"abcde\" & first byte of \"abcde\" & byte 2 to 3 of \"abcde\"", "cabc" },
		{ "last codeunit of \"abcde\" & any codepoint of \"aaaaa\"", "ea" },
		{ "(char 1 of \"ab\") & 2", "a2" },
	};
	check_values(s_cases);

	static const Case s_scripts[] =
	{
		{ "local a\nput 5 into a[1][\"b\"]\nreturn a[1][\"b\"] & a[1][\"c\"] & \".\"", "5." },
		{ "return unknownThing[1] & \".\"", "." },
	};
	for (const Case& t_case : s_scripts)
		EXPECT_EQ(run(t_case.script), t_case.result) << t_case.script;
}

TEST_F(script_parsing, an_expression_is_wrong)
{
	static const Case s_cases[] =
	{
		// It ends too soon
		{ "get", "EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get 1 +", "EXPRESSION_NOFACT 5, GET_BADEXP 5" },
		{ "get (1", "EXPRESSION_NORPAR 5, GET_BADEXP 5" },
		{ "get (1 +", "EXPRESSION_NOFACT 6, GET_BADEXP 6" },
		{ "get ((1)", "EXPRESSION_NORPAR 7, GET_BADEXP 7" },
		{ "get (", "EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get ()", "EXPRESSION_NOFACT 5, GET_BADEXP 5" },
		{ "get (1) + ()", "EXPRESSION_NOFACT 11, GET_BADEXP 11" },
		{ "get )", "EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get the", "EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get not", "EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get -", "EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get - - 3", "EXPRESSION_DOUBLEBINOP 5, GET_BADEXP 5" },
		{ "get 1 - - 3", "" },
		{ "get (1 + )", "EXPRESSION_NOFACT 8, GET_BADEXP 8" },
		// It has something too much
		{ "get 1 2", "HANDLER_NOCOMMAND 5" },
		{ "get (1 2)", "EXPRESSION_WANTRPAR 6, GET_BADEXP 6" },
		{ "get 1)", "HANDLER_NOCOMMAND 5" },
		{ "get 1 \"a\"", "HANDLER_NOCOMMAND 5" },
		{ "get (a b)", "EXPRESSION_WANTRPAR 6, GET_BADEXP 6" },
		{ "get 1 (2)", "HANDLER_NOCOMMAND 5" },
		{ "get (1 (2))", "EXPRESSION_WANTRPAR 6, GET_BADEXP 6" },
		// Two operators after each other, or one where a value has to be
		{ "get * 2", "EXPRESSION_DOUBLEBINOP 1, GET_BADEXP 1" },
		{ "get 1 * * 2", "EXPRESSION_DOUBLEBINOP 7, GET_BADEXP 7" },
		{ "get 1 + and 2", "EXPRESSION_DOUBLEBINOP 7, GET_BADEXP 7" },
		{ "get 1 not 2", "" },
		{ "get (1 not 2)", "EXPRESSION_NOBINOP 6, GET_BADEXP 6" },
		{ "get is 3", "EXPRESSION_DOUBLEBINOP 1, GET_BADEXP 1" },
		{ "get 1 is", "IS_NORIGHT 5, GET_BADEXP 5" },
		{ "get 1 is a", "IS_NOVALIDTYPE 7, GET_BADEXP 7" },
		{ "get 1 is a thing", "IS_BADVALIDTYPE 10, GET_BADEXP 10" },
		{ "get 1 is not a", "IS_NOVALIDTYPE 10, GET_BADEXP 10" },
		{ "get 1 is among", "IS_NOVALIDTYPE 7, GET_BADEXP 7" },
		{ "get 1 is within", "EXPRESSION_NOFACT 7, GET_BADEXP 7" },
		{ "get there is", "THERE_NOOBJECT 5, GET_BADEXP 5" },
		{ "get there is a", "THERE_NOOBJECT 11, GET_BADEXP 11" },
		{ "get there is a 3", "" },
		// Commas
		{ "get (, 1)", "EXPRESSION_DOUBLEBINOP 5, GET_BADEXP 5" },
		{ "get (1, , 2)", "EXPRESSION_DOUBLEBINOP 7, GET_BADEXP 7" },
		{ "get (1,)", "EXPRESSION_NOFACT 7, GET_BADEXP 7" },
		{ "get max(1,", "EXPRESSION_NOFACT 9, PARAM_BADEXP 9, FACTOR_BADPARAM 9, MAX_BADPARAM 1, EXPRESSION_BADFUNCTION 9, GET_BADEXP 9" },
		{ "get max(1", "FACTOR_NORPAREN 8, MAX_BADPARAM 1, EXPRESSION_BADFUNCTION 8, GET_BADEXP 8" },
		{ "get foo(1", "FACTOR_NORPAREN 8, FUNCTION_BADPARAMS 8, EXPRESSION_NOTFACT 8, GET_BADEXP 8" },
		{ "get foo(1, 2+)", "EXPRESSION_NOFACT 13, PARAM_BADEXP 10, FACTOR_BADPARAM 13, FUNCTION_BADPARAMS 13, EXPRESSION_NOTFACT 13, GET_BADEXP 13" },
		{ "get foo(1, 2", "FACTOR_NORPAREN 10, FUNCTION_BADPARAMS 10, EXPRESSION_NOTFACT 10, GET_BADEXP 10" },
		{ "get foo(,)", "" },
		// What is no value
		{ "get then", "" },
		{ "get into", "EXPRESSION_NOTFACT 1, GET_BADEXP 1" },
		{ "get of", "EXPRESSION_NOTFACT 1, GET_BADEXP 1" },
		{ "get 1 + to", "EXPRESSION_NOTFACT 7, GET_BADEXP 7" },
		{ "get the 3", "" },
		{ "get the \"a\"", "" },
		{ "get the (1)", "" },
		{ "get the + 1", "" },
		{ "get the unknownThing", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the unknownThing(1)", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the unknownThing()", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the unknownThing(", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the unknownThing(1) & 2", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get average", "FACTOR_NOLPAREN 1, AVERAGE_BADPARAM 1, EXPRESSION_BADFUNCTION 1, GET_BADEXP 1" },
		{ "get length", "FACTOR_NOOF 1, EXPRESSION_BADFUNCTION 1, GET_BADEXP 1" },
		{ "get [1", "EXPRESSION_NOTFACT 1, GET_BADEXP 1" },
		{ "get {\"a\" 1}", "EXPRESSION_NOTFACT 1, GET_BADEXP 1" },
		{ "get the [1]", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get ]", "EXPRESSION_NOTFACT 1, GET_BADEXP 1" },
		{ "get &", "EXPRESSION_DOUBLEBINOP 1, GET_BADEXP 1" },
		{ "get 1 &", "EXPRESSION_NOFACT 5, GET_BADEXP 5" },
		{ "get :", "EXPRESSION_NOTFACT 1, GET_BADEXP 1" },
		{ "get 1 : 2", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		// Chunks, functions and properties that are not whole
		{ "get char", "EXPRESSION_NOFACT 1, CHUNK_NOSTARTEXP 1, EXPRESSION_BADCHUNK 1, GET_BADEXP 1" },
		{ "get char 1", "CHUNK_NOCHUNK 5, EXPRESSION_BADCHUNK 5, GET_BADEXP 5" },
		{ "get char 1 of", "CHUNK_NOCHUNK 10, EXPRESSION_BADCHUNK 10, GET_BADEXP 10" },
		{ "get char 1 to of \"a\"", "EXPRESSION_NOTFACT 12, CHUNK_NOENDEXP 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "get char of \"a\"", "EXPRESSION_NOTFACT 5, CHUNK_NOSTARTEXP 5, EXPRESSION_BADCHUNK 5, GET_BADEXP 5" },
		{ "get the length", "FACTOR_NOOF 5, EXPRESSION_BADFUNCTION 5, GET_BADEXP 5" },
		{ "get the length of", "EXPRESSION_NOFACT 9, FACTOR_BADPARAM 9, LENGTH_BADPARAM 9, EXPRESSION_BADFUNCTION 9, GET_BADEXP 9" },
		{ "get length(", "EXPRESSION_NOFACT 5, FACTOR_BADPARAM 5, LENGTH_BADPARAM 5, EXPRESSION_BADFUNCTION 5, GET_BADEXP 5" },
		{ "get length()", "LENGTH_BADPARAM 11, EXPRESSION_BADFUNCTION 11, GET_BADEXP 11" },
		{ "get length(1", "FACTOR_NORPAREN 11, LENGTH_BADPARAM 11, EXPRESSION_BADFUNCTION 11, GET_BADEXP 11" },
		{ "get the offset", "FACTOR_NOLPAREN 5, OFFSET_BADPARAMS 5, EXPRESSION_BADFUNCTION 5, GET_BADEXP 5" },
		{ "get the width", "PROPERTY_NOTOF 5, GET_BADEXP 5" },
		{ "get the width of", "PROPERTY_NOTOF 5, GET_BADEXP 5" },
		{ "get the matchText", "FACTOR_NOLPAREN 5, MATCH_BADPARAM 5, EXPRESSION_BADFUNCTION 5, GET_BADEXP 5" },
		{ "get the foo of", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the foo[1", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the foo[1] of", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get the foo[] of me", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
		{ "get a[", "" },
		{ "get a[1", "" },
		{ "get a[1][", "" },
		{ "get a[]", "" },
		{ "get a[1)", "" },
		// A text that does not end
		{ "get \"abc", "PARSE_BADLIT 1, EXPRESSION_NOFACT 1, GET_BADEXP 1" },
		{ "get 1 & \"abc", "PARSE_BADLIT 2, EXPRESSION_NOFACT 2, GET_BADEXP 2" },
	};
	check_errors(s_cases);
}

TEST_F(script_parsing, a_word_has_to_be_declared)
{
	OXTEngineChangeExplicitVariables(true);
	static const Case s_cases[] =
	{
		{ "get anyWord", "EXPRESSION_NOTLITERAL 1, GET_BADEXP 1" },
		{ "get 1 + anyWord", "EXPRESSION_NOTLITERAL 7, GET_BADEXP 7" },
		{ "get anyWord[1]", "EXPRESSION_NOTLITERAL 5, GET_BADEXP 5" },
		{ "get anyWord(1)", "" },
		{ "get average", "FACTOR_NOLPAREN 1, AVERAGE_BADPARAM 1, EXPRESSION_BADFUNCTION 1, GET_BADEXP 1" },
		{ "get width", "" },
		{ "set width to 1", "" },
		{ "show width", "" },
		{ "get char 1 of anyWord", "EXPRESSION_NOTLITERAL 12, CHUNK_BADEXP 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "put 1 into anyWord", "CHUNK_NOVARIABLE 7, PUT_BADCHUNK 7" },
		{ "put 1 into char 1 of anyWord", "CHUNK_NOVARIABLE 19, PUT_BADCHUNK 19" },
		{ "add 1 to anyWord", "CHUNK_NOVARIABLE 7, ADD_BADDEST 7" },
		{ "get empty & return & pi", "" },
		{ "local a\nput a into a", "" },
		{ "local a\nput 1 into a[1]\nget a[1]", "" },
		{ "get \"anyWord\"", "" },
		{ "get the anyWord of me", "" },
		{ "set the width of button anyWord to 1", "EXPRESSION_NOTLITERAL 25, CHUNK_NOSTARTEXP 25, PROPERTY_BADCHUNK 25, SET_NOPROP 25" },
		{ "get the anyWord", "EXPRESSION_NOTFACT 5, GET_BADEXP 5" },
	};
	check_errors(s_cases);
	OXTEngineChangeExplicitVariables(false);
}

// "set" comes to a property with and without "the", "get" only with it
TEST_F(script_parsing, a_property_is_wrong)
{
	static const Case s_cases[] =
	{
		{ "set", "PROPERTY_NOPROP 1, SET_NOPROP 1" },
		{ "set the", "PROPERTY_NOPROP 1, SET_NOPROP 1" },
		{ "set to 1", "PROPERTY_NOTAPROP 1, SET_NOPROP 1" },
		{ "set 3 to 1", "SET_NOPROP 5" },
		{ "set the 3 of me to 1", "" },
		{ "set the effective to 1", "PROPERTY_NOTAPROP 9, SET_NOPROP 9" },
		{ "set the effective width to 1", "" },
		{ "set the effective width of me to 1", "" },
		// A property of its own, of which object it is has to be said
		{ "set the foo to 1", "SET_NOPROP 9" },
		{ "set foo to 1", "SET_NOPROP 5" },
		{ "set foo of me to 1", "" },
		{ "set the foo of me to 1", "" },
		{ "set the foo of to 1", "" },
		{ "set the foo[1] to 1", "SET_NOPROP 14" },
		{ "set the foo[1] of me to 1", "" },
		{ "set the foo[1 of me to 1", "PROPERTY_BADINDEX 13, SET_NOPROP 13" },
		{ "set the foo[] of me to 1", "EXPRESSION_NOTFACT 12, PROPERTY_BADINDEX 12, SET_NOPROP 12" },
		{ "set the foo[1) of me to 1", "PROPERTY_BADINDEX 13, SET_NOPROP 13" },
		{ "local foo\nset the foo of me to 1", "" },
		{ "local foo\nset the foo[1] of me to 1", "" },
		{ "local foo\nset the foo to 1", "SET_NOPROP 9 of line 3" },
		{ "local foo\nset foo to 1", "SET_NOPROP 5 of line 3" },
		// A word that is something else
		{ "set the into of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		{ "set the word of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		{ "set the button of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		{ "set the not of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		{ "set the marked of card 1 to true", "" },
		{ "set marked of card 1 to true", "" },
		{ "set the sin of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		{ "set the textColor of me to 1", "" },
		{ "set the clickLoc of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		{ "set the target of me to 1", "PROPERTY_NOTAPROP 5, SET_NOPROP 5" },
		// ("get" tries it as something else then, and says only that it is none)
		{ "get the width of", "PROPERTY_NOTOF 5, GET_BADEXP 5" },
		// The folders that have a name
		{ "get the home folder", "" },
		{ "get the engine folder", "" },
		{ "get the temporary folder", "" },
		{ "get the documents directory", "" },
		{ "get the desktop folder", "" },
		{ "get the home", "PROPERTY_NOTOF 5, GET_BADEXP 5" },
		{ "set the home width", "GENERAL_CANTMODIFY 9, SET_NOPROP 9" },
		{ "set the engine 3", "GENERAL_CANTMODIFY 9, SET_NOPROP 9" },
		{ "set the desktop of me", "GENERAL_CANTMODIFY 9, SET_NOPROP 9" },
		// A long or a short form
		{ "get the long name of me", "" },
		{ "get the abbreviated id of me", "" },
		{ "get the short owner of me", "" },
		{ "get the long owner of me", "" },
		{ "set the long", "GENERAL_NOMODIFY 5, SET_NOPROP 5" },
		{ "set the short 3", "GENERAL_CANTMODIFY 9, SET_NOPROP 9" },
		{ "get the long foo", "PROPERTY_NOTOF 5, GET_BADEXP 5" },
		{ "set the long width of me", "PROPERTY_CANTMODIFY 9, SET_NOPROP 9" },
		{ "set the long sin of 1", "FUNCTION_CANTMODIFY 9, SET_NOPROP 9" },
		{ "set the short button 1", "GENERAL_CANTMODIFY 9, SET_NOPROP 9" },
		{ "set the long name", "PROPERTY_MISSINGTARGET 9, SET_NOPROP 9" },
		{ "get the long date", "" },
		{ "get the internet date", "" },
		{ "get the long internet date", "" },
		{ "set the internet time", "FACTOR_BADPARAM 9, SET_NOPROP 9" },
		{ "get the english date", "" },
		{ "get the long english date", "" },
		{ "get the system date", "" },
		{ "get the long system date", "" },
		{ "get the short system time", "" },
		{ "get the long milliseconds", "" },
		{ "get the long seconds", "" },
		{ "get the long ticks", "" },
		{ "get the long files", "" },
		{ "get the detailed files", "" },
		{ "get the long folders", "" },
		{ "get the short monthNames", "" },
		{ "get the long weekdayNames", "" },
		{ "get the long dateFormat", "" },
		{ "get the system dateFormat", "" },
		{ "get the working screenRect", "" },
		{ "get the working screenRects", "" },
		{ "set the long working screenRect", "FACTOR_BADPARAM 14, SET_NOPROP 14" },
		{ "get the effective working screenRect", "" },
		{ "set the long screenRect", "FACTOR_BADPARAM 9, SET_NOPROP 9" },
		{ "get the working date", "" },
		{ "get the system name of me", "" },
		{ "get the english id of me", "" },
		{ "get the long microseconds", "" },
		{ "get the short milliseconds", "" },
		{ "set the internet microseconds", "GENERAL_CANTMODIFY 9, SET_NOPROP 9" },
		{ "set the system", "GENERAL_NOMODIFY 5, SET_NOPROP 5" },
		{ "get the sql date", "" },
		{ "set the sql time", "SET_NOPROP 9" },
		{ "get the sql of me", "" },
		{ "set the sql", "SET_NOPROP 5" },
		// Words that are a setting of the engine if nothing else has them
		{ "set the sequencesAsLists to true", "" },
		{ "set the sequencesAsLists of me to true", "" },
		{ "set the sequencesAsLists[1] of me to true", "" },
		{ "set the closeEndedProcesses to true", "" },
		{ "set the closeEndedProcesses of me to true", "" },
		{ "set the closeEndedProcesses[1] of me to true", "" },
		{ "set the textLineEndings to true", "" },
		{ "set the textLineEndings of me to true", "" },
		{ "set the textLineEndings[1] of me to true", "" },
		{ "set the modifierRawKeys to true", "" },
		{ "set the modifierRawKeys of me to true", "" },
		{ "set the modifierRawKeys[1] of me to true", "" },
		{ "set the sessionStrictMode to true", "" },
		{ "set the sessionStrictMode of me to true", "" },
		{ "set the sessionStrictMode[1] of me to true", "" },
		{ "set the legacyCharBreaks to true", "" },
		{ "set the legacyCharBreaks of me to true", "" },
		{ "set the legacyCharBreaks[1] of me to true", "" },
		{ "set the effective legacyCharBreaks to true", "SET_NOPROP 19" },
		{ "set legacyCharBreaks to true", "" },
		{ "set the legacyCharBreaks[1] to true", "SET_NOPROP 27" },
		// Of the engine alone
		{ "set the itemDelimiter to 1", "" },
		{ "set itemDelimiter to 1", "" },
		{ "set the itemDelimiter of me to 1", "SET_NOTO 9" },
		{ "get the itemDelimiter of me", "" },
		{ "set the defaultStack to 1", "" },
		{ "set the itemDelimiter[1]", "SET_NOTO 9" },
		// With a key
		{ "get the clipboardData", "" },
		{ "get the clipboardData[\"text\"]", "" },
		{ "set the clipboardData[]", "EXPRESSION_NOTFACT 22, VARIABLE_BADINDEX 22, SET_NOPROP 22" },
		{ "set the clipboardData[1", "VARIABLE_NORBRACE 22, SET_NOPROP 22" },
		{ "set the clipboardData[1)", "VARIABLE_NORBRACE 23, SET_NOPROP 23" },
		{ "set the dragData[\"text\"] to 1", "" },
		{ "set the dragData to 1", "" },
		{ "get (the clipboardData)", "" },
		// Of the engine, or of an object
		{ "get the tool", "" },
		{ "get the tool()", "" },
		{ "set the tool(1)", "FACTOR_NORPAREN 13, SET_NOPROP 13" },
		{ "set the tool(", "FACTOR_NORPAREN 9, SET_NOPROP 9" },
		{ "get the tool of me", "" },
		{ "set the tool to 1", "" },
		{ "get the textFont", "" },
		{ "get the textFont of me", "" },
		{ "set the textFont to 1", "" },
		{ "get (the textFont)", "" },
		{ "get the textFont & 1", "" },
		{ "get the textStyle[\"bold\"] of me", "" },
		{ "set the textStyle[\"bold\"", "PROPERTY_BADINDEX 18, SET_NOPROP 18" },
		{ "set the lineSize of", "PROPERTY_MISSINGTARGET 9, SET_NOPROP 9" },
		{ "get the icon", "" },
		{ "get the showInvisibles of me", "" },
		{ "set the backColor[1]", "PROPERTY_MISSINGTARGET 19, SET_NOPROP 19" },
		// Of an object
		{ "set the width to 1", "" },
		{ "set width to 1", "" },
		{ "set width of me to 1", "" },
		{ "set the width of me to 1", "" },
		{ "set the width of to 1", "" },
		{ "get the width(me)", "" },
		{ "get the width(me", "" },
		{ "get width(me)", "" },
		{ "get the width me", "" },
		{ "get the width of 3", "" },
		{ "get the width of then", "" },
		{ "set the width of button", "EXPRESSION_NOFACT 15, CHUNK_NOSTARTEXP 15, PROPERTY_BADCHUNK 15, SET_NOPROP 15" },
		{ "set the width of button 1 of 3", "CHUNK_NOCHUNK 27, PROPERTY_BADCHUNK 27, SET_NOPROP 27" },
		{ "set the width of the", "CHUNK_NOCHUNK 15, PROPERTY_BADCHUNK 15, SET_NOPROP 15" },
		{ "get the width[1] of me", "" },
		{ "set the width[1 of me", "PROPERTY_BADINDEX 15, SET_NOPROP 15" },
		{ "set the width[1", "PROPERTY_BADINDEX 14, SET_NOPROP 14" },
		// The number of something, or of things
		{ "get the number of me", "" },
		{ "get the number of card 1", "" },
		{ "get the number of cards", "" },
		{ "get the number of cards of this stack", "" },
		{ "get the number of cards in this stack", "" },
		{ "get the number of marked cards", "" },
		{ "get the number of marked cards of stack 1", "" },
		{ "get the number of card buttons", "" },
		{ "get the number of background buttons of card 1", "" },
		{ "get the number of background 1", "" },
		{ "set the number of background", "PROPERTY_MISSINGTARGET 16, SET_NOPROP 16" },
		{ "set the number of card", "PROPERTY_MISSINGTARGET 16, SET_NOPROP 16" },
		{ "get the number of card lines of \"a\"", "" },
		{ "set the number of lines", "PROPERTY_MISSINGOFORIN 16, SET_NOPROP 16" },
		{ "set the number of lines of", "CHUNK_NOCHUNK 19, PROPERTY_BADCHUNK 19, SET_NOPROP 19" },
		{ "get the number of lines of \"a\"", "" },
		{ "get the number of lines in the name of me", "" },
		{ "set the number of chars \"a\"", "PROPERTY_NOTOFORIN 19, SET_NOPROP 19" },
		{ "set the number of buttons 1", "SET_NOTO 19" },
		{ "set the number of buttons of", "CHUNK_NOCHUNK 19, PROPERTY_BADCHUNK 19, SET_NOPROP 19" },
		{ "get (the number of buttons)", "" },
		{ "get number(buttons of me)", "" },
		{ "get number(buttons of me", "" },
		{ "get the number of button 1", "" },
		{ "set the number of", "PROPERTY_MISSINGTARGET 9, SET_NOPROP 9" },
		{ "set the number", "PROPERTY_MISSINGTARGET 5, SET_NOPROP 5" },
		{ "get the number of words of button 1", "" },
	};
	check_errors(s_cases);
}

TEST_F(script_parsing, a_chunk_is_wrong)
{
	static const Case s_cases[] =
	{
		// What is changed
		{ "put 1 into", "CHUNK_NOCHUNK 5, PUT_BADCHUNK 5" },
		{ "put 1 into 3", "CHUNK_BADDEST 7, PUT_BADCHUNK 7" },
		{ "put 1 into \"a\"", "CHUNK_BADDEST 7, PUT_BADCHUNK 7" },
		{ "put 1 into a", "" },
		{ "put 1 into a[1]", "" },
		{ "put 1 into a[1", "" },
		{ "put 1 into the a", "CHUNK_NOVARIABLE 12, PUT_BADCHUNK 12" },
		{ "put 1 into empty", "CHUNK_NOVARIABLE 7, PUT_BADCHUNK 7" },
		{ "put 1 into (a)", "CHUNK_BADDEST 7, PUT_BADCHUNK 7" },
		{ "put 1 into char 1 of a", "" },
		{ "put 1 into char 1 of", "CHUNK_NOCHUNK 17, PUT_BADCHUNK 17" },
		{ "put 1 into char 1", "CHUNK_NOCHUNK 12, PUT_BADCHUNK 12" },
		{ "put 1 into char 1 of 3", "CHUNK_BADDEST 19, PUT_BADCHUNK 19" },
		{ "put 1 into char 1 of \"a\"", "CHUNK_BADDEST 19, PUT_BADCHUNK 19" },
		{ "put 1 into char 1 of the name of me", "CHUNK_NOVARIABLE 22, PUT_BADCHUNK 22" },
		{ "put 1 into the name of me", "CHUNK_NOVARIABLE 12, PUT_BADCHUNK 12" },
		{ "put 1 into width", "" },
		{ "put 1 into char 1 of field 1", "" },
		{ "put 1 into field 1 of me", "" },
		{ "put 1 into url \"a\"", "" },
		{ "put 1 into into", "CHUNK_BADPREP 7, PUT_BADCHUNK 7" },
		{ "put 1 into of", "CHUNK_NOCHUNK 7, PUT_BADCHUNK 7" },
		{ "put 1 into of a", "" },
		{ "put 1 into sin", "PUT_BADCHUNK 7" },
		{ "put 1 into the sin of 1", "PUT_BADCHUNK 12" },
		{ "put 1 into me", "" },
		{ "put 1 into the target", "" },
		{ "put 1 into the selectedText", "" },
		{ "delete char 1 of a", "" },
		{ "delete a", "" },
		{ "delete the selectedLine of field 1", "" },
		{ "delete button 1", "" },
		{ "delete", "" },
		{ "delete the", "" },
		{ "delete button", "" },
		{ "delete the foo of me", "STATEMENT_BADSEP 12, STATEMENT_BADPARAMS 12" },
		{ "delete variable a", "DELETE_BADVAREXP 8" },
		// Which part
		{ "get char 1 to 2 of a", "" },
		{ "get char 1 to 2 to 3 of a", "CHUNK_BADRANGE 15, EXPRESSION_BADCHUNK 15, GET_BADEXP 15" },
		{ "get char 1 to", "EXPRESSION_NOFACT 10, CHUNK_NOENDEXP 10, EXPRESSION_BADCHUNK 10, GET_BADEXP 10" },
		{ "get first char to 3 of a", "CHUNK_BADRANGE 11, EXPRESSION_BADCHUNK 11, GET_BADEXP 11" },
		{ "get button 1 to 2", "" },
		{ "get last char of a", "" },
		{ "get any word of a", "" },
		{ "get middle item of a", "" },
		{ "get the first line of a", "" },
		{ "get first", "CHUNK_NOCHUNK 1, EXPRESSION_BADCHUNK 1, GET_BADEXP 1" },
		{ "get last of a", "" },
		{ "get first 3 of a", "" },
		{ "get word 1 of clickText()", "" },
		{ "get word 2 of clickLine() & 1", "" },
		{ "get word 2 of clickLine(", "EXPRESSION_NOFACT 15, FACTOR_BADPARAM 15, FUNCTION_BADFORM 15, EXPRESSION_BADFUNCTION 15, CHUNK_BADEXP 15, EXPRESSION_BADCHUNK 15, GET_BADEXP 15" },
		{ "get word 2 of the clickLine", "" },
		{ "get word 2 of selectedText(1)", "" },
		{ "get char 1 in a", "" },
		{ "get char 1 of in a", "" },
		{ "get char 1 of of a", "" },
		{ "get char 1 a", "" },
		{ "get char 1 of word 2 of line 3 of a", "" },
		{ "get line 1 of char 2 of a", "CHUNK_BADORDER 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "get char 1 of char 2 of a", "CHUNK_BADORDER 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "get element 1 of element 2 of a", "" },
		{ "get codepoint 1 of codeunit 1 of byte 1 of a", "CHUNK_BADORDER 17, EXPRESSION_BADCHUNK 17, GET_BADEXP 17" },
		{ "get token 1 of trueword 1 of sentence 1 of paragraph 1 of a", "" },
		{ "get segment 1 of a", "" },
		{ "get char 1 of ()", "EXPRESSION_NOFACT 15, CHUNK_BADEXP 15, EXPRESSION_BADCHUNK 15, GET_BADEXP 15" },
		{ "get char 1 of (a", "EXPRESSION_NORPAR 15, CHUNK_BADEXP 15, EXPRESSION_BADCHUNK 15, GET_BADEXP 15" },
		{ "get char 1 of a b", "" },
		{ "get char 1 of -3", "" },
		{ "get char 1 of not true", "" },
		{ "get char 1 of chars of a", "CHUNK_NOCHUNK 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "get char 1 of marked", "CHUNK_NOCHUNK 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "get char 1 of any", "CHUNK_NOCHUNK 12, EXPRESSION_BADCHUNK 12, GET_BADEXP 12" },
		{ "get char 1 of any a", "" },
		// Which object
		{ "show button 1", "" },
		{ "show button", "EXPRESSION_NOFACT 1, CHUNK_NOSTARTEXP 1, SHOW_BADTARGET 1" },
		{ "show 3", "" },
		{ "show 3 of card 1", "" },
		{ "show button id 3 of card id 4 of stack \"a\"", "" },
		{ "show button \"a\" of group 1 of group 2 of background 3 of card 4 of stack 5 of stack 6", "CHUNK_BADORDER 55, SHOW_BADTARGET 55" },
		{ "show card button 1 of card 1", "" },
		{ "show background field 1", "" },
		{ "show card 1 of button 2", "CHUNK_BADORDER 13, SHOW_BADTARGET 13" },
		{ "show button 1 of button 2", "CHUNK_BADORDER 15, SHOW_BADTARGET 15" },
		{ "show control 1 of control 2", "" },
		{ "show button 1 of \"a\"", "CHUNK_NOCHUNK 15, SHOW_BADTARGET 15" },
		{ "show button 1 of a", "" },
		{ "show button 1 of 3", "CHUNK_NOCHUNK 15, SHOW_BADTARGET 15" },
		{ "show button 1 of (a)", "CHUNK_NOCHUNK 15, SHOW_BADTARGET 15" },
		{ "show this card", "" },
		{ "show this", "CHUNK_NOCHUNK 1, SHOW_BADTARGET 1" },
		{ "show this me", "" },
		{ "show this stack of this card", "CHUNK_BADORDER 20, SHOW_BADTARGET 20" },
		{ "show next card of this stack", "" },
		{ "show first button of last card", "" },
		{ "show me", "" },
		{ "show me()", "" },
		{ "show me(1)", "CHUNK_BADEXP 8, SHOW_BADTARGET 8" },
		{ "show me of card 1", "" },
		{ "show the target", "" },
		{ "show target", "" },
		{ "show the target()", "" },
		{ "show the target(", "CHUNK_BADEXP 10, SHOW_BADTARGET 10" },
		{ "show button 1 of me", "" },
		{ "show button 1 of the target", "" },
		{ "show button 1 of the owner of me", "" },
		{ "show the owner of me", "" },
		{ "show owner of me", "" },
		{ "show the owner me", "" },
		{ "show owner me", "PROPERTY_NOTOF 6, SHOW_BADTARGET 6" },
		{ "show the owner of", "CHUNK_NOCHUNK 10, PROPERTY_BADCHUNK 10, SHOW_BADTARGET 10" },
		{ "show the owner of 3", "" },
		{ "show the selectedObject", "" },
		{ "show the topStack", "" },
		{ "show the mouseStack", "" },
		{ "show the clickStack", "" },
		{ "show the mouseControl", "" },
		{ "show the focusedObject", "" },
		{ "show the templateButton", "" },
		{ "show templateStack", "" },
		{ "show the menuObject", "" },
		{ "show the sin of 1", "" },
		{ "show the long id of me", "" },
		{ "show the width", "PROPERTY_NOTOF 6, CHUNK_BADEXP 6, SHOW_BADTARGET 6" },
		{ "show button 1 of the sin of 1", "" },
		{ "show button 1 of the clickField", "" },
		{ "show the selectedField", "" },
		{ "show char 1 of field 1", "" },
		{ "show marked card 1", "SHOW_BADTARGET 6" },
		{ "show marked", "SHOW_BADTARGET 1" },
		{ "show buttons", "CHUNK_NOCHUNK 1, SHOW_BADTARGET 1" },
		{ "show the button 1", "" },
		{ "show the", "CHUNK_NOCHUNK 1, SHOW_BADTARGET 1" },
		{ "show button 1 of the", "CHUNK_NOCHUNK 15, SHOW_BADTARGET 15" },
		{ "show button 1 with", "VISUAL_NOTVISUAL 13, SHOW_BADEFFECT 13" },
		{ "show button (1", "EXPRESSION_NORPAR 13, CHUNK_NOSTARTEXP 13, SHOW_BADTARGET 13" },
		{ "show button 1 of into", "CHUNK_BADPREP 15, SHOW_BADTARGET 15" },
		{ "show into", "CHUNK_BADPREP 1, SHOW_BADTARGET 1" },
		{ "show in card 1", "" },
		{ "show of card 1", "" },
		{ "show menu 1", "" },
		{ "show audioClip 1 of stack 2", "" },
		{ "show videoClip id 1", "" },
		{ "show widget 1", "" },
		{ "show eps 1 of palette 2", "HANDLER_NOCOMMAND 15" },
		{ "show modal 1", "HANDLER_NOCOMMAND 6" },
		{ "show colorPalette 1", "" },
		{ "show magnifier", "EXPRESSION_NOFACT 1, CHUNK_NOSTARTEXP 1, SHOW_BADTARGET 1" },
		{ "show image 1 of player 2", "" },
		{ "show button 1 of stack", "EXPRESSION_NOFACT 15, CHUNK_NOSTARTEXP 15, SHOW_BADTARGET 15" },
		{ "show button of me", "EXPRESSION_NOTFACT 6, CHUNK_NOSTARTEXP 6, SHOW_BADTARGET 6" },
		{ "show button 1 of stack url \"a\"", "" },
	};
	check_errors(s_cases);
}
