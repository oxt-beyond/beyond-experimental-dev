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

// What an external can ask of the engine: both tables of functions that the engine gives to
// one (externalv0.cpp, externalv1.cpp). People have externals that were compiled years ago, so
// each of these functions has to go on answering as it does. They are called here as an
// external calls them, through the tables, while a handler of an object's script runs or
// while none does.

#include "script_language.h"
#include "engine_with_objects.h"

#include "button.h"
#include "currentstacks.h"
#include "externalv1.h"
#include "field.h"
#include "graphic.h"
#include "graphics_util.h"
#include "handler.h"
#include "image.h"
#include "messagepath.h"
#include "scriptcontexts.h"
#include "startup.h"

#include "../../libexternal/include/revolution/scripttext.h"

#include <cstring>
#include <map>

#if defined(__HAS_CORE_FOUNDATION__)
#include <CoreFoundation/CoreFoundation.h>
#endif

// The older table. (Its type is in externalv0.cpp, and in the source of each external)
typedef char *(*OlderCall)(const char *arg1, const char *arg2, const char *arg3, int *retval);
extern OlderCall OXTcbs[];
typedef int (*OlderQuestion)(const char *);
extern OlderQuestion OXTsecuritycbs[];

namespace
{

class ObjectWithScript : public TestScript
{
public:
	OXTObjectScript& script(void)
	{
		return m_script;
	}
};

class externals : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		ASSERT_TRUE(OXTSInitialize());
		ASSERT_TRUE(OXTScriptResultInitialize());
		OXTGlobalVariablesInitialize();
		ASSERT_TRUE(OXTGlobalVariablesOpen());
		char t_here;
		OXTCallStackBegin(&t_here);
		OXTEngineConnectLanguage();
		m_stack = make_stack();
		m_stack->setparent(OXTdispatcher);
		OXTdispatcher->appendstack(m_stack);
		m_stack->setname(OXTNAME("pages"));
		m_card = make_card(m_stack, "a");
		m_stack->appendcard(m_card);
		OXTDefaultStackSetForGood(m_stack);
		// (Where a library is looked for: an engine that runs always knows that, and a Mac asks)
		OXTStartupSetEnginePath(OXTSTR("/no-such-folder/engine"));
		OXTStartupSetCodePath(OXTSTR("/no-such-folder"));
		m_object = new ObjectWithScript;
		m_object->setparent(m_stack);
	}

	void TearDown() override
	{
		OXTS_alarm(0.0);
		OXTDefaultStackSetForGood(nil);
		OXTStartupFinalize();
		delete m_object;
		OXTdispatcher->removestack(m_stack);
		delete m_stack;
		OXTMessagePathFinalize();
		OXTGlobalVariablesFinalize();
		OXTScriptResultFinalize();
		EngineWithObjects::TearDown();
	}

	// What the last handler or external returned
	std::string the_result(void)
	{
		OXTAutoStringRef t_text;
		OXTExecContext ctxt(nil, nil, nil);
		EXPECT_TRUE(ctxt.ConvertToString(OXTScriptResultGetVariable()->getvalueref(), &t_text));
		return text_of(*t_text);
	}

	// A control of the card, with this name
	template <class T> T *add(T *p_control, const char *p_name)
	{
		p_control->setparent(m_card);
		p_control->setid(m_next_id++);
		p_control->setname(OXTNAME(p_name));
		m_stack->appendcontrol(p_control);
		m_card->newcontrol(p_control, False);
		return p_control;
	}

	OXTStack *m_stack;
	OXTCard *m_card;
	ObjectWithScript *m_object;
	uint32_t m_next_id = 1001;
};

// While this is there, a handler of the object's script runs, and has called the external
class Caller
{
public:
	explicit Caller(OXTObject *p_object, OXTHandlerlist *p_handlers)
		: m_context(p_object, p_handlers, nil), m_caller(m_context)
	{
	}

	OXTExecContext *operator -> (void)
	{
		return &m_context;
	}

private:
	OXTExecContext m_context;
	OXTScriptCaller m_caller;
};

const OXTExternalInterface& engine = g_external_interface;

// A variable that an external has made
class Variable
{
public:
	Variable(void)
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_create(&m_variable));
	}

	explicit Variable(const char *p_text) : Variable()
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(m_variable, kOXTExternalValueOptionAsCString, &p_text));
	}

	explicit Variable(double p_number) : Variable()
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(m_variable, kOXTExternalValueOptionAsReal, &p_number));
	}

	~Variable(void)
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(m_variable));
	}

	operator OXTExternalVariableRef (void) const
	{
		return m_variable;
	}

	OXTExternalVariableRef *address(void)
	{
		return &m_variable;
	}

	// Its text, as an external gets it in UTF-8
	std::string text(OXTExternalValueOptions p_options = 0) const
	{
		char *t_text = nil;
		OXTExternalError t_error = engine.variable_fetch(m_variable, p_options | kOXTExternalValueOptionAsUTF8CString, &t_text);
		if (t_error != kOXTExternalErrorNone)
			return "error " + std::to_string(t_error);
		std::string t_result = t_text;
		OXTMemoryDeallocate(t_text);
		return t_result;
	}

	void store(const char *p_text)
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(m_variable, kOXTExternalValueOptionAsUTF8CString, &p_text));
	}

	// An element of it, which becomes this text
	void element(const char *p_key, const char *p_text)
	{
		OXTExternalVariableRef t_element = nil;
		ASSERT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(m_variable, kOXTExternalValueOptionAsCString, &p_key, true, &t_element));
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_element, kOXTExternalValueOptionAsCString, &p_text));
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_element));
	}

private:
	OXTExternalVariableRef m_variable = nil;
};

// What the variable gives as an integer, or the error
std::string integer_of(const Variable& p_variable, OXTExternalValueOptions p_options = 0)
{
	int32_t t_value = 12345;
	OXTExternalError t_error = engine.variable_fetch(p_variable, p_options | kOXTExternalValueOptionAsInteger, &t_value);
	return t_error == kOXTExternalErrorNone ? std::to_string(t_value) : "error " + std::to_string(t_error);
}

std::string cardinal_of(const Variable& p_variable, OXTExternalValueOptions p_options = 0)
{
	uint32_t t_value = 12345;
	OXTExternalError t_error = engine.variable_fetch(p_variable, p_options | kOXTExternalValueOptionAsCardinal, &t_value);
	return t_error == kOXTExternalErrorNone ? std::to_string(t_value) : "error " + std::to_string(t_error);
}

double real_of(const Variable& p_variable, OXTExternalError p_expected = kOXTExternalErrorNone)
{
	double t_value = -1;
	EXPECT_EQ(p_expected, engine.variable_fetch(p_variable, kOXTExternalValueOptionAsReal, &t_value));
	return t_value;
}

std::string error(OXTExternalError p_error)
{
	return "error " + std::to_string(p_error);
}

const double kLarge = 3000000000.0;

}

////////////////////////////////////////////////////////////////////////////////
// The newer table: variables

TEST_F(externals, variable_has_what_it_was_given)
{
	Variable t_variable;
	EXPECT_EQ("", t_variable.text());

	bool t_boolean = true;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsBoolean, &t_boolean));
	EXPECT_EQ("true", t_variable.text());
	t_boolean = false;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsBoolean, &t_boolean));
	EXPECT_EQ("false", t_variable.text());

	int32_t t_integer = -17;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsInteger, &t_integer));
	EXPECT_EQ("-17", t_variable.text());
	EXPECT_EQ("-17", integer_of(t_variable));

	uint32_t t_cardinal = 4000000000U;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsCardinal, &t_cardinal));
	EXPECT_EQ("4000000000", t_variable.text());
	EXPECT_EQ("4000000000", cardinal_of(t_variable));

	double t_real = 2.5;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsReal, &t_real));
	EXPECT_EQ("2.5", t_variable.text());
	EXPECT_EQ(2.5, real_of(t_variable));

	char t_char = '\xe9';
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsCChar, &t_char));
	char t_fetched = 0;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsCChar, &t_fetched));
	EXPECT_EQ(t_char, t_fetched);

	Variable t_other("of another");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_other));
	EXPECT_EQ("of another", t_variable.text());
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_clear(t_variable));
	EXPECT_EQ("", t_variable.text());
	EXPECT_EQ("of another", t_other.text());
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_other, kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_variable));
	EXPECT_EQ("of another", t_variable.text());

	t_other.store("the other");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_exchange(t_variable, t_other));
	EXPECT_EQ("the other", t_variable.text());
	EXPECT_EQ("of another", t_other.text());
}

TEST_F(externals, variable_has_text_in_every_encoding)
{
	// (a letter with an accent, and one that no old encoding has)
	const char *t_utf8 = "caf\xc3\xa9 \xce\xa9";
	const unichar_t t_utf16[] = { 'c', 'a', 'f', 0xe9, ' ', 0x3a9, 0 };
	Variable t_variable;

	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsUTF8CString, &t_utf8));
	EXPECT_EQ(t_utf8, t_variable.text());

	OXTString t_part(t_utf8, 5);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsUTF8String, &t_part));
	EXPECT_EQ("caf\xc3\xa9", t_variable.text());

	const unichar_t *t_chars = t_utf16;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsUTF16CString, &t_chars));
	EXPECT_EQ(t_utf8, t_variable.text());

	OXTString t_wide((const char *)t_utf16, 4);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsUTF16String, &t_wide));
	EXPECT_EQ("caf\xc3\xa9", t_variable.text());

	OXTString t_bytes("a\0b", 3);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_variable, kOXTExternalValueOptionAsString, &t_bytes));
	OXTString t_fetched;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsString, &t_fetched));
	ASSERT_EQ(3u, t_fetched.getlength());
	EXPECT_EQ(0, memcmp("a\0b", t_fetched.getstring(), 3));
	// (twice, for the text of the first time is given back then)
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsString, &t_fetched));
	EXPECT_EQ(3u, t_fetched.getlength());
	const char *t_cstring = nil;
	EXPECT_EQ(kOXTExternalErrorNotACString, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsCString, &t_cstring));
	t_variable.store("plain");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsCString, &t_cstring));
	EXPECT_STREQ("plain", t_cstring);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsCString, &t_cstring));
	EXPECT_STREQ("plain", t_cstring);

	t_variable.store(t_utf8);
	OXTString t_text;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsUTF8String, &t_text));
	EXPECT_EQ(t_utf8, std::string(t_text.getstring(), t_text.getlength()));
	OXTMemoryDeallocate((void *)t_text.getstring());
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsUTF16String, &t_text));
	ASSERT_EQ(6u, t_text.getlength());
	EXPECT_EQ(0, memcmp(t_utf16, t_text.getstring(), 12));
	OXTMemoryDeallocate((void *)t_text.getstring());
	unichar_t *t_wide_chars = nil;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsUTF16CString, &t_wide_chars));
	EXPECT_EQ(0, memcmp(t_utf16, t_wide_chars, 14));
	OXTMemoryDeallocate(t_wide_chars);
}

TEST_F(externals, variable_takes_more_at_its_end)
{
	Variable t_variable("<");
	bool t_boolean = true;
	int32_t t_integer = -5;
	uint32_t t_cardinal = 4000000000U;
	double t_real = 0.25;
	char t_char = '!';
	const char *t_cstring = "text";
	const char *t_utf8 = "\xce\xa9";
	const unichar_t t_utf16[] = { 0x3a9, 'b', 0 };
	const unichar_t *t_chars = t_utf16;
	OXTString t_old("old", 3);
	OXTString t_old_utf8(t_utf8, 2);
	OXTString t_old_utf16((const char *)t_utf16, 2);
	Variable t_other(">");
	struct { OXTExternalValueOptions as; void *value; const char *text; } t_steps[] =
	{
		{ kOXTExternalValueOptionAsBoolean, &t_boolean, "<true" },
		{ kOXTExternalValueOptionAsInteger, &t_integer, "<true-5" },
		{ kOXTExternalValueOptionAsCardinal, &t_cardinal, "<true-54000000000" },
		{ kOXTExternalValueOptionAsReal, &t_real, "<true-540000000000.25" },
		{ kOXTExternalValueOptionAsCChar, &t_char, "<true-540000000000.25!" },
		{ kOXTExternalValueOptionAsCString, &t_cstring, "<true-540000000000.25!text" },
		{ kOXTExternalValueOptionAsString, &t_old, "<true-540000000000.25!textold" },
		{ kOXTExternalValueOptionAsUTF8CString, &t_utf8, "<true-540000000000.25!textold\xce\xa9" },
		{ kOXTExternalValueOptionAsUTF8String, &t_old_utf8, "<true-540000000000.25!textold\xce\xa9\xce\xa9" },
		{ kOXTExternalValueOptionAsUTF16CString, &t_chars, "<true-540000000000.25!textold\xce\xa9\xce\xa9\xce\xa9" "b" },
		{ kOXTExternalValueOptionAsUTF16String, &t_old_utf16, "<true-540000000000.25!textold\xce\xa9\xce\xa9\xce\xa9" "b\xce\xa9" "b" },
		{ kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_other, "<true-540000000000.25!textold\xce\xa9\xce\xa9\xce\xa9" "b\xce\xa9" "b>" },
	};
	for (auto& t_step : t_steps)
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_append(t_variable, t_step.as, t_step.value));
		EXPECT_EQ(t_step.text, t_variable.text());
	}

	// What none of them does
	EXPECT_EQ(kOXTExternalErrorInvalidValueType, engine.variable_append(t_variable, 99, &t_char));
	EXPECT_EQ(kOXTExternalErrorInvalidValueType, engine.variable_store(t_variable, 99, &t_char));
	EXPECT_EQ(kOXTExternalErrorInvalidValueType, engine.variable_fetch(t_variable, 99, &t_char));
	EXPECT_EQ(kOXTExternalErrorNotImplemented, engine.variable_prepend(t_variable, kOXTExternalValueOptionAsCString, &t_cstring));
	EXPECT_EQ(kOXTExternalErrorNotImplemented, engine.variable_edit(t_variable, 0, 0, nil, nil));
}

TEST_F(externals, variable_reads_numbers)
{
	Variable t_variable;
	struct { const char *text; const char *integer; const char *cardinal; } t_texts[] =
	{
		{ "42", "42", "42" },
		{ "  42  ", "42", "42" },
		{ "+42", "42", "42" },
		{ "-42", "-42", "error 16" },
		{ "42.0", "42", "42" },
		{ "42.5", "error 11", "error 11" },
		{ "0x10", "16", "16" },
		{ "0X11", "17", "17" },
		{ "0xF", "15", "15" },
		{ "-0xff", "-255", "error 16" },
		{ "0xDEADbeef", "error 16", "3735928559" },
		{ "0x1DEADbeef", "error 16", "error 16" },
		{ "010", "10", "10" },
		{ "2147483648", "error 16", "2147483648" },
		{ "-2147483649", "error 16", "error 16" },
		{ "4294967295", "error 16", "4294967295" },
		{ "4294967296", "error 16", "error 16" },
		{ "5000000000", "error 16", "error 16" },
		{ "99999999999999", "error 16", "error 16" },
		{ "", "error 10", "error 10" },
		{ "   ", "error 10", "error 10" },
		{ "-", "error 10", "error 10" },
		{ ".", "error 10", "error 10" },
		{ "42 apples", "error 10", "error 10" },
		{ "apples", "error 10", "error 10" },
	};
	for (auto& t_text : t_texts)
	{
		SCOPED_TRACE(t_text.text);
		t_variable.store(t_text.text);
		EXPECT_EQ(t_text.integer, integer_of(t_variable, kOXTExternalValueOptionDoNotConvertOctals));
		EXPECT_EQ(t_text.cardinal, cardinal_of(t_variable, kOXTExternalValueOptionDoNotConvertOctals));
	}

	// A number that begins with 0 is one to the base of 8 then
	struct { const char *text; const char *integer; const char *cardinal; } t_octals[] =
	{
		{ "0", "0", "0" },
		{ "017", "15", "15" },
		{ " -017 ", "-15", "error 16" },
		{ "037777777777", "error 16", "4294967295" },
		{ "040000000000", "error 16", "error 16" },
		{ "08", "error 10", "error 10" },
		{ "42", "42", "42" },
		{ "0x1F", "31", "31" },
	};
	for (auto& t_octal : t_octals)
	{
		SCOPED_TRACE(t_octal.text);
		t_variable.store(t_octal.text);
		EXPECT_EQ(t_octal.integer, integer_of(t_variable, kOXTExternalValueOptionConvertOctals));
		EXPECT_EQ(t_octal.cardinal, cardinal_of(t_variable, kOXTExternalValueOptionConvertOctals));
	}

	struct { const char *text; double real; } t_reals[] =
	{
		{ "2.5", 2.5 }, { " -2.5 ", -2.5 }, { "+1e3", 1000 }, { "0x10", 16 }, { "-0x10", -16 }, { "0xFF", 255 }, { "0.5", 0.5 },
	};
	for (auto& t_real : t_reals)
	{
		SCOPED_TRACE(t_real.text);
		t_variable.store(t_real.text);
		EXPECT_EQ(t_real.real, real_of(t_variable));
	}
	for (const char *t_text : { "", "-", "2.5 apples", "apples" })
	{
		SCOPED_TRACE(t_text);
		t_variable.store(t_text);
		real_of(t_variable, kOXTExternalErrorNotANumber);
	}
}

TEST_F(externals, variable_gives_a_number_as_another_kind)
{
	EXPECT_EQ("3", integer_of(Variable(3.0)));
	EXPECT_EQ("-3", integer_of(Variable(-3.0)));
	EXPECT_EQ("error 16", cardinal_of(Variable(-3.0)));
	EXPECT_EQ("3000000000", cardinal_of(Variable(kLarge)));
	EXPECT_EQ("error 16", integer_of(Variable(kLarge)));
	EXPECT_EQ("error 16", integer_of(Variable(-kLarge)));
	EXPECT_EQ("error 11", integer_of(Variable(3.5)));
	// (as near to a whole number as the last bits of a sum can be)
	EXPECT_EQ("3", integer_of(Variable(3.0000000000000004)));
	EXPECT_EQ("3", integer_of(Variable(2.9999999999999996)));

	bool t_boolean = false;
	Variable t_text("TRUE");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_text, kOXTExternalValueOptionAsBoolean, &t_boolean));
	EXPECT_TRUE(t_boolean);
	t_text.store("false");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_text, kOXTExternalValueOptionAsBoolean, &t_boolean));
	EXPECT_FALSE(t_boolean);
	t_text.store("yes");
	EXPECT_EQ(kOXTExternalErrorNotABoolean, engine.variable_fetch(t_text, kOXTExternalValueOptionAsBoolean, &t_boolean));
	t_boolean = true;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_text, kOXTExternalValueOptionAsBoolean, &t_boolean));
	t_boolean = false;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_text, kOXTExternalValueOptionAsBoolean, &t_boolean));
	EXPECT_TRUE(t_boolean);

	// The ways that a number can be written
	Variable t_number(1234.5);
	EXPECT_EQ("1234.5", t_number.text());
	EXPECT_EQ("1234.500000", t_number.text(kOXTExternalValueOptionDecimalNumberFormat));
	EXPECT_EQ("1.234500e+03", t_number.text(kOXTExternalValueOptionScientificNumberFormat));
	EXPECT_EQ("1234.5", t_number.text(kOXTExternalValueOptionCompactNumberFormat));
}

#if defined(__HAS_CORE_FOUNDATION__)
// What an external that is made with lcidlc gives on a Mac: an NSNumber, an NSString and so on,
// which the plain C of the system has as these
template <class T> OXTExternalError store_of_mac(const Variable& p_variable, OXTExternalValueOptions p_options, T p_value)
{
	return engine.variable_store(p_variable, p_options, &p_value);
}

template <class T> OXTExternalError append_of_mac(const Variable& p_variable, OXTExternalValueOptions p_options, T p_value)
{
	return engine.variable_append(p_variable, p_options, &p_value);
}

TEST_F(externals, variable_has_what_a_mac_gives)
{
	Variable t_variable("before");
	int t_whole = -7;
	double t_half = 7.5;
	OXTAutoCustomPointer<const void, CFRelease> t_seven(CFNumberCreate(nil, kCFNumberIntType, &t_whole));
	OXTAutoCustomPointer<const void, CFRelease> t_real(CFNumberCreate(nil, kCFNumberDoubleType, &t_half));
	OXTAutoCustomPointer<const void, CFRelease> t_text(CFStringCreateWithCString(nil, "text", kCFStringEncodingUTF8));
	OXTAutoCustomPointer<const void, CFRelease> t_bytes(CFDataCreate(nil, (const UInt8 *)"bytes", 5));

	EXPECT_EQ(kOXTExternalErrorNone, store_of_mac(t_variable, kOXTExternalValueOptionAsNSNumber, *t_seven));
	EXPECT_EQ("-7", t_variable.text());
	EXPECT_EQ(kOXTExternalErrorNone, store_of_mac(t_variable, kOXTExternalValueOptionAsNSNumber, *t_real));
	EXPECT_EQ("7.5", t_variable.text());
	EXPECT_EQ(kOXTExternalErrorNone, store_of_mac(t_variable, kOXTExternalValueOptionAsNSString, *t_text));
	EXPECT_EQ("text", t_variable.text());
	EXPECT_EQ(kOXTExternalErrorNone, store_of_mac(t_variable, kOXTExternalValueOptionAsNSData, *t_bytes));
	EXPECT_EQ("bytes", t_variable.text());

	// A yes, which is [NSNumber numberWithBool: YES], was a random number, and so was nil
	EXPECT_EQ(kOXTExternalErrorNone, store_of_mac(t_variable, kOXTExternalValueOptionAsNSNumber, kCFBooleanTrue));
	EXPECT_EQ("1", t_variable.text());
	EXPECT_EQ(kOXTExternalErrorNone, store_of_mac(t_variable, kOXTExternalValueOptionAsNSNumber, kCFBooleanFalse));
	EXPECT_EQ("0", t_variable.text());
	for (OXTExternalValueOptions t_as : { kOXTExternalValueOptionAsNSNumber, kOXTExternalValueOptionAsNSString, kOXTExternalValueOptionAsNSData })
	{
		t_variable.store("before");
		EXPECT_EQ(kOXTExternalErrorNone, store_of_mac<const void *>(t_variable, t_as, nil));
		EXPECT_EQ("", t_variable.text());
	}

	// They are the same at the end of another text
	t_variable.store("a");
	EXPECT_EQ(kOXTExternalErrorNone, append_of_mac(t_variable, kOXTExternalValueOptionAsNSNumber, *t_seven));
	EXPECT_EQ(kOXTExternalErrorNone, append_of_mac(t_variable, kOXTExternalValueOptionAsNSString, *t_text));
	EXPECT_EQ(kOXTExternalErrorNone, append_of_mac(t_variable, kOXTExternalValueOptionAsNSNumber, kCFBooleanTrue));
	EXPECT_EQ("a-7text1", t_variable.text());
}
#endif

TEST_F(externals, variable_says_what_it_is)
{
	Variable t_variable("text");
	auto t_is = [&](OXTExternalVariableQueryTag p_tag)
	{
		bool t_answer = false;
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_variable, p_tag, &t_answer));
		return t_answer;
	};
	auto t_format = [&](void)
	{
		Value_format t_answer = VF_UNDEFINED;
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_variable, kOXTExternalVariableQueryFormat, &t_answer));
		return t_answer;
	};
	auto t_holders = [&](void)
	{
		uint32_t t_answer = 99;
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_variable, kOXTExternalVariableQueryRetention, &t_answer));
		return t_answer;
	};
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsTemporary));
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsTransient));
	EXPECT_EQ(1u, t_holders());
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_retain(t_variable));
	EXPECT_EQ(2u, t_holders());
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_variable));
	EXPECT_EQ(1u, t_holders());

	EXPECT_EQ(VF_STRING, t_format());
	EXPECT_FALSE(t_is(kOXTExternalVariableQueryIsEmpty));
	EXPECT_FALSE(t_is(kOXTExternalVariableQueryIsAnArray));
	EXPECT_FALSE(t_is(kOXTExternalVariableQueryIsASequence));

	double t_real = 1;
	engine.variable_store(t_variable, kOXTExternalValueOptionAsReal, &t_real);
	EXPECT_EQ(VF_NUMBER, t_format());
	bool t_boolean = true;
	engine.variable_store(t_variable, kOXTExternalValueOptionAsBoolean, &t_boolean);
	EXPECT_EQ(VF_STRING, t_format());

	// (empty is an array without elements too)
	engine.variable_clear(t_variable);
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsEmpty));
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsAnArray));
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsASequence));

	t_variable.element("1", "one");
	EXPECT_EQ(VF_ARRAY, t_format());
	EXPECT_FALSE(t_is(kOXTExternalVariableQueryIsEmpty));
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsAnArray));
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsASequence));
	t_variable.element("name", "two");
	EXPECT_TRUE(t_is(kOXTExternalVariableQueryIsAnArray));
	EXPECT_FALSE(t_is(kOXTExternalVariableQueryIsASequence));

	bool t_answer;
	EXPECT_EQ(kOXTExternalErrorInvalidVariableQuery, engine.variable_query(t_variable, (OXTExternalVariableQueryTag)99, &t_answer));

	// An array is no text and no number
	EXPECT_EQ(error(kOXTExternalErrorNotAString), t_variable.text());
	EXPECT_EQ(error(kOXTExternalErrorNotAString), integer_of(t_variable));
	real_of(t_variable, kOXTExternalErrorNotAString);
	EXPECT_EQ(kOXTExternalErrorNotAString, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsBoolean, &t_answer));
	void *t_nothing = nil;
	for (OXTExternalValueOptions t_as : { kOXTExternalValueOptionAsCString, kOXTExternalValueOptionAsUTF8CString,
			kOXTExternalValueOptionAsUTF16CString, kOXTExternalValueOptionAsCChar })
		EXPECT_EQ(kOXTExternalErrorNotAString, engine.variable_fetch(t_variable, t_as, &t_nothing));
	OXTString t_string;
	for (OXTExternalValueOptions t_as : { kOXTExternalValueOptionAsString, kOXTExternalValueOptionAsUTF8String, kOXTExternalValueOptionAsUTF16String })
		EXPECT_EQ(kOXTExternalErrorNotAString, engine.variable_fetch(t_variable, t_as, &t_string));
	const char *t_more = "more";
	EXPECT_EQ(kOXTExternalErrorNotAString, engine.variable_append(t_variable, kOXTExternalValueOptionAsCString, &t_more));
	Variable t_other("text");
	EXPECT_EQ(kOXTExternalErrorNotAString, engine.variable_append(t_other, kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_variable));
}

TEST_F(externals, variable_has_elements)
{
	Variable t_variable;
	uint32_t t_count = 99;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_count_keys(t_variable, &t_count));
	EXPECT_EQ(0u, t_count);

	// An element that is not there, and then is
	const char *t_key = "apple";
	OXTExternalVariableRef t_element = (OXTExternalVariableRef)&t_count;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(t_variable, kOXTExternalValueOptionAsCString, &t_key, false, &t_element));
	EXPECT_EQ(nullptr, t_element);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(t_variable, kOXTExternalValueOptionAsCString, &t_key, true, &t_element));
	ASSERT_NE(nullptr, t_element);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_element));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_count_keys(t_variable, &t_count));
	EXPECT_EQ(1u, t_count);

	t_variable.element("apple", "red");
	t_variable.element("pear", "green");
	const char *t_upper = "APPLE";
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(t_variable, kOXTExternalValueOptionAsUTF8CString, &t_upper, false, &t_element));
	ASSERT_NE(nullptr, t_element);
	const char *t_text = nil;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_element, kOXTExternalValueOptionAsCString, &t_text));
	EXPECT_STREQ("red", t_text);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_element));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(t_variable,
			kOXTExternalValueOptionAsUTF8CString | (uint32_t)kOXTExternalValueOptionCaseSensitive, &t_upper, false, &t_element));
	EXPECT_EQ(nullptr, t_element);
	EXPECT_EQ(kOXTExternalErrorInvalidValueType, engine.variable_lookup_key(t_variable, kOXTExternalValueOptionAsInteger, &t_upper, false, &t_element));

	// One after the other
	std::string t_found;
	OXTExternalVariableIteratorRef t_iterator = nil;
	for (int i = 0; i < 2; i++)
	{
		char *t_name = nil;
		t_element = nil;
		ASSERT_EQ(kOXTExternalErrorNone, engine.variable_iterate_keys(t_variable, &t_iterator,
				i == 0 ? kOXTExternalValueOptionAsCString : kOXTExternalValueOptionAsUTF8CString, &t_name, &t_element));
		ASSERT_NE(nullptr, t_element);
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_fetch(t_element, kOXTExternalValueOptionAsCString, &t_text));
		t_found += std::string(t_name) + "=" + t_text + ";";
		OXTMemoryDeallocate(t_name);
		engine.variable_release(t_element);
	}
	EXPECT_TRUE(t_found == "apple=red;pear=green;" || t_found == "pear=green;apple=red;") << t_found;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_iterate_keys(t_variable, &t_iterator, 0, nil, nil));

	const char *t_lower = "pear";
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_remove_key(t_variable, kOXTExternalValueOptionAsCString, &t_lower));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_remove_key(t_variable,
			kOXTExternalValueOptionAsUTF8CString | (uint32_t)kOXTExternalValueOptionNotCaseSensitive, &t_upper));
	EXPECT_EQ(kOXTExternalErrorInvalidValueType, engine.variable_remove_key(t_variable, kOXTExternalValueOptionAsReal, &t_upper));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_count_keys(t_variable, &t_count));
	EXPECT_EQ(0u, t_count);
}

TEST_F(externals, variable_gives_its_keys_as_what_is_asked_for)
{
	struct { const char *key; OXTExternalValueOptions as; OXTExternalError error; } t_cases[] =
	{
		{ "12", kOXTExternalValueOptionAsInteger, kOXTExternalErrorNone },
		{ "12", kOXTExternalValueOptionAsCardinal, kOXTExternalErrorNone },
		{ "2.5", kOXTExternalValueOptionAsReal, kOXTExternalErrorNone },
		{ "true", kOXTExternalValueOptionAsBoolean, kOXTExternalErrorNone },
		{ "pear", kOXTExternalValueOptionAsBoolean, kOXTExternalErrorNotABoolean },
		{ "pear", kOXTExternalValueOptionAsInteger, kOXTExternalErrorNotANumber },
		{ "pear", kOXTExternalValueOptionAsString, kOXTExternalErrorNone },
		{ "pear", 99, kOXTExternalErrorInvalidValueType },
	};
	for (auto& t_case : t_cases)
	{
		SCOPED_TRACE(std::string(t_case.key) + " as " + std::to_string(t_case.as));
		Variable t_variable;
		t_variable.element(t_case.key, "fruit");
		OXTExternalVariableIteratorRef t_iterator = nil;
		OXTExternalVariableRef t_element = nil;
		union { int32_t integer; double real; bool boolean; } t_key;
		OXTString t_text;
		t_key.real = 0;
		void *t_to = t_case.as == kOXTExternalValueOptionAsString ? (void *)&t_text : (void *)&t_key;
		EXPECT_EQ(t_case.error, engine.variable_iterate_keys(t_variable, &t_iterator, t_case.as, t_to, &t_element));
		if (t_case.error == kOXTExternalErrorNone)
			switch (t_case.as)
			{
			case kOXTExternalValueOptionAsReal:
				EXPECT_EQ(2.5, t_key.real);
				break;
			case kOXTExternalValueOptionAsBoolean:
				EXPECT_TRUE(t_key.boolean);
				break;
			case kOXTExternalValueOptionAsString:
				EXPECT_EQ("pear", std::string(t_text.getstring(), t_text.getlength()));
				OXTMemoryDeallocate((void *)t_text.getstring());
				break;
			default:
				EXPECT_EQ(12, t_key.integer);
				break;
			}
		ASSERT_NE(nullptr, t_element);
		engine.variable_release(t_element);
	}

	Variable t_variable, t_key;
	t_variable.element("pear", "fruit");
	OXTExternalVariableIteratorRef t_iterator = nil;
	OXTExternalVariableRef t_element = nil;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_iterate_keys(t_variable, &t_iterator, kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_key, &t_element));
	EXPECT_EQ("pear", t_key.text());
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_iterate_keys(t_variable, &t_iterator, kOXTExternalValueOptionAsVariable, nil, &t_element));
	engine.variable_release(t_element);
}

TEST_F(externals, text_has_no_elements)
{
	Variable t_variable("text"), t_empty;
	uint32_t t_count;
	const char *t_key = "pear";
	OXTExternalVariableRef t_element = nil;
	OXTExternalVariableIteratorRef t_iterator = &t_count;
	EXPECT_EQ(kOXTExternalErrorNotAnArray, engine.variable_count_keys(t_variable, &t_count));
	EXPECT_EQ(kOXTExternalErrorNotAnArray, engine.variable_lookup_key(t_variable, kOXTExternalValueOptionAsCString, &t_key, true, &t_element));
	EXPECT_EQ(nullptr, t_element);
	EXPECT_EQ(kOXTExternalErrorNotAnArray, engine.variable_remove_key(t_variable, kOXTExternalValueOptionAsCString, &t_key));
	EXPECT_EQ(kOXTExternalErrorNotAnArray, engine.variable_iterate_keys(t_variable, &t_iterator, kOXTExternalValueOptionAsCString, &t_key, &t_element));
	EXPECT_EQ(nullptr, t_iterator);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_iterate_keys(t_empty, &t_iterator, kOXTExternalValueOptionAsCString, &t_key, &t_element));
	EXPECT_EQ(nullptr, t_iterator);
	EXPECT_EQ(kOXTExternalErrorNoIterator, engine.variable_iterate_keys(t_empty, nil, kOXTExternalValueOptionAsCString, &t_key, &t_element));
}

TEST_F(externals, what_is_no_element_is_not_there_to_be_released)
{
	// An external made with lcidlc looks up one key after the other in the same place, which has
	// the script's variable at first. When that fails it releases what is there
	Variable t_variable("text");
	const char *t_key = "pear";
	OXTExternalVariableRef t_place = t_variable;
	EXPECT_EQ(kOXTExternalErrorNotAnArray, engine.variable_lookup_key(t_place, kOXTExternalValueOptionAsCString, &t_key, true, &t_place));
	EXPECT_EQ(nullptr, t_place);
	EXPECT_EQ("text", t_variable.text());

	Variable t_array;
	t_place = t_array;
	ASSERT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(t_place, kOXTExternalValueOptionAsCString, &t_key, true, &t_place));
	OXTExternalVariableRef t_element = t_place;
	ASSERT_EQ(kOXTExternalErrorNone, engine.variable_store(t_element, kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_variable));
	EXPECT_EQ(kOXTExternalErrorNotAnArray, engine.variable_lookup_key(t_place, kOXTExternalValueOptionAsCString, &t_key, true, &t_place));
	EXPECT_EQ(t_element, t_place);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_place));
}

TEST_F(externals, nothing_is_no_variable)
{
	Variable t_variable;
	void *t_value = nil;
	uint32_t t_count;
	OXTExternalVariableIteratorRef t_iterator = nil;
	OXTExternalVariableRef t_element = nil;
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_create(nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_retain(nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_release(nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_query(nil, kOXTExternalVariableQueryIsEmpty, &t_value));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_clear(nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_exchange(t_variable, nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_exchange(nil, t_variable));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_store(nil, kOXTExternalValueOptionAsInteger, &t_value));
	EXPECT_EQ(kOXTExternalErrorNoValue, engine.variable_store(t_variable, kOXTExternalValueOptionAsInteger, nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_fetch(nil, kOXTExternalValueOptionAsInteger, &t_value));
	EXPECT_EQ(kOXTExternalErrorNoValue, engine.variable_fetch(t_variable, kOXTExternalValueOptionAsInteger, nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_append(nil, kOXTExternalValueOptionAsInteger, &t_value));
	EXPECT_EQ(kOXTExternalErrorNoValue, engine.variable_append(t_variable, kOXTExternalValueOptionAsInteger, nil));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_count_keys(nil, &t_count));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_iterate_keys(nil, &t_iterator, kOXTExternalValueOptionAsCString, &t_value, &t_element));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_remove_key(nil, kOXTExternalValueOptionAsCString, &t_value));
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.variable_lookup_key(nil, kOXTExternalValueOptionAsCString, &t_value, false, &t_element));
}

////////////////////////////////////////////////////////////////////////////////
// The newer table: an array, its elements, and what others have of it

namespace
{

// A value as text. An array has its keys in order: {a=1 in={x=3}}
std::string shown(OXTValueRef p_value)
{
	if (!OXTValueIsArray(p_value))
	{
		OXTAutoStringRef t_text;
		OXTExecContext ctxt(nil, nil, nil);
		EXPECT_TRUE(ctxt.ConvertToString(p_value, &t_text));
		return text_of(*t_text);
	}
	std::map<std::string, std::string> t_elements;
	uintptr_t t_iterator = 0;
	OXTNameRef t_key;
	OXTValueRef t_value;
	while (OXTArrayIterate((OXTArrayRef)p_value, t_iterator, t_key, t_value))
		t_elements[text_of(OXTNameGetString(t_key))] = shown(t_value);
	std::string t_shown;
	for (auto& t_element : t_elements)
		t_shown += (t_shown.empty() ? "" : " ") + t_element.first + "=" + t_element.second;
	return "{" + t_shown + "}";
}

std::string shown(OXTExternalVariableRef p_variable)
{
	return shown(p_variable->GetValueRef());
}

// What a key of a variable has, as an external looks it up
class Element
{
public:
	Element(OXTExternalVariableRef p_variable, const char *p_key, bool p_ensure = false)
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(p_variable, kOXTExternalValueOptionAsCString, &p_key, p_ensure, &m_element));
	}

	~Element(void)
	{
		release();
	}

	void release(void)
	{
		if (m_element != nil)
		{
			EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(m_element));
		}
		m_element = nil;
	}

	operator OXTExternalVariableRef (void) const
	{
		return m_element;
	}

private:
	OXTExternalVariableRef m_element = nil;
};

void store(OXTExternalVariableRef p_variable, const char *p_text)
{
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(p_variable, kOXTExternalValueOptionAsCString, &p_text));
}

void store(OXTExternalVariableRef p_variable, OXTExternalVariableRef p_other)
{
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(p_variable, kOXTExternalValueOptionAsVariable, p_other));
}

void remove_key(OXTExternalVariableRef p_variable, const char *p_key)
{
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_remove_key(p_variable, kOXTExternalValueOptionAsCString, &p_key));
}

// A variable of a script, and what an external gets for it
class ScriptVariable
{
public:
	ScriptVariable(void)
		: m_container(make()), m_parameter(new OXTReferenceExternalVariable(m_container))
	{
	}

	~ScriptVariable(void)
	{
		return_from_external();
		delete m_container.getvar();
	}

	operator OXTExternalVariableRef (void) const
	{
		return m_parameter;
	}

	// The external is done, and has nothing for the variable any more
	void return_from_external(void)
	{
		delete m_parameter;
		m_parameter = nil;
	}

	// What a script does: "put "text" into tVariable[key][...]"
	void put(const char *p_text, std::initializer_list<const char *> p_path)
	{
		OXTNameRef t_path[4];
		size_t t_count = 0;
		for (const char *t_key : p_path)
			t_path[t_count++] = OXTNAME(t_key);
		OXTAutoStringRef t_text;
		ASSERT_TRUE(OXTStringCreateWithCString(p_text, &t_text));
		EXPECT_TRUE(m_container.getvar()->setvalueref(OXTMakeSpan(t_path, t_count), false, *t_text));
	}

	// "put tOther into tVariable", and "delete variable tVariable[key]"
	void put(const ScriptVariable& p_other)
	{
		EXPECT_TRUE(m_container.getvar()->setvalueref(p_other.m_container_value()));
	}

	void take_out(const char *p_key)
	{
		OXTExecContext ctxt(nil, nil, nil);
		OXTNameRef t_key = OXTNAME(p_key);
		EXPECT_TRUE(m_container.getvar()->remove(ctxt, OXTMakeSpan(&t_key, 1)));
	}

	std::string text(void) const
	{
		return shown(m_container_value());
	}

private:
	static OXTVariable *make(void)
	{
		OXTVariable *t_variable = nil;
		EXPECT_TRUE(OXTVariable::createwithname(OXTNAME("tVariable"), t_variable));
		return t_variable;
	}

	OXTValueRef m_container_value(void) const
	{
		return const_cast<OXTContainer&>(m_container).getvar()->getvalueref();
	}

	OXTContainer m_container;
	OXTReferenceExternalVariable *m_parameter;
};

}

// (All of this was lost: an element was a variable of its own)
TEST_F(externals, element_is_stored_in_its_array)
{
	Variable t_variable;
	Element t_apple(t_variable, "apple", true), t_pear(t_variable, "pear", true);
	EXPECT_EQ("{apple= pear=}", shown(t_variable));
	store(t_apple, "red");
	EXPECT_EQ("{apple=red pear=}", shown(t_variable));
	int32_t t_number = -12;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_pear, kOXTExternalValueOptionAsInteger, &t_number));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_append(t_pear, kOXTExternalValueOptionAsInteger, &t_number));
	EXPECT_EQ("{apple=red pear=-12-12}", shown(t_variable));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_exchange(t_apple, t_pear));
	EXPECT_EQ("{apple=-12-12 pear=red}", shown(t_variable));
	EXPECT_EQ("-12-12", shown(t_apple));
	EXPECT_EQ("red", shown(t_pear));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_clear(t_pear));
	EXPECT_EQ("{apple=-12-12 pear=}", shown(t_variable));

	// Another one for the same key, which the array has in other letters
	Element t_another(t_variable, "APPLE");
	EXPECT_EQ("-12-12", shown(t_another));
	store(t_another, "green");
	EXPECT_EQ("{apple=green pear=}", shown(t_variable));
	bool t_answer = false;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_another, kOXTExternalVariableQueryIsTemporary, &t_answer));
	EXPECT_TRUE(t_answer);

	// Those that are looked at one after the other are stored too
	OXTExternalVariableIteratorRef t_iterator = nil;
	for (int i = 0; i < 2; i++)
	{
		Variable t_key;
		OXTExternalVariableRef t_element = nil;
		ASSERT_EQ(kOXTExternalErrorNone, engine.variable_iterate_keys(t_variable, &t_iterator, kOXTExternalValueOptionAsVariable, (OXTExternalVariableRef)t_key, &t_element));
		store(t_element, t_key);
		EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_element));
	}
	EXPECT_EQ("{apple=apple pear=pear}", shown(t_variable));
}

TEST_F(externals, element_of_an_element_is_stored_in_its_array)
{
	Variable t_variable;
	Element t_outer(t_variable, "fruit", true), t_inner(t_outer, "apple", true), t_last(t_inner, "color", true);
	EXPECT_EQ("{fruit={apple={color=}}}", shown(t_variable));
	store(t_last, "red");
	EXPECT_EQ("{fruit={apple={color=red}}}", shown(t_variable));
	EXPECT_EQ("{apple={color=red}}", shown(t_outer));

	// The external can release them in any order
	t_outer.release();
	t_inner.release();
	store(t_last, "green");
	EXPECT_EQ("{fruit={apple={color=green}}}", shown(t_variable));
	t_last.release();

	Element t_again(t_variable, "fruit"), t_apple(t_again, "apple");
	remove_key(t_apple, "color");
	EXPECT_EQ("{fruit={apple={}}}", shown(t_variable));
	store(t_again, "none");
	EXPECT_EQ("{fruit=none}", shown(t_variable));

	// What was in the array that is gone is in no other one
	store(t_apple, "red");
	EXPECT_EQ("red", shown(t_apple));
	EXPECT_EQ("none", shown(t_again));
	EXPECT_EQ("{fruit=none}", shown(t_variable));
}

// (It changed with the script's variable, and the script's variable with it)
TEST_F(externals, array_that_is_kept_stays_as_it_is)
{
	ScriptVariable t_script;
	t_script.put("1", { "a" });
	t_script.put("3", { "in", "x" });
	Variable t_kept, t_kept_element;
	store(t_kept, t_script);
	store(t_kept_element, Element(t_script, "in"));
	t_script.put("2", { "a" });
	t_script.put("4", { "in", "x" });
	t_script.put("5", { "in", "y" });
	EXPECT_EQ("{a=1 in={x=3}}", shown(t_kept));
	EXPECT_EQ("{x=3}", shown(t_kept_element));

	store(Element(t_kept, "a"), "9");
	store(Element(Element(t_kept, "in"), "z", true), "9");
	EXPECT_EQ("{a=9 in={x=3 z=9}}", shown(t_kept));
	EXPECT_EQ("{a=2 in={x=4 y=5}}", t_script.text());
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_exchange(t_kept, t_script));
	t_script.put("0", { "in", "x" });
	store(Element(t_kept, "a"), "8");
	EXPECT_EQ("{a=8 in={x=4 y=5}}", shown(t_kept));
	EXPECT_EQ("{a=9 in={x=0 z=9}}", t_script.text());
}

// (It was gone from every variable with the same array)
TEST_F(externals, key_is_taken_out_of_one_array)
{
	ScriptVariable t_script, t_another;
	t_script.put("1", { "a" });
	t_script.put("3", { "in", "x" });
	t_another.put(t_script);
	remove_key(t_script, "b");
	remove_key(t_script, "a");
	remove_key(Element(t_script, "in"), "x");
	EXPECT_EQ("{in={}}", t_script.text());
	EXPECT_EQ("{a=1 in={x=3}}", t_another.text());

	Variable t_own;
	store(t_own, t_another);
	remove_key(t_own, "in");
	EXPECT_EQ("{a=1}", shown(t_own));
	EXPECT_EQ("{a=1 in={x=3}}", t_another.text());
}

TEST_F(externals, element_that_is_taken_out_keeps_what_it_had)
{
	ScriptVariable t_script;
	t_script.put("1", { "a" });
	t_script.put("3", { "in", "x" });
	Element t_text(t_script, "a"), t_array(t_script, "in"), t_same_array(t_script, "in");
	remove_key(t_script, "a");
	remove_key(t_script, "in");
	EXPECT_EQ("1", shown(t_text));
	EXPECT_EQ("{x=3}", shown(t_array));

	// It doesn't come back with them
	store(t_text, "2");
	store(Element(t_array, "y", true), "4");
	remove_key(t_same_array, "x");
	EXPECT_EQ("2", shown(t_text));
	EXPECT_EQ("{x=3 y=4}", shown(t_array));
	EXPECT_EQ("{}", shown(t_same_array));
	EXPECT_EQ("{}", t_script.text());
}

TEST_F(externals, element_stays_when_its_variable_goes)
{
	ScriptVariable t_script;
	t_script.put("1", { "a" });
	t_script.put("3", { "in", "x" });
	Element t_text(t_script, "a"), t_array(t_script, "in"), t_inner(t_array, "x");
	t_script.return_from_external();
	t_script.put("2", { "a" });
	t_script.put("4", { "in", "x" });
	EXPECT_EQ("1", shown(t_text));
	EXPECT_EQ("{x=3}", shown(t_array));
	store(t_inner, "5");
	EXPECT_EQ("{x=5}", shown(t_array));
	store(t_text, "6");
	EXPECT_EQ("6", shown(t_text));
	EXPECT_EQ("{a=2 in={x=4}}", t_script.text());

	OXTExternalVariableRef t_variable = nil;
	ASSERT_EQ(kOXTExternalErrorNone, engine.variable_create(&t_variable));
	Element t_first(t_variable, "first", true), t_second(t_first, "second", true);
	store(t_second, "7");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_variable));
	store(t_second, t_first);
	EXPECT_EQ("{second={second=7}}", shown(t_first));
}

TEST_F(externals, element_of_a_variable_that_gets_another_value)
{
	// From the external
	Variable t_variable;
	Element t_first(t_variable, "a", true);
	store(t_variable, "text");
	store(t_first, "1");
	EXPECT_EQ("text", shown(t_variable));
	EXPECT_EQ("1", shown(t_first));

	// From a script, which is no array any more, or one without the key, or one where it has text
	ScriptVariable t_script, t_another;
	t_script.put("3", { "in", "x" });
	t_script.put("1", { "a" });
	t_another.put(t_script);
	{
		Element t_array(t_script, "in"), t_text(t_script, "a");
		t_script.put("text", {});
		store(t_text, "2");
		remove_key(t_array, "x");
		EXPECT_EQ("2", shown(t_text));
		EXPECT_EQ("{}", shown(t_array));
		EXPECT_EQ("text", t_script.text());
	}
	t_script.put(t_another);
	{
		Element t_array(t_script, "in"), t_text(t_script, "a");
		t_script.take_out("in");
		t_script.take_out("a");
		store(t_text, "2");
		remove_key(t_array, "x");
		EXPECT_EQ("{}", t_script.text());
	}
	t_script.put(t_another);
	{
		Element t_array(t_script, "in");
		t_script.put("text", { "in" });
		store(Element(t_array, "y", true), "4");
		EXPECT_EQ("{x=3 y=4}", shown(t_array));
		EXPECT_EQ("{a=1 in=text}", t_script.text());
	}

	// It has the key, with another array, and another variable has that one too
	{
		Element t_array(t_another, "in"), t_text(t_another, "a");
		t_script.put("5", { "in", "y" });
		t_script.put("6", { "in", "z" });
		t_another.put("7", { "in", "y" });
		t_script.put(t_another);
		store(t_text, "2");
		store(Element(t_array, "z", true), "8");
		EXPECT_EQ("{a=2 in={x=3 y=7 z=8}}", t_another.text());
		EXPECT_EQ("{x=3 y=7 z=8}", shown(t_array));
		EXPECT_EQ("{a=1 in={x=3 y=7}}", t_script.text());
	}
}

TEST_F(externals, variable_and_its_element_are_stored_in_each_other)
{
	Variable t_variable;
	Element t_inner(t_variable, "in", true);
	store(t_inner, "1");
	store(t_inner, t_variable);
	EXPECT_EQ("{in={in=1}}", shown(t_variable));
	store(t_variable, t_variable);
	EXPECT_EQ("{in={in=1}}", shown(t_variable));
	store(t_variable, t_inner);
	EXPECT_EQ("{in=1}", shown(t_variable));
	EXPECT_EQ("{in=1}", shown(t_inner));

	Element t_other(t_variable, "in");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_exchange(t_variable, t_other));
	EXPECT_EQ("1", shown(t_variable));
	EXPECT_EQ("{in=1}", shown(t_other));
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_exchange(t_variable, t_other));
	Element t_last(t_variable, "in");
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_exchange(t_last, t_variable));
	EXPECT_EQ("1", shown(t_variable));
	EXPECT_EQ("{in=1}", shown(t_last));
}

// (As many as the deepest array that the engine has, and no call in a call for each)
TEST_F(externals, elements_a_long_way_down)
{
	const int kDepth = 100000;
	OXTAutoValueRef t_nested;
	t_nested = kOXTEmptyString;
	for (int i = 0; i < kDepth; i++)
	{
		OXTAutoArrayRef t_outer;
		ASSERT_TRUE(OXTArrayCreateMutable(&t_outer));
		ASSERT_TRUE(OXTArrayStoreValue(*t_outer, false, OXTNAME("in"), *t_nested));
		ASSERT_TRUE(t_outer.MakeImmutable());
		t_nested.Reset(*t_outer);
	}

	Variable t_variable;
	ASSERT_TRUE(((OXTExternalVariableRef)t_variable)->SetValueRef(*t_nested));
	OXTExternalVariableRef t_element = t_variable;
	const char *t_key = "in";
	for (int i = 0; i < kDepth; i++)
	{
		OXTExternalVariableRef t_next = nil;
		ASSERT_EQ(kOXTExternalErrorNone, engine.variable_lookup_key(t_element, kOXTExternalValueOptionAsCString, &t_key, false, &t_next));
		ASSERT_NE(nullptr, t_next);
		if (i > 0)
			engine.variable_release(t_element);
		t_element = t_next;
	}
	store(t_element, "bottom");
	engine.variable_release(t_element);

	OXTValueRef t_value = ((OXTExternalVariableRef)t_variable)->GetValueRef();
	int t_depth = 0;
	for (; OXTValueIsArray(t_value); t_depth++)
		ASSERT_TRUE(OXTArrayFetchValue((OXTArrayRef)t_value, false, OXTNAME("in"), t_value));
	EXPECT_EQ(kDepth, t_depth);
	EXPECT_EQ("bottom", shown(t_value));
}

////////////////////////////////////////////////////////////////////////////////
// The newer table: the script that calls, and objects

TEST_F(externals, settings_when_no_script_has_called)
{
	char t_char = 0;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query_legacy(kOXTExternalContextQueryItemDelimiter, &t_char));
	EXPECT_EQ(',', t_char);
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query_legacy(kOXTExternalContextQueryLineDelimiter, &t_char));
	EXPECT_EQ('\n', t_char);
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query_legacy(kOXTExternalContextQueryColumnDelimiter, &t_char));
	EXPECT_EQ('\t', t_char);
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query_legacy(kOXTExternalContextQueryRowDelimiter, &t_char));
	EXPECT_EQ('\n', t_char);
	for (auto t_query : { kOXTExternalContextQueryCaseSensitive, kOXTExternalContextQueryConvertOctals, kOXTExternalContextQueryWholeMatches })
	{
		bool t_answer = true;
		EXPECT_EQ(kOXTExternalErrorNone, engine.context_query_legacy(t_query, &t_answer));
		EXPECT_FALSE(t_answer);
	}
	OXTExternalObjectRef t_object = nil;
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.context_query(kOXTExternalContextQueryMe, 0, &t_object));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.context_query(kOXTExternalContextQueryTarget, 0, &t_object));
	OXTExternalVariableRef t_variable = nil;
	EXPECT_EQ(kOXTExternalErrorNoVariable, engine.context_query(kOXTExternalContextQueryIt, 0, &t_variable));
	EXPECT_EQ(kOXTExternalErrorInvalidContextQuery, engine.context_query((OXTExternalContextQueryTag)99, 0, &t_variable));
	bool t_answer = false;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryHasLicenseCheck, 0, &t_answer));
	EXPECT_TRUE(t_answer);

	Variable t_result;
	EXPECT_EQ(kOXTExternalErrorFailed, engine.context_evaluate("1 + 1", 0, nil, 0, t_result));
	EXPECT_EQ(kOXTExternalErrorFailed, engine.context_execute("get 1", 0, nil, 0));
}

TEST_F(externals, settings_of_the_script_that_has_called)
{
	ASSERT_TRUE(m_object->compile("local sVariable"));
	Caller t_caller(m_object, m_object->gethandlers());
	OXTAutoStringRef t_omega;
	ASSERT_TRUE(OXTStringCreateWithBytes((const byte_t *)"\xce\xa9", 2, kOXTStringEncodingUTF8, false, &t_omega));
	t_caller->SetItemDelimiter(*t_omega);
	t_caller->SetLineDelimiter(OXTSTR(";"));
	t_caller->SetColumnDelimiter(OXTSTR("|"));
	t_caller->SetRowDelimiter(OXTSTR("/"));
	t_caller->SetCaseSensitive(True);
	t_caller->SetConvertOctals(True);
	t_caller->SetWholeMatches(True);
	for (auto t_query : { kOXTExternalContextQueryCaseSensitive, kOXTExternalContextQueryConvertOctals, kOXTExternalContextQueryWholeMatches })
	{
		bool t_answer = false;
		EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(t_query, 0, &t_answer));
		EXPECT_TRUE(t_answer);
	}
	struct { OXTExternalContextQueryTag query; char value; } t_delimiters[] =
	{
		{ kOXTExternalContextQueryLineDelimiter, ';' },
		{ kOXTExternalContextQueryColumnDelimiter, '|' },
		{ kOXTExternalContextQueryRowDelimiter, '/' },
	};
	for (auto& t_delimiter : t_delimiters)
	{
		char t_char = 0;
		EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(t_delimiter.query, kOXTExternalValueOptionAsCChar, &t_char));
		EXPECT_EQ(t_delimiter.value, t_char);
		char *t_text = nil;
		EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(t_delimiter.query, kOXTExternalValueOptionAsCString, &t_text));
		EXPECT_EQ(std::string(1, t_delimiter.value), t_text);
		OXTMemoryDeallocate(t_text);
	}
	char *t_utf8 = nil;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryItemDelimiter, kOXTExternalValueOptionAsUTF8CString, &t_utf8));
	EXPECT_STREQ("\xce\xa9", t_utf8);
	OXTMemoryDeallocate(t_utf8);
	unichar_t *t_utf16 = nil;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryItemDelimiter, kOXTExternalValueOptionAsUTF16CString, &t_utf16));
	EXPECT_EQ(0x3a9, t_utf16[0]);
	OXTMemoryDeallocate(t_utf16);
	OXTString t_string;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryItemDelimiter, kOXTExternalValueOptionAsUTF8String, &t_string));
	EXPECT_EQ(2u, t_string.getlength());
	OXTMemoryDeallocate((void *)t_string.getstring());
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryItemDelimiter, kOXTExternalValueOptionAsUTF16String, &t_string));
	EXPECT_EQ(1u, t_string.getlength());
	OXTMemoryDeallocate((void *)t_string.getstring());
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryLineDelimiter, kOXTExternalValueOptionAsString, &t_string));
	EXPECT_EQ(1u, t_string.getlength());
	OXTMemoryDeallocate((void *)t_string.getstring());
	EXPECT_EQ(kOXTExternalErrorInvalidValueType, engine.context_query(kOXTExternalContextQueryItemDelimiter, kOXTExternalValueOptionAsReal, &t_string));

	OXTExternalObjectRef t_me = nil, t_stack = nil, t_card = nil;
	bool t_exists = false;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryMe, 0, &t_me));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_exists(t_me, &t_exists));
	EXPECT_TRUE(t_exists);
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_me));
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryDefaultStack, 0, &t_stack));
	Variable t_name;
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_stack, 0, "short name", nil, t_name));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_stack));
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryDefaultCard, 0, &t_card));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_card));
	OXTDefaultStackSetForGood(nil);
	EXPECT_EQ(kOXTExternalErrorNoDefaultStack, engine.context_query(kOXTExternalContextQueryDefaultStack, 0, &t_stack));
	EXPECT_EQ(kOXTExternalErrorNoDefaultStack, engine.context_query(kOXTExternalContextQueryDefaultCard, 0, &t_card));
}

TEST_F(externals, script_runs_what_an_external_asks_for)
{
	ASSERT_TRUE(m_object->compile("local sVariable\nfunction twice pText\nreturn pText & pText\nend twice"));
	Caller t_caller(m_object, m_object->gethandlers());
	Variable t_result;
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_execute("put 20 into sVariable", 0, nil, 0));
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_evaluate("sVariable + 1", 0, nil, 0, t_result));
	EXPECT_EQ("21", t_result.text());
	EXPECT_EQ(kOXTExternalErrorNone, engine.context_evaluate("twice(\"\xce\xa9\")", 0, nil, 0, t_result));
	EXPECT_EQ("\xce\xa9\xce\xa9", t_result.text());
	EXPECT_EQ(kOXTExternalErrorFailed, engine.context_evaluate("1 +", 0, nil, 0, t_result));
}

TEST_F(externals, script_that_an_external_asks_for_fails)
{
	ASSERT_TRUE(m_object->compile("local sVariable"));
	{
		Caller t_caller(m_object, m_object->gethandlers());
		EXPECT_EQ(kOXTExternalErrorFailed, engine.context_execute("get 1 / 0", 0, nil, 0));
	}
	OXTeerror->clear();
	{
		Caller t_caller(m_object, m_object->gethandlers());
		EXPECT_EQ(kOXTExternalErrorFailed, engine.context_execute("no such command", 0, nil, 0));
	}
	OXTeerror->clear();
}

// (The engine keeps what it gives the first who asks, as its result has one
// variable from its start to its end. Here each test has another one, so no
// other test asks for it)
TEST_F(externals, result_of_the_script)
{
	OXTExternalVariableRef t_result = nil;
	ASSERT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryResult, 0, &t_result));
	const char *t_text = "done";
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_store(t_result, kOXTExternalValueOptionAsCString, &t_text));
	EXPECT_EQ("done", the_result());
	bool t_answer = true;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_result, kOXTExternalVariableQueryIsTemporary, &t_answer));
	EXPECT_FALSE(t_answer);
	t_answer = true;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_result, kOXTExternalVariableQueryIsTransient, &t_answer));
	EXPECT_FALSE(t_answer);
	uint32_t t_holders = 99;
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_query(t_result, kOXTExternalVariableQueryRetention, &t_holders));
	EXPECT_EQ(0u, t_holders);
	EXPECT_EQ(kOXTExternalErrorNone, engine.variable_release(t_result));
}

TEST_F(externals, object_is_found_by_its_name)
{
	OXTGraphic *t_graphic = add(new OXTGraphic, "shape");
	t_graphic->setrect(OXTRectangleMake(10, 20, 30, 40));
	OXTExternalObjectRef t_object = nil;
	ASSERT_EQ(kOXTExternalErrorNone, engine.object_resolve("graphic \"shape\" of card 1 of stack \"pages\"", &t_object));
	bool t_exists = false;
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_exists(t_object, &t_exists));
	EXPECT_TRUE(t_exists);
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_retain(t_object));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_object));

	// Its properties, the engine's and its own
	Variable t_value;
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "width", nil, t_value));
	EXPECT_EQ("30", t_value.text());
	{
		Caller t_caller(m_object, m_object->gethandlers());
		EXPECT_EQ(kOXTExternalErrorNone, engine.context_execute("set the uMood of graphic \"shape\" of card 1 to \"blue\"", 0, nil, 0));
	}
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "uMood", nil, t_value));
	EXPECT_EQ("blue", t_value.text());

	// All of it is drawn again, or a part
	int t_part[] = { 1, 2, 11, 12 };
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_update(t_object, 0, nil));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_update(t_object, kOXTExternalObjectUpdateOptionRect, t_part));

	EXPECT_EQ(kOXTExternalErrorNoObjectProperty, engine.object_get(t_object, 0, nil, nil, t_value));
	EXPECT_EQ(kOXTExternalErrorNoObjectPropertyValue, engine.object_get(t_object, 0, "width", nil, nil));
	EXPECT_EQ(kOXTExternalErrorNoObjectProperty, engine.object_set(t_object, 0, nil, nil, t_value));
	EXPECT_EQ(kOXTExternalErrorNoObjectPropertyValue, engine.object_set(t_object, 0, "width", nil, nil));

	// It is deleted, and the external still has its handle
	EXPECT_TRUE(t_graphic->del(true));
	t_graphic->scheduledelete(false);
	OXTDeletedObjectsDrainAll();
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_exists(t_object, &t_exists));
	EXPECT_FALSE(t_exists);
	EXPECT_EQ(kOXTExternalErrorObjectDoesNotExist, engine.object_get(t_object, 0, "width", nil, t_value));
	EXPECT_EQ(kOXTExternalErrorObjectDoesNotExist, engine.object_set(t_object, 0, "width", nil, t_value));
	EXPECT_EQ(kOXTExternalErrorObjectDoesNotExist, engine.object_update(t_object, 0, nil));
	OXTExternalDispatchStatus t_status;
	EXPECT_EQ(kOXTExternalErrorObjectDoesNotExist, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "mouseUp", nil, 0, &t_status));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_object));

	ASSERT_EQ(kOXTExternalErrorNone, engine.object_resolve("stack \"pages\"", &t_object));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_update(t_object, 0, nil));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_object));

	EXPECT_EQ(kOXTExternalErrorNoObjectId, engine.object_resolve(nil, &t_object));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_resolve("stack \"pages\"", nil));
	EXPECT_EQ(kOXTExternalErrorMalformedObjectChunk, engine.object_resolve("the third of them", &t_object));
	EXPECT_EQ(kOXTExternalErrorMalformedObjectChunk, engine.object_resolve("stack \"pages\" and more", &t_object));
	EXPECT_NE(kOXTExternalErrorNone, engine.object_resolve("graphic \"shape\" of stack \"pages\"", &t_object));
	// (The number is that of LiveCode.h, which externals are compiled with)
	EXPECT_EQ(28, engine.object_resolve("graphic \"round\" of card 1 of stack \"pages\"", &t_object));
}

TEST_F(externals, object_is_given_properties)
{
	OXTGraphic *t_graphic = add(new OXTGraphic, "shape");
	t_graphic->setrect(OXTRectangleMake(10, 20, 30, 40));
	OXTExternalObjectRef t_object = nil;
	ASSERT_EQ(kOXTExternalErrorNone, engine.object_resolve("graphic \"shape\" of card 1 of stack \"pages\"", &t_object));

	// The external goes on using the variable that it gives the value in
	Variable t_width("44"), t_mood("a color between blue and green"), t_value;
	for (int i = 0; i < 10; i++)
	{
		EXPECT_EQ(kOXTExternalErrorNone, engine.object_set(t_object, 0, "width", nil, t_width));
		EXPECT_EQ(kOXTExternalErrorNone, engine.object_set(t_object, 0, "uMood", nil, t_mood));
		EXPECT_EQ(kOXTExternalErrorNone, engine.object_set(t_object, 0, "uDay", "morning", t_mood));
	}
	EXPECT_EQ("44", t_width.text());
	EXPECT_EQ("a color between blue and green", t_mood.text());
	EXPECT_EQ(44, t_graphic->getrect().width);

	// The object has values of its own
	t_mood.store("yellow");
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "uMood", nil, t_value));
	EXPECT_EQ("a color between blue and green", t_value.text());

	// An array too, which it keeps when the external goes on with its own
	Variable t_colors;
	t_colors.element("first", "blue");
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_set(t_object, 0, "uColors", nil, t_colors));
	t_colors.element("first", "red");
	t_colors.element("second", "yellow");
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "uColors", nil, t_value));
	EXPECT_EQ("{first=blue}", shown(t_value));
	t_value.element("first", "green");
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "uColors", nil, t_colors));
	EXPECT_EQ("{first=blue}", shown(t_colors));

	// One of a set of properties, and one of the engine's that has a key
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "uDay", "morning", t_value));
	EXPECT_EQ("a color between blue and green", t_value.text());
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "uDay", "evening", t_value));
	EXPECT_EQ("", t_value.text());
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_get(t_object, 0, "customKeys", "uDay", t_value));
	EXPECT_EQ("morning", t_value.text());

	// What is no width leaves it as it is
	Variable t_wrong("apples");
	EXPECT_EQ(kOXTExternalErrorFailed, engine.object_set(t_object, 0, "width", nil, t_wrong));
	OXTeerror->clear();
	EXPECT_EQ("apples", t_wrong.text());
	EXPECT_EQ(44, t_graphic->getrect().width);
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_object));
}

TEST_F(externals, nothing_is_no_object)
{
	bool t_exists;
	Variable t_value;
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_exists(nil, &t_exists));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_retain(nil));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_release(nil));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_dispatch(nil, kOXTExternalDispatchCommand, "mouseUp", nil, 0, nil));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_get(nil, 0, "width", nil, t_value));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_set(nil, 0, "width", nil, t_value));
	EXPECT_EQ(kOXTExternalErrorNoObject, engine.object_update(nil, 0, nil));
}

TEST_F(externals, object_gets_a_message)
{
	ASSERT_TRUE(m_object->compile("local sHeard\n"
			"on heard pOne, pTwo\nput pOne && pTwo into sHeard\nend heard\n"
			"function whatWasHeard\nreturn sHeard\nend whatWasHeard\n"
			"on passes\npass passes\nend passes\n"
			"on fails\nget 1 / 0\nend fails"));
	OXTExternalObjectRef t_object = nil;
	{
		Caller t_caller(m_object, m_object->gethandlers());
		ASSERT_EQ(kOXTExternalErrorNone, engine.context_query(kOXTExternalContextQueryMe, 0, &t_object));
	}
	Variable t_one("one"), t_two("two");
	OXTExternalVariableRef t_arguments[] = { t_one, t_two };
	OXTExternalDispatchStatus t_status = kOXTExternalDispatchStatusAbort;
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "heard", t_arguments, 2, &t_status));
	EXPECT_EQ(kOXTExternalDispatchStatusHandled, t_status);
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_dispatch(t_object, kOXTExternalDispatchFunction, "whatWasHeard", nil, 0, &t_status));
	EXPECT_EQ(kOXTExternalDispatchStatusHandled, t_status);
	EXPECT_EQ("one two", the_result());
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "notThere", nil, 0, &t_status));
	EXPECT_EQ(kOXTExternalDispatchStatusNotHandled, t_status);
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "passes", nil, 0, &t_status));
	EXPECT_EQ(kOXTExternalDispatchStatusPassed, t_status);
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "fails", nil, 0, &t_status));
	EXPECT_EQ(kOXTExternalDispatchStatusError, t_status);
	OXTeerror->clear();
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "heard", nil, 0, nil));

	EXPECT_EQ(kOXTExternalErrorNoObjectMessage, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, nil, nil, 0, &t_status));
	EXPECT_EQ(kOXTExternalErrorNoObjectArguments, engine.object_dispatch(t_object, kOXTExternalDispatchCommand, "heard", nil, 2, &t_status));
	EXPECT_EQ(kOXTExternalErrorNone, engine.object_release(t_object));
}

namespace
{

int s_calls = 0;

void count_call(void *p_by)
{
	s_calls += *(int *)p_by;
}

}

TEST_F(externals, engine_thread_runs_a_function)
{
	int t_by = 5;
	s_calls = 0;
	// On the thread that it is on
	EXPECT_EQ(kOXTExternalErrorNone, engine.engine_run_on_main_thread((void *)count_call, &t_by, kOXTExternalRunOnMainThreadJumpToEngine));
	EXPECT_EQ(5, s_calls);
	EXPECT_EQ(kOXTExternalErrorNone, engine.engine_run_on_main_thread((void *)count_call, &t_by, kOXTExternalRunOnMainThreadJumpToUI));
	EXPECT_EQ(10, s_calls);
	// What does not go together
	EXPECT_EQ(kOXTExternalErrorNotImplemented, engine.engine_run_on_main_thread((void *)count_call, &t_by,
			kOXTExternalRunOnMainThreadJumpToEngine | kOXTExternalRunOnMainThreadPost));
	EXPECT_EQ(kOXTExternalErrorNotImplemented, engine.engine_run_on_main_thread((void *)count_call, &t_by,
			kOXTExternalRunOnMainThreadSend | kOXTExternalRunOnMainThreadSafe));
	EXPECT_EQ(10, s_calls);
}

TEST_F(externals, interface_answers)
{
	double t_scale = 0;
	EXPECT_EQ(kOXTExternalErrorNone, engine.interface_query(kOXTExternalInterfaceQueryViewScale, &t_scale));
	EXPECT_EQ(1.0, t_scale);
	EXPECT_EQ(kOXTExternalErrorInvalidInterfaceQuery, engine.interface_query((OXTExternalInterfaceQueryTag)99, &t_scale));
	EXPECT_EQ((uint32_t)kOXTExternalInterfaceVersion, engine.version);
}

////////////////////////////////////////////////////////////////////////////////
// The older table

namespace
{

// The places of the functions in it, which an external has compiled into it
enum
{
	kSetIdleFunction, kUnused, kSetIdleRate, kCardMessage, kMessage, kEvaluate, kGetGlobal, kSetGlobal,
	kGetFieldByName, kGetFieldByNumber, kGetFieldById, kSetFieldByName, kSetFieldByNumber, kSetFieldById,
	kShowImageByName, kShowImageByNumber, kShowImageById, kGetVariable, kSetVariable, kGetVariableBytes,
	kSetVariableBytes, kGetArray, kSetArray, kAddLoopAction, kRemoveLoopAction, kWait, kStackToWindow, kWindowToStack,
	kCardMessageUtf8, kEvaluateUtf8, kGetGlobalUtf8, kSetGlobalUtf8, kGetFieldByNameUtf8, kGetFieldByNumberUtf8,
	kGetFieldByIdUtf8, kSetFieldByNameUtf8, kSetFieldByNumberUtf8, kSetFieldByIdUtf8, kShowImageByNameUtf8,
	kShowImageByNumberUtf8, kShowImageByIdUtf8, kGetVariableUtf8, kSetVariableUtf8, kGetVariableText,
	kGetVariableData, kSetVariableText, kSetVariableData, kGetArrayText, kGetArrayData, kSetArrayText, kSetArrayData,
	kLoadModule, kUnloadModule, kFindInModule, kDisplay, kToUtf8, kFromUtf8, kModulePath,
	kEndWait, kEnd
};

enum { kSucceeded = 0, kFailed = 1, kNotThere = 2 };

// What a function of the table gives, and whether it could
struct Answer
{
	int status;
	std::string text;
	bool has_text;
};

Answer ask(int p_function, const void *p_one = nil, const void *p_two = nil, const void *p_three = nil)
{
	Answer t_answer = { 99, "", false };
	char *t_text = OXTcbs[p_function]((const char *)p_one, (const char *)p_two, (const char *)p_three, &t_answer.status);
	if (t_text != nil)
	{
		t_answer.text = t_text;
		t_answer.has_text = true;
		OXTMemoryDeallocate(t_text);
	}
	return t_answer;
}

// The same, where it has to succeed and gives a text
std::string text_from(int p_function, const void *p_one = nil, const void *p_two = nil, const void *p_three = nil)
{
	Answer t_answer = ask(p_function, p_one, p_two, p_three);
	return t_answer.status == kSucceeded ? t_answer.text : "status " + std::to_string(t_answer.status);
}

int status_from(int p_function, const void *p_one = nil, const void *p_two = nil, const void *p_three = nil)
{
	return ask(p_function, p_one, p_two, p_three).status;
}

// (an array as the older table has it)
struct OldArray
{
	unsigned int count;
	OXTString *values;
	const char **keys;
};

// (A Mac's native text is in MacRoman)
#ifdef _MACOSX
const char kCafe[] = "caf\x8e";
#else
const char kCafe[] = "caf\xe9";
#endif
const char kCafeUtf8[] = "caf\xc3\xa9";

}

TEST_F(externals, older_table_has_its_places)
{
	EXPECT_EQ(nullptr, OXTcbs[kUnused]);
	EXPECT_EQ(nullptr, OXTcbs[kEnd]);
	for (int i = 0; i < kEnd; i++)
		if (i != kUnused)
		{
			EXPECT_NE(nullptr, OXTcbs[i]) << i;
		}
}

TEST_F(externals, older_globals)
{
	EXPECT_EQ(kFailed, status_from(kGetGlobal, "gNotThere"));
	EXPECT_EQ(kFailed, status_from(kGetGlobalUtf8, "gNotThere"));
	EXPECT_EQ(kSucceeded, status_from(kSetGlobal, "gFromExternal", "value"));
	EXPECT_EQ("value", text_from(kGetGlobal, "gFromExternal"));
	EXPECT_EQ("value", text_from(kGetGlobalUtf8, "gFromExternal"));
	EXPECT_EQ(kSucceeded, status_from(kSetGlobalUtf8, "gFromExternal", kCafeUtf8));
	EXPECT_EQ(kCafeUtf8, text_from(kGetGlobalUtf8, "gFromExternal"));
	EXPECT_EQ(kCafe, text_from(kGetGlobal, "gFromExternal"));
}

TEST_F(externals, older_fields)
{
	OXTField *t_field = add(new OXTField, "name");
	struct { int set; int get; const char *which; } t_ways[] =
	{
		{ kSetFieldByName, kGetFieldByName, "name" },
		{ kSetFieldByNumber, kGetFieldByNumber, "1" },
		{ kSetFieldById, kGetFieldById, "1001" },
	};
	struct { int set; int get; const char *which; } t_utf8_ways[] =
	{
		{ kSetFieldByNameUtf8, kGetFieldByNameUtf8, "name" },
		{ kSetFieldByNumberUtf8, kGetFieldByNumberUtf8, "1" },
		{ kSetFieldByIdUtf8, kGetFieldByIdUtf8, "1001" },
	};
	for (auto& t_way : t_ways)
	{
		SCOPED_TRACE(t_way.set);
		std::string t_text = "text " + std::to_string(t_way.set);
		EXPECT_EQ(kSucceeded, status_from(t_way.set, t_way.which, "true", t_text.c_str()));
		EXPECT_EQ(t_text, text_from(t_way.get, t_way.which, "true"));
		EXPECT_EQ(kFailed, status_from(t_way.set, "77", "true", "text"));
		EXPECT_EQ(kFailed, status_from(t_way.get, "77", "true"));
		// (on the background it is not)
		EXPECT_EQ(kFailed, status_from(t_way.get, t_way.which, "false"));
		EXPECT_EQ(t_text, text_from(t_way.get, t_way.which, ""));
	}
	for (auto& t_way : t_utf8_ways)
	{
		SCOPED_TRACE(t_way.set);
		EXPECT_EQ(kSucceeded, status_from(t_way.set, t_way.which, "true", kCafeUtf8));
		EXPECT_EQ(kCafeUtf8, text_from(t_way.get, t_way.which, "true"));
		EXPECT_EQ(kFailed, status_from(t_way.set, "77", "true", "text"));
		EXPECT_EQ(kFailed, status_from(t_way.get, "77", "true"));
		EXPECT_EQ(kFailed, status_from(t_way.get, t_way.which, "false"));
	}
	OXTAutoStringRef t_text;
	ASSERT_TRUE(t_field->exportastext(0, 0, INT32_MAX, &t_text));
	EXPECT_EQ(kCafeUtf8, text_of(*t_text));
}

TEST_F(externals, older_images)
{
	add(new OXTImage, "picture");
	struct { int show; const char *which; } t_ways[] =
	{
		{ kShowImageByName, "picture" },
		{ kShowImageByNumber, "1" },
		{ kShowImageById, "1001" },
		{ kShowImageById, "image \"picture\" of card 1 of stack \"pages\"" },
		{ kShowImageByNameUtf8, "picture" },
		{ kShowImageByNumberUtf8, "1" },
		{ kShowImageByIdUtf8, "1001" },
		{ kShowImageByIdUtf8, "image \"picture\" of card 1 of stack \"pages\"" },
	};
	for (auto& t_way : t_ways)
	{
		SCOPED_TRACE(std::to_string(t_way.show) + " " + t_way.which);
		EXPECT_EQ(kSucceeded, status_from(t_way.show, t_way.which, "true"));
		EXPECT_EQ(kFailed, status_from(t_way.show, "77", "true"));
	}
	EXPECT_EQ(kFailed, status_from(kShowImageById, "no such thing", "true"));
	EXPECT_EQ(kFailed, status_from(kShowImageByIdUtf8, "no such thing", "true"));
}

TEST_F(externals, older_variables)
{
	// Nobody has called
	OXTString t_value("a\0b", 3);
	for (int t_function : { kGetVariable, kSetVariable, kGetVariableBytes, kSetVariableBytes, kGetVariableUtf8, kSetVariableUtf8,
			kGetVariableText, kGetVariableData, kSetVariableText, kSetVariableData, kGetArray, kSetArray, kGetArrayText, kGetArrayData,
			kSetArrayText, kSetArrayData, kEvaluate, kEvaluateUtf8 })
		EXPECT_EQ(kFailed, status_from(t_function, "sVariable", "", &t_value)) << t_function;

	ASSERT_TRUE(m_object->compile("local sVariable"));
	Caller t_caller(m_object, m_object->gethandlers());
	EXPECT_EQ(kSucceeded, status_from(kSetVariable, "sVariable", "value"));
	EXPECT_EQ("value", text_from(kGetVariable, "sVariable"));
	EXPECT_EQ("valuevalue", text_from(kEvaluate, "sVariable & sVariable"));
	EXPECT_EQ(kSucceeded, status_from(kSetVariableUtf8, "sVariable", kCafeUtf8));
	EXPECT_EQ(kCafeUtf8, text_from(kGetVariableUtf8, "sVariable"));
	EXPECT_EQ(kCafe, text_from(kGetVariable, "sVariable"));
	EXPECT_EQ(std::string(kCafeUtf8) + "!", text_from(kEvaluateUtf8, "sVariable & \"!\""));

	// With its length, and an element of it
	for (int t_function : { kSetVariableBytes, kSetVariableData })
	{
		EXPECT_EQ(kSucceeded, status_from(t_function, "sVariable", "", &t_value));
		EXPECT_EQ("3", text_from(kEvaluate, "the length of sVariable"));
		EXPECT_EQ("98", text_from(kEvaluate, "charToNum(char 3 of sVariable)"));
		EXPECT_EQ(kSucceeded, status_from(t_function, "sVariable", "key", &t_value));
		EXPECT_EQ("3", text_from(kEvaluate, "the length of sVariable[\"key\"]"));
		EXPECT_EQ("key", text_from(kEvaluate, "the keys of sVariable"));
	}
	OXTString t_text(kCafeUtf8, 5);
	EXPECT_EQ(kSucceeded, status_from(kSetVariableText, "sVariable", "", &t_text));
	EXPECT_EQ(kCafeUtf8, text_from(kGetVariableUtf8, "sVariable"));
	EXPECT_EQ(kSucceeded, status_from(kSetVariableText, "sVariable", kCafeUtf8, &t_text));
	EXPECT_EQ(kCafeUtf8, text_from(kEvaluateUtf8, "the keys of sVariable"));
	EXPECT_EQ(kCafeUtf8, text_from(kEvaluateUtf8, "sVariable[the keys of sVariable]"));

	EXPECT_EQ(kFailed, status_from(kEvaluate, "1 +"));
	OXTeerror->clear();
	t_caller->SetExecStat(ES_NORMAL);
	EXPECT_EQ(kFailed, status_from(kEvaluateUtf8, "1 +"));
	OXTeerror->clear();
}

TEST_F(externals, older_arrays)
{
	ASSERT_TRUE(m_object->compile("local sVariable"));
	Caller t_caller(m_object, m_object->gethandlers());
	OXTString t_values[] = { OXTString("red", 3), OXTString(kCafeUtf8, 5), OXTString("x\0y", 3) };
	const char *t_keys[] = { "apple", kCafeUtf8, nil };
	for (int t_function : { kSetArray, kSetArrayText, kSetArrayData })
	{
		SCOPED_TRACE(t_function);
		// Without names for the elements: they are numbered
		OldArray t_array = { 3, t_values, nil };
		EXPECT_EQ(kSucceeded, status_from(t_function, "sVariable", nil, &t_array));
		EXPECT_EQ("3", text_from(kEvaluate, "the number of elements in sVariable"));
		EXPECT_EQ("red", text_from(kEvaluate, "sVariable[1]"));
		EXPECT_EQ("3", text_from(kEvaluate, "the length of sVariable[3]"));
		// With names, but for the last one
		t_array.keys = t_keys;
		EXPECT_EQ(kSucceeded, status_from(t_function, "sVariable", nil, &t_array));
		EXPECT_EQ("3", text_from(kEvaluate, "the number of elements in sVariable"));
		EXPECT_EQ("red", text_from(kEvaluate, "sVariable[\"apple\"]"));
		EXPECT_EQ("3", text_from(kEvaluate, "the length of sVariable[3]"));
	}
	// How many there are
	for (int t_function : { kGetArray, kGetArrayText, kGetArrayData })
	{
		SCOPED_TRACE(t_function);
		OldArray t_array = { 0, nil, nil };
		EXPECT_EQ(kSucceeded, status_from(t_function, "sVariable", nil, &t_array));
		EXPECT_EQ(3u, t_array.count);
	}
	EXPECT_EQ(kSucceeded, status_from(kSetVariable, "sVariable", "text"));
	for (int t_function : { kGetArray, kGetArrayText, kGetArrayData })
	{
		OldArray t_array = { 3, nil, nil };
		EXPECT_EQ(kSucceeded, status_from(t_function, "sVariable", nil, &t_array));
		EXPECT_EQ(0u, t_array.count);
	}
}

TEST_F(externals, older_messages)
{
	ASSERT_TRUE(OXTStringIsEmpty(kOXTEmptyString));
	ask(kSetGlobal, "gHeard", "");
	EXPECT_EQ(kSucceeded, status_from(kCardMessage, "global gHeard; put \"one\" into gHeard"));
	EXPECT_EQ("one", text_from(kGetGlobal, "gHeard"));
	EXPECT_EQ(kSucceeded, status_from(kMessage, "global gHeard; put \"two\" into gHeard"));
	EXPECT_EQ("two", text_from(kGetGlobal, "gHeard"));
	std::string t_message = std::string("global gHeard; put \"") + kCafeUtf8 + "\" into gHeard";
	EXPECT_EQ(kSucceeded, status_from(kCardMessageUtf8, t_message.c_str()));
	EXPECT_EQ(kCafeUtf8, text_from(kGetGlobalUtf8, "gHeard"));
	EXPECT_EQ(kFailed, status_from(kCardMessage, "get 1 / 0"));
	OXTeerror->clear();
}

// What an external puts into a message for a text (scripttext.h) gives the text as it is
TEST_F(externals, older_messages_have_any_text)
{
	std::string t_many;
	for (int i = 0; i < 150; i++)
		t_many += std::string(kCafeUtf8) + "\"";
	const std::string t_texts[] = {"plain", "", "say \"hi\"", "\"", "\"\"", "two\nlines", "\n", "\r\n", "a\rb",
		"it's 100% \\ & {1}", kCafeUtf8, std::string(100, '"'), std::string(101, '"'), std::string(5000, '\n'),
		t_many, t_many + "a", t_many + "ab"};
	for (const std::string& t_text : t_texts)
	{
		char *t_expression = script_expression_of_text(t_text.c_str());
		ASSERT_NE(nullptr, t_expression);
		std::string t_message = std::string("global gHeard; put ") + t_expression + " into gHeard";
		free(t_expression);
		EXPECT_EQ(kSucceeded, status_from(kCardMessageUtf8, t_message.c_str())) << t_text;
		EXPECT_EQ(t_text, text_from(kGetGlobalUtf8, "gHeard"));
	}
	char *t_nothing = script_expression_of_text(nullptr);
	EXPECT_STREQ("\"\"", t_nothing);
	free(t_nothing);
}

namespace
{

int s_loop_actions = 0;

void count_loop_action(void *p_by)
{
	s_loop_actions += *(int *)p_by;
}

void do_when_idle(void)
{
}

}

TEST_F(externals, older_event_loop)
{
	int t_by = 3;
	OXTRunloopActionRef t_action = nil;
	s_loop_actions = 0;
	EXPECT_EQ(kSucceeded, status_from(kAddLoopAction, (void *)count_loop_action, &t_by, &t_action));
	ASSERT_NE(nullptr, t_action);
	OXTscreen->DoRunloopActions();
	EXPECT_EQ(3, s_loop_actions);
	EXPECT_EQ(kSucceeded, status_from(kRemoveLoopAction, t_action));
	OXTscreen->DoRunloopActions();
	EXPECT_EQ(3, s_loop_actions);

	// (these two say nothing)
	ask(kSetIdleFunction, (void *)do_when_idle);

	ask(kSetIdleFunction, nil);

	// A wait that is ended when none is going on
	EXPECT_EQ(kSucceeded, status_from(kEndWait));
}

TEST_F(externals, older_windows_and_modules)
{
	// There is no such window, and no such library
	int32_t t_rect[] = { 1, 2, 3, 4 };
	EXPECT_EQ(kFailed, status_from(kStackToWindow, (void *)77, t_rect));
	EXPECT_EQ(kFailed, status_from(kWindowToStack, (void *)77, t_rect));
	void *t_module = &t_rect, *t_symbol = &t_rect;
	EXPECT_EQ(kFailed, status_from(kLoadModule, "./no-such-library", &t_module));
	EXPECT_EQ(nullptr, t_module);
	EXPECT_EQ(kFailed, status_from(kToUtf8, nil));
	EXPECT_EQ(kFailed, status_from(kFromUtf8, nil));
	// (without a screen there is no connection to one)
	EXPECT_EQ(kFailed, status_from(kDisplay, nil, nil, &t_symbol));
}

TEST_F(externals, older_questions_about_what_is_allowed)
{
	for (int i = 0; i < 6; i++)
		EXPECT_TRUE(OXTsecuritycbs[i]("anything")) << i;
}
